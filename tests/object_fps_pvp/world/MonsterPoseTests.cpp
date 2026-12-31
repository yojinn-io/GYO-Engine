// Monsters on models in a Match (world/MonsterPose.hpp; pvp-monster-model declaration 8.2: K5, K6, K7's rays, K9, K10, K14,
// K15): how their legs go, when they are seen to be hurt, where a shot meets them, and how they lie. The model is the small
// one, where every bone is known.
#include <doctest/doctest.h>

#include "MonsterTestSupport.hpp"
#include "PortalRoomSupport.hpp"
#include "SmallModel.hpp"
#include "WorldTestSupport.hpp"
#include "world/Corpses.hpp"

#include "object_fps_pvp/character/MonsterModel.hpp"
#include "object_fps_pvp/world/BodyHistory.hpp"
#include "object_fps_pvp/world/BodyHits.hpp"
#include "object_fps_pvp/world/MonsterPose.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <random>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

namespace {
using namespace object_fps_pvp::test;
namespace C = object_fps_pvp::character;
namespace sim = object_fps_pvp::sim;

constexpr double kStepSeconds = 0.015625;
constexpr auto kNanos = static_cast<std::uint64_t>(kStep);
constexpr std::size_t kSwipe = 1;

std::string Without(std::string text, const std::string& part) {
    REQUIRE(text.find(part) != std::string::npos);
    return text.erase(text.find(part), part.size());
}
const std::string kFeet = R"("feet": ["FootL", "FootR"], )";

// Its brain: it goes to whom it sees, or stands and swipes at whoever is near.
const std::string kGoes = R"({"version": 4, "id": "goes", "think_seconds": 0.1, "sight": {"zones": [{"degrees": 360, "from_metres": 0, "to_metres": 30}]}, "hearing": 0, "states": [
    {"name": "hunt", "choices": [{"name": "chase", "score": 1, "when": [{"is": "sees_target"}], "do": {"action": "go", "to": "last_known"}},
                                 {"name": "wait", "score": 0, "do": {"action": "stand"}}]}]})";
const std::string kSwipes = R"({"version": 4, "id": "swipes", "think_seconds": 0.1, "sight": {"zones": [{"degrees": 360, "from_metres": 0, "to_metres": 8}]}, "hearing": 0, "states": [
    {"name": "guard", "choices": [{"name": "strike", "score": 1, "when": [{"is": "attack_ready", "attack": "swipe"}], "do": {"action": "attack", "attack": "swipe"}},
                                  {"name": "wait", "score": 0, "do": {"action": "stand"}}]}]})";

// The game with the small monster in it, and one of the same file but for its model ("blocks").
PW::GameContent With(const SmallMonster& monster) {
    const ContentFolder folder;
    monster.Write(folder);
    folder.Kind("blocks", SmallMonster::Character(""), monster.hits);
    folder.Write("characters/characters.json", R"({"version": 1, "player": "player", "characters": ["player", "walker", "blocks"]})");
    folder.Write("brains/goes.json", kGoes);
    folder.Write("brains/swipes.json", kSwipes);
    folder.Write("brains/brains.json", R"({"version": 1, "brains": ["goes.json", "swipes.json"]})");
    folder.Write("spawns/stands.json", R"({"version": 3, "id": "stands", "character": "walker"})");
    folder.Write("spawns/goes.json", R"({"version": 3, "id": "goes", "character": "walker", "brain": "goes"})");
    folder.Write("spawns/swipes.json", R"({"version": 3, "id": "swipes", "character": "walker", "brain": "swipes"})");
    folder.Write("spawns/blocks.json", R"({"version": 3, "id": "blocks", "character": "blocks", "brain": "goes"})");
    folder.Write("spawns/spawns.json", R"({"version": 1, "spawns": ["stands.json", "goes.json", "swipes.json", "blocks.json"]})");
    std::string error;
    auto loaded = PW::LoadGameContent(folder.root.string(), error);
    REQUIRE_MESSAGE(loaded.has_value(), error);
    PW::GameContent copy = WithoutSurfaces(*ShippedContent());
    copy.characters = std::move(loaded->characters);
    copy.characterDigest = loaded->characterDigest;
    copy.brains = std::move(loaded->brains);
    copy.monsterSpawns = std::move(loaded->monsterSpawns);
    return copy;
}
const PW::GameContent& Small() {
    static const PW::GameContent content = With({});
    return content;
}
const C::CharacterDefinition& Kind(const PW::GameContent& content, const std::string_view name = "walker") {
    const auto found = std::ranges::find(content.characters.kinds, name, &C::CharacterDefinition::name);
    REQUIRE(found != content.characters.kinds.end());
    return *found;
}
sim::HitPart Hand(const C::CharacterDefinition& kind) { return kind.parts.Named("hand"); }

struct PoseMatch : MindMatch {
    K::EntityId monster = 0;
    explicit PoseMatch(const std::string& spawn, const PW::GameContent& content = Small(), const float yaw = 0.0F)
        : MindMatch(Rewinding(300, Furnished(content, Point(701, spawn, kHome, yaw))), {}) {
        monster = Out();
        World().GetMut<PW::MonsterHealth>(monster)->hp = 10'000'000;
    }
    std::uint64_t Now() { return TickOf(World()); }
    const PW::MonsterGait& Gait() { return Stood(monster).gait; }
    std::uint64_t HurtTick() { return Health(monster).hurtTick; }
    // It begins its attack in a step, which is given.
    std::uint64_t Begins() {
        const std::uint64_t before = World().Get<PW::MonsterAct>(monster)->since;
        for (std::uint64_t step = 0; step < Ticks(4.0); ++step) {
            Run(1);
            if (const std::uint64_t since = World().Get<PW::MonsterAct>(monster)->since; since != before) return since;
        }
        FAIL("it never begins");
        return 0;
    }
};

// The signed way from one place in a round to another, the short way, in rounds.
float Between(const std::uint16_t from, const std::uint16_t to) { return static_cast<float>(static_cast<std::int16_t>(to - from)) / 65536.0F; }
} // namespace

