// The portal Module (docs/architecture/target/v2/portal.zh-Hant.md, Design Invariants PT-1 to PT-4): where a point, a
// direction and a turn come out, what goes through an opening, and what is refused. Each CHECK carries a tag in brackets
// ("[pt-...]"): the mutants expect it (tests/common/portal/mutations.json).
#include <doctest/doctest.h>

#include <array>
#include <cmath>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "engine/entity_ids/EntityIdsModule.hpp"
#include "engine/kernel/Kernel.hpp"
#include "engine/math/scalar/Angle.hpp"
#include "engine/orchestration/Orchestration.hpp"
#include "engine/portal/Portal.hpp"
#include "engine/portal/PortalModule.hpp"
#include "engine/transform/TransformModule.hpp"

namespace K = GYO::Kernel;
namespace M = GYO::Engine::Math;
namespace O = GYO::Engine::Orchestration;
namespace P = GYO::Engine::Portal;
namespace T = GYO::Engine::Transform;

namespace {

M::Quaternion Turned(const float yaw) { return M::MakeQuaternionFromAxisAngle({0.0F, 1.0F, 0.0F}, yaw); }

T::Transform At(const M::Vec3 position, const float yaw = 0.0F) {
    T::Transform t;
    t.translation = position;
    t.rotation = Turned(yaw);
    return t;
}

P::Portal Door(const K::EntityId other = 0) { return {other, 0.9F, 2.1F}; }

P::Opening OpeningAt(const M::Vec3 position, const float yaw = 0.0F) {
    auto opening = P::OpeningOf(Door(), At(position, yaw));
    REQUIRE(static_cast<bool>(opening));
    return *opening;
}

P::Passage Between(const P::Opening& from, const P::Opening& to) {
    auto passage = P::PassageOf(from, to);
    REQUIRE(static_cast<bool>(passage));
    return *passage;
}

bool Near(const M::Vec3 a, const M::Vec3 b, const float within = 1.0e-4F) { return M::Length(a - b) <= within; }

constexpr std::array<float, 6> kYaws{0.0F, 0.3F, M::HalfPi, 2.8F, M::Pi, -2.0F};

} // namespace

TEST_CASE("portal: a point, a direction and a turn come out of the other opening as they went into this one") {
    // A shell facing +Z at the map's middle, a room's door facing +X.
    const P::Passage in = Between(OpeningAt({10.0F, 1.0F, 5.0F}), OpeningAt({300.0F, 0.0F, 0.0F}, M::HalfPi));
    CHECK_MESSAGE(Near(in.Point({10.0F, 1.0F, 5.0F}), {300.0F, 0.0F, 0.0F}), "[pt-point] the opening's origin to the other's");
    CHECK_MESSAGE(Near(in.Point({10.0F, 2.5F, 4.0F}), {301.0F, 1.5F, 0.0F}), "[pt-point-behind] 1 m behind the opening is 1 m in front of the other, as high");
    // Facing the opening (-Z), the right hand side is -X; coming out facing +X it is -Z.
    CHECK_MESSAGE(Near(in.Point({9.8F, 1.0F, 5.0F}), {300.0F, 0.0F, -0.2F}), "[pt-point-side] what is on the right stays on the right");
    CHECK_MESSAGE(Near(in.Vector({0.0F, 0.0F, -3.0F}), {3.0F, 0.0F, 0.0F}), "[pt-vector] into this one is out of the other, as fast");
    CHECK_MESSAGE(Near(in.Vector({0.0F, -2.0F, 0.0F}), {0.0F, -2.0F, 0.0F}), "[pt-vector-up] falling stays falling");
}

