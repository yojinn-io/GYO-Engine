// The attacks with landings (world/MonsterStrike.hpp, world/MonsterParts.hpp; pvp-boss declaration 10.1: K1, K4 to K12),
// from outside: where they land, who is struck, which parts a shot meets meanwhile. The kinds are the tests' own, and
// unlike one another: what they do is their files' alone.
#include <doctest/doctest.h>

#include "CarriedTestSupport.hpp"
#include "MonsterTestSupport.hpp"
#include "WorldTestSupport.hpp"

#include "object_fps_pvp/world/Areas.hpp"
#include "object_fps_pvp/world/BodyHistory.hpp"
#include "object_fps_pvp/world/MonsterParts.hpp"
#include "object_fps_pvp/world/MonsterStrike.hpp"

#include "engine/authority/Consistency.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {
using namespace object_fps_pvp::test;
namespace sim = object_fps_pvp::sim;
namespace C = object_fps_pvp::character;

// It stands. Its two fists come down on two players, and its eye opens as they do.
constexpr double kWindup = 1.0, kDrop = 0.25, kRecovery = 1.0, kReturn = 0.5, kOpen = 0.5;
constexpr std::uint32_t kDamage = 10'000;
std::string Pound(const std::string& name, const std::string& landings, const std::string& aim = "turns") {
    return R"({"name": ")" + name + R"(", "damage": 10, "shape": "circle", "radius_metres": 1, "height_metres": 2, "reach_metres": 6, "aim": ")" + aim + R"(", "landings": )" +
           landings + R"(, "windup_seconds": 1, "recovery_seconds": 1, "cooldown_seconds": 2.5, "exposes": {"part": "eye", "seconds": 0.5}, "moves": [
            {"part": "left", "landing": 1, "offset": [0, 1, 0.5], "above_metres": 3, "drop_seconds": 0.25, "return_seconds": 0.5})" +
           (landings == "2" ? R"(, {"part": "right", "landing": 2, "offset": [0, 1, 0], "above_metres": 3, "drop_seconds": 0.25, "return_seconds": 0.5})" : "") + "]}";
}
std::string PounderText(const std::string& attack) {
    return CharacterHead() + R"("body": {"height": 3, "radius": 1, "eye_height": 2}, "attacks": [)" + attack +
           R"(], "health": {"maximum_hp": 1000, "parts": [{"name": "trunk", "permille": 250}, {"name": "left", "permille": 500},
            {"name": "right", "permille": 500}, {"name": "eye", "permille": 2000, "critical": true}]},
        "remains_seconds": 3, "blocks": {"trunk": [1, 1, 1], "left": [1, 1, 1], "right": [1, 1, 1], "eye": [1, 0, 0]}})";
}
const std::string kPounderHits = HitboxHead() + R"("shapes": [
    {"part": "trunk", "kind": "box", "offset": [0, 1.5, 0], "half": [1, 1.5, 1]}, {"part": "left", "kind": "box", "offset": [1.5, 1, 0], "half": [0.3, 0.3, 0.3]},
    {"part": "right", "kind": "box", "offset": [-1.5, 1, 0], "half": [0.3, 0.3, 0.3]}, {"part": "eye", "kind": "box", "offset": [0, 2, 1], "half": [0.3, 0.3, 0.2]}]})";

// Another one altogether: it walks, lunges along a lane at whom it is after, and lashes round it, which bares its tail.
const std::string kCrawler = CharacterHead() + R"("body": {"height": 1, "radius": 0.5, "eye_height": 0.8},
    "movement": {"mode": "walk", "movement_speed": 2.5, "step_height": 0.5, "turn_degrees_per_second": 360}, "attacks": [
        {"name": "lunge", "damage": 20, "shape": "box", "width_metres": 1, "height_metres": 1.5, "reach_metres": 4,
         "windup_seconds": 0.5, "recovery_seconds": 0.5, "cooldown_seconds": 30,
         "moves": [{"part": "tail", "landing": 1, "offset": [0, 0.5, -2], "above_metres": 0, "drop_seconds": 0.25, "return_seconds": 0.25}]},
        {"name": "lash", "damage": 5, "reach_metres": 1, "arc_degrees": 360, "windup_seconds": 0.25, "recovery_seconds": 1, "cooldown_seconds": 1.5,
         "exposes": {"part": "tail", "seconds": 1}}],
    "health": {"maximum_hp": 30, "parts": [{"name": "shell", "permille": 100}, {"name": "tail", "permille": 1000}]},
    "remains_seconds": 1, "blocks": {"shell": [1, 1, 1], "tail": [1, 1, 1]}})";
const std::string kCrawlerHits = HitboxHead() + R"("shapes": [{"part": "shell", "kind": "box", "offset": [0, 0.5, 0], "half": [0.5, 0.5, 0.5]},
    {"part": "tail", "kind": "box", "offset": [0, 1.2, 0], "half": [0.2, 0.2, 0.2]}]})";
const std::string kCrawl = R"({"version": 5, "id": "crawler", "think_seconds": 0.1, "sight": {"zones": [{"degrees": 360, "from_metres": 0, "to_metres": 12}]}, "hearing": 0, "states": [
    {"name": "hunt", "choices": [
        {"name": "lash", "score": 3, "when": [{"is": "target_within", "metres": 0.8}, {"is": "attack_ready", "attack": "lash"}], "do": {"action": "attack", "attack": "lash"}},
        {"name": "lunge", "score": 2, "when": [{"is": "attack_ready", "attack": "lunge"}], "do": {"action": "attack", "attack": "lunge"}},
        {"name": "chase", "score": 1, "when": [{"is": "sees_target"}], "do": {"action": "go", "to": "last_known"}},
        {"name": "wait", "score": 0, "do": {"action": "stand"}}]}]})";
