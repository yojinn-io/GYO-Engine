// A monster's blows (world/MonsterStrike.hpp; monster-brain declaration 10.1: B12 to B16, B18), from outside: when a
// player it reaches loses HP, and what follows. The kinds are the tests' own; the stalker is the shipped one.
#include <doctest/doctest.h>

#include "MonsterTestSupport.hpp"
#include "WorldTestSupport.hpp"

#include "object_fps_pvp/world/MonsterStrike.hpp"
#include "object_fps_pvp/world/RoundReport.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace {
using namespace object_fps_pvp::test;
namespace sim = object_fps_pvp::sim;

const std::string kHits = HitboxHead() + R"("shapes": [{"part": "body", "kind": "box", "offset": [0, 0.75, 0], "half": [0.4, 0.75, 0.4]}]})";
std::string Attack(const std::string& name, const std::string& damage, const std::string& arc, const std::string& times) {
    return R"({"name": ")" + name + R"(", "damage": )" + damage + R"(, "reach_metres": 1, "arc_degrees": )" + arc + ", " + times + "}";
}
// (Its crouched height is never its own: a monster does not crouch.)
std::string KindText(const std::string& attacks) {
    return CharacterHead() + R"("body": {"height": 1.5, "radius": 0.5, "eye_height": 1.1, "crouch_height": 1.2, "crouch_eye_height": 1.0},
        "movement": {"mode": "walk", "movement_speed": 2.5, "step_height": 0.5, "turn_degrees_per_second": 240}, "attacks": [)" +
           attacks + R"(], "health": {"maximum_hp": 100, "parts": [{"name": "body", "permille": 1000, "color": [1, 1, 1]}]},
        "remains_seconds": 0.5, "moods": [{"name": "calm"}, {"name": "wary"}, {"name": "search"}, {"name": "hunt"}]})";
}
constexpr double kWindup = 0.8, kRecovery = 0.6, kCooldown = 2.0;
constexpr std::uint32_t kDamage = 25'000;

// Stands, and strikes whoever is near enough; it sees all round, but its attack goes only where it is turned.
const std::string kPost = R"({"version": 4, "id": "post", "think_seconds": 0.1, "sight": {"zones": [{"degrees": 360, "from_metres": 0, "to_metres": 8}]}, "hearing": 1, "states": [
    {"name": "guard", "choices": [
        {"name": "strike", "score": 1, "when": [{"is": "target_within", "metres": 1.5}, {"is": "attack_ready", "attack": "slam"}],
         "do": {"action": "attack", "attack": "slam"}},
        {"name": "wait", "score": 0, "do": {"action": "stand"}}]}]})";
// Strikes on without asking whether it may.
const std::string kEager = R"({"version": 4, "id": "eager", "think_seconds": 0.1, "sight": {"zones": [{"degrees": 360, "from_metres": 0, "to_metres": 8}]}, "hearing": 0, "states": [
    {"name": "strike", "do": {"action": "attack", "attack": "slam"}}]})";
// Of two attacks it takes the quick one before it, and the wide one when what it sees is not there.
const std::string kTwofold = R"({"version": 4, "id": "twofold", "think_seconds": 0.1, "sight": {"zones": [{"degrees": 360, "from_metres": 0, "to_metres": 8}]}, "hearing": 0, "states": [
    {"name": "guard", "choices": [
        {"name": "jab", "score": 2, "when": [{"is": "attack_ready", "attack": "jab"}], "do": {"action": "attack", "attack": "jab"}},
        {"name": "sweep", "score": 1, "when": [{"is": "attack_ready", "attack": "sweep"}], "do": {"action": "attack", "attack": "sweep"}},
        {"name": "wait", "score": 0, "do": {"action": "stand"}}]}]})";

// How many items it holds itself.
std::size_t HeldCount(K::World& world, const K::EntityId holder) {
    const PW::HeldItems* held = world.Get<PW::HeldItems>(holder);
    return held == nullptr ? 0U : static_cast<std::size_t>(std::distance(held->begin(), held->end()));
}

