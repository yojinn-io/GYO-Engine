// The bolts a monster throws (world/Flights.hpp; pvp-monster-bolt declaration section 6: D2 to D8, D10), from outside: how
// it turns, where the ball goes, what stops it and who is hurt. The kinds are the tests' own; the players move by their
// input, as a player's. (D1, what its file says, is in MeleeAttackTests.cpp and CharacterKindTests.cpp.)
#include <doctest/doctest.h>

#include "MonsterTestSupport.hpp"
#include "PortalRoomSupport.hpp"
#include "WorldTestSupport.hpp"

#include "object_fps_pvp/world/Effects.hpp"
#include "object_fps_pvp/world/Flights.hpp"
#include "object_fps_pvp/world/MonsterStrike.hpp"
#include "object_fps_pvp/world/Sight.hpp"

#include "engine/math/scalar/Angle.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace {
using namespace object_fps_pvp::test;
namespace sim = object_fps_pvp::sim;

constexpr std::uint32_t kDamage = 10'000;

std::string Bolt(const std::string& name, const std::string& lead, const std::string& speed, const std::string& radius,
                 const std::string& metres = "12") {
    return R"({"name": ")" + name + R"(", "shape": "bolt", "damage": 10, "gives": [{"effect": "bleeding"}], "reach_metres": 7, "lock_seconds": 0.3, "lead": )" + lead +
           R"(, "flies": {"metres": )" + metres + R"(, "metres_per_second": )" + speed + R"(, "radius_metres": )" + radius +
           R"(, "from_height_metres": 1.15}, "windup_seconds": 0.8, "recovery_seconds": 0.6, "cooldown_seconds": 2.5})";
}

// One kind with all the bolts (and a blow before them), and for each but the last a spawn whose brain stands, and throws that one
// when it may. And one that has no brain. A kind before it has the same attacks: its bolts come first of all that flies.
const PW::GameContent& Throwers() {
    static const PW::GameContent content = [] {
        const ContentFolder folder;
        folder.Write("effects/effects.json", R"({"version": 1, "effects": ["bleeding.json"]})");
        folder.Write("effects/bleeding.json", R"({"version": 1, "id": "bleeding", "name": {"line": "effect.bleeding.name", "text": "bleeding"}, "good": false,
            "every": {"seconds": 2, "hp": -1, "stops_at": 1}})");
        for (const std::string name : {"twin", "thrower"}) {
            folder.Kind(name, CharacterHead() + R"("body": {"height": 1.5, "radius": 0.5, "eye_height": 1.1},
                "movement": {"mode": "walk", "movement_speed": 2.5, "step_height": 0.5, "turn_degrees_per_second": 240}, "attacks": [
                {"name": "jab", "damage": 1, "reach_metres": 1, "arc_degrees": 60, "windup_seconds": 1, "recovery_seconds": 1, "cooldown_seconds": 2}, )" +
                                       Bolt("hex", "1", "10", "0.2") + ", " + Bolt("slack", "0.1", "10", "0.2") + ", " + Bolt("dart", "1", "40", "0.05") + ", " + Bolt("short", "1", "10", "0.2", "10") +
                                       R"(], "health": {"maximum_hp": 100, "parts": [{"name": "body", "permille": 1000}]}, "remains_seconds": 0.5, "blocks": {"body": [1, 1, 1]}})",
                        HitboxHead() + R"("shapes": [{"part": "body", "kind": "box", "offset": [0, 0.75, 0], "half": [0.4, 0.75, 0.4]}]})");
        }
        folder.Write("characters/characters.json", R"({"version": 1, "player": "player", "characters": ["player", "twin", "thrower"]})");
        for (const std::string attack : {"hex", "slack", "dart"}) {
            folder.Write("brains/" + attack + ".json", R"({"version": 5, "id": ")" + attack + R"(", "think_seconds": 0.1, "sight": {"zones": [{"degrees": 360, "from_metres": 0, "to_metres": 12}]},
                "hearing": 0, "states": [{"name": "guard", "choices": [{"name": "throw", "score": 1, "when": [{"is": "attack_ready", "attack": ")" + attack +
                R"("}], "do": {"action": "attack", "attack": ")" + attack + R"("}}, {"name": "wait", "score": 0, "do": {"action": "stand"}}]}]})");
            folder.Write("spawns/" + attack + ".json", R"({"version": 3, "id": ")" + attack + R"(", "character": "thrower", "brain": ")" + attack + "\"}");
        }
        // One that takes a second to notice somebody, before it alone, and keeps them in view for two once it turns away.
        folder.Write("brains/slow.json", R"({"version": 5, "id": "slow", "think_seconds": 0.1, "sight": {"zones": [{"degrees": 120, "from_metres": 0, "to_metres": 12,
            "near_seconds": 1, "far_seconds": 1}], "crouch_scale": 1, "wary_at": 0.5, "forget_seconds": 5, "lose_seconds": 1, "turned_away_seconds": 2},
            "hearing": 0, "states": [{"name": "guard", "choices": [{"name": "throw", "score": 1, "when": [{"is": "attack_ready", "attack": "hex"}], "do": {"action": "attack", "attack": "hex"}},
                {"name": "wait", "score": 0, "do": {"action": "stand"}}]}]})");
        folder.Write("spawns/slow.json", R"({"version": 3, "id": "slow", "character": "thrower", "brain": "slow"})");
        folder.Write("spawns/idle.json", R"({"version": 3, "id": "idle", "character": "thrower"})");
        folder.Write("brains/brains.json", R"({"version": 1, "brains": ["hex.json", "slack.json", "dart.json", "slow.json"]})");
        folder.Write("spawns/spawns.json", R"({"version": 1, "spawns": ["hex.json", "slack.json", "dart.json", "slow.json", "idle.json"]})");
        folder.BareArena();
        std::string error;
        auto loaded = PW::LoadGameContent(folder.root.string(), error);
        REQUIRE_MESSAGE(loaded.has_value(), error);
        PW::GameContent copy = WithoutSurfaces(*ShippedContent());
        copy.characters = std::move(loaded->characters);
        copy.characterDigest = loaded->characterDigest;
        copy.effects = std::move(loaded->effects);
        copy.brains = std::move(loaded->brains);
        copy.monsterSpawns = std::move(loaded->monsterSpawns);
        return copy;
    }();
    return content;
}
// more: other objects of the scene.
std::shared_ptr<PW::GameContent> With(const std::string& attack, const std::string& more = "") {
    return Furnished(Throwers(), Point(701, attack, kHome, 0.0F) + more);
}