TEST_CASE("portal: there and back is where it was, whatever way the two face") {
    for (const float a : kYaws) {
        for (const float b : kYaws) {
            CAPTURE(a);
            CAPTURE(b);
            const P::Opening from = OpeningAt({3.0F, -1.0F, 7.0F}, a);
            const P::Opening to = OpeningAt({250.0F, 4.0F, -60.0F}, b);
            const P::Passage there = Between(from, to);
            const P::Passage back = Between(to, from);
            const M::Vec3 point{3.4F, 0.2F, 8.5F};
            CHECK_MESSAGE(Near(back.Point(there.Point(point)), point), "[pt-round-point] the point");
            const M::Vec3 way{0.6F, -0.3F, 0.5F};
            CHECK_MESSAGE(Near(back.Vector(there.Vector(way)), way, 1.0e-6F), "[pt-round-vector] the direction");
            CHECK_MESSAGE(std::abs(M::WrapRadians(there.Yaw() + back.Yaw())) < 1.0e-5F, "[pt-round-yaw] the turn");
            // A yaw, a rotation and a direction are turned alike.
            const float yaw = 0.7F;
            const M::Vec3 ahead = M::Rotate(Turned(yaw), {0.0F, 0.0F, 1.0F});
            CHECK_MESSAGE(Near(M::Rotate(Turned(yaw + there.Yaw()), {0.0F, 0.0F, 1.0F}), there.Vector(ahead), 1.0e-5F), "[pt-yaw-is-vector] a yaw");
            // One that looks down and leans, as a camera's: turns about +Y alone would come out right in either order.
            const M::Quaternion looking = M::Multiply(Turned(yaw), M::Multiply(M::MakeQuaternionFromAxisAngle({1.0F, 0.0F, 0.0F}, 0.4F),
                                                                              M::MakeQuaternionFromAxisAngle({0.0F, 0.0F, 1.0F}, 0.2F)));
            for (const M::Vec3 axis : {M::Vec3{0.0F, 0.0F, 1.0F}, M::Vec3{0.0F, 1.0F, 0.0F}}) {
                CHECK_MESSAGE(Near(M::Rotate(there.Rotation(looking), axis), there.Vector(M::Rotate(looking, axis)), 1.0e-5F),
                              "[pt-rotation-is-vector] a rotation");
            }
        }
    }
}

TEST_CASE("portal: a yaw is wrapped into one turn") {
    for (const float a : kYaws) {
        for (const float b : kYaws) {
            const float yaw = Between(OpeningAt({}, a), OpeningAt({}, b)).Yaw();
            CHECK_MESSAGE((yaw >= -M::Pi && yaw <= M::Pi), "[pt-yaw-wrapped]");
        }
    }
}

TEST_CASE("portal: a step goes through the opening from the front, within its edges, and at any speed") {
    const P::Opening opening = OpeningAt({2.0F, 1.0F, 3.0F}, M::HalfPi);
    // In the opening's own directions: right along its width, up, out of it.
    const auto at = [&](const float x, const float y, const float z) { return opening.position + M::Rotate(opening.rotation, {x, y, z}); };
    const auto crosses = [&](const M::Vec3 a, const M::Vec3 b) { return P::Crosses(opening, a, b); };

    const std::optional<float> through = crosses(at(0.0F, 1.0F, 0.3F), at(0.0F, 1.0F, -0.1F));
    REQUIRE_MESSAGE(through.has_value(), "[pt-cross] in from the front");
    CHECK_MESSAGE(*through == doctest::Approx(0.75F), "[pt-cross-where] where on the way");
    CHECK_MESSAGE(!crosses(at(0.0F, 1.0F, -0.1F), at(0.0F, 1.0F, 0.3F)), "[pt-cross-back] not from behind");
    CHECK_MESSAGE(!crosses(at(0.0F, 1.0F, 0.3F), at(0.0F, 1.0F, 0.1F)), "[pt-cross-short] not short of it");
    CHECK_MESSAGE(!crosses(at(0.0F, 1.0F, -0.1F), at(0.0F, 1.0F, -0.4F)), "[pt-cross-behind] not on the way behind it");

    CHECK_MESSAGE(crosses(at(0.44F, 1.0F, 0.1F), at(0.44F, 1.0F, -0.1F)).has_value(), "[pt-cross-inside-edge] just inside the right edge");
    CHECK_MESSAGE(!crosses(at(0.46F, 1.0F, 0.1F), at(0.46F, 1.0F, -0.1F)), "[pt-cross-right] beside it on the right");
    CHECK_MESSAGE(!crosses(at(-0.46F, 1.0F, 0.1F), at(-0.46F, 1.0F, -0.1F)), "[pt-cross-left] on the left");
    CHECK_MESSAGE(!crosses(at(0.0F, 2.11F, 0.1F), at(0.0F, 2.11F, -0.1F)), "[pt-cross-over] over it");
    CHECK_MESSAGE(crosses(at(0.0F, 2.09F, 0.1F), at(0.0F, 2.09F, -0.1F)).has_value(), "[pt-cross-top] just under the top");
    CHECK_MESSAGE(!crosses(at(0.0F, -0.01F, 0.1F), at(0.0F, -0.01F, -0.1F)), "[pt-cross-under] under it");
    CHECK_MESSAGE(crosses(at(0.0F, 0.01F, 0.1F), at(0.0F, 0.01F, -0.1F)).has_value(), "[pt-cross-foot] just over the foot");
    // It is where the way meets the plane that counts, not where it starts or ends.
    CHECK_MESSAGE(!crosses(at(0.0F, 1.0F, 0.1F), at(2.0F, 1.0F, -0.1F)), "[pt-cross-slant-out] a slant that meets the plane beside it");
    CHECK_MESSAGE(crosses(at(1.0F, 1.0F, 1.0F), at(-1.0F, 1.0F, -1.0F)).has_value(), "[pt-cross-slant-in] and one that meets it within");

    CHECK_MESSAGE(crosses(at(0.0F, 1.0F, 500.0F), at(0.0F, 1.0F, -500.0F)).has_value(), "[pt-cross-long] a very long step");
    CHECK_MESSAGE(!crosses(at(0.0F, 1.0F, std::numeric_limits<float>::quiet_NaN()), at(0.0F, 1.0F, -1.0F)), "[pt-cross-nan] no number, no crossing");
    CHECK_MESSAGE(!crosses(at(0.0F, 1.0F, 1.0F), at(0.0F, 1.0F, -std::numeric_limits<float>::quiet_NaN())), "[pt-cross-nan-end] nor to none");
}

