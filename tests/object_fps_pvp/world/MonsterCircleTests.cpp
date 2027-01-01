// What the shipped stalker does about somebody it has lost, or who strikes it unseen (assets' brains/stalker.json;
// pvp-monster-melee-brains declaration 6.1: A8 to A11b, A13), from outside: it keeps off where he was and goes round it, is
// after him the moment it sees him, and gets stuck nowhere. The monster is the shipped one.
#include <doctest/doctest.h>

#include "MonsterBrainTestSupport.hpp"
#include "MonsterStuckSupport.hpp"
#include "MonsterTestSupport.hpp"
#include "MonsterWayTestSupport.hpp"
#include "WorldTestSupport.hpp"

#include "object_fps_pvp/sim/Brain.hpp"
#include "object_fps_pvp/sim/GroundDirection.hpp"
#include "object_fps_pvp/world/Doors.hpp"
#include "object_fps_pvp/world/MonsterMind.hpp"
#include "object_fps_pvp/world/MonsterPatrol.hpp"
#include "object_fps_pvp/world/WalkableGround.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace {
using namespace object_fps_pvp::test;
namespace sim = object_fps_pvp::sim;

const std::string kShipped = "hooded_spirit";
// How near to where he was it goes (declaration 3.1), and how far off that a body on its way may be.
constexpr float kKeepsOff = 5.0F, kAbout = 0.5F;

template <class Match>
struct Stalks : OneMonster<Match> {
    using OneMonster<Match>::OneMonster;
    const sim::Brain& Brain() { return this->World().template Resource<PW::GameRules>()->brains.at(this->Mind(this->monster).brain); }
    // Since when it has been going round where he was (nullopt: it is not).
    std::optional<std::uint64_t> Circling() {
        const auto& states = Brain().states;
        const auto circle = std::ranges::find(states, "circle", &sim::BrainState::name);
        REQUIRE(circle != states.end());
        const auto& standing = this->Mind(this->monster).standing;
        return standing ? sim::CameTo(Brain(), *standing, static_cast<std::uint32_t>(circle - states.begin())) : std::nullopt;
    }
    // Where it goes next, once it has picked that.
    std::optional<Math::Vec3> Next() {
        const auto& pick = this->World().template Get<PW::MonsterPatrol>(this->monster)->pick;
        return pick ? pick->at : std::nullopt;
    }
    // Struck from there just now, by one it does not see.
    void Strike(const Math::Vec3& from) {
        PW::MonsterBrain& mind = *this->World().template GetMut<PW::MonsterBrain>(this->monster);
        mind.lastKnown = from;
        mind.hurt = true;
    }
    Math::Vec3 Ahead(const float metres) {
        const PW::MonsterBody body = this->Stood(this->monster);
        return body.feet + Math::Vec3{std::sin(body.yaw), 0.0F, std::cos(body.yaw)} * metres;
    }
};

// On the training arena as it ships; the monster deals no blows, and is at home where the test puts it.
struct TrainingMatch : Stalks<ThinkingMatch> {
    TrainingMatch() : Stalks(ContentAsShipped(), 0, 0, Math::Vec3{0.6F, 0.0F, 0.6F}) { Disarm(monster); }
    void Place(const Math::Vec3& feet, const Math::Vec3& toward) {
        const float yaw = sim::YawTo(feet, toward).value();
        PW::MonsterBody& body = *World().GetMut<PW::MonsterBody>(monster);
        body.feet = feet;
        body.yaw = yaw;
        World().GetMut<PW::MonsterBrain>(monster)->home = feet;
        World().GetMut<PW::MonsterBrain>(monster)->homeYaw = yaw;
    }
    // Placed there it is after him, whom it sees at seen.
    void Hunts(const Math::Vec3& feet, const Math::Vec3& seen) {
        Place(feet, seen);
        Put(shooter, seen);
        REQUIRE_MESSAGE(Until([&] { return Does() == "chase"; }, 5.0), "the premise: it hunts him, and does '" << Does() << "'");
    }
};