struct Thrown final {
    K::EntityId id = 0;
    PW::Flight flight;
};

struct BoltMatch : OneMonster<MindMatch> {
    explicit BoltMatch(std::shared_ptr<const PW::GameContent> content, std::vector<Math::Aabb> boxes = {}) : OneMonster(std::move(content), std::move(boxes)) {}
    explicit BoltMatch(const std::string& attack, std::vector<Math::Aabb> boxes = {}) : BoltMatch(With(attack), std::move(boxes)) {}

    const PW::MonsterAct& Act() { return *World().Get<PW::MonsterAct>(monster); }
    std::uint64_t Now() { return TickOf(World()); }
    // It begins its attack.
    void Begin() {
        const std::uint64_t before = Act().since;
        REQUIRE(Until([&] { return Act().since != before; }, 3.0));
    }
    sim::AttackSteps Steps() { return sim::StepsOf(Kind().attacks.at(Act().attack), static_cast<std::uint64_t>(kStep)); }
    std::uint64_t Strikes() { return Act().since + Steps().strike; }
    std::uint64_t Locks() { return Strikes() - Ticks(Kind().attacks.at(Act().attack).bolt->lockSeconds); }
    // To the step its way is chosen in, and what is there then.
    Thrown Lock() {
        RunTo(Locks());
        const std::vector<K::EntityId> flights = World().Keys<PW::Flight>();
        REQUIRE_MESSAGE(flights.size() == 1U, "[pbolt-aim] there from the step its way is chosen in");
        return {flights.front(), *World().Get<PW::Flight>(flights.front())};
    }
    PW::FlightEnd End(const Thrown& thrown) {
        REQUIRE(Until([&] { return World().Get<PW::FlightEnd>(thrown.id) != nullptr; }, 3.0));
        return *World().Get<PW::FlightEnd>(thrown.id);
    }
    std::uint32_t Lost(const K::EntityId player) { return World().Resource<PW::GameRules>()->characters.Player().stats.maximumHp - Combat(player).hp; }
    const std::vector<PW::BodyEffect>& On(const K::EntityId player) { return World().Get<PW::BodyEffects>(player)->list; }
    // Dead in this step, by nobody's hand.
    void Slay(const std::uint64_t tick) { *World().GetMut<PW::MonsterHealth>(monster) = {.hp = 0, .deathTick = tick, .killer = 0}; }
};

PW::PlayerInput Walk(const float yaw) { return PW::PlayerInput{.forward = 1.0F, .yaw = yaw, .present = 1}; }
PW::PlayerInput Crouch() {
    PW::PlayerInput input{.present = 1};
    input.Hold(PW::kHoldCrouch, true);
    return input;
}
constexpr float kRight = 0.5F * kHalfTurn;
// Which way a ball goes over the ground.
float WayOf(const PW::Flight& flight) { return std::atan2(flight.velocity.x, flight.velocity.z); }
float Between(const float a, const float b) { return std::abs(Math::WrapRadians(a - b)) / kDegree; }
// Out of its way, and out of its sight.
constexpr Math::Vec3 kAside{18.0F, 0.0F, 3.0F};
const Math::Vec3 kFive = Around(5.0F, 0.0F);
} // namespace

