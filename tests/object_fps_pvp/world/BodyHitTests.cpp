// What a hit means on a body, whatever its kind (limb-damage-data declaration 4, 5): a kind without a skeleton whose weak
// point is on its back, walked through the reading, the placing, the strike and the hurt, as the players' kind is; and
// the parts' own HP in a World.
#include <doctest/doctest.h>

#include "WorldTestSupport.hpp"

#include "object_fps_pvp/world/BodyHits.hpp"
#include "object_fps_pvp/world/ContentHash.hpp"

#include "engine/physics_3d/Collider.hpp"

#include <cmath>
#include <memory>
#include <numbers>
#include <optional>
#include <string>
#include <utility>
#include <variant>
#include <vector>

namespace {
using namespace object_fps_pvp::test;
namespace C = object_fps_pvp::character;
namespace sim = object_fps_pvp::sim;

constexpr float kHalfTurn = std::numbers::pi_v<float>;

// A cube: a body, a weak core on its back (the strong colour), and a shell on its front that takes most of a shot away.
const std::string kCubeHealth = R"("health": {"maximum_hp": 200, "parts": [
    {"name": "body", "permille": 1000},
    {"name": "core", "permille": 3000, "critical": true},
    {"name": "shell", "permille": 200}]})";
const std::string kCubeShapes = HitboxHead() + R"("shapes": [
    {"part": "body", "kind": "box", "offset": [0, 0.6, 0], "half": [0.4, 0.6, 0.4]},
    {"part": "core", "kind": "sphere", "offset": [0, 0.9, -0.45], "radius": 0.2},
    {"part": "shell", "kind": "box", "offset": [0, 0.6, 0.5], "half": [0.5, 0.6, 0.05]}]})";

// What a character's file says of its health (its member "health").
std::optional<C::CharacterDefinition> WithHealth(const std::string& health, std::string& error) {
    return C::ParseCharacter(object_fps_pvp::test::CharacterWith(health), false, error);
}
// A kind without a skeleton, from the health of the one file and the text of the other.
struct Kind {
    C::CharacterDefinition health;
    C::HitShapes hits;
};
std::optional<std::uint32_t> NoBones(std::string_view) { return std::nullopt; }
std::optional<std::uint32_t> TwoBones(const std::string_view name) {
    if (name == "a") return 3U;
    if (name == "b") return 5U;
    return std::nullopt;
}
Kind KindFrom(const std::string& health, const std::string& shapes) {
    std::string error;
    const auto read = WithHealth(health, error);
    REQUIRE_MESSAGE(read.has_value(), error);
    auto hits = C::ParseHitShapes(shapes, read->parts, NoBones, error);
    REQUIRE_MESSAGE(hits.has_value(), error);
    return Kind{*read, std::move(*hits)};
}

Math::Ray Toward(const Math::Vec3 from, const Math::Vec3 to) { return Math::Ray{from, Math::Normalize(to - from)}; }

// The name of the part a ray strikes on a kind standing at feet ("": none).
std::string Struck(const Kind& kind, const Math::Ray& ray, const Math::Vec3 feet = {}, const float yaw = 0.0F,
                   const std::optional<float> wall = std::nullopt) {
    const auto hit = PW::StrikeBody(C::PlaceHitShapes(kind.hits.shapes, nullptr, feet, yaw), kind.health.parts, ray, 100.0F, wall);
    return hit ? kind.health.parts.Find(hit->part)->name : std::string();
}

sim::WeaponRules Nailer() { return ShippedContent()->weapons.front().rules; }
} // namespace

