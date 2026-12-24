// The players' hit shapes stay inside the drawn model and leave little of it out (pvp-hitbox-fit declaration, section
// 9): what a shot passes beside does not hurt, and what it is seen to hit does. The measure itself is held to surfaces
// and shapes whose areas are known.
#include <doctest/doctest.h>

#include "HitboxCoverage.hpp"
#include "WorldTestSupport.hpp"

#include "object_fps_pvp/character/CharacterRig.hpp"
#include "object_fps_pvp/sim/PlayerAnimation.hpp"

#include "engine/animation/Resolve.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <functional>
#include <numbers>
#include <string>
#include <vector>

using namespace object_fps_pvp::test;
namespace sim = object_fps_pvp::sim;
namespace C = object_fps_pvp::character;

namespace {

constexpr float kSquare = 0.01F;

// --- The shipped character's limits (the declaration's table) ---------------------------------------------------------

// Of the shapes' area: outside the model over all the stances and views, and in the worst single view.
constexpr double kMostOutside = 0.02;
constexpr double kMostOutsideInAView = 0.04;
// Of the model's area: without a shape. It keeps the shapes from being shrunk to nothing.
constexpr double kMostUncovered = 0.20;

enum Region : std::size_t { kHead, kTorso, kArm, kHand, kLeg, kFoot, kRegionCount };
struct RegionLimit final {
    const char* name;
    // Of the region's own area: a whole limb without a shape is little of the body's.
    double mostUncovered;
};
constexpr std::array<RegionLimit, kRegionCount> kRegionLimits{{{"head", 0.35}, {"torso", 0.20}, {"arm", 0.20}, {"hand", 0.30}, {"leg", 0.25}, {"foot", 0.45}}};
// What hangs under each of these, down to the next: the fingers are the hand's, the clavicles the torso's.
constexpr std::array<RegionRoot, 10> kRegionRoots{{{"pelvis", kTorso},
                                                   {"neck_01", kHead},
                                                   {"upperarm_l", kArm},
                                                   {"upperarm_r", kArm},
                                                   {"hand_l", kHand},
                                                   {"hand_r", kHand},
                                                   {"thigh_l", kLeg},
                                                   {"thigh_r", kLeg},
                                                   {"foot_l", kFoot},
                                                   {"foot_r", kFoot}}};

// Half a turn: a view from behind sees the outline of the one from the front. One more round looks down, which sees what
// looking up from the other side does, so it takes the whole turn.
std::vector<ViewAngles> Views() {
    std::vector<ViewAngles> views;
    for (int i = 0; i < 6; ++i) views.push_back({30.0F * static_cast<float>(i), 0.0F});
    for (int i = 0; i < 6; ++i) views.push_back({60.0F * static_cast<float>(i), 20.0F});
    return views;
}

struct Stance final {
    std::string name;
    sim::Locomotion locomotion;
    sim::AnimationInput input;
};

// The weapons by sim::AnimationInput::holding, in the weapon table's order (weapons/weapons.json).
constexpr std::uint32_t kNailer = 1;
constexpr std::uint32_t kPatchwoodAk = 2;

std::vector<Stance> Stances(const sim::AnimationRules& rules) {
    constexpr double kNow = 10.0;
    const auto stance = [](const std::string& name, const std::uint32_t holding, const std::function<void(Stance&)>& set) {
        Stance s;
        s.name = name;
        s.locomotion.started = true;
        s.locomotion.seconds = kNow;
        s.locomotion.cycles = 3.3;
        s.input.seconds = kNow;
        s.input.lifeSeconds = 2.0;
        s.input.holding = holding;
        set(s);
        return s;
    };
    return {
        stance("standing", kPatchwoodAk, [](Stance&) {}),
        stance("walking", kPatchwoodAk, [](Stance& s) { s.locomotion.moveWeight = 1.0; }),
        stance("running", kNailer,
               [](Stance& s) {
                   s.locomotion.moveWeight = 1.0;
                   s.locomotion.jogWeight = 1.0;
               }),
        stance("crouched and moving", kPatchwoodAk,
               [](Stance& s) {
                   s.input.crouched = true;
                   s.locomotion.moveWeight = 1.0;
               }),
        stance("in the air", kPatchwoodAk,
               [&rules](Stance& s) {
                   s.locomotion.jump = sim::JumpPhase::Airborne;
                   s.locomotion.leftGround = kNow - 0.5 - rules.jumpStartSeconds;
                   s.locomotion.grounded = false;
                   s.input.grounded = false;
               }),
        stance("reloading", kNailer,
               [](Stance& s) {
                   s.input.reloadStart = kNow - 0.8;
                   s.input.reloadEnd = kNow + 1.2;
               }),
        stance("aiming up", kPatchwoodAk, [](Stance& s) { s.input.pitch = -1.0F; }),
        stance("aiming down", kPatchwoodAk, [](Stance& s) { s.input.pitch = 1.0F; }),
    };
}

// --- Surfaces of known areas ------------------------------------------------------------------------------------------

// The box from -half to half, one region.
PosedSurface BoxSurface(const Math::Vec3& half) {
    PosedSurface surface;
    for (int i = 0; i < 8; ++i) {
        surface.positions.push_back({(i & 1) != 0 ? half.x : -half.x, (i & 2) != 0 ? half.y : -half.y, (i & 4) != 0 ? half.z : -half.z});
    }
    for (const std::array<std::uint32_t, 4>& face : {std::array<std::uint32_t, 4>{0, 1, 3, 2},
                                                     {4, 5, 7, 6},
                                                     {0, 1, 5, 4},
                                                     {2, 3, 7, 6},
                                                     {0, 2, 6, 4},
                                                     {1, 3, 7, 5}}) {
        surface.triangles.push_back({face[0], face[1], face[2]});
        surface.triangles.push_back({face[0], face[2], face[3]});
    }
    surface.regions.assign(surface.triangles.size(), 0);
    return surface;
}

C::HitShape BallAt(const Math::Vec3& at, const float radius, const std::uint8_t part) {
    C::HitShape shape;
    shape.part = static_cast<sim::HitPart>(part);
    shape.a = at;
    shape.b = at;
    shape.radius = radius;
    return shape;
}

// A share of an area of at least half a metre across, in squares of a centimetre: the outline's squares are off by less.
constexpr double kShareTolerance = 0.01;
void CheckShare(const char* what, const AreaCount& count, const double expected) {
    CHECK_MESSAGE(std::abs(count.Share() - expected) <= kShareTolerance, "[pvp-hitbox-measure] " << what << ": " << count.Share() << ", not " << expected);
}

} // namespace