TEST_CASE("world: bolts: it turns with whom it throws at until the way is chosen, no faster than it turns, then to where the ball goes") {
    BoltMatch match("hex");
    const K::EntityId prey = match.AddPlayer(kFive);
    match.Begin();
    match.Steer(prey, Walk(kRight));
    float yaw = match.Stood(match.monster).yaw;
    const auto turns = [&](const std::uint64_t to) {
        while (match.Now() < to) {
            match.Run(1);
            const float now = match.Stood(match.monster).yaw;
            CHECK_MESSAGE(Between(now, yaw) <= 240.0F / 64.0F + 0.01F, "[pbolt-aim] " << Between(now, yaw) << " degrees in a step");
            yaw = now;
        }
    };
    turns(match.Locks() - 1);
    CHECK_MESSAGE(match.World().Keys<PW::Flight>().empty(), "[pbolt-aim] not chosen yet");
    const float his = *sim::YawTo(match.Feet(), match.Body(prey).feet);
    REQUIRE_MESSAGE(his > 15.0F * kDegree, "the premise: he has gone aside meanwhile");
    CHECK_MESSAGE(Between(yaw, his) < 2.0F, "[pbolt-aim] with him: " << Between(yaw, his));
    turns(match.Locks());
    const Thrown thrown = match.Lock();
    CHECK_MESSAGE(thrown.flight.leaves == match.Strikes(), "[pbolt-aim]");
    // He turns back at once: neither follows him.
    match.Steer(prey, Walk(-kRight));
    turns(match.Strikes());
    CHECK_MESSAGE(Between(yaw, WayOf(thrown.flight)) < 5.0F, "[pbolt-faces] " << Between(yaw, WayOf(thrown.flight)));
    turns(match.Act().since + match.Steps().over - 1);
    CHECK_MESSAGE(Between(yaw, WayOf(thrown.flight)) < 5.0F, "[pbolt-faces] until it is over");
    const PW::Flight& after = *match.World().Get<PW::Flight>(thrown.id);
    CHECK_MESSAGE((after.leaves == thrown.flight.leaves && WayOf(after) == WayOf(thrown.flight)), "[pbolt-locked]");
    CHECK_MESSAGE(match.World().Keys<PW::Flight>().size() == 1U, "[pbolt-locked] one ball");
}

TEST_CASE("world: bolts: one who stands or goes on as he did is met; one who turns back once it is thrown is not") {
    const auto meets = [](const Math::Vec3& from, const auto& moves) {
        BoltMatch match("hex");
        const K::EntityId prey = match.AddPlayer(from);
        match.Begin();
        std::optional<Thrown> thrown;
        for (std::uint64_t step = 0; step < Ticks(3.0); ++step) {
            moves(match, prey);
            match.Run(1);
            if (!thrown && match.Now() == match.Locks()) thrown = match.Lock();
            if (thrown && match.World().Get<PW::FlightEnd>(thrown->id) != nullptr) break;
        }
        REQUIRE(thrown.has_value());
        const bool met = match.End(*thrown).why == PW::FlightStop::Player;
        CHECK(met == (match.Lost(prey) == kDamage));
        return met;
    };
    const auto stands = [](BoltMatch&, K::EntityId) {};
    const auto across = [](BoltMatch& match, const K::EntityId prey) { match.Steer(prey, Walk(kRight)); };
    const auto back = [](BoltMatch& match, const K::EntityId prey) {
        match.Steer(prey, Walk(match.Now() < match.Strikes() + Ticks(0.3) ? kRight : -kRight));
    };
    // At it, until it is just before it.
    const auto charges = [](BoltMatch& match, const K::EntityId prey) {
        if (OverGround(match.Feet(), match.Body(prey).feet) > 0.85F) return match.Steer(prey, Walk(kHalfTurn));
        match.Release(prey);
    };
    CHECK_MESSAGE(meets(kFive, stands), "[pbolt-dodge] 5 m, standing");
    CHECK_MESSAGE(meets(kFive, across), "[pbolt-dodge] 5 m, running across all along");
    CHECK_MESSAGE(!meets(kFive, back), "[pbolt-dodge] 5 m, back 0.3 s after it left");
    CHECK_MESSAGE(meets(Around(0.75F, 0.0F), stands), "[pbolt-dodge] close to, standing");
    CHECK_MESSAGE(meets(Around(0.75F + 2.5F, 0.0F), charges), "[pbolt-dodge] at it from 2.5 m, and stopping before it");
}

TEST_CASE("world: bolts: a jump is not led, and neither is a place somebody was put at in a step") {
    for (const std::uint64_t later : {0U, 8U, 16U, 24U}) {
        CAPTURE(later);
        BoltMatch match("hex");
        const K::EntityId prey = match.AddPlayer(kFive);
        match.Begin();
        match.RunTo(match.Act().since + later);
        // Jumping on and on: it is chosen at another height of the jump, and another way up or down, each time.
        PW::PlayerInput jump{.present = 1};
        jump.Press(PW::kPressJump, true);
        match.Steer(prey, jump);
        const Thrown thrown = match.Lock();
        CHECK_MESSAGE(match.End(thrown).why == PW::FlightStop::Player, "[pbolt-jump]");
    }
    BoltMatch match("slack");
    const K::EntityId prey = match.AddPlayer(kFive);
    match.Begin();
    match.RunTo(match.Locks() - 1);
    match.Put(prey, kFive + Math::Vec3{1.0F, 0.0F, 0.0F});
    const Thrown thrown = match.Lock();
    CHECK_MESSAGE(Between(WayOf(thrown.flight), *sim::YawTo(match.Feet(), match.Body(prey).feet)) < 0.1F, "[pbolt-teleport]");
    CHECK_MESSAGE(match.End(thrown).why == PW::FlightStop::Player, "[pbolt-teleport]");
}

