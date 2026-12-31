// Shots judged where their shooter saw the bodies (world/BodyHistory.hpp; pvp-lag-compensation declaration 6.2), from
// outside: a player whose connection says what time it saw fires, and its ShotRecord says what the shot met. The monsters'
// case is in MonsterTests.cpp, the portals' in PortalRoomTests.cpp.
#include <doctest/doctest.h>

#include "WorldTestSupport.hpp"

#include "object_fps_pvp/sim/LagCompensationRules.hpp"
#include "object_fps_pvp/world/BodyHistory.hpp"

#include <cstdint>
#include <map>
#include <memory>
#include <numbers>
#include <optional>
#include <string>
#include <vector>

namespace {
using namespace object_fps_pvp::test;
namespace sim = object_fps_pvp::sim;

constexpr float kFacing = std::numbers::pi_v<float>;
// Past the Nailer's cooldown (11 steps).
constexpr int kReady = 14;
// Steps back at which the walker (4.5 m/s) stood clear of where it is now, arms and all.
constexpr std::uint64_t kClear = 15;

// A Match with a shooter who stands and looks along +Z and a player who faces it and walks
// sideways across its view, along +X.
struct Crossing : PlayedMatch {
    K::EntityId shooter = 0;
    K::EntityId walker = 0;
    // Where the walker was, by tick.
    std::map<std::uint64_t, Math::Vec3> was;

    Crossing(std::shared_ptr<const PW::GameContent> content, const Math::Vec3 from, const Math::Vec3 walkerFrom,
             const std::vector<PW::CarriedItem>& carried = PlayerLoadout())
        : PlayedMatch(std::move(content), 0) {
        shooter = AddPlayer(from, 0.0F, carried);
        walker = AddPlayer(walkerFrom, kFacing);
    }
    std::uint64_t Now() { return TickOf(World()); }
    // The walker walks on for so many steps.
    void Walk(const int steps) {
        for (int i = 0; i < steps; ++i) {
            Steer(walker, PW::PlayerInput{.right = -1.0F, .yaw = kFacing, .present = 1});
            Run(1);
            was[Now()] = Body(walker).feet;
        }
    }
    // A shot in the next step at the walker's chest as it was at tick `at` (the step to come: where it will be), seen at
    // `seen`. Whether it struck it.
    bool Strikes(const std::uint64_t at, const double seen) {
        Math::Vec3 feet = at > Now() ? Body(walker).feet + (Body(walker).feet - was.at(Now() - 1)) : was.at(at);
        const PW::ShotRecord shot = FireSeeing(shooter, feet + Math::Vec3{0.0F, 1.2F, 0.0F}, seen);
        was[Now()] = Body(walker).feet;
        return shot.kind == sim::ShotHitKind::Body && shot.target == walker;
    }
};

constexpr Math::Vec3 kFrom{5.0F, 0.0F, 3.0F};
constexpr Math::Vec3 kWalkerFrom{2.0F, 0.0F, 8.0F};
} // namespace

TEST_CASE("world: lag compensation: a shot at a walking player strikes it where the shooter saw it, not where it is") {
    Crossing match(Rewinding(300), kFrom, kWalkerFrom);
    match.Walk(30);
    const std::uint32_t whole = match.Combat(match.walker).hp;
    std::uint64_t step = match.Now() + 1;
    CHECK_MESSAGE(match.Strikes(step - kClear, static_cast<double>(step - kClear)), "[pvp-lag-strikes]");
    CHECK_MESSAGE(match.Combat(match.walker).hp < whole, "[pvp-lag-strikes] and hurts it");
    match.Walk(kReady);
    step = match.Now() + 1;
    CHECK_FALSE_MESSAGE(match.Strikes(step, static_cast<double>(step - kClear)), "[pvp-lag-strikes] ahead of what it saw");
    match.Walk(kReady);
    step = match.Now() + 1;
    CHECK_MESSAGE(match.Strikes(step, static_cast<double>(step)), "[pvp-lag-now] one who saw this step");
    match.Walk(kReady);
    step = match.Now() + 1;
    CHECK_FALSE_MESSAGE(match.Strikes(step - kClear, static_cast<double>(step)), "[pvp-lag-now] behind it");
}

TEST_CASE("world: lag compensation: without its rules a shot is judged where the bodies are, whatever its shooter saw") {
    Crossing match(Rewinding(std::nullopt), kFrom, kWalkerFrom);
    CHECK_MESSAGE(match.World().Resource<PW::BodyHistory>() == nullptr, "[pvp-lag-off] no body is kept");
    match.Walk(30);
    std::uint64_t step = match.Now() + 1;
    CHECK_FALSE_MESSAGE(match.Strikes(step - kClear, static_cast<double>(step - kClear)), "[pvp-lag-off]");
    match.Walk(kReady);
    step = match.Now() + 1;
    CHECK_MESSAGE(match.Strikes(step, static_cast<double>(step - kClear)), "[pvp-lag-off]");
}

