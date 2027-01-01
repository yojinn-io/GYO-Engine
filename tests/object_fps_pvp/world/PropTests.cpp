// The props of a scene (world/Props.hpp; pvp-props declaration 10), from outside: a body, a shot and a fall meet the model where
// it is drawn; many are one collider and answer as each of them would; and both ends have the same of one scene.
#include <doctest/doctest.h>

#include "PropSupport.hpp"

#include "engine/math/linear/Matrix4.hpp"
#include "engine/math/linear/Quaternion.hpp"
#include "engine/model/ModelData.hpp"
#include "engine/physics_3d/Collider.hpp"
#include "engine/physics_3d/Queries.hpp"
#include "engine/transform/Transform.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <limits>
#include <map>
#include <numbers>
#include <random>
#include <string>
#include <utility>
#include <vector>

namespace {

using namespace object_fps_pvp::test;
namespace sim = object_fps_pvp::sim;
namespace P = GYO::Engine::Physics3d;

constexpr float kQuarter = 0.5F * std::numbers::pi_v<float>;
constexpr float kOdd = 37.0F * std::numbers::pi_v<float> / 180.0F;

struct PropMatch : PlayedMatch {
    explicit PropMatch(const std::string& objects, const PW::PropModels& models = PW::PropModelsUnder(PVP_CONTENT_ROOT))
        : PlayedMatch(FurnishedWith(objects, BareArena(), models), 0, BareArena()) {}
    // One input held for a number of steps, the body after each.
    std::vector<PW::PlayerBody> Walk(const K::EntityId id, const PW::PlayerInput& input, const int steps) {
        std::vector<PW::PlayerBody> bodies;
        for (int i = 0; i < steps; ++i) {
            Steer(id, input);
            Run(1);
            bodies.push_back(Body(id));
        }
        return bodies;
    }
    // From the middle of the arena's near side straight on (+Z): how far it comes.
    float Reach(const bool crouched) {
        const K::EntityId id = AddPlayer({5.0F, 0.0F, 5.0F});
        PW::PlayerInput input{.forward = 1.0F, .present = 1};
        input.Hold(PW::kHoldCrouch, crouched);
        return Walk(id, input, 200).back().feet.z;
    }
    PW::ShotRecord Fire(const Math::Vec3& at) {
        const K::EntityId id = AddPlayer({5.0F, 0.0F, 5.0F});
        Run(4);
        return FireSeeing(id, at, static_cast<double>(TickOf(World())));
    }
};

PW::SceneContent Linked(const std::string& objects, const PW::PropModels& models = PW::PropModelsUnder(PVP_CONTENT_ROOT)) {
    std::string error;
    auto scene = LinkedScene(*ShippedContent(), objects, BareArena(), error, models);
    REQUIRE_MESSAGE(scene.has_value(), error);
    return std::move(*scene);
}

// The numbers of a seed, the same on every platform (a distribution's are the library's own).
class Numbers final {
public:
    float Between(const float least, const float most) { return least + (most - least) * static_cast<float>(engine_() >> 8U) / 16777216.0F; }

private:
    std::mt19937 engine_{20261231U};
};

std::array<Math::Vec3, 8> CornersOf(const Math::Aabb& box, const Math::Vec3& at, const Math::Quaternion& rotation) {
    std::array<Math::Vec3, 8> corners;
    for (std::size_t i = 0; i < corners.size(); ++i) {
        const auto& [low, high] = box;
        corners[i] = at + Math::Rotate(rotation, {(i & 1U) != 0 ? high.x : low.x, (i & 2U) != 0 ? high.y : low.y, (i & 4U) != 0 ? high.z : low.z});
    }
    return corners;
}

} // namespace