// At 4.5 x 0.42 m/s he is behind the pillar in the steps 18 to 31 after it begins, and comes out in the 32nd, in which its way
// is chosen: 0.443 m from where he was last seen, 0.0295 from where he was the step before.
TEST_CASE("world: bolts: one who comes out from behind a pillar as its way is chosen is led as he walks, not as far as he was hidden") {
    constexpr float kStride = 4.5F * 0.42F / 64.0F, kOut = 6.0F;
    BoltMatch match("hex", {{{5.5F, 0.0F, 8.0F}, {5.8F, 3.0F, 8.2F}}});
    const K::EntityId prey = match.AddPlayer({kOut + 0.5F * kStride - 32.0F * kStride, 0.0F, 9.0F});
    match.Steer(prey, Crouch());
    match.Begin();
    PW::PlayerInput walk = Walk(kRight);
    walk.Hold(PW::kHoldCrouch, true);
    match.Steer(prey, walk);
    match.RunTo(match.Locks() - 1);
    REQUIRE_MESSAGE(match.Body(prey).feet.x < kOut, "the premise: behind it still");
    const Thrown thrown = match.Lock();
    REQUIRE_MESSAGE(match.Body(prey).feet.x > kOut, "the premise: out");
    CHECK_MESSAGE(WayOf(thrown.flight) > *sim::YawTo(match.Feet(), match.Body(prey).feet) + 5.0F * kDegree, "[pbolt-comes-out] before him");
    CHECK_MESSAGE(match.End(thrown).why == PW::FlightStop::Player, "[pbolt-comes-out]");
}

TEST_CASE("world: bolts: over a low wall it throws at the head, which a crouch saves; at one hidden wholly it throws nothing") {
    const auto wall = [](const float top) { return std::vector<Math::Aabb>{{{3.0F, 0.0F, 8.0F}, {7.0F, top, 8.2F}}}; };
    {
        BoltMatch match("hex", wall(1.2F));
        const K::EntityId prey = match.AddPlayer(kFive);
        match.Begin();
        CHECK_MESSAGE(match.End(match.Lock()).why == PW::FlightStop::Player, "[pbolt-head]");
        CHECK_MESSAGE(match.Lost(prey) == kDamage, "[pbolt-head]");
    }
    {
        BoltMatch match("hex", wall(1.2F));
        const K::EntityId prey = match.AddPlayer(kFive);
        match.Begin();
        const Thrown thrown = match.Lock();
        match.RunTo(match.Strikes());
        match.Steer(prey, Crouch());
        const PW::FlightEnd end = match.End(thrown);
        CHECK_MESSAGE(end.why == PW::FlightStop::Spent, "[pbolt-crouch] over him");
        CHECK_MESSAGE(Math::Distance(thrown.flight.from, end.at) == doctest::Approx(12.0F).epsilon(0.001), "[pbolt-crouch] as far as it flies");
        CHECK_MESSAGE(match.Lost(prey) == 0U, "[pbolt-crouch]");
    }
    BoltMatch match("hex", wall(2.5F));
    match.AddPlayer(kFive);
    match.Run(static_cast<int>(Ticks(3.0)));
    CHECK_MESSAGE(match.Act().since == 0U, "[pbolt-hidden]");
}

TEST_CASE("world: bolts: one who walks crouched behind a wall that hides a still one's eyes is aimed at by the eyes it sees him by") {
    BoltMatch match("hex", {{{2.0F, 0.0F, 8.0F}, {8.0F, 1.04F, 8.2F}}});
    const K::EntityId prey = match.AddPlayer({3.5F, 0.0F, 9.0F});
    match.Steer(prey, Crouch());
    match.Run(static_cast<int>(Ticks(3.0)));
    REQUIRE_MESSAGE(match.Act().since == 0U, "the premise: still, he is hidden");
    PW::PlayerInput walk = Walk(kRight);
    walk.Hold(PW::kHoldCrouch, true);
    match.Steer(prey, walk);
    match.Begin();
    match.RunTo(match.Locks() - 1);
    const PW::BoltAim& aim = *match.World().Get<PW::BoltAim>(match.monster);
    const Math::Vec3 eyes = PW::EyeOf(match.World().Resource<PW::GameRules>()->characters.Player().bodySize, match.Body(prey));
    CHECK_MESSAGE(Math::Distance(aim.place, eyes) < 1e-4F, "[pbolt-crouch-walks]");
    CHECK_MESSAGE(Math::Length(aim.velocity) > 1.0F, "[pbolt-crouch-walks] in view, he is led");
}