TEST_CASE("world: monster poses: on feet a round of the walk goes by with its stride over the ground, and without at its own speed") {
    const C::MonsterModel& onFeet = *Kind(Small()).monster->model;
    REQUIRE(onFeet.stride.has_value());
    // The small walk's ground goes by at a metre a round.
    CHECK(*onFeet.stride == doctest::Approx(1.0F).epsilon(0.01));
    SmallMonster floats;
    floats.model = Without(floats.model, kFeet);
    const PW::GameContent floating = With(floats);
    const C::MonsterModel& noFeet = *Kind(floating).monster->model;
    for (const float speed : {0.4F, 1.0F, 5.4F}) {
        CAPTURE(speed);
        const auto metres = static_cast<float>(speed * kStepSeconds);
        PW::MonsterGait walks{}, hovers{};
        // Two and a quarter rounds of its walk.
        const auto steps = static_cast<int>(std::lround(2.25F * *onFeet.stride / metres));
        for (int i = 0; i < steps; ++i) PW::StepGait(onFeet, metres, kStepSeconds, walks);
        const float over = static_cast<float>(steps) * metres / *onFeet.stride;
        CHECK_MESSAGE(std::abs(Between(static_cast<std::uint16_t>(std::lround(std::fmod(over, 1.0F) * 65536.0F)), walks.round)) < 0.01F, "[mp-stride] " << walks.round);
        CHECK_MESSAGE(walks.walking == 255, "[mp-stride]");
        // Its clip is a second: 64 steps.
        for (int i = 0; i < 80; ++i) PW::StepGait(noFeet, metres, kStepSeconds, hovers);
        CHECK_MESSAGE(std::abs(Between(16384, hovers.round)) < 0.001F, "[mp-own-speed] whatever its speed: " << hovers.round);
    }
}

TEST_CASE("world: monster poses: a walk comes and goes in the model's fade, and what hardly moves stands") {
    C::MonsterModel model = *Kind(Small()).monster->model;
    PW::MonsterGait gait{};
    const auto step = [&](const float metres) { PW::StepGait(model, metres, kStepSeconds, gait); };
    // The fade is 0.1 s: 6.4 steps.
    step(0.02F);
    CHECK_MESSAGE(gait.walking == 40, "[mp-fade] " << int(gait.walking));
    for (int i = 0; i < 5; ++i) step(0.02F);
    CHECK_MESSAGE(gait.walking == 240, "[mp-fade] " << int(gait.walking));
    step(0.02F);
    CHECK_MESSAGE(gait.walking == 255, "[mp-fade] " << int(gait.walking));
    const std::uint16_t round = gait.round;
    for (int i = 0; i < 7; ++i) step(0.0F);
    CHECK_MESSAGE(gait.walking == 0, "[mp-stops] " << int(gait.walking));
    CHECK_MESSAGE(gait.round == round, "[mp-stops] its feet stay");
    // What is left of a step into a wall.
    for (int i = 0; i < 10; ++i) step(0.0004F);
    CHECK_MESSAGE(gait.walking == 0, "[mp-held] " << int(gait.walking));
    // However long the fade, it ends.
    model.fadeSeconds = 100.0F;
    step(0.02F);
    CHECK_MESSAGE(gait.walking == 1, "[mp-long-fade]");
    // One that floats goes on until it is seen to stand, and no longer.
    C::MonsterModel floats = *Kind(Small()).monster->model;
    floats.stride.reset();
    gait = {.round = 0, .walking = 60};
    PW::StepGait(floats, 0.0F, kStepSeconds, gait);
    CHECK_MESSAGE(gait.round == 1024, "[mp-floats-out] " << gait.round);
    PW::StepGait(floats, 0.0F, kStepSeconds, gait);
    CHECK_MESSAGE((gait == PW::MonsterGait{.round = 1024, .walking = 0}), "[mp-floats-out]");
    // A model without a walk stands.
    floats.walk.reset();
    PW::StepGait(floats, 0.02F, kStepSeconds, gait);
    CHECK_MESSAGE((gait == PW::MonsterGait{.round = 1024, .walking = 0}), "[mp-no-walk]");
}

TEST_CASE("world: monster poses: it runs by as much as it is faster than its walk, comes there in the fade, and its feet tread at every speed") {
    const PW::GameContent content = With(SmallMonster::Running());
    const C::MonsterModel& model = *Kind(content).monster->model;
    // The walk's feet go at 1 m/s and a metre a round, the run's at 4 and two.
    const auto settled = [&](const float speed) {
        PW::MonsterGait gait{};
        for (int i = 0; i < 20; ++i) PW::StepGait(model, static_cast<float>(speed * kStepSeconds), kStepSeconds, gait);
        return gait;
    };
    for (const auto& [speed, running, stride] : {std::tuple{0.5F, 0.0F, 1.0F}, {1.0F, 0.0F, 1.0F}, {1.75F, 0.25F, 1.25F}, {2.5F, 0.5F, 1.5F}, {4.0F, 1.0F, 2.0F}, {8.0F, 1.0F, 2.0F}}) {
        CAPTURE(speed);
        PW::MonsterGait gait = settled(speed);
        CHECK_MESSAGE(std::abs(static_cast<float>(gait.running) - running * 255.0F) <= 1.0F, "[mp-run] " << int(gait.running));
        float rounds = 0.0F;
        for (int i = 0; i < 128; ++i) {
            const std::uint16_t before = gait.round;
            PW::StepGait(model, static_cast<float>(speed * kStepSeconds), kStepSeconds, gait);
            rounds += Between(before, gait.round);
        }
        CHECK_MESSAGE(rounds * stride == doctest::Approx(speed * 2.0F).epsilon(0.005), "[mp-run-treads] " << rounds);
    }
    // The fade is 0.1 s: 40 of 255 a step, either way.
    PW::MonsterGait gait{};
    const auto step = [&](const float speed) {
        PW::StepGait(model, static_cast<float>(speed * kStepSeconds), kStepSeconds, gait);
        return int(gait.running);
    };
    CHECK_MESSAGE(step(8.0F) == 40, "[mp-run-fade] " << int(gait.running));
    CHECK_MESSAGE(step(8.0F) == 80, "[mp-run-fade] " << int(gait.running));
    CHECK_MESSAGE(step(0.5F) == 40, "[mp-run-fade] " << int(gait.running));
    // It stops out of the run it was in.
    CHECK_MESSAGE(step(0.0F) == 40, "[mp-run-stops] " << int(gait.running));
    CHECK_MESSAGE(gait.walking == 80, "[mp-run-stops] " << int(gait.walking));
    // Without a run it walks at any speed.
    gait = {};
    for (int i = 0; i < 20; ++i) PW::StepGait(*Kind(Small()).monster->model, static_cast<float>(8.0 * kStepSeconds), kStepSeconds, gait);
    CHECK_MESSAGE(gait.running == 0, "[mp-run-none]");
    CHECK_MESSAGE(PW::BlendGaits({.running = 0}, {.running = 255}, 0.2F).running == 51, "[mp-run-blend]");
    CHECK_MESSAGE(PW::BlendGaits({.running = 200}, {.running = 100}, 0.5F).running == 150, "[mp-run-blend]");

    // Dead as it runs it is held in that, to fall from it.
    PoseMatch match("goes", content);
    match.AddPlayer({5.0F, 0.0F, 16.0F});
    match.Run(60);
    match.World().GetMut<PW::MonsterBody>(match.monster)->gait.running = 200;
    *match.World().GetMut<PW::MonsterHealth>(match.monster) = {.hp = 0, .deathTick = match.Now()};
    const PW::MonsterGait last = match.Gait();
    REQUIRE(last.walking == 255);
    match.Run(20);
    CHECK_MESSAGE(match.Gait() == last, "[mp-run-dead]");
}

