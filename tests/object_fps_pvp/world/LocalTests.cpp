// The game's Local end (world/PvpWorld.hpp, WorldEnd::Local; game-flow declaration 3.3): a single player's World, no
// net and no rollback, its own authority.
#include <doctest/doctest.h>

#include "WorldTestSupport.hpp"

#include "object_fps_pvp/world/ContentHash.hpp"
#include "object_fps_pvp/world/Monsters.hpp"
#include "object_fps_pvp/world/RoundEnd.hpp"
#include "object_fps_pvp/world/Scene.hpp"

#include "engine/physics_3d/Collider.hpp"

#include <memory>
#include <optional>
#include <utility>
#include <vector>

using namespace object_fps_pvp::test;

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

TEST_CASE("world: a Local World's player begins where it is asked to when it has room there, else at its spawn, and the World says which") {
    using GYO::Engine::Math::Vec3;
    const object_fps_pvp::sim::ArenaContent& arena = ShippedContent()->arenas[0];
    REQUIRE(arena.floor.has_value());
    const Vec3 spawn = arena.spawns[1].position;
    Vec3 inWall{};
    // Where the player is after the first frame, the way it faces, and what the World says of it.
    const auto began = [&](const std::optional<object_fps_pvp::sim::SpawnPoint> start,
                           const std::shared_ptr<const PW::GameContent>& content = ShippedContent()) {
        auto product = BuildLocal(1, 9, {}, content, start);
        K::World& world = GameWorld(*product);
        REQUIRE_FALSE(world.Resource<PW::LocalStart>()->at.has_value());
        REQUIRE(static_cast<bool>(product->RunFrame()));
        const K::EntityId player = PlayerOf(world, 9);
        REQUIRE(player != 0);
        const auto& walls = std::get<GYO::Engine::Physics3d::BoxSet>(world.Get<GYO::Engine::Physics3d::Collider>(PW::kArenaEntity)->shape);
        // The middle of a wall inside the arena's bounds.
        for (const auto& box : walls.Boxes()) {
            const Vec3 middle = (box.minimum + box.maximum) * 0.5F;
            if (middle.x > 1.0F && middle.x < arena.width - 1.0F && middle.z > 1.0F && middle.z < arena.depth - 1.0F && box.minimum.y < 1.0F && box.maximum.y > 0.5F) {
                inWall = {middle.x, *arena.floor, middle.z};
            }
        }
        return std::pair{*world.Get<PW::PlayerBody>(player), *world.Resource<PW::LocalStart>()};
    };
    const auto near = [](const Vec3& a, const Vec3& b) { return GYO::Engine::Math::Length(a - b) < 1e-3F; };

    const Vec3 asked{spawn.x + 0.5F, *arena.floor, spawn.z};
    const auto [body, said] = began(object_fps_pvp::sim::SpawnPoint{asked, 1.25F});
    CHECK_MESSAGE((near(body.feet, asked) && body.yaw == 1.25F), "[pvp-play-start] the player is where it was asked to be, facing as asked");
    CHECK_MESSAGE((said.at && near(*said.at, asked) && !said.moved), "[pvp-play-start] and the World says so");

    const Vec3 inAir{asked.x, *arena.floor + 2.0F, asked.z};
    const auto [flying, saidFlying] = began(object_fps_pvp::sim::SpawnPoint{inAir, 0.0F});
    CHECK_MESSAGE((saidFlying.at && near(*saidFlying.at, inAir) && !saidFlying.moved), "[pvp-play-start] in the air is room: it falls");

    REQUIRE_MESSAGE(inWall.x != 0.0F, "the arena has a wall inside its bounds");
    // Outside the bounds past the wall around them, so nothing but the bounds is in the way.
    const Vec3 none[] = {inWall, {asked.x, *arena.floor - 0.5F, asked.z}, {-3.0F, *arena.floor, asked.z}, {asked.x, *arena.floor, arena.depth + 3.0F}};
    for (const Vec3& at : none) {
        CAPTURE(at.x);
        CAPTURE(at.y);
        CAPTURE(at.z);
        const auto [moved, saidMoved] = began(object_fps_pvp::sim::SpawnPoint{at, 1.25F});
        CHECK_MESSAGE(near(moved.feet, spawn), "[pvp-play-start-no-room] at its spawn");
        CHECK_MESSAGE((saidMoved.at && near(*saidMoved.at, spawn) && saidMoved.moved), "[pvp-play-start-no-room] and the World says it was moved");
    }

    // An arena without a floor: under its kill height.
    auto open = std::make_shared<PW::GameContent>(*ShippedContent());
    open->arenas[0].floor.reset();
    const Vec3 fallen{asked.x, open->arenas[0].killHeight - 1.0F, asked.z};
    const auto [kept, saidKept] = began(object_fps_pvp::sim::SpawnPoint{fallen, 0.0F}, open);
    CHECK_MESSAGE((near(kept.feet, spawn) && saidKept.moved), "[pvp-play-start-no-room] not under the kill height");

    const auto [usual, saidUsual] = began(std::nullopt);
    CHECK(near(usual.feet, spawn));
    CHECK_MESSAGE((saidUsual.at && near(*saidUsual.at, spawn) && !saidUsual.moved), "[pvp-play-start] nothing asked, nothing moved");
}

