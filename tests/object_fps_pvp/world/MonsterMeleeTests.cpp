// What the two shipped brains that strike with the body alone make of a Match (assets' brains/leaper.json, crusher.json;
// pvp-monster-melee-brains declaration 6.1: B1 to B7, B9), from outside: whom they catch, where they go once they have lost
// him, and that they get stuck nowhere. Their characters are the tests' own, as large and as fast as the declaration says.
#include <doctest/doctest.h>

#include "MonsterStuckSupport.hpp"
#include "MonsterTestSupport.hpp"
#include "MonsterWayTestSupport.hpp"
#include "WorldTestSupport.hpp"

#include "object_fps_pvp/sim/Brain.hpp"
#include "object_fps_pvp/sim/GroundDirection.hpp"
#include "object_fps_pvp/sim/Moods.hpp"
#include "object_fps_pvp/sim/SplitMix64.hpp"
#include "object_fps_pvp/world/MonsterMind.hpp"
#include "object_fps_pvp/world/MonsterStrike.hpp"
#include "object_fps_pvp/world/WalkableGround.hpp"

#include "engine/math/scalar/Angle.hpp"
#include "engine/navigation/NavMesh.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

namespace {
using namespace object_fps_pvp::test;
namespace sim = object_fps_pvp::sim;
namespace Nav = GYO::Engine::Navigation;

// How fast a player walks (characters/player/character.json).
constexpr float kPlayerWalks = 4.5F;
// How much later than its time is over it may turn to something else: at its next thought.
const std::uint64_t kThought = Ticks(0.1) + 1;

// body, movement and attacks: what differs between the two.
std::string KindText(const std::string& own, const std::string& moods) {
    return CharacterHead() + own + R"(, "health": {"maximum_hp": 1000, "parts": [{"name": "body", "permille": 1000}]},
        "remains_seconds": 5, "blocks": {"body": [1, 1, 1]}, "moods": [)" + moods + "]}";
}
const std::string kLeaper = KindText(R"("body": {"height": 1.5, "radius": 0.5, "eye_height": 1.1},
    "movement": {"mode": "walk", "movement_speed": 3.0, "step_height": 0.5, "turn_degrees_per_second": 240},
    "attacks": [{"name": "swipe", "damage": 15, "reach_metres": 1, "arc_degrees": 60, "windup_seconds": 0.8, "recovery_seconds": 0.5, "cooldown_seconds": 2}])",
                                     R"("calm", "wary", "search", "hunt", "sniff")");
const std::string kCrusher = KindText(R"("body": {"height": 3.5, "radius": 1.0, "eye_height": 3.3},
    "movement": {"mode": "walk", "movement_speed": 2.2, "step_height": 0.5, "turn_degrees_per_second": 90},
    "attacks": [{"name": "punch", "damage": 40, "shape": "box", "reach_metres": 1.2, "width_metres": 1.4, "height_metres": 4, "facing_degrees": 60,
                 "windup_seconds": 1.2, "recovery_seconds": 1, "cooldown_seconds": 4}])",
                                      R"("calm", "wary", "search", "hunt", "creak")");

