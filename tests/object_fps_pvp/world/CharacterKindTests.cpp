// The kinds of character as data (monster-body declaration 3.1, 3.2, 10.1: K2 to K4): each entity plays its own kind's
// body, health, parts, movement and slots, alive and as a corpse; a number the table does not have stops nothing; what
// the loading of the kinds refuses; and the characters' digest over every kind.
#include <doctest/doctest.h>

#include "CarriedTestSupport.hpp"
#include "WorldTestSupport.hpp"

#include "object_fps_pvp/character/CharacterDefinition.hpp"
#include "object_fps_pvp/world/ContentHash.hpp"
#include "object_fps_pvp/world/ItemTree.hpp"

#include "engine/physics_3d/Collider.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <numbers>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace {
using namespace object_fps_pvp::test;
namespace C = object_fps_pvp::character;
namespace P = GYO::Engine::Physics3d;
namespace sim = object_fps_pvp::sim;

constexpr float kHalfTurn = std::numbers::pi_v<float>;
// The kinds of the test's content, by their places in its list: the players' is not the first.
constexpr PW::CharacterKindId kCube{0}, kPlayer{1}, kPost{2};
constexpr PW::CharacterKindId kUnknown{200};

// A low cube without a model that walks slowly, and a post that does not move.
const std::string kCubeCharacter = CharacterHead() + R"(
    "body": {"height": 0.8, "radius": 0.4, "eye_height": 0.5},
    "movement": {"mode": "walk", "movement_speed": 1, "turn_degrees_per_second": 90},
    "health": {"maximum_hp": 60, "parts": [{"name": "shell", "permille": 200, "color": [0.5, 0.5, 0.5]}, {"name": "core", "permille": 1500, "maximum_hp": 20, "color": [1, 0, 0]}]},
    "equipment_slots": [{"name": "maw", "kind": "weapon"}, {"name": "belly", "kind": "pocket"}],
    "corpse_name": {"line": "character.cube.corpse_name", "text": "箱の残骸"},
    "remains_seconds": 3})";
const std::string kPostCharacter = CharacterHead() + R"("body": {"height": 2, "radius": 0.3, "eye_height": 1.8},
    "health": {"maximum_hp": 10, "parts": [{"name": "wood", "permille": 1000, "color": [0, 1, 0]}]}, "remains_seconds": 0.5})";
const std::string kCubeHits = HitboxHead() + R"("label_part": "core", "shapes": [
    {"part": "shell", "kind": "box", "offset": [0, 0.2, 0], "half": [0.4, 0.2, 0.4]},
    {"part": "core", "kind": "box", "offset": [0, 0.6, 0], "half": [0.4, 0.2, 0.4]}]})";
const std::string kPostHits = HitboxHead() + R"("shapes": [{"part": "wood", "kind": "box", "offset": [0, 1, 0], "half": [0.3, 1, 0.3]}]})";

void WriteKinds(const ContentFolder& folder) {
    folder.Kind("cube", kCubeCharacter, kCubeHits);
    folder.Kind("post", kPostCharacter, kPostHits);
    folder.Characters({"cube", "player", "post"});
    // The spawns name kinds of the list: the shipped one's is not in it.
    folder.Write("spawns/spawns.json", R"({"version": 1, "spawns": ["post.json"]})");
    folder.BareArena();
    folder.Write("spawns/post.json", R"({"version": 3, "id": "post", "character": "post"})");
}
// The shipped content with the cube and the post beside the players' kind.
std::shared_ptr<const PW::GameContent> ThreeKinds() {
    static const std::shared_ptr<const PW::GameContent> content = [] {
        const ContentFolder folder;
        WriteKinds(folder);
        std::string error;
        auto loaded = PW::LoadGameContent(folder.root.string(), error);
        REQUIRE_MESSAGE(loaded.has_value(), error);
        return std::make_shared<const PW::GameContent>(std::move(*loaded));
    }();
    return content;
}