TEST_CASE("world: props: a crate stops a body and holds one up; through a doorway and under a low top a body fits goes on") {
    const float radius = ShippedContent()->characters.Player().bodySize.radius;
    CHECK_MESSAGE(PropMatch(PropObject(2001, kCrate, {5.0F, 0.0F, 8.0F})).Reach(false) == doctest::Approx(7.5F - radius).epsilon(0.01), "[pvp-prop-stops]");
    {
        PropMatch match(PropObject(2001, kCrate, {5.0F, 0.0F, 8.0F}));
        const K::EntityId id = match.AddPlayer({5.0F, 1.5F, 8.0F});
        match.Run(60);
        CHECK_MESSAGE(match.Body(id).feet.y == doctest::Approx(1.0F).epsilon(0.02), "[pvp-prop-stand] " << match.Body(id).feet.y);
        CHECK_MESSAGE(match.Body(id).grounded == 1, "[pvp-prop-stand]");
    }
    const PW::PropModels models = Boxed({{"doorway", {{{-1.0F, 0.0F, -0.1F}, {-0.6F, 2.1F, 0.1F}}, {{0.6F, 0.0F, -0.1F}, {1.0F, 2.1F, 0.1F}}, {{-1.0F, 2.1F, -0.1F}, {1.0F, 2.5F, 0.1F}}}},
                                         {"low", {{{-1.0F, 1.3F, -0.5F}, {1.0F, 1.5F, 0.5F}}}}});
    CHECK_MESSAGE(PropMatch(PropObject(2001, "doorway", {5.0F, 0.0F, 8.0F}), models).Reach(false) > 9.0F, "[pvp-prop-doorway]");
    CHECK_MESSAGE(PropMatch(PropObject(2001, "low", {5.0F, 0.0F, 8.0F}), models).Reach(false) < 7.6F, "[pvp-prop-under] standing");
    CHECK_MESSAGE(PropMatch(PropObject(2001, "low", {5.0F, 0.0F, 8.0F}), models).Reach(true) > 9.0F, "[pvp-prop-under] crouched");
    CHECK_MESSAGE(PropMatch(PropObject(2001, kTable, {5.0F, 0.0F, 8.0F})).Reach(true) < 7.6F, "[pvp-prop-under] a table is too low");
}

TEST_CASE("world: props: a table's top stops a shot, and between its legs one goes on to the floor") {
    const float eye = ShippedContent()->characters.Player().bodySize.eyeHeight;
    PropMatch match(PropObject(2001, kTable, {5.0F, 0.0F, 8.0F}));
    const PW::ShotRecord top = match.Fire({5.0F, 0.75F, 8.0F});
    CHECK_MESSAGE((top.kind == sim::ShotHitKind::World && top.distance == doctest::Approx(std::hypot(eye - 0.75F, 3.0F)).epsilon(0.01)), "[pvp-prop-shot] " << top.distance);
    const PW::ShotRecord under = PropMatch(PropObject(2001, kTable, {5.0F, 0.0F, 8.0F})).Fire({5.0F, 0.0F, 9.0F});
    CHECK_MESSAGE((under.kind == sim::ShotHitKind::World && under.distance == doctest::Approx(std::hypot(eye, 4.0F)).epsilon(0.01)), "[pvp-prop-shot] under it: " << under.distance);
}