// The shipped content with the two, each on its shipped brain, and a runner: a leaper that goes where the test says.
const PW::GameContent& Melee() {
    static const PW::GameContent content = [] {
        const ContentFolder folder;
        const std::string hits = HitboxHead() + R"("shapes": [{"part": "body", "kind": "box", "offset": [0, 0.75, 0], "half": [0.4, 0.75, 0.4]}]})";
        folder.Kind("leaper", kLeaper, hits);
        folder.Kind("crusher", kCrusher, hits);
        folder.Write("characters/characters.json", R"({"version": 1, "player": "player", "characters": ["player", "leaper", "crusher"]})");
        folder.Write("brains/puppet.json", kPuppetBrain);
        folder.Write("brains/brains.json", R"({"version": 1, "brains": ["leaper.json", "crusher.json", "puppet.json"]})");
        for (const auto& [id, character, brain] : std::vector<std::tuple<std::string, std::string, std::string>>{
                 {"leaper", "leaper", "leaper"}, {"crusher", "crusher", "crusher"}, {"runner", "leaper", "puppet"}}) {
            folder.Write("spawns/" + id + ".json", R"({"version": 3, "id": ")" + id + R"(", "character": ")" + character + R"(", "brain": ")" + brain + "\"}");
        }
        folder.Write("spawns/spawns.json", R"({"version": 1, "spawns": ["leaper.json", "crusher.json", "runner.json"]})");
        folder.BareArena();
        std::string error;
        auto loaded = PW::LoadGameContent(folder.root.string(), error);
        REQUIRE_MESSAGE(loaded.has_value(), "[mb-melee-read] " << error);
        PW::GameContent copy = *ShippedContent();
        copy.characters = std::move(loaded->characters);
        copy.characterDigest = loaded->characterDigest;
        copy.brains = std::move(loaded->brains);
        copy.monsterSpawns = std::move(loaded->monsterSpawns);
        return copy;
    }();
    return content;
}
// ... with an arena as it ships, but for its monsters: another spawn's in place of its own.
std::shared_ptr<PW::GameContent> AsShipped(const std::size_t arena, const std::string& ships, const std::string& instead) {
    auto copy = std::make_shared<PW::GameContent>(Melee());
    std::string text = ContentFolder::ReadText(std::filesystem::path(PVP_CONTENT_ROOT) / copy->arenas.at(arena).scene.value());
    const std::string own = "\"spawn\": \"" + ships + "\"";
    const auto at = text.find(own);
    REQUIRE(at != std::string::npos);
    text.replace(at, own.size(), "\"spawn\": \"" + instead + "\"");
    std::string error;
    auto scene = Read(*copy, text, error);
    REQUIRE_MESSAGE(scene.has_value(), error);
    copy->scenes.at(arena) = std::move(*scene);
    return copy;
}

const Nav::NavBody kLarge{"large", 1.0F, 4.0625F, 0.5F};

// One of the two between boxes of the test's own, on a surface drawn over them for its body. It stands where it is until it
// notices somebody.
struct MeleeMatch : MindMatch {
    K::EntityId monster = 0;
    explicit MeleeMatch(const std::string& spawn, const Math::Vec3& at = kHome, const std::vector<Math::Aabb>& boxes = {}, const std::string& more = kOnGuard)
        : MindMatch(Furnished(Melee(), Point(701, spawn, at, 0.0F, more)), boxes), monster(Out()) {
        // In squares so large that no look for a place stops short of the far side.
        constexpr float kEdge = 0.5F;
        World().ResourceMut<PW::WalkableGround>()->surfaces.clear();
        World().ResourceMut<PW::WalkableGround>()->surfaces.push_back(spawn == "crusher" ? DrawnOver(boxes, kEdge, kLarge) : DrawnOver(boxes, kEdge));
        World().ResourceMut<PW::GameRules>()->arena.nav = sim::ArenaNav{};
    }
    const object_fps_pvp::character::CharacterDefinition& Kind() {
        return PW::KindOf(*World().Resource<PW::GameRules>(), *World().Get<PW::CharacterKindId>(monster));
    }
    const Math::Vec3& Feet() { return Stood(monster).feet; }
    std::string Does() { return Doing(monster); }
    std::uint64_t Struck() { return World().Get<PW::MonsterAct>(monster)->since; }
    // Between the surfaces of the two bodies.
    float Gap() { return sim::GapBetween(PW::UprightOf(Kind(), Stood(monster)), PW::UprightOf(World().Resource<PW::GameRules>()->characters.Player(), Body(shooter))); }
    // How far aside of the way it is turned a place is.
    float Aside(const Math::Vec3& place) { return std::abs(Math::WrapRadians(sim::YawTo(Feet(), place).value() - Stood(monster).yaw)); }
    template <class Done>
    bool Until(const Done& done, const double seconds) {
        for (std::uint64_t step = 0; step <= Ticks(seconds); ++step) {
            if (done()) return true;
            Run(1);
        }
        return false;
    }
    // The player stands there until it is certain of him.
    void ShowsHimself(const Math::Vec3& place) {
        Put(shooter, place);
        REQUIRE_MESSAGE(Until([&] { return Mind(monster).seesTarget; }, 3.0), "the premise: it sees him");
    }
};