TEST_CASE("world: hits: a kind without a skeleton is struck by its own shapes: the shell in front, the weak core behind, turned with it") {
    const Kind cube = KindFrom(kCubeHealth, kCubeShapes);
    CHECK_FALSE(cube.hits.label.has_value());
    const Math::Vec3 feet{10.0F, 1.0F, 20.0F};
    const Math::Ray front = Toward(feet + Math::Vec3{0, 0.9F, 5}, feet + Math::Vec3{0, 0.9F, 0});
    const Math::Ray back = Toward(feet + Math::Vec3{0, 0.9F, -5}, feet + Math::Vec3{0, 0.9F, 0});
    const Math::Ray side = Toward(feet + Math::Vec3{5, 0.3F, 0}, feet + Math::Vec3{0, 0.3F, 0});
    CHECK_MESSAGE(Struck(cube, front, feet) == "shell", "[lt-part-by-name] from the front");
    CHECK_MESSAGE(Struck(cube, back, feet) == "core", "[lt-part-by-name] from behind");
    CHECK_MESSAGE(Struck(cube, side, feet) == "body", "[lt-part-by-name] from the side");
    // It turns around: the core comes to the front with it. A quarter turn: the shell faces the side.
    CHECK_MESSAGE(Struck(cube, front, feet, kHalfTurn) == "core", "[lt-entity-mount-yaw] half a turn");
    CHECK_MESSAGE(Struck(cube, side, feet, kHalfTurn / 2) == "shell", "[lt-entity-mount-yaw] a quarter turn toward +X");
    // The box itself turns, not its middle alone: its thin side faces the ray (unturned, its half metre would reach out).
    const auto turned = PW::StrikeBody(C::PlaceHitShapes(cube.hits.shapes, nullptr, feet, kHalfTurn / 2), cube.health.parts, side, 100.0F, std::nullopt);
    REQUIRE(turned.has_value());
    CHECK_MESSAGE(turned->distance == doctest::Approx(4.45F), "[lt-box-turned]");
    // Where the ray first meets it: the shell's face, 0.55 ahead of its middle.
    const auto met = PW::StrikeBody(C::PlaceHitShapes(cube.hits.shapes, nullptr, feet, 0.0F), cube.health.parts, front, 100.0F, std::nullopt);
    REQUIRE(met.has_value());
    CHECK(met->distance == doctest::Approx(4.45F));
    // The share of a Nailer's 25 points: a fifth on the shell; three times on the core, at most the weapon's 50.
    const auto& parts = cube.health.parts;
    CHECK_MESSAGE(sim::ShotDamage(Nailer(), *parts.Find(parts.Named("shell"))) == 5'000U, "[lt-cube-share]");
    CHECK_MESSAGE(sim::ShotDamage(Nailer(), *parts.Find(parts.Named("core"))) == 50'000U, "[lt-cube-share] capped");
    CHECK(parts.Find(parts.Named("core"))->critical);
    CHECK_FALSE(parts.Find(parts.Named("shell"))->critical);
    // A capsule on the entity: across, at its height.
    const Kind log = KindFrom(R"("health": {"maximum_hp": 1, "parts": [{"name": "log", "permille": 1}]})",
                              HitboxHead() + R"("label_part": "log", "shapes": [{"part": "log", "kind": "capsule", "offset": [-1, 0.5, 0], "offset_to": [1, 0.5, 0], "radius": 0.1}]})");
    CHECK(log.hits.label == std::optional<std::size_t>{0});
    CHECK_MESSAGE(Struck(log, Toward({0.9F, 0.5F, 5}, {0.9F, 0.5F, 0})) == "log", "[lt-entity-capsule]");
    CHECK_MESSAGE(Struck(log, Toward({0.9F, 0.5F, 5}, {0.9F, 0.5F, 0}), {}, kHalfTurn / 2).empty(), "[lt-entity-capsule] turned away");
}

TEST_CASE("world: hits: a part that does not block lets the part behind it count, but not one behind a wall") {
    std::string open = kCubeHealth;
    const std::string shell = R"("name": "shell", )";
    open.replace(open.find(shell), shell.size(), shell + R"("blocks": false, )");
    const Kind cube = KindFrom(open, kCubeShapes);
    const Math::Ray front = Toward({0, 0.9F, 5}, {0, 0.9F, 0});
    CHECK_MESSAGE(Struck(cube, front) == "body", "[lt-blocks] through the shell");
    // Past the body's side only the shell is there.
    CHECK_MESSAGE(Struck(cube, Toward({0.45F, 0.6F, 5}, {0.45F, 0.6F, 0})) == "shell", "[lt-blocks] nothing behind it");
    const auto shapes = C::PlaceHitShapes(cube.hits.shapes, nullptr, {}, 0.0F);
    // How far the body is: where the ray first meets it, the shell's face, though the part behind it is struck.
    const auto through = PW::StrikeBody(shapes, cube.health.parts, front, 100.0F, std::nullopt);
    REQUIRE(through.has_value());
    CHECK_MESSAGE(through->distance == doctest::Approx(4.45F), "[lt-first-contact]");
    // The same whichever the file writes first.
    std::vector<C::HitShape> shellFirst = shapes;
    std::swap(shellFirst.front(), shellFirst.back());
    const auto again = PW::StrikeBody(shellFirst, cube.health.parts, front, 100.0F, std::nullopt);
    REQUIRE(again.has_value());
    CHECK_MESSAGE(cube.health.parts.Find(again->part)->name == "body", "[lt-blocks] the shell written first");
    CHECK_MESSAGE(again->distance == doctest::Approx(4.45F), "[lt-first-contact] the shell written first");
    // A wall between the shell (4.45 to 4.55) and the body (4.6): the shell is struck, not the body behind the wall.
    CHECK_MESSAGE(Struck(cube, front, {}, 0.0F, 4.58F) == "shell", "[lt-through-only-before-wall]");
    // A wall in front of the whole, or at the very face of it: nothing of it is met.
    CHECK_MESSAGE(Struck(cube, front, {}, 0.0F, 4.0F).empty(), "[lt-through-only-before-wall] a wall in front");
    CHECK_MESSAGE(Struck(cube, front, {}, 0.0F, through->distance).empty(), "[lt-through-only-before-wall] a wall at its face");
    // Two bodies: the second stands between the first's shell and its core's side. The one met first is the shot's.
    const std::vector<sim::BodyHitCandidate> bodies{{7, through->distance, through->part}, {3, 4.5F, sim::HitPart{1}}};
    CHECK_MESSAGE(sim::ChooseShotOutcome(std::nullopt, bodies, 100.0F).target == 7U, "[lt-first-contact] the body met first");
}

TEST_CASE("world: hits: of two shapes met at one distance the higher rank counts, equal ranks the one written first") {
    const auto two = [](const std::string& first, const std::string& second) {
        return KindFrom(R"("health": {"maximum_hp": 1, "parts": [{"name": "a", "permille": 1, "rank": )" + first + R"(}, {"name": "b", "permille": 1, "rank": )" + second + "}]}",
                        HitboxHead() + R"("shapes": [{"part": "a", "kind": "box", "offset": [0, 0.5, 0], "half": [0.5, 0.5, 0.5]},
                                                     {"part": "b", "kind": "box", "offset": [0, 0.5, 0], "half": [0.5, 0.5, 0.5]}]})");
    };
    const Math::Ray ray = Toward({0, 0.5F, 5}, {0, 0.5F, 0});
    CHECK_MESSAGE(Struck(two("1", "2"), ray) == "b", "[lt-rank] the higher, written second");
    CHECK_MESSAGE(Struck(two("2", "1"), ray) == "a", "[lt-rank] the higher, written first");
    CHECK_MESSAGE(Struck(two("1", "1"), ray) == "a", "[lt-rank] equal: written first");
    // The shipped character's: the head over the body over the leg.
    const auto& parts = ShippedContent()->characters.Player().parts;
    CHECK(parts.Find(PartNamed("head"))->rank > parts.Find(PartNamed("body"))->rank);
    CHECK(parts.Find(PartNamed("body"))->rank > parts.Find(PartNamed("leg"))->rank);
}

