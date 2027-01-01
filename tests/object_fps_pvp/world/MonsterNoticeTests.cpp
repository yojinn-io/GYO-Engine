// What a monster makes of whom it has only half noticed (world/MonsterMind.hpp; pvp-monster-notice declaration 6.1: N3 to N7,
// N9, N10), from outside: what it does, where it goes, and what it knows. How fast it notices is NoticingTests.cpp's. The
// stalker is the shipped one, on a body of the tests' own that turns and walks as the shipped does.
#include <doctest/doctest.h>

#include "MonsterBrainTestSupport.hpp"
#include "MonsterTestSupport.hpp"
#include "PropSupport.hpp"
#include "WorldTestSupport.hpp"

#include "object_fps_pvp/world/MonsterMind.hpp"

#include "engine/math/scalar/Angle.hpp"

#include <algorithm>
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

// It sees nobody and hears twice as well.
const std::string kBlind = R"({"version": 5, "id": "blind", "think_seconds": 0.1, "hearing": 2, "states": [
    {"name": "wait", "do": {"action": "stand"}, "to": [{"state": "go", "when": [{"is": "heard"}]}]},
    {"name": "go", "do": {"action": "go", "to": "last_known"}, "to": [{"state": "wait", "when": [{"is": "arrived"}]}]}]})";
// Its sight takes no time.
const std::string kQuick = R"({"version": 5, "id": "quick", "think_seconds": 0.1, "sight": {"zones": [{"degrees": 120, "from_metres": 0, "to_metres": 8}]}, "hearing": 1, "states": [
    {"name": "stand", "do": {"action": "stand"}}]})";

const PW::GameContent& Noticing() {
    static const PW::GameContent content = [] {
        const ContentFolder folder;
        folder.Kind("walker", CharacterHead() + R"("body": {"height": 1.5, "radius": 0.5, "eye_height": 1.1},
            "movement": {"mode": "walk", "movement_speed": 2.5, "step_height": 0.5, "turn_degrees_per_second": 240},
            "attacks": [{"name": "slam", "damage": 25, "reach_metres": 1, "arc_degrees": 60, "windup_seconds": 0.8, "recovery_seconds": 0.6, "cooldown_seconds": 2}],
            "health": {"maximum_hp": 100, "parts": [{"name": "body", "permille": 1000}]}, "remains_seconds": 0.5, "blocks": {"body": [1, 1, 1]},
            "moods": ["calm", "wary", "search", "hunt"]})",
                    HitboxHead() + R"("shapes": [{"part": "body", "kind": "box", "offset": [0, 0.75, 0], "half": [0.4, 0.75, 0.4]}]})");
        folder.Write("characters/characters.json", R"({"version": 1, "player": "player", "characters": ["player", "walker"]})");
        folder.Write("brains/blind.json", kBlind);
        folder.Write("brains/quick.json", kQuick);
        folder.Write("brains/brains.json", R"({"version": 1, "brains": ["stalker.json", "blind.json", "quick.json"]})");
        for (const std::string id : {"stalker", "blind", "quick"}) {
            folder.Write("spawns/" + id + ".json", R"({"version": 3, "id": ")" + id + R"(", "character": "walker", "brain": ")" + id + "\"}");
        }
        folder.Write("spawns/spawns.json", R"({"version": 1, "spawns": ["stalker.json", "blind.json", "quick.json"]})");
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

constexpr Math::Vec3 kMiddle{10.0F, 0.0F, 10.0F};
// So far from the middle, at an angle from +Z, where the monster looks.
Math::Vec3 From(const float metres, const float degrees) { return Around(metres, degrees) - kHome + kMiddle; }