const PW::GameContent& Strikers() {
    static const PW::GameContent content = [] {
        const ContentFolder folder;
        folder.Kind("slammer", KindText(Attack("slam", "25", "60", R"("windup_seconds": 0.8, "recovery_seconds": 0.6, "cooldown_seconds": 2)")), kHits);
        folder.Kind("boxer",
                    KindText(Attack("sweep", "40", "360", R"("windup_seconds": 1, "recovery_seconds": 0.5, "cooldown_seconds": 4)") + ", " +
                             Attack("jab", "5", "40", R"("windup_seconds": 0.2, "recovery_seconds": 0.1, "cooldown_seconds": 0.5)")),
                    kHits);
        folder.Characters({"player", "slammer", "boxer"});
        folder.Write("brains/post.json", kPost);
        folder.Write("brains/eager.json", kEager);
        folder.Write("brains/twofold.json", kTwofold);
        folder.Write("brains/brains.json", R"({"version": 1, "brains": ["stalker.json", "post.json", "eager.json", "twofold.json"]})");
        const auto spawn = [&](const std::string& id, const std::string& character) {
            folder.Write("spawns/" + id + ".json", R"({"version": 3, "id": ")" + id + R"(", "character": ")" + character + R"(", "brain": ")" + id + "\"}");
        };
        for (const char* id : {"stalker", "post", "eager"}) spawn(id, "slammer");
        spawn("twofold", "boxer");
        folder.Write("spawns/spawns.json", R"({"version": 1, "spawns": ["stalker.json", "post.json", "eager.json", "twofold.json"]})");
        folder.BareArena();
        std::string error;
        auto loaded = PW::LoadGameContent(folder.root.string(), error);
        REQUIRE_MESSAGE(loaded.has_value(), error);
        PW::GameContent copy = WithoutSurfaces(*ShippedContent());
        copy.characters = std::move(loaded->characters);
        copy.characterDigest = loaded->characterDigest;
        copy.brains = std::move(loaded->brains);
        copy.monsterSpawns = std::move(loaded->monsterSpawns);
        return copy;
    }();
    return content;
}
std::shared_ptr<PW::GameContent> With(const std::string& spawn, const std::string& more = "") {
    return Furnished(Strikers(), Point(701, spawn, kHome, 0.0F, more));
}
// Before the monster at home (at 0 degrees), so far from its surface to a player's.
Math::Vec3 Before(const float gap, const float degrees = 0.0F) { return Around(gap + 0.75F, degrees); }

struct StrikeMatch : MindMatch {
    K::EntityId monster = 0;
    explicit StrikeMatch(std::shared_ptr<const PW::GameContent> content, std::vector<Math::Aabb> boxes = {}, const Math::Vec3& from = kAway)
        : MindMatch(std::move(content), std::move(boxes), from) {
        monster = Out();
    }
    const PW::MonsterAct& Act() { return *World().Get<PW::MonsterAct>(monster); }
    std::uint32_t Lost(const K::EntityId player) { return World().Resource<PW::GameRules>()->characters.Player().stats.maximumHp - Combat(player).hp; }
    // Runs until it begins another attack (0: not within the seconds); gives the step it began in.
    std::uint64_t Begins(const double within = 4.0) {
        const std::uint64_t before = Act().since;
        for (std::uint64_t step = 0; step < Ticks(within); ++step) {
            Run(1);
            if (Act().since != before) return Act().since;
        }
        return 0;
    }
    // The player stands before it until it begins, and in the middle of its windup is where it says; what the blow takes.
    std::uint32_t LostTo(const Math::Vec3& then, const Math::Vec3& first = Before(0.4F)) {
        Put(shooter, first);
        const std::uint64_t since = Begins();
        REQUIRE(since != 0U);
        RunTo(since + Ticks(kWindup) / 2);
        Put(shooter, then);
        RunTo(since + Ticks(kWindup) + 4);
        return Lost(shooter);
    }
};
std::uint32_t Struck(const Math::Vec3& then, std::vector<Math::Aabb> boxes = {}, const Math::Vec3& first = Before(0.4F)) {
    StrikeMatch match(With("post"), std::move(boxes));
    return match.LostTo(then, first);
}
} // namespace

TEST_CASE("world: strikes: a blow lands so long after it began, on the player's record, and not before") {
    StrikeMatch match(With("post"));
    match.Put(match.shooter, Before(0.4F));
    const std::uint64_t since = match.Begins();
    REQUIRE_MESSAGE(since != 0U, "[ms-begin]");
    match.RunTo(since + Ticks(kWindup) - 1);
    CHECK_MESSAGE(match.Lost(match.shooter) == 0U, "[ms-windup] told, not dealt");
    match.Run(3);
    CHECK_MESSAGE(match.Lost(match.shooter) == kDamage, "[ms-strike]");
    CHECK_MESSAGE(match.Combat(match.shooter).hurtTick == since + Ticks(kWindup), "[pvp-hurt-monster] struck, as by a shot");
    const PW::HitLog& hits = *match.World().Get<PW::HitLog>(match.shooter);
    REQUIRE(hits.Last() != nullptr);
    CHECK_MESSAGE(*hits.Last() == (PW::Hit{since + Ticks(kWindup), match.monster, sim::HitPart{1}}), "[ms-strike] the step, by whom, the first part");
    match.RunTo(since + Ticks(kCooldown) - 1);
    CHECK_MESSAGE(match.Lost(match.shooter) == kDamage, "[ms-strike] once");
}