TEST_CASE("world: hits: what a hitbox.json is refused for") {
    std::string error;
    const auto health = WithHealth(kCubeHealth, error);
    REQUIRE(health.has_value());
    const auto refused = [&](const std::string& text, const std::string& named) {
        CAPTURE(text);
        CHECK_FALSE_MESSAGE(C::ParseHitShapes(text, health->parts, NoBones, error).has_value(), "[lt-hitbox-refused]");
        CHECK_MESSAGE(error.find(named) != std::string::npos, "[lt-hitbox-refused] " << error << " names " << named);
    };
    const auto with = [](const std::string& shape) { return HitboxHead() + R"("shapes": [)" + shape + "]}"; };
    // Version 2 had a shape on a bone in the space the bones had then, under the same names: not read as version 3.
    std::string old = kCubeShapes;
    old.replace(old.find(HitboxHead()), HitboxHead().size(), R"({"version": 2,)");
    refused(old, "unsupported version");
    refused(with(R"({"part": "head", "kind": "sphere", "offset": [0, 0, 0], "radius": 1})"), "no part 'head'");
    refused(with(R"({"part": "body", "kind": "sphere", "offset": [0, 0, 0], "radius": 1})"), "no shape is of the part 'core'");
    refused(with(R"({"part": "body", "kind": "sphere", "bone": "Head", "offset": [0, 0, 0], "radius": 1})"), "no node 'Head'");
    refused(with(R"({"part": "body", "kind": "sphere", "offset": [0, 0, 0], "radius": 0})"), "radius");
    refused(with(R"({"part": "body", "kind": "sphere", "ofset": [0, 0, 0], "radius": 1})"), "takes no 'ofset'");
    refused(with(R"({"part": "body", "kind": "box", "offset": [0, 0, 0], "half": [1, 0, 1]})"), "half extent");
    refused(with(R"({"part": "body", "kind": "box", "offset": [0, 0, 0], "half": [0, 1, 1]})"), "half extent");
    refused(with(R"({"part": "body", "kind": "box", "offset": [0, 0, 0], "half": [1, 1, 0]})"), "half extent");
    refused(with(R"({"part": "body", "kind": "capsule", "from": "a", "radius": 1})"), "no node 'a'");
    refused(with(R"({"part": "body", "kind": "cone"})"), "unknown kind 'cone'");
    // A capsule on bones: an offset that is no point, and a member it does not know.
    const auto capsule = [&](const std::string& rest) { return with(R"({"part": "body", "kind": "capsule", "from": "a", "to": "b", )" + rest + "}"); };
    const auto onBones = [&](const std::string& text, const std::string& named) {
        CAPTURE(text);
        CHECK_FALSE_MESSAGE(C::ParseHitShapes(text, health->parts, TwoBones, error).has_value(), "[pvp-hitbox-capsule-refused]");
        CHECK_MESSAGE(error.find(named) != std::string::npos, "[pvp-hitbox-capsule-refused] " << error << " names " << named);
    };
    onBones(capsule(R"("offset": [0, 0], "radius": 1)"), "offset is three numbers");
    onBones(capsule(R"("offset_to": 1, "radius": 1)"), "offset_to is three numbers");
    onBones(capsule(R"("offset_from": [0, 0, 0], "radius": 1)"), "takes no 'offset_from'");
    std::string label = kCubeShapes;
    label.insert(1, R"("label_part": "head", )");
    refused(label, "no part 'head' for its label");
}