TEST_CASE("world: lag compensation: a time to come is now, and one longer ago than the limit is the limit's") {
    // 100 ms are 6.4 steps.
    Crossing match(Rewinding(100), kFrom, kWalkerFrom);
    match.Walk(30);
    std::uint64_t step = match.Now() + 1;
    CHECK_MESSAGE(match.Strikes(step, static_cast<double>(step + 100)), "[pvp-lag-ahead]");
    match.Walk(kReady);
    step = match.Now() + 1;
    CHECK_MESSAGE(match.Strikes(step - 6, static_cast<double>(step - 25)), "[pvp-lag-limit] the oldest it goes back to");
    match.Walk(kReady);
    step = match.Now() + 1;
    CHECK_FALSE_MESSAGE(match.Strikes(step - 25, static_cast<double>(step - 25)), "[pvp-lag-limit] not what it says it saw");
}

TEST_CASE("world: lag compensation: one gone behind a wall since is struck as far back as the limit goes, and no farther") {
    // The pillar of the arena stands at x and z 9 to 11. The shooter looks past its side; the walker, beyond it, is in the
    // open at x 8.5 and hidden from about 9.1 on.
    const Math::Vec3 from{8.5F, 0.0F, 3.0F};
    for (const std::uint32_t limit : {300U, 100U}) {
        CAPTURE(limit);
        Crossing match(Rewinding(limit), from, {6.0F, 0.0F, 13.0F});
        while (match.Body(match.walker).feet.x < 8.5F) match.Walk(1);
        const std::uint64_t open = match.Now();
        match.Walk(16);
        CHECK_MESSAGE(match.Strikes(open, static_cast<double>(open)) == (limit == 300U), "[pvp-lag-wall]");
        match.Walk(kReady);
        const std::uint64_t step = match.Now() + 1;
        CHECK_FALSE_MESSAGE(match.Strikes(step, static_cast<double>(step)), "[pvp-lag-wall] the walls stand between them now");
    }
}

TEST_CASE("world: lag compensation: the fists strike where the shooter saw the other too, within their own reach") {
    Crossing match(Rewinding(300), kFrom, {3.0F, 0.0F, 4.0F}, {});
    match.Walk(1);
    while (match.Body(match.walker).feet.x < 5.0F) match.Walk(1);
    const std::uint64_t before = match.Now();
    match.Walk(15);
    CHECK_MESSAGE(match.Strikes(before, static_cast<double>(before)), "[pvp-lag-fists]");
}

namespace {
// Where the other stands, facing the shooter, and its chest there.
constexpr Math::Vec3 kPlace{5.0F, 0.0F, 8.0F};
constexpr Math::Vec3 kChest{5.0F, 1.2F, 8.0F};

// A Match with a shooter and one it kills with a shot at a body it saw five steps ago.
struct Killed : PlayedMatch {
    K::EntityId shooter = 0;
    K::EntityId other = 0;
    std::uint64_t died = 0;
    Killed() : PlayedMatch(Rewinding(300), 0) {
        shooter = AddPlayer(kFrom);
        other = AddPlayer(kPlace, kFacing);
        Run(20);
        World().GetMut<PW::PlayerCombat>(other)->hp = 1;
        REQUIRE(FireSeeing(shooter, kChest, static_cast<double>(TickOf(World()) - 5)).target == other);
        REQUIRE(Combat(other).life == sim::LifeState::Dead);
        died = TickOf(World());
    }
};
} // namespace

TEST_CASE("world: lag compensation: one dead since it was seen is not struck") {
    Killed match;
    match.Run(kReady);
    REQUIRE(match.Combat(match.other).life == sim::LifeState::Dead);
    CHECK_MESSAGE(match.FireSeeing(match.shooter, kChest, static_cast<double>(match.died - 2)).kind != sim::ShotHitKind::Body, "[pvp-lag-dead]");
}

TEST_CASE("world: lag compensation: one back in a new life is not struck where its last life stood") {
    Killed match;
    match.World().GetMut<PW::PlayerCombat>(match.other)->respawnTick = match.died + 1;
    match.Run(kReady);
    REQUIRE(match.Combat(match.other).life == sim::LifeState::Alive);
    REQUIRE(Math::Length(match.Body(match.other).feet - kPlace) > 2.0F);
    const std::uint32_t whole = match.Combat(match.other).hp;
    CHECK_MESSAGE(match.FireSeeing(match.shooter, kChest, static_cast<double>(match.died - 2)).kind != sim::ShotHitKind::Body, "[pvp-lag-life]");
    CHECK_MESSAGE(match.Combat(match.other).hp == whole, "[pvp-lag-life]");
}