TEST_CASE("world: strikes: who steps back or aside in the windup is not struck; who is still within its reach and arc is") {
    CHECK_MESSAGE(Struck(Before(0.95F)) == kDamage, "[ms-step-back]");
    CHECK_MESSAGE(Struck(Before(1.05F)) == 0U, "[ms-step-back]");
    CHECK_MESSAGE(Struck(Before(0.4F, 28.0F)) == kDamage, "[ms-step-aside]");
    CHECK_MESSAGE(Struck(Before(0.4F, 32.0F)) == 0U, "[ms-step-aside]");
    CHECK_MESSAGE(Struck(Before(0.4F, 180.0F)) == 0U, "[ms-step-aside] behind it");
}

TEST_CASE("world: strikes: a wall between takes the blow; one on a block higher than the monster is over it") {
    // Low enough to see over, not to strike through: its eyes at 1.1 m, the player's at 1.6, the middle of the player at 0.9.
    // It covers what is straight before the monster, not one who stands aside.
    const std::vector<Math::Aabb> low{{{3.0F, 0.0F, 4.65F}, {5.2F, 1.2F, 4.8F}}};
    const Math::Vec3 aside = Before(0.6F, 28.0F);
    CHECK_MESSAGE(Struck(Before(0.6F), low, aside) == 0U, "[ms-wall]");
    CHECK_MESSAGE(Struck(aside, low, aside) == kDamage, "[ms-wall] past its end");
    CHECK_MESSAGE(Struck(Before(0.6F), {}, aside) == kDamage, "[ms-wall] without it");
    {
        StrikeMatch match(With("post"), low);
        match.Put(match.shooter, Before(0.6F));
        CHECK_MESSAGE(match.Begins(3.0) == 0U, "[ms-wall-ready] nor does it begin at one it sees and would not strike");
        CHECK_MESSAGE(match.Mind(match.monster).seesTarget, "[ms-wall-ready]");
    }
    // Lower: from its eyes to the middle of a player who stands (0.9 m) it is over it, to one who crouches (0.6 m) it is not.
    const std::vector<Math::Aabb> curb{{{3.0F, 0.0F, 4.65F}, {5.2F, 0.9F, 4.8F}}};
    CHECK_MESSAGE(Struck(Before(0.6F), curb, aside) == kDamage, "[ms-curb]");
    {
        StrikeMatch match(With("post"), curb);
        PW::PlayerInput crouched{.present = 1};
        crouched.Hold(PW::kHoldCrouch, true);
        match.Steer(match.shooter, crouched);
        CHECK_MESSAGE(match.LostTo(Before(0.6F), aside) == 0U, "[ms-curb] crouched behind it");
        CHECK_MESSAGE(match.Body(match.shooter).crouched != 0, "[ms-curb]");
    }
    // A block lower than it: their heights meet.
    const std::vector<Math::Aabb> step{{{5.05F, 0.0F, 4.9F}, {7.0F, 1.3F, 7.0F}}};
    CHECK_MESSAGE(Struck({5.3F, 1.3F, 5.2F}, step, {4.6F, 0.0F, 5.15F}) == kDamage, "[ms-block-low]");
    // On the edge of a block two metres high, within its reach and before it.
    const std::vector<Math::Aabb> block{{{5.05F, 0.0F, 4.9F}, {7.0F, 2.0F, 7.0F}}};
    const Math::Vec3 beside{4.6F, 0.0F, 5.15F}, over{5.3F, 2.0F, 5.2F};
    CHECK_MESSAGE(Struck(over, block, beside) == 0U, "[ms-block]");
    CHECK_MESSAGE(Struck({5.3F, 0.0F, 5.2F}, {}, beside) == kDamage, "[ms-block] the same place on the ground");
    StrikeMatch match(With("post"), block);
    match.Put(match.shooter, over);
    CHECK_MESSAGE(match.Begins(3.0) == 0U, "[ms-block] nor does it begin");
}