TEST_CASE("world: hits: a capsule on bones has each end at its bone, or beside it in that bone's space (pvp-hitbox-fit)") {
    std::string error;
    const auto health = WithHealth(R"("health": {"maximum_hp": 1, "parts": [{"name": "body", "permille": 1000}]})", error);
    REQUIRE_MESSAGE(health.has_value(), error);
    const auto read = [&](const std::string& ends) {
        const auto hits = C::ParseHitShapes(HitboxHead() + R"("shapes": [{"part": "body", "kind": "capsule", )" + ends + R"(, "radius": 0.1}]})", health->parts,
                                            TwoBones, error);
        REQUIRE_MESSAGE(hits.has_value(), error);
        REQUIRE(hits->shapes.front().bones.has_value());
        return hits->shapes.front();
    };
    const auto is = [](const Math::Vec3& v, const float x, const float y, const float z) { return v.x == x && v.y == y && v.z == z; };
    const auto bare = read(R"("from": "a", "to": "b")");
    CHECK_MESSAGE((bare.bones->from == 3U && bare.bones->to == 5U), "[pvp-hitbox-capsule-bones]");
    CHECK_MESSAGE((is(bare.offset, 0, 0, 0) && is(bare.offsetTo, 0, 0, 0)), "[pvp-hitbox-capsule-offset] left out");
    const auto one = read(R"("from": "a", "to": "b", "offset_to": [1, 2, 3])");
    CHECK_MESSAGE((is(one.offset, 0, 0, 0) && is(one.offsetTo, 1, 2, 3)), "[pvp-hitbox-capsule-offset] one of them");
    const auto along = read(R"("from": "b", "to": "b", "offset": [4, 5, 6], "offset_to": [1, 2, 3])");
    CHECK_MESSAGE((along.bones->from == 5U && along.bones->to == 5U), "[pvp-hitbox-capsule-bones] along one bone");
    CHECK_MESSAGE((is(along.offset, 4, 5, 6) && is(along.offsetTo, 1, 2, 3)), "[pvp-hitbox-capsule-offset] both");
}