TEST_CASE("world: monster poses: a late shot meets one as much running as the shooter saw it") {
    // So long a fade that it stays as it is put.
    SmallMonster monster = SmallMonster::Running();
    monster.model.replace(monster.model.find(R"("fade_seconds": 0.1)"), std::string_view(R"("fade_seconds": 0.1)").size(), R"("fade_seconds": 100)");
    const PW::GameContent content = With(monster);
    // The run has the hips, and the hand with them, 0.3 m lower and farther back.
    const Math::Vec3 walks = kHome + Math::Vec3{-1.0F, 1.5F, 0.05F}, runs = walks + Math::Vec3{0.0F, -0.3F, -0.3F};
    // It ran until five steps ago.
    const auto meets = [&](const Math::Vec3& at, const std::uint64_t back) {
        PoseMatch match("stands", content);
        match.Put(match.shooter, {2.0F, 0.0F, 8.0F});
        for (int i = 0; i < 25; ++i) {
            match.World().GetMut<PW::MonsterBody>(match.monster)->gait = {.round = 0, .walking = 255, .running = static_cast<std::uint8_t>(i < 20 ? 255 : 0)};
            match.Run(1);
        }
        const PW::ShotRecord shot = match.FireSeeing(match.shooter, at, static_cast<double>(match.Now() + 1 - back));
        return shot.target == match.monster && shot.part == Hand(Kind(content));
    };
    CHECK_MESSAGE(meets(runs, 10), "[mp-run-seen] it still ran");
    CHECK_FALSE_MESSAGE(meets(walks, 10), "[mp-run-seen] and did not walk");
    CHECK_MESSAGE(meets(walks, 0), "[mp-run-seen] to one who sees it now");
    CHECK_FALSE_MESSAGE(meets(runs, 0), "[mp-run-seen] to one who sees it now");
}

TEST_CASE("world: monster poses: between two steps the round goes on over its end, and never back") {
    const PW::MonsterGait late{.round = 64225, .walking = 200}, early{.round = 1311, .walking = 100};
    const PW::MonsterGait half = PW::BlendGaits(late, early, 0.5F);
    CHECK_MESSAGE(std::abs(Between(0, half.round)) < 0.001F, "[mp-blend-round] " << half.round);
    CHECK_MESSAGE(half.walking == 150, "[mp-blend-round] " << int(half.walking));
    CHECK_MESSAGE(PW::BlendGaits(late, early, 0.0F) == late, "[mp-blend-ends]");
    CHECK_MESSAGE(PW::BlendGaits(late, early, 1.0F) == early, "[mp-blend-ends]");
    CHECK_MESSAGE(PW::BlendGaits({.walking = 0}, {.walking = 255}, 0.2F).walking == 51, "[mp-blend-ends] more too");
}

TEST_CASE("world: monster poses: the body kept of a time has its gait of that time, what it did, and the last hurt before it") {
    PW::BodyHistory history(20.0);
    const auto add = [&](const std::uint64_t tick, const std::uint16_t round, const std::uint64_t since, const std::uint64_t hurt) {
        history.Begin(tick);
        history.Add({.id = 9, .gait = {.round = round, .walking = 255}, .act = {.attack = 1, .since = since}, .hurtTick = hurt});
    };
    // Hurt in step 10 and in 12, each kept by the step after.
    add(10, 0, 3, 0);
    add(11, 1000, 3, 10);
    add(12, 2000, 12, 10);
    add(13, 3000, 12, 12);
    const auto at = [&](const double time) {
        const auto body = history.At(9, time);
        REQUIRE(body.has_value());
        return *body;
    };
    CHECK_MESSAGE(at(10.5).gait.round == 500, "[mp-kept]");
    CHECK_MESSAGE(at(10.5).hurtTick == 10U, "[mp-kept-hurt] of the step the time is in");
    CHECK_MESSAGE(at(11.5).act.since == 3U, "[mp-kept] the next has not begun");
    CHECK_MESSAGE(at(12.0).act.since == 12U, "[mp-kept]");
    CHECK_MESSAGE(at(12.0).hurtTick == 12U, "[mp-kept-hurt]");
    CHECK_MESSAGE(at(11.9).hurtTick == 10U, "[mp-kept-hurt]");
    // A Client's states have the hurt of their own step: what comes later is not yet.
    CHECK_MESSAGE(PW::HurtAt(4, 11, 10.5) == 4U, "[mp-hurt-at]");
    CHECK_MESSAGE(PW::HurtAt(4, 11, 11.0) == 11U, "[mp-hurt-at]");
}

TEST_CASE("world: monster poses: what comes after somebody walks as far as it goes, and one of blocks has no gait") {
    PoseMatch match("goes");
    match.AddPlayer({5.0F, 0.0F, 16.0F});
    const float stride = *match.World().Resource<PW::GameRules>()->characters.kinds.at(1).monster->model->stride;
    float gone = 0.0F, counted = 0.0F;
    for (int i = 0; i < 200; ++i) {
        const PW::MonsterBody before = match.Stood(match.monster);
        match.Run(1);
        gone += OverGround(before.feet, match.Stood(match.monster).feet);
        counted += Between(before.gait.round, match.Gait().round);
    }
    CHECK_MESSAGE(gone > 2.0F, "[mp-walks] the premise: " << gone);
    CHECK_MESSAGE(counted * stride == doctest::Approx(gone).epsilon(0.02), "[mp-walks]");
    CHECK_MESSAGE(match.Gait().walking == 255, "[mp-walks]");
    // Dead as it walks, it is held in what it was in, to fall from it.
    *match.World().GetMut<PW::MonsterHealth>(match.monster) = {.hp = 0, .deathTick = match.Now()};
    const PW::MonsterGait last = match.Gait();
    match.Run(20);
    CHECK_MESSAGE(match.Gait() == last, "[mp-dead]");

    PoseMatch blocks("blocks");
    blocks.AddPlayer({5.0F, 0.0F, 16.0F});
    blocks.Run(100);
    CHECK_MESSAGE(OverGround(blocks.Stood(blocks.monster).feet, kHome) > 1.0F, "[mp-blocks] the premise");
    CHECK_MESSAGE(blocks.Gait() == PW::MonsterGait{}, "[mp-blocks]");
}