TEST_CASE("world: strikes: everybody it reaches is struck, not only whom it is after; the dead are not") {
    StrikeMatch match(With("post"));
    const K::EntityId first = match.shooter, second = match.AddPlayer(Before(0.6F, 25.0F)), aside = match.AddPlayer(Before(0.6F, -60.0F)),
                      dead = match.AddPlayer(Before(0.6F, -25.0F));
    match.Kill(dead);
    match.Put(first, Before(0.3F));
    const std::uint64_t since = match.Begins();
    REQUIRE(since != 0U);
    CHECK(match.Mind(match.monster).target == first);
    match.RunTo(since + Ticks(kWindup) + 2);
    CHECK_MESSAGE(match.Lost(first) == kDamage, "[ms-all]");
    CHECK_MESSAGE(match.Lost(second) == kDamage, "[ms-all]");
    CHECK_MESSAGE(match.Lost(aside) == 0U, "[ms-all] out of its arc");
    CHECK_MESSAGE(match.Lost(dead) == 0U, "[ms-all] a dead one");
}

TEST_CASE("world: strikes: a monster shot dead in its windup strikes nobody, in the very step of the strike too") {
    for (const std::uint64_t before : {std::uint64_t{10}, std::uint64_t{1}}) {
        CAPTURE(before);
        StrikeMatch match(With("post"));
        const K::EntityId prey = match.shooter;
        match.Put(prey, Before(0.4F));
        const K::EntityId other = match.AddPlayer({9.0F, 0.0F, 4.0F});
        const std::uint64_t since = match.Begins();
        REQUIRE(since != 0U);
        match.World().GetMut<PW::MonsterHealth>(match.monster)->hp = 1;
        PW::PlayerInput look = LookFrom({9.0F, 1.6F, 4.0F}, {5.0F, 0.75F, 4.0F});
        match.Steer(other, look);
        // (The next step after RunTo is the one that fires.)
        match.RunTo(since + Ticks(kWindup) - before);
        look.Press(PW::kPressFire, true);
        match.Steer(other, look);
        match.Run(1);
        REQUIRE(!match.Health(match.monster).Alive());
        REQUIRE(match.Health(match.monster).deathTick == since + Ticks(kWindup) - before + 1);
        match.Run(20);
        CHECK_MESSAGE(match.Lost(prey) == 0U, "[ms-dead-first]");
    }
}

TEST_CASE("world: strikes: it does not begin again before its cooldown is over, though its brain would; meanwhile it stands, turned as it was") {
    for (const char* spawn : {"post", "eager"}) {
        CAPTURE(spawn);
        StrikeMatch match(With(spawn));
        match.World().GetMut<PW::PlayerCombat>(match.shooter)->hp = 1'000'000;
        match.Put(match.shooter, Before(0.4F));
        std::uint64_t last = match.Begins();
        REQUIRE(last != 0U);
        for (int again = 0; again < 3; ++again) {
            const std::uint64_t next = match.Begins();
            CHECK_MESSAGE(next >= last + Ticks(kCooldown), "[ms-cooldown] " << next - last);
            CHECK_MESSAGE(next < last + Ticks(kCooldown) + Ticks(0.1), "[ms-cooldown] at its next thought: " << next - last);
            last = next;
        }
    }
    // The stalker would turn to whom goes round it, and after whom goes away.
    StrikeMatch match(With("stalker", kOnGuard));
    match.Put(match.shooter, Before(0.4F));
    const std::uint64_t since = match.Begins();
    REQUIRE(since != 0U);
    const PW::MonsterBody begun = match.Stood(match.monster);
    match.Put(match.shooter, Before(1.4F, 80.0F));
    match.RunTo(since + Ticks(kWindup) + Ticks(kRecovery) - 1);
    CHECK_MESSAGE(match.Stood(match.monster) == begun, "[ms-rooted]");
    match.Run(static_cast<int>(Ticks(0.3)));
    CHECK_MESSAGE(!(match.Stood(match.monster) == begun), "[ms-rooted] then it goes on");
}

TEST_CASE("world: strikes: it begins again in the very step its cooldown is over, when it thinks in that one") {
    StrikeMatch match(With("eager"));
    match.World().GetMut<PW::PlayerCombat>(match.shooter)->hp = 1'000'000;
    match.Put(match.shooter, Before(0.4F));
    const std::uint64_t since = match.Begins();
    REQUIRE(since != 0U);
    // It began in a thought: so many thoughts later is another one, over the attack.
    const std::uint64_t ready = since + 14 * Ticks(0.1);
    REQUIRE(ready > since + Ticks(kWindup) + Ticks(kRecovery));
    match.World().GetMut<PW::MonsterBrain>(match.monster)->attackReady.at(0) = ready;
    CHECK_MESSAGE(match.Begins() == ready, "[ms-cooldown-over]");
}