struct NoticeMatch : MindMatch {
    K::EntityId monster = 0;
    explicit NoticeMatch(std::vector<Math::Aabb> boxes = {}, const Math::Vec3& from = kAway, const std::string& spawn = "stalker", const Math::Vec3& at = kMiddle,
                         const std::string& more = "")
        : NoticeMatch(Furnished(Noticing(), Point(701, spawn, at, 0.0F, spawn == "stalker" ? kOnGuard : "") + more), std::move(boxes), from) {}
    NoticeMatch(std::shared_ptr<const PW::GameContent> content, std::vector<Math::Aabb> boxes, const Math::Vec3& from)
        : MindMatch(std::move(content), std::move(boxes), from) {
        monster = Out();
        Disarm(monster);
    }
    // What it has noticed of a player (none: nothing).
    std::optional<sim::Notice> Noticed(const K::EntityId player) {
        for (const PW::MonsterNotice& one : Mind(monster).notices) {
            if (one.player == player) return one.notice;
        }
        return std::nullopt;
    }
    bool Certain(const K::EntityId player) { return Noticed(player).value_or(sim::Notice{}).certain; }
    // How far where it knows somebody to be is from a place.
    float Astray(const Math::Vec3& place) { return Mind(monster).lastKnown ? OverGround(*Mind(monster).lastKnown, place) : 1.0e6F; }
    // Runs until done or for so long; the steps it took (nullopt: not done).
    template <class Done>
    std::optional<std::uint64_t> Until(const Done& done, const double seconds) {
        for (std::uint64_t step = 0; step <= Ticks(seconds); ++step) {
            if (done()) return step;
            Run(1);
        }
        return std::nullopt;
    }
    void Place(const Math::Vec3& feet, const float yaw) {
        PW::MonsterBody& body = *World().GetMut<PW::MonsterBody>(monster);
        body.feet = feet;
        body.yaw = yaw;
    }
    // As Until, and it is held in the middle as it looked at first: it turns to nobody.
    template <class Done>
    std::optional<std::uint64_t> UntilHeld(const Done& done, const double seconds) {
        return Until([&] { Place(kMiddle, 0.0F); return done(); }, seconds);
    }
    void Hold(const double seconds) { UntilHeld([] { return false; }, seconds); }
};
using Names = std::vector<std::string>;
} // namespace

TEST_CASE("world: noticing: whom it half noticed it stares at, looks for where he was, leaves, looks back once on the way, and is home") {
    NoticeMatch match;
    match.Put(match.shooter, From(6.0F, 0.0F));
    match.Run(static_cast<int>(Ticks(1.0)));
    CHECK_MESSAGE(match.Doing(match.monster) == "stare", "[mn-stalker]");
    CHECK_MESSAGE(!match.Certain(match.shooter), "[mn-stalker]");
    match.Put(match.shooter, kAway);
    CHECK_MESSAGE(match.Deeds(match.monster, 4, 14.0) == (Names{"stare", "check", "peer", "walk_off"}), "[mn-stalker]");
    CHECK_MESSAGE(OverGround(match.Stood(match.monster).feet, From(6.0F, 0.0F)) < 0.3F, "[mn-stalker] where he was");
    // So far out that it is on its way still when it looks back; and beyond where he was, or it would hardly have to turn.
    match.Place(From(9.0F, 0.0F), kHalfTurn);
    CHECK_MESSAGE(match.Deeds(match.monster, 2, 8.0) == (Names{"walk_off", "look_back"}), "[mn-stalker]");
    const PW::MonsterBody before = match.Stood(match.monster);
    CHECK_MESSAGE(OverGround(before.feet, kMiddle) > 1.5F, "[mn-look-back] on its way: " << OverGround(before.feet, kMiddle));
    float turned = 0.0F;
    while (match.Doing(match.monster) == "look_back") {
        match.Run(1);
        turned = std::max(turned, std::abs(Math::WrapRadians(match.Stood(match.monster).yaw - before.yaw)));
    }
    CHECK_MESSAGE(turned > 120.0F * kDegree, "[mn-look-back] " << turned / kDegree);
    CHECK_MESSAGE(match.Doing(match.monster) == "calm", "[mn-stalker]");
    match.Run(static_cast<int>(Ticks(12.0)));
    CHECK_MESSAGE(match.Doing(match.monster) == "calm", "[mn-stalker] once");
    CHECK_MESSAGE(OverGround(match.Stood(match.monster).feet, kMiddle) <= 0.26F, "[mn-stalker] home");
    CHECK_MESSAGE(match.Mind(match.monster).notices.empty(), "[mn-forget]");
}