TEST_CASE("world: monster poses: it is seen to be hurt again only when the last is over, and not as it attacks or dies") {
    PoseMatch match("stands");
    match.Put(match.shooter, {5.0F, 0.0F, 9.0F});
    const Math::Vec3 chest = kHome + Math::Vec3{0.0F, 1.3F, 0.0F};
    const std::uint64_t first = match.Shoot(chest).tick;
    CHECK_MESSAGE(match.HurtTick() == first, "[mp-hurt]");
    // Its clip is 0.4 s, 26 steps: 14 and one from one shot to the next.
    const PW::ShotRecord second = match.Shoot(chest);
    REQUIRE(second.tick < first + 26);
    REQUIRE(second.target == match.monster);
    CHECK_MESSAGE(match.HurtTick() == first, "[mp-hurt-on] it plays on");
    const std::uint64_t third = match.Shoot(chest).tick;
    REQUIRE(third >= first + 26);
    CHECK_MESSAGE(match.HurtTick() == third, "[mp-hurt-again]");
    match.Run(40);
    match.World().GetMut<PW::MonsterHealth>(match.monster)->hp = 1;
    match.Shoot(chest);
    REQUIRE(!match.Health(match.monster).Alive());
    CHECK_MESSAGE(match.HurtTick() == third, "[mp-hurt-dies]");

    PoseMatch strikes("swipes");
    strikes.Put(strikes.shooter, {5.0F, 0.0F, 9.0F});
    const std::uint64_t since = strikes.Begins();
    REQUIRE(strikes.Shoot(chest).target == strikes.monster);
    REQUIRE(strikes.Now() < since + Ticks(1.25));
    CHECK_MESSAGE(strikes.HurtTick() == 0U, "[mp-hurt-attacks]");

    // To the step: over with its clip, and at once with the attack.
    const C::CharacterDefinition& kind = Kind(Small());
    const auto flinches = [&](const C::CharacterDefinition& one, const std::uint64_t tick, const std::uint64_t swipes) {
        return PW::Flinches(one, {.attack = kSwipe, .since = swipes}, {.hp = 1, .hurtTick = 100}, tick, kNanos);
    };
    CHECK_FALSE_MESSAGE(flinches(kind, 125, 0), "[mp-flinch]");
    CHECK_MESSAGE(flinches(kind, 126, 0), "[mp-flinch]");
    CHECK_FALSE_MESSAGE(flinches(kind, 200, 200), "[mp-flinch]");
    CHECK_FALSE_MESSAGE(flinches(kind, 279, 200), "[mp-flinch]");
    CHECK_MESSAGE(flinches(kind, 280, 200), "[mp-flinch]");
    CHECK_FALSE_MESSAGE(flinches(Kind(Small(), "blocks"), 200, 0), "[mp-flinch-none] blocks");
    SmallMonster stolid;
    stolid.model = Without(stolid.model, R"("hurt": {"model": "test.walker.clips", "clip": "hurt"}, )");
    CHECK_FALSE_MESSAGE(flinches(Kind(With(stolid)), 200, 0), "[mp-flinch-none] no clip of it");
}

namespace {
// The middle of the ball on the small hand of one at home that faces yaw 0, its arm turned forward by degrees.
Math::Vec3 HandAt(const float degrees) {
    const float turn = degrees * kDegree;
    // The arm is 0.8 m to its right, and the ball 0.05 m before the hand.
    return kHome + Math::Vec3{-0.2F - 0.8F * std::cos(turn) + 0.05F * std::sin(turn), 1.5F, 0.8F * std::sin(turn) + 0.05F * std::cos(turn)};
}
} // namespace

TEST_CASE("world: monster poses: a shot meets the hand where the swipe has it, where the shooter saw it, and not where it hung") {
    PoseMatch match("swipes");
    // Before it, for it to strike at, and so far aside that a shot at the hand passes the body.
    match.Put(match.shooter, {2.0F, 0.0F, 8.0F});
    const sim::AttackSteps steps = sim::StepsOf(Kind(Small()).attacks[kSwipe], kNanos);
    // It turns to nobody: it stands and looks along +Z.
    const auto meets = [&](const Math::Vec3& at, const std::uint64_t tick, const std::uint64_t back) {
        match.RunTo(tick - 1);
        REQUIRE(match.Stood(match.monster).yaw == 0.0F);
        const PW::ShotRecord shot = match.FireSeeing(match.shooter, at, static_cast<double>(tick - back));
        match.Release(match.shooter);
        return shot.target == match.monster && shot.part == Hand(Kind(Small()));
    };
    // The windup's end has the arm at 80 degrees; ten steps on, 0.3125 of the recovery's 120 back.
    constexpr std::uint64_t kBack = 10;
    const float later = 80.0F - 120.0F * (static_cast<float>(kBack) / static_cast<float>(steps.over - steps.strike));
    REQUIRE(OverGround(HandAt(80.0F), HandAt(later)) > 0.3F);
    CHECK_MESSAGE(meets(HandAt(80.0F), match.Begins() + steps.strike, 0), "[mp-hand] where it is");
    CHECK_FALSE_MESSAGE(meets(HandAt(0.0F), match.Begins() + steps.strike, 0), "[mp-hand] not where it hung");
    CHECK_MESSAGE(meets(HandAt(80.0F), match.Begins() + steps.strike + kBack, kBack), "[mp-hand-seen]");
    CHECK_FALSE_MESSAGE(meets(HandAt(later), match.Begins() + steps.strike + kBack, kBack), "[mp-hand-seen] not where it is now");
    CHECK_MESSAGE(meets(HandAt(later), match.Begins() + steps.strike + kBack, 0), "[mp-hand-seen] to one who sees it now");
}