// It is certain of the player, whom it sees at one place, and deals no blows; and then he is at another, which it knows of.
void Rouse(MonsterMatch& match, const K::EntityId monster, const Math::Vec3& seen, const Math::Vec3& then) {
    PW::MonsterBrain& mind = *match.World().GetMut<PW::MonsterBrain>(monster);
    for (std::uint64_t& ready : mind.attackReady) ready = ~std::uint64_t{0};
    match.World().GetMut<PW::PlayerBody>(match.shooter)->feet = seen;
    for (std::uint64_t step = 0; step < Ticks(3.0) && !match.World().Get<PW::MonsterBrain>(monster)->seesTarget; ++step) match.Run(1);
    REQUIRE_MESSAGE(match.World().Get<PW::MonsterBrain>(monster)->seesTarget, "the premise: it sees him");
    match.World().GetMut<PW::PlayerBody>(match.shooter)->feet = then;
    match.World().GetMut<PW::MonsterBrain>(monster)->lastKnown = then;
}

} // namespace

TEST_CASE("world: melee brains: both ship, though no shipped monster has one, and go with a character of their attack and their moods") {
    const std::vector<sim::Brain>& shipped = ContentAsShipped()->brains;
    for (const auto& [id, attack, mood] : std::vector<std::tuple<std::string, std::string, std::string>>{{"leaper", "swipe", "sniff"}, {"crusher", "punch", "creak"}}) {
        CAPTURE(id);
        const auto brain = std::ranges::find(shipped, id, &sim::Brain::id);
        REQUIRE_MESSAGE(brain != shipped.end(), "[mb-melee-read]");
        for (const std::string& named : sim::AttacksOf(*brain)) CHECK_MESSAGE(named == attack, "[mb-melee-read] " << named);
        CHECK_MESSAGE(std::ranges::count(sim::MoodsOf(*brain), mood) > 0, "[mb-melee-read] its own mood");
        const auto spawn = std::ranges::find(Melee().monsterSpawns, id, &PW::MonsterSpawn::id);
        REQUIRE((spawn != Melee().monsterSpawns.end() && spawn->brain));
        CHECK_MESSAGE(Melee().brains.at(*spawn->brain) == *brain, "[mb-melee-read] the one these tests play");
    }
}

TEST_CASE("world: melee brains: whoever walks away from it the leaper catches and strikes at, the crusher never") {
    for (const std::string spawn : {"leaper", "crusher"}) {
        CAPTURE(spawn);
        // From one corner to the other: as far as the arena is.
        const Math::Vec3 corner{2.0F, 0.0F, 2.0F}, way{std::sqrt(0.5F), 0.0F, std::sqrt(0.5F)};
        MeleeMatch match(spawn, corner);
        constexpr float kGap = 1.5F;
        const Math::Vec3 first = corner + way * (match.Kind().bodySize.radius + 0.25F + kGap);
        match.ShowsHimself(first);
        const std::uint64_t began = TickOf(match.World());
        while (match.Struck() == 0 && TickOf(match.World()) < began + Ticks(4.5)) {
            const double seconds = static_cast<double>((TickOf(match.World()) + 1 - began) * static_cast<std::uint64_t>(kStep)) / 1e9;
            match.Put(match.shooter, first + way * (kPlayerWalks * static_cast<float>(seconds)));
            match.Run(1);
        }
        if (spawn == "leaper") {
            CHECK_MESSAGE(match.Struck() != 0U, "[mb-melee-catch] still " << match.Gap() << " m from him");
        } else {
            CHECK_MESSAGE(match.Struck() == 0U, "[mb-melee-catch]");
            CHECK_MESSAGE(match.Gap() > kGap + 3.0F, "[mb-melee-catch] it falls behind: " << match.Gap());
        }
    }
}