TEST_CASE("world: a Local World asked for so much time left starts with that much of its limit, everything else as at any start") {
    auto content = std::make_shared<PW::GameContent>(*ShippedContent());
    auto& stage = content->rules.stages.front().layer;
    stage.kinds |= content->rules.stages[*content->FindStage("raid")].layer.kinds; // a table counts where its kind is named
    stage.tables.timeLimit.seconds = 10.0;
    struct Began final {
        std::uint64_t left = 0;
        std::uint64_t gone = 0;
        std::uint64_t before = 0; // the step that starts it less the start it says
        std::vector<std::uint32_t> monsters; // the HP of each
    };
    const auto began = [&](const std::optional<double> timeLeft) {
        auto product = BuildLocal(1, 9, {}, content, std::nullopt, timeLeft);
        K::World& world = GameWorld(*product);
        // Loading takes nothing of it: the player is not ready for longer than some of the times asked for.
        for (int i = 0; i < 128; ++i) REQUIRE(static_cast<bool>(product->RunFrame()));
        REQUIRE(world.Resource<PW::MatchInfo>()->phase != PW::MatchPhase::Playing);
        PW::PlayerInput ready;
        ready.present = 1;
        ready.Hold(PW::kHoldReady, true);
        world.Insert(PlayerOf(world, 9), ready);
        // The next step starts it, whichever frame has one.
        const std::uint64_t starting = TickOf(world) + 1;
        for (int i = 0; i < 4 && world.Resource<PW::MatchInfo>()->phase != PW::MatchPhase::Playing; ++i) REQUIRE(static_cast<bool>(product->RunFrame()));
        const PW::MatchInfo& info = *world.Resource<PW::MatchInfo>();
        REQUIRE(info.phase == PW::MatchPhase::Playing);
        const auto limit = PW::LimitTick(*world.Resource<PW::GameRules>(), info, 1'000'000'000 / 64);
        REQUIRE(limit.has_value());
        Began now{*limit - TickOf(world), TickOf(world) - info.startTick, starting - info.startTick, {}};
        for (const K::EntityId monster : world.Keys<PW::MonsterHealth>()) now.monsters.push_back(world.Get<PW::MonsterHealth>(monster)->hp);
        return now;
    };
    const Began whole = began(std::nullopt);
    // The frame it starts in may have run a step after it.
    const auto isAbout = [](const std::uint64_t left, const std::uint64_t asked) { return left <= asked && left + 2 >= asked; };
    CHECK_MESSAGE((isAbout(whole.left, 640) && whole.gone <= 2), "[pvp-play-time-left] nothing asked: all of it: " << whole.left);
    CHECK_MESSAGE(whole.before == 0, "[pvp-play-time-left] nothing asked: from the step it starts in, none of it gone: " << whole.before);
    REQUIRE_FALSE(whole.monsters.empty());
    for (const auto& [asked, left] : std::vector<std::pair<double, std::uint64_t>>{{1.5, 96}, {10.0, 640}, {1e300, 640}}) {
        CAPTURE(asked);
        const Began now = began(asked);
        CHECK_MESSAGE(isAbout(now.left, left), "[pvp-play-time-left] " << now.left);
        CHECK_MESSAGE(now.before == 640 - left, "[pvp-play-time-left] to the step: " << now.before);
        CHECK_MESSAGE(now.left + now.gone == 640, "[pvp-play-time-left] of the same limit: " << now.gone);
        CHECK_MESSAGE(now.monsters == whole.monsters, "[pvp-play-time-left] the monsters are there, whole");
    }
}

TEST_CASE("world: how much of its limit is over as a match starts is in its digest") {
    const auto hashed = [](const std::uint64_t over) {
        PW::MatchStart start;
        start.over = over;
        K::Hasher h;
        HashValue(h, start);
        return std::vector<std::byte>(h.Data().begin(), h.Data().end());
    };
    CHECK(hashed(1) == hashed(1));
    CHECK_MESSAGE(hashed(1) != hashed(2), "[pvp-play-time-left]");
}

TEST_CASE("world: where a Local World's player is asked to begin is in its digest, every number of it") {
    const auto hashed = [](const std::optional<object_fps_pvp::sim::SpawnPoint>& start) {
        K::Hasher h;
        HashValue(h, PW::LocalSpawn{1, start});
        return std::vector<std::byte>(h.Data().begin(), h.Data().end());
    };
    const auto asked = hashed(object_fps_pvp::sim::SpawnPoint{{1.0F, 2.0F, 3.0F}, 4.0F});
    CHECK_MESSAGE((asked != hashed(std::nullopt)), "[pvp-play-start-digest] asked or not");
    CHECK_MESSAGE((asked != hashed(object_fps_pvp::sim::SpawnPoint{{1.5F, 2.0F, 3.0F}, 4.0F})), "[pvp-play-start-digest] x");
    CHECK_MESSAGE((asked != hashed(object_fps_pvp::sim::SpawnPoint{{1.0F, 2.5F, 3.0F}, 4.0F})), "[pvp-play-start-digest] y");
    CHECK_MESSAGE((asked != hashed(object_fps_pvp::sim::SpawnPoint{{1.0F, 2.0F, 3.5F}, 4.0F})), "[pvp-play-start-digest] z");
    CHECK_MESSAGE((asked != hashed(object_fps_pvp::sim::SpawnPoint{{1.0F, 2.0F, 3.0F}, 4.5F})), "[pvp-play-start-digest] the way it faces");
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
                                content->kinds, PW::SceneTables{PW::ItemTables{content->weapons, content->items}, content->loot, content->monsterSpawns, {}, {}, content->characters.kinds, content->brains}, error);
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
    // Not the shipped one's numbers: how fast it is and how far it reaches are its author's to change.
    auto content = std::make_shared<PW::GameContent>(*ContentWithBrain());
    std::string error;
    auto scene = PW::ParseScene(R"({"version": 1, "id": "room", "objects": [{"id": 701, "set": "monsters",
        "data": {"at": [5, 0, 10], "yaw": 3.14159265, "spawn": "hooded_spirit", "patrol": false}}]})",
                                content->kinds, PW::SceneTables{PW::ItemTables{content->weapons, content->items}, content->loot, content->monsterSpawns, {}, {}, content->characters.kinds, content->brains}, error);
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
    CHECK_MESSAGE(world.Get<PW::PlayerCombat>(player)->hp < content->characters.Player().stats.maximumHp, "[ms-local]");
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