TEST_CASE("world: bolts: one who hides is thrown at where he was last seen, whoever else is there; one who dies, at another") {
    // Another comes out as he hides, or dies. The ball's way, and what the other lost.
    const auto thrown = [](const bool dies) {
        BoltMatch match("hex", {{{6.0F, 0.0F, 8.0F}, {8.0F, 3.0F, 8.2F}}});
        const K::EntityId prey = match.AddPlayer(Around(4.0F, 0.0F)), other = match.AddPlayer(kAside);
        match.Begin();
        match.Run(5);
        match.Put(other, {3.0F, 0.0F, 7.0F});
        if (dies) {
            match.Kill(prey);
        } else {
            match.Put(prey, {7.0F, 0.0F, 8.6F});
        }
        const Thrown ball = match.Lock();
        CHECK_MESSAGE(match.Mind(match.monster).target == other, "the premise: its brain is after the other by then");
        match.End(ball);
        CHECK_MESSAGE((dies || match.Lost(prey) == 0U), "[pbolt-hides]");
        return std::pair{WayOf(ball.flight), match.Lost(other)};
    };
    const auto [hid, spared] = thrown(false);
    CHECK_MESSAGE(Between(hid, 0.0F) < 0.1F, "[pbolt-hides] " << hid / kDegree);
    CHECK_MESSAGE(spared == 0U, "[pbolt-hides] not at the other");
    const auto [died, struck] = thrown(true);
    CHECK_MESSAGE(Between(died, *sim::YawTo(kHome, {3.0F, 0.0F, 7.0F})) < 0.1F, "[pbolt-dies] " << died / kDegree);
    CHECK_MESSAGE(struck == kDamage, "[pbolt-dies]");
}

// As its brain has them in view: one it turned away from within its two seconds too, and one it is not certain of not.
TEST_CASE("world: bolts: when he it aims at dies it is at another it knows of, be they behind it, not at one it has only just in view") {
    for (const bool known : {true, false}) {
        CAPTURE(known);
        BoltMatch match("slow");
        const Math::Vec3 behind = Around(3.0F, 180.0F), aside = Around(4.0F, 40.0F);
        const K::EntityId prey = match.AddPlayer(Around(3.5F, 0.0F)), other = match.AddPlayer(known ? aside : behind);
        match.Begin();
        REQUIRE_MESSAGE(match.Mind(match.monster).target == prey, "the premise");
        match.Run(5);
        match.Put(other, known ? behind : aside);
        match.Kill(prey);
        const Thrown ball = match.Lock();
        CHECK_MESSAGE(Between(WayOf(ball.flight), known ? kHalfTurn : 0.0F) < 0.1F, "[pbolt-known] " << WayOf(ball.flight) / kDegree);
        match.End(ball);
        CHECK_MESSAGE(match.Lost(other) == (known ? kDamage : 0U), "[pbolt-known]");
    }
}

TEST_CASE("world: bolts: where nobody is left it throws at where he who died was last seen") {
    BoltMatch match("hex");
    const Math::Vec3 seen = Around(4.0F, 20.0F);
    const K::EntityId prey = match.AddPlayer(seen);
    match.Begin();
    match.Run(5);
    match.Kill(prey);
    match.RunTo(match.Locks());
    REQUIRE_MESSAGE(match.World().Keys<PW::Flight>().size() == 1U, "[pbolt-nobody]");
    const Thrown thrown = match.Lock();
    CHECK_MESSAGE(Between(WayOf(thrown.flight), 20.0F * kDegree) < 0.1F, "[pbolt-nobody] " << WayOf(thrown.flight) / kDegree);
    CHECK_MESSAGE(match.End(thrown).why == PW::FlightStop::Spent, "[pbolt-nobody]");
}

// 10 m at 10 m/s: 64 whole steps. Rounded, some of these ways are a hair over 10 m then, and others not yet.
TEST_CASE("world: bolts: one that flies a whole number of steps ends at its full length, whichever way it goes") {
    BoltMatch match("hex");
    const K::EntityId alive = match.AddPlayer(kAside);
    const PW::GameRules& rules = *match.World().Resource<PW::GameRules>();
    const auto found = std::ranges::find_if(rules.flights, [&](const PW::FlightKind& one) { return rules.characters.Of(one.character).attacks[one.attack].name == "short"; });
    REQUIRE(found != rules.flights.end());
    const auto kind = static_cast<std::uint16_t>(found - rules.flights.begin());
    std::vector<Thrown> thrown;
    for (const float z : {16.0F, -2.0F}) {
        for (int x = -24; x <= 24; ++x) {
            const PW::Flight flight{.kind = kind,
                                    .by = match.monster,
                                    .leaves = match.Now(),
                                    .from = {5.3F, 5.1F, 4.7F},
                                    .velocity = Math::Normalize(Math::Vec3{static_cast<float>(x), 3.0F, z}) * 10.0F};
            thrown.push_back({8'000'001 + thrown.size(), flight});
            match.World().Insert(thrown.back().id, flight);
        }
    }
    match.Run(66);
    REQUIRE(match.Combat(alive).life == sim::LifeState::Alive);
    for (const Thrown& one : thrown) {
        CAPTURE(one.id);
        const PW::FlightEnd* end = match.World().Get<PW::FlightEnd>(one.id);
        REQUIRE_MESSAGE(end != nullptr, "[pbolt-length]");
        CHECK_MESSAGE(end->why == PW::FlightStop::Spent, "[pbolt-length]");
        CHECK_MESSAGE(Math::Distance(one.flight.from, end->at) == doctest::Approx(10.0F).epsilon(0.0001), "[pbolt-length]");
    }
}