TEST_CASE("world: strikes: over its attack and in its cooldown, the stalker turns to whom it could strike") {
    StrikeMatch match(With("stalker", kOnGuard));
    match.Put(match.shooter, Before(0.4F));
    const std::uint64_t since = match.Begins();
    REQUIRE(since != 0U);
    match.RunTo(since + Ticks(kWindup) + Ticks(kRecovery));
    // Within its reach and its arc: but for the cooldown it would strike, and stand as it is.
    const float before = match.Stood(match.monster).yaw;
    match.Put(match.shooter, Before(0.4F, 22.0F));
    match.Run(static_cast<int>(Ticks(0.3)));
    REQUIRE(TickOf(match.World()) < since + Ticks(kCooldown));
    CHECK_MESSAGE(match.Doing(match.monster) == "face", "[ms-cooldown-told]");
    CHECK_MESSAGE(std::abs(match.Stood(match.monster).yaw - before) > 15.0F * kDegree, "[ms-cooldown-told] " << match.Stood(match.monster).yaw / kDegree);
}

TEST_CASE("world: strikes: where an attack is at a tick, and of one its kind has not") {
    const auto& kinds = Strikers().characters.kinds;
    const auto slammer = std::find_if(kinds.begin(), kinds.end(), [](const auto& one) { return one.name == "slammer"; });
    REQUIRE(slammer != kinds.end());
    const std::uint64_t strike = Ticks(kWindup), over = strike + Ticks(kRecovery);
    const auto phase = [&](const std::uint8_t attack, const std::uint64_t since, const std::uint64_t tick) {
        return PW::PhaseOf(*slammer, {attack, since}, tick, static_cast<std::uint64_t>(kStep));
    };
    using enum PW::AttackPhase;
    CHECK_MESSAGE(phase(0, 0, 0) == None, "[ms-phase] none begun");
    CHECK_MESSAGE(phase(0, 0, strike) == None, "[ms-phase] none begun");
    CHECK_MESSAGE(phase(0, 100, 99) == None, "[ms-phase] shown before it began");
    CHECK_MESSAGE(phase(0, 100, 100) == Windup, "[ms-phase]");
    CHECK_MESSAGE(phase(0, 100, 100 + strike - 1) == Windup, "[ms-phase]");
    CHECK_MESSAGE(phase(0, 100, 100 + strike) == Strike, "[ms-phase]");
    CHECK_MESSAGE(phase(0, 100, 100 + strike + 1) == Recovery, "[ms-phase]");
    CHECK_MESSAGE(phase(0, 100, 100 + over - 1) == Recovery, "[ms-phase]");
    CHECK_MESSAGE(phase(0, 100, 100 + over) == None, "[ms-phase]");
    CHECK_MESSAGE(phase(1, 100, 101) == None, "[ms-phase] a number its kind has not");
}

TEST_CASE("world: strikes: one who joins appears away from a living monster") {
    // Alone, it would be seated at the first spawn, where the monster stands.
    auto content = With("post");
    content->arenas.front().spawns = {{kHome, 0.0F}, {{17.0F, 0.0F, 16.0F}, 0.0F}};
    Session session(1, 2, 0, content, {}, 60, std::nullopt, content, Survival());
    session.Frames(60);
    const K::EntityId player = PlayerOf(session.Match(), 1);
    REQUIRE(player != 0U);
    CHECK_MESSAGE(OverGround(session.Match().Get<PW::PlayerBody>(player)->feet, {17.0F, 0.0F, 16.0F}) < 0.01F, "[ms-seat-away]");
}

TEST_CASE("world: strikes: what it hears in an attack it is told of once that is over") {
    StrikeMatch match(With("stalker", kOnGuard));
    const K::EntityId prey = match.shooter;
    match.Put(prey, Before(0.4F));
    const std::uint64_t since = match.Begins();
    REQUIRE(since != 0U);
    match.World().GetMut<PW::MonsterBrain>(match.monster)->heard = true;
    match.RunTo(since + Ticks(kWindup) + Ticks(kRecovery) - 2);
    CHECK_MESSAGE(match.Mind(match.monster).heard, "[ms-told-later]");
    match.Run(static_cast<int>(Ticks(0.1)) + 2);
    CHECK_MESSAGE(!match.Mind(match.monster).heard, "[ms-told-later]");
}