TEST_CASE("world: melee brains: the leaper runs to where it lost him and then looks in two places near it at least, for ten seconds and more") {
    const Math::Vec3 last{7.0F, 0.0F, 7.0F};
    MeleeMatch match("leaper", {7.0F, 0.0F, 3.0F});
    match.Disarm(match.monster);
    match.ShowsHimself(last);
    match.Put(match.shooter, kAway);
    REQUIRE_MESSAGE(match.Until([&] { return match.Does() == "look"; }, 4.0), "[mb-melee-search] " << match.Does());
    CHECK_MESSAGE(OverGround(match.Feet(), last) < 0.3F, "[mb-melee-search] where he was");
    const std::uint64_t began = match.Mind(match.monster).standing->entered.front();
    std::vector<Math::Vec3> looked{match.Feet()};
    std::string before = match.Does();
    while (match.Does() != "leave" && TickOf(match.World()) < began + Ticks(16.0)) {
        match.Run(1);
        if (match.Does() == "look" && before != "look" && OverGround(match.Feet(), looked.back()) > 1.5F) looked.push_back(match.Feet());
        before = match.Does();
    }
    CHECK_MESSAGE(match.Does() == "leave", "[mb-melee-search] " << match.Does());
    CHECK_MESSAGE(looked.size() >= 3U, "[mb-melee-search] places it looked about at: " << looked.size());
    for (const Math::Vec3& place : looked) CHECK_MESSAGE(OverGround(place, last) < 6.3F, "[mb-melee-search] near it");
    const std::uint64_t took = TickOf(match.World()) - began;
    CHECK_MESSAGE((took >= Ticks(10.0) && took <= Ticks(14.0) + kThought), "[mb-melee-search] steps it searched: " << took);
}

TEST_CASE("world: melee brains: the crusher walks to where it lost him, stands there for fifteen seconds at least, and goes home") {
    const Math::Vec3 home{7.0F, 0.0F, 3.0F}, last{7.0F, 0.0F, 7.0F};
    MeleeMatch match("crusher", home);
    match.Disarm(match.monster);
    match.ShowsHimself(last);
    match.Put(match.shooter, kAway);
    REQUIRE_MESSAGE(match.Until([&] { return match.Does() == "linger"; }, 6.0), "[mb-melee-linger] " << match.Does());
    const Math::Vec3 stood = match.Feet();
    CHECK_MESSAGE(OverGround(stood, last) < 0.3F, "[mb-melee-linger] where he was");
    const std::uint64_t began = TickOf(match.World());
    float strayed = 0.0F, turned = 0.0F;
    const float yaw = match.Stood(match.monster).yaw;
    while (match.Does() == "linger" && TickOf(match.World()) < began + Ticks(27.0)) {
        match.Run(1);
        strayed = std::max(strayed, OverGround(match.Feet(), stood));
        turned = std::max(turned, std::abs(Math::WrapRadians(match.Stood(match.monster).yaw - yaw)));
    }
    CHECK_MESSAGE(match.Does() == "leave", "[mb-melee-linger] " << match.Does());
    const std::uint64_t took = TickOf(match.World()) - began;
    CHECK_MESSAGE((took >= Ticks(15.0) && took <= Ticks(25.0) + kThought), "[mb-melee-linger] steps it stood: " << took);
    CHECK_MESSAGE(strayed < 0.1F, "[mb-melee-linger] nowhere else: " << strayed);
    CHECK_MESSAGE(turned > 60.0F * kDegree, "[mb-melee-linger] it looks about: " << turned / kDegree);
    CHECK_MESSAGE(match.Until([&] { return match.Does() == "calm"; }, 10.0), "[mb-melee-linger] " << match.Does());
    CHECK_MESSAGE(OverGround(match.Feet(), home) < 0.3F, "[mb-melee-linger] home");
}