TEST_CASE("world: the hitbox coverage of a known surface and known shapes is their areas' (pvp-hitbox-fit)") {
    constexpr double kPi = std::numbers::pi;
    const PosedSurface cube = BoxSurface({0.5F, 0.5F, 0.5F});

    // A ball that touches the cube's sides: none of it outside, and the corners of the face left out.
    const std::array inside{BallAt({0, 0, 0}, 0.5F, 1)};
    const Coverage front = MeasureCoverage(cube, inside, {}, kSquare);
    CheckShare("a ball inside, outside the model", front.shapes, 0.0);
    CheckShare("a ball inside, the model without it", front.model, 1.0 - kPi / 4.0);
    CHECK(front.regions.at(0).missed == front.model.missed);

    // Its middle on the cube's side: half of it outside.
    const std::array edge{BallAt({0.5F, 0, 0}, 0.4F, 1)};
    CheckShare("a ball over the edge", MeasureCoverage(cube, edge, {}, kSquare).shapes, 0.5);
    // Seen along the side it is on, it is in front of the cube.
    CheckShare("a ball over the edge, from that side", MeasureCoverage(cube, edge, {90.0F, 0.0F}, kSquare).shapes, 0.0);

    // Every shape counts, the last too, and a part counts its own.
    const std::array both{BallAt({0, 0, 0}, 0.4F, 1), BallAt({2, 0, 0}, 0.4F, 2)};
    const Coverage two = MeasureCoverage(cube, both, {}, kSquare);
    CheckShare("a ball beside the cube, of both", two.shapes, 0.5);
    CheckShare("the part inside", two.parts.at(1), 0.0);
    CheckShare("the part beside", two.parts.at(2), 1.0);

    // A capsule across the view and one along it: a stadium and a disc.
    C::HitShape across = BallAt({-0.2F, 0, 0}, 0.2F, 1);
    across.b = {0.2F, 0, 0};
    CheckShare("a capsule across", MeasureCoverage(cube, std::array{across}, {}, kSquare).model, 1.0 - (0.4 * 0.4 + kPi * 0.04));
    CheckShare("a capsule along the view", MeasureCoverage(cube, std::array{across}, {90.0F, 0.0F}, kSquare).model, 1.0 - kPi * 0.04);

    // Looking down on a flat box shows its top: its height by the cosine, its depth by the sine.
    const PosedSurface slab = BoxSurface({0.5F, 0.05F, 0.5F});
    const Coverage flat = MeasureCoverage(slab, {}, {0.0F, 20.0F}, kSquare);
    const double area = static_cast<double>(flat.model.all) * kSquare * kSquare;
    const double down = 20.0 * kPi / 180.0;
    CHECK_MESSAGE(std::abs(area - (0.1 * std::cos(down) + std::sin(down))) <= kShareTolerance, "[pvp-hitbox-measure] looking down: " << area);
}