TEST_CASE("world: noticing: it notices each player by himself, and nothing is left of one who dies or leaves") {
    NoticeMatch match;
    const K::EntityId first = match.shooter, second = match.AddPlayer(From(7.5F, 30.0F));
    match.Put(first, From(4.0F, 0.0F));
    REQUIRE(match.Until([&] { return match.Certain(first); }, 3.0));
    CHECK_MESSAGE(match.Mind(match.monster).target == first, "[mn-each]");
    REQUIRE_MESSAGE(match.Noticed(second), "[mn-each]");
    CHECK_MESSAGE((!match.Certain(second) && match.Noticed(second)->share > 0.4F), "[mn-each] " << match.Noticed(second)->share);
    match.Kill(second);
    match.Run(static_cast<int>(Ticks(0.1)));
    CHECK_MESSAGE(!match.Noticed(second), "[mn-dead]");
    const K::EntityId third = match.AddPlayer(From(7.5F, 30.0F));
    match.Run(static_cast<int>(Ticks(0.3)));
    REQUIRE(match.Noticed(third));
    match.World().Despawn(third);
    match.Run(static_cast<int>(Ticks(0.1)));
    CHECK_MESSAGE(!match.Noticed(third), "[mn-gone]");
    match.Kill(first);
    match.Run(static_cast<int>(Ticks(0.1)));
    CHECK_MESSAGE(match.Mind(match.monster).notices.empty(), "[mn-dead]");
    CHECK_MESSAGE(match.Mind(match.monster).target == 0U, "[mn-dead]");
}

TEST_CASE("world: noticing: one it suspects does not turn it from whom it has just lost, nor from where it was shot from") {
    SUBCASE("lost") {
        NoticeMatch match;
        const K::EntityId first = match.shooter, second = match.AddPlayer(kAway);
        const Math::Vec3 seen = From(4.0F, 0.0F);
        match.Put(first, seen);
        REQUIRE(match.Until([&] { return match.Certain(first); }, 3.0));
        match.Put(first, kAway);
        match.Put(second, From(7.5F, 40.0F));
        match.Run(static_cast<int>(Ticks(0.9)));
        REQUIRE(match.Certain(first));
        REQUIRE_MESSAGE((match.Noticed(second) && !match.Certain(second) && match.Noticed(second)->share >= 0.4F), "it suspects the second");
        CHECK_MESSAGE(match.Astray(seen) < 0.01F, "[mn-first-lost]");
    }
    SUBCASE("shot from") {
        // (On the second's side of right behind it: it turns past them.)
        const Math::Vec3 from = From(6.0F, 175.0F);
        NoticeMatch match({}, from);
        const K::EntityId first = match.shooter, second = match.AddPlayer(kAway);
        REQUIRE(match.Shoot(kMiddle + Math::Vec3{0.0F, 0.75F, 0.0F}).target == match.monster);
        match.Put(first, kAway);
        match.Put(second, From(6.0F, 140.0F));
        bool suspected = false, astray = false;
        for (std::uint64_t step = 0; step < Ticks(3.0) && !match.Certain(second); ++step) {
            suspected = suspected || match.Noticed(second).value_or(sim::Notice{}).share >= 0.4F;
            astray = astray || match.Astray(from) > 0.01F;
            match.Run(1);
        }
        CHECK_MESSAGE(suspected, "[mn-first-shot] it suspects the second");
        CHECK_MESSAGE(!astray, "[mn-first-shot]");
        CHECK_MESSAGE(match.Certain(second), "[mn-first-shot] of whom it then is certain");
    }
}

