// The monsters (world/Monsters.hpp; monster-body declaration 10.1: K3, K5 to K11), from outside: a point of the scene
// brings one out, a shot hurts it by its own kind's parts and kills it, its body goes, the next one comes; every Client
// sees what the Match has; and another monster is another folder of data. The kinds and the scenes are the tests' own.
#include <doctest/doctest.h>

#include "GateSupport.hpp"
#include "MonsterTestSupport.hpp"
#include "WorldTestSupport.hpp"

#include "object_fps_pvp/character/CharacterDefinition.hpp"
#include "object_fps_pvp/world/BodyHits.hpp"
#include "object_fps_pvp/world/ContentHash.hpp"
#include "object_fps_pvp/world/Doors.hpp"
#include "object_fps_pvp/world/Fixtures.hpp"
#include "object_fps_pvp/world/Monsters.hpp"
#include "object_fps_pvp/world/RoundEnd.hpp"
#include "object_fps_pvp/world/Scene.hpp"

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
#include <vector>

namespace {
using namespace object_fps_pvp::test;
namespace C = object_fps_pvp::character;
namespace sim = object_fps_pvp::sim;

constexpr PW::CharacterKindId kBlock{1}, kTotem{2};

// A block with a weak core on its front, and a taller, thinner totem of three parts: a base, a mask with HP of its own
// whose end is the totem's, and a crown nothing hurts.
const std::string kBlockCharacter = CharacterHead() + R"("body": {"height": 1.5, "radius": 0.5, "eye_height": 1.1},
    "health": {"maximum_hp": 100, "parts": [{"name": "body", "permille": 1000}, {"name": "core", "permille": 2000, "critical": true}]},
    "remains_seconds": 1, "blocks": {"body": [0.2, 0.2, 0.3], "core": [1, 0.4, 0]}})";
const std::string kBlockHits = HitboxHead() + R"("shapes": [
    {"part": "body", "kind": "box", "offset": [0, 0.75, 0], "half": [0.5, 0.75, 0.5]},
    {"part": "core", "kind": "box", "offset": [0, 1.1, 0.5], "half": [0.15, 0.15, 0.1]}]})";
const std::string kTotemCharacter = CharacterHead() + R"("body": {"height": 2.4, "radius": 0.3, "eye_height": 1.5},
    "health": {"maximum_hp": 90, "parts": [{"name": "base", "permille": 500},
        {"name": "mask", "permille": 1500, "maximum_hp": 50, "lethal": true}, {"name": "crown", "permille": 0}]},
    "remains_seconds": 0.5, "blocks": {"base": [0, 1, 0], "mask": [1, 1, 1], "crown": [1, 1, 0]}})";
const std::string kTotemHits = HitboxHead() + R"("shapes": [
    {"part": "base", "kind": "box", "offset": [0, 0.6, 0], "half": [0.3, 0.6, 0.3]},
    {"part": "mask", "kind": "box", "offset": [0, 1.5, 0], "half": [0.3, 0.3, 0.3]},
    {"part": "crown", "kind": "box", "offset": [0, 2.1, 0], "half": [0.2, 0.3, 0.2]}]})";

std::string SpawnText(const std::string& id, const std::string& character) {
    return R"({"version": 3, "id": ")" + id + R"(", "character": ")" + character + R"("})";
}
void WriteMonsters(const ContentFolder& folder) {
    folder.Kind("block", kBlockCharacter, kBlockHits);
    folder.Kind("totem", kTotemCharacter, kTotemHits);
    folder.Write("characters/characters.json", R"({"version": 1, "player": "player", "characters": ["player", "block", "totem"]})");
    folder.Write("spawns/block.json", SpawnText("a_block", "block"));
    folder.Write("spawns/totem.json", SpawnText("a_totem", "totem"));
    folder.Write("spawns/spawns.json", R"({"version": 1, "spawns": ["block.json", "totem.json"]})");
    folder.BareArena();
}
// The shipped content with the block and the totem beside the players' kind (every arena and stage as shipped).
const PW::GameContent& Monsters() {
    static const PW::GameContent content = [] {
        const ContentFolder folder;
        WriteMonsters(folder);
        std::string error;
        auto loaded = PW::LoadGameContent(folder.root.string(), error);
        REQUIRE_MESSAGE(loaded.has_value(), error);
        PW::GameContent copy = WithoutSurfaces(*ShippedContent());
        copy.characters = std::move(loaded->characters);
        copy.characterDigest = loaded->characterDigest;
        copy.monsterSpawns = std::move(loaded->monsterSpawns);
        return copy;
    }();
    return content;
}

// The monsters' content with an arena furnished as said (the first: pvp_arena's).
std::shared_ptr<PW::GameContent> Furnished(const std::string& objects, const std::size_t arena = 0) {
    auto copy = std::make_shared<PW::GameContent>(Monsters());
    std::string error;
    auto scene = Read(*copy, Room(objects), error);
    REQUIRE_MESSAGE(scene.has_value(), error);
    copy->scenes.at(arena) = std::move(*scene);
    return copy;
}

constexpr Math::Vec3 kStand{5.0F, 0.0F, 9.0F};
// The middles of the block's core and of its body, seen from the shooter.
constexpr Math::Vec3 kCoreAt{5.0F, 1.1F, 8.4F};
constexpr Math::Vec3 kBodyAt{5.0F, 0.4F, 8.5F};

sim::HitPart Named(const PW::GameContent& content, const PW::CharacterKindId kind, const std::string_view part) {
    return content.characters.kinds.at(kind.value).parts.Named(part);
}
} // namespace