// On a floor with nothing on it, from its middle.
constexpr Math::Vec3 kMiddle{10.0F, 0.0F, 10.0F};
struct FloorMatch : Stalks<MindMatch> {
    explicit FloorMatch(const std::string& more = kOnGuard, const Math::Vec3& at = kMiddle)
        : Stalks(Furnished(*ContentAsShipped(), Point(701, kShipped, at, 0.0F, more)), std::vector<Math::Aabb>{}) {
        Disarm(monster);
        // In 100 squares: a look for a place, which looks at 256 at most, comes to the far side.
        World().ResourceMut<PW::WalkableGround>()->surfaces.clear();
        World().ResourceMut<PW::WalkableGround>()->surfaces.push_back(DrawnOver({}, 1.9F));
        World().ResourceMut<PW::GameRules>()->arena.nav = sim::ArenaNav{};
    }
    // Struck from there it looks about, and next goes where the test says.
    void LooksThenGoes(const Math::Vec3& from, const Math::Vec3& next) {
        Strike(from);
        REQUIRE(Until([&] { return Does() == "look" && Next(); }, 1.0));
        World().GetMut<PW::MonsterPatrol>(monster)->pick->at = next;
    }
};
} // namespace

TEST_CASE("world: circling: where it loses him it stops, and then goes from one place round there to another, not in to where he was") {
    // Where it stands, where it last sees him, and where he is gone to. Reckoned with the baked surface: whatever it draws, there
    // is a second place for it to go to in its time, and it does not see him again.
    struct Lost final {
        Math::Vec3 stands, seen, gone;
    };
    for (const Lost& lost : {Lost{{16.0F, 0.0F, 12.0F}, {12.0F, 0.0F, 12.0F}, {0.6F, 0.0F, 0.6F}}, Lost{{12.5F, 0.0F, 14.0F}, {9.0F, 0.0F, 14.0F}, {0.6F, 0.0F, 0.6F}},
                             Lost{{6.0F, 0.0F, 14.0F}, {10.0F, 0.0F, 14.0F}, {0.6F, 0.0F, 0.6F}}, Lost{{6.0F, 0.0F, 10.0F}, {6.0F, 0.0F, 6.0F}, {19.4F, 0.0F, 19.4F}},
                             // At the block's corner: round there is round the block.
                             Lost{{12.6F, 0.0F, 11.0F}, {11.8F, 0.0F, 7.6F}, {0.6F, 0.0F, 19.4F}}}) {
        CAPTURE(At(lost.seen));
        TrainingMatch match;
        match.Hunts(lost.stands, lost.seen);
        match.Put(match.shooter, lost.gone);
        REQUIRE(match.Until([&] { return !match.Mind(match.monster).seesTarget; }, 0.5));
        const Math::Vec3 halted = match.Feet();
        REQUIRE_MESSAGE(match.Until([&] { return match.Circling().has_value(); }, GivesUp(match.Brain()) + 0.5), "[mb-circle] " << match.Does());
        CHECK_MESSAGE(OverGround(match.Feet(), halted) < 0.05F, "[mb-circle-halt] it went on " << OverGround(match.Feet(), halted) << " m without seeing him");

        StuckMeter meter(match.World(), match.monster);
        const float first = OverGround(match.Feet(), lost.seen);
        const std::uint64_t over = TickOf(match.World()) + StayIn(match.Brain(), "circle").most;
        Math::Vec3 looked = match.Feet();
        int legs = 0;
        bool underWay = false;
        float nearest = first, nearestStop = kKeepsOff;
        while (match.Circling() && TickOf(match.World()) <= over) {
            match.Run(1);
            meter.Look();
            const float off = OverGround(match.Feet(), lost.seen);
            nearest = std::min(nearest, off);
            if (match.Does() == "look") {
                if (underWay) nearestStop = std::min(nearestStop, off);
                looked = match.Feet();
                underWay = false;
            } else if (!underWay && OverGround(match.Feet(), looked) > 0.5F) {
                ++legs;
                underWay = true;
            }
        }
        CHECK_MESSAGE(match.Does() == "walk_off", "[mb-circle] then it leaves: " << match.Does());
        CHECK_MESSAGE(legs >= 2, "[mb-circle] places it set out for: " << legs);
        CHECK_MESSAGE(nearestStop >= kKeepsOff - kAbout, "[mb-circle-off] it stopped " << nearestStop << " m from where he was");
        CHECK_MESSAGE(nearest >= std::min(first, kKeepsOff) - kAbout, "[mb-circle-off] it came within " << nearest << " m of where he was");
        meter.Check({}, "[mb-circle-stuck] round where he was");
    }
}

