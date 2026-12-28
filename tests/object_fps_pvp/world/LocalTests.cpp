// The game's Local end (world/PvpWorld.hpp, WorldEnd::Local; game-flow declaration 3.3): a single player's World, no
// net and no rollback, its own authority.
#include <doctest/doctest.h>

#include "WorldTestSupport.hpp"

#include "object_fps_pvp/world/ContentHash.hpp"
#include "object_fps_pvp/world/Monsters.hpp"
#include "object_fps_pvp/world/Scene.hpp"

using namespace object_fps_pvp::test;

namespace {

std::unique_ptr<O::Product> BuildLocal(const std::size_t spawn, const std::uint64_t user = 9, std::vector<PW::CarriedItem> carried = {},
                                       std::shared_ptr<const PW::GameContent> content = ShippedContent()) {
    O::ProductDescription description;
    description.name = "pvp-solo";
    ReadShippedMaps(description);
    description.worlds.push_back(
        Stepped(PW::LocalWorld({.content = std::move(content), .arena = 0, .localUser = user, .spawn = spawn, .carried = {{user, std::move(carried)}}})));
    auto built = O::Product::Build(std::move(description), O::MakeRegisteredUnits());
    REQUIRE_MESSAGE(static_cast<bool>(built), Reported(built));
    auto product = std::move(built).value();
    Generate(*product);
    return product;
}

} // namespace

TEST_CASE("world: a Local World seats its own player at the spawn it was given, without net, and moves it by its input") {
    const object_fps_pvp::sim::ArenaContent& arena = ShippedContent()->arenas[0];
    REQUIRE(arena.spawns.size() >= 2);
    auto product = BuildLocal(1);
    K::World& world = GameWorld(*product);
    CHECK_FALSE_MESSAGE(world.Types().ResourceIdOf<N::NetWorldLink>().has_value(), "[pvp-local-no-net] no net in the World");
    REQUIRE(static_cast<bool>(product->RunFrame()));
    const K::EntityId player = PlayerOf(world, 9);
    REQUIRE_MESSAGE(player != 0, "[pvp-local-seated] the local user's player is there");
    CHECK_MESSAGE(PW::OwnPlayer(world) == player, "it is the World's own player (it has a PlayerInput)");
    const GYO::Engine::Math::Vec3 start = world.Get<PW::PlayerBody>(player)->feet;
    CHECK_MESSAGE(GYO::Engine::Math::Length(start - arena.spawns[1].position) < 1e-3F, "[pvp-local-spawn] at spawn 1");
    CHECK(world.Resource<PW::MatchInfo>()->wallsDigest != 0);
    // One player only, frame after frame.
    REQUIRE(static_cast<bool>(product->RunFrame()));
    std::size_t players = 0;
    for (const K::EntityId id : world.Entities()) players += world.Get<PW::Owner>(id) != nullptr ? 1 : 0;
    CHECK(players == 1);
    // The input the World's product writes moves it.
    for (int i = 0; i < 32; ++i) {
        PW::PlayerInput input;
        input.present = 1;
        input.Hold(PW::kHoldReady, true);  // the Client is ready: the Local World starts (StartMatch) and the input counts
        input.forward = 1.0F;
        input.yaw = world.Get<PW::PlayerBody>(player)->yaw;
        world.Insert(player, input);
        REQUIRE(static_cast<bool>(product->RunFrame()));
    }
    CHECK_MESSAGE(GYO::Engine::Math::Length(world.Get<PW::PlayerBody>(player)->feet - start) > 0.5F, "[pvp-local-moves]");
}

TEST_CASE("world: a Local World's player of a kind with parts of their own HP has them whole") {
    auto content = std::make_shared<PW::GameContent>(*ShippedContent());
    PartOf(PlayerKindOf(*content), "leg").maximumHp = 30'000;
    content->characterDigest = PW::CharacterDigest(content->characters);
    auto product = BuildLocal(0, 9, {}, content);
    REQUIRE(static_cast<bool>(product->RunFrame()));
    const K::EntityId player = PlayerOf(GameWorld(*product), 9);
    REQUIRE(player != 0);
    const PW::PartHealth* health = GameWorld(*product).Get<PW::PartHealth>(player);
    REQUIRE_MESSAGE(health != nullptr, "[lt-local-spawn-whole]");
    CHECK_MESSAGE((health->hp == std::vector<std::uint32_t>{0, 0, 30'000, 0}), "[lt-local-spawn-whole]");
}

TEST_CASE("world: a Local World brings out its scene's monsters, and its player kills one") {
    auto content = std::make_shared<PW::GameContent>(*ShippedContent());
    std::string error;
    auto scene = PW::ParseScene(R"({"version": 1, "id": "room", "objects": [{"id": 701, "set": "monsters",
        "data": {"at": [5, 0, 6.3], "yaw": 3.14159265, "spawn": "hooded_spirit"}}]})",
                                content->kinds, PW::SceneTables{PW::ItemTables{content->weapons, content->items}, content->loot, content->monsterSpawns}, error);
    REQUIRE_MESSAGE(scene.has_value(), error);
    content->scenes[0] = std::move(*scene);
    auto product = BuildLocal(0, 9, {}, content);
    K::World& world = GameWorld(*product);
    const auto run = [&](const int frames, const bool punch) {
        for (int i = 0; i < frames; ++i) {
            if (const K::EntityId player = PlayerOf(world, 9)) {
                PW::PlayerInput input{.pitch = 0.4F, .present = 1};
                input.Hold(PW::kHoldReady, true);
                input.Press(PW::kPressFire, punch);
                world.Insert(player, input);
            }
            REQUIRE(static_cast<bool>(product->RunFrame()));
        }
    };
    run(10, false);
    const std::vector<K::EntityId> monsters = world.Keys<PW::MonsterBody>();
    REQUIRE_MESSAGE(monsters.size() == 1, "[mb-local] it is there");
    world.GetMut<PW::MonsterHealth>(monsters.front())->hp = 1;
    run(1, true);
    CHECK_MESSAGE(!world.Get<PW::MonsterHealth>(monsters.front())->Alive(), "[mb-local] a punch kills it");
    CHECK_MESSAGE(world.Get<PW::MonsterHealth>(monsters.front())->killer == PlayerOf(world, 9), "[mb-local]");
    run(64 * 3 + 2, false);
    CHECK_MESSAGE(world.Keys<PW::MonsterBody>().empty(), "[mb-local] and it goes");
}