TEST_CASE("world: strikes: the stalker comes to one who stands and strikes until it is dead, and is never in it") {
    StrikeMatch match(With("stalker", kOnGuard));
    const Math::Vec3 at = Around(5.0F, 20.0F);
    match.Put(match.shooter, at);
    float least = 100.0F;
    std::vector<std::uint32_t> left;
    for (std::uint64_t step = 0; step < Ticks(14.0) && match.Combat(match.shooter).life == sim::LifeState::Alive; ++step) {
        match.Run(1);
        least = std::min(least, OverGround(match.Stood(match.monster).feet, match.Body(match.shooter).feet) - 0.75F);
        if (left.empty() || left.back() != match.Combat(match.shooter).hp) left.push_back(match.Combat(match.shooter).hp);
    }
    CHECK_MESSAGE(left == (std::vector<std::uint32_t>{100'000, 75'000, 50'000, 25'000, 0}), "[ms-four]");
    CHECK_MESSAGE(least > 0.0F, "[ms-gap-kept] " << least);
}

TEST_CASE("world: strikes: where the stage hurts no player it takes nothing; whether players may hurt one another does not matter") {
    auto content = With("post");
    for (auto& stage : content->rules.stages) stage.layer.tables.harm.playersTakeDamage = false;
    CHECK_MESSAGE(StrikeMatch(content).LostTo(Before(0.4F)) == 0U, "[ms-harm]");
    for (auto& stage : content->rules.stages) stage.layer.tables.harm.playersTakeDamage = true;
    content->rules.teamRules[Survival()].layer.tables.teammates.friendlyFire = false;
    CHECK_MESSAGE(StrikeMatch(content).LostTo(Before(0.4F)) == kDamage, "[ms-friendly-fire]");
}

TEST_CASE("world: strikes: one it kills leaves a corpse with its items in that step, and comes back away from it") {
    auto content = With("post");
    // Two spawns, the first right behind the monster; the other's place in the list would never choose it.
    content->arenas.front().spawns = {{kHome + Math::Vec3{0.0F, 0.0F, -1.5F}, 0.0F}, {{17.0F, 0.0F, 16.0F}, 0.0F}};
    StrikeMatch match(content);
    const K::EntityId prey = match.shooter;
    match.Put(prey, Before(0.4F));
    match.World().GetMut<PW::PlayerCombat>(prey)->hp = 10'000;
    const std::size_t held = HeldCount(match.World(), prey);
    REQUIRE(held > 0U);
    const std::uint64_t since = match.Begins();
    REQUIRE(since != 0U);
    while (match.Combat(prey).life == sim::LifeState::Alive && TickOf(match.World()) < since + Ticks(kCooldown)) match.Run(1);
    CHECK_MESSAGE((match.Combat(prey).life == sim::LifeState::Dead && match.Combat(prey).lifeTick == since + Ticks(kWindup)), "[ms-kill]");
    const std::vector<K::EntityId> corpses = match.World().Keys<PW::Corpse>();
    REQUIRE_MESSAGE(corpses.size() == 1U, "[ms-kill-corpse] in that very step");
    CHECK_MESSAGE(HeldCount(match.World(), corpses.front()) == held, "[ms-kill-corpse] with what it had");
    CHECK_MESSAGE(HeldCount(match.World(), prey) == 0U, "[ms-kill-corpse]");
    CHECK_MESSAGE(match.World().Get<PW::RoundTally>(prey)->carriedAtDeath.size() == held, "[ms-kill-tally] what it carried when it died");
    match.Run(static_cast<int>(Ticks(match.World().Resource<PW::GameRules>()->tables.death.afterSeconds)) + 2);
    REQUIRE(match.Combat(prey).life == sim::LifeState::Alive);
    CHECK_MESSAGE(OverGround(match.Body(prey).feet, {17.0F, 0.0F, 16.0F}) < 0.01F, "[ms-respawn-away]");
    // The monster dead, the first will do.
    *match.World().GetMut<PW::MonsterHealth>(match.monster) = {.hp = 0, .deathTick = TickOf(match.World()), .killer = 0};
    match.Run(1);
    match.World().GetMut<PW::PlayerCombat>(prey)->life = sim::LifeState::Dead;
    match.World().GetMut<PW::PlayerCombat>(prey)->respawnTick = 0;
    match.Run(2);
    REQUIRE(match.Combat(prey).life == sim::LifeState::Alive);
    CHECK_MESSAGE(OverGround(match.Body(prey).feet, kHome + Math::Vec3{0.0F, 0.0F, -1.5F}) < 0.01F, "[ms-respawn-away] a dead one is nobody to keep away from");
}