TEST_CASE("world: monster poses: of a player and a monster in a row the nearer is struck, and a monster in a portal's room through its door") {
    PoseMatch match("stands");
    match.Put(match.shooter, {5.0F, 0.0F, 12.0F});
    const K::EntityId other = match.AddPlayer({5.0F, 0.0F, 8.0F});
    const Math::Vec3 chest = kHome + Math::Vec3{0.0F, 1.3F, 0.0F};
    CHECK_MESSAGE(match.Shoot(chest).target == other, "[mp-row] the player is before it");
    // Within what is around the monster, and still before its body.
    match.Put(other, {5.0F, 0.0F, 4.8F});
    CHECK_MESSAGE(match.Shoot(chest).target == other, "[mp-row] close before it");
    match.Put(other, {5.0F, 0.0F, 2.0F});
    CHECK_MESSAGE(match.Shoot(chest).target == match.monster, "[mp-row] behind it");

    auto content = std::make_shared<PW::GameContent>(Small());
    std::string error;
    auto scene = LinkedScene(*content, ShellAndRoom() + ", " + Point(701, "stands", {15.0F, 0.0F, 15.0F}, 0.0F), BareArena(), error);
    REQUIRE_MESSAGE(scene.has_value(), error);
    content->scenes.at(BareArena()) = std::move(*scene);
    MonsterMatch portal(content, 0, BareArena(), {5.0F, 0.0F, 13.0F});
    const K::EntityId monster = portal.Out();
    portal.World().GetMut<PW::MonsterBody>(monster)->feet = {400.0F, 0.0F, -5.0F};
    portal.World().GetMut<PW::MonsterHealth>(monster)->hp = 10'000'000;
    // The room lies behind the doorway as if it went on there: its hand is a metre to its right.
    const PW::ShotRecord body = portal.Fire({5.0F, 1.3F, 5.0F}), hand = portal.Fire({4.0F, 1.5F, 5.05F});
    CHECK_MESSAGE(body.target == monster, "[mp-portal]");
    CHECK_MESSAGE((body.distance > 7.0F && body.distance < 8.2F), "[mp-portal] both ways together: " << body.distance);
    CHECK_MESSAGE((hand.target == monster && hand.part == Hand(Kind(Small()))), "[mp-portal] its hand");
}

TEST_CASE("world: monster poses: the moment is the seen one's to a part of a step, but an attack with landings is the own step's") {
    C::CharacterDefinition kind = Kind(Small());
    const auto handOf = [&](const PW::SeenMonster& seen) {
        C::MonsterPoser poser;
        const auto shapes = PW::StruckShapes(kind, seen, poser);
        return shapes.at(1).a;
    };
    const auto apart = [&](const PW::SeenMonster& a, const PW::SeenMonster& b) { return Math::Length(handOf(a) - handOf(b)); };
    const PW::MonsterAct act{.attack = kSwipe, .since = 100};
    const auto seen = [&](const double time, const std::uint64_t now) {
        return PW::SeenMonster{.id = 5, .time = time, .act = act, .now = {act, now, kNanos, std::nullopt}};
    };
    CHECK_MESSAGE(apart(seen(120.0, 130), seen(120.0, 120)) == 0.0F, "[mp-moment] whatever step it is now");
    CHECK_MESSAGE(apart(seen(120.5, 130), seen(120.0, 130)) > 0.001F, "[mp-moment] between two steps");
    // The same attack with a landing: the hand of the own step, wherever the body is seen.
    kind.attacks[kSwipe].landings = 1;
    CHECK_MESSAGE(apart(seen(120.0, 130), seen(120.0, 120)) > 0.05F, "[mp-own-step]");
    PW::SeenMonster stopped = seen(120.0, 140);
    stopped.now.stopped = 130;
    CHECK_MESSAGE(PW::PoseMomentOf(kind, stopped).act->step == 130.0, "[mp-own-step] its death ends it");
    // It has begun another since, which is the body's: the one with the landing is not played on in the body's time.
    PW::SeenMonster next = seen(175.0, 190);
    next.now.act = {.attack = 0, .since = 185};
    CHECK_FALSE_MESSAGE(PW::PoseMomentOf(kind, next).act.has_value(), "[mp-own-step] it is over");
    PW::SeenMonster never = seen(120.0, 130);
    never.now.act = never.act = {};
    CHECK_FALSE_MESSAGE(PW::PoseMomentOf(kind, never).act.has_value(), "[mp-moment] it has begun none");
    CHECK_FALSE_MESSAGE(PW::PoseMomentOf(kind, never).hurt.has_value(), "[mp-moment]");
    CHECK_FALSE_MESSAGE(PW::PoseMomentOf(kind, never).died.has_value(), "[mp-moment]");
}