TEST_CASE("world: a part says its name and its share; the rest has a default, and each number goes to its limit") {
    const auto read = [](const std::string& parts) {
        std::string error;
        const auto health = WithHealth(R"("health": {"maximum_hp": 1, "parts": [)" + parts + "]}", error);
        REQUIRE_MESSAGE(health.has_value(), "[lt-part-limits] " << error);
        return health->parts;
    };
    const sim::BodyPart plain{
        .name = "only", .permille = 0, .rank = 0, .blocks = true, .critical = false, .maximumHp = std::nullopt, .lethal = false};
    CHECK_MESSAGE(read(R"({"name": "only", "permille": 0})").list == std::vector{plain}, "[lt-part-defaults]");
    CHECK_MESSAGE(read(R"({"name": "only", "permille": 0, "rank": 0})").list == std::vector{plain}, "[lt-part-limits] the least rank");
    CHECK_MESSAGE(read(R"({"name": "only", "permille": 0, "maximum_hp": 0.001})").list[0].maximumHp == std::optional<std::uint32_t>{1},
                  "[lt-part-limits] the least HP");
    const std::string longest(sim::kMaxPartNameBytes, 'n');
    CHECK_MESSAGE(read(R"({"name": ")" + longest + R"(", "permille": 0})").list[0].name == longest, "[lt-part-limits] the longest name");
    std::string most;
    for (std::size_t i = 1; i <= sim::kMaxBodyParts; ++i) {
        most += (i == 1 ? "" : ", ") + (R"({"name": "p)" + std::to_string(i) + R"(", "permille": 0})");
    }
    const sim::BodyParts all = read(most);
    CHECK_MESSAGE(all.Named("p255") == sim::HitPart{255}, "[lt-part-limits] the last number a part can have");
    const sim::BodyParts one = read(R"({"name": "only", "permille": 0})");
    CHECK_MESSAGE(one.Find(sim::HitPart{2}) == nullptr, "[lt-part-limits] a number past the list");
}

namespace {
// The shipped content, its character's leg with 30 points of its own and its body with 40, whose end kills.
std::shared_ptr<PW::GameContent> WithPartHealth() {
    auto content = std::make_shared<PW::GameContent>(*ShippedContent());
    auto& kind = PlayerKindOf(*content);
    PartOf(kind, "leg").maximumHp = 30'000;
    PartOf(kind, "body").maximumHp = 40'000;
    PartOf(kind, "body").lethal = true;
    content->characterDigest = PW::CharacterDigest(content->characters);
    return content;
}
std::uint32_t PartLeft(K::World& world, const K::EntityId id, const std::string_view part) {
    const PW::PartHealth* health = world.Get<PW::PartHealth>(id);
    REQUIRE(health != nullptr);
    return health->hp.at(sim::IndexOf(PartNamed(part)));
}
} // namespace