TEST_CASE("world: noticing: behind a wall he may go where he likes: it knows where he was") {
    // Before it and behind it.
    const std::vector<Math::Aabb> walls{{{6.0F, 0.0F, 14.0F}, {15.0F, 3.0F, 14.2F}}, {{6.0F, 0.0F, 5.8F}, {15.0F, 3.0F, 6.0F}}};
    const auto hides = [](NoticeMatch& match, const Math::Vec3& seen, const float z) {
        float astray = 0.0F;
        for (std::uint64_t step = 0; step < Ticks(3.0); ++step) {
            match.Put(match.shooter, {10.0F + std::min(0.02F * static_cast<float>(step), 3.0F), 0.0F, z});
            match.Run(1);
            astray = std::max(astray, match.Astray(seen));
        }
        CHECK_MESSAGE(astray < 0.01F, "[mn-wall] " << astray);
    };
    const Math::Vec3 before{10.0F, 0.0F, 13.3F}, behind{10.0F, 0.0F, 6.7F};
    SUBCASE("suspected") {
        NoticeMatch match(walls, before);
        // So sure of him that it suspects him for a second yet, out of view.
        REQUIRE(match.Until([&] { return match.Noticed(match.shooter).value_or(sim::Notice{}).share > 0.65F; }, 2.0));
        REQUIRE((!match.Certain(match.shooter) && match.Doing(match.monster) == "stare"));
        hides(match, before, 15.5F);
    }
    SUBCASE("hunted") {
        NoticeMatch match(walls, before);
        REQUIRE(match.Until([&] { return match.Doing(match.monster) == "chase"; }, 3.0));
        hides(match, before, 15.5F);
        CHECK_MESSAGE(match.Doing(match.monster) != "chase", "[mn-wall] it has lost him");
    }
    SUBCASE("struck by him") {
        NoticeMatch match(walls, behind);
        REQUIRE(match.Shoot(kMiddle + Math::Vec3{0.0F, 0.75F, 0.0F}).target == match.monster);
        hides(match, behind, 4.5F);
        CHECK_MESSAGE(!match.Certain(match.shooter), "[mn-wall]");
    }
}

TEST_CASE("world: noticing: it does not see through props") {
    const Math::Vec3 ahead{10.0F, 0.0F, 16.0F};
    const auto notices = [&](const bool hidden) {
        std::string objects = Point(701, "stalker", kMiddle, 0.0F);
        // Crates three wide and two high.
        for (std::uint32_t i = 0; hidden && i < 6; ++i) {
            objects += ", " + PropObject(2001 + i, kCrate, {9.0F + static_cast<float>(i % 3), static_cast<float>(i / 3), 13.0F});
        }
        auto content = std::make_shared<PW::GameContent>(Noticing());
        std::string error;
        auto scene = LinkedScene(*content, objects, 0, error);
        REQUIRE_MESSAGE(scene.has_value(), error);
        content->scenes.front() = std::move(*scene);
        NoticeMatch match(content, {}, ahead);
        return match.Until([&] { return match.Noticed(match.shooter).has_value(); }, 2.0).has_value();
    };
    CHECK_MESSAGE(notices(false), "the premise");
    CHECK_MESSAGE(!notices(true), "[pvp-prop-sight]");
}

TEST_CASE("world: noticing: shot from behind it turns, and is after him once it sees him; so for five seconds, not longer") {
    const Math::Vec3 from = From(6.0F, 180.0F), at = kMiddle + Math::Vec3{0.0F, 0.75F, 0.0F};
    {
        NoticeMatch match({}, from);
        REQUIRE(match.Shoot(at).target == match.monster);
        const auto steps = match.Until([&] { return match.Doing(match.monster) == "chase"; }, 2.0);
        REQUIRE(steps);
        // Half a second to turn to where its sight has him, and a thought at either end.
        CHECK_MESSAGE((*steps >= Ticks(0.5) && *steps <= Ticks(0.7)), "[mn-shot-behind] " << *steps);
    }
    // Before it again after so long, 5 m away, where he would have a second yet.
    const auto certainAfter = [&](const double seconds) {
        NoticeMatch match({}, from);
        REQUIRE(match.Shoot(at).target == match.monster);
        CHECK_MESSAGE(match.Astray(from) < 0.01F, "[mn-shot-from]");
        match.Put(match.shooter, kAway);
        match.Run(static_cast<int>(Ticks(seconds)));
        match.Place(kMiddle, 0.0F);
        match.Put(match.shooter, From(5.0F, 0.0F));
        match.Run(static_cast<int>(Ticks(0.1)));
        return match.Certain(match.shooter);
    };
    CHECK_MESSAGE(certainAfter(4.5), "[mn-shot-remembered]");
    CHECK_MESSAGE(!certainAfter(5.2), "[mn-shot-remembered]");
}

