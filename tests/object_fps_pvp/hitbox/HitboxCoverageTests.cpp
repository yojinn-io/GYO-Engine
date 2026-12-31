// The players' hit shapes stay inside the drawn model and leave little of it out (pvp-hitbox-fit declaration, section
// 9): what a shot passes beside does not hurt, and what it is seen to hit does. The measure itself is held to surfaces
// and shapes whose areas are known.
#include <doctest/doctest.h>

#include "HitboxCoverage.hpp"
#include "PoseCases.hpp"
#include "WorldTestSupport.hpp"

#include "object_fps_pvp/character/CharacterRig.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <numbers>
#include <string>
#include <vector>

using namespace object_fps_pvp::test;
namespace sim = object_fps_pvp::sim;
namespace C = object_fps_pvp::character;

namespace {

constexpr float kSquare = 0.01F;

// --- The shipped character's limits (the declaration's table) ---------------------------------------------------------

// Of the shapes' area, and of each part's own: outside the model over all the stances and views; and of them all in the
// worst single view.
constexpr double kMostOutside = 0.02;
constexpr double kMostOutsideInAView = 0.04;
// Of the model's area: without a shape. It keeps the shapes from being shrunk to nothing.
constexpr double kMostUncovered = 0.20;
// Of what is seen of a region and strikes: what strikes another part, for that part's damage (a hand before the chest is
// seen as a hand; of the torso the shapes before pvp-hitbox-fit had 24 %).
constexpr double kMostStruckAsAnother = 0.20;

enum Region : std::size_t { kHead, kTorso, kArm, kHand, kLeg, kFoot, kRegionCount };
struct RegionLimit final {
    const char* name;
    // The part a shot at it is to strike.
    const char* part;
    // Of the region's own area: a whole limb without a shape is little of the body's.
    double mostUncovered;
};
constexpr std::array<RegionLimit, kRegionCount> kRegionLimits{{{"head", "head", 0.35},
                                                                {"torso", "body", 0.20},
                                                                {"arm", "arm", 0.20},
                                                                {"hand", "arm", 0.30},
                                                                {"leg", "leg", 0.25},
                                                                {"foot", "leg", 0.45}}};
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

// Standing, walking, running, crouched, in the air, reloading, aiming up and down, and without a gun (PoseCases.hpp).
constexpr std::array<const char*, 11> kStances{"idle/patchwood_ak/0",          "walk/patchwood_ak/0", "jog/nailer_v2/0",
                                              "crouch_move/patchwood_ak/1",   "jump_airborne/patchwood_ak/0", "reload/nailer_v2/0",
                                              "aim_up/patchwood_ak/0",        "aim_down/patchwood_ak/0",      "aim_down/patchwood_ak/1",
                                              "idle/fists/0",                 "walk/character/0"};

// --- Surfaces of known areas ------------------------------------------------------------------------------------------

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

    // Of two that overlap in the view, the nearer is struck: from the front the one before the middle, from behind the other.
    const std::array before{BallAt({0, 0, 0.4F}, 0.2F, 1), BallAt({0, 0, -0.4F}, 0.2F, 2)};
    CheckShare("struck from the front, not the nearer", MeasureCoverage(cube, before, {}, kSquare).StruckOtherThan(2, 0), 0.0);
    CheckShare("struck from behind, not the nearer", MeasureCoverage(cube, before, {180.0F, 0.0F}, kSquare).StruckOtherThan(1, 0), 0.0);
    // So is the nearer surface seen: the cube's front made a region of its own.
    PosedSurface faced = cube;
    for (std::size_t t = 0; t < faced.triangles.size(); ++t) {
        const auto corners = faced.Corners(t);
        if (std::all_of(corners.begin(), corners.end(), [](const Math::Vec3& p) { return p.z < 0.0F; })) faced.regions[t] = 1;
    }
    CHECK_MESSAGE(MeasureCoverage(faced, inside, {}, kSquare).StruckOtherThan(1, 0).all == 0, "[pvp-hitbox-measure] the far side is not seen");
    CHECK_MESSAGE(MeasureCoverage(faced, inside, {}, kSquare).StruckOtherThan(1, 1).all > 0, "[pvp-hitbox-measure] the near side is");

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
    // As shipped: whoever makes the player taller has the shapes to make taller too.
    const C::CharacterDefinition& kind = ContentAsShipped()->characters.Player();
    const C::CharacterRig& rig = *kind.rig;
    for (const RegionRoot& root : kRegionRoots) REQUIRE_MESSAGE(rig.body->FindNode(root.node).has_value(), "the body has no node " << root.node);
    const std::vector<std::size_t> regions = RegionsOfNodes(*rig.body, kRegionRoots, kTorso);

    Coverage total;
    double worst = 0.0;
    std::string worstAt;
    for (const PoseCase& stance : CasesNamed(kStances)) {
        const std::vector<Math::Matrix4> modelSpace = PoseOf(rig, stance);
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
    for (const sim::BodyPart& part : kind.parts.list) {
        const AreaCount& of = total.parts.at(static_cast<std::size_t>(kind.parts.Named(part.name)));
        CHECK_MESSAGE(of.Share() <= kMostOutside, "[pvp-hitbox-outside-part] " << part.name << ": " << 100.0 * of.Share() << " %");
    }
    for (std::size_t r = 0; r < kRegionCount; ++r) {
        REQUIRE_MESSAGE(total.regions.contains(r), "nothing of the model is " << std::string(kRegionLimits[r].name));
        const double uncovered = total.regions.at(r).Share();
        CHECK_MESSAGE(uncovered <= kRegionLimits[r].mostUncovered, "[pvp-hitbox-uncovered-region] " << std::string(kRegionLimits[r].name) << ": " << 100.0 * uncovered << " %");
        const double another = total.StruckOtherThan(static_cast<std::size_t>(PartNamed(kRegionLimits[r].part)), r).Share();
        MESSAGE(std::string(kRegionLimits[r].name) << ": strikes another part " << 100.0 * another << " %");
        CHECK_MESSAGE(another <= kMostStruckAsAnother, "[pvp-hitbox-struck-part] " << std::string(kRegionLimits[r].name) << ": " << 100.0 * another << " %");
    }
}