TEST_CASE("world: hits: a shot takes from the struck part's own HP too; a lethal part's end kills; a new life has them whole") {
    PlayedMatch match(WithPartHealth(), 0);
    K::World& world = match.World();
    const K::EntityId b = match.AddPlayer({5, 0, 8}, kHalfTurn);
    // A new shooter a shot, at a height of b (as the bones' hit shapes are shot at, WorldTests.cpp).
    const auto shootAt = [&](const float height, const float side = 0.0F) {
        const K::EntityId a = match.AddPlayer({5, 0, 3});
        PW::PlayerInput aim;
        aim.present = 1;
        aim.yaw = std::atan2(side, 5.0F);
        aim.pitch = -std::atan2(height - 1.6F, 5.0F);
        match.Steer(a, aim);
        match.Run(2);
        aim.Press(PW::kPressFire, true);
        match.Steer(a, aim);
        match.Run(1);
        const PW::ShotRecord shot = *world.Get<PW::ShotRecord>(a);
        world.Despawn(a);
        return shot;
    };
    match.Run(4);
    const auto leg = shootAt(0.7F, 0.18F);
    REQUIRE(leg.part == PartNamed("leg"));
    CHECK_MESSAGE(PartLeft(world, b, "leg") == 30'000U - 18'750U, "[lt-pool-taken]");
    CHECK_MESSAGE(match.Combat(b).hp == 100'000U - 18'750U, "[lt-pool-hurts-total]");
    CHECK_MESSAGE(PartLeft(world, b, "body") == 40'000U, "[lt-pool-taken] no other part's");
    CHECK_MESSAGE(PartLeft(world, b, "head") == 0U, "[lt-pool-taken] a part without its own");
    (void)shootAt(0.7F, 0.18F);
    CHECK_MESSAGE(PartLeft(world, b, "leg") == 0U, "[lt-pool-taken] its end");
    CHECK_MESSAGE(match.Combat(b).life == sim::LifeState::Alive, "[lt-pool-taken] a part's end alone kills no one");
    CHECK(match.Combat(b).hp == 62'500U);
    (void)shootAt(1.2F);
    REQUIRE(PartLeft(world, b, "body") == 15'000U);
    REQUIRE(match.Combat(b).life == sim::LifeState::Alive);
    const auto last = shootAt(1.2F);
    CHECK_MESSAGE(match.Combat(b).life == sim::LifeState::Dead, "[lt-lethal] the body's end, with HP left");
    CHECK_MESSAGE(match.Combat(b).hp == 0U, "[lt-lethal]");
    CHECK_MESSAGE(last.damage == 25'000U, "[lt-lethal] the shot's own damage is recorded");
    // The respawn.
    for (int i = 0; i < 400 && match.Combat(b).life == sim::LifeState::Dead; ++i) match.Run(1);
    REQUIRE(match.Combat(b).life == sim::LifeState::Alive);
    CHECK_MESSAGE(PartLeft(world, b, "leg") == 30'000U, "[lt-respawn-whole]");
    CHECK_MESSAGE(PartLeft(world, b, "body") == 40'000U, "[lt-respawn-whole]");
}

TEST_CASE("world: hits: a seated player of a kind with parts of their own HP has them, at its Client too; the shipped kind has none") {
    const auto content = WithPartHealth();
    Session session(2, 4, 0, content, {}, 60, std::nullopt, content);
    session.Frames(90);
    const K::EntityId player = PlayerOf(session.Match(), 1);
    REQUIRE(player != 0);
    CHECK_MESSAGE(PartLeft(session.Match(), player, "leg") == 30'000U, "[lt-spawn-whole]");
    REQUIRE_MESSAGE(session.Client(1).Get<PW::PartHealth>(player) != nullptr, "[lt-part-health-wire]");
    session.Match().GetMut<PW::PartHealth>(player)->hp.at(sim::IndexOf(PartNamed("leg"))) = 1'234;
    session.Frames(20);
    CHECK_MESSAGE(*session.Client(1).Get<PW::PartHealth>(player) == *session.Match().Get<PW::PartHealth>(player), "[lt-part-health-wire]");
    CHECK(PartLeft(session.Client(1), player, "leg") == 1'234U);

    Session shipped(1, 4);
    shipped.Frames(90);
    REQUIRE(PlayerOf(shipped.Match(), 1) != 0);
    CHECK_MESSAGE(shipped.Match().Get<PW::PartHealth>(PlayerOf(shipped.Match(), 1)) == nullptr, "[lt-no-part-health]");
}

TEST_CASE("world: hits: a shot in a World goes through a part that does not block, and not through a wall behind it") {
    // The shipped character carrying a shield before its chest: a box on the entity, which blocks nothing.
    auto content = std::make_shared<PW::GameContent>(*ShippedContent());
    auto& kind = PlayerKindOf(*content);
    kind.parts.list.push_back(sim::BodyPart{.name = "shield", .permille = 200, .blocks = false});
    C::HitShapeDefinition shield;
    shield.part = kind.parts.Named("shield");
    shield.kind = C::HitShapeDefinition::Kind::Box;
    shield.offset = {0.0F, 1.2F, 0.6F};
    shield.half = {0.4F, 0.4F, 0.05F};
    kind.hitShapes.push_back(shield);
    content->characterDigest = PW::CharacterDigest(content->characters);
    // The shot of a player at z 3 at one at z 8 that faces it, whose shield's face is at z 7.35.
    const auto shot = [&](const std::vector<Math::Aabb>& boxes) {
        PlayedMatch match(content, 0);
        auto walls = GYO::Engine::Physics3d::BoxSet::Build(boxes);
        REQUIRE(static_cast<bool>(walls));
        match.World().Insert(PW::kArenaEntity, GYO::Engine::Physics3d::Collider{GYO::Engine::Physics3d::Shape{std::move(*walls)}});
        const K::EntityId b = match.AddPlayer({5, 0, 8}, kHalfTurn);
        const K::EntityId a = match.AddPlayer({5, 0, 3});
        PW::PlayerInput aim;
        aim.present = 1;
        aim.pitch = std::atan2(0.4F, 5.0F);  // from the eye at 1.6 to 1.2 at the target
        match.Steer(a, aim);
        match.Run(2);
        aim.Press(PW::kPressFire, true);
        match.Steer(a, aim);
        match.Run(1);
        const PW::ShotRecord record = *match.World().Get<PW::ShotRecord>(a);
        CHECK(record.target == b);
        return record;
    };
    const float face = 4.35F / std::cos(std::atan2(0.4F, 5.0F));
    const PW::ShotRecord through = shot({{{100.0F, 0.0F, 100.0F}, {101.0F, 1.0F, 101.0F}}});
    CHECK_MESSAGE(through.part == PartNamed("body"), "[lt-shot-through]");
    CHECK_MESSAGE(through.damage == 25'000U, "[lt-shot-through] the body's share");
    CHECK_MESSAGE(through.distance == doctest::Approx(face).epsilon(0.002), "[lt-shot-through] as far as the shield's face");
    // A wall between the shield and the body.
    const PW::ShotRecord walled = shot({{{4.0F, 0.0F, 7.5F}, {6.0F, 3.0F, 7.55F}}});
    CHECK_MESSAGE(walled.part == kind.parts.Named("shield"), "[lt-shot-wall] the shield, not the body behind the wall");
    CHECK_MESSAGE(walled.damage == 5'000U, "[lt-shot-wall] the shield's share");
}

TEST_CASE("world: hits: a corpse's box holds a hit shape that is a box") {
    auto content = std::make_shared<PW::GameContent>(*ShippedContent());
    auto& kind = PlayerKindOf(*content);
    C::HitShapeDefinition wide;
    wide.part = kind.parts.Named("body");
    wide.kind = C::HitShapeDefinition::Kind::Box;
    wide.offset = {0.0F, 1.0F, 0.0F};
    wide.half = {3.0F, 0.1F, 2.0F};
    kind.hitShapes.push_back(wide);
    content->characterDigest = PW::CharacterDigest(content->characters);
    PlayedMatch match(content, 0);
    const K::EntityId corpse = match.nextItem++;
    match.World().Insert(corpse, PW::Corpse{.character = 0, .user = 9'000, .at = {5.0F, 0.0F, 5.0F}, .yaw = 0.0F, .tick = TickOf(match.World())});
    match.Run(4);
    const auto* collider = match.World().Get<GYO::Engine::Physics3d::Collider>(corpse);
    REQUIRE(collider != nullptr);
    const Math::Vec3 half = std::get<GYO::Engine::Physics3d::Cuboid>(collider->shape).halfExtents;
    CHECK_MESSAGE(half.x == doctest::Approx(3.0F), "[lt-corpse-box]");
    CHECK_MESSAGE(half.z == doctest::Approx(2.0F), "[lt-corpse-box]");
}