// Stands, and deals its one attack whenever it may (asks: or without asking).
std::string Dealer(const std::string& id, const std::string& attack, const bool asks = true) {
    return R"({"version": 5, "id": ")" + id + R"(", "think_seconds": 0.1, "sight": {"zones": [{"degrees": 360, "from_metres": 0, "to_metres": 20}]}, "hearing": 0, "states": [)" +
           (asks ? R"({"name": "guard", "choices": [{"name": "deal", "score": 1, "when": [{"is": "attack_ready", "attack": ")" + attack +
                       R"("}], "do": {"action": "attack", "attack": ")" + attack + R"("}}, {"name": "wait", "score": 0, "do": {"action": "stand"}}]}]})"
                 : R"({"name": "deal", "do": {"action": "attack", "attack": ")" + attack + R"("}}]})");
}
// A lane as wide as a body, at whom it sees by turns.
const std::string kSweep = R"({"name": "sweep", "damage": 10, "shape": "box", "width_metres": 2, "height_metres": 2, "reach_metres": 5, "aim": "turns",
    "windup_seconds": 1, "recovery_seconds": 1, "cooldown_seconds": 2.5})";
// Before it alone, though it sees all round.
const std::string kSlap = R"({"name": "slap", "damage": 10, "reach_metres": 3, "arc_degrees": 60, "windup_seconds": 1, "recovery_seconds": 1,
    "cooldown_seconds": 2.5})";

const PW::GameContent& Kinds() {
    static const PW::GameContent content = [] {
        const ContentFolder folder;
        folder.Kind("pounder", PounderText(Pound("pound", "2")), kPounderHits);
        folder.Kind("tapper", PounderText(Pound("tap", "1")), kPounderHits);
        folder.Kind("sweeper", PounderText(kSweep), kPounderHits);
        folder.Kind("marker", PounderText(Pound("mark", "1", "target")), kPounderHits);
        folder.Kind("slapper", PounderText(kSlap), kPounderHits);
        folder.Kind("crawler", kCrawler, kCrawlerHits);
        folder.Write("characters/characters.json", R"({"version": 1, "player": "player", "characters": ["player", "pounder", "tapper", "sweeper", "marker", "slapper", "crawler"]})");
        folder.Write("brains/pounder.json", Dealer("pounder", "pound"));
        folder.Write("brains/tapper.json", Dealer("tapper", "tap"));
        folder.Write("brains/eager.json", Dealer("eager", "tap", false));
        folder.Write("brains/sweeper.json", Dealer("sweeper", "sweep"));
        folder.Write("brains/marker.json", Dealer("marker", "mark"));
        folder.Write("brains/slapper.json", Dealer("slapper", "slap"));
        folder.Write("brains/wild.json", Dealer("wild", "slap", false));
        folder.Write("brains/crawler.json", kCrawl);
        folder.Write("brains/brains.json", R"({"version": 1, "brains": ["pounder.json", "tapper.json", "eager.json", "sweeper.json", "marker.json", "slapper.json", "wild.json", "crawler.json"]})");
        for (const auto& [id, character] : std::vector<std::pair<std::string, std::string>>{
                 {"pounder", "pounder"}, {"tapper", "tapper"}, {"eager", "tapper"}, {"sweeper", "sweeper"}, {"marker", "marker"},
                 {"slapper", "slapper"}, {"wild", "slapper"}, {"crawler", "crawler"}}) {
            folder.Write("spawns/" + id + ".json", R"({"version": 3, "id": ")" + id + R"(", "character": ")" + character + R"(", "brain": ")" + id + "\"}");
        }
        folder.Write("spawns/spawns.json", R"({"version": 1, "spawns": ["pounder.json", "tapper.json", "eager.json", "sweeper.json", "marker.json", "slapper.json", "wild.json", "crawler.json"]})");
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
const C::CharacterDefinition& KindNamed(const std::string_view name) {
    const auto& kinds = Kinds().characters.kinds;
    const auto kind = std::find_if(kinds.begin(), kinds.end(), [&](const auto& one) { return one.name == name; });
    REQUIRE(kind != kinds.end());
    return *kind;
}
std::shared_ptr<PW::GameContent> With(const std::string& spawn) { return Furnished(Kinds(), Point(701, spawn, kHome, 0.0F)); }

float Apart(const Math::Vec3& a, const Math::Vec3& b) { return Math::Distance(a, b); }

struct LandingMatch : MindMatch {
    K::EntityId monster = 0;
    // Its shooter stands out of the reach of all but the crawler.
    explicit LandingMatch(const std::string& spawn, std::vector<Math::Aabb> boxes = {}) : MindMatch(With(spawn), std::move(boxes)) { monster = Out(); }
    const PW::MonsterAct& Act() { return *World().Get<PW::MonsterAct>(monster); }
    const C::CharacterDefinition& Kind() { return PW::KindOf(*World().Resource<PW::GameRules>(), *World().Get<PW::CharacterKindId>(monster)); }
    std::uint32_t Lost(const K::EntityId player) { return World().Resource<PW::GameRules>()->characters.Player().stats.maximumHp - Combat(player).hp; }
    std::uint64_t Begins(const double within = 4.0) {
        const std::uint64_t before = Act().since;
        for (std::uint64_t step = 0; step < Ticks(within); ++step) {
            Run(1);
            if (Act().since != before) return Act().since;
        }
        return 0;
    }
    // What a shot of this step's tick meets: from the shooter's eye at a place. (RunTo first: its weapon is ready by then.)
    PW::ShotRecord ShotIn(const std::uint64_t tick, const Math::Vec3& at) {
        const Math::Vec3 eye = Body(shooter).feet + Math::Vec3{0.0F, World().Resource<PW::GameRules>()->characters.Player().bodySize.eyeHeight, 0.0F};
        PW::PlayerInput look = LookFrom(eye, at);
        Steer(shooter, look);
        RunTo(tick - 1);
        look.Press(PW::kPressFire, true);
        Steer(shooter, look);
        Run(1);
        Release(shooter);
        const PW::ShotRecord shot = *World().Get<PW::ShotRecord>(shooter);
        REQUIRE(shot.tick == tick);
        return shot;
    }
};

// Where the middle of the first box of a part is.
Math::Vec3 PartAt(const std::vector<PW::PlacedPart>& parts, const C::CharacterDefinition& kind, const std::string_view name) {
    const auto found = std::find_if(parts.begin(), parts.end(), [&](const PW::PlacedPart& part) { return part.shape.part == kind.parts.Named(name); });
    REQUIRE(found != parts.end());
    return found->shape.a;
}
} // namespace