namespace {
// A crowd to shoot into: monsters on the model, of blocks, on the model with the shapes of blocks, and of blocks with a
// hand away at its landing, each in a moment of its own.
struct Crowd final {
    std::vector<const C::CharacterDefinition*> kinds;
    std::vector<PW::SeenMonster> bodies;
};
Crowd CrowdOf(const std::vector<const C::CharacterDefinition*>& kinds, std::mt19937& random, const std::size_t count, const float wide) {
    std::uniform_real_distribution<float> place(-wide, wide), turn(-3.0F, 3.0F);
    std::uniform_int_distribution<int> any(0, 65535);
    Crowd crowd;
    for (std::size_t i = 0; i < count; ++i) {
        const C::CharacterDefinition* const kind = kinds[i % kinds.size()];
        PW::SeenMonster one{.id = 100 + i, .time = 1000.0 + any(random) / 65536.0};
        one.body = {{place(random), 0.0F, place(random)}, turn(random), {static_cast<std::uint16_t>(any(random)), static_cast<std::uint8_t>(any(random) % 256), static_cast<std::uint8_t>(any(random) % 256)}};
        if (any(random) % 2 == 0) one.act = {.attack = kSwipe, .since = 1000U - static_cast<std::uint64_t>(any(random) % 100), .landings = 1, .at = {Math::Vec3{place(random), 0.0F, place(random)}}};
        if (any(random) % 3 == 0) one.hurtTick = 1000U - static_cast<std::uint64_t>(any(random) % 30);
        one.now = {one.act, 1000, kNanos, std::nullopt};
        crowd.kinds.push_back(kind);
        crowd.bodies.push_back(one);
    }
    return crowd;
}
// What a shot meets of all of them: each posed whole and tried.
sim::ShotOutcome All(const Crowd& crowd, const Math::Ray& ray, const std::optional<float> wall) {
    std::vector<sim::BodyHitCandidate> met;
    for (std::size_t i = 0; i < crowd.bodies.size(); ++i) {
        const C::CharacterDefinition& kind = *crowd.kinds[i];
        const PW::SeenMonster& body = crowd.bodies[i];
        std::vector<C::HitShape> shapes;
        C::MonsterPoser poser;
        if (kind.monster) {
            std::vector<Math::Matrix4> nodes;
            C::ModelSpace(*kind.monster->model, C::PoseMonster(kind, PW::PoseMomentOf(kind, body), poser), nodes);
            shapes = C::PlaceHitShapes(kind.monster->shapes, &nodes, body.body.feet, body.body.yaw);
        } else {
            shapes = PW::StruckShapes(kind, body, poser);
        }
        if (const auto hit = PW::StrikeBody(shapes, kind.parts, ray, 60.0F, wall)) met.push_back({body.id, hit->distance, hit->part});
    }
    return sim::ChooseShotOutcome(wall ? std::optional(sim::WorldHitCandidate{*wall, 0}) : std::nullopt, met, 60.0F);
}
// ... and as the Match tries them. posed: how many it posed. inOrder: false tries every one a shot may meet.
sim::ShotOutcome Nearest(const Crowd& crowd, const Math::Ray& ray, const std::optional<float> wall, std::size_t& posed, C::MonsterPoser& poser, const bool inOrder = true) {
    std::vector<PW::BodyAhead<std::size_t>> ahead;
    for (std::size_t i = 0; i < crowd.bodies.size(); ++i) {
        if (const auto from = PW::MetFrom(*crowd.kinds[i], crowd.bodies[i], ray, 60.0F)) ahead.push_back({i, inOrder ? *from : 0.0F});
    }
    const auto strike = [&](const std::size_t i) -> std::optional<sim::BodyHitCandidate> {
        ++posed;
        const auto hit = PW::StrikeBody(PW::StruckShapes(*crowd.kinds[i], crowd.bodies[i], poser), crowd.kinds[i]->parts, ray, 60.0F, wall);
        return hit ? std::optional(sim::BodyHitCandidate{crowd.bodies[i].id, hit->distance, hit->part}) : std::nullopt;
    };
    return sim::ChooseShotOutcome(wall ? std::optional(sim::WorldHitCandidate{*wall, 0}) : std::nullopt, PW::StrikeNearest(std::move(ahead), wall, strike), 60.0F);
}
bool Same(const sim::ShotOutcome& a, const sim::ShotOutcome& b) {
    return a.kind == b.kind && a.target == b.target && a.part == b.part && a.distance == b.distance;
}
} // namespace

TEST_CASE("world: monster poses: what is left out saves time and nothing else: a thousand shots into a crowd meet the same") {
    const C::CharacterDefinition& onModel = Kind(Small());
    const C::CharacterDefinition& blocks = Kind(Small(), "blocks");
    C::CharacterDefinition reaches = blocks;
    reaches.attacks[kSwipe].landings = 1;
    reaches.attacks[kSwipe].moves.push_back({.part = Hand(blocks), .landing = 0, .offset = {0.0F, 1.0F, 0.0F}, .aboveMetres = 0.0F, .dropSeconds = 0.25F, .returnSeconds = 0.25F});
    // Its shapes hang on it, whatever its pose: no bone of it is posed.
    SmallMonster boxed;
    boxed.hits = SmallMonster::Hits("");
    const PW::GameContent boxes = With(boxed);
    const C::CharacterDefinition& onBoxes = Kind(boxes);
    CHECK_MESSAGE(onBoxes.monster->struck.model.body->nodes.empty(), "[mp-struck-body]");
    // No more to pose than the shapes hang from: hips, chest, head and the arm's three.
    CHECK_MESSAGE(onModel.monster->model->body->nodes.size() == 9U, "[mp-struck-body]");
    CHECK_MESSAGE(onModel.monster->struck.model.body->nodes.size() == 6U, "[mp-struck-body]");
    const PW::GameContent running = With(SmallMonster::Running());
    const C::CharacterDefinition& runs = Kind(running);
    std::mt19937 random(20270101);
    std::uniform_real_distribution<float> place(-7.0F, 7.0F), up(0.2F, 1.8F), chance(0.0F, 1.0F);
    std::size_t bodies = 0, walls = 0, tried = 0, posed = 0, ahead = 0;
    C::MonsterPoser poser;
    for (int shot = 0; shot < 1000; ++shot) {
        const Crowd crowd = CrowdOf({&onModel, &blocks, &onBoxes, &runs, &reaches}, random, 25, 5.0F);
        const Math::Vec3 from{place(random), up(random), place(random)};
        // At something, and past much: at a hand's height, or a body's middle.
        const Math::Vec3 at = crowd.bodies[static_cast<std::size_t>(shot) % 25].body.feet + Math::Vec3{chance(random) - 0.5F, up(random), chance(random) - 0.5F};
        if (Math::Length(at - from) < 0.01F) continue;
        const Math::Ray ray{from, Math::Normalize(at - from)};
        const std::optional<float> wall = shot % 4 == 0 ? std::optional(4.0F + 6.0F * chance(random)) : std::nullopt;
        const sim::ShotOutcome expected = All(crowd, ray, wall);
        const sim::ShotOutcome got = Nearest(crowd, ray, wall, posed, poser);
        if (!Same(expected, got)) CHECK_MESSAGE(false, "[mp-same] shot " << shot << ": " << expected.target << " at " << expected.distance << ", " << got.target << " at " << got.distance);
        static_cast<void>(Nearest(crowd, ray, wall, ahead, poser, false));
        ++tried;
        bodies += expected.kind == sim::ShotHitKind::Body ? 1U : 0U;
        walls += expected.kind == sim::ShotHitKind::World ? 1U : 0U;
    }
    CHECK_MESSAGE(tried > 990U, "[mp-same]");
    CHECK_MESSAGE(bodies > 300U, "[mp-same] " << bodies);
    CHECK_MESSAGE(walls > 30U, "[mp-same] " << walls);
    CHECK_MESSAGE(posed < ahead, "[mp-spared] " << posed << " of " << ahead);
}