TEST_CASE("world: melee brains: whatever is switched off, each gives up whom it lost, and is back at what it did within a minute") {
    for (const std::string spawn : {"leaper", "crusher"}) {
        for (int each = 0; each < 8; ++each) {
            CAPTURE(spawn);
            CAPTURE(each);
            const auto on = [each](const int bit) { return (each & bit) != 0 ? "true" : "false"; };
            MeleeMatch match(spawn, kHome, {}, std::string(R"(, "patrol": )") + on(1) + R"(, "investigate": )" + on(2) + R"(, "search": )" + on(4));
            match.ShowsHimself(Around(4.0F, 0.0F));
            match.Put(match.shooter, kAway);
            const auto back = [&] {
                if ((each & 1) == 0) return match.Does() == "calm" && OverGround(match.Feet(), kHome) <= sim::kArriveMetres + 0.01F;
                return match.Does() == (spawn == "leaper" ? "sniff" : "stand");
            };
            CHECK_MESSAGE(match.Until(back, 60.0), "[mb-melee-eight] " << match.Does() << " at " << At(match.Feet()));
        }
    }
}

TEST_CASE("world: melee brains: as it is certain of him the leaper stops short for 0.4 s, and the crusher comes at once") {
    const auto comesAfter = [](const std::string& spawn) {
        MeleeMatch match(spawn);
        match.ShowsHimself(Around(4.0F, 0.0F));
        const Math::Vec3 stood = match.Feet();
        std::uint64_t steps = 0;
        while (OverGround(match.Feet(), stood) < 0.001F && steps < Ticks(2.0)) {
            match.Run(1);
            ++steps;
        }
        return steps;
    };
    const std::uint64_t leaper = comesAfter("leaper"), crusher = comesAfter("crusher");
    CHECK_MESSAGE((leaper >= Ticks(0.4) && leaper <= Ticks(0.4) + kThought), "[mb-melee-halt] steps: " << leaper);
    CHECK_MESSAGE(crusher <= kThought, "[mb-melee-halt] steps: " << crusher);
}

TEST_CASE("world: melee brains: the crusher turns slowly to what it only suspects, and stays where it is") {
    MeleeMatch match("crusher");
    const Math::Vec3 noise{15.0F, 0.0F, 4.0F};
    match.World().GetMut<PW::MonsterBrain>(match.monster)->lastKnown = noise;
    match.World().GetMut<PW::MonsterBrain>(match.monster)->heard = true;
    REQUIRE_MESSAGE(match.Until([&] { return match.Does() == "wary"; }, 0.5), "[mb-melee-wary] " << match.Does());
    CHECK_MESSAGE(match.World().Get<PW::MonsterMood>(match.monster)->mood == sim::MoodNumber(match.Kind().moods, "creak"), "[mb-melee-wary] it creaks");
    const std::uint64_t began = TickOf(match.World());
    float strayed = 0.0F, fastest = 0.0F, aside = 0.0F;
    std::uint64_t wary = 0;
    while (TickOf(match.World()) < began + Ticks(6.0)) {
        const float yaw = match.Stood(match.monster).yaw;
        match.Run(1);
        strayed = std::max(strayed, OverGround(match.Feet(), kHome));
        fastest = std::max(fastest, std::abs(Math::WrapRadians(match.Stood(match.monster).yaw - yaw)));
        if (match.Does() != "wary") continue;
        wary = TickOf(match.World()) - began;
        aside = match.Aside(noise);
    }
    CHECK_MESSAGE((wary + 1 >= Ticks(2.0) && wary <= Ticks(3.0) + kThought), "[mb-melee-wary] steps: " << wary);
    CHECK_MESSAGE(match.Does() == "calm", "[mb-melee-wary] " << match.Does());
    CHECK_MESSAGE(strayed < 0.01F, "[mb-melee-wary] it went " << strayed << " m");
    CHECK_MESSAGE(aside < 1.0F * kDegree, "[mb-melee-wary] it turned to it");
    CHECK_MESSAGE(fastest < 91.0F * kDegree / static_cast<float>(Ticks(1.0)), "[mb-melee-wary] no faster than its character turns");
}