TEST_CASE("world: lag compensation: one not there yet when its shooter saw is not struck") {
    PlayedMatch match(Rewinding(300), 0);
    const K::EntityId shooter = match.AddPlayer(kFrom);
    match.Run(20);
    const K::EntityId comer = match.AddPlayer(kPlace, kFacing);
    match.Run(4);
    const std::uint64_t there = TickOf(match.World());
    CHECK_MESSAGE(match.FireSeeing(shooter, kChest, static_cast<double>(there - 8)).kind != sim::ShotHitKind::Body, "[pvp-lag-not-yet]");
    match.Run(kReady);
    CHECK_MESSAGE(match.FireSeeing(shooter, kChest, static_cast<double>(there)).target == comer, "[pvp-lag-not-yet] once it was there it is");
}

TEST_CASE("world: lag compensation: one that crouched when it was seen is not struck where its head is now") {
    PlayedMatch match(Rewinding(300), 0);
    const K::EntityId shooter = match.AddPlayer(kFrom);
    const K::EntityId other = match.AddPlayer(kPlace, kFacing);
    PW::PlayerInput input{.yaw = kFacing, .present = 1};
    input.Hold(PW::kHoldCrouch, true);
    match.Steer(other, input);
    match.Run(40);
    const std::uint64_t low = TickOf(match.World());
    REQUIRE(match.Body(other).crouched == 1);
    input.Hold(PW::kHoldCrouch, false);
    match.Steer(other, input);
    match.Run(12);
    REQUIRE(match.Body(other).crouched == 0);
    const Math::Vec3 head{5.0F, 1.68F, 8.0F};
    CHECK_MESSAGE(match.FireSeeing(shooter, head, static_cast<double>(low)).kind != sim::ShotHitKind::Body, "[pvp-lag-pose]");
    match.Run(kReady);
    CHECK_MESSAGE(match.FireSeeing(shooter, head, static_cast<double>(TickOf(match.World()))).part == PartNamed("head"), "[pvp-lag-pose] standing it is");
}

TEST_CASE("world: lag compensation: its rules read strictly, are in the rules digest, and are every multiplayer match's") {
    std::string error;
    const auto read = sim::ParseLagCompensationRules(R"({"version": 1, "max_rewind_ms": 300})", error);
    REQUIRE_MESSAGE(read.has_value(), error);
    CHECK_MESSAGE(read->maxRewindMs == std::optional<std::uint32_t>{300}, "[pvp-lag-read]");
    CHECK_MESSAGE(sim::ParseLagCompensationRules(R"({"version": 1, "max_rewind_ms": 1})", error).has_value(), "[pvp-lag-read]");
    CHECK_MESSAGE(sim::ParseLagCompensationRules(R"({"version": 1, "max_rewind_ms": 1000})", error).has_value(), "[pvp-lag-read]");
    const auto refused = [&](const std::string& text, const std::string& what) {
        CHECK_FALSE_MESSAGE(sim::ParseLagCompensationRules(text, error).has_value(), "[pvp-lag-read] " << text);
        CHECK_MESSAGE(error.find(what) != std::string::npos, "[pvp-lag-read] expected '" << what << "', read: " << error);
    };
    refused(R"({"version": 2, "max_rewind_ms": 300})", "version");
    refused(R"({"version": 1})", "max_rewind_ms");
    refused(R"({"version": 1, "max_rewind_ms": 0})", "1 to 1000");
    refused(R"({"version": 1, "max_rewind_ms": 1001})", "1 to 1000");
    refused(R"({"version": 1, "max_rewind_ms": 12.5})", "max_rewind_ms");
    refused(R"({"version": 1, "max_rewind_ms": 300, "monsters": true})", "'monsters'");
    const auto digest = [](const std::optional<std::uint32_t> milliseconds) {
        return Rewinding(milliseconds)->RulesOf(PW::WorldEnd::Match, 0, 0).digest;
    };
    CHECK_MESSAGE(digest(300) != digest(200), "[pvp-lag-digest]");
    CHECK_MESSAGE(digest(300) != digest(std::nullopt), "[pvp-lag-digest]");
    const auto content = ContentAsShipped();
    for (std::size_t stage = 0; stage < content->rules.stages.size(); ++stage) {
        for (std::size_t team = 0; team < content->rules.teamRules.size(); ++team) {
            CHECK_MESSAGE(MatchTables(*content, team, stage).lagCompensation.maxRewindMs.has_value(), "[pvp-lag-shipped]");
        }
        CHECK_FALSE_MESSAGE(content->RulesOf(PW::WorldEnd::Local, content->rules.solo, stage).tables.lagCompensation.maxRewindMs.has_value(),
                            "[pvp-lag-shipped] the single player's World sees no one late");
    }
}