// Entities of any kind, put in as players are and then made that kind.
struct KindMatch : PlayedMatch {
    KindMatch() : PlayedMatch(ThreeKinds(), 0) {}
    K::EntityId Add(const PW::CharacterKindId kind, const Math::Vec3 feet, const float yaw = 0.0F) {
        const K::EntityId id = AddPlayer(feet, yaw);
        const PW::GameRules& rules = *World().Resource<PW::GameRules>();
        *World().GetMut<PW::CharacterKindId>(id) = kind;
        World().GetMut<PW::PlayerCombat>(id)->hp = PW::KindOf(rules, kind).stats.maximumHp;
        if (const auto whole = PW::WholePartHealth(rules, id, kind)) World().Insert(id, *whole);
        return id;
    }
    // One shot along the ground's level from the shooter's eye.
    PW::ShotRecord Fire(const K::EntityId shooter, const float pitch = 0.0F) {
        PW::PlayerInput input{.pitch = pitch, .present = 1};
        Steer(shooter, input);
        Run(1);
        input.Press(PW::kPressFire, true);
        Steer(shooter, input);
        Run(1);
        return *World().Get<PW::ShotRecord>(shooter);
    }
    sim::HitPart Part(const PW::CharacterKindId kind, const std::string_view name) {
        const sim::HitPart part = PW::KindOf(*World().Resource<PW::GameRules>(), kind).parts.Named(name);
        REQUIRE(part != sim::HitPart::None);
        return part;
    }
};
// Where across the way (x) the middle of a leg of a standing player is at a height. At a joint, between two shapes, the
// end of one that reaches the height.
float LegAt(K::World& world, const K::EntityId player, const float height) {
    for (const C::HitShape& shape : ShapesOf(world, player, TickOf(world), 0)) {
        if (shape.part != PartNamed("leg")) continue;
        const float on = std::clamp(height, std::min(shape.a.y, shape.b.y), std::max(shape.a.y, shape.b.y));
        if (std::abs(on - height) > 0.5F * shape.radius) continue;
        return shape.a.x + (shape.b.x - shape.a.x) * (on - shape.a.y) / (shape.b.y - shape.a.y);
    }
    FAIL("no leg at the height " << height);
    return 0.0F;
}
Math::Vec3 BoxOf(K::World& world, const K::EntityId corpse) {
    const P::Collider* collider = world.Get<P::Collider>(corpse);
    REQUIRE(collider != nullptr);
    return std::get<P::Cuboid>(collider->shape).halfExtents;
}
} // namespace

TEST_CASE("world: kinds: a player put in has the players' kind, whatever its place in the list") {
    KindMatch match;
    const K::EntityId id = match.AddPlayer({5, 0, 3});
    CHECK_MESSAGE(*match.World().Get<PW::CharacterKindId>(id) == kPlayer, "[mb-kind-player]");
    CHECK_MESSAGE(PW::PlayerKind(*match.World().Resource<PW::GameRules>()) == kPlayer, "[mb-kind-player]");
    // So has one a connection seats, and its Client knows it.
    Session session(1, 4, 0, ThreeKinds(), {}, 60, std::nullopt, ThreeKinds());
    session.Frames(90);
    const K::EntityId seated = PlayerOf(session.Match(), 1);
    REQUIRE(seated != 0);
    CHECK_MESSAGE(*session.Match().Get<PW::CharacterKindId>(seated) == kPlayer, "[mb-kind-player] seated");
    const PW::CharacterKindId* known = session.Client(0).Get<PW::CharacterKindId>(seated);
    REQUIRE_MESSAGE(known != nullptr, "[mb-kind-replicated]");
    CHECK_MESSAGE(*known == kPlayer, "[mb-kind-replicated]");
}