TEST_CASE("portal: a step that ends on the plane goes through with the next, once") {
    const P::Opening opening = OpeningAt({0.0F, 0.0F, 0.0F});
    const M::Vec3 on{0.0F, 1.0F, 0.0F};
    CHECK_MESSAGE(!P::Crosses(opening, {0.0F, 1.0F, 0.2F}, on), "[pt-on-plane] on the plane is not through");
    CHECK_MESSAGE(P::Crosses(opening, on, {0.0F, 1.0F, -0.1F}) == std::optional<float>(0.0F), "[pt-from-plane] on from there is, at once");
    CHECK_MESSAGE(!P::Crosses(opening, on, {0.0F, 1.0F, 0.2F}), "[pt-from-plane-back] back from there is not");
    CHECK_MESSAGE(!P::Crosses(opening, on, on), "[pt-from-plane-still] nor is standing there");
}

TEST_CASE("portal: walking on step by step goes through once, there and, turned round, back") {
    const P::Opening shell = OpeningAt({10.0F, 0.0F, 9.2F}, 0.3F);
    const P::Opening room = OpeningAt({400.0F, 0.0F, 0.0F}, 2.8F);
    const P::Passage in = Between(shell, room);
    const P::Passage out = Between(room, shell);
    // The body's middle, 1 m before the shell; 0.07 a step inwards.
    M::Vec3 at = shell.position + M::Vec3{0.0F, 0.9F, 0.0F} + P::OutwardOf(shell);
    M::Vec3 step = P::OutwardOf(shell) * -0.07F;
    int entered = 0;
    int left = 0;
    const auto walk = [&](const int steps) {
        for (int i = 0; i < steps; ++i) {
            const M::Vec3 next = at + step;
            const bool enters = P::Crosses(shell, at, next).has_value();
            const bool leaves = P::Crosses(room, at, next).has_value();
            entered += enters ? 1 : 0;
            left += leaves ? 1 : 0;
            at = enters ? in.Emerge(next) : (leaves ? out.Emerge(next) : next);
            step = enters ? in.Vector(step) : (leaves ? out.Vector(step) : step);
        }
    };
    walk(40);
    CHECK_MESSAGE((entered == 1 && left == 0), "[pt-walk-once] entered " << entered << ", left " << left);
    CHECK_MESSAGE(P::InFrontOf(room, at) == doctest::Approx(1.8F).epsilon(0.01), "[pt-walk-on] and walks on into the room");
    step = step * -1.0F;
    walk(40);
    CHECK_MESSAGE((entered == 1 && left == 1), "[pt-walk-back] entered " << entered << ", left " << left);
}