// The dart goes 0.622 m a step here, and is 0.1 m thick: from 7.11 in its 5th step to 7.73 in its 6th.
TEST_CASE("world: bolts: a wall thinner than a step, the floor and a doorway stop it where it meets them") {
    {
        BoltMatch match("dart", {{{3.0F, 0.0F, 7.39F}, {7.0F, 3.0F, 7.44F}}});
        const K::EntityId prey = match.AddPlayer(Around(2.5F, 0.0F));
        match.Begin();
        const Thrown thrown = match.Lock();
        match.Put(prey, Around(4.0F, 0.0F));
        const PW::FlightEnd end = match.End(thrown);
        CHECK_MESSAGE(end.why == PW::FlightStop::Wall, "[pbolt-thin]");
        CHECK_MESSAGE(end.tick == match.Strikes() + 6, "[pbolt-thin]");
        CHECK_MESSAGE(end.at.z == doctest::Approx(7.34F).epsilon(0.002), "[pbolt-thin] " << end.at.z);
        match.Run(static_cast<int>(Ticks(0.5)));
        CHECK_MESSAGE(match.Lost(prey) == 0U, "[pbolt-thin]");
    }
    {
        BoltMatch match("hex");
        const K::EntityId prey = match.AddPlayer(Around(3.0F, 0.0F));
        match.Steer(prey, Crouch());
        match.Begin();
        const Thrown thrown = match.Lock();
        match.Put(prey, kAside);
        const PW::FlightEnd end = match.End(thrown);
        CHECK_MESSAGE(end.why == PW::FlightStop::Wall, "[pbolt-floor]");
        CHECK_MESSAGE(end.at.y == doctest::Approx(0.2F).epsilon(0.01), "[pbolt-floor] its middle a radius over it: " << end.at.y);
    }
    auto content = std::make_shared<PW::GameContent>(Throwers());
    std::string error;
    // The doorway faces the monster, at z = 9; behind it the shell goes on to 10.6.
    auto scene = LinkedScene(*content, Point(701, "hex", kHome, 0.0F) + ", " + ShellAndRoom({.at = Around(5.0F, 0.0F), .yaw = kHalfTurn}), 0, error);
    REQUIRE_MESSAGE(scene.has_value(), error);
    content->scenes.front() = std::move(*scene);
    BoltMatch match(content);
    const K::EntityId prey = match.AddPlayer(Around(3.5F, 0.0F));
    match.Begin();
    const Thrown thrown = match.Lock();
    match.Put(prey, kAside);
    const PW::FlightEnd end = match.End(thrown);
    CHECK_MESSAGE(end.why == PW::FlightStop::Wall, "[pbolt-doorway]");
    CHECK_MESSAGE(end.at.z == doctest::Approx(9.0F).epsilon(0.002), "[pbolt-doorway] " << end.at.z);
}

TEST_CASE("world: bolts: who stands right behind a thin shut door is not struck, wherever in a step the door is") {
    for (const float at : {7.5F, 7.625F, 7.75F, 7.875F, 8.0F}) {
        CAPTURE(at);
        BoltMatch match(With("dart", R"(, {"id": 1, "set": "doors", "data": {"hinge": )" + At({4.5F, 0.0F, at}) +
                                         R"(, "yaw": 0, "width": 1, "height": 2.1, "thickness": 0.1, "swing": 1.5707963, "open": false, "color": [1, 1, 1]}})"));
        const K::EntityId prey = match.AddPlayer(Around(2.5F, 0.0F));
        match.Begin();
        const Thrown thrown = match.Lock();
        // A hand's breadth behind it: the ball is at both in one step.
        match.Put(prey, {5.0F, 0.0F, at + 0.05F + 0.26F});
        const PW::FlightEnd end = match.End(thrown);
        CHECK_MESSAGE(end.why == PW::FlightStop::Wall, "[pbolt-door]");
        CHECK_MESSAGE(end.at.z == doctest::Approx(at - 0.1F).epsilon(0.002), "[pbolt-door] " << end.at.z);
        CHECK_MESSAGE(match.Lost(prey) == 0U, "[pbolt-door]");
    }
}

TEST_CASE("world: bolts: of two in its way in one step it strikes the one it meets first, and nobody after him") {
    BoltMatch match("dart");
    // The farther one has the lower id.
    const K::EntityId farther = match.AddPlayer(Around(3.97F, 0.0F)), nearer = match.AddPlayer(Around(3.47F, 0.0F));
    REQUIRE(farther < nearer);
    match.Begin();
    const PW::FlightEnd end = match.End(match.Lock());
    REQUIRE_MESSAGE(end.tick == match.Strikes() + 6, "the premise: in the step it would meet both");
    match.Run(static_cast<int>(Ticks(0.5)));
    CHECK_MESSAGE(match.Lost(nearer) == kDamage, "[pbolt-first]");
    CHECK_MESSAGE(match.Lost(farther) == 0U, "[pbolt-first]");
}