TEST_CASE("world: circling: struck again and again from out of its sight it goes on from place to place, and leaves soon after the last") {
    constexpr double kBetween = 0.17, kFor = 20.0, kWithin = 5.0;
    // From one place, and by turns from two 10 m apart. Reckoned for this floor: where it finds no place to go to it looks
    // about once more, and that is seldom enough here.
    for (const std::vector<Math::Vec3>& sides : {std::vector<Math::Vec3>{kMiddle}, std::vector<Math::Vec3>{{5.0F, 0.0F, 10.0F}, {15.0F, 0.0F, 10.0F}}}) {
        CAPTURE(sides.size());
        FloorMatch match(kOnGuard, {10.0F, 0.0F, 16.0F});
        match.Kill(match.shooter); // it would come to see him
        std::vector<float> walked{0.0F};
        std::optional<Math::Vec3> going;
        std::optional<std::uint64_t> since;
        int turnedOff = 0;
        for (std::uint64_t step = 0; step < Ticks(kFor); ++step) {
            if (step % Ticks(kBetween) == 0) match.Strike(sides[step / Ticks(kBetween) % sides.size()]);
            const Math::Vec3 before = match.Feet();
            match.Run(1);
            walked.push_back(walked.back() + OverGround(before, match.Feet()));
            // In one going round it takes another place only once it has come to the last.
            const auto now = match.Circling();
            const auto next = now ? match.Next() : std::nullopt;
            if (going && now == since && !(next && OverGround(*next, *going) == 0.0F) && OverGround(match.Feet(), *going) > sim::kArriveMetres + 0.1F) ++turnedOff;
            if (next || now != since) going = next;
            since = now;
        }
        float least = walked.back();
        for (std::size_t i = Ticks(kWithin); i < walked.size(); ++i) least = std::min(least, walked[i] - walked[i - Ticks(kWithin)]);
        CHECK_MESSAGE(least > 3.0F, "[mb-circle-fire] the least it walked in " << kWithin << " s: " << least);
        CHECK_MESSAGE(turnedOff == 0, "[mb-circle-fire] steps it was turned off its way in: " << turnedOff);
        CHECK_MESSAGE(match.Until([&] { return match.Does() == "walk_off"; }, 15.0), "[mb-circle-fire] then it leaves: " << match.Does());
    }
}

TEST_CASE("world: circling: shot from behind on its way from one place to another it is after him at once") {
    FloorMatch match;
    const Math::Vec3 next{10.0F, 0.0F, 18.0F};
    match.LooksThenGoes({10.0F, 0.0F, 4.0F}, next);
    REQUIRE(match.Until([&] { return match.Does() == "go_a" && match.Feet().z > kMiddle.z + 1.0F; }, 6.0));
    match.Put(match.shooter, match.Ahead(-6.0F));
    REQUIRE(match.Shoot(match.Feet() + Math::Vec3{0.0F, 0.75F, 0.0F}).target == match.monster);
    REQUIRE_MESSAGE(OverGround(match.Feet(), next) > 3.0F, "the premise: it has some way to go yet");
    CHECK_MESSAGE(match.Until([&] { return match.Does() == "chase"; }, 0.7), "[mb-circle-shot] " << match.Does());
}

TEST_CASE("world: circling: whoever stands before it is made out, though the place it goes to next is behind it") {
    for (const std::string does : {"look", "go_a"}) {
        CAPTURE(does);
        FloorMatch match;
        match.LooksThenGoes({10.0F, 0.0F, 16.0F}, {10.0F, 0.0F, 2.0F});
        REQUIRE(match.Until([&] { return match.Does() == does; }, 4.0));
        // On its way it would be past him before it suspects him: there it all but did so already.
        if (does == "go_a") {
            match.World().GetMut<PW::MonsterBrain>(match.monster)->notices = {
                {match.shooter, {.share = 0.97F * match.Brain().sight.waryAt, .seenTick = TickOf(match.World())}}};
        }
        match.Put(match.shooter, match.Ahead(7.0F));
        REQUIRE_MESSAGE(match.Until([&] { return match.Does() == "watch"; }, 4.0), "[mb-circle-watch] " << match.Does());
        CHECK_MESSAGE(match.Until([&] { return match.Does() == "chase"; }, 1.5), "[mb-circle-watch] " << match.Does());
    }
}