TEST_CASE("world: props: what stops a body is where the model is drawn, whichever way it is turned") {
    // Another width each way and none of it round the origin: a turn the wrong way is another place.
    const std::vector<Math::Aabb> hook{{{0.1F, 0.0F, 0.2F}, {0.5F, 1.0F, 1.7F}}, {{0.5F, 0.0F, 0.2F}, {1.3F, 0.4F, 0.6F}}};
    std::string objects;
    std::uint32_t id = 2001;
    for (const float yaw : {0.0F, kOdd, kQuarter, kOdd + kQuarter, 2.0F * kQuarter, -kQuarter, kOdd - 2.0F * kQuarter, -kOdd}) {
        objects += (objects.empty() ? "" : ", ") + PropObject(id, "hook", {3.0F + 0.7F * static_cast<float>(id - 2001), 0.25F, 7.0F}, yaw);
        ++id;
    }
    const PW::SceneContent scene = Linked(objects, Boxed({{"hook", hook}}));
    CHECK_MESSAGE(scene.propGroups.size() == 3, "[pvp-prop-groups] square, 37 degrees and -37: " << scene.propGroups.size());
    // Square to the map, its boxes are the collider's to the last bit: nothing is left for its pose to turn.
    CHECK_MESSAGE(scene.propGroups.front().pose.rotation.y == 0.0F, "[pvp-prop-square] " << scene.propGroups.front().pose.rotation.y);
    std::vector<Math::Vec3> solid;
    for (const PW::PropGroup& group : scene.propGroups) {
        for (const Math::Aabb& box : group.boxes.Boxes()) {
            for (const Math::Vec3& corner : CornersOf(box, group.pose.translation, group.pose.rotation)) solid.push_back(corner);
        }
    }
    const std::vector<PW::PlacedProp> drawn = PW::PropsOf(scene);
    REQUIRE(drawn.size() == 8);
    CHECK(solid.size() == drawn.size() * hook.size() * 8);
    for (const PW::PlacedProp& prop : drawn) {
        CAPTURE(prop.entity);
        for (const Math::Aabb& box : hook) {
            for (const Math::Vec3& corner : CornersOf(box, prop.pose.translation, prop.pose.rotation)) {
                float nearest = std::numeric_limits<float>::max();
                for (const Math::Vec3& one : solid) nearest = std::min(nearest, Math::Distance(one, corner));
                CHECK_MESSAGE(nearest < 1e-4F, "[pvp-prop-drawn] " << nearest);
            }
        }
    }

    // One with bones is drawn where they hold it at rest, which is neither where its vertices are written nor at its node.
    namespace Model = GYO::Engine::Model;
    Model::ModelData boned;
    boned.nodes = {{.name = "mesh", .rest = {.translation = {8.0F, 0.0F, 0.0F}}},
                   {.name = "low", .rest = {.translation = {1.0F, 0.0F, 0.0F}}},
                   {.name = "high", .parent = 1, .rest = {.translation = {0.0F, 2.0F, 0.0F}}}};
    const auto moved = [](const Math::Vec3& by) { return Model::ToMatrix({.translation = by}); };
    boned.skins = {{.joints = {1, 2}, .inverseBindMatrices = {moved({0.0F, 0.0F, 0.5F}), moved({0.0F, -1.0F, 0.5F})}}};
    Model::Mesh& mesh = boned.meshes.emplace_back();
    mesh.skin = 0;
    for (const Math::Vec3& corner : CornersOf({{0.0F, 0.0F, 0.0F}, {0.5F, 1.0F, 0.25F}}, {}, {})) mesh.positions.push_back(corner);
    mesh.indices = {0, 1, 3, 0, 3, 2, 4, 5, 7, 4, 7, 6, 0, 1, 5, 0, 5, 4, 2, 3, 7, 2, 7, 6, 0, 2, 6, 0, 6, 4, 1, 3, 7, 1, 7, 5};
    mesh.vertexJoints.assign(mesh.positions.size(), {0, 1, 0, 0});
    mesh.vertexWeights.assign(mesh.positions.size(), {0.75F, 0.25F, 0.0F, 0.0F});
    const std::vector<Math::Aabb> held = PW::PropModelOf(boned).boxes;
    REQUIRE_MESSAGE(held.size() == 1, "[pvp-prop-boned] " << held.size());
    CHECK_MESSAGE(Math::Distance(held.front().minimum, {1.0F, 0.25F, 0.5F}) < 1e-3F, "[pvp-prop-boned] from " << held.front().minimum.y);
    CHECK_MESSAGE(Math::Distance(held.front().maximum, {1.5F, 1.25F, 0.75F}) < 1e-3F, "[pvp-prop-boned] to " << held.front().maximum.y);
}

