#include "HitboxCoverage.hpp"

#include "object_fps_pvp/world/BodyHits.hpp"

#include "engine/base/Assert.hpp"
#include "engine/math/geometry/Ray.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>
#include <utility>

namespace object_fps_pvp::test {

namespace Math = GYO::Engine::Math;
namespace Model = GYO::Engine::Model;

namespace {

// The rays start this far before the nearest thing and reach as far past the farthest, so none starts inside a shape.
constexpr float kDepthMargin = 1.0F;

// The view's axes: a point is at (Dot(right), Dot(up)) on the grid, Dot(forward) deep.
struct Axes final {
    Math::Vec3 right;
    Math::Vec3 up;
    Math::Vec3 forward;

    [[nodiscard]] Math::Vec3 Project(const Math::Vec3& p) const { return {Math::Dot(p, right), Math::Dot(p, up), Math::Dot(p, forward)}; }
};

Axes AxesOf(const ViewAngles& view) {
    const float yaw = view.yaw * std::numbers::pi_v<float> / 180.0F;
    const float down = view.down * std::numbers::pi_v<float> / 180.0F;
    Axes axes;
    axes.forward = {std::sin(yaw) * std::cos(down), -std::sin(down), std::cos(yaw) * std::cos(down)};
    axes.right = {std::cos(yaw), 0.0F, -std::sin(yaw)};
    axes.up = Math::Cross(axes.forward, axes.right);
    return axes;
}

// A box in the view: across, up and deep.
struct Extent final {
    Math::Vec3 low{std::numeric_limits<float>::max(), std::numeric_limits<float>::max(), std::numeric_limits<float>::max()};
    Math::Vec3 high = -low;

    void Add(const Math::Vec3& p, const float around) {
        low = {std::min(low.x, p.x - around), std::min(low.y, p.y - around), std::min(low.z, p.z - around)};
        high = {std::max(high.x, p.x + around), std::max(high.y, p.y + around), std::max(high.z, p.z + around)};
    }
};

Extent ExtentOf(const Axes& axes, const character::HitShape& shape) {
    const float around = shape.box ? Math::Length(shape.box->half) : shape.radius;
    Extent extent;
    extent.Add(axes.Project(shape.a), around);
    extent.Add(axes.Project(shape.b), around);
    return extent;
}

struct Square final {
    std::uint32_t regions = 0;
    std::uint64_t parts = 0;
};

// The squares over an extent; a square is met by what is at its middle.
class Grid final {
public:
    Grid(const Extent& extent, const float side)
        : left_(extent.low.x), bottom_(extent.low.y), side_(side), across_(Count(extent.high.x - extent.low.x)),
          upward_(Count(extent.high.y - extent.low.y)), squares_(across_ * upward_) {}

    [[nodiscard]] float X(const std::size_t column) const { return left_ + (static_cast<float>(column) + 0.5F) * side_; }
    [[nodiscard]] float Y(const std::size_t row) const { return bottom_ + (static_cast<float>(row) + 0.5F) * side_; }
    [[nodiscard]] Square& At(const std::size_t column, const std::size_t row) { return squares_[row * across_ + column]; }
    [[nodiscard]] const std::vector<Square>& Squares() const { return squares_; }

    // The columns, or rows, whose middles lie in [from, to]: first and one past the last.
    [[nodiscard]] std::pair<std::size_t, std::size_t> Columns(const float from, const float to) const { return Middles(from - left_, to - left_, across_); }
    [[nodiscard]] std::pair<std::size_t, std::size_t> Rows(const float from, const float to) const { return Middles(from - bottom_, to - bottom_, upward_); }

private:
    [[nodiscard]] std::size_t Count(const float length) const { return static_cast<std::size_t>(std::ceil(length / side_)) + 1; }
    [[nodiscard]] std::pair<std::size_t, std::size_t> Middles(const float from, const float to, const std::size_t count) const {
        const auto within = [count](const float at) { return static_cast<std::size_t>(std::clamp(at, 0.0F, static_cast<float>(count))); };
        const std::size_t first = within(std::ceil(from / side_ - 0.5F));
        return {first, std::max(first, within(std::floor(to / side_ - 0.5F) + 1.0F))};
    }