TEST_CASE("world: circling: it chases round the training arena's block, door and targets and is stuck nowhere") {
    for (const std::uint8_t open : {std::uint8_t{0}, std::uint8_t{1}}) {
        CAPTURE(open);
        TrainingMatch match;
        SetOnOff(match.World(), PW::SceneEntity(1), open);
        match.Run(static_cast<int>(Ticks(2.0)));
        match.Hunts({12.5F, 0.0F, 7.9F}, kTrainingRound.front());
        StuckMeter meter(match.World(), match.monster);
        // Slower than it, or it would lose him.
        Follows(match, meter, kTrainingRound, 3.0F, 3.0);
        meter.Check({}, "[mb-circle-stuck] after him");
        CHECK_MESSAGE(meter.walked > 40.0F, "[mb-circle-stuck] it walked " << meter.walked << " m");
        CHECK_MESSAGE(OverGround(match.Feet(), kTrainingRound.back()) < 2.0F, "[mb-circle-stuck] it is at him: " << OverGround(match.Feet(), kTrainingRound.back()));
    }
}

TEST_CASE("world: circling: home right behind the training arena's block it walks round it and is stuck nowhere") {
    const Math::Vec3 home{10.0F, 0.0F, 7.9F};
    OneMonster<ThinkingMatch> match(Furnished(*ContentAsShipped(), Point(701, kShipped, home, 0.0F, kOnGuard)), 0, 0, Math::Vec3{0.6F, 0.0F, 19.4F});
    match.World().GetMut<PW::MonsterBody>(match.monster)->feet = {10.3F, 0.0F, 12.1F};
    StuckMeter meter(match.World(), match.monster);
    for (std::uint64_t step = 0; step < Ticks(14.0); ++step) {
        match.Run(1);
        meter.Look();
    }
    meter.Check({}, "[mb-circle-stuck] home");
    CHECK_MESSAGE(OverGround(match.Feet(), home) <= sim::kArriveMetres + 0.01F, "[mb-circle-stuck] it is at " << At(match.Feet()));
}

TEST_CASE("world: circling: when it looks back as it leaves is drawn each time, from between its brain's two") {
    FloorMatch match;
    const Stay leaves = StayIn(match.Brain(), "walk_off");
    std::set<std::uint64_t> times;
    for (int again = 0; again < 6; ++again) {
        match.Tell(match.Feet());
        REQUIRE_MESSAGE(match.Until([&] { return match.Does() == "walk_off"; }, 12.0), "[mb-look-back] " << match.Does());
        const std::uint64_t began = TickOf(match.World());
        REQUIRE_MESSAGE(match.Until([&] { return match.Does() == "look_back"; }, 10.0), "[mb-look-back] " << match.Does());
        const std::uint64_t took = TickOf(match.World()) - began;
        CHECK_MESSAGE((took >= leaves.least && took <= leaves.most), "[mb-look-back] steps: " << took);
        times.insert(took);
        REQUIRE(match.Until([&] { return match.Does() == "calm"; }, 3.0));
    }
    CHECK_MESSAGE(times.size() > 1U, "[mb-look-back] the same each time");
}

TEST_CASE("world: circling: the shipped one that does not search leaves whom it lost alone, and comes to whoever strikes it unseen") {
    const std::string off = std::string(kOnGuard) + R"(, "search": false)";
    SUBCASE("lost") {
        FloorMatch match(off, {10.0F, 0.0F, 4.0F});
        const Math::Vec3 seen = match.Ahead(5.0F);
        match.Put(match.shooter, seen);
        REQUIRE(match.Until([&] { return match.Does() == "chase"; }, 5.0));
        match.Put(match.shooter, {0.6F, 0.0F, 19.4F});
        match.Run(static_cast<int>(Ticks(0.1)));
        const float lost = OverGround(match.Feet(), seen);
        CHECK_MESSAGE(match.Deeds(match.monster, 4, 12.0) == (std::vector<std::string>{"gaze", "walk_off", "look_back", "calm"}), "[mb-circle-off-switch]");
        CHECK_MESSAGE(OverGround(match.Feet(), seen) >= lost, "[mb-circle-off-switch] it came nearer");
    }
    SUBCASE("struck") {
        FloorMatch match(off);
        const Math::Vec3 from{10.0F, 0.0F, 4.0F};
        bool stared = false;
        float nearest = OverGround(match.Feet(), from);
        for (std::uint64_t step = 0; step < Ticks(12.0); ++step) {
            if (step % Ticks(0.25) == 0) match.Strike(from);
            match.Run(1);
            stared = stared || match.Does() == "stare";
            CHECK_FALSE_MESSAGE(match.Circling(), "[mb-circle-off-switch]");
            nearest = std::min(nearest, OverGround(match.Feet(), from));
        }
        CHECK_MESSAGE(stared, "[mb-circle-off-switch] first it stares that way");
        CHECK_MESSAGE(nearest <= kAbout, "[mb-circle-off-switch] it came within " << nearest << " m");
    }
}