TEST_CASE("world: strikes: one comes back where only a dead player lies, and over a monster's head: the living alone are in its way, as tall as they are") {
    // Whether one comes back at the only spawn there is, with another player there.
    const auto comesBack = [](const Math::Vec3& at, const Math::Vec3& there, const bool dead = false) {
        auto content = With("post");
        content->arenas.front().spawns = {{at, 0.0F}};
        StrikeMatch match(content);
        const K::EntityId other = match.AddPlayer(there);
        if (dead) match.Kill(other);
        match.Kill(match.shooter);
        match.World().GetMut<PW::PlayerCombat>(match.shooter)->respawnTick = 0;
        match.Run(2);
        return match.Combat(match.shooter).life == sim::LifeState::Alive;
    };
    const Math::Vec3 at{17.0F, 0.0F, 16.0F}, up{0.0F, 1.5F, 0.0F};
    CHECK_MESSAGE(comesBack(at, at, true), "[ms-respawn-dead]");
    CHECK_MESSAGE(!comesBack(at, at), "[ms-respawn-dead] a living one");
    // It comes back standing, 1.8 m tall: one in the air over the spawn is in its way.
    CHECK_MESSAGE(!comesBack(at, at + up), "[ms-respawn-under]");
    // The monster is 1.5 m tall.
    CHECK_MESSAGE(comesBack(kHome + Math::Vec3{0.0F, 1.7F, 0.0F}, kAway), "[ms-respawn-over]");
    CHECK_MESSAGE(!comesBack(kHome + Math::Vec3{0.0F, 1.4F, 0.0F}, kAway), "[ms-respawn-over] into it");
}