TEST_CASE("world: landings: they are chosen as the attack begins, on the ground under whom it is aimed at, and stay") {
    LandingMatch match("tapper");
    const K::EntityId prey = match.AddPlayer(Around(4.0F, 20.0F));
    // In the air all the while: its landing is on the ground under it.
    std::uint64_t since = 0;
    Math::Vec3 before{};
    for (int step = 0; step < 60 && since == 0; ++step) {
        match.Put(prey, Around(4.0F, 20.0F) + Math::Vec3{0.0F, 0.8F, 0.0F});
        match.Run(1);
        before = match.Body(prey).feet;
        since = match.Act().since;
    }
    REQUIRE_MESSAGE(since != 0U, "[pb-landing]");
    REQUIRE(match.Act().Landings().size() == 1U);
    const Math::Vec3 landing = match.Act().Landings().front();
    REQUIRE(before.y > 0.3F);
    CHECK_MESSAGE(std::abs(landing.y) < 0.05F, "[pb-landing] on the ground, not at its feet: " << landing.y);
    CHECK_MESSAGE(OverGround(landing, before) < 0.01F, "[pb-landing]");
    match.Put(prey, Around(4.0F, 60.0F));
    match.RunTo(since + Ticks(kWindup) + 2);
    CHECK_MESSAGE(Apart(match.Act().Landings().front(), landing) == 0.0F, "[pb-landing] it does not follow");
    CHECK_MESSAGE(match.Lost(prey) == 0U, "[pb-landing] who left it is not struck");
}

TEST_CASE("world: landings: by turns: each it sees in its reach, one after another, who is gone passed over") {
    LandingMatch match("tapper");
    std::vector<K::EntityId> prey;
    // (With nothing in hand, so that one leaves by itself.)
    for (const float degrees : {0.0F, 70.0F, 140.0F}) prey.push_back(match.AddPlayer(Around(4.0F, degrees), 0.0F, {}));
    for (const K::EntityId id : prey) match.World().GetMut<PW::PlayerCombat>(id)->hp = 1'000'000;
    const auto aimed = [&]() -> std::size_t {
        REQUIRE(match.Begins() != 0U);
        REQUIRE(match.Act().Landings().size() == 1U);
        for (std::size_t i = 0; i < prey.size(); ++i) {
            if (match.World().Alive(prey[i]) && OverGround(match.Act().Landings().front(), match.Body(prey[i]).feet) < 0.01F) return i;
        }
        return prey.size();
    };
    for (const std::size_t next : {0U, 1U, 2U, 0U}) CHECK_MESSAGE(aimed() == next, "[pb-turns]");
    match.Kill(prey[1]);
    for (const std::size_t next : {2U, 0U, 2U}) CHECK_MESSAGE(aimed() == next, "[pb-turns] the dead one passed over");
    match.Put(prey[2], kAway);
    for (const std::size_t next : {0U, 0U}) CHECK_MESSAGE(aimed() == next, "[pb-turns] one out of its reach too");
    match.Put(prey[2], Around(4.0F, 140.0F));
    CHECK_MESSAGE(aimed() == 2U, "[pb-turns] back again");
    // Whom it aimed at last leaves the match: it goes on from there.
    match.World().Despawn(prey[2]);
    prey.push_back(match.AddPlayer(Around(4.0F, 200.0F), 0.0F, {}));
    for (const std::size_t next : {3U, 0U, 3U}) CHECK_MESSAGE(aimed() == next, "[pb-turns] the one who left passed over");
}

TEST_CASE("world: landings: at its target: another it could strike better is no reason to begin, nor where it goes") {
    // Whom it is after, first out of the attack's way (beyond the circle's reach, beside the arc), then in it.
    struct Case {
        const char* spawn;
        Math::Vec3 out, in;
    };
    for (const Case& one : {Case{"marker", Around(9.0F, 90.0F), Around(4.0F, 90.0F)}, Case{"slapper", Around(3.0F, 90.0F), Around(3.0F, 0.0F)},
                            Case{"wild", Around(3.0F, 90.0F), Around(3.0F, 0.0F)}}) {
        CAPTURE(one.spawn);
        LandingMatch match(one.spawn);
        // The other has the lower id: the first of those it sees.
        const K::EntityId other = match.AddPlayer(kAway);
        const K::EntityId prey = match.AddPlayer(one.out);
        CHECK_MESSAGE(match.Begins(1.0) == 0U, "[pb-target] nobody to aim at");
        match.Put(other, Around(2.0F, 0.0F));
        CHECK_MESSAGE(match.Begins(1.0) == 0U, "[pb-target] the other alone");
        REQUIRE(match.Mind(match.monster).target == prey);
        match.Put(prey, one.in);
        REQUIRE_MESSAGE(match.Begins(1.0) != 0U, "[pb-target]");
        if (std::string_view(one.spawn) != "marker") continue;
        REQUIRE(match.Act().Landings().size() == 1U);
        CHECK_MESSAGE(OverGround(match.Act().Landings().front(), one.in) < 0.01F, "[pb-target] at the one it is after");
    }
}

TEST_CASE("world: landings: one for each of two; of one alone there is one, and the other part stays") {
    for (const int players : {2, 1, 3}) {
        CAPTURE(players);
        LandingMatch match("pounder");
        std::vector<Math::Vec3> at;
        for (int i = 0; i < players; ++i) {
            at.push_back(Around(4.0F, 60.0F * static_cast<float>(i)));
            match.AddPlayer(at.back());
        }
        const std::uint64_t since = match.Begins();
        REQUIRE(since != 0U);
        const auto landings = match.Act().Landings();
        REQUIRE_MESSAGE(landings.size() == static_cast<std::size_t>(std::min(players, 2)), "[pb-count]");
        for (std::size_t i = 0; i < landings.size(); ++i) CHECK_MESSAGE(OverGround(landings[i], at[i]) < 0.01F, "[pb-count]");
        const auto placed = PW::PlaceParts(match.Kind(), kHome, 0.0F, {match.Act(), since + Ticks(kWindup), static_cast<std::uint64_t>(kStep), std::nullopt});
        const float moved = Apart(PartAt(placed, match.Kind(), "right"), kHome + Math::Vec3{-1.5F, 1.0F, 0.0F});
        if (players > 1) {
            CHECK_MESSAGE(moved > 1.0F, "[pb-count] " << moved);
        } else {
            CHECK_MESSAGE(moved < 1e-4F, "[pb-count] it stays: " << moved);
        }
        CHECK_MESSAGE(Apart(PartAt(placed, match.Kind(), "left"), kHome + Math::Vec3{1.5F, 1.0F, 0.0F}) > 1.0F, "[pb-count]");
    }
}