TEST_CASE("world: noticing: one it hunted and lost it is certain of again sooner than of a stranger") {
    NoticeMatch match;
    match.Put(match.shooter, From(4.0F, 0.0F));
    REQUIRE(match.Until([&] { return match.Doing(match.monster) == "chase"; }, 3.0));
    match.Put(match.shooter, kAway);
    const auto lost = match.Until([&] { return !match.Certain(match.shooter); }, 2.0);
    REQUIRE(lost);
    CHECK_MESSAGE((*lost >= Ticks(0.85) && *lost <= Ticks(1.15)), "[mn-lost] " << *lost);
    REQUIRE(match.Until([&] { return match.Doing(match.monster) == "go_a" || match.Doing(match.monster) == "look"; }, 0.5));
    match.Place(kMiddle, 0.0F);
    match.Put(match.shooter, From(4.0F, 0.0F));
    const auto again = match.Until([&] { return match.Doing(match.monster) == "chase"; }, 3.0);
    REQUIRE(again);
    // (A stranger it would want 0.9 s for, for it comes nearer all the while; NoticingTests.cpp has what it keeps.)
    CHECK_MESSAGE((*again >= Ticks(0.45) && *again <= Ticks(0.8)), "[mn-again] " << *again);
}

// (pvp-monster-keeps-noticed.)
TEST_CASE("world: noticing: one it is certain of and has turned from it has in view a while yet, as far as it sees; of anybody else it learns nothing behind it") {
    SUBCASE("certain") {
        // It is of an area three metres to either side of it.
        NoticeMatch match({}, kAway, "stalker", kMiddle, R"(, {"id": 1101, "set": "areas", "data": {"at": [10, 0, 10], "yaw": 0, "size": [6, 4, 20]}})");
        const sim::Sight& sight = match.BrainOf(match.monster).sight;
        const std::uint64_t keeps = Ticks(sight.turnedAwaySeconds), loses = Ticks(sight.loseSeconds), thought = ThoughtOf(match.BrainOf(match.monster));
        const float sees = std::ranges::max(sight.zones, {}, &sim::SightZone::toMetres).toMetres;
        const Math::Vec3 before = From(4.0F, 0.0F), behind = From(sees - 1.0F, 180.0F);
        match.Put(match.shooter, before);
        REQUIRE(match.UntilHeld([&] { return match.Certain(match.shooter); }, 3.0));
        match.Put(match.shooter, From(sees + 1.0F, 180.0F));
        CHECK_MESSAGE(match.Still(match.monster) == 0U, "[mk-behind] farther than it sees");
        match.Put(match.shooter, From(5.0F, 120.0F));
        CHECK_MESSAGE(match.Still(match.monster) == 0U, "[mk-area] out of its area");
        REQUIRE(match.Certain(match.shooter));
        // Before it for as long as it keeps him: the time goes from when it last faced him, not from when it was certain.
        match.Put(match.shooter, before);
        match.Hold(sight.turnedAwaySeconds);
        match.Put(match.shooter, behind);
        const auto unseen = match.UntilHeld([&] { return !match.Mind(match.monster).seesTarget; }, sight.turnedAwaySeconds + 1.0);
        REQUIRE_MESSAGE(unseen, "[mk-aside] it has him in view for good");
        CHECK_MESSAGE((*unseen + thought >= keeps && *unseen <= keeps + thought), "[mk-aside] " << *unseen);
        CHECK_MESSAGE(match.Astray(behind) < 0.01F, "[mk-aside] it knew where he was");
        const auto lost = match.UntilHeld([&] { return !match.Certain(match.shooter); }, sight.loseSeconds + 1.0);
        REQUIRE_MESSAGE(lost, "[mk-aside-lost]");
        CHECK_MESSAGE((*lost + thought >= loses && *lost <= loses + thought), "[mk-aside-lost] " << *lost);
    }
    SUBCASE("a stranger") {
        NoticeMatch match({}, From(5.0F, 180.0F));
        match.Run(static_cast<int>(Ticks(3.0)));
        CHECK_MESSAGE(match.Mind(match.monster).notices.empty(), "[mk-stranger]");
    }
    SUBCASE("suspected") {
        NoticeMatch match;
        const Math::Vec3 seen = From(6.0F, 0.0F);
        match.Put(match.shooter, seen);
        match.Run(static_cast<int>(Ticks(1.0)));
        REQUIRE((match.Noticed(match.shooter) && !match.Certain(match.shooter)));
        const float share = match.Noticed(match.shooter)->share;
        match.Put(match.shooter, From(6.0F, 180.0F));
        match.Run(static_cast<int>(Ticks(0.1)));
        REQUIRE(match.Noticed(match.shooter));
        CHECK_MESSAGE(match.Noticed(match.shooter)->share < share, "[mk-suspected] it grows no surer");
        CHECK_MESSAGE(match.Astray(seen) < 0.01F, "[mk-suspected-where]");
    }
    SUBCASE("lost behind a high wall") {
        NoticeMatch match({{{6.0F, 0.0F, 14.0F}, {15.0F, 3.0F, 14.2F}}});
        const Math::Vec3 seen = From(3.0F, 0.0F);
        match.Put(match.shooter, seen);
        REQUIRE(match.Until([&] { return match.Certain(match.shooter); }, 3.0));
        match.Put(match.shooter, From(5.5F, 0.0F));
        const sim::Brain& brain = match.BrainOf(match.monster);
        const std::uint64_t loses = Ticks(brain.sight.loseSeconds), thought = ThoughtOf(brain);
        const auto lost = match.Until([&] { return !match.Certain(match.shooter); }, brain.sight.loseSeconds + 1.0);
        REQUIRE_MESSAGE(lost, "[mk-lost]");
        CHECK_MESSAGE((*lost + thought >= loses && *lost <= loses + thought), "[mk-lost] " << *lost);
        // Behind it, the wall no more between them: it has to notice him anew.
        match.Place(kMiddle, 0.0F);
        match.Put(match.shooter, From(5.0F, 180.0F));
        CHECK_MESSAGE(match.Still(match.monster) == 0U, "[mk-lost] it does not know that he is there");
        CHECK_MESSAGE(match.Astray(seen) < 0.01F, "[mk-lost]");
    }
}