TEST_CASE("world: strikes: another way to fight is data alone: a quick jab before it, a wide sweep round it") {
    StrikeMatch match(With("twofold"));
    const auto name = [&] { return PW::KindOf(*match.World().Resource<PW::GameRules>(), *match.World().Get<PW::CharacterKindId>(match.monster)).attacks.at(match.Act().attack).name; };
    match.Put(match.shooter, Before(0.4F));
    const std::uint64_t jab = match.Begins();
    REQUIRE(jab != 0U);
    CHECK_MESSAGE(name() == "jab", "[ms-second]");
    match.RunTo(jab + Ticks(0.2) + 2);
    CHECK_MESSAGE(match.Lost(match.shooter) == 5'000U, "[ms-second]");
    match.Put(match.shooter, Before(0.4F, 150.0F));
    const std::uint64_t sweep = match.Begins();
    REQUIRE(sweep != 0U);
    CHECK_MESSAGE(name() == "sweep", "[ms-second]");
    match.RunTo(sweep + Ticks(1.0) + 2);
    CHECK_MESSAGE(match.Lost(match.shooter) == 45'000U, "[ms-second]");
}

TEST_CASE("world: strikes: a brain that names an attack its character has not is refused with the spawn's file") {
    const ContentFolder folder;
    folder.BareArena();
    folder.Write("brains/stalker.json", kEager);
    folder.Write("spawns/hooded_spirit.json", R"({"version": 3, "id": "hooded_spirit", "character": "hooded_spirit", "brain": "eager"})");
    std::string error;
    CHECK_MESSAGE(PW::LoadGameContent(folder.root.string(), error).has_value(), error);
    std::string biting = kEager;
    biting.replace(biting.find(R"("attack": "slam")"), std::string(R"("attack": "slam")").size(), R"("attack": "bite")");
    folder.Write("brains/stalker.json", biting);
    CHECK_FALSE_MESSAGE(PW::LoadGameContent(folder.root.string(), error).has_value(), "[ms-spawn-refused]");
    CHECK_MESSAGE(error.find("spawns/hooded_spirit.json: brain 'eager' names the attack 'bite', and character 'hooded_spirit' has none of that name") !=
                      std::string::npos,
                  "[ms-spawn-refused] " << error);
}

TEST_CASE("world: strikes: struck after the shots, before all that goes by who died") {
    StrikeMatch match(With("post"));
    const auto edges = match.World().Types().OrderGraph(O::DefaultSchedules::fixed);
    const auto declared = [&](const std::string& first, const std::string& second) {
        return std::any_of(edges.begin(), edges.end(), [&](const K::OrderEdge& edge) {
            return edge.first == first && edge.second == second && edge.source == K::OrderSource::Declared;
        });
    };
    CHECK_MESSAGE(declared("JudgeShots", "StrikePlayers"), "[ms-order]");
    CHECK_MESSAGE(declared("StrikePlayers", "TallyRounds"), "[ms-order]");
    CHECK_MESSAGE(declared("StrikePlayers", "RespawnPlayers"), "[ms-order]");
    CHECK_MESSAGE(declared("StrikePlayers", "LeaveCorpses"), "[ms-order] and all of ItemMoveSet");
}

TEST_CASE("world: strikes: two Clients, and a third that comes in the middle, see where it is and what it does as the Match has it") {
    // The players sit at the arena's own spawns: it hunts them there.
    const auto content = Furnished(Strikers(), Stalker(701, {8.0F, 0.0F, 8.5F}, -kHalfTurn / 2.0F));
    Session session(3, 4, 0, content, {}, 60, std::nullopt, content, Survival());
    auto late = std::move(session.clients[2]);
    session.Frames(90);
    K::World& match = session.Match();
    const K::EntityId monster = match.Get<PW::MonsterSlot>(PW::SceneEntity(701))->monster;
    const auto acts = [&] { return match.Get<PW::MonsterAct>(monster)->since; };
    for (int frame = 0; frame < 900 && acts() == 0; ++frame) session.Frame();
    REQUIRE_MESSAGE(acts() != 0U, "[ms-clients] it has struck one of them");
    session.clients[2] = std::move(late);
    // Compared where nothing it does is still on its way: it stands in an attack, its last value sent a while ago.
    std::size_t compared = 0;
    const PW::MonsterMood hunts{sim::MoodNumber(content->characters.kinds.at(1).moods, "hunt")};
    REQUIRE(hunts.mood != 0U);
    REQUIRE(*match.Get<PW::MonsterMood>(monster) == hunts);
    for (int frame = 0; frame < 1200 && compared < 2; ++frame) {
        session.Frame();
        if (PlayerOf(match, 3) == 0 || TickOf(match) != acts() + Ticks(kWindup) - 2 || session.Client(2).Get<PW::MonsterAct>(monster) == nullptr) continue;
        ++compared;
        for (std::size_t client = 0; client < 3; ++client) {
            CAPTURE(client);
            K::World& seen = session.Client(client);
            REQUIRE_MESSAGE(seen.Get<PW::MonsterAct>(monster) != nullptr, "[ms-clients]");
            CHECK_MESSAGE(*seen.Get<PW::MonsterAct>(monster) == *match.Get<PW::MonsterAct>(monster), "[ms-clients] what it does");
            CHECK_MESSAGE(*seen.Get<PW::MonsterBody>(monster) == *match.Get<PW::MonsterBody>(monster), "[ms-clients] where");
            REQUIRE_MESSAGE(seen.Get<PW::MonsterMood>(monster) != nullptr, "[mv-clients]");
            CHECK_MESSAGE(*seen.Get<PW::MonsterMood>(monster) == hunts, "[mv-clients] that it hunts, also who came after it began to");
            CHECK_MESSAGE(seen.Get<PW::MonsterBrain>(monster) == nullptr, "[ms-clients] its mind is the Match's alone");
        }
    }
    CHECK_MESSAGE(compared == 2U, "[ms-clients] two blows with all three there");
}

TEST_CASE("world: strikes: on the shipped training ground nobody who stands at a spawn is noticed; one who walks up to it is") {
    const auto content = ContentAsShipped();
    const auto spawns = content->arenas.front().spawns;
    REQUIRE(spawns.size() == 4U);
    for (const sim::SpawnPoint& spawn : spawns) {
        CAPTURE(spawn.position.z);
        MonsterMatch match(content, 0, 0, spawn.position);
        const K::EntityId monster = match.Out();
        REQUIRE_MESSAGE(match.World().Get<PW::MonsterBrain>(monster) != nullptr, "the shipped one has a brain");
        const PW::MonsterBody stood = *match.World().Get<PW::MonsterBody>(monster);
        const PW::MonsterMood calm = *match.World().Get<PW::MonsterMood>(monster);
        bool noticed = false;
        for (std::uint64_t step = 0; step < Ticks(60.0) && !noticed; ++step) {
            match.Run(1);
            noticed = !match.World().Get<PW::MonsterBrain>(monster)->notices.empty() || !(*match.World().Get<PW::MonsterMood>(monster) == calm);
        }
        CHECK_MESSAGE(!noticed, "[ms-shipped-calm]");
        CHECK_MESSAGE(OverGround(match.World().Get<PW::MonsterBody>(monster)->feet, stood.feet) < 0.01F, "[ms-shipped-calm]");
        CHECK_MESSAGE(match.Combat(match.shooter).hp == content->characters.Player().stats.maximumHp, "[ms-shipped-calm]");
    }
    // Whether it gets to him in time is told by the tests' own: how fast it is and how far it reaches are its author's to change.
    const auto own = ContentWithBrain();
    MonsterMatch match(own, 0, 0, {13.0F, 0.0F, 10.0F});
    match.Run(static_cast<int>(Ticks(5.0)));
    CHECK_MESSAGE(match.Combat(match.shooter).hp < own->characters.Player().stats.maximumHp, "[ms-shipped-hunts]");
}