TEST_CASE("world: a Local World's monster hunts its player and strikes it") {
    auto content = std::make_shared<PW::GameContent>(*ContentAsShipped());
    std::string error;
    auto scene = PW::ParseScene(R"({"version": 1, "id": "room", "objects": [{"id": 701, "set": "monsters",
        "data": {"at": [5, 0, 10], "yaw": 3.14159265, "spawn": "hooded_spirit"}}]})",
                                content->kinds, PW::SceneTables{PW::ItemTables{content->weapons, content->items}, content->loot, content->monsterSpawns}, error);
    REQUIRE_MESSAGE(scene.has_value(), error);
    content->scenes[0] = std::move(*scene);
    auto product = BuildLocal(0, 9, {}, content);
    K::World& world = GameWorld(*product);
    // It stands and does nothing but be ready.
    PW::PlayerInput ready{.present = 1};
    ready.Hold(PW::kHoldReady, true);
    for (int step = 0; step < 64 * 5; ++step) {
        if (const K::EntityId player = PlayerOf(world, 9)) world.Insert(player, ready);
        REQUIRE(static_cast<bool>(product->RunFrame()));
    }
    const K::EntityId player = PlayerOf(world, 9);
    REQUIRE(player != 0);
    CHECK_MESSAGE(world.Get<PW::PlayerCombat>(player)->hp < 100'000U, "[ms-local]");
    REQUIRE(world.Get<PW::HitLog>(player)->Last() != nullptr);
    CHECK_MESSAGE(world.Get<PW::HitLog>(player)->Last()->attacker == world.Keys<PW::MonsterBody>().front(), "[ms-local]");
}

TEST_CASE("world: a Local World's spawn index wraps around the arena's spawns") {
    const object_fps_pvp::sim::ArenaContent& arena = ShippedContent()->arenas[0];
    auto product = BuildLocal(arena.spawns.size());
    REQUIRE(static_cast<bool>(product->RunFrame()));
    K::World& world = GameWorld(*product);
    const K::EntityId player = PlayerOf(world, 9);
    REQUIRE(player != 0);
    CHECK(GYO::Engine::Math::Length(world.Get<PW::PlayerBody>(player)->feet - arena.spawns[0].position) < 1e-3F);
}

TEST_CASE("world: a Local World is its own authority: its dead player respawns, and the death is counted once") {
    auto product = BuildLocal(0);
    K::World& world = GameWorld(*product);
    REQUIRE(static_cast<bool>(product->RunFrame()));
    const K::EntityId player = PlayerOf(world, 9);
    REQUIRE(player != 0);
    // Killed (as JudgeShots leaves a player: to respawn some steps later).
    PW::PlayerCombat dead = *world.Get<PW::PlayerCombat>(player);
    dead.hp = 0;
    dead.life = object_fps_pvp::sim::LifeState::Dead;
    dead.respawnTick = TickOf(world) + 10;
    world.Insert(player, dead);
    // The hits of the life that ended.
    world.GetMut<PW::HitLog>(player)->hits = {PW::Hit{TickOf(world), 77, object_fps_pvp::test::PartNamed("body")}};
    for (int i = 0; i < 16; ++i) REQUIRE(static_cast<bool>(product->RunFrame()));
    const PW::PlayerCombat& now = *world.Get<PW::PlayerCombat>(player);
    CHECK_MESSAGE(now.life == object_fps_pvp::sim::LifeState::Alive, "[pvp-local-respawns] RespawnPlayers runs in a Local World");
    CHECK(now.lives == 2);
    // Without net the entry only applies: the new life has no hits, and no history is made.
    CHECK_MESSAGE(world.Get<PW::HitLog>(player)->Count() == 0, "[pvp-local-hitlog-clear] the respawn empties the HitLog");
    CHECK(world.Get<N::DiffHistory<PW::HitLog>>(player) == nullptr);
    CHECK_MESSAGE(world.Resource<PW::LocalDeaths>()->count == 1, "[pvp-local-deaths] the death is counted once");
}