TEST_CASE("world: noticing: of two it is certain of, the one it has turned from it has in view for a while, and is after him so long if it was before") {
    NoticeMatch match;
    const sim::Brain& brain = match.BrainOf(match.monster);
    const std::uint64_t keeps = Ticks(brain.sight.turnedAwaySeconds), thought = ThoughtOf(brain);
    const Math::Vec3 behind = From(std::ranges::max(brain.sight.zones, {}, &sim::SightZone::toMetres).toMetres - 1.0F, 180.0F);
    const K::EntityId first = match.shooter, second = match.AddPlayer(From(5.0F, 20.0F));
    match.Put(first, From(3.0F, 0.0F));
    REQUIRE(match.UntilHeld([&] { return match.Certain(first) && match.Certain(second); }, 4.0));
    REQUIRE(match.Mind(match.monster).target == first);
    SUBCASE("the other") {
        match.Put(second, behind);
        match.Hold(brain.sight.turnedAwaySeconds - 2.0 * brain.thinkSeconds);
        REQUIRE(match.Noticed(second));
        CHECK_MESSAGE(match.Noticed(second)->seenTick + thought >= TickOf(match.World()), "[mk-two-seen]");
        CHECK_MESSAGE(match.Mind(match.monster).target == first, "[mk-two-seen] it is after the first still");
    }
    SUBCASE("the one it is after, and the other nearer") {
        match.Put(first, behind);
        match.Put(second, From(2.0F, 0.0F));
        const auto turns = match.UntilHeld([&] { return match.Mind(match.monster).target == second; }, brain.sight.turnedAwaySeconds + 1.0);
        REQUIRE_MESSAGE(turns, "[mk-two-after] it stays after the first for good");
        CHECK_MESSAGE((*turns + thought >= keeps && *turns <= keeps + thought), "[mk-two-after] " << *turns);
    }
}

TEST_CASE("world: noticing: shot after shot it goes on to where the last was, and does not stop to stare") {
    NoticeMatch match({}, kAway, "stalker", {2.0F, 0.0F, 1.0F});
    std::vector<std::string> deeds;
    for (std::uint64_t step = 0; step < Ticks(10.0); ++step) {
        if (step % 13 == 0) {
            PW::MonsterBrain& mind = *match.World().GetMut<PW::MonsterBrain>(match.monster);
            mind.lastKnown = Math::Vec3{2.0F, 0.0F, 18.0F};
            mind.heard = true;
        }
        match.Run(1);
        if (deeds.empty() || deeds.back() != match.Doing(match.monster)) deeds.push_back(match.Doing(match.monster));
    }
    while (!deeds.empty() && deeds.front() == "calm") deeds.erase(deeds.begin());
    CHECK_MESSAGE(deeds == (Names{"stare", "check"}), "[mn-shots]");
    CHECK_MESSAGE(match.Stood(match.monster).feet.z > 1.0F + 1.25F * 8.0F, "[mn-shots] " << match.Stood(match.monster).feet.z);
}