// (Once the curse is in: one struck by two in a row, of 10 and then of 12.)
TEST_CASE("world: bolts: it strikes once, its damage before its effects, past other monsters, and the hit is its thrower's") {
    {
        BoltMatch match(With("hex", ", " + Point(702, "idle", Around(2.0F, 0.0F), 0.0F)));
        const K::EntityId prey = match.AddPlayer(kFive), behind = match.AddPlayer(Around(6.0F, 0.0F));
        match.Begin();
        const PW::FlightEnd end = match.End(match.Lock());
        CHECK_MESSAGE(end.why == PW::FlightStop::Player, "[pbolt-hit]");
        CHECK_MESSAGE(match.On(prey) == (std::vector<PW::BodyEffect>{{0, end.tick, 0}}), "[pbolt-hit] what it gives");
        REQUIRE(match.World().Get<PW::HitLog>(prey)->Last() != nullptr);
        CHECK_MESSAGE(match.World().Get<PW::HitLog>(prey)->Last()->attacker == match.monster, "[pbolt-hit]");
        match.Run(static_cast<int>(Ticks(0.5)));
        CHECK_MESSAGE(match.Lost(prey) == kDamage, "[pbolt-hit] once");
        CHECK_MESSAGE(match.Lost(behind) == 0U, "[pbolt-hit] nobody behind him");
        const K::EntityId between = match.Out(702);
        CHECK_MESSAGE(match.Health(between).hp == match.Kind().stats.maximumHp, "[pbolt-monsters]");
    }
    {
        BoltMatch match("hex");
        const K::EntityId prey = match.AddPlayer(kFive);
        match.Begin();
        const Thrown thrown = match.Lock();
        match.World().GetMut<PW::PlayerCombat>(prey)->hp = kDamage;
        match.End(thrown);
        REQUIRE(match.Combat(prey).life == sim::LifeState::Dead);
        CHECK_MESSAGE(match.On(prey).empty(), "[pbolt-killed] the dead get nothing");
    }
    const auto content = With("hex");
    for (auto& stage : content->rules.stages) stage.layer.tables.harm.playersTakeDamage = false;
    BoltMatch match(content);
    const K::EntityId prey = match.AddPlayer(kFive);
    match.Begin();
    CHECK_MESSAGE(match.End(match.Lock()).why == PW::FlightStop::Player, "[pbolt-harmless] it stops at him all the same");
    CHECK_MESSAGE(match.Lost(prey) == 0U, "[pbolt-harmless]");
    CHECK_MESSAGE(match.On(prey).empty(), "[pbolt-harmless]");
}

TEST_CASE("world: bolts: one whose thrower dies by the step it leaves in does not; one that has left is its thrower's all the same") {
    // (Before the step it leaves in, and in it.)
    for (const std::uint64_t before : {10U, 0U}) {
        CAPTURE(before);
        BoltMatch match("hex");
        const K::EntityId prey = match.AddPlayer(kFive);
        match.Begin();
        const Thrown thrown = match.Lock();
        const std::uint64_t death = match.Strikes() - before;
        match.RunTo(death - 1);
        match.Slay(death);
        match.Run(1);
        const PW::FlightEnd* end = match.World().Get<PW::FlightEnd>(thrown.id);
        REQUIRE_MESSAGE(end != nullptr, "[pbolt-not-left]");
        CHECK_MESSAGE((end->why == PW::FlightStop::NotLeft && end->tick == death), "[pbolt-not-left]");
        match.RunTo(death + Ticks(1.0) - 1);
        CHECK_MESSAGE(match.World().Alive(thrown.id), "[pbolt-gone] told for a second");
        match.Run(1);
        CHECK_MESSAGE(!match.World().Alive(thrown.id), "[pbolt-gone]");
        CHECK_MESSAGE(match.Lost(prey) == 0U, "[pbolt-not-left]");
    }
    BoltMatch match("hex");
    // (The ball is 0.65 s on its way to him: what is left of its thrower goes before that, after half a second.)
    const K::EntityId prey = match.AddPlayer(Around(7.0F, 0.0F));
    match.Begin();
    const Thrown thrown = match.Lock();
    match.RunTo(match.Strikes());
    match.Slay(match.Now());
    const PW::FlightEnd end = match.End(thrown);
    CHECK_MESSAGE(!match.World().Alive(match.monster), "the premise: nothing is left of it");
    CHECK_MESSAGE(end.why == PW::FlightStop::Player, "[pbolt-thrower-dies]");
    CHECK_MESSAGE(match.Lost(prey) == kDamage, "[pbolt-thrower-dies]");
    CHECK_MESSAGE(match.World().Get<PW::HitLog>(prey)->Last()->attacker == match.monster, "[pbolt-thrower-dies]");
}

TEST_CASE("world: bolts: under the arena, and once the match is played no more, it is over and goes") {
    for (const bool falls : {true, false}) {
        CAPTURE(falls);
        BoltMatch match("hex");
        match.AddPlayer(kFive);
        match.Begin();
        const Thrown thrown = match.Lock();
        match.RunTo(match.Strikes() + 1);
        if (falls) {
            // (On its way down from 1.15 m to 0.9.)
            match.World().ResourceMut<PW::GameRules>()->arena.killHeight = 1.0F;
        } else {
            // (For one who never comes: else it would begin again at once.)
            match.World().ResourceMut<PW::MatchStart>()->expect = {999};
            match.World().ResourceMut<PW::MatchInfo>()->phase = PW::MatchPhase::Waiting;
        }
        const PW::FlightEnd end = match.End(thrown);
        CHECK_MESSAGE(end.why == PW::FlightStop::Spent, "[pbolt-over]");
        CHECK_MESSAGE(Math::Distance(thrown.flight.from, end.at) < 4.0F, "[pbolt-over] on its way");
        match.RunTo(end.tick + Ticks(1.0));
        CHECK_MESSAGE(!match.World().Alive(thrown.id), "[pbolt-over]");
    }
}