TEST_CASE("world: the players' hit shapes stay inside the model and cover it, in every stance (pvp-hitbox-fit)") {
    const C::CharacterDefinition& kind = ShippedContent()->characters.Player();
    const C::CharacterRig& rig = *kind.rig;
    for (const RegionRoot& root : kRegionRoots) REQUIRE_MESSAGE(rig.body->FindNode(root.node).has_value(), "the body has no node " << root.node);
    const std::vector<std::size_t> regions = RegionsOfNodes(*rig.body, kRegionRoots, kTorso);

    Coverage total;
    double worst = 0.0;
    std::string worstAt;
    for (const Stance& stance : Stances(rig.rules)) {
        C::BodyPoser poser = C::MakeBodyPoser(rig);
        GYO::Engine::Animation::LayerFades fades;
        std::vector<Math::Matrix4> modelSpace;
        C::ResolveBody(rig, stance.locomotion, stance.input, fades, poser);
        C::PoseBody(rig, poser, modelSpace);
        const PosedSurface surface = SkinSurface(*rig.body, modelSpace, C::BodyToWorld(rig, {0, 0, 0}, 0.0F), regions);
        const std::vector<C::HitShape> shapes = C::PlaceHitShapes(kind, modelSpace, {0, 0, 0}, 0.0F);

        Coverage ofStance;
        for (const ViewAngles& view : Views()) {
            const Coverage seen = MeasureCoverage(surface, shapes, view, kSquare);
            if (seen.shapes.Share() > worst) {
                worst = seen.shapes.Share();
                worstAt = stance.name + ", yaw " + std::to_string(view.yaw) + ", down " + std::to_string(view.down);
            }
            ofStance += seen;
        }
        MESSAGE(stance.name << ": outside the model " << 100.0 * ofStance.shapes.Share() << " %, without a shape " << 100.0 * ofStance.model.Share() << " %");
        total += ofStance;
    }

    REQUIRE(total.shapes.all > 0);
    REQUIRE(total.model.all > 0);
    CHECK_MESSAGE(total.shapes.Share() <= kMostOutside, "[pvp-hitbox-outside] " << 100.0 * total.shapes.Share() << " % of the shapes is outside the model");
    CHECK_MESSAGE(worst <= kMostOutsideInAView, "[pvp-hitbox-outside-view] " << 100.0 * worst << " % at " << worstAt);
    CHECK_MESSAGE(total.model.Share() <= kMostUncovered, "[pvp-hitbox-uncovered] " << 100.0 * total.model.Share() << " % of the model has no shape");
    for (std::size_t r = 0; r < kRegionCount; ++r) {
        REQUIRE_MESSAGE(total.regions.contains(r), "nothing of the model is " << kRegionLimits[r].name);
        const double uncovered = total.regions.at(r).Share();
        CHECK_MESSAGE(uncovered <= kRegionLimits[r].mostUncovered, "[pvp-hitbox-uncovered-region] " << kRegionLimits[r].name << ": " << 100.0 * uncovered << " %");
    }
}
