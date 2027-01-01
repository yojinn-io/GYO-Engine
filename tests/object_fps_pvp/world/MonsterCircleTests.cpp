// What the shipped stalker does about somebody it has lost, or who strikes it unseen (assets' brains/stalker.json;
// pvp-monster-melee-brains declaration 6.1: A8 to A11b, A13), from outside: it keeps off where he was and goes round it, is
// after him the moment it sees him, and gets stuck nowhere. The monster is the shipped one.
#include <doctest/doctest.h>

#include "MonsterBrainTestSupport.hpp"
#include "MonsterStuckSupport.hpp"
#include "MonsterTestSupport.hpp"
#include "MonsterWayTestSupport.hpp"
#include "TrainingArenaSupport.hpp"
#include "WorldTestSupport.hpp"

#include "object_fps_pvp/sim/Brain.hpp"
#include "object_fps_pvp/sim/GroundDirection.hpp"
#include "object_fps_pvp/world/Doors.hpp"
#include "object_fps_pvp/world/MonsterMind.hpp"
#include "object_fps_pvp/world/MonsterPatrol.hpp"
#include "object_fps_pvp/world/MonsterRoute.hpp"
#include "object_fps_pvp/world/WalkableGround.hpp"

#include "engine/math/scalar/Angle.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <set>
#include <string>
#include <variant>
#include <vector>

namespace {
using namespace object_fps_pvp::test;
namespace sim = object_fps_pvp::sim;

const std::string kShipped = "hooded_spirit";
// How far off the ring it goes round in a body on its way may be.
constexpr float kAbout = 0.5F;
// How much longer than its brain's own seconds a test waits for it: for turning about, setting out, and a few thoughts.
constexpr double kSpare = 2.0;

template <class Match>
struct Stalks : OneMonster<Match> {
    using OneMonster<Match>::OneMonster;
    using OneMonster<Match>::Brain;
    // Since when it has been going round where he was (nullopt: it is not).
    std::optional<std::uint64_t> Circling() {
        const auto circle = static_cast<std::uint32_t>(&Named("circle") - Brain().states.data());
        const auto& standing = this->Mind(this->monster).standing;
        return standing ? sim::CameTo(Brain(), *standing, circle) : std::nullopt;
    }
    // Where it goes next, once it has picked that.
    std::optional<Math::Vec3> Next() {
        const auto& pick = this->World().template Get<PW::MonsterPatrol>(this->monster)->pick;
        return pick ? pick->at : std::nullopt;
    }
    // The longest it stays in a state it leaves after a time, in seconds, or rests there.
    double Longest(const std::string& state) { return Asks(Brain(), state, sim::BrainConditionKind::InState, true); }
    double Rests(const std::string& state) { return std::get<sim::Rest>(Named(state).action).toSeconds; }
    // How long it takes for so far where it goes in a state.
    double Walks(const std::string& state, const float metres) {
        return static_cast<double>(metres / (std::get<sim::GoTo>(Named(state).action).speedScale * this->Kind().movementAbility.value().movementSpeed));
    }
    // It is after him, whom it sees there.
    void Hunts(const Math::Vec3& seen) {
        this->Put(this->shooter, seen);
        const double certain = std::ranges::max(Brain().sight.zones, {}, &sim::SightZone::farSeconds).farSeconds;
        REQUIRE_MESSAGE(this->Until([&] { return this->Does() == "chase"; }, certain + Longest("spot") + kSpare), "the premise: it hunts him, and does '" << this->Does() << "'");
    }
    const sim::BrainState& Named(const std::string& state) {
        const auto named = std::ranges::find(Brain().states, state, &sim::BrainState::name);
        REQUIRE_MESSAGE(named != Brain().states.end(), "no state " << state);
        return *named;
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
        Stalks::Hunts(seen);
    }
};

// On a floor with nothing on it but the test's own boxes, from its middle.
constexpr Math::Vec3 kMiddle{10.0F, 0.0F, 10.0F};
// Its surface goes no farther than a body does, 0.5 m to 19.5 m: to a place beyond that it would walk until it gives up as
// stuck. In squares of 1.5 m, drawn to 19.5 m but from 0 m, for a square's edge is rounded to the nearest: these two, which
// do not stand there, keep the first row on either side out of it.
const std::vector<Math::Aabb> kDrawnEdges{{{0.0F, 0.0F, 0.0F}, {0.3F, 1.0F, 20.0F}}, {{0.0F, 0.0F, 0.0F}, {20.0F, 1.0F, 0.3F}}};
struct FloorMatch : Stalks<MindMatch> {
    // square: of the surface. In 144 of 1.5 m a look for a place, which looks at 256 at most, comes to the far side; the way
    // round a box wants finer ones.
    explicit FloorMatch(const std::string& more = kOnGuard, const Math::Vec3& at = kMiddle, const std::vector<Math::Aabb>& boxes = {}, const float square = 1.5F)
        : Stalks(Furnished(*ContentAsShipped(), Point(701, kShipped, at, 0.0F, more)), boxes) {
        Disarm(monster);
        std::vector<Math::Aabb> drawn = boxes;
        drawn.insert(drawn.end(), kDrawnEdges.begin(), kDrawnEdges.end());
        World().ResourceMut<PW::WalkableGround>()->surfaces.clear();
        World().ResourceMut<PW::WalkableGround>()->surfaces.push_back(DrawnOver(drawn, square, BodyOf(Kind())));
        World().ResourceMut<PW::GameRules>()->arena.nav = sim::ArenaNav{};
    }
    // Struck from there it looks about, and next goes where the test says.
    void LooksThenGoes(const Math::Vec3& from, const Math::Vec3& place) {
        Strike(from);
        REQUIRE(Until([&] { return Does() == "look" && Next(); }, kSpare));
        World().GetMut<PW::MonsterPatrol>(monster)->pick->at = place;
    }
};
} // namespace