TEST_CASE("portal: what went through is in front of the other opening, wherever and however turned") {
    for (const float a : kYaws) {
        for (const float b : kYaws) {
            // Far from the World's origin, where a float is coarsest.
            const P::Opening from = OpeningAt({12.0F, 0.0F, -9.0F}, a);
            const P::Opening to = OpeningAt({1503.3F, 0.0F, -2711.7F}, b);
            const P::Passage passage = Between(from, to);
            for (const float past : {0.0F, 1.0e-7F, 1.0e-5F, 0.3F}) {
                CAPTURE(a);
                CAPTURE(b);
                CAPTURE(past);
                const M::Vec3 out = passage.Emerge(from.position + M::Rotate(from.rotation, {0.3F, 1.0F, -past}));
                CHECK_MESSAGE(P::InFrontOf(to, out) >= 0.0F, "[pt-emerge-front] never behind it");
                CHECK_MESSAGE(P::InFrontOf(to, out) <= past + 0.01F, "[pt-emerge-near] and no further than it went");
                // One step back the way it came goes through again.
                CHECK_MESSAGE(P::Crosses(to, out, out - P::OutwardOf(to) * (past + 0.1F)).has_value(), "[pt-emerge-back] back again");
            }
        }
    }
    const P::Passage plain = Between(OpeningAt({}), OpeningAt({100.0F, 0.0F, 0.0F}));
    const M::Vec3 deep{0.1F, 1.0F, -0.25F};
    CHECK_MESSAGE(Near(plain.Emerge(deep), plain.Point(deep), 0.0F), "[pt-emerge-untouched] a point in front already is left as it is");
}

TEST_CASE("portal: a ray goes into the first opening on its way, within its range") {
    const std::vector<P::Opening> openings{OpeningAt({0.0F, 0.0F, -8.0F}), OpeningAt({0.0F, 0.0F, -3.0F}), OpeningAt({0.0F, 0.0F, -1.0F}, M::Pi),
                                           OpeningAt({5.0F, 0.0F, -2.0F}), OpeningAt({0.0F, 0.0F, -3.0F})};
    const M::Vec3 eye{0.0F, 1.0F, 0.0F};
    // A direction 2 long: the distances are the World's.
    const auto hit = P::NearestPortal(openings, {eye, {0.0F, 0.0F, -2.0F}}, 100.0F);
    REQUIRE_MESSAGE(hit.has_value(), "[pt-ray] there is one");
    CHECK_MESSAGE(hit->index == 1, "[pt-ray-nearest] the nearest that faces it, the first given of two as near");
    CHECK_MESSAGE(hit->distance == doctest::Approx(3.0F), "[pt-ray-distance] in the World's units");
    CHECK_MESSAGE(!P::NearestPortal(openings, {eye, {0.0F, 0.0F, -2.0F}}, 2.9F), "[pt-ray-range] none within a shorter range");
    CHECK_MESSAGE(P::NearestPortal(openings, {eye, {0.0F, 0.0F, -2.0F}}, 3.1F).has_value(), "[pt-ray-range-in] one within a longer");
    CHECK_MESSAGE(!P::NearestPortal(openings, {eye, {0.0F, 1.0F, 0.0F}}, 100.0F), "[pt-ray-miss] none that way");
    CHECK_MESSAGE(!P::NearestPortal(openings, {eye, {}}, 100.0F), "[pt-ray-no-direction] a direction of no length has none");
    const float forever = std::numeric_limits<float>::infinity();
    const auto far = P::NearestPortal(openings, {eye, {0.0F, 0.0F, -1.0F}}, forever);
    CHECK_MESSAGE((far && far->index == 1 && far->distance == doctest::Approx(3.0F)), "[pt-ray-forever] a range without end");
    // Behind the ray's origin: one that faces it, met going backwards.
    CHECK_MESSAGE(!P::NearestPortal(openings, {eye, {0.0F, 0.0F, 1.0F}}, forever), "[pt-ray-backwards] none behind");
    CHECK_MESSAGE(!P::NearestPortal(openings, {eye, {0.0F, 0.0F, 1.0F}}, -100.0F), "[pt-ray-range-below] nor with a range below 0");
    CHECK_MESSAGE(!P::NearestPortal(openings, {eye, {0.0F, 0.0F, -1.0F}}, std::numeric_limits<float>::quiet_NaN()),
                  "[pt-ray-range-nan] nor within no number");
    CHECK_MESSAGE(!P::NearestPortal({}, {eye, {0.0F, 0.0F, -1.0F}}, 100.0F), "[pt-ray-empty] no openings");
}