TEST_CASE("world: noticing: of two it suspects it is after the one it is the surest of; and one who crouches it notices later") {
    {
        NoticeMatch match;
        match.Put(match.shooter, From(7.5F, 0.0F));
        const Math::Vec3 close = From(4.0F, 30.0F);
        const K::EntityId second = match.AddPlayer(close);
        match.Run(static_cast<int>(Ticks(1.0)));
        for (const K::EntityId one : {match.shooter, second}) {
            REQUIRE((match.Noticed(one) && !match.Certain(one) && match.Noticed(one)->share >= 0.4F));
        }
        CHECK_MESSAGE(match.Astray(close) < 0.01F, "[mn-surest]");
    }
    for (const bool crouched : {false, true}) {
        NoticeMatch match;
        match.Put(match.shooter, From(6.0F, 0.0F), crouched);
        match.Run(static_cast<int>(Ticks(1.0)));
        CHECK_MESSAGE(match.Doing(match.monster) == (crouched ? "calm" : "stare"), "[mn-crouched]");
        CHECK_MESSAGE(match.Noticed(match.shooter), "[mn-crouched]");
    }
}

TEST_CASE("world: noticing: a shot it only hears tells it where, and not of whom") {
    const Math::Vec3 from = From(6.0F, 180.0F);
    NoticeMatch match({}, from);
    REQUIRE(match.Shoot(from + Math::Vec3{0.0F, 1.6F, -3.0F}).target == 0U);
    match.Run(static_cast<int>(Ticks(0.2)));
    CHECK_MESSAGE(match.Doing(match.monster) == "stare", "[mn-heard]");
    CHECK_MESSAGE(match.Astray(from) < 0.01F, "[mn-heard]");
    CHECK_MESSAGE(match.Mind(match.monster).notices.empty(), "[mn-heard]");
}

TEST_CASE("world: noticing: a sight that takes no time is certain at once, no longer than it sees, and remembers nobody") {
    NoticeMatch match({}, From(5.0F, 180.0F), "quick");
    REQUIRE(match.Shoot(kMiddle + Math::Vec3{0.0F, 0.75F, 0.0F}).target == match.monster);
    CHECK_MESSAGE(match.Mind(match.monster).notices.empty(), "[mn-quick] nor who struck it");
    match.Put(match.shooter, From(7.0F, 0.0F));
    match.Run(static_cast<int>(Ticks(0.1)));
    CHECK_MESSAGE(match.Mind(match.monster).seesTarget, "[mn-quick]");
    match.Put(match.shooter, From(7.0F, 180.0F));
    match.Run(static_cast<int>(Ticks(0.1)));
    CHECK_MESSAGE(!match.Mind(match.monster).seesTarget, "[mn-quick]");
    CHECK_MESSAGE(match.Mind(match.monster).notices.empty(), "[mn-quick]");
}

TEST_CASE("world: noticing: another temper is data alone: one that sees nobody and hears twice as well") {
    // A Nailer is heard 15 m away: he shoots from 19.
    const Math::Vec3 corner{2.0F, 0.0F, 2.0F}, shooter{15.5F, 0.0F, 15.5F};
    const auto does = [&](const std::string& spawn) {
        NoticeMatch match({}, shooter, spawn, corner);
        match.Shoot(shooter + Math::Vec3{0.0F, 1.6F, 3.0F});
        match.Run(static_cast<int>(Ticks(0.2)));
        return match.Doing(match.monster);
    };
    CHECK_MESSAGE(does("blind") == "go", "[mn-blind]");
    CHECK_MESSAGE(does("stalker") == "calm", "[mn-blind] the stalker hears nothing");
    NoticeMatch match({}, From(2.0F, 0.0F), "blind");
    match.Run(static_cast<int>(Ticks(3.0)));
    CHECK_MESSAGE(match.Doing(match.monster) == "wait", "[mn-blind]");
    CHECK_MESSAGE(!match.Mind(match.monster).seesTarget, "[mn-blind] right before it");
}