TEST_CASE("world: circling: where it loses him it stops, and then goes from one place round there to another, not in to where he was") {
    // Where it stands, where it last sees him, and where he is gone to. Reckoned with the baked surface for
    // some hundreds of monsters and times: what was drawn here left all but one in a hundred a second place to go to in its
    // time, and none saw him again.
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
        REQUIRE(match.Until([&] { return !match.Mind(match.monster).seesTarget; }, kSpare));
        const Math::Vec3 halted = match.Feet();
        REQUIRE_MESSAGE(match.Until([&] { return match.Circling().has_value(); }, GivesUp(match.Brain()) + kSpare), "[mb-circle] " << match.Does());
        CHECK_MESSAGE(OverGround(match.Feet(), halted) < 0.05F, "[mb-circle-halt] it went on " << OverGround(match.Feet(), halted) << " m without seeing him");

        const float keepsOff = match.Brain().places.at(std::get<sim::GoTo>(match.Named("go_a").action).picked).from;
        CHECK_MESSAGE(keepsOff > 2.0F * kAbout, "[mb-circle-off] its brain has it keep off at all: " << keepsOff);
        StuckMeter meter(match.World(), match.monster);
        const float first = OverGround(match.Feet(), lost.seen);
        const std::uint64_t over = TickOf(match.World()) + StayIn(match.Brain(), "circle").most;
        Math::Vec3 looked = match.Feet();
        int legs = 0;
        bool underWay = false;
        float nearest = first, nearestStop = keepsOff;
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
        CHECK_MESSAGE(nearestStop >= keepsOff - kAbout, "[mb-circle-off] it stopped " << nearestStop << " m from where he was");
        CHECK_MESSAGE(nearest >= std::min(first, keepsOff) - kAbout, "[mb-circle-off] it came within " << nearest << " m of where he was");
        meter.Check({}, "[mb-circle-stuck] round where he was");
    }
}