TEST_CASE("portal: a portal that cannot be one is refused with the reason") {
    const auto code = [](const P::Portal& portal, const T::Transform& at) -> std::optional<P::PortalErrorCode> {
        auto opening = P::OpeningOf(portal, at);
        if (opening) return std::nullopt;
        return opening.error().code;
    };
    const std::optional<P::PortalErrorCode> invalid = P::PortalErrorCode::InvalidPortal;
    CHECK_MESSAGE(!code(Door(), At({1.0F, 2.0F, 3.0F}, 2.0F)), "[pt-valid] upright, of a size");
    CHECK_MESSAGE(code({0, 0.0F, 2.0F}, At({})) == invalid, "[pt-width] no width");
    CHECK_MESSAGE(code({0, 1.0F, -2.0F}, At({})) == invalid, "[pt-height] a height below 0");
    CHECK_MESSAGE(code({0, std::numeric_limits<float>::infinity(), 2.0F}, At({})) == invalid, "[pt-width-finite] no end to its width");
    CHECK_MESSAGE(code({0, 1.0F, std::numeric_limits<float>::infinity()}, At({})) == invalid, "[pt-height-finite] nor to its height");
    CHECK_MESSAGE(code(Door(), At({0.0F, std::numeric_limits<float>::quiet_NaN(), 0.0F})) == invalid, "[pt-position] no place");
    T::Transform t;
    t.rotation = M::MakeQuaternionFromAxisAngle({1.0F, 0.0F, 0.0F}, 0.01F);
    CHECK_MESSAGE(code(Door(), t) == invalid, "[pt-pitched] leaning back");
    t.rotation = M::MakeQuaternionFromAxisAngle({0.0F, 0.0F, 1.0F}, 0.01F);
    CHECK_MESSAGE(code(Door(), t) == invalid, "[pt-rolled] leaning aside");
    t.rotation = {0.0F, 0.0F, 0.0F, 0.0F};
    CHECK_MESSAGE(code(Door(), t) == invalid, "[pt-no-rotation] no rotation at all");
    for (const M::Vec3 scale : {M::Vec3{2.0F, 1.0F, 1.0F}, M::Vec3{1.0F, 2.0F, 1.0F}, M::Vec3{1.0F, 1.0F, 2.0F}}) {
        t = {};
        t.scale = scale;
        CHECK_MESSAGE(code(Door(), t) == invalid, "[pt-scaled] scaled");
    }
    P::Opening wide = OpeningAt({});
    wide.width = 1.0F;
    P::Opening tall = OpeningAt({});
    tall.height = 3.0F;
    for (const P::Opening& other : {wide, tall}) {
        const auto passage = P::PassageOf(OpeningAt({}), other);
        REQUIRE_MESSAGE(!passage, "[pt-sizes] two sizes");
        CHECK_MESSAGE(passage.error().code == P::PortalErrorCode::SizesDiffer, "[pt-sizes-code]");
    }
}

namespace {

// What PassageFrom said of each portal in the last frame: the way's end, or the reason there is none.
struct Asked final {
    K::EntityId portal = 0;
    std::optional<P::PortalErrorCode> refused;
    M::Vec3 to{};
    std::string which;
};
std::vector<Asked> asked;
constexpr K::EntityId kLastAsked = 9;

K::SystemResult Ask(P::Portals portals) {
    asked.clear();
    for (K::EntityId id = 1; id <= kLastAsked; ++id) {
        const auto passage = P::PassageFrom(portals, id);
        asked.push_back(passage ? Asked{id, std::nullopt, passage->to.position, {}} : Asked{id, passage.error().code, {}, passage.error().detail});
    }
    return {};
}

template <class Unit>
void Add(O::RegisteredUnits& units, std::string name, std::vector<std::string> depends = {}) {
    O::RegisterRow row;
    row.name = name;
    row.kind = O::UnitKind::Module;
    row.libraryOnly = false;
    row.depends = std::move(depends);
    units.rows.push_back(std::move(row));
    units.modules.push_back({std::move(name), std::make_unique<Unit>()});
}

} // namespace