TEST_CASE("world: melee brains: the crusher notices whoever stands against its back, upright or crouched") {
    for (const bool crouched : {false, true}) {
        CAPTURE(crouched);
        MeleeMatch match("crusher");
        match.Disarm(match.monster);
        // Its eyes are high over his: straight behind it, as near as the two bodies get.
        match.Put(match.shooter, Around(match.Kind().bodySize.radius + 0.25F, 180.0F), crouched);
        CHECK_MESSAGE(match.Until([&] { return match.Mind(match.monster).seesTarget; }, 1.5), "[mb-melee-back]");
    }
}

TEST_CASE("world: melee brains: the crusher strikes at nobody behind it: it turns to him first") {
    MeleeMatch match("crusher");
    const Math::Vec3 behind = Around(1.75F, 180.0F);
    match.Put(match.shooter, behind);
    const std::uint64_t began = TickOf(match.World());
    REQUIRE_MESSAGE(match.Until([&] { return match.Struck() != 0; }, 5.0), "[mb-melee-facing] it never strikes");
    CHECK_MESSAGE(match.Aside(behind) <= 30.01F * kDegree, "[mb-melee-facing] he was " << match.Aside(behind) / kDegree << " degrees aside");
    // All but the last 30 of a half turn, at 90 a second.
    CHECK_MESSAGE(match.Struck() - began >= Ticks(150.0 / 90.0), "[mb-melee-facing] after " << match.Struck() - began << " steps");
    match.Run(static_cast<int>(Ticks(1.5)));
    CHECK_MESSAGE(match.Combat(match.shooter).hp < 100'000U, "[mb-melee-facing] and he who stays is struck");
}

TEST_CASE("world: melee brains: the leaper chases round the training arena's block, door and targets and is stuck nowhere") {
    // Once round each, a metre from it at least.
    const std::vector<Math::Vec3> round{{10.0F, 0.0F, 7.9F}, {7.9F, 0.0F, 7.9F},   {7.9F, 0.0F, 12.1F},  {12.1F, 0.0F, 12.1F}, {12.1F, 0.0F, 7.9F},  {12.8F, 0.0F, 6.3F},
                                        {17.6F, 0.0F, 6.3F}, {17.6F, 0.0F, 1.8F},  {12.8F, 0.0F, 1.8F},  {12.8F, 0.0F, 6.3F},  {13.2F, 0.0F, 14.5F}, {16.8F, 0.0F, 14.5F},
                                        {16.8F, 0.0F, 17.5F}, {13.2F, 0.0F, 17.5F}, {6.4F, 0.0F, 17.5F}, {6.4F, 0.0F, 14.5F},  {9.6F, 0.0F, 14.5F}};
    for (const std::uint8_t open : {std::uint8_t{0}, std::uint8_t{1}}) {
        CAPTURE(open);
        MonsterMatch match(AsShipped(0, "hooded_spirit", "leaper"), 0, 0, {5.0F, 0.0F, 1.0F});
        const K::EntityId monster = match.Out();
        SetOnOff(match.World(), PW::SceneEntity(1), open);
        match.Run(static_cast<int>(Ticks(2.0)));
        // He is behind the block until it comes: straight at him is into its middle.
        Rouse(match, monster, {10.5F, 0.0F, 12.5F}, round.front());
        StuckMeter meter(match.World(), monster);
        Follows(match, meter, {round.front()}, kPlayerWalks, 2.5);
        Follows(match, meter, round, kPlayerWalks, 3.0);
        meter.Check({}, "[mb-melee-stuck] the leaper");
        CHECK_MESSAGE(meter.walked > 40.0F, "[mb-melee-stuck] it walked " << meter.walked << " m");
        CHECK_MESSAGE(OverGround(meter.Feet(), round.back()) < 2.0F, "[mb-melee-stuck] it is at him: " << OverGround(meter.Feet(), round.back()));
    }
}

TEST_CASE("world: melee brains: the crusher chases round a pillar and corners and through an opening of 2.5 m and is stuck nowhere") {
    const std::vector<Math::Aabb> boxes{{{4.0F, 0.0F, 4.0F}, {6.0F, 4.0F, 6.0F}}, {{0.0F, 0.0F, 9.5F}, {8.0F, 4.0F, 10.5F}}, {{10.5F, 0.0F, 9.5F}, {20.0F, 4.0F, 10.5F}}};
    // From behind the pillar through the opening, about the other half, and back through it.
    const std::vector<Math::Vec3> round{{5.0F, 0.0F, 7.75F}, {9.25F, 0.0F, 7.75F}, {9.25F, 0.0F, 12.5F}, {4.0F, 0.0F, 12.5F},  {4.0F, 0.0F, 16.0F},
                                        {14.0F, 0.0F, 16.0F}, {14.0F, 0.0F, 12.5F}, {9.25F, 0.0F, 12.5F}, {9.25F, 0.0F, 7.0F}, {12.0F, 0.0F, 3.0F}};
    MeleeMatch match("crusher", {5.0F, 0.0F, 1.5F}, boxes);
    // He is behind the pillar until it comes: straight at him is into its middle.
    Rouse(match, match.monster, {7.5F, 0.0F, 3.5F}, round.front());
    StuckMeter meter(match.World(), match.monster);
    Follows(match, meter, {round.front()}, kPlayerWalks, 5.0);
    // Slower than it, or it would lose him.
    Follows(match, meter, round, 2.8F, 6.0);
    meter.Check({.held = 0.5, .setsOut = 2.5}, "[mb-melee-stuck] the crusher");
    CHECK_MESSAGE(meter.walked > 30.0F, "[mb-melee-stuck] it walked " << meter.walked << " m");
    CHECK_MESSAGE(OverGround(meter.Feet(), round.back()) < 2.6F, "[mb-melee-stuck] it is at him: " << OverGround(meter.Feet(), round.back()));
}

// By hand (--no-skip): the map is large, and what it finds goes into the change's description (declaration 6.3).
TEST_CASE("measure: melee brains: at the leaper's pace between twenty pairs of places of the extraction map" * doctest::skip()) {
    const std::size_t arena = ShippedContent()->FindArena("kiriyu_extraction_250m").value();
    MonsterMatch match(AsShipped(arena, "inn_keeper", "runner"), 0, arena, ShippedContent()->arenas.at(arena).spawns.front().position);
    const K::EntityId monster = match.Out();
    constexpr float kPace = 5.4F, kLeastWay = 5.0F;
    const Nav::NavMesh& surface = match.World().Resource<PW::WalkableGround>()->surfaces.front();
    const std::uint32_t mostPolygons = match.World().Resource<PW::GameRules>()->arena.nav->searchPolygons;
    std::uint64_t state = 20270101;
    // The middle of any of its polygons: they are small where the ground is hard to walk.
    const auto anywhere = [&] {
        const auto polygon = static_cast<std::uint32_t>(sim::ShareOf(sim::NextRandom(state)) * static_cast<double>(surface.PolygonCount()));
        Math::Vec3d middle{};
        const auto corners = surface.Polygon(polygon);
        for (const std::uint32_t corner : corners) {
            const Math::Vec3d& at = surface.Vertex(corner);
            middle = {middle.x + at.x, middle.y + at.y, middle.z + at.z};
        }
        const double count = static_cast<double>(corners.size());
        const Math::Vec3 at{static_cast<float>(middle.x / count), static_cast<float>(middle.y / count), static_cast<float>(middle.z / count)};
        const auto on = Nav::NearestPoint(surface, at, {0.1F, 1.0F});
        REQUIRE(on.has_value());
        return on->value_or(at);
    };
    Nav::PathSearch search;
    int walked = 0, noWay = 0, tooFar = 0, tooShort = 0;
    for (int draws = 0; draws < 2000 && walked < 20; ++draws) {
        const Math::Vec3 from = anywhere(), to = anywhere();
        const auto way = Nav::FindPath(surface, search, from, to, PW::ReachOfEnds(surface), {.maxPolygons = mostPolygons});
        if (!way || way->end == Nav::PathEnd::NearestReachable) {
            ++noWay;
            continue;
        }
        if (way->end == Nav::PathEnd::SearchLimit) {
            ++tooFar;
            continue;
        }
        if (way->length < kLeastWay) {
            ++tooShort;
            continue;
        }
        ++walked;
        match.World().GetMut<PW::MonsterBody>(monster)->feet = from;
        *match.World().GetMut<PW::MonsterRoute>(monster) = PW::MonsterRoute{};
        *match.World().GetMut<PW::MonsterFooting>(monster) = PW::MonsterFooting{.progressAt = from, .progressTick = TickOf(match.World())};
        const float walks = PW::KindOf(*match.World().Resource<PW::GameRules>(), *match.World().Get<PW::CharacterKindId>(monster)).movementAbility->movementSpeed;
        const PW::MonsterIntent goes{.aim = PW::MonsterAim::Go, .place = to, .speedScale = kPace / walks};
        *match.World().GetMut<PW::MonsterIntent>(monster) = goes;
        StuckMeter meter(match.World(), monster);
        const auto there = [&] { return PW::HasArrived(*match.World().Get<PW::MonsterRoute>(monster), meter.Feet(), 1.5F, to); };
        const std::uint64_t began = TickOf(match.World());
        while (!there() && TickOf(match.World()) < began + Ticks(5.0 + 1.5 * static_cast<double>(way->length / kPace))) {
            match.Run(1);
            meter.Look();
            // Also after the one thought it has in so long a time.
            *match.World().GetMut<PW::MonsterIntent>(monster) = goes;
        }
        const std::string pair = "[mb-melee-map] " + At(from) + " to " + At(to);
        CHECK_MESSAGE(there(), pair << ": it is at " << At(meter.Feet()));
        meter.Check({}, pair);
        MESSAGE(pair << ": " << way->length << " m, held for " << meter.held << " steps, set out after " << meter.setsOut << ", " << meter.sunk << " m deep");
    }
    MESSAGE("[mb-melee-map] walked " << walked << "; left out: " << noWay << " without a way, " << tooFar << " past the search's limit, " << tooShort << " under " << kLeastWay
                                     << " m");
    CHECK(walked == 20);
}

// By hand: no judgement. Where it runs is where it was struck from last, so two who take turns turn it about (declaration 3.2).
TEST_CASE("measure: melee brains: struck by turns from two sides, how often the leaper turns about" * doctest::skip()) {
    constexpr double kSeconds = 20.0, kBetween = 0.5;
    const Math::Vec3 sides[]{{1.5F, 0.0F, 10.0F}, {18.5F, 0.0F, 10.0F}};
    MeleeMatch match("leaper", {10.0F, 0.0F, 10.0F});
    float least = match.Feet().x, most = least, walked = 0.0F, heading = 0.0F;
    int turns = 0;
    for (std::uint64_t step = 0; step < Ticks(kSeconds); ++step) {
        // As SenseMonsters tells it of a shot by one it does not see.
        if (step % Ticks(kBetween) == 0) {
            PW::MonsterBrain& mind = *match.World().GetMut<PW::MonsterBrain>(match.monster);
            mind.lastKnown = sides[step / Ticks(kBetween) % 2];
            mind.hurt = true;
        }
        const float before = match.Feet().x;
        match.Run(1);
        const float gone = match.Feet().x - before;
        walked += std::abs(gone);
        least = std::min(least, match.Feet().x);
        most = std::max(most, match.Feet().x);
        if (std::abs(gone) < 0.001F) continue;
        if (heading * gone < 0.0F) ++turns;
        heading = gone;
    }
    MESSAGE("[mb-melee-turns] in " << kSeconds << " s, struck every " << kBetween << " s: it turned about " << turns << " times, walked " << walked << " m, between x " << least
                                   << " and " << most << ", and does '" << match.Does() << "' then");
}