TEST_CASE("world: bolts: aimed after it thinks and before its legs; what flies strikes after the blows, before all that goes by who died") {
    BoltMatch match("hex");
    const auto edges = match.World().Types().OrderGraph(O::DefaultSchedules::fixed);
    const auto declared = [&](const std::string& first, const std::string& second) {
        return std::any_of(edges.begin(), edges.end(), [&](const K::OrderEdge& edge) {
            return edge.first == first && edge.second == second && edge.source == K::OrderSource::Declared;
        });
    };
    CHECK_MESSAGE(declared("ThinkMonsters", "AimBolts"), "[pbolt-order]");
    CHECK_MESSAGE(declared("AimBolts", "RouteMonsters"), "[pbolt-order]");
    CHECK_MESSAGE(declared("AimBolts", "WalkMonsters"), "[pbolt-order]");
    CHECK_MESSAGE(declared("StrikePlayers", "FlyThings"), "[pbolt-order]");
    CHECK_MESSAGE(declared("FlyThings", "TallyRounds"), "[pbolt-order]");
    CHECK_MESSAGE(declared("FlyThings", "RespawnPlayers"), "[pbolt-order]");
    CHECK_MESSAGE(declared("FlyThings", "LeaveCorpses"), "[pbolt-order] and all of ItemMoveSet");
}

// A round trip of about 0.1 s.
TEST_CASE("world: bolts: both Clients are told of it before it leaves, and have it where the Match has it") {
    auto content = std::make_shared<PW::GameContent>(Throwers());
    std::string error;
    auto scene = Read(*content, Room(Point(701, "hex", kHome, 0.0F)), error);
    REQUIRE_MESSAGE(scene.has_value(), error);
    content->scenes.at(BareArena()) = std::move(*scene);
    Session session(2, 4, BareArena(), content, {}, 60, std::nullopt, content, Survival(), {}, LoadoutForUsers(), {}, {}, {.fixedDelaySteps = 3});
    session.Frames(150);
    K::World& match = session.Match();
    REQUIRE((PlayerOf(match, 1) != 0 && PlayerOf(match, 2) != 0));
    match.GetMut<PW::PlayerBody>(PlayerOf(match, 1))->feet = kFive;
    match.GetMut<PW::PlayerBody>(PlayerOf(match, 2))->feet = {18.0F, 0.0F, 18.0F};
    // One thrown from now on.
    const std::vector<K::EntityId> before = match.Keys<PW::Flight>();
    K::EntityId ball = 0;
    for (std::uint64_t step = 0; step < Ticks(5.0) && ball == 0; ++step) {
        session.Frame();
        for (const K::EntityId id : match.Keys<PW::Flight>()) {
            if (std::ranges::find(before, id) == before.end()) ball = id;
        }
    }
    REQUIRE(ball != 0);
    const PW::Flight flight = *match.Get<PW::Flight>(ball);
    std::array<bool, 2> early{};
    for (std::uint64_t step = 0; step < Ticks(3.0) && match.Get<PW::FlightEnd>(ball) == nullptr; ++step) {
        // (Each is ahead of the Match: its own step is what it has to be told before.)
        for (std::size_t i = 0; i < early.size(); ++i) {
            if (TickOf(session.Client(i)) < flight.leaves) early[i] = session.Client(i).Get<PW::Flight>(ball) != nullptr;
        }
        session.Frame();
    }
    REQUIRE(match.Get<PW::FlightEnd>(ball) != nullptr);
    const PW::FlightEnd end = *match.Get<PW::FlightEnd>(ball);
    session.Frames(10);
    const auto nanos = static_cast<std::uint64_t>(kStep);
    for (std::size_t i = 0; i < early.size(); ++i) {
        CHECK_MESSAGE(early[i], "[pbolt-net-early]");
        const PW::Flight* told = session.Client(i).Get<PW::Flight>(ball);
        REQUIRE(told != nullptr);
        // (The thrower's hex: after all four of its twin's, which has one too.)
        CHECK_MESSAGE((told->kind == 4U && told->kind == flight.kind && told->by == flight.by), "[pbolt-net-what] " << told->kind);
        for (std::uint64_t tick = flight.leaves; tick <= end.tick; ++tick) {
            CHECK_MESSAGE(Math::Distance(PW::FlightAt(*told, tick, nanos), PW::FlightAt(flight, tick, nanos)) == 0.0F, "[pbolt-net-place]");
        }
        const PW::FlightEnd* stopped = session.Client(i).Get<PW::FlightEnd>(ball);
        REQUIRE_MESSAGE(stopped != nullptr, "[pbolt-net-end]");
        CHECK_MESSAGE((stopped->tick == end.tick && stopped->why == end.why && Math::Distance(stopped->at, end.at) == 0.0F), "[pbolt-net-end]");
    }
}