TEST_CASE("world: circling: struck again and again from out of its sight it goes on from place to place, and leaves soon after the last") {
    constexpr double kBetween = 0.17, kFor = 20.0, kWithin = 5.0;
    // From one place, and by turns from two 10 m apart. On a bare floor: where it finds no place to go to, eight draws in a row,
    // it looks about once more where it is, and comes less far in that time. Between the walls of the training arena that is so
    // for one monster in a hundred, here for one or two in a thousand.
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
    REQUIRE(match.Until([&] { return match.Does() == "go_a" && match.Feet().z > kMiddle.z + 1.0F; }, match.Rests("look") + kSpare));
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
        REQUIRE(match.Until([&] { return match.Does() == does; }, match.Rests("look") + kSpare));
        // On its way it would be past him before it suspects him: there it all but did so already.
        if (does == "go_a") {
            match.World().GetMut<PW::MonsterBrain>(match.monster)->notices = {
                {match.shooter, {.share = 0.97F * match.Brain().sight.waryAt, .seenTick = TickOf(match.World())}}};
        }
        match.Put(match.shooter, match.Ahead(7.0F));
        REQUIRE_MESSAGE(match.Until([&] { return match.Does() == "watch"; }, match.Rests("look") + kSpare), "[mb-circle-watch] " << match.Does());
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

// (pvp-monster-keeps-noticed. Without its turned_away_seconds it would turn to its way, see him no more, turn back to him, and so on
// where it is.)
TEST_CASE("world: circling: round a low wall it sees him over it comes to him, though its way leads aside of him") {
    const Math::Vec3 stands{11.0F, 0.0F, 8.0F}, prey{10.5F, 0.0F, 12.3F};
    FloorMatch match(kOnGuard, stands, {{{5.0F, 0.0F, 9.0F}, {15.0F, 0.8F, 9.5F}}}, 0.5F);
    match.Hunts(prey);
    // From where it stands, by the wall's end, to him.
    REQUIRE(match.Until([&] { return match.World().Get<PW::MonsterRoute>(match.monster)->corners.size() > 2U; }, kSpare));
    const std::vector<Math::Vec3> corners = match.World().Get<PW::MonsterRoute>(match.monster)->corners;
    const float aside = std::abs(Math::WrapRadians(sim::YawTo(corners[0], corners[1]).value() - sim::YawTo(corners[0], prey).value()));
    const sim::BodySize &itself = match.Kind().bodySize, &him = match.World().Resource<PW::GameRules>()->characters.Player().bodySize;
    const float metres = Math::Distance(corners[0] + Math::Vec3{0.0F, itself.eyeHeight, 0.0F}, prey + Math::Vec3{0.0F, him.eyeHeight, 0.0F});
    REQUIRE_MESSAGE(!sim::SecondsToNotice(match.Brain().sight, metres, aside, false), "the premise: turned to its way it has him in no zone: " << aside / kDegree);
    float way = 0.0F;
    for (std::size_t i = 1; i < corners.size(); ++i) way += OverGround(corners[i - 1], corners[i]);
    // As near as its brain has it come.
    const std::vector<sim::BrainCondition>& faces = match.Named("face").when;
    const auto within = std::ranges::find(faces, sim::BrainConditionKind::TargetWithin, &sim::BrainCondition::is);
    REQUIRE(within != faces.end());
    const float there = itself.radius + him.radius + static_cast<float>(within->value) + 0.05F;
    CHECK_MESSAGE(match.Until([&] { return OverGround(match.Feet(), prey) < there; }, match.Walks("chase", way) + kSpare),
                  "[mk-low-wall] it is " << OverGround(match.Feet(), prey) << " m from him and does '" << match.Does() << "'");
}

TEST_CASE("world: circling: home right behind the training arena's block it walks round it and is stuck nowhere") {
    const Math::Vec3 home{10.0F, 0.0F, 7.9F};
    Stalks<ThinkingMatch> match(Furnished(*ContentAsShipped(), Point(701, kShipped, home, 0.0F, kOnGuard)), 0, 0, Math::Vec3{0.6F, 0.0F, 19.4F});
    match.World().GetMut<PW::MonsterBody>(match.monster)->feet = {10.3F, 0.0F, 12.1F};
    StuckMeter meter(match.World(), match.monster);
    for (std::uint64_t step = 0; step < Ticks(match.Walks("calm", 10.0F) + kSpare); ++step) {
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
        REQUIRE_MESSAGE(match.Until([&] { return match.Does() == "walk_off"; }, match.Longest("stare") + match.Longest("peer") + kSpare), "[mb-look-back] " << match.Does());
        const std::uint64_t began = TickOf(match.World());
        REQUIRE_MESSAGE(match.Until([&] { return match.Does() == "look_back"; }, match.Longest("walk_off") + kSpare), "[mb-look-back] " << match.Does());
        const std::uint64_t took = TickOf(match.World()) - began;
        CHECK_MESSAGE((took >= leaves.least && took <= leaves.most), "[mb-look-back] steps: " << took);
        times.insert(took);
        REQUIRE(match.Until([&] { return match.Does() == "calm"; }, match.Longest("look_back") + kSpare));
    }
    CHECK_MESSAGE(times.size() > 1U, "[mb-look-back] the same each time");
}

TEST_CASE("world: circling: the shipped one that does not search leaves whom it lost alone, and comes to whoever strikes it unseen") {
    const std::string off = std::string(kOnGuard) + R"(, "search": false)";
    SUBCASE("lost") {
        FloorMatch match(off, {10.0F, 0.0F, 4.0F});
        const Math::Vec3 seen = match.Ahead(5.0F);
        match.Hunts(seen);
        match.Put(match.shooter, {0.6F, 0.0F, 19.4F});
        match.Run(static_cast<int>(ThoughtOf(match.Brain())));
        const float lost = OverGround(match.Feet(), seen);
        const double leaves = GivesUp(match.Brain()) + match.Longest("walk_off") + match.Longest("look_back") + kSpare;
        CHECK_MESSAGE(match.Deeds(match.monster, 4, leaves) == (std::vector<std::string>{"gaze", "walk_off", "look_back", "calm"}), "[mb-circle-off-switch]");
        CHECK_MESSAGE(OverGround(match.Feet(), seen) >= lost, "[mb-circle-off-switch] it came nearer");
    }
    SUBCASE("struck") {
        FloorMatch match(off);
        const Math::Vec3 from{10.0F, 0.0F, 4.0F};
        bool stared = false;
        float nearest = OverGround(match.Feet(), from);
        const std::uint64_t comes = Ticks(match.Longest("stare") + match.Walks("check", nearest) + kSpare);
        for (std::uint64_t step = 0; step < comes; ++step) {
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

TEST_CASE("world: circling: struck as it peers about the shipped one goes round there if it searches, and if it does not stares there anew") {
    for (const bool searches : {true, false}) {
        CAPTURE(searches);
        FloorMatch match(std::string(kOnGuard) + R"(, "search": )" + (searches ? "true" : "false"));
        match.Tell(match.Feet());
        REQUIRE_MESSAGE(match.Until([&] { return match.Does() == "peer"; }, match.Longest("stare") + kSpare), "the premise: " << match.Does());
        match.Strike({10.0F, 0.0F, 4.0F});
        match.Run(static_cast<int>(ThoughtOf(match.Brain())));
        CHECK_MESSAGE(match.Does() == (searches ? "look" : "stare"), "[mb-circle-peer] " << match.Does());
        CHECK_MESSAGE(match.Circling().has_value() == searches, "[mb-circle-peer]");
    }
}
