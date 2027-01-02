#pragma once

// The Frame World's record of what the Client does not simulate (PV17; port declaration, segment 6): the other players
// and the monsters as the Match confirmed them, each state at its tick, shown at one timeline's tick a little behind the
// Match. The own player is the Sim World's prediction, written by the exchange.

#include "client/ClientExchange.hpp"
#include "object_fps_pvp/present/Interpolation.hpp"

#include "engine/base/Assert.hpp"
#include "engine/world_time/TimeTypes.hpp"

#include <cstddef>
#include <cstdint>
#include <deque>
#include <map>
#include <optional>
#include <set>
#include <string_view>
#include <vector>

namespace object_fps_pvp::client {

struct RemoteSample final {
    std::uint64_t tick = 0;
    std::optional<HeldView> held;
    std::optional<PW::PlayerBody> body;
    std::optional<PW::PlayerCombat> combat;
    std::optional<PW::HitLog> hits;
    std::optional<PW::ShotRecord> shot;
    std::optional<PW::PickupRecord> pickup;
};
struct MonsterSample final {
    std::uint64_t tick = 0;
    PW::MonsterBody body;
    PW::MonsterHealth health;
    PW::MonsterAct act;
    PW::MonsterMood mood;
};

template <typename Sample>
struct RemoteHistory final {
    std::deque<Sample> samples;            // ascending ticks
    std::optional<std::uint64_t> goneAt;   // the confirmed tick it left the Sim World at
};
struct RemoteView final {
    static constexpr bool kInSummary = false;
    present::InterpolationTimeline timeline;
    std::map<K::EntityId, RemoteHistory<RemoteSample>> players;
    std::map<K::EntityId, RemoteHistory<MonsterSample>> monsters;
    std::set<K::EntityId> here;  // the monsters of the area the own player is in, by the newest picture (MonsterSnapshot::here)
    // TimeShown of this frame, and of the frame before, which is what the player was looking at as it gave the controls
    // this frame reads.
    std::optional<double> shownAt;
    std::optional<double> shownBefore;
    bool fresh = false;                                // a picture came since the last frame
    GYO::Engine::WorldTime::Nanoseconds pictureAt = 0;  // the frame's time when the last one came
    std::optional<GYO::Engine::WorldTime::Nanoseconds> lastFrameAt;
};

// The tick the others are shown at: the timeline's; before it runs, the newest the Match confirmed (none, as in a World
// that is the authority itself: its own). What they did is timed on it, not on the own player's predicted step.
[[nodiscard]] double ShownTick(const RemoteView& remote, const ClientView& sim) noexcept;

// The Match tick a picture of them is of: the timeline's, or the newest state's once it is past that (a late picture is
// held). nullopt: they are not timed yet, or there is no state to show; a number said all the same would be about 0, and
// a shot judged there as far back as the rules let one.
[[nodiscard]] std::optional<double> TimeShown(const present::InterpolationTimeline& timeline, std::optional<std::uint64_t> newest) noexcept;

// ShownTick, but where the pictures are late no later than the newest: what is posed by the time waits with where it stands,
// and is what the Match judges a shot at it by, which is told TimeShown (as far back as its rules let it).
[[nodiscard]] double PosedTick(const RemoteView& remote, const ClientView& sim) noexcept;

// The System that moves the timeline (ClientWorld.cpp); what is shown on it comes after.
struct InterpolateRemotesSystem final {
    static constexpr std::string_view kName = "object_fps_pvp.InterpolateRemotes";
};

// a toward b by the fraction: what moves is blended, the rest is a's.
[[nodiscard]] RemoteSample Blend(const RemoteSample& a, const RemoteSample& b, double fraction);
[[nodiscard]] MonsterSample Blend(const MonsterSample& a, const MonsterSample& b, double fraction);

// Whether the timeline has passed the tick it left at (lightyear's delayed despawn; a timeline that does not run: at
// once).
template <typename Sample>
[[nodiscard]] bool Gone(const RemoteHistory<Sample>& history, const present::InterpolationTimeline& timeline) {
    return history.goneAt && (!timeline.synced || timeline.tick >= static_cast<double>(*history.goneAt));
}

// What to show of a history that has a sample: its state at the timeline's tick (a timeline that does not run: the
// newest). The samples no later frame needs go.
template <typename Sample>
[[nodiscard]] Sample ShownNow(RemoteHistory<Sample>& history, const present::InterpolationTimeline& timeline) {
    GYO_ASSERT(!history.samples.empty() && "a history without a sample has nothing to show");
    if (!timeline.synced) {
        if (history.samples.size() > 2) history.samples.erase(history.samples.begin(), history.samples.end() - 2);
        return history.samples.back();
    }
    std::vector<std::uint64_t> ticks;
    ticks.reserve(history.samples.size());
    for (const Sample& sample : history.samples) ticks.push_back(sample.tick);
    const std::size_t drop = present::Drainable(ticks, timeline.tick);
    history.samples.erase(history.samples.begin(), history.samples.begin() + static_cast<std::ptrdiff_t>(drop));
    ticks.erase(ticks.begin(), ticks.begin() + static_cast<std::ptrdiff_t>(drop));
    const present::Bracket bracket = present::BracketAt(ticks, timeline.tick);
    return bracket.end ? Blend(history.samples[bracket.start], history.samples[*bracket.end], bracket.fraction)
                       : history.samples[bracket.start];
}

} // namespace object_fps_pvp::client