TEST_CASE("world: props: hundreds that stand square to one another are one collider, which answers as each of them would") {
    const std::vector<Math::Aabb> table{{{-0.8F, 0.7F, -0.4F}, {0.8F, 0.75F, 0.4F}}, {{-0.76F, 0.0F, -0.36F}, {-0.7F, 0.7F, -0.3F}}, {{0.7F, 0.0F, 0.3F}, {0.76F, 0.7F, 0.36F}}};
    const PW::PropModels models = Boxed({{"table", table}});
    const float cosine = std::cos(kOdd), sine = std::sin(kOdd);
    std::vector<std::string> written;
    for (std::uint32_t i = 0; i < 500; ++i) {
        const float x = 2.0F * static_cast<float>(i % 25), z = 2.0F * static_cast<float>(i / 25);
        written.push_back(PropObject(2001 + i, "table", {x * cosine + z * sine, 0.0F, z * cosine - x * sine}, kOdd + kQuarter * static_cast<float>(i % 4)));
    }
    const auto joined = [](const std::vector<std::string>& objects) {
        std::string all;
        for (const std::string& object : objects) all += (all.empty() ? "" : ", ") + object;
        return all;
    };
    const PW::SceneContent scene = Linked(joined(written), models);
    REQUIRE_MESSAGE(scene.propGroups.size() == 1, "[pvp-prop-groups] " << scene.propGroups.size());
    const PW::PropGroup& group = scene.propGroups.front();
    {
        PropMatch match(joined(written), models);
        int colliders = 0;
        for (std::uint32_t i = 0; i < 500; ++i) colliders += match.World().Get<P::Collider>(PW::SceneEntity(2001 + i)) != nullptr ? 1 : 0;
        CHECK_MESSAGE(colliders == 1, "[pvp-prop-groups] in the World: " << colliders);
    }

    const auto alone = P::BoxSet::Build(table);
    REQUIRE(alone.has_value());
    const std::vector<PW::PlacedProp> each = PW::PropsOf(scene);
    const P::Shape body = P::Capsule{{0.0F, 0.25F, 0.0F}, {0.0F, 1.55F, 0.0F}, 0.25F};
    Numbers numbers;
    int met = 0;
    for (int i = 0; i < 400; ++i) {
        const auto inside = [&](const float low, const float high) {
            const float x = numbers.Between(-1.0F, 49.0F), z = numbers.Between(-1.0F, 39.0F);
            return Math::Vec3{x * cosine + z * sine, numbers.Between(low, high), z * cosine - x * sine};
        };
        const Math::Vec3 from = inside(0.8F, 2.0F), to = inside(0.0F, 0.6F);
        const float length = Math::Distance(from, to);
        const Math::Ray ray{from, (to - from) * (1.0F / length)};
        const Math::Vec3 motion = (to - from) * (5.0F / length);
        const float kNone = 1.0e6F;
        float ofEach = kNone, sweptEach = kNone;
        for (const PW::PlacedProp& prop : each) {
            const P::Pose pose{prop.pose.translation, prop.pose.rotation};
            if (const auto hit = P::CastRay(P::Shape{*alone}, pose, ray, length)) ofEach = std::min(ofEach, hit->t);
            const auto swept = P::CastShape(body, P::Pose{from, {}}, motion, P::Shape{*alone}, pose);
            REQUIRE(swept.has_value());
            if (*swept) sweptEach = std::min(sweptEach, (*swept)->time * 5.0F);
        }
        const auto hit = P::CastRay(P::Shape{group.boxes}, group.pose, ray, length);
        const auto swept = P::CastShape(body, P::Pose{from, {}}, motion, P::Shape{group.boxes}, group.pose);
        REQUIRE(swept.has_value());
        CHECK_MESSAGE(std::abs((hit ? hit->t : kNone) - ofEach) < 1e-3F, "[pvp-prop-same-ray] " << i);
        CHECK_MESSAGE(std::abs((*swept ? (*swept)->time * 5.0F : kNone) - sweptEach) < 1e-3F, "[pvp-prop-same-sweep] " << i);
        met += hit ? 1 : 0;
    }
    CHECK_MESSAGE(met > 100, "the premise: many meet one: " << met);

    std::ranges::reverse(written);
    const PW::SceneContent reversed = Linked(joined(written), models);
    REQUIRE(reversed.propGroups.size() == 1);
    CHECK_MESSAGE(reversed.propGroups.front().boxes == group.boxes, "[pvp-prop-order] the file's order is not the collider's");
    CHECK_MESSAGE(PW::SceneDigest(reversed) == PW::SceneDigest(scene), "[pvp-prop-digest] nor the digest's");
}