TEST_CASE("world: a Local World's player enters with its list; CarriedOf gives it back in the slots' order, not the list's") {
    // The list in another order than the slots', with one entry the entry refuses (save-loadout declaration 6.2).
    const std::vector<PW::CarriedItem> list = {
        {"nail_ammo", "pocket_3", 0, 25}, {"ghost", "secondary", 0, 0}, {"nailer_v2", "primary", 7, 0}, {"nail_ammo", "pocket_1", 0, 60}};
    auto product = BuildLocal(0, 9, list);
    K::World& world = GameWorld(*product);
    REQUIRE(static_cast<bool>(product->RunFrame()));
    const K::EntityId player = PlayerOf(world, 9);
    REQUIRE(player != 0);
    const K::EntityId nailer = PW::ItemInSlot(world, player, 1);
    REQUIRE_MESSAGE(nailer != 0, "[sv-local-entry] the Nailer in its slot");
    CHECK_MESSAGE(world.Get<PW::Magazine>(nailer)->rounds == 7U, "[sv-local-entry] its magazine");
    CHECK_MESSAGE(world.Get<PW::Stack>(PW::ItemInSlot(world, player, 5))->count == 25U, "[sv-local-entry] the stack in pocket_3");
    CHECK(world.Get<PW::Stack>(PW::ItemInSlot(world, player, 3))->count == 60U);
    const PW::CarriedAtEntry& entry = *world.Resource<PW::CarriedAtEntry>();
    REQUIRE_MESSAGE(entry.refused.size() == 1, "[sv-local-refused]");
    CHECK_MESSAGE(entry.refused[0].index == 1U, "[sv-local-refused] its place in the list");
    CHECK_MESSAGE(entry.byUser.empty(), "[sv-local-entry] the list is used once");
    // The held items' list is in the list's order; CarriedOf is in the slots' order, with each one's state as it is now.
    world.GetMut<PW::Magazine>(nailer)->rounds = 3;
    const std::vector<PW::CarriedItem> carried = PW::CarriedOf(world, player);
    CHECK_MESSAGE(carried == (std::vector<PW::CarriedItem>{{"nailer_v2", "primary", 3, 0}, {"nail_ammo", "pocket_1", 0, 60}, {"nail_ammo", "pocket_3", 0, 25}}),
                  "[sv-carried-of] in the slots' order");
    const PW::HeldItems* held = world.Get<PW::HeldItems>(player);
    REQUIRE(held != nullptr);
    REQUIRE(held->size() == 3);
    CHECK_MESSAGE(world.Get<PW::ItemIn>(*held->begin())->slot != 1U, "the held items' own order is not the slots' (the test sees the difference)");
    CHECK(PW::CarriedOf(world, 0).empty());
}

TEST_CASE("world: a Local World's player enters with a tree; a refusal inside a container is numbered in pre-order; CarriedOf gives the tree back") {
    const std::vector<PW::CarriedItem> list = {
        PW::CarriedItem{"pack_basic", "backpack", 0, 0, {PW::CarriedItem{"nail_ammo", "pack_3", 0, 25}, PW::CarriedItem{"nail_ammo", "pack_19", 0, 1}}},
        PW::CarriedItem{"nailer_v2", "primary", 7, 0}};
    auto product = BuildLocal(0, 9, list);
    K::World& world = GameWorld(*product);
    REQUIRE(static_cast<bool>(product->RunFrame()));
    const K::EntityId player = PlayerOf(world, 9);
    REQUIRE(player != 0);
    const PW::CarriedAtEntry& entry = *world.Resource<PW::CarriedAtEntry>();
    REQUIRE_MESSAGE(entry.refused.size() == 1, "[pvp-i4d-local-refused]");
    CHECK_MESSAGE(entry.refused[0].index == 2U, "[pvp-i4d-local-refused] the backpack 0, its stack 1, the bad slot 2");
    CHECK(entry.refused[0].reason == "the container has no slot of this name");
    const K::EntityId pack = PW::ItemInSlot(world, player, 7);
    REQUIRE(pack != 0);
    world.GetMut<PW::Stack>(PW::ItemInSlot(world, pack, 3))->count = 20;
    CHECK_MESSAGE(PW::CarriedOf(world, player) == (std::vector<PW::CarriedItem>{PW::CarriedItem{"nailer_v2", "primary", 7, 0},
                                                                                PW::CarriedItem{"pack_basic", "backpack", 0, 0, {PW::CarriedItem{"nail_ammo", "pack_3", 0, 20}}}}),
                  "[pvp-i4d-local-carried-of] the tree as it is now, what a single player's settlement writes back");
}