TEST_CASE("world: monster poses: one grazed at the very edge is met, two at one place by the lower number, and one from within it") {
    const C::CharacterDefinition& kind = Kind(Small());
    std::size_t posed = 0;
    C::MonsterPoser poser;
    // At its strike, where the arm is straight and the hand the farthest out: past the ball by a hair less than its radius.
    const auto swiping = [&](const K::EntityId id) {
        PW::SeenMonster one{.id = id, .time = 1000.0, .act = {.attack = kSwipe, .since = 1000 - sim::StepsOf(kind.attacks[kSwipe], kNanos).strike}};
        one.now = {one.act, 1000, kNanos, std::nullopt};
        return one;
    };
    Crowd one{{&kind}, {swiping(7)}};
    const auto hand = PW::StruckShapes(kind, one.bodies[0], poser).at(1);
    for (const float off : {0.9999F, 1.0001F}) {
        for (const Math::Vec3& side : {Math::Vec3{0, 1, 0}, Math::Vec3{0, -1, 0}, Math::Vec3{0, 0, 1}}) {
            const Math::Ray ray{hand.a + side * (hand.radius * off) + Math::Vec3{40.0F, 0, 0}, {-1, 0, 0}};
            const sim::ShotOutcome expected = All(one, ray, std::nullopt);
            CHECK_MESSAGE((expected.kind == sim::ShotHitKind::Body) == (off < 1.0F), "[mp-graze] the premise");
            CHECK_MESSAGE(Same(expected, Nearest(one, ray, std::nullopt, posed, poser)), "[mp-graze]");
        }
    }
    // Past a ball as far out as what is around them all, which hangs on the monster.
    SmallMonster wide;
    wide.hits = SmallMonster::Hits(R"("model_shapes": [{"part": "body", "kind": "sphere", "offset": [1.5, 1, 0], "radius": 0.2}, {"part": "hand", "kind": "sphere", "offset": [0, 1, 0], "radius": 0.1}], )");
    const PW::GameContent widely = With(wide);
    const Crowd wideOne{{&Kind(widely)}, {swiping(7)}};
    for (const float at : {1.6999F, 1.7001F}) {
        const Math::Ray ray{{at, 1.0F, 5.0F}, {0, 0, -1}};
        const sim::ShotOutcome expected = All(wideOne, ray, std::nullopt);
        CHECK_MESSAGE((expected.kind == sim::ShotHitKind::Body) == (at < 1.7F), "[mp-graze] the premise");
        CHECK_MESSAGE(Same(expected, Nearest(wideOne, ray, std::nullopt, posed, poser)), "[mp-graze] as far out as any");
    }
    // What is around them all goes 0.02 m farther out than any, for what rounding takes off.
    for (const float at : {1.7199F, 1.7201F}) {
        CHECK_MESSAGE(PW::MetFrom(Kind(widely), swiping(7), {{at, 1.0F, 5.0F}, {0, 0, -1}}, 60.0F).has_value() == (at < 1.72F), "[mp-graze] around them all: " << at);
    }
    // From in it.
    const Math::Ray inside{{0.0F, 1.3F, 0.0F}, {0, 0, 1}};
    CHECK_MESSAGE(Nearest(one, inside, std::nullopt, posed, poser).distance == 0.0F, "[mp-within]");
    // Two at one place, the higher number first.
    const Crowd two{{&kind, &kind}, {swiping(9), swiping(8)}};
    CHECK_MESSAGE(Nearest(two, {{0.0F, 1.3F, 5.0F}, {0, 0, -1}}, std::nullopt, posed, poser).target == 8U, "[mp-one-place]");
    CHECK_MESSAGE(Nearest(two, inside, std::nullopt, posed, poser).target == 8U, "[mp-one-place] from within both");
    // One behind the wall, and one behind the one struck, are not posed.
    Crowd row{{&kind, &kind}, {swiping(8), swiping(9)}};
    row.bodies[1].body.feet.z = -8.0F;
    posed = 0;
    CHECK(Nearest(row, {{0.0F, 1.3F, 5.0F}, {0, 0, -1}}, std::nullopt, posed, poser).target == 8U);
    CHECK_MESSAGE(posed == 1U, "[mp-spared] " << posed);
    CHECK(Nearest(row, {{0.0F, 1.3F, 5.0F}, {0, 0, -1}}, 2.0F, posed, poser).kind == sim::ShotHitKind::World);
    CHECK_MESSAGE(posed == 1U, "[mp-spared] behind the wall");
}

TEST_CASE("world: monster poses: a corpse is reached where the fall leaves it, or lying as one of blocks does") {
    const auto shape = [](const std::function<void(SmallMonster&)>& change) {
        SmallMonster monster;
        change(monster);
        return PW::CorpseShapeOf(Kind(With(monster)));
    };
    const PW::CorpseShape fallen = shape([](SmallMonster&) {});
    // Its hips 0.8 m back and 0.2 high, its back down: the head 0.8 m on, the arm out to its right.
    const Math::Vec3 low = fallen.centre - fallen.half, high = fallen.centre + fallen.half;
    CHECK_MESSAGE(low.x == doctest::Approx(-1.1F).epsilon(0.001), "[mp-corpse] " << low.x);
    CHECK_MESSAGE(high.x == doctest::Approx(0.2F).epsilon(0.001), "[mp-corpse] " << high.x);
    CHECK_MESSAGE(low.y == doctest::Approx(0.0F).epsilon(0.001), "[mp-corpse] " << low.y);
    CHECK_MESSAGE(high.y == doctest::Approx(0.4F).epsilon(0.001), "[mp-corpse] " << high.y);
    CHECK_MESSAGE(low.z == doctest::Approx(-1.8F).epsilon(0.001), "[mp-corpse] " << low.z);
    CHECK_MESSAGE(high.z == doctest::Approx(-0.6F).epsilon(0.001), "[mp-corpse] " << high.z);
    const PW::CorpseShape blocks = PW::CorpseShapeOf(Kind(Small(), "blocks"));
    const auto lies = [&](const PW::CorpseShape& one) { return Math::Length(one.centre - blocks.centre) + Math::Length(one.half - blocks.half) == 0.0F; };
    CHECK(blocks.half.z == doctest::Approx(0.9F));
    CHECK_FALSE(lies(fallen));
    CHECK_MESSAGE(lies(shape([](SmallMonster& m) { m.model = Without(m.model, R"("fall": {"model": "test.walker.clips", "clip": "fall"},)"); })), "[mp-corpse-lies] no fall");
    CHECK_MESSAGE(lies(shape([](SmallMonster& m) { m.hits = SmallMonster::Hits(""); })), "[mp-corpse-lies] no shapes of its model");
    CHECK_MESSAGE(lies(shape([](SmallMonster& m) {
                      m.hits = SmallMonster::Hits(R"("model_shapes": [{"part": "body", "kind": "sphere", "offset": [0, 1, 0], "radius": 0.2}, {"part": "hand", "kind": "sphere", "offset": [1, 1, 0], "radius": 0.1}], )");
                  })),
                  "[mp-corpse-lies] none on a bone");
}