TEST_CASE("world: props: what does not touch moves no other, and a thin one keeps its thickness") {
    // Three hundred crates two metres apart, each a little further to the side than the one before it: no two meet.
    const std::vector<Math::Aabb> crate{{{-0.5F, 0.0F, -0.5F}, {0.5F, 1.0F, 0.5F}}};
    std::string objects;
    constexpr int kMany = 300;
    for (int i = 0; i < kMany; ++i) {
        const auto of = static_cast<float>(i);
        objects += (i == 0 ? "" : ", ") + PropObject(static_cast<std::uint32_t>(2001 + i), "crate", {0.0009F * of, 0.0F, 2.0F * of});
    }
    const PW::SceneContent apart = Linked(objects, Boxed({{"crate", crate}}));
    REQUIRE(apart.propGroups.size() == 1);
    const PW::PropGroup& group = apart.propGroups.front();
    for (const int i : {0, kMany / 2, kMany - 1}) {
        const Math::Ray ray{{-5.0F, 0.5F, 2.0F * static_cast<float>(i)}, {1.0F, 0.0F, 0.0F}};
        const auto hit = P::CastRay(P::Shape{group.boxes}, group.pose, ray, 10.0F);
        REQUIRE_MESSAGE(hit.has_value(), "[pvp-prop-apart] " << i);
        CHECK_MESSAGE(std::abs(hit->t - (4.5F + 0.0009F * static_cast<float>(i))) < 1e-3F, "[pvp-prop-apart] " << i << ": " << hit->t);
    }

    // A sheet of paper, alone and on a crate.
    const std::vector<Math::Aabb> sheet{{{-0.1F, 0.0F, -0.15F}, {0.1F, 0.0005F, 0.15F}}};
    const PW::SceneContent lying = Linked(PropObject(2001, "crate", {0.0F, 0.0F, 0.0F}) + ", " + PropObject(2002, "sheet", {0.0F, 1.0F, 0.0F}) + ", " +
                                              PropObject(2003, "sheet", {3.0F, 0.0F, 0.0F}),
                                          Boxed({{"crate", crate}, {"sheet", sheet}}));
    REQUIRE(lying.propGroups.size() == 1);
    for (const auto& [x, top] : {std::pair{0.0F, 1.0005F}, std::pair{3.0F, 0.0005F}}) {
        const Math::Ray down{{x, 2.0F, 0.0F}, {0.0F, -1.0F, 0.0F}};
        const auto hit = P::CastRay(P::Shape{lying.propGroups.front().boxes}, lying.propGroups.front().pose, down, 3.0F);
        REQUIRE_MESSAGE(hit.has_value(), "[pvp-prop-thin] at " << x);
        CHECK_MESSAGE(std::abs(2.0F - hit->t - top) < 1e-4F, "[pvp-prop-thin] at " << x << ": " << 2.0F - hit->t);
    }
}