TEST_CASE("world: monsters: a point brings out its spawn's kind, whole, where and as it says; a shot takes what the monster's own table says") {
    const auto content = Furnished(Point(701, "a_block", kStand, kHalfTurn));
    // Whatever the players' own parts say.
    PartOf(PlayerKindOf(*content), "body").permille = 100;
    PartOf(PlayerKindOf(*content), "head").permille = 100;
    content->characterDigest = PW::CharacterDigest(content->characters);
    MonsterMatch match(content);
    const K::EntityId block = match.Out();
    REQUIRE_MESSAGE(block != 0, "[mb-spawn]");
    CHECK_MESSAGE(match.World().Keys<PW::MonsterBody>() == std::vector<K::EntityId>{block}, "[mb-spawn] one");
    CHECK_MESSAGE(*match.World().Get<PW::CharacterKindId>(block) == kBlock, "[mb-spawn] its kind");
    CHECK_MESSAGE(Math::Length(match.World().Get<PW::MonsterBody>(block)->feet - kStand) < 1e-5F, "[mb-spawn] where");
    CHECK_MESSAGE(std::abs(std::abs(match.World().Get<PW::MonsterBody>(block)->yaw) - kHalfTurn) < 1e-4F, "[mb-spawn] which way");
    CHECK_MESSAGE(match.Health(block) == (PW::MonsterHealth{.hp = 100'000}), "[mb-spawn] whole");
    CHECK_MESSAGE(match.World().Get<PW::PartHealth>(block) == nullptr, "[mb-spawn] no part of it has HP of its own");
    const PW::ShotRecord body = match.Fire(kBodyAt);
    CHECK_MESSAGE(body.kind == sim::ShotHitKind::Body, "[mb-hurt]");
    CHECK_MESSAGE(body.target == block, "[mb-hurt]");
    CHECK_MESSAGE(body.part == Named(*content, kBlock, "body"), "[mb-hurt]");
    CHECK_MESSAGE(body.damage == 25'000U, "[mb-hurt] the Nailer's 25, whole");
    CHECK_MESSAGE(match.Health(block).hp == 75'000U, "[mb-hurt]");
    const PW::ShotRecord core = match.Fire(kCoreAt);
    CHECK_MESSAGE(core.part == Named(*content, kBlock, "core"), "[mb-hurt] the core");
    CHECK_MESSAGE(core.damage == 50'000U, "[mb-hurt] twice on the core");
    CHECK_MESSAGE(match.Health(block) == (PW::MonsterHealth{.hp = 25'000}), "[mb-hurt] it lives");
    // Turned away, the same shot meets its back.
    MonsterMatch away(Furnished(Point(701, "a_block", kStand, 0.0F)));
    CHECK_MESSAGE(away.Fire(kCoreAt).part == Named(*content, kBlock, "body"), "[mb-hurt] the core is on the other side");
}

TEST_CASE("world: monsters: where the players take no damage, or a teammate's shot takes none, a monster is hurt all the same") {
    const auto content = Furnished(Point(701, "a_block", kStand, kHalfTurn));
    const auto spares = [&](const std::string& what) {
        MonsterMatch match(content);
        CAPTURE(what);
        const K::EntityId other = match.AddPlayer({5.0F, 0.0F, 7.0F}, kHalfTurn);
        const std::uint32_t full = match.Combat(other).hp;
        const PW::ShotRecord spared = match.Fire({5.0F, 1.2F, 7.0F});
        CHECK_MESSAGE(spared.target == other, "[mb-harm]");
        CHECK_MESSAGE(match.Combat(other).hp == full, "[mb-harm] a player is spared");
        match.World().GetMut<PW::PlayerBody>(other)->feet = {15.0F, 0.0F, 7.0F};
        const PW::ShotRecord hurt = match.Fire(kBodyAt);
        CHECK_MESSAGE(hurt.damage == 25'000U, "[mb-harm]");
        CHECK_MESSAGE(match.Health(match.Out()).hp == 75'000U, "[mb-harm] the monster is not");
    };
    for (auto& stage : content->rules.stages) stage.layer.tables.harm.playersTakeDamage = false;
    spares("a stage without harm");
    for (auto& stage : content->rules.stages) stage.layer.tables.harm.playersTakeDamage = true;
    content->rules.teamRules[Survival()].layer.tables.teammates.friendlyFire = false;
    spares("no friendly fire");
}

TEST_CASE("world: monsters: one dies in the step its HP is gone, is struck by nothing after, goes, and the next comes so long after the death") {
    MonsterMatch match(Furnished(Point(701, "a_block", kStand, kHalfTurn, RespawnAfter(2.0))));
    const K::EntityId first = match.Out();
    REQUIRE(match.Fire(kCoreAt).target == first);
    CHECK_MESSAGE(match.Health(first).Alive(), "[mb-death] not yet");
    const PW::ShotRecord last = match.Fire(kCoreAt);
    CHECK_MESSAGE(match.Health(first) == (PW::MonsterHealth{.hp = 0, .deathTick = last.tick, .killer = match.shooter}), "[mb-death] when, and by whom");
    const PW::ShotRecord through = match.Fire(kCoreAt);
    CHECK_MESSAGE(through.target == 0U, "[mb-dead-not-struck] the shot goes on");
    CHECK_MESSAGE(through.damage == 0U, "[mb-dead-not-struck]");
    CHECK_MESSAGE(match.Health(first).deathTick == last.tick, "[mb-dead-not-struck] it dies once");
    // Its body stays its kind's second, and the next comes two seconds after the death, not after that.
    match.RunTo(last.tick + Ticks(1.0) - 1);
    CHECK_MESSAGE(match.World().Alive(first), "[mb-remains] still there");
    match.RunTo(last.tick + Ticks(1.0) + 1);
    CHECK_MESSAGE(!match.World().Alive(first), "[mb-remains] gone");
    CHECK_MESSAGE(match.World().Keys<PW::MonsterBody>().empty(), "[mb-respawn] none meanwhile");
    match.RunTo(last.tick + Ticks(2.0) - 1);
    CHECK_MESSAGE(match.Out() == 0U, "[mb-respawn] not before");
    match.RunTo(last.tick + Ticks(2.0) + 1);
    const K::EntityId second = match.Out();
    REQUIRE_MESSAGE(second != 0U, "[mb-respawn] from the death");
    CHECK_MESSAGE(second != first, "[mb-respawn] another entity");
    CHECK_MESSAGE(match.Health(second) == (PW::MonsterHealth{.hp = 100'000}), "[mb-respawn] whole");
    CHECK_MESSAGE(match.World().Keys<PW::MonsterBody>().size() == 1U, "[mb-respawn] one at a time");
}

TEST_CASE("world: monsters: one due while the last one's body lies there waits for it to go; a point without a respawn brings out one") {
    SUBCASE("due before the body is gone") {
        MonsterMatch match(Furnished(Point(701, "a_block", kStand, kHalfTurn, RespawnAfter(0.25))));
        const K::EntityId first = match.Out();
        match.Fire(kCoreAt);
        const std::uint64_t death = match.Fire(kCoreAt).tick;
        match.RunTo(death + Ticks(1.0) - 1);
        CHECK_MESSAGE(match.World().Keys<PW::MonsterBody>() == std::vector<K::EntityId>{first}, "[mb-respawn-waits]");
        match.RunTo(death + Ticks(1.0) + 2);
        CHECK_MESSAGE(match.Out() != 0U, "[mb-respawn-waits] then at once");
        CHECK_MESSAGE(match.World().Keys<PW::MonsterBody>().size() == 1U, "[mb-respawn-waits]");
    }
    SUBCASE("no respawn") {
        MonsterMatch match(Furnished(Point(701, "a_block", kStand, kHalfTurn)));
        match.Fire(kCoreAt);
        const std::uint64_t death = match.Fire(kCoreAt).tick;
        REQUIRE(!match.Health(match.Out()).Alive());
        match.RunTo(death + Ticks(6.0));
        CHECK_MESSAGE(match.World().Keys<PW::MonsterBody>().empty(), "[mb-respawn-none]");
    }
}

TEST_CASE("world: monsters: of two shots of one step the first kills it and the second goes past") {
    MonsterMatch match(Furnished(Point(701, "a_block", kStand, kHalfTurn)));
    const K::EntityId block = match.Out();
    const K::EntityId other = match.AddPlayer({6.0F, 0.0F, 4.0F});
    match.World().GetMut<PW::MonsterHealth>(block)->hp = 20'000;
    const auto aim = [&](const K::EntityId id) { return LookFrom(match.Body(id).feet + Math::Vec3{0.0F, 1.6F, 0.0F}, kBodyAt); };
    for (const bool fire : {false, true}) {
        for (const K::EntityId id : {match.shooter, other}) {
            PW::PlayerInput input = aim(id);
            input.Press(PW::kPressFire, fire);
            match.Steer(id, input);
        }
        match.Run(fire ? 1 : 14);
    }
    const PW::ShotRecord first = *match.World().Get<PW::ShotRecord>(match.shooter), second = *match.World().Get<PW::ShotRecord>(other);
    REQUIRE(first.tick == second.tick);
    CHECK_MESSAGE(first.target == block, "[mb-same-step]");
    CHECK_MESSAGE(first.damage == 20'000U, "[mb-same-step] what it had left");
    CHECK_MESSAGE(second.target == 0U, "[mb-same-step]");
    CHECK_MESSAGE(match.Health(block).killer == match.shooter, "[mb-same-step]");
}

TEST_CASE("world: monsters: a shot meets a monster where its shooter saw it, between two steps too, and one that died since not at all") {
    MonsterMatch match(Rewinding(300, Furnished(Point(701, "a_block", kStand, kHalfTurn))));
    const K::EntityId block = match.Out();
    REQUIRE(block != 0);
    // Four metres a step, back and forth: at one end, at the other, and in the middle at no step.
    const auto endAt = [](const std::uint64_t tick) { return tick % 2 == 0 ? 3.0F : 7.0F; };
    const auto run = [&](const int steps) {
        for (int i = 0; i < steps; ++i) {
            match.World().GetMut<PW::MonsterBody>(block)->feet = {endAt(TickOf(match.World()) + 1), 0.0F, 9.0F};
            match.Run(1);
        }
    };
    const auto strikes = [&](const float x, const double seen) {
        match.World().GetMut<PW::MonsterBody>(block)->feet = {endAt(TickOf(match.World()) + 1), 0.0F, 9.0F};
        return match.FireSeeing(match.shooter, {x, 0.4F, 9.0F}, seen).target == block;
    };
    run(20);
    // The step to come has it at the one end; it was at the other a step before.
    std::uint64_t step = TickOf(match.World()) + 1;
    CHECK_MESSAGE(strikes(endAt(step - 5), static_cast<double>(step - 5)), "[pvp-lag-monster]");
    run(14);
    step = TickOf(match.World()) + 1;
    CHECK_FALSE_MESSAGE(strikes(endAt(step), static_cast<double>(step - 5)), "[pvp-lag-monster] not where it is");
    run(14);
    step = TickOf(match.World()) + 1;
    CHECK_MESSAGE(strikes(5.0F, static_cast<double>(step) - 4.5), "[pvp-lag-between]");
    run(14);
    // Dead, it is struck by nothing, though its shooter saw it alive.
    match.World().GetMut<PW::MonsterHealth>(block)->hp = 1;
    step = TickOf(match.World()) + 1;
    REQUIRE(strikes(endAt(step - 5), static_cast<double>(step - 5)));
    REQUIRE_FALSE(match.Health(block).Alive());
    run(14);
    CHECK_FALSE_MESSAGE(strikes(endAt(step - 1), static_cast<double>(step - 1)), "[pvp-lag-monster] dead since");
}

TEST_CASE("world: monsters: two Clients, and a third that comes in the middle, see each monster as the Match has it") {
    const auto content = Furnished(Point(701, "a_block", kStand, 1.0F) + ", " + Point(702, "a_totem", {8.0F, 0.0F, 12.0F}, -2.0F) + ", " +
                                   Point(703, "a_block", {11.0F, 0.0F, 9.0F}, 0.0F));
    // The dead lie there while the third comes in.
    for (const PW::CharacterKindId kind : {kBlock, kTotem}) content->characters.kinds.at(kind.value).remainsSeconds = 6.0;
    content->characterDigest = PW::CharacterDigest(content->characters);
    Session session(3, 4, 0, content, {}, 60, std::nullopt, content, Survival());
    auto late = std::move(session.clients[2]);
    session.Frames(90);
    K::World& match = session.Match();
    const auto out = [&](const std::uint32_t point) { return match.Get<PW::MonsterSlot>(PW::SceneEntity(point))->monster; };
    const auto same = [&](const std::size_t client, const std::string& when) {
        CAPTURE(client);
        CAPTURE(when);
        K::World& seen = session.Client(client);
        REQUIRE(seen.Resource<PW::ContentMismatch>()->kind == PW::MismatchKind::None);
        const std::vector<K::EntityId> monsters = match.Keys<PW::MonsterBody>();
        CHECK_MESSAGE(seen.Keys<PW::MonsterBody>() == monsters, "[mb-clients] which there are");
        for (const K::EntityId id : monsters) {
            REQUIRE_MESSAGE(seen.Get<PW::MonsterHealth>(id) != nullptr, "[mb-clients]");
            REQUIRE_MESSAGE(seen.Get<PW::CharacterKindId>(id) != nullptr, "[mb-clients]");
            CHECK_MESSAGE(*seen.Get<PW::CharacterKindId>(id) == *match.Get<PW::CharacterKindId>(id), "[mb-clients] the kind");
            CHECK_MESSAGE(*seen.Get<PW::MonsterBody>(id) == *match.Get<PW::MonsterBody>(id), "[mb-clients] where");
            CHECK_MESSAGE(*seen.Get<PW::MonsterHealth>(id) == *match.Get<PW::MonsterHealth>(id), "[mb-clients] what it has left");
            const PW::PartHealth* parts = match.Get<PW::PartHealth>(id);
            REQUIRE_MESSAGE((seen.Get<PW::PartHealth>(id) != nullptr) == (parts != nullptr), "[mb-clients] parts of their own HP");
            if (parts != nullptr) CHECK_MESSAGE(*seen.Get<PW::PartHealth>(id) == *parts, "[mb-clients] the parts' HP");
        }
    };
    REQUIRE(match.Keys<PW::MonsterBody>().size() == 3U);
    same(0, "whole");
    same(1, "whole");
    match.GetMut<PW::MonsterHealth>(out(701))->hp = 12'345;
    match.GetMut<PW::MonsterHealth>(out(701))->hurtTick = 77;
    match.GetMut<PW::MonsterBody>(out(701))->gait = {.round = 40'000, .walking = 200};
    match.GetMut<PW::PartHealth>(out(702))->hp.at(1) = 6'789;
    *match.GetMut<PW::MonsterHealth>(out(703)) = PW::MonsterHealth{.hp = 0, .deathTick = TickOf(match), .killer = PlayerOf(match, 1)};
    session.Frames(20);
    REQUIRE(match.Alive(out(703)));
    same(0, "hurt and dead");
    same(1, "hurt and dead");
    session.clients[2] = std::move(late);
    session.Frames(90);
    REQUIRE_MESSAGE(PlayerOf(match, 3) != 0, "the third is in");
    REQUIRE_MESSAGE(match.Alive(out(703)), "the dead one still lies there");
    for (std::size_t client = 0; client < 3; ++client) same(client, "a third in the middle");
    match.GetMut<PW::MonsterBody>(out(701))->feet.x += 1.5F;
    session.Frames(static_cast<int>(Ticks(6.0)));
    REQUIRE(match.Keys<PW::MonsterBody>().size() == 2U);
    for (std::size_t client = 0; client < 3; ++client) same(client, "moved, and the dead one gone");
}

TEST_CASE("world: monsters: two bodies are the same only when each of their values is") {
    const PW::MonsterBody body{{1.0F, 2.0F, 3.0F}, 0.5F};
    CHECK(PW::MonsterBody{body} == body);
    const auto differs = [&](const auto& change) {
        PW::MonsterBody other = body;
        change(other);
        return !(other == body);
    };
    CHECK_MESSAGE(differs([](PW::MonsterBody& b) { b.feet.x += 1.0F; }), "[mb-body-same] x");
    CHECK_MESSAGE(differs([](PW::MonsterBody& b) { b.feet.y += 1.0F; }), "[mb-body-same] y");
    CHECK_MESSAGE(differs([](PW::MonsterBody& b) { b.feet.z += 1.0F; }), "[mb-body-same] z");
    CHECK_MESSAGE(differs([](PW::MonsterBody& b) { b.yaw += 1.0F; }), "[mb-body-same] yaw");
    CHECK_MESSAGE(differs([](PW::MonsterBody& b) { b.gait.round += 1; }), "[mb-body-same] where in its walk");
    CHECK_MESSAGE(differs([](PW::MonsterBody& b) { b.gait.walking += 1; }), "[mb-body-same] how much it walks");
    CHECK_MESSAGE(differs([](PW::MonsterBody& b) { b.gait.running += 1; }), "[mb-body-same] how much it runs");
}

TEST_CASE("world: monsters: a ray meets the same with the capsule around a body looked at first and without") {
    std::size_t met = 0, passed = 0, spared = 0;
    const Math::Vec3 feet{4.0F, 1.0F, -3.0F};
    std::vector<C::CharacterDefinition> kinds;
    for (const C::CharacterDefinition& kind : Monsters().characters.kinds) {
        if (!kind.rig) kinds.push_back(kind);
    }
    for (const C::CharacterDefinition& kind : ShippedContent()->characters.kinds) {
        if (!kind.rig) kinds.push_back(kind);
    }
    REQUIRE(kinds.size() >= 3U);
    // One with an arm out to a side, another with one out to the back: no kind above has a box beside its middle. One kind
    // with both would hide a capsule too narrow for either, as the other arm reaches as far.
    const C::CharacterDefinition armless = kinds.front();
    for (const bool side : {true, false}) {
        C::CharacterDefinition armed = armless;
        armed.name = side ? "side arm" : "back arm";
        C::HitShapeDefinition arm = armed.hitShapes.front();
        arm.offset = side ? Math::Vec3{-0.9F, 0.9F, 0.0F} : Math::Vec3{0.0F, 0.4F, -0.9F};
        arm.half = side ? Math::Vec3{0.3F, 0.1F, 0.1F} : Math::Vec3{0.1F, 0.1F, 0.3F};
        armed.hitShapes.push_back(arm);
        armed.enclosing = C::EnclosingCapsule(armed.hitShapes);
        kinds.push_back(std::move(armed));
    }
    for (const C::CharacterDefinition& kind : kinds) {
        CAPTURE(kind.name);
        REQUIRE_MESSAGE(kind.enclosing.has_value(), "[mb-capsule]");
        C::CharacterDefinition plain = kind;
        plain.enclosing.reset();
        for (int turn = 0; turn < 12; ++turn) {
            const float yaw = static_cast<float>(turn) * 0.55F - 3.0F;
            // Aimed at every corner of every shape, a hair inside, at it and a hair outside; and at its middle.
            std::vector<Math::Vec3> targets;
            for (const C::HitShapeDefinition& definition : kind.hitShapes) {
                const float sine = std::sin(yaw), cosine = std::cos(yaw);
                const auto place = [&](const Math::Vec3& p) { return feet + Math::Vec3{p.x * cosine + p.z * sine, p.y, p.z * cosine - p.x * sine}; };
                targets.push_back(place(definition.offset));
                for (int corner = 0; corner < 8; ++corner) {
                    const Math::Vec3 out{(corner & 1) != 0 ? definition.half.x : -definition.half.x, (corner & 2) != 0 ? definition.half.y : -definition.half.y,
                                         (corner & 4) != 0 ? definition.half.z : -definition.half.z};
                    for (const float scale : {0.999F, 1.0F, 1.02F}) targets.push_back(place(definition.offset + out * scale));
                }
            }
            // From far and near, level, above, below, and from inside the body.
            for (const Math::Vec3& from : {Math::Vec3{60, 1, 5}, Math::Vec3{-2, 0.3F, 2}, Math::Vec3{0.9F, 1.2F, -0.8F}, Math::Vec3{0, 9, 0.1F},
                                           Math::Vec3{1, -4, -1}, Math::Vec3{0.05F, 0.7F, 0.02F}, Math::Vec3{-0.2F, 1.4F, 0.1F}}) {
                for (const Math::Vec3& target : targets) {
                    const Math::Vec3 way = target - (feet + from);
                    if (Math::Length(way) < 1e-3F) continue;
                    const Math::Ray ray{feet + from, Math::Normalize(way)};
                    for (const float range : {100.0F, 2.0F}) {
                        const auto with = StrikeStanding(kind, feet, yaw, {}, ray, range, std::nullopt);
                        const auto without = StrikeStanding(plain, feet, yaw, {}, ray, range, std::nullopt);
                        const bool same = with.has_value() == without.has_value() && (!with || (with->part == without->part && with->distance == without->distance));
                        if (!same) CHECK_MESSAGE(same, "[mb-capsule] yaw " << yaw << " from " << from.x << " " << from.y << " " << from.z);
                        ++(without ? met : passed);
                    }
                }
            }
        }
        // A capsule that is not the kind's own is looked at: far above, it lets nothing through.
        C::CharacterDefinition elsewhere = kind;
        elsewhere.enclosing->bottom += 50.0F;
        elsewhere.enclosing->top += 50.0F;
        const Math::Ray level{feet + Math::Vec3{0, 0.5F, 5}, {0, 0, -1}};
        REQUIRE(StrikeStanding(kind, feet, 0.0F, {}, level, 100.0F, std::nullopt).has_value());
        if (!StrikeStanding(elsewhere, feet, 0.0F, {}, level, 100.0F, std::nullopt)) ++spared;
    }
    CHECK_MESSAGE(met > 1'000U, "[mb-capsule] rays that meet a shape: " << met);
    CHECK_MESSAGE(passed > 1'000U, "[mb-capsule] rays that meet none: " << passed);
    CHECK_MESSAGE(spared == kinds.size(), "[mb-capsule] it is looked at");
}

TEST_CASE("world: monsters: a monster is no player: a door turns through it, it does not come back as one, and no round of its own ends") {
    // The door of pvp_arena and a block where its open leaf goes.
    const std::string door = R"({"id": 1, "set": "doors", "data": {"hinge": [14.0, 0.0, 4.0], "yaw": 0.0, "width": 1.0, "height": 2.1, "thickness": 0.1,
        "swing": 1.5707963, "open": false, "color": [0.55, 0.35, 0.2]}}, )";
    MonsterMatch at(Furnished(door + Point(701, "a_block", {13.8F, 0.0F, 3.4F}, 0.0F)));
    REQUIRE(at.Out() != 0U);
    const K::EntityId opener = at.AddPlayer({14.5F, 0.0F, 3.5F});
    at.Tap(opener);
    CHECK_MESSAGE(at.World().Get<PW::OnOffState>(PW::SceneEntity(1))->on == 1, "[mb-no-player] the door");
    // Dead longer than a player waits: it is gone, and nobody more is in the match.
    MonsterMatch match(Furnished(Point(701, "a_block", kStand, kHalfTurn)));
    const std::vector<K::EntityId> players{match.shooter};
    CHECK_MESSAGE(match.World().Keys<PW::PlayerCombat>() == players, "[mb-no-player] one that lives is none");
    match.Fire(kCoreAt);
    match.Fire(kCoreAt);
    match.Run(static_cast<int>(Ticks(match.World().Resource<PW::GameRules>()->tables.death.afterSeconds)) + 8);
    CHECK_MESSAGE(match.World().Keys<PW::PlayerCombat>() == players, "[mb-no-player] no respawn");
    CHECK_MESSAGE(match.World().Keys<PW::Corpse>().empty(), "[mb-no-player] nor a corpse");
    // On the raid a death ends a round after its seconds, and so does an extraction: the player's, whatever becomes of the
    // monsters; and a gate waits for the players alone.
    const std::string box = R"("yaw": 0.0, "size": [0.2, 2.2, 1.4], "color": [0.2, 0.8, 0.9]}}, )";
    const auto raid = Furnished(R"({"id": 501, "set": "extracts", "data": {"at": [9.0, 0.0, 7.0], )" + box +
                                    R"({"id": 502, "set": "deploy", "data": {"at": [16.8, 0.0, 7.0], )" + box +
                                    Point(701, "a_block", {8.0F, 0.0F, 9.0F}, kHalfTurn) + ", " + Point(702, "a_block", {6.0F, 0.0F, 9.0F}, 0.0F),
                                SafehouseArena());
    raid->rules.stages[Stage("raid")].layer.tables.entry.carried = sim::CarriedEntry::None;
    MonsterMatch out(raid, Stage("raid"), SafehouseArena());
    CHECK_MESSAGE(out.World().Get<PW::DeployState>(PW::SceneEntity(502))->needed == 1, "[mb-no-player] who a gate waits for");
    const K::EntityId killed = out.Out(701);
    out.World().GetMut<PW::PlayerBody>(out.shooter)->feet = {8.0F, 0.0F, 4.0F};
    out.Fire({8.0F, 1.1F, 8.4F});
    out.Fire({8.0F, 1.1F, 8.4F});
    REQUIRE(!out.Health(killed).Alive());
    out.Run(static_cast<int>(Ticks(out.World().Resource<PW::GameRules>()->tables.death.afterSeconds)) + 8);
    CHECK_MESSAGE(out.World().Keys<PW::RoundOver>().empty(), "[mb-no-player] a monster's death ends no round");
    out.World().GetMut<PW::PlayerBody>(out.shooter)->feet = kBeforeGate;
    out.Steer(out.shooter, Look(kAlongX));
    out.Run(2);
    out.Steer(out.shooter, Pressed(Look(kAlongX), PW::kPressInteract));
    out.Run(1);
    CHECK_MESSAGE(out.World().Keys<PW::RoundOver>() == std::vector<K::EntityId>{out.shooter}, "[mb-no-player] the player's alone");
    CHECK_MESSAGE(out.World().Get<PW::RoundOver>(out.shooter)->result == PW::RoundResult::Extracted, "[mb-no-player]");
}

TEST_CASE("world: monsters: a second monster is data alone: its own size, parts, HP of a part and time to lie dead") {
    const auto content = Furnished(Point(701, "a_block", {12.0F, 0.0F, 9.0F}, 0.0F) + ", " + Point(702, "a_totem", kStand, kHalfTurn));
    MonsterMatch match(content);
    const K::EntityId totem = match.Out(702);
    REQUIRE(totem != 0U);
    CHECK_MESSAGE(*match.World().Get<PW::CharacterKindId>(totem) == kTotem, "[mb-second]");
    CHECK_MESSAGE(match.Health(totem).hp == 90'000U, "[mb-second]");
    REQUIRE_MESSAGE(match.World().Get<PW::PartHealth>(totem) != nullptr, "[mb-second] a part of its own HP");
    CHECK_MESSAGE((match.World().Get<PW::PartHealth>(totem)->hp == std::vector<std::uint32_t>{0, 50'000, 0}), "[mb-second]");
    // Higher than the block is, and nothing hurts it there.
    const PW::ShotRecord crown = match.Fire({5.0F, 2.1F, 8.8F});
    CHECK_MESSAGE(crown.target == totem, "[mb-second] its own height");
    CHECK_MESSAGE(crown.part == Named(*content, kTotem, "crown"), "[mb-second]");
    CHECK_MESSAGE(crown.damage == 0U, "[mb-second]");
    CHECK_MESSAGE(match.Fire({5.0F, 0.6F, 8.7F}).damage == 12'500U, "[mb-second] half on the base");
    CHECK_MESSAGE(match.Fire({5.0F, 1.5F, 8.7F}).damage == 37'500U, "[mb-second] the mask");
    CHECK_MESSAGE(match.Health(totem) == (PW::MonsterHealth{.hp = 40'000}), "[mb-second]");
    CHECK_MESSAGE(match.World().Get<PW::PartHealth>(totem)->hp.at(1) == 12'500U, "[mb-second] the mask's own");
    // The mask's end is the totem's, with HP left.
    const std::uint64_t death = match.Fire({5.0F, 1.5F, 8.7F}).tick;
    CHECK_MESSAGE(match.Health(totem) == (PW::MonsterHealth{.hp = 0, .deathTick = death, .killer = match.shooter}), "[mb-second] its death");
    match.RunTo(death + Ticks(0.5) + 1);
    CHECK_MESSAGE(!match.World().Alive(totem), "[mb-second] gone after its own half second");
}

TEST_CASE("world: monsters: a spawn that does not read stops the content, naming its file") {
    const auto refused = [](const auto& change, const std::string& why) {
        const ContentFolder folder;
        WriteMonsters(folder);
        change(folder);
        std::string error;
        CAPTURE(why);
        CHECK_FALSE_MESSAGE(PW::LoadGameContent(folder.root.string(), error).has_value(), "[mb-spawn-refused] " << why);
        CHECK_MESSAGE(error.find(why) != std::string::npos, "[mb-spawn-refused] " << error);
    };
    const auto block = [&](const std::string& text, const std::string& why) {
        refused([&](const ContentFolder& f) { f.Write("spawns/block.json", text); }, "spawns/block.json: " + why);
    };
    const auto thinks = [](const std::string& brain) { return R"({"version": 3, "id": "a", "character": "block", "brain": ")" + brain + R"("})"; };
    // Version 2 had no loot.
    block(R"({"version": 2, "id": "a", "character": "block"})", "unsupported version");
    block(R"({"version": 3, "id": "a", "character": "block", "drops": "b"})", "the spawn takes no 'drops'");
    block(R"({"version": 3, "character": "block"})", "missing member id");
    block(thinks("ghost"), "brain 'ghost' is not in brains/brains.json");
    block(thinks("stalker"), "brain 'stalker' goes and turns, and character 'block' has no movement");
    const auto leaves = [&](const std::string& loot, const std::string& why) {
        block(R"({"version": 3, "id": "a", "character": "block", "loot": )" + loot + "}", why);
    };
    leaves(R"("gun_kit")", "loot");
    leaves(R"({"to": "ground"})", "missing member table");
    leaves(R"({"table": "ghost"})", "loot.table 'ghost' is not in loot/loot.json");
    leaves(R"({"table": "gun_kit", "to": "sky"})", "loot.to is not 'corpse' or 'ground'");
    leaves(R"({"table": "gun_kit", "to": "ground", "seconds": 0})", "loot.seconds");
    leaves(R"({"table": "gun_kit", "to": "ground", "chance": 1})", "loot takes no 'chance'");
    leaves(R"({"table": "gun_kit"})", "loot goes to a corpse, and character 'block' has no corpse_slots");
    // One slot fewer than the table can give.
    const auto fits = [&](const ContentFolder& f, const int slots) {
        std::string text = kBlockCharacter;
        text.replace(text.find("\"remains_seconds\""), 0, "\"corpse_slots\": " + std::to_string(slots) + R"(, "corpse_name": {"line": "character.block.corpse_name", "text": "block"}, )");
        f.Kind("block", text, kBlockHits);
        f.Write("spawns/block.json", R"({"version": 3, "id": "a_block", "character": "block", "loot": {"table": "gun_kit", "seconds": 2.5}})");
    };
    const auto kit = std::find_if(ShippedContent()->loot.begin(), ShippedContent()->loot.end(), [](const PW::LootTable& t) { return t.id == "gun_kit"; });
    REQUIRE(kit != ShippedContent()->loot.end());
    const int most = static_cast<int>(kit->maxItems);
    refused([&](const ContentFolder& f) { fits(f, most - 1); }, "loot.table 'gun_kit' can give " + std::to_string(most) + " items, the corpse of character 'block' has " +
                                                                  std::to_string(most - 1) + " slots");
    {
        const ContentFolder folder;
        WriteMonsters(folder);
        fits(folder, most);
        std::string error;
        const auto loaded = PW::LoadGameContent(folder.root.string(), error);
        REQUIRE_MESSAGE(loaded.has_value(), "[ml-spawn] " << error);
        const std::optional<PW::MonsterLoot>& loot = loaded->monsterSpawns.front().loot;
        REQUIRE(loot.has_value());
        CHECK_MESSAGE((loaded->loot.at(loot->table).id == "gun_kit" && loot->to == PW::LootPlace::Corpse && loot->seconds == 2.5), "[ml-spawn] left out: a corpse");
        CHECK_MESSAGE(!loaded->monsterSpawns.back().loot, "[ml-spawn] none written");
    }
    block(SpawnText("", "block"), "id is 1 to 64 bytes");
    block(SpawnText(std::string(65, 'a'), "block"), "id is 1 to 64 bytes");
    block(SpawnText("Beast", "block"), "id 'Beast' is not only a to z, 0 to 9 and _");
    block(SpawnText("a", "ghost"), "character 'ghost' is not in characters/characters.json");
    block(SpawnText("a", "player"), "character 'player' is the players'");
    refused([](const ContentFolder& f) { f.Write("spawns/totem.json", SpawnText("a_block", "totem")); },
            "spawns/totem.json: another spawn has the id 'a_block'");
    refused([](const ContentFolder& f) { f.Write("spawns/spawns.json", R"({"version": 2, "spawns": ["block.json"]})"); }, "spawns/spawns.json: ");
    refused([](const ContentFolder& f) { std::filesystem::remove(f.root / "spawns/totem.json"); }, "spawns/totem.json");
    // The players' kind, though nothing else of it is refused.
    C::CharacterTable played = Monsters().characters;
    played.player = kBlock.value;
    std::string error;
    CHECK_FALSE_MESSAGE(PW::ParseMonsterSpawn(SpawnText("a", "block"), played, {}, {}, error).has_value(), "[mb-spawn-refused] the players'");
    // A second kind with the players' model.
    C::CharacterTable posed = Monsters().characters;
    posed.kinds.at(kBlock.value).rig = posed.Player().rig;
    CHECK_FALSE_MESSAGE(PW::ParseMonsterSpawn(SpawnText("a", "block"), posed, {}, {}, error).has_value(), "[mb-spawn-refused] a model");
    CHECK_MESSAGE(error.find("character 'block' has a model") != std::string::npos, "[mb-spawn-refused] " << error);
}

TEST_CASE("world: monsters: a point's data is checked, and the scene digest has what a Client plays by of it and what its spawn brings") {
    const auto point = [](const std::string& data) { return Room(R"({"id": 701, "set": "monsters", "data": {)" + data + "}}"); };
    const auto refused = [&](const std::string& data, const std::string& why) {
        std::string error;
        CHECK_FALSE_MESSAGE(Read(Monsters(), point(data), error).has_value(), "[mb-point-refused] " << data);
        CHECK_MESSAGE(error.find(why) != std::string::npos, "[mb-point-refused] expected '" << why << "', read: " << error);
        CHECK_MESSAGE(error.find("id 701") != std::string::npos, "[mb-point-refused] " << error);
    };
    refused(R"("yaw": 0, "spawn": "a_block")", "at");
    refused(R"("at": [1, 0, 1], "spawn": "a_block")", "yaw");
    refused(R"("at": [1, 0, 1], "yaw": 0)", "spawn");
    refused(R"("at": [1, 0, 1], "yaw": 0, "spawn": "block")", "spawn 'block' is not in spawns/spawns.json");
    refused(R"("at": [1, 0, 1], "yaw": 0, "spawn": "a_block", "count": 2)", "a monster point takes no 'count'");
    refused(R"("at": [1, 0, 1], "yaw": 0, "spawn": "a_block", "respawn": {"seconds": 0})", "respawn.seconds");
    refused(R"("at": [1, 0, 1], "yaw": 0, "spawn": "a_block", "respawn": {"seconds": 1, "times": 2})", "respawn takes no 'times'");
    const auto digest = [](const PW::GameContent& content, const std::string& spawn, const Math::Vec3& at, const float yaw, const std::string& more = "") {
        std::string error;
        const auto scene = Read(content, Room(Point(701, spawn, at, yaw, more)), error);
        REQUIRE_MESSAGE(scene.has_value(), error);
        return PW::SceneDigest(*scene);
    };
    const std::uint64_t base = digest(Monsters(), "a_block", kStand, 0.0F);
    CHECK_MESSAGE(digest(Monsters(), "a_block", kShooter, 0.0F) != base, "[mb-point-digest] where");
    CHECK_MESSAGE(digest(Monsters(), "a_block", kStand, 1.0F) != base, "[mb-point-digest] which way");
    CHECK_MESSAGE(digest(Monsters(), "a_totem", kStand, 0.0F) != base, "[mb-point-digest] which spawn");
    const std::uint64_t again = digest(Monsters(), "a_block", kStand, 0.0F, RespawnAfter(2.0));
    CHECK_MESSAGE(again != base, "[mb-point-digest] whether another comes");
    CHECK_MESSAGE(digest(Monsters(), "a_block", kStand, 0.0F, RespawnAfter(3.0)) != again, "[mb-point-digest] when");
    // What it does of its own only the authority reads: two that differ in it play the same. (As shipped: with a brain.)
    const std::uint64_t spirit = digest(*ContentAsShipped(), "hooded_spirit", kStand, 0.0F);
    CHECK_MESSAGE(digest(*ContentAsShipped(), "hooded_spirit", kStand, 0.0F, R"(, "patrol": false, "investigate": false, "search": false)") == spirit, "[mp2-digest]");
    CHECK_MESSAGE(digest(*ContentAsShipped(), "hooded_spirit", kStand, 0.0F, R"(, "route": {"points": [{"at": [1, 0, 1]}], "at_end": "loop"})") == spirit, "[mp2-digest]");
    PW::GameContent other = Monsters();
    other.monsterSpawns.front().character = kTotem.value;
    CHECK_MESSAGE(digest(other, "a_block", kStand, 0.0F) != base, "[mb-point-digest] what the spawn brings");
    // What it leaves, each value of it.
    const auto leaves = [&](const PW::MonsterLoot& loot, const std::string& more = "") {
        PW::GameContent copy = Monsters();
        copy.monsterSpawns.front().loot = loot;
        return digest(copy, "a_block", kStand, 0.0F, more);
    };
    const std::uint64_t loot = leaves({.table = 0});
    CHECK_MESSAGE(loot != base, "[ml-point-digest] whether it leaves any");
    CHECK_MESSAGE(leaves({.table = 1}) != loot, "[ml-point-digest] which table");
    CHECK_MESSAGE(leaves({.table = 0, .to = PW::LootPlace::Ground}) != loot, "[ml-point-digest] where");
    const std::uint64_t goes = leaves({.table = 0, .seconds = 2.0});
    CHECK_MESSAGE(goes != loot, "[ml-point-digest] whether it goes");
    CHECK_MESSAGE(leaves({.table = 0, .seconds = 3.0}) != goes, "[ml-point-digest] when");
    // What comes again and again must go again.
    PW::GameContent stays = Monsters();
    stays.monsterSpawns.front().loot = PW::MonsterLoot{};
    std::string error;
    CHECK_FALSE_MESSAGE(Read(stays, Room(Point(701, "a_block", kStand, 0.0F, RespawnAfter(2.0))), error).has_value(), "[ml-point-refused]");
    CHECK_MESSAGE(error.find("spawn 'a_block' has loot without seconds") != std::string::npos, "[ml-point-refused] " << error);
    CHECK_MESSAGE(leaves({.table = 0, .seconds = 2.0}, RespawnAfter(2.0)) != 0U, "[ml-point-refused] with seconds it reads");
}

TEST_CASE("world: monsters: the shipped spawn brings the hooded spirit, its weak core on its front alone") {
    const PW::GameContent& content = *ShippedContent();
    const auto spawn = std::find_if(content.monsterSpawns.begin(), content.monsterSpawns.end(), [](const PW::MonsterSpawn& one) { return one.id == "hooded_spirit"; });
    REQUIRE(spawn != content.monsterSpawns.end());
    const C::CharacterDefinition& kind = content.characters.kinds.at(spawn->character);
    CHECK(kind.name == "hooded_spirit");
    const auto struck = [&](const float yaw) {
        const auto hit = StrikeStanding(kind, {}, yaw, {}, Math::Ray{{0.0F, 1.1F, 5.0F}, {0.0F, 0.0F, -1.0F}}, 100.0F, std::nullopt);
        REQUIRE(hit.has_value());
        return kind.parts.Find(hit->part);
    };
    CHECK(struck(0.0F)->name == "core");
    CHECK(struck(kHalfTurn)->name == "body");
    CHECK(struck(0.0F)->critical);
    CHECK(struck(0.0F)->permille > struck(kHalfTurn)->permille);
}

TEST_CASE("world: monsters: the shipped training ground brings one out, and the next after it is killed") {
    MonsterMatch match(ShippedContent());
    const K::EntityId first = match.Out();
    REQUIRE_MESSAGE(first != 0, "[mb-training]");
    CHECK_MESSAGE(match.Health(first).Alive(), "[mb-training] whole");
    // As a shot leaves it.
    match.World().GetMut<PW::MonsterHealth>(first)->hp = 0;
    match.World().GetMut<PW::MonsterHealth>(first)->deathTick = TickOf(match.World());
    for (int second = 0; second < 30 && (match.Out() == 0 || match.Out() == first); ++second) match.Run(static_cast<int>(Ticks(1.0)));
    CHECK_MESSAGE((match.Out() != 0 && match.Out() != first), "[mb-training] the next one");
}