    float left_;
    float bottom_;
    float side_;
    std::size_t across_;
    std::size_t upward_;
    std::vector<Square> squares_;
};

// Marks the squares whose middle the triangle covers: between its outermost edges along each row.
void MarkTriangle(Grid& grid, const std::array<Math::Vec3, 3>& corners, const std::size_t region) {
    const auto [low, high] = std::minmax({corners[0].y, corners[1].y, corners[2].y});
    const auto [firstRow, endRow] = grid.Rows(low, high);
    for (std::size_t row = firstRow; row < endRow; ++row) {
        const float y = grid.Y(row);
        float from = std::numeric_limits<float>::max();
        float to = -from;
        for (std::size_t i = 0; i < corners.size(); ++i) {
            const Math::Vec3& a = corners[i];
            const Math::Vec3& b = corners[(i + 1) % corners.size()];
            if ((a.y <= y) == (b.y <= y)) continue;
            const float x = a.x + (y - a.y) * (b.x - a.x) / (b.y - a.y);
            from = std::min(from, x);
            to = std::max(to, x);
        }
        if (from > to) continue;
        const auto [firstColumn, endColumn] = grid.Columns(from, to);
        for (std::size_t column = firstColumn; column < endColumn; ++column) grid.At(column, row).regions |= std::uint32_t{1} << region;
    }
}

// Marks the squares whose ray meets the shape, asked only where the shape can be.
void MarkShape(Grid& grid, const Axes& axes, const Extent& all, const character::HitShape& shape) {
    const std::size_t part = static_cast<std::size_t>(shape.part);
    GYO_ASSERT(part < kMostParts && "a part's number fits a square's bits");
    const Extent extent = ExtentOf(axes, shape);
    const float start = all.low.z - kDepthMargin;
    const float reach = all.high.z + kDepthMargin - start;
    const auto [firstRow, endRow] = grid.Rows(extent.low.y, extent.high.y);
    const auto [firstColumn, endColumn] = grid.Columns(extent.low.x, extent.high.x);
    for (std::size_t row = firstRow; row < endRow; ++row) {
        for (std::size_t column = firstColumn; column < endColumn; ++column) {
            const Math::Vec3 origin = axes.right * grid.X(column) + axes.up * grid.Y(row) + axes.forward * start;
            if (world::CastAt(shape, Math::Ray{origin, axes.forward}, reach)) grid.At(column, row).parts |= std::uint64_t{1} << part;
        }
    }
}

template <class Bits>
void CountEach(std::map<std::size_t, AreaCount>& counts, const Bits bits, const bool missed) {
    for (std::size_t i = 0; i < static_cast<std::size_t>(std::numeric_limits<Bits>::digits); ++i) {
        if (((bits >> i) & Bits{1}) != 0) counts[i] += AreaCount{1, missed ? std::uint64_t{1} : std::uint64_t{0}};
    }
}

} // namespace

std::vector<std::size_t> RegionsOfNodes(const Model::ModelData& model, const std::span<const RegionRoot> roots, const std::size_t other) {
    std::vector<std::size_t> regions(model.nodes.size(), other);
    for (std::size_t n = 0; n < model.nodes.size(); ++n) {
        const auto root = std::find_if(roots.begin(), roots.end(), [&](const RegionRoot& r) { return r.node == model.nodes[n].name; });
        const std::uint32_t parent = model.nodes[n].parent;
        // Parents come before their children (ModelData), so the parent's region is known.
        regions[n] = root != roots.end() ? root->region : parent != Model::kNoParent ? regions[parent] : other;
    }
    return regions;
}

PosedSurface SkinSurface(const Model::ModelData& model, const std::span<const Math::Matrix4> modelSpace, const Math::Matrix4& toWorld,
                         const std::span<const std::size_t> regionsOfNodes) {
    PosedSurface surface;
    for (const Model::Mesh& mesh : model.meshes) {
        const Model::Skin* const skin = mesh.skin != Model::kNoSkin ? &model.skins[mesh.skin] : nullptr;
        const auto base = static_cast<std::uint32_t>(surface.positions.size());
        std::vector<Math::Matrix4> palette;
        if (skin != nullptr) {
            for (std::size_t j = 0; j < skin->joints.size(); ++j) {
                palette.push_back(Math::Multiply(modelSpace[skin->joints[j]], skin->inverseBindMatrices[j]));
            }
        }
        for (std::size_t v = 0; v < mesh.positions.size(); ++v) {
            Math::Vec3 at{};
            if (skin != nullptr) {
                for (std::size_t w = 0; w < mesh.vertexWeights[v].size(); ++w) {
                    const float weight = mesh.vertexWeights[v][w];
                    if (weight > 0.0F) at = at + Math::TransformPoint(palette[mesh.vertexJoints[v][w]], mesh.positions[v]) * weight;
                }
            } else {
                at = Math::TransformPoint(modelSpace[mesh.node], mesh.positions[v]);
            }
            surface.positions.push_back(Math::TransformPoint(toWorld, at));
        }
        for (std::size_t i = 0; i + 2 < mesh.indices.size(); i += 3) {
            std::map<std::uint32_t, float> weights;
            for (std::size_t corner = 0; skin != nullptr && corner < 3; ++corner) {
                const std::uint32_t v = mesh.indices[i + corner];
                for (std::size_t w = 0; w < mesh.vertexWeights[v].size(); ++w) weights[skin->joints[mesh.vertexJoints[v][w]]] += mesh.vertexWeights[v][w];
            }
            const auto most = std::max_element(weights.begin(), weights.end(), [](const auto& a, const auto& b) { return a.second < b.second; });
            surface.regions.push_back(regionsOfNodes[most != weights.end() ? most->first : mesh.node]);
            surface.triangles.push_back({base + mesh.indices[i], base + mesh.indices[i + 1], base + mesh.indices[i + 2]});
        }
    }
    return surface;
}

AreaCount& AreaCount::operator+=(const AreaCount& other) noexcept {
    all += other.all;
    missed += other.missed;
    return *this;
}

Coverage& Coverage::operator+=(const Coverage& other) {
    shapes += other.shapes;
    model += other.model;
    for (const auto& [part, count] : other.parts) parts[part] += count;
    for (const auto& [region, count] : other.regions) regions[region] += count;
    return *this;
}

Coverage MeasureCoverage(const PosedSurface& surface, const std::span<const character::HitShape> shapes, const ViewAngles view, const float square) {
    const Axes axes = AxesOf(view);
    Extent all;
    std::vector<Math::Vec3> seen;
    seen.reserve(surface.positions.size());
    for (const Math::Vec3& p : surface.positions) {
        seen.push_back(axes.Project(p));
        all.Add(seen.back(), 0.0F);
    }
    for (const character::HitShape& shape : shapes) {
        const Extent extent = ExtentOf(axes, shape);
        all.Add(extent.low, 0.0F);
        all.Add(extent.high, 0.0F);
    }
    Coverage coverage;
    if (surface.positions.empty() && shapes.empty()) return coverage;

    Grid grid(all, square);
    for (std::size_t t = 0; t < surface.triangles.size(); ++t) {
        GYO_ASSERT(surface.regions[t] < kMostRegions && "a region's number fits a square's bits");
        const auto& corners = surface.triangles[t];
        MarkTriangle(grid, {seen[corners[0]], seen[corners[1]], seen[corners[2]]}, surface.regions[t]);
    }
    for (const character::HitShape& shape : shapes) MarkShape(grid, axes, all, shape);

    for (const Square& at : grid.Squares()) {
        const bool model = at.regions != 0;
        const bool shape = at.parts != 0;
        if (shape) coverage.shapes += AreaCount{1, model ? std::uint64_t{0} : std::uint64_t{1}};
        if (model) coverage.model += AreaCount{1, shape ? std::uint64_t{0} : std::uint64_t{1}};
        CountEach(coverage.parts, at.parts, !model);
        CountEach(coverage.regions, at.regions, !shape);
    }
    return coverage;
}

} // namespace object_fps_pvp::test