// The floors and the walls of a building of parts: a part's place is written to a tenth of a millimetre, as the editor
// writes it, so two that meet do not meet to the last bit. On a floor that slows no one; along a wall it does.
TEST_CASE("world: props: over the seam of two floors, and along two walls, a body goes on at its pace, square to the map or not") {
    const PW::PropModels models = Boxed({{"floor", {{{-1.0F, -0.1F, -1.0F}, {1.0F, 0.0F, 1.0F}}}}, {"wall", {{{0.0F, 0.0F, -1.0F}, {0.2F, 2.4F, 1.0F}}}}});
    // Twelve on a level of the arena, which no body leaves; the levels over its walls.
    constexpr int kPairs = 204;
    for (const bool alongWall : {false, true}) {
        for (const float yaw : {0.0F, 15.0F * std::numbers::pi_v<float> / 180.0F}) {
            CAPTURE(alongWall);
            CAPTURE(yaw);
            const Math::Quaternion turn = Math::MakeQuaternionFromAxisAngle({0.0F, 1.0F, 0.0F}, yaw);
            const Math::Vec3 on = Math::Rotate(turn, {0.0F, 0.0F, 1.0F}), aside = Math::Rotate(turn, {1.0F, 0.0F, 0.0F});
            Numbers numbers;
            std::vector<Math::Vec3> firsts;
            std::string objects;
            std::uint32_t next = 2001;
            const auto put = [&](const std::string& model, const Math::Vec3& at) {
                const auto written = [](const float value) { return std::round(value * 1e4F) / 1e4F; };
                objects += (objects.empty() ? "" : ", ") + PropObject(next++, model, {written(at.x), written(at.y), written(at.z)}, yaw);
            };
            for (int i = 0; i < kPairs; ++i) {
                const auto across = static_cast<float>(i % 4), along = static_cast<float>(i / 4 % 3), level = static_cast<float>(i / 12);
                const Math::Vec3 at{2.5F + 4.0F * across + numbers.Between(0.0F, 0.5F), 6.0F + 3.0F * level, 2.5F + 5.0F * along + numbers.Between(0.0F, 0.5F)};
                firsts.push_back(at);
                for (const Math::Vec3& part : {at, at + on * 2.0F}) {
                    put("floor", part);
                    if (alongWall) put("wall", part);
                }
            }
            PropMatch match(objects, models);
            // Along a wall it holds halfway into it, and is not a skin's width from it.
            const float heading = yaw + (alongWall ? kQuarter / 2.0F : 0.0F);
            const Math::Vec3 start = on * 0.3F - aside * (alongWall ? 0.262F : 0.0F);
            const K::EntityId id = match.AddPlayer({5.0F, 0.0F, 5.0F}, heading);
            const PW::PlayerInput input{.forward = 1.0F, .yaw = heading, .present = 1};
            int caught = 0;
            for (const Math::Vec3& at : firsts) {
                // 0.7 m before the seam.
                {
                    auto body = match.World().GetMut<PW::PlayerBody>(id);
                    body->feet = at + start;
                    body->verticalVelocity = 0.0F;
                    body->grounded = 1;
                }
                // The first steps bring it to the wall.
                constexpr std::size_t kSettled = 3;
                const std::vector<PW::PlayerBody> steps = match.Walk(id, input, alongWall ? 28 : 20);
                const float pace = Math::Dot(steps[kSettled + 1].feet - steps[kSettled].feet, on);
                REQUIRE_MESSAGE(pace > 0.02F, "the premise: it walks");
                bool even = true;
                for (std::size_t i = kSettled + 1; i < steps.size(); ++i) {
                    even = even && std::abs(Math::Dot(steps[i].feet - steps[i - 1].feet, on) - pace) < 1e-3F && std::abs(steps[i].feet.y - steps[0].feet.y) < 1e-3F &&
                           steps[i].grounded == 1;
                }
                REQUIRE_MESSAGE(Math::Dot(steps.back().feet - at, on) > 1.1F, "the premise: past the seam");
                caught += even ? 0 : 1;
            }
            CHECK_MESSAGE(caught == 0, "[pvp-prop-seam] of " << kPairs << ": " << caught);
        }
    }
}