TEST_CASE("world: landings: nobody in its reach: it does not begin, though its brain would not ask") {
    for (const char* spawn : {"tapper", "eager", "sweeper"}) {
        CAPTURE(spawn);
        LandingMatch match(spawn);
        const float reach = 1.0F + (std::string_view(spawn) == "sweeper" ? 5.0F : 6.0F);
        const K::EntityId prey = match.AddPlayer(Around(reach + 0.05F, 90.0F));
        CHECK_MESSAGE(match.Begins(3.0) == 0U, "[pb-reach]");
        CHECK_MESSAGE(match.Mind(match.monster).seesTarget, "[pb-reach] it sees it all the same");
        match.Put(prey, Around(reach - 0.05F, 90.0F));
        CHECK_MESSAGE(match.Begins(1.0) != 0U, "[pb-reach]");
    }
}

TEST_CASE("world: landings: a brain that asks is told an attack is ready in the very step its cooldown is over") {
    LandingMatch match("tapper");
    match.AddPlayer(Around(4.0F, 0.0F));
    const std::uint64_t since = match.Begins();
    REQUIRE(since != 0U);
    // It began in a thought: so many thoughts later is another one, over the attack.
    const std::uint64_t ready = since + 24 * Ticks(0.1);
    REQUIRE(ready > since + Ticks(kWindup) + Ticks(kRecovery));
    match.World().GetMut<PW::MonsterBrain>(match.monster)->attackReady.at(0) = ready;
    CHECK_MESSAGE(match.Begins() == ready, "[pb-ready-over]");
}

TEST_CASE("world: landings: a circle strikes whose feet are in it, all of them, each once; not over it, nor behind a wall") {
    const auto lost = [](const std::string& spawn, const std::vector<Math::Vec3>& first, const std::vector<Math::Vec3>& then, std::vector<Math::Aabb> boxes = {}) {
        LandingMatch match(spawn, std::move(boxes));
        std::vector<K::EntityId> players;
        for (const Math::Vec3& at : first) players.push_back(match.AddPlayer(at));
        const std::uint64_t since = match.Begins();
        REQUIRE(since != 0U);
        match.RunTo(since + Ticks(kWindup) - 1);
        for (std::size_t i = 0; i < players.size(); ++i) match.Put(players[i], then[i]);
        std::vector<std::uint32_t> all;
        for (const K::EntityId id : players) CHECK_MESSAGE(match.Lost(id) == 0U, "[pb-circle-time] told, not dealt");
        match.RunTo(since + Ticks(kWindup) + 4);
        for (const K::EntityId id : players) all.push_back(match.Lost(id));
        return all;
    };
    using Losses = std::vector<std::uint32_t>;
    const Math::Vec3 at = Around(4.0F, 0.0F);
    const auto beside = [&](const float metres) { return at + Math::Vec3{metres, 0.0F, 0.0F}; };
    CHECK_MESSAGE(lost("tapper", {at}, {beside(0.99F)}) == Losses{kDamage}, "[pb-circle-edge]");
    CHECK_MESSAGE(lost("tapper", {at}, {beside(1.01F)}) == Losses{0}, "[pb-circle-edge]");
    CHECK_MESSAGE(lost("tapper", {at}, {at + Math::Vec3{0.0F, 2.5F, 0.0F}}) == Losses{0}, "[pb-circle-over]");
    // Two circles over one another, both in both.
    CHECK_MESSAGE(lost("pounder", {at, beside(0.6F)}, {at, beside(0.6F)}) == (Losses{kDamage, kDamage}), "[pb-circle-once]");
    // Whom it was not aimed at too.
    CHECK_MESSAGE(lost("tapper", {at, beside(3.0F)}, {at, beside(0.7F)}) == (Losses{kDamage, kDamage}), "[pb-circle-all]");
    // A wall between its middle and the player, none between the monster and either.
    const std::vector<Math::Aabb> wall{{{at.x + 0.3F, 0.0F, 6.5F}, {at.x + 0.4F, 3.0F, 9.5F}}};
    CHECK_MESSAGE(lost("tapper", {at}, {beside(0.8F)}, wall) == Losses{0}, "[pb-circle-wall]");
    CHECK_MESSAGE(lost("tapper", {at}, {beside(-0.8F)}, wall) == Losses{kDamage}, "[pb-circle-wall] on its side of it");
}

TEST_CASE("world: landings: a box strikes along its way, whoever is in it, and is stopped by a wall") {
    const auto lost = [](const Math::Vec3& first, const Math::Vec3& then, std::vector<Math::Aabb> boxes = {}) {
        LandingMatch match("sweeper", std::move(boxes));
        const K::EntityId prey = match.AddPlayer(first);
        const std::uint64_t since = match.Begins();
        REQUIRE(since != 0U);
        match.RunTo(since + Ticks(kWindup) - 1);
        match.Put(prey, then);
        match.RunTo(since + Ticks(kWindup) + 4);
        return match.Lost(prey);
    };
    // Aimed to its side: the way it is turned does not matter.
    const Math::Vec3 at = Around(3.0F, 90.0F);
    CHECK_MESSAGE(lost(at, at) == kDamage, "[pb-box]");
    CHECK_MESSAGE(lost(at, Around(5.9F, 90.0F)) == kDamage, "[pb-box] to its end");
    CHECK_MESSAGE(lost(at, Around(6.1F, 90.0F)) == 0U, "[pb-box]");
    CHECK_MESSAGE(lost(at, at + Math::Vec3{0.0F, 0.0F, 0.95F}) == kDamage, "[pb-box]");
    CHECK_MESSAGE(lost(at, at + Math::Vec3{0.0F, 0.0F, 1.05F}) == 0U, "[pb-box]");
    CHECK_MESSAGE(lost(at, Around(2.0F, -90.0F)) == 0U, "[pb-box] behind it");
    CHECK_MESSAGE(lost(Around(5.95F, 90.0F), Around(5.95F, 90.0F)) == kDamage, "[pb-box-farthest] who stays is struck, as far as it reaches");
    // It sees over the wall (eyes at 2 m and 1.6 m), and does not strike through it.
    const std::vector<Math::Aabb> wall{{{9.0F, 0.0F, 3.0F}, {9.1F, 1.5F, 5.0F}}};
    LandingMatch match("sweeper", wall);
    match.AddPlayer(Around(5.0F, 90.0F));
    CHECK_MESSAGE(match.Begins(3.0) == 0U, "[pb-box-wall]");
    CHECK_MESSAGE(match.Mind(match.monster).seesTarget, "[pb-box-wall] though it sees it");
    CHECK_MESSAGE(lost(at, Around(5.0F, 90.0F), wall) == 0U, "[pb-box-wall]");
}