TEST_CASE("world: kinds: a shot leaves from the shooter's own eye and strikes the target's own parts, for its own share and health") {
    // From a player's eye (1.6) level: over the cube (0.8), into a player's head.
    {
        KindMatch match;
        const K::EntityId a = match.Add(kPlayer, {5, 0, 3});
        match.Add(kCube, {5, 0, 8}, kHalfTurn);
        CHECK_MESSAGE(match.Fire(a).target == 0U, "[mb-kind-shapes] over the cube");
    }
    // From the cube's (0.5) level: into the other cube's core, and at a player's legs.
    KindMatch match;
    const K::EntityId cube = match.Add(kCube, {5, 0, 3});
    const K::EntityId other = match.Add(kCube, {5, 0, 8}, kHalfTurn);
    const std::vector<std::uint32_t> whole = match.World().Get<PW::PartHealth>(other)->hp;
    CHECK(whole == std::vector<std::uint32_t>{0, 20'000});
    const PW::ShotRecord shot = match.Fire(cube);
    CHECK_MESSAGE(shot.target == other, "[mb-kind-eye] from the cube's eye");
    CHECK_MESSAGE(shot.part == match.Part(kCube, "core"), "[mb-kind-shapes]");
    CHECK_MESSAGE(shot.damage == 37'500U, "[mb-kind-parts] the core's share of the Nailer's 25");
    CHECK_MESSAGE(match.World().Get<PW::PlayerCombat>(other)->hp == 22'500U, "[mb-kind-health] of the cube's 60");
    CHECK_MESSAGE(match.World().Get<PW::PartHealth>(other)->hp[1] == 0U, "[mb-kind-health] the core's own 20 spent");
    KindMatch second;
    const K::EntityId player = second.Add(kPlayer, {5, 0, 8}, kHalfTurn);
    second.Run(4);
    // Straight before a leg: they stand apart, and the middle passes between them.
    const K::EntityId low = second.Add(kCube, {LegAt(second.World(), player, 0.5F), 0, 3});
    const PW::ShotRecord legs = second.Fire(low);
    CHECK_MESSAGE(legs.target == player, "[mb-kind-eye]");
    CHECK_MESSAGE(legs.part == second.Part(kPlayer, "leg"), "[mb-kind-eye] at the height of the cube's eye");
}

TEST_CASE("world: kinds: each walks as its own body and at its own speed; one without a movement stays") {
    KindMatch match;
    // A lintel 1 m above the floor across the way: the cube passes under it, the player does not.
    auto lintel = P::BoxSet::Build(std::vector<Math::Aabb>{{{0.0F, 1.0F, 5.0F}, {20.0F, 3.0F, 5.5F}}});
    REQUIRE(static_cast<bool>(lintel));
    match.World().Insert(PW::kArenaEntity, P::Collider{P::Shape{std::move(*lintel)}});
    const K::EntityId cube = match.Add(kCube, {3, 0, 4});
    const K::EntityId player = match.Add(kPlayer, {5, 0, 4});
    const K::EntityId post = match.Add(kPost, {7, 0, 4});
    PW::PlayerInput forward{.present = 1};
    forward.forward = 1.0F;
    for (const K::EntityId id : {cube, player, post}) match.Steer(id, forward);
    const double from = static_cast<double>(TickOf(match.World()));
    match.Run(240);
    const double seconds = (static_cast<double>(TickOf(match.World())) - from) * static_cast<double>(kStep) / 1e9;
    const auto walked = [&](const K::EntityId id) { return match.World().Get<PW::PlayerBody>(id)->feet.z - 4.0F; };
    CHECK_MESSAGE(walked(cube) == doctest::Approx(seconds).epsilon(0.1), "[mb-kind-movement] 1 m a second, under the lintel: " << walked(cube));
    CHECK_MESSAGE(walked(player) == doctest::Approx(0.75F).epsilon(0.05), "[mb-kind-body] held by the lintel: " << walked(player));
    CHECK_MESSAGE(walked(post) == 0.0F, "[mb-kind-still] " << walked(post));
    forward.Press(PW::kPressJump, true);
    match.Steer(post, forward);
    match.Run(8);
    CHECK_MESSAGE(match.World().Get<PW::PlayerBody>(post)->feet.y == doctest::Approx(0.0F), "[mb-kind-still] nor jumps");
}

TEST_CASE("world: kinds: a corpse is its dead's: its slots and its box; who comes back has its own kind's health") {
    KindMatch match;
    const PW::GameRules& rules = *match.World().Resource<PW::GameRules>();
    const K::EntityId cube = match.Add(kCube, {5, 0, 4});
    const K::EntityId player = match.Add(kPlayer, {8, 0, 4});
    const auto kill = [&](const K::EntityId id) {
        const std::vector<K::EntityId> before = match.World().Keys<PW::Corpse>();
        match.World().GetMut<PW::PlayerCombat>(id)->hp = 1;
        const Math::Vec3 at = match.World().Get<PW::PlayerBody>(id)->feet;
        const K::EntityId shooter = match.Add(kPlayer, at + Math::Vec3{0, 0, 3}, kHalfTurn);
        const float aim = id == cube ? 0.5F : 1.2F;
        PW::PlayerInput input{.yaw = kHalfTurn, .pitch = std::atan2(1.6F - aim, 3.0F), .present = 1};
        input.Press(PW::kPressFire, true);
        match.Steer(shooter, input);
        match.Run(2);
        REQUIRE(match.World().Get<PW::PlayerCombat>(id)->life == sim::LifeState::Dead);
        for (const K::EntityId corpse : match.World().Keys<PW::Corpse>()) {
            if (std::find(before.begin(), before.end(), corpse) == before.end()) return corpse;
        }
        FAIL("no corpse");
        return K::EntityId{0};
    };
    const K::EntityId ofCube = kill(cube);
    const K::EntityId ofPlayer = kill(player);
    match.Run(2);
    const auto slots = [&](const K::EntityId corpse) { return PW::StandingSlots(rules, match.World(), corpse).value(); };
    CHECK_MESSAGE(match.World().Get<PW::Corpse>(ofCube)->character == kCube.value, "[mb-kind-corpse]");
    CHECK_MESSAGE(match.World().Get<PW::Corpse>(ofPlayer)->character == kPlayer.value, "[mb-kind-corpse]");
    CHECK_MESSAGE(*match.World().Get<PW::DisplayName>(ofCube) == PW::DisplayName{PW::OwnName{"箱の残骸"}}, "[mb-kind-corpse-name]");
    CHECK_MESSAGE(*match.World().Get<PW::DisplayName>(ofPlayer) == PW::DisplayName{PW::OwnName{"死体"}}, "[mb-kind-corpse-name]");
    REQUIRE_MESSAGE(slots(ofCube).size() == 2U, "[mb-kind-corpse-slots]");
    CHECK_MESSAGE(slots(ofCube)[0].name == "maw", "[mb-kind-corpse-slots]");
    CHECK_MESSAGE(slots(ofPlayer).size() == rules.characters.Player().equipmentSlots.size(), "[mb-kind-corpse-slots]");
    // The cube's: its body laid down (it has no pose). The player's: around the pose it lies in.
    const Math::Vec3 low = BoxOf(match.World(), ofCube);
    CHECK_MESSAGE(low.x == doctest::Approx(0.4F), "[mb-kind-corpse-shape]");
    CHECK_MESSAGE(low.y == doctest::Approx(0.4F), "[mb-kind-corpse-shape]");
    CHECK_MESSAGE(low.z == doctest::Approx(0.4F), "[mb-kind-corpse-shape]");
    CHECK_MESSAGE(BoxOf(match.World(), ofPlayer).z > 0.6F, "[mb-kind-corpse-shape] the player's is longer");
    for (int i = 0; i < 600 && match.World().Get<PW::PlayerCombat>(cube)->life == sim::LifeState::Dead; ++i) match.Run(1);
    REQUIRE(match.World().Get<PW::PlayerCombat>(cube)->life == sim::LifeState::Alive);
    CHECK_MESSAGE(match.World().Get<PW::PlayerCombat>(cube)->hp == 60'000U, "[mb-kind-respawn]");
    REQUIRE(match.World().Get<PW::PartHealth>(cube) != nullptr);
    CHECK_MESSAGE(match.World().Get<PW::PartHealth>(cube)->hp[1] == 20'000U, "[mb-kind-respawn] its parts' own");
}

// A Client may meet a kind its content does not have in the frames before it leaves a Match of other content.
TEST_CASE("world: kinds: a number the table does not have is a kind of nothing: it neither moves nor is struck, and stops nothing") {
    KindMatch match;
    const PW::GameRules& rules = *match.World().Resource<PW::GameRules>();
    CHECK_MESSAGE(PW::KindOf(rules, kUnknown).parts.list.empty(), "[mb-kind-unknown]");
    CHECK_MESSAGE(PW::KindOf(rules, kUnknown).hitShapes.empty(), "[mb-kind-unknown]");
    const K::EntityId a = match.Add(kPlayer, {5, 0, 3});
    const K::EntityId stranger = match.Add(kUnknown, {5, 0, 8}, kHalfTurn);
    PW::PlayerInput forward{.yaw = kHalfTurn, .present = 1};
    forward.forward = 1.0F;
    match.Steer(stranger, forward);
    match.Run(30);
    CHECK_MESSAGE(match.World().Get<PW::PlayerBody>(stranger)->feet.z == 8.0F, "[mb-kind-unknown]");
    CHECK_MESSAGE(match.Fire(a).target == 0U, "[mb-kind-unknown]");
    const K::EntityId corpse = match.nextItem++;
    match.World().Insert(corpse, PW::Corpse{.character = kUnknown.value, .user = 9'000, .at = {7.0F, 0.0F, 7.0F}, .yaw = 0.0F, .tick = TickOf(match.World())});
    match.Run(4);
    const auto slots = PW::StandingSlots(rules, match.World(), corpse);
    CHECK_MESSAGE((slots.has_value() && slots->empty()), "[mb-kind-unknown] its corpse");
}

// What a corpse holds and is called is not sent: a Client works it out of the corpse (container-on-object 2.2), in the
// step after the corpse came at the latest.
TEST_CASE("world: kinds: a Client gives a corpse the slots and the name of its own kind, as the Match does, in the step after it came") {
    Session session(1, 4, 0, ThreeKinds(), {}, 60, std::nullopt, ThreeKinds());
    session.Frames(90);
    const auto rules = [](K::World& world) -> const PW::GameRules& { return *world.Resource<PW::GameRules>(); };
    for (const PW::CharacterKindId kind : {kCube, kPlayer}) {
        CAPTURE(int{kind.value});
        const K::EntityId corpse = 7'300'001 + kind.value;
        session.Match().Insert(corpse, PW::Corpse{.character = kind.value, .user = 9'000, .at = {7.0F, 0.0F, 7.0F}, .yaw = 0.0F, .tick = TickOf(session.Match())});
        int waited = 0;
        for (; waited < 120 && session.Client(0).Get<PW::Corpse>(corpse) == nullptr; ++waited) session.Frames(1);
        REQUIRE(session.Client(0).Get<PW::Corpse>(corpse) != nullptr);
        for (const std::uint64_t came = TickOf(session.Client(0)); waited < 240 && session.Client(0).Get<PW::Container>(corpse) == nullptr && TickOf(session.Client(0)) == came; ++waited) {
            session.Frames(1);
        }
        REQUIRE_MESSAGE(session.Client(0).Get<PW::Container>(corpse) != nullptr, "[pvp-container-client] a step later at the latest");
        for (K::World* world : {&session.Match(), &session.Client(0)}) {
            const auto slots = PW::StandingSlots(rules(*world), *world, corpse);
            REQUIRE_MESSAGE(slots.has_value(), "[pvp-container-client]");
            CHECK_MESSAGE(std::ranges::equal(*slots, PW::KindOf(rules(*world), kind).equipmentSlots), "[pvp-container-client]");
            CHECK_MESSAGE(*world->Get<PW::DisplayName>(corpse) == PW::DisplayName{PW::OwnName{kind.value == kCube.value ? "箱の残骸" : "死体"}}, "[pvp-container-client]");
        }
    }
}

TEST_CASE("world: kinds: a kind that does not load stops the content, naming it and its file") {
    const auto refused = [](const auto& change, const std::string& why) {
        const ContentFolder folder;
        WriteKinds(folder);
        change(folder);
        std::string error;
        CAPTURE(why);
        CHECK_FALSE_MESSAGE(C::LoadCharacters(folder.root.string(), {}, error).has_value(), "[mb-kinds-refused] " << why);
        CHECK_MESSAGE(error.find(why) != std::string::npos, "[mb-kinds-refused] " << error);
    };
    refused([](const ContentFolder& f) { f.Write("characters/characters.json", R"({"version": 1})"); }, "characters/characters.json: unsupported version");
    refused([](const ContentFolder& f) { std::filesystem::remove(f.root / "characters/cube/character.json"); }, "characters/cube/character.json: ");
    refused([](const ContentFolder& f) { f.Write("characters/cube/character.json", R"({"version": 8})"); },
            "characters/cube/character.json: unsupported version");
    refused([](const ContentFolder& f) { f.Write("characters/cube/hitbox.json", kPostHits); },
            "characters/cube/character.json: hitbox.json: the character has no part 'wood'");
    // Which is which: by their ids, whatever their folders are called.
    refused([](const ContentFolder& f) { f.Write("characters/post/character.json", ContentFolder::ReadText(f.root / "characters/cube/character.json")); },
            "characters/post/character.json: another character is 'cube'");
    refused([](const ContentFolder& f) { f.Write("characters/characters.json", R"({"version": 2, "player": "player", "characters": ["cube/character.json"]})"); },
            "characters/characters.json: player names 'player', none of the characters");
    // Without a model only boxes are drawn, and there is no bone to hang a shape on.
    refused([](const ContentFolder& f) {
        f.Write("characters/cube/hitbox.json", HitboxHead() + R"("shapes": [{"part": "shell", "kind": "box", "offset": [0, 0.2, 0], "half": [0.4, 0.2, 0.4]},
            {"part": "core", "kind": "sphere", "offset": [0, 0.6, 0], "radius": 0.2}]})");
    }, "characters/cube/character.json: hitbox.json: a shape that is not a box");
    refused([](const ContentFolder& f) {
        f.Write("characters/cube/hitbox.json", HitboxHead() + R"("shapes": [{"part": "shell", "kind": "box", "offset": [0, 0.2, 0], "half": [0.4, 0.2, 0.4]},
            {"part": "core", "kind": "sphere", "bone": "Head", "offset": [0, 0.6, 0], "radius": 0.2}]})");
    }, "characters/cube/hitbox.json: ");
}

TEST_CASE("world: kinds: a default weapon of any kind is one of the weapon table without a magazine") {
    const auto refused = [](const std::string& name, std::string armed, const std::string& weapon, const std::string& why) {
        const ContentFolder folder;
        WriteKinds(folder);
        armed.replace(armed.find("\"remains_seconds\""), 0, "\"default_weapon\": \"" + weapon + "\", ");
        folder.Kind(name, armed, name == "cube" ? kCubeHits : kPostHits);
        std::string error;
        CHECK_FALSE_MESSAGE(PW::LoadGameContent(folder.root.string(), error).has_value(), "[mb-kind-default-weapon] " << name << " " << weapon);
        CHECK_MESSAGE(error.find("characters/" + name + "/character.json: its default_weapon '" + weapon + "' " + why) != std::string::npos,
                      "[mb-kind-default-weapon] " << error);
    };
    refused("cube", kCubeCharacter, "no_such/weapon.json", "is not in weapons/weapons.json");
    refused("cube", kCubeCharacter, ShippedContent()->weapons.front().path, "has a magazine");
    // The last of the list too, not only the first.
    refused("post", kPostCharacter, "no_such/weapon.json", "is not in weapons/weapons.json");
}

TEST_CASE("world: kinds: the line of a name has one text in the whole content, whichever file says it") {
    const auto load = [](const std::string& line, const std::string& text) {
        const ContentFolder folder;
        WriteKinds(folder);
        const std::string own = R"({"line": "character.cube.corpse_name", "text": "箱の残骸"})";
        std::string cube = kCubeCharacter;
        cube.replace(cube.find(own), own.size(), R"({"line": ")" + line + R"(", "text": ")" + text + R"("})");
        folder.Kind("cube", cube, kCubeHits);
        std::string error;
        return PW::LoadGameContent(folder.root.string(), error) ? std::string() : error;
    };
    {
        // Its own name's line, which the player's corpse has.
        const ContentFolder folder;
        WriteKinds(folder);
        std::string post = kPostCharacter;
        folder.Kind("post", post.insert(post.find("\"remains_seconds\""), R"("name": {"line": "character.player.corpse_name", "text": "柱"}, )"), kPostHits);
        std::string error;
        CHECK_FALSE_MESSAGE(PW::LoadGameContent(folder.root.string(), error).has_value(), "[boss-name-line]");
        CHECK_MESSAGE(error.find("characters/post/character.json: the line 'character.player.corpse_name' has another text") != std::string::npos, "[boss-name-line] " << error);
    }
    CHECK_MESSAGE(load("character.player.corpse_name", "死体").empty(), "[ml-corpse-name-line] the same text");
    // The player's file is read after the cube's, an item's after both.
    CHECK_MESSAGE(load("character.player.corpse_name", "残骸").find("characters/player/character.json: the line 'character.player.corpse_name' has another text") != std::string::npos,
                  "[ml-corpse-name-line] another character's");
    CHECK_MESSAGE(load("item.nail_ammo.name", "残骸").find("items/nail_ammo/item.json: the line 'item.nail_ammo.name' has another text") != std::string::npos,
                  "[ml-corpse-name-line] an item's");
}

TEST_CASE("world: kinds: the characters' digest follows every kind's values of play, not the colors of its blocks, its names or its sounds") {
    const C::CharacterTable& kinds = ThreeKinds()->characters;
    const std::uint64_t base = PW::CharacterDigest(kinds);
    CHECK(base != ShippedContent()->characterDigest);
    const auto table = [&](const auto& change) {
        C::CharacterTable copy = kinds;
        change(copy);
        return PW::CharacterDigest(copy);
    };
    CHECK_MESSAGE(table([](auto& t) { t.player = 0; }) != base, "[mb-digest-table] which the players play");
    CHECK_MESSAGE(table([](auto& t) { t.kinds.pop_back(); }) != base, "[mb-digest-table] how many");
    CHECK_MESSAGE(table([](auto& t) { std::swap(t.kinds[0], t.kinds[2]); }) != base, "[mb-digest-table] their order: their numbers");
    const auto cube = [&](const auto& change) { return table([&](auto& t) { change(t.kinds[kCube.value]); }); };
    CHECK_MESSAGE(cube([](auto& k) { k.name = "block"; }) != base, "[mb-digest-kind] its name");
    CHECK_MESSAGE(cube([](auto& k) { k.bodySize.height += 0.01F; }) != base, "[mb-digest-kind] its body");
    CHECK_MESSAGE(cube([](auto& k) { k.movementAbility->movementSpeed += 0.5F; }) != base, "[mb-digest-kind] its movement");
    CHECK_MESSAGE(cube([](auto& k) { k.movementAbility.reset(); }) != base, "[mb-digest-kind] whether it moves");
    CHECK_MESSAGE(cube([](auto& k) { k.stats.maximumHp += 1; }) != base, "[mb-digest-kind] its health");
    CHECK_MESSAGE(cube([](auto& k) { k.parts.list.back().permille += 1; }) != base, "[mb-digest-kind] a part");
    CHECK_MESSAGE(cube([](auto& k) { k.equipmentSlots.pop_back(); }) != base, "[mb-digest-kind] its slots");
    CHECK_MESSAGE(cube([](auto& k) { k.defaultWeapon = "unarmed/weapon.json"; }) != base, "[mb-digest-kind] its default weapon");
    // Its attacks, each value of one.
    const auto armed = [&](const auto& change) {
        return cube([&](auto& k) {
            sim::MeleeAttack slam{"slam", 25'000, 1.0F, 60.0F, 0.8, 0.6, 2.0};
            change(slam);
            k.attacks.push_back(slam);
        });
    };
    const std::uint64_t slams = armed([](sim::MeleeAttack&) {});
    CHECK_MESSAGE(slams != base, "[ms-digest] whether it attacks");
    CHECK_MESSAGE(armed([](sim::MeleeAttack& a) { a.name = "poke"; }) != slams, "[ms-digest]");
    CHECK_MESSAGE(armed([](sim::MeleeAttack& a) { a.damage += 1; }) != slams, "[ms-digest]");
    CHECK_MESSAGE(armed([](sim::MeleeAttack& a) { a.reachMetres += 0.1F; }) != slams, "[ms-digest]");
    CHECK_MESSAGE(armed([](sim::MeleeAttack& a) { a.arcDegrees += 1.0F; }) != slams, "[ms-digest]");
    CHECK_MESSAGE(armed([](sim::MeleeAttack& a) { a.windupSeconds += 0.1; }) != slams, "[ms-digest]");
    CHECK_MESSAGE(armed([](sim::MeleeAttack& a) { a.recoverySeconds += 0.1; }) != slams, "[ms-digest]");
    CHECK_MESSAGE(armed([](sim::MeleeAttack& a) { a.cooldownSeconds += 0.1; }) != slams, "[ms-digest]");
    const auto giving = [&](std::vector<sim::GivenEffect> gives) { return armed([&](sim::MeleeAttack& a) { a.gives = std::move(gives); }); };
    const sim::GivenEffect bleeding{.effect = {.id = "bleeding", .effect = std::nullopt}, .seconds = 30.0};
    const std::uint64_t gives = giving({bleeding});
    CHECK_MESSAGE(gives != slams, "[mg-digest] whether it gives an effect");
    CHECK_MESSAGE(giving({bleeding, {.effect = {.id = "lame", .effect = std::nullopt}, .seconds = 30.0}}) != gives, "[mg-digest] how many");
    CHECK_MESSAGE(giving({{.effect = {.id = "lame", .effect = std::nullopt}, .seconds = 30.0}}) != gives, "[mg-digest] which");
    CHECK_MESSAGE(giving({{.effect = bleeding.effect, .seconds = 31.0}}) != gives, "[mg-digest] how long");
    CHECK_MESSAGE(giving({{.effect = bleeding.effect, .seconds = std::nullopt}}) != gives, "[mg-digest] until it is cured");
    const auto landing = [&](const auto& change) {
        return armed([&](sim::MeleeAttack& a) {
            a.shape = sim::AttackShape::Circle;
            a.landings = 1;
            a.moves = {sim::PartMove{.part = sim::HitPart{1}, .landing = 0, .offset = {0.0F, 1.0F, 0.0F}, .aboveMetres = 3.0F, .dropSeconds = 0.2, .returnSeconds = 0.3}};
            a.exposes = sim::Exposure{sim::HitPart{1}, 0.5};
            change(a);
        });
    };
    const std::uint64_t lands = landing([](sim::MeleeAttack&) {});
    CHECK_MESSAGE(lands != slams, "[pb-digest]");
    CHECK_MESSAGE(landing([](sim::MeleeAttack& a) { a.shape = sim::AttackShape::Box; }) != lands, "[pb-digest] shape");
    CHECK_MESSAGE(landing([](sim::MeleeAttack& a) { a.radiusMetres += 0.1F; }) != lands, "[pb-digest] radius");
    CHECK_MESSAGE(landing([](sim::MeleeAttack& a) { a.widthMetres += 0.1F; }) != lands, "[pb-digest] width");
    CHECK_MESSAGE(landing([](sim::MeleeAttack& a) { a.heightMetres += 0.1F; }) != lands, "[pb-digest] height");
    CHECK_MESSAGE(landing([](sim::MeleeAttack& a) { a.aim = sim::AttackAim::Turns; }) != lands, "[pb-digest] aim");
    CHECK_MESSAGE(landing([](sim::MeleeAttack& a) { a.landings = 2; }) != lands, "[pb-digest] landings");
    CHECK_MESSAGE(landing([](sim::MeleeAttack& a) { a.moves.clear(); }) != lands, "[pb-digest] moves");
    CHECK_MESSAGE(landing([](sim::MeleeAttack& a) { a.moves.front().part = sim::HitPart{2}; }) != lands, "[pb-digest] which part moves");
    CHECK_MESSAGE(landing([](sim::MeleeAttack& a) { a.moves.front().landing = 1; }) != lands, "[pb-digest] to which landing");
    CHECK_MESSAGE(landing([](sim::MeleeAttack& a) { a.moves.front().offset.x += 0.1F; }) != lands, "[pb-digest] offset");
    CHECK_MESSAGE(landing([](sim::MeleeAttack& a) { a.moves.front().offset.y += 0.1F; }) != lands, "[pb-digest] offset");
    CHECK_MESSAGE(landing([](sim::MeleeAttack& a) { a.moves.front().offset.z += 0.1F; }) != lands, "[pb-digest] offset");
    CHECK_MESSAGE(landing([](sim::MeleeAttack& a) { a.moves.front().aboveMetres += 0.1F; }) != lands, "[pb-digest] above");
    CHECK_MESSAGE(landing([](sim::MeleeAttack& a) { a.moves.front().dropSeconds += 0.1; }) != lands, "[pb-digest] drop");
    CHECK_MESSAGE(landing([](sim::MeleeAttack& a) { a.moves.front().returnSeconds += 0.1; }) != lands, "[pb-digest] return");
    const std::uint64_t faces = landing([](sim::MeleeAttack& a) { a.facingDegrees = 60.0F; });
    CHECK_MESSAGE(faces != lands, "[mb-facing-digest] whether it has to face whom it strikes at");
    CHECK_MESSAGE(landing([](sim::MeleeAttack& a) { a.facingDegrees = 90.0F; }) != faces, "[mb-facing-digest] how nearly");
    CHECK_MESSAGE(landing([](sim::MeleeAttack& a) { a.exposes.reset(); }) != lands, "[pb-digest] exposes");
    CHECK_MESSAGE(landing([](sim::MeleeAttack& a) { a.exposes->part = sim::HitPart{2}; }) != lands, "[pb-digest] exposes which");
    CHECK_MESSAGE(landing([](sim::MeleeAttack& a) { a.exposes->seconds += 0.1; }) != lands, "[pb-digest] exposes how long");
    const auto throwing = [&](const auto& change) {
        return armed([&](sim::MeleeAttack& a) {
            a.shape = sim::AttackShape::Bolt;
            a.bolt = sim::BoltThrow{0.3, 0.5F, {12.0F, 10.0F, 0.2F, 1.15F}};
            change(*a.bolt);
        });
    };
    const std::uint64_t throws = throwing([](sim::BoltThrow&) {});
    CHECK_MESSAGE(throws != slams, "[pbolt-digest]");
    CHECK_MESSAGE(throwing([](sim::BoltThrow& b) { b.lockSeconds += 0.1; }) != throws, "[pbolt-digest] when its way is chosen");
    CHECK_MESSAGE(throwing([](sim::BoltThrow& b) { b.lead += 0.1F; }) != throws, "[pbolt-digest] lead");
    CHECK_MESSAGE(throwing([](sim::BoltThrow& b) { b.flies.metres += 0.1F; }) != throws, "[pbolt-digest] how far");
    CHECK_MESSAGE(throwing([](sim::BoltThrow& b) { b.flies.metresPerSecond += 0.1F; }) != throws, "[pbolt-digest] how fast");
    CHECK_MESSAGE(throwing([](sim::BoltThrow& b) { b.flies.radiusMetres += 0.1F; }) != throws, "[pbolt-digest] how big");
    CHECK_MESSAGE(throwing([](sim::BoltThrow& b) { b.flies.fromHeightMetres += 0.1F; }) != throws, "[pbolt-digest] from how high");
    CHECK_MESSAGE(cube([](auto& k) { *k.remainsSeconds += 1.0; }) != base, "[mb-digest-kind] how long it lies dead");
    CHECK_MESSAGE(cube([](auto& k) { k.remainsSeconds.reset(); }) != base, "[mb-digest-kind] whether it goes");
    CHECK_MESSAGE(cube([](auto& k) { k.corpseSlots = 6; }) != base, "[ml-digest-kind] its corpse's slots");
    CHECK_MESSAGE(cube([](auto& k) { k.hitShapes.front().half.x += 0.1F; }) != base, "[mb-digest-kind] a hit shape");
    CHECK_MESSAGE(cube([](auto& k) { k.labelShape.reset(); }) != base, "[mb-digest-kind] what its name hangs from");
    CHECK_MESSAGE(cube([&](auto& k) { k.rig = kinds.Player().rig; }) != base, "[mb-digest-kind] whether it has a model");
    CHECK_MESSAGE(cube([](auto& k) { k.blocks.front().x += 0.1F; }) == base, "[mb-digest-colors] the picture's alone");
    // Its moods, which the Match tells a Client by their places.
    const auto moody = [&](const std::vector<std::string>& moods) { return cube([&](auto& k) { k.moods = moods; }); };
    CHECK_MESSAGE(moody({"calm"}) != base, "[mv-digest] whether it has moods");
    CHECK_MESSAGE(moody({"calm", "hunt"}) != moody({"calm"}), "[mv-digest] how many");
    CHECK_MESSAGE(moody({"wary"}) != moody({"calm"}), "[mv-digest] a name");
    CHECK_MESSAGE(moody({"hunt", "calm"}) != moody({"calm", "hunt"}), "[mv-digest] their order: their numbers");
    CHECK_MESSAGE(cube([](auto& k) { k.corpseName->text = "x"; }) == base, "[ml-digest-corpse-name] the picture's alone");
    CHECK_MESSAGE(cube([](auto& k) { k.shownName = sim::ItemLine{"character.cube.name", "x"}; }) == base, "[boss-digest-name] the picture's alone");
    const ContentFolder folder;
    WriteKinds(folder);
    std::string sounding = kCubeCharacter;
    folder.Kind("cube", sounding.insert(sounding.find("\"remains_seconds\""), R"("sounds": {"falls": {"clip": "a", "volume": 1, "group": "effects"}}, )"), kCubeHits);
    std::string error;
    const auto sounds = PW::LoadGameContent(folder.root.string(), error);
    REQUIRE_MESSAGE(sounds.has_value(), error);
    CHECK_MESSAGE(sounds->characterDigest == base, "[boss-digest-sounds] the picture's alone");
}