TEST_CASE("world: props: the scene's digest is of which they are, where, which way and what each takes up") {
    const std::vector<Math::Aabb> box{{{-0.5F, 0.0F, -0.5F}, {0.5F, 1.0F, 0.5F}}};
    const PW::PropModels models = Boxed({{"one", box}, {"other", box}});
    const auto digest = [](const std::string& objects, const PW::PropModels& of) { return PW::SceneDigest(Linked(objects, of)); };
    const std::uint64_t base = digest(PropObject(2001, "one", {5.0F, 0.0F, 8.0F}), models);
    CHECK_MESSAGE(digest(PropObject(2001, "other", {5.0F, 0.0F, 8.0F}), models) != base, "[pvp-prop-digest] the model");
    CHECK_MESSAGE(digest(PropObject(2001, "one", {5.0F, 0.0F, 8.5F}), models) != base, "[pvp-prop-digest] at");
    CHECK_MESSAGE(digest(PropObject(2001, "one", {5.0F, 0.0F, 8.0F}, 0.1F), models) != base, "[pvp-prop-digest] yaw");
    // Two ends whose files of one name are not the same must not play together.
    CHECK_MESSAGE(digest(PropObject(2001, "one", {5.0F, 0.0F, 8.0F}), Boxed({{"one", {{{-0.5F, 0.0F, -0.5F}, {0.5F, 1.1F, 0.5F}}}}})) != base,
                  "[pvp-prop-digest] what it takes up");
    // Read from files, turned by no quarter: the same on every platform, or two players of two could not play together.
    const auto turned = [&](const char* model) {
        return digest(PropObject(2001, model, {5.0F, 0.0F, 8.0F}, 0.645772F), PW::PropModelsUnder(PVP_CONTENT_ROOT));
    };
    const std::uint64_t crate = turned(kCrate), table = turned(kTable);
    CHECK_MESSAGE(crate == 0x2BAE07E065BD37F2ULL, "[pvp-prop-digest] the crate, on every platform: " << crate);
    CHECK_MESSAGE(table == 0xA1A041D8B964EC46ULL, "[pvp-prop-digest] the table, on every platform: " << table);
}

TEST_CASE("world: props: a model that is no prop's, or not there, is refused at the field that names it") {
    const PW::PropModels models = PW::PropModelsUnder(PVP_CONTENT_ROOT);
    for (const std::string id : {"object_fps_pvp.model.nailer_v2", "object_fps_pvp.model.prop.gone", "object_fps_pvp.texture.prop.crate"}) {
        CAPTURE(id);
        PW::SceneTables tables;
        tables.propModel = models;
        const PW::SceneRead read = PW::ReadScene(SceneOf(PropObject(2001, id, {5.0F, 0.0F, 8.0F})), PW::SceneKinds(), tables);
        REQUIRE_MESSAGE(read.problems.size() == 1, "[pvp-prop-refused]");
        CHECK_MESSAGE(read.problems.front().member == "model", "[pvp-prop-refused] " << read.problems.front().member);
        CHECK_MESSAGE(read.problems.front().message.has_value(), "[pvp-prop-refused] in the editor's words");
    }
}

TEST_CASE("world: props: a model the author adds and registers can be placed, with nothing else told of it") {
    const ContentFolder content;
    std::filesystem::create_directories(content.root / "props/models");
    std::filesystem::copy_file(std::filesystem::path(PVP_CONTENT_ROOT) / "props/models/crate.fbx", content.root / "props/models/shelf.fbx");
    std::string catalog = ContentFolder::ReadText(content.root / "asset_catalog.json");
    const std::string assets = "\"assets\": [";
    REQUIRE(catalog.find(assets) != std::string::npos);
    catalog.insert(catalog.find(assets) + assets.size(), R"({"id": "object_fps_pvp.model.prop.shelf", "type": "model", "path": "props/models/shelf.fbx"}, )");
    content.Write("asset_catalog.json", catalog);
    const PW::SceneContent scene = Linked(PropObject(2001, "object_fps_pvp.model.prop.shelf", {5.0F, 0.0F, 8.0F}), PW::PropModelsUnder(content.root.string()));
    CHECK_MESSAGE(scene.propGroups.size() == 1, "[pvp-prop-added]");
}