namespace {
// A monster of 65 bones, 21 of them under a shape, each with 31 keys in every clip. It runs too.
SmallMonster Large() {
    SmallMonster monster = SmallMonster::Running();
    auto bones = SmallBones();
    std::string shapes;
    for (int chain = 0; chain < 8; ++chain) {
        std::string parent = chain % 2 == 0 ? "Chest" : "Hips";
        for (int link = 0; link < 7; ++link) {
            const std::string name = "B" + std::to_string(chain) + "_" + std::to_string(link);
            bones.push_back({name, parent, {0.02F * static_cast<float>(chain - 4), 0.02F, 0.02F}});
            if (chain < 7 && link == 1) shapes += R"({"part": "body", "kind": "capsule", "from": ")" + parent + R"(", "to": ")" + name + R"(", "radius": 0.02}, )";
            parent = name;
        }
    }
    auto clips = SmallClips();
    clips.push_back(SmallRun());
    for (SmallClip& clip : clips) {
        const double seconds = clip.name == "run" ? 0.5 : 1.0;
        for (const SmallBone& bone : bones) {
            if (std::ranges::any_of(clip.tracks, [&](const SmallTrack& track) { return track.bone == bone.name; })) continue;
            SmallTrack track{bone.name, true, {}};
            for (int key = 0; key <= 30; ++key) track.keys.push_back({key / 30.0 * seconds, {0.0F, static_cast<float>(key % 7), 0.0F}});
            clip.tracks.push_back(std::move(track));
        }
    }
    monster.body = SmallFbx(bones, {}, true);
    monster.clips = SmallFbx(bones, clips, false);
    monster.hits = SmallMonster::Hits(R"("model_shapes": [)" + shapes + R"({"part": "body", "kind": "capsule", "from": "Hips", "to": "Head", "radius": 0.02},
        {"part": "hand", "kind": "sphere", "bone": "Hand", "radius": 0.02}], )");
    return monster;
}
double MicrosecondsOf(const int times, const std::function<void()>& work) {
    const auto begun = std::chrono::steady_clock::now();
    for (int i = 0; i < times; ++i) work();
    return std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - begun).count() / times;
}
} // namespace

// Declaration 8.3. Run by hand (--no-skip), where the Match runs: it says how long, and judges nothing.
TEST_CASE("world: monster poses: how long the Match takes with them" * doctest::skip()) {
    const PW::GameContent content = With(Large());
    const C::CharacterDefinition& kind = Kind(content);
    MESSAGE("bones: " << kind.monster->model->body->nodes.size() << " whole, " << kind.monster->struck.model.body->nodes.size() << " struck; shapes " << kind.monster->shapes.size());
    std::mt19937 random(7);
    const Crowd posing = CrowdOf({&kind}, random, 64, 1.0F);
    C::MonsterPoser poser;
    std::vector<Math::Matrix4> nodes;
    std::size_t next = 0, met = 0;
    const Math::Ray ray{{0.0F, 1.3F, 9.0F}, {0, 0, -1}};
    MESSAGE("one, struck body: " << MicrosecondsOf(20'000, [&] {
        const PW::SeenMonster& one = posing.bodies[next++ % 64];
        met += PW::StrikeBody(PW::StruckShapes(kind, one, poser), kind.parts, ray, 60.0F, std::nullopt).has_value() ? 1U : 0U;
    }) << " us");
    MESSAGE("one, whole body: " << MicrosecondsOf(20'000, [&] {
        const PW::SeenMonster& one = posing.bodies[next++ % 64];
        C::ModelSpace(*kind.monster->model, C::PoseMonster(kind, PW::PoseMomentOf(kind, one), poser), nodes);
        met += PW::StrikeBody(C::PlaceHitShapes(kind.monster->shapes, &nodes, one.body.feet, one.body.yaw), kind.parts, ray, 60.0F, std::nullopt).has_value() ? 1U : 0U;
    }) << " us");
    // Ten in a row; past every one by the edge of what is around it, or into the first.
    Crowd row = CrowdOf({&kind}, random, 10, 0.0F);
    for (std::size_t i = 0; i < 10; ++i) row.bodies[i].body.feet = {0.0F, 0.0F, -3.0F * static_cast<float>(i)};
    const float edge = kind.monster->enclosing.radius - 0.05F;
    std::size_t posed = 0;
    for (const auto& [what, x, inOrder] : {std::tuple{"four shots past ten", edge, true}, {"four shots into the first of ten, the nearest first", 0.0F, true},
                                           {"four shots into the first of ten, every one", 0.0F, false}}) {
        posed = 0;
        const double took = MicrosecondsOf(2'000, [&] {
            for (int shot = 0; shot < 4; ++shot) met += Nearest(row, {{x, 1.3F, 9.0F}, {0, 0, -1}}, std::nullopt, posed, poser, inOrder).kind == sim::ShotHitKind::Body ? 1U : 0U;
        });
        MESSAGE(what << ": " << took << " us, " << posed / 2'000 << " posed");
    }
    // Fifty that walk, and nobody shoots.
    for (const std::string spawn : {"blocks", "goes", "blocks", "goes"}) {
        std::string points;
        for (int i = 0; i < 50; ++i) {
            points += (i == 0 ? "" : ", ") + Point(701 + i, spawn, {1.5F + 1.7F * static_cast<float>(i % 10), 0.0F, 1.5F + 1.2F * static_cast<float>(i / 10)}, 0.0F);
        }
        MindMatch match(Rewinding(300, Furnished(content, points)), {}, {10.0F, 0.0F, 18.0F});
        match.World().GetMut<PW::PlayerCombat>(match.shooter)->hp = 1'000'000'000;
        match.Run(64);
        MESSAGE("a step of fifty (" << spawn << "): " << MicrosecondsOf(640, [&] { match.Run(1); }) << " us");
    }
    CHECK(met > 0U);
}
