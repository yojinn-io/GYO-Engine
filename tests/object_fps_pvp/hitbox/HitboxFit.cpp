#include "HitboxFit.hpp"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <utility>

namespace object_fps_pvp::test {

namespace Math = GYO::Engine::Math;

namespace {

// How far beyond the model a grid reaches: a capsule past it would cost nothing there.
constexpr float kAroundModel = 0.3F;

// A pose from one view: its grid, and which squares the model covers.
struct Sight final {
    const FitPose* pose = nullptr;
    ViewGrid grid;
    std::vector<std::uint8_t> model;
};

std::vector<Sight> SightsOf(const std::span<const FitPose> poses, const FitRules& rules) {
    std::vector<Sight> sights;
    for (const FitPose& pose : poses) {
        for (const ViewAngles& view : rules.views) {
            Sight sight{&pose, ViewGrid(view, rules.square, pose.surface.positions, {}, kAroundModel), {}};
            sight.model.resize(sight.grid.Size());
            for (std::size_t t = 0; t < pose.surface.triangles.size(); ++t) {
                sight.grid.Triangle(pose.surface.Corners(t), [&](const std::size_t at) { sight.model[at] = 1; });
            }
            sights.push_back(std::move(sight));
        }
    }
    return sights;
}

// The squares of one sight the surface on some nodes covers.
std::vector<std::uint8_t> SurfaceOf(const Sight& sight, const std::span<const std::uint32_t> nodes) {
    std::vector<std::uint8_t> covered(sight.grid.Size());
    const PosedSurface& surface = sight.pose->surface;
    for (std::size_t t = 0; t < surface.triangles.size(); ++t) {
        if (std::find(nodes.begin(), nodes.end(), surface.regions[t]) == nodes.end()) continue;
        sight.grid.Triangle(surface.Corners(t), [&](const std::size_t at) { covered[at] = 1; });
    }
    return covered;
}

character::HitShape Placed(const FitCapsule& capsule, const FitPose& pose) {
    const auto at = [&](const std::array<double, 3>& end) {
        return Math::TransformPoint(pose.nodes[capsule.node],
                                    Math::Vec3{static_cast<float>(end[0]), static_cast<float>(end[1]), static_cast<float>(end[2])});
    };
    character::HitShape shape;
    shape.a = at(capsule.from);
    shape.b = at(capsule.to);
    shape.radius = static_cast<float>(capsule.radius);
    return shape;
}

// What a capsule may still gain: in each sight, a square's worth when it covers it.
using Worth = std::vector<std::vector<float>>;

double Score(const std::span<const Sight> sights, const Worth& worth, const FitCapsule& capsule) {
    double total = 0.0;
    for (std::size_t s = 0; s < sights.size(); ++s) {
        sights[s].grid.Shape(Placed(capsule, *sights[s].pose), [&](const std::size_t at) { total += static_cast<double>(worth[s][at]); });
    }
    return total;
}

// The ways a capsule moves by one step: one end along an axis, both together, both against each other (it turns about its
// middle; without these a leaning capsule stays so, for either end alone costs more than the other wins back), and its
// radius.
constexpr std::size_t kMoves = 13;
FitCapsule Moved(FitCapsule capsule, const std::size_t move, const double by, const double metresPerUnit) {
    const std::size_t axis = move % 3;
    if (move == 12) {
        capsule.radius += by;
    } else {
        if (move < 3 || move >= 6) capsule.from[axis] += by / metresPerUnit;
        if (move >= 3) capsule.to[axis] += (move < 9 ? by : -by) / metresPerUnit;
    }
    return capsule;
}

bool Allowed(const FitCapsule& capsule, const FitTask& task, const FitRules& rules) {
    return capsule.radius >= rules.leastRadius && (!task.leastAlong || std::min(capsule.from[1], capsule.to[1]) >= *task.leastAlong);
}

// Takes the best of all moves, one after another, until none longer than the least step is better. Not the first that is
// better: a thin capsule gains a little by leaning, and leant over it can no longer grow to its limb's thickness.
FitCapsule Climb(const std::span<const Sight> sights, const Worth& worth, FitCapsule at, const FitTask& task, const FitRules& rules, double step,
                 const double metresPerUnit) {
    double best = Score(sights, worth, at);
    while (step > rules.leastStep) {
        std::optional<FitCapsule> better;
        for (std::size_t move = 0; move < kMoves; ++move) {
            for (const double by : {step, -step}) {
                const FitCapsule next = Moved(at, move, by, metresPerUnit);
                if (!Allowed(next, task, rules)) continue;
                const double score = Score(sights, worth, next);
                if (score <= best) continue;
                best = score;
                better = next;
            }
        }
        if (better) {
            at = *better;
        } else {
            step /= 2.0;
        }
    }
    return at;
}

} // namespace

std::vector<FitCapsule> FitCapsules(const std::span<const FitPose> poses, const std::span<const FitTask> tasks, const FitRules& rules,
                                    const double metresPerUnit) {
    const std::vector<Sight> sights = SightsOf(poses, rules);
    std::vector<FitCapsule> fitted;
    for (const FitTask& task : tasks) fitted.push_back(task.capsule);
    for (const double step : rules.rounds) {
        for (std::size_t k = 0; k < tasks.size(); ++k) {
            Worth worth;
            for (const Sight& sight : sights) {
                const std::vector<std::uint8_t> own = SurfaceOf(sight, tasks[k].surface);
                std::vector<float>& squares = worth.emplace_back(sight.grid.Size());
                for (std::size_t at = 0; at < squares.size(); ++at) {
                    squares[at] = own[at] != 0 ? 1.0F : sight.model[at] != 0 ? 0.0F : -static_cast<float>(rules.outsideCost);
                }
                for (std::size_t other = 0; other < fitted.size(); ++other) {
                    if (other == k) continue;
                    // Covered already: no gain, but no cost either where the model is.
                    sight.grid.Shape(Placed(fitted[other], *sight.pose), [&](const std::size_t at) { squares[at] = std::min(squares[at], 0.0F); });
                }
            }
            fitted[k] = Climb(sights, worth, fitted[k], tasks[k], rules, step, metresPerUnit);
        }
    }
    return fitted;
}

} // namespace object_fps_pvp::test