TEST_CASE("portal: a World's portal leads to its other, or says why not; no camera and no drawing in the World") {
    O::RegisteredUnits units;
    Add<GYO::Engine::EntityIds::EntityIdsModule>(units, "entity_ids");
    Add<T::TransformModule>(units, "transform");
    Add<P::PortalModule>(units, "portal", {"transform"});
    O::ProductDescription d;
    d.name = "doors";
    O::WorldDescription w;
    w.name = "Main";
    w.units = {"entity_ids", "transform", "portal"};
    w.build = [](O::WorldSetup& setup) {
        K::SystemOptions o;
        o.name = "TestAsk";
        K::Mount m;
        m.schedule = std::string(O::DefaultSchedules::frame);
        m.stage = std::string(O::DefaultSchedules::postUpdate);
        o.mounts.push_back(std::move(m));
        setup.Registrar().AddSystem<&Ask>(std::move(o));
    };
    d.worlds.push_back(std::move(w));
    auto built = O::Product::Build(std::move(d), std::move(units));
    REQUIRE_MESSAGE(static_cast<bool>(built), (built ? std::string() : built.error().detail));
    K::World& world = (*built)->World("Main").GetWorld();
    const auto put = [&](const K::EntityId id, const P::Portal& portal, const M::Vec3 position) {
        world.Insert(id, portal);
        world.Insert(id, At(position));
    };
    put(1, Door(2), {1.0F, 0.0F, 0.0F});
    put(2, Door(1), {2.0F, 0.0F, 0.0F});
    put(3, Door(3), {3.0F, 0.0F, 0.0F});
    put(4, Door(6), {4.0F, 0.0F, 0.0F});
    put(5, {1, 3.0F, 2.1F}, {5.0F, 0.0F, 0.0F});
    // 6: a Transform and no Portal.
    world.Insert(6, At({6.0F, 0.0F, 0.0F}));
    // 7: under a parent, where its Transform is no place in the World; 8 leads to it.
    put(7, Door(1), {7.0F, 0.0F, 0.0F});
    world.Insert(7, K::ChildOf{6});
    put(8, Door(7), {8.0F, 0.0F, 0.0F});
    put(9, {}, {9.0F, 0.0F, 0.0F});
    auto ran = (*built)->RunFrame();
    REQUIRE_MESSAGE(static_cast<bool>(ran), (ran ? std::string() : ran.error().message));
    REQUIRE(asked.size() == kLastAsked);
    CHECK_MESSAGE((!asked[0].refused && Near(asked[0].to, {2.0F, 0.0F, 0.0F})), "[pt-world] 1 leads to 2");
    CHECK_MESSAGE((!asked[1].refused && Near(asked[1].to, {1.0F, 0.0F, 0.0F})), "[pt-world-back] and 2 to 1");
    CHECK_MESSAGE(asked[2].refused == P::PortalErrorCode::NoOther, "[pt-world-self] not to itself");
    CHECK_MESSAGE(asked[3].refused == P::PortalErrorCode::NoOther, "[pt-world-no-other] nor to what is no portal");
    CHECK_MESSAGE(asked[4].refused == P::PortalErrorCode::SizesDiffer, "[pt-world-sizes] nor to one of another size");
    CHECK_MESSAGE(asked[5].refused == P::PortalErrorCode::InvalidPortal, "[pt-world-none] what is no portal leads nowhere");
    CHECK_MESSAGE(asked[6].refused == P::PortalErrorCode::InvalidPortal, "[pt-world-parent] nor what has a parent");
    CHECK_MESSAGE(asked[7].refused == P::PortalErrorCode::NoOther, "[pt-world-other-parent] nor to what has one");
    CHECK_MESSAGE(asked[8].refused == P::PortalErrorCode::NoOther, "[pt-world-unset] one whose other was never set leads nowhere");

    T::Transform leaning = At({2.0F, 0.0F, 0.0F});
    leaning.rotation = M::MakeQuaternionFromAxisAngle({1.0F, 0.0F, 0.0F}, 0.5F);
    world.Insert(2, leaning);
    REQUIRE(static_cast<bool>((*built)->RunFrame()));
    CHECK_MESSAGE(asked[0].refused == P::PortalErrorCode::InvalidPortal, "[pt-world-other-invalid] the other has to be one too");
    CHECK_MESSAGE((asked[0].which == "entity 2" && asked[1].which == "entity 2"), "[pt-world-which] told which of the two: " << asked[0].which);
    CHECK_MESSAGE(asked[1].refused == P::PortalErrorCode::InvalidPortal, "[pt-world-invalid]");
}