TEST_CASE("world: landings: dead before its strike it strikes nobody") {
    LandingMatch match("tapper");
    const K::EntityId prey = match.AddPlayer(Around(4.0F, 0.0F));
    const std::uint64_t since = match.Begins();
    REQUIRE(since != 0U);
    match.RunTo(since + Ticks(kWindup) - 2);
    *match.World().GetMut<PW::MonsterHealth>(match.monster) = PW::MonsterHealth{.hp = 0, .deathTick = TickOf(match.World()), .killer = match.shooter};
    match.Run(10);
    CHECK_MESSAGE(match.Lost(prey) == 0U, "[pb-dead]");
}

TEST_CASE("world: parts: of one that does nothing they are placed as ever, what an attack exposes covered") {
    for (const char* name : {"pounder", "sweeper", "crawler"}) {
        CAPTURE(name);
        const C::CharacterDefinition& kind = KindNamed(name);
        const Math::Vec3 feet{3.0F, 0.5F, -2.0F};
        const auto plain = C::PlaceHitShapes(kind.hitShapes, nullptr, feet, 0.7F);
        // None yet, and one long over.
        for (const PW::MonsterAct& act : {PW::MonsterAct{}, PW::MonsterAct{0, 5, 1, {Math::Vec3{9.0F, 0.0F, 9.0F}}}}) {
            const auto placed = PW::PlaceParts(kind, feet, 0.7F, {act, 100'000, static_cast<std::uint64_t>(kStep), std::nullopt});
            REQUIRE(placed.size() == plain.size());
            for (std::size_t i = 0; i < plain.size(); ++i) {
                CHECK_MESSAGE(placed[i].shape.part == plain[i].part, "[pb-parts-rest]");
                CHECK_MESSAGE(Apart(placed[i].shape.a, plain[i].a) == 0.0F, "[pb-parts-rest]");
                CHECK_MESSAGE(Apart(placed[i].shape.b, plain[i].b) == 0.0F, "[pb-parts-rest]");
                REQUIRE((placed[i].shape.box && plain[i].box));
                CHECK_MESSAGE(Apart(placed[i].shape.box->half, plain[i].box->half) == 0.0F, "[pb-parts-rest]");
                const Math::Quaternion &turned = placed[i].shape.box->rotation, &as = plain[i].box->rotation;
                CHECK_MESSAGE((turned.x == as.x && turned.y == as.y && turned.z == as.z && turned.w == as.w), "[pb-parts-rest]");
                const std::string& part = kind.parts.Find(plain[i].part)->name;
                const bool weak = (std::string_view(name) == "pounder" && part == "eye") || (std::string_view(name) == "crawler" && part == "tail");
                CHECK_MESSAGE(placed[i].covered == weak, "[pb-parts-covered] " << part);
            }
        }
    }
}

TEST_CASE("world: parts: one goes over its landing in the windup, down as it strikes, and back; cut short it stays") {
    const C::CharacterDefinition& kind = KindNamed("tapper");
    const Math::Vec3 feet{2.0F, 1.0F, 3.0F}, landing{2.0F, 1.0F, 8.0F};
    const float yaw = kHalfTurn / 2.0F;
    constexpr std::uint64_t kSince = 1000;
    const std::uint64_t strike = kSince + Ticks(kWindup), drops = strike - Ticks(kDrop), over = strike + Ticks(kRecovery), returns = over - Ticks(kReturn);
    PW::MonsterAct act{0, kSince, 1, {landing}};
    const auto placed = [&](const std::uint64_t tick, const std::optional<std::uint64_t> stopped = std::nullopt) {
        return PW::PlaceParts(kind, feet, yaw, {act, tick, static_cast<std::uint64_t>(kStep), stopped});
    };
    const auto left = [&](const std::uint64_t tick, const std::optional<std::uint64_t> stopped = std::nullopt) { return PartAt(placed(tick, stopped), kind, "left"); };
    // (Turned a quarter: its +X is the world's -Z.)
    const Math::Vec3 home{2.0F, 2.0F, 1.5F};
    // The offset turns with the way to the landing, not with the body: half a metre farther out.
    const Math::Vec3 down{2.0F, 2.0F, 8.5F}, above = down + Math::Vec3{0.0F, 3.0F, 0.0F};
    CHECK_MESSAGE(Apart(left(kSince), home) < 1e-4F, "[pb-move]");
    CHECK_MESSAGE(Apart(left(drops), above) < 1e-4F, "[pb-move] over it");
    CHECK_MESSAGE(Apart(left(strike), down) < 1e-4F, "[pb-move] on it as it strikes");
    CHECK_MESSAGE(Apart(left(returns), down) < 1e-4F, "[pb-move]");
    CHECK_MESSAGE(Apart(left(over), home) < 1e-4F, "[pb-move] back");
    // Both its ends: a box's are one.
    for (const std::uint64_t tick : {drops, strike}) {
        for (const PW::PlacedPart& part : placed(tick)) CHECK_MESSAGE(Apart(part.shape.a, part.shape.b) == 0.0F, "[pb-move-ends]");
    }
    // Without a jump: no step takes it farther than a fast fist goes.
    for (std::uint64_t tick = kSince; tick < over; ++tick) {
        if (Apart(left(tick), left(tick + 1)) > 0.5F) CHECK_MESSAGE(false, "[pb-move-smooth] at " << tick - kSince);
    }
    const Math::Vec3 half = left(kSince + (drops - kSince) / 2);
    CHECK_MESSAGE(Apart(half, (home + above) * 0.5F) < 0.2F, "[pb-move-smooth] half the way at half the time");
    // The others do not move.
    for (const char* part : {"trunk", "right", "eye"}) CHECK_MESSAGE(Apart(PartAt(placed(strike), kind, part), PartAt(placed(kSince - 1), kind, part)) == 0.0F, "[pb-move]");
    // Open from the strike on, for so long.
    const auto open = [&](const std::uint64_t tick, const std::optional<std::uint64_t> stopped = std::nullopt) { return !placed(tick, stopped).back().covered; };
    const std::uint64_t closes = strike + Ticks(kOpen);
    CHECK_MESSAGE(!open(strike - 1), "[pb-open]");
    CHECK_MESSAGE(open(strike), "[pb-open]");
    CHECK_MESSAGE(open(closes - 1), "[pb-open]");
    CHECK_MESSAGE(!open(closes), "[pb-open]");
    // Cut short.
    const std::uint64_t cut = drops + 5;
    CHECK_MESSAGE(Apart(left(over + 500, cut), left(cut)) == 0.0F, "[pb-cut] it stays where it was");
    CHECK_MESSAGE(Apart(left(cut - 1, cut), left(cut - 1)) == 0.0F, "[pb-cut] not before");
    CHECK_MESSAGE(!open(strike + 1, strike + 1), "[pb-cut] nothing is open from then on");
    CHECK_MESSAGE(open(strike, strike + 1), "[pb-cut]");
    CHECK_MESSAGE(PW::MomentOf(act, PW::MonsterHealth{.hp = 0, .deathTick = 77, .killer = 0}, 80, 1).stopped == 77U, "[pb-cut] its death");
    CHECK_MESSAGE(!PW::MomentOf(act, PW::MonsterHealth{.hp = 1, .deathTick = 0, .killer = 0}, 80, 1).stopped, "[pb-cut]");
}

TEST_CASE("world: parts: a shot goes through what is covered to what is behind, and meets a part where it has gone") {
    LandingMatch match("tapper");
    const K::EntityId prey = match.AddPlayer(Around(4.0F, 90.0F));
    match.Put(match.shooter, {5.0F, 0.0F, 13.0F});
    const C::CharacterDefinition& kind = match.Kind();
    const Math::Vec3 eye = kHome + Math::Vec3{0.0F, 2.0F, 1.1F};
    const auto part = [&](const PW::ShotRecord& shot) {
        REQUIRE(shot.target == match.monster);
        return kind.parts.Find(shot.part)->name;
    };
    std::uint64_t since = match.Begins();
    REQUIRE(since != 0U);
    match.Put(prey, kAway);
    const PW::ShotRecord covered = match.ShotIn(since + Ticks(kWindup) - 1, eye);
    CHECK_MESSAGE(part(covered) == "trunk", "[pb-shot]");
    const PW::ShotRecord open = match.ShotIn(since + Ticks(kWindup) + Ticks(kOpen) - 1, eye);
    CHECK_MESSAGE(part(open) == "eye", "[pb-shot]");
    CHECK_MESSAGE(open.damage == 8 * covered.damage, "[pb-shot] twice, and a quarter: " << open.damage << " and " << covered.damage);
    // The fist, metres from the body and from the capsule around it.
    match.Put(prey, Around(4.0F, 90.0F));
    since = match.Begins();
    REQUIRE(since != 0U);
    match.Put(prey, kAway);
    const Math::Vec3 fist = Around(4.5F, 90.0F) + Math::Vec3{0.0F, 1.0F, 0.0F};
    CHECK_MESSAGE(part(match.ShotIn(since + Ticks(kWindup), fist)) == "left", "[pb-shot-away]");
    // Back at its place, and nothing where it was.
    match.RunTo(since + Ticks(kWindup) + Ticks(kRecovery));
    match.Disarm(match.monster);
    CHECK_MESSAGE(match.Fire(fist).target != match.monster, "[pb-shot-away]");
}

// A Client draws the monster's body where it was a while ago, and what its attack does at the step its own player is
// predicted at. So a shot meets the body its shooter saw, with the parts of the shot's own step (pvp-lag-compensation
// declaration 3.2).
TEST_CASE("world: parts: a shot at a body seen a while ago meets what is exposed in the shot's own step, not what was then") {
    LandingMatch match("tapper");
    const K::EntityId prey = match.AddPlayer(Around(4.0F, 90.0F));
    match.Put(match.shooter, {5.0F, 0.0F, 13.0F});
    const Math::Vec3 eye = kHome + Math::Vec3{0.0F, 2.0F, 1.1F};
    const std::uint64_t since = match.Begins();
    REQUIRE(since != 0U);
    match.Put(prey, kAway);
    constexpr std::uint64_t kBack = 10;
    match.World().SetResource(PW::BodyHistory(2.0 * kBack));
    // The part met in a step at the eye as it was ten steps before. It has gone aside and turned its back since: judged
    // where it is now a shot meets nothing, and turned as it is now, no eye.
    const auto met = [&](const std::uint64_t tick) {
        const auto stand = [&](const Math::Vec3& feet, const float yaw) {
            PW::MonsterBody& body = *match.World().GetMut<PW::MonsterBody>(match.monster);
            body.feet = feet;
            body.yaw = yaw;
        };
        stand(kHome, 0.0F);
        match.RunTo(tick - kBack + 1);
        stand(kHome + Math::Vec3{3.0F, 0.0F, 0.0F}, kHalfTurn);
        match.RunTo(tick - 1);
        const PW::ShotRecord shot = match.FireSeeing(match.shooter, eye, static_cast<double>(tick - kBack));
        match.Release(match.shooter);
        REQUIRE(shot.tick == tick);
        return shot.target == match.monster ? match.Kind().parts.Find(shot.part)->name : std::string("nothing");
    };
    const std::uint64_t opens = since + Ticks(kWindup), covers = opens + Ticks(kOpen);
    CHECK_MESSAGE(met(opens) == "eye", "[pvp-lag-exposed] open on the shooter's screen, though covered when the body was there");
    CHECK_MESSAGE(met(covers) == "trunk", "[pvp-lag-covered] covered again, though open when the body was there");
}

TEST_CASE("world: landings: another kind is data alone: it walks, lunges, bares another part, and dies of it") {
    LandingMatch match("crawler");
    const K::EntityId prey = match.AddPlayer(Around(8.0F, 0.0F));
    match.World().GetMut<PW::PlayerCombat>(prey)->hp = 1'000'000;
    const auto deals = [&] { return match.Kind().attacks.at(match.Act().attack).name; };
    std::uint64_t since = match.Begins(8.0);
    REQUIRE(since != 0U);
    CHECK_MESSAGE(deals() == "lunge", "[pb-other]");
    CHECK_MESSAGE(OverGround(match.Stood(match.monster).feet, kHome) > 1.0F, "[pb-other] it has come nearer");
    CHECK_MESSAGE(match.Act().Landings().size() == 1U, "[pb-other]");
    match.RunTo(since + Ticks(0.5) + 1);
    CHECK_MESSAGE(match.Combat(prey).hp == 1'000'000U - 20'000U, "[pb-other]");
    since = match.Begins(8.0);
    REQUIRE(since != 0U);
    CHECK_MESSAGE(deals() == "lash", "[pb-other]");
    CHECK_MESSAGE(match.Act().Landings().empty(), "[pb-other] an arc has none");
    // The part it bares, struck through the game's own shots until it is dead.
    const Math::Vec3 tail = match.Stood(match.monster).feet + Math::Vec3{0.0F, 1.2F, 0.0F};
    match.Put(match.shooter, match.Stood(match.monster).feet + Math::Vec3{4.0F, 0.0F, 0.0F});
    match.World().GetMut<PW::MonsterHealth>(match.monster)->hp = 1;
    const PW::ShotRecord shot = match.ShotIn(since + Ticks(0.25) + 5, tail);
    CHECK_MESSAGE(shot.target == match.monster, "[pb-other]");
    CHECK_MESSAGE(match.Kind().parts.Find(shot.part)->name == "tail", "[pb-other]");
    CHECK_MESSAGE(!match.Health(match.monster).Alive(), "[pb-other]");
}

TEST_CASE("world: landings: another kind, in an area: it comes for whom it sees there, to its edge, and never out of it") {
    const PW::Area room{kHome, 0.0F, {8.0F, 4.0F, 8.0F}};
    MindMatch match(Furnished(Kinds(), Point(701, "crawler", kHome, 0.0F) + R"(, {"id": 1101, "set": "areas", "data": {"at": [5, 0, 4], "yaw": 0, "size": [8, 4, 8]}})"), {});
    const K::EntityId monster = match.Out();
    match.Disarm(monster);
    // Half a metre out of it, then a hand's breadth in it, and well away.
    const K::EntityId prey = match.AddPlayer({5.0F, 0.0F, 8.5F});
    float farthest = 0.0F;
    const auto stays = [&](const double seconds) {
        for (std::uint64_t step = 0; step < Ticks(seconds); ++step) {
            match.Run(1);
            farthest = std::max(farthest, OverGround(match.Stood(monster).feet, kHome));
            if (!room.Holds(match.Stood(monster).feet)) return false;
        }
        return true;
    };
    CHECK_MESSAGE(stays(2.0), "[boss-area-walks]");
    CHECK_MESSAGE(farthest < 0.01F, "[boss-area-walks] nobody outside draws it");
    match.Put(prey, {5.0F, 0.0F, 7.9F});
    CHECK_MESSAGE(stays(3.0), "[boss-area-walks]");
    CHECK_MESSAGE(farthest > 2.0F, "[boss-area-walks] it comes: " << farthest);
    match.Put(prey, {5.0F, 0.0F, 12.0F});
    CHECK_MESSAGE(stays(3.0), "[boss-area-walks] it does not follow out");
}

TEST_CASE("world: landings: a Local World's monster lands on its player, and its parts go there") {
    auto product = BuildLocal(0, 9, {}, Furnished(Kinds(), Point(701, "tapper", {5.0F, 0.0F, 10.0F}, kHalfTurn)));
    K::World& world = GameWorld(*product);
    // (The game begins once its player is ready.)
    PW::PlayerInput ready{.present = 1};
    ready.Hold(PW::kHoldReady, true);
    const auto step = [&] {
        if (const K::EntityId player = PlayerOf(world, 9)) world.Insert(player, ready);
        REQUIRE(static_cast<bool>(product->RunFrame()));
    };
    step();
    REQUIRE(world.Keys<PW::MonsterBody>().size() == 1U);
    const K::EntityId monster = world.Keys<PW::MonsterBody>().front();
    const auto act = [&] { return *world.Get<PW::MonsterAct>(monster); };
    for (int i = 0; i < 64 * 5 && act().since == 0; ++i) step();
    const std::uint64_t since = act().since;
    REQUIRE_MESSAGE(since != 0U, "[pb-local]");
    const K::EntityId player = PlayerOf(world, 9);
    REQUIRE(act().Landings().size() == 1U);
    const Math::Vec3 landing = act().Landings().front();
    CHECK_MESSAGE(OverGround(landing, world.Get<PW::PlayerBody>(player)->feet) < 0.01F, "[pb-local]");
    const std::uint32_t whole = world.Get<PW::PlayerCombat>(player)->hp;
    const std::uint64_t strike = since + Ticks(kWindup);
    while (TickOf(world) < strike) step();
    CHECK_MESSAGE(whole - world.Get<PW::PlayerCombat>(player)->hp == kDamage, "[pb-local]");
    const PW::MonsterBody& body = *world.Get<PW::MonsterBody>(monster);
    const auto placed = PW::PlaceParts(KindNamed("tapper"), body.feet, body.yaw,
                                       PW::MomentOf(act(), *world.Get<PW::MonsterHealth>(monster), strike, static_cast<std::uint64_t>(kStep)));
    CHECK_MESSAGE(std::abs(Apart(PartAt(placed, KindNamed("tapper"), "left"), landing) - std::hypot(1.0F, 0.5F)) < 1e-3F, "[pb-local] its fist on it");
    CHECK_MESSAGE(!placed.back().covered, "[pb-local] its eye open");
}

TEST_CASE("world: landings: on the wire they come back as they were; more than there may be, or fewer than it says, are refused") {
    // As the codec writes one: so many landings said, so many there.
    const auto read = [](const std::uint8_t said, const std::size_t there, PW::MonsterAct& back) {
        std::vector<std::byte> bytes;
        N::NetWriter writer(bytes);
        writer.Value(std::uint8_t{1});
        writer.Value(std::uint64_t{70});
        writer.Value(said);
        for (std::size_t i = 0; i < 3 * there; ++i) writer.Value(static_cast<float>(i));
        N::NetReader reader(bytes);
        return PW::MonsterActCodec().decode(reader, back) && reader.Remaining() == 0;
    };
    const PW::MonsterAct full{1, 70, 4, {Math::Vec3{0.0F, 1.0F, 2.0F}, Math::Vec3{3.0F, 4.0F, 5.0F}, Math::Vec3{6.0F, 7.0F, 8.0F}, Math::Vec3{9.0F, 10.0F, 11.0F}}};
    for (const PW::MonsterAct& act : {PW::MonsterAct{}, full}) {
        PW::MonsterAct back;
        CHECK_MESSAGE((RoundTrip(PW::MonsterActCodec(), act, back) && back == act), "[pb-wire]");
    }
    PW::MonsterAct back;
    CHECK_MESSAGE((read(4, 4, back) && back == full), "[pb-wire]");
    CHECK_MESSAGE(!read(5, 5, back), "[pb-wire-refused]");
    CHECK_MESSAGE(!read(255, 255, back), "[pb-wire-refused]");
    CHECK_MESSAGE(!read(2, 1, back), "[pb-wire-refused] cut short");
}

TEST_CASE("world: landings: two Clients, and a third that comes in the middle, place each part as the Match does, of a dead one too") {
    const auto content = Furnished(Kinds(), Point(701, "pounder", {8.0F, 0.0F, 8.5F}, 0.5F));
    Session session(3, 4, 0, content, {}, 60, std::nullopt, content, Survival());
    auto late = std::move(session.clients[2]);
    session.Frames(90);
    K::World& match = session.Match();
    const K::EntityId monster = match.Get<PW::MonsterSlot>(PW::SceneEntity(701))->monster;
    // Whoever it may be aimed at stands by it.
    const auto gather = [&] {
        for (const std::uint64_t user : {1U, 2U}) match.GetMut<PW::PlayerBody>(PlayerOf(match, user))->feet = {user == 1 ? 12.0F : 4.0F, 0.0F, 8.5F};
    };
    const auto act = [&](K::World& world) { return *world.Get<PW::MonsterAct>(monster); };
    for (int frame = 0; frame < 900 && act(match).since == 0; ++frame) {
        gather();
        session.Frame();
    }
    REQUIRE_MESSAGE(act(match).since != 0U, "[pb-clients]");
    session.clients[2] = std::move(late);
    const C::CharacterDefinition& kind = KindNamed("pounder");
    const auto same = [&](const std::uint64_t tick, const std::string& when) {
        const auto parts = [&](K::World& world) {
            const PW::MonsterBody& body = *world.Get<PW::MonsterBody>(monster);
            return PW::PlaceParts(kind, body.feet, body.yaw,
                                  PW::MomentOf(act(world), *world.Get<PW::MonsterHealth>(monster), tick, static_cast<std::uint64_t>(kStep)));
        };
        const auto wanted = parts(match);
        for (std::size_t client = 0; client < 3; ++client) {
            CAPTURE(client);
            CAPTURE(when);
            K::World& seen = session.Client(client);
            REQUIRE_MESSAGE(seen.Get<PW::MonsterAct>(monster) != nullptr, "[pb-clients]");
            CHECK_MESSAGE(act(seen) == act(match), "[pb-clients] its landings with it");
            const auto got = parts(seen);
            REQUIRE(got.size() == wanted.size());
            for (std::size_t i = 0; i < got.size(); ++i) {
                CHECK_MESSAGE(Apart(got[i].shape.a, wanted[i].shape.a) == 0.0F, "[pb-clients]");
                CHECK_MESSAGE(got[i].covered == wanted[i].covered, "[pb-clients]");
            }
        }
    };
    bool compared = false;
    for (int frame = 0; frame < 2400 && !compared; ++frame) {
        for (const std::uint64_t user : {1U, 2U}) {
            if (const K::EntityId player = PlayerOf(match, user); player != 0) match.GetMut<PW::PlayerCombat>(player)->hp = 100'000;
        }
        session.Frame();
        if (PlayerOf(match, 3) == 0 || session.Client(2).Get<PW::MonsterAct>(monster) == nullptr) continue;
        if (TickOf(match) != act(match).since + Ticks(kWindup) - 2) continue;
        REQUIRE_MESSAGE(!act(match).Landings().empty(), "[pb-clients]");
        same(act(match).since + Ticks(kWindup), "striking");
        compared = true;
    }
    REQUIRE_MESSAGE(compared, "[pb-clients] an attack with all three there");
    *match.GetMut<PW::MonsterHealth>(monster) = PW::MonsterHealth{.hp = 0, .deathTick = TickOf(match), .killer = 0};
    session.Frames(20);
    REQUIRE(match.Alive(monster));
    same(TickOf(match), "dead");
}

TEST_CASE("world: landings: the same players, the same steps: the same Match, twice") {
    const auto run = [] {
        LandingMatch match("pounder");
        for (const float degrees : {0.0F, 80.0F, 170.0F}) match.AddPlayer(Around(4.0F, degrees));
        std::vector<std::uint64_t> digests;
        for (int i = 0; i < 400; ++i) {
            match.Run(1);
            const auto digest = GYO::Engine::Authority::Digest(match.World());
            REQUIRE(static_cast<bool>(digest));
            digests.push_back(*digest);
        }
        REQUIRE(match.Act().since != 0U);
        return digests;
    };
    CHECK_MESSAGE(run() == run(), "[pb-same]");
    // Whom it aimed at last decides whom it aims at next: two ends that differ in it differ.
    LandingMatch match("pounder");
    const auto digest = [&] {
        const auto of = GYO::Engine::Authority::Digest(match.World());
        REQUIRE(static_cast<bool>(of));
        return *of;
    };
    const std::uint64_t before = digest();
    match.World().GetMut<PW::MonsterBrain>(match.monster)->lastAimed += 1;
    CHECK_MESSAGE(digest() != before, "[pb-same] whom it aimed at last");
}
