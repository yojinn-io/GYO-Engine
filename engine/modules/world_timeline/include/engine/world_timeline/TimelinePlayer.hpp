#pragma once

// The World end of timeline (docs/architecture/target/v2/timeline.zh-Hant.md
// section 4): the components a player entity carries and the Messages the
// advance System sends. world_timeline registers them; WorldTimelineModule.hpp
// has the Systems and the kind registration.

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "engine/asset/Handle.hpp"
#include "engine/kernel/Hash.hpp"
#include "engine/kernel/World.hpp"
#include "engine/timeline/Playhead.hpp"
#include "engine/timeline/Timeline.hpp"
#include "engine/timeline/TimelineLoader.hpp"

namespace GYO::Engine::WorldTimeline {

// The timeline a player plays: none, an asset (it plays once loaded; a reload
// keeps the time), or one the author made.
using TimelineRef =
    std::variant<std::monostate, Asset::Handle<Timeline::Timeline>, std::shared_ptr<const Timeline::Timeline>>;

// Which time moves the playhead: the World's active time (it stops while the
// game is paused) or real time (it does not).
enum class TimelineClock : std::uint8_t { Active = 1, Real = 2 };

// What a player does with what its tracks drive while its playhead does not
// play. Hold: it writes every frame, so nothing else can change those values
// (Bevy applies an animation every frame while it is among the active ones,
// paused and finished included, until stop() removes it: bevy_animation
// lib.rs:1096-1120, :1262-1297, :888-891; Unity's DirectorWrapMode.Hold).
// Release: it writes on the frame the playhead arrives and nothing after; the
// values are the author's, and what was not there on that frame is not tried
// again (Godot stops processing a player on pause and at the end,
// animation_player.cpp:651-653, :363-364, :306-310; Unity's
// DirectorWrapMode.None).
enum class TimelineHolding : std::uint8_t { Hold = 1, Release = 2 };

// What a player's playhead is doing.
enum class TimelineActivity : std::uint8_t {
    // No timeline (none given, or its asset is not loaded): the playhead does
    // not move and no track is written.
    Idle = 1,
    // It runs: its clock goes, it is not paused, its speed is not 0, and it
    // has not finished.
    Playing = 2,
    // It does not run and has not finished: its pause, its clock's, or speed 0.
    Paused = 3,
    // It has finished: at the end it moves toward, or skipped.
    Ended = 4,
};

// running: the clock goes, the playhead is not paused and its speed is not 0.
[[nodiscard]] constexpr TimelineActivity ActivityOf(const bool hasTimeline, const bool running,
                                                    const bool finished) noexcept {
    if (!hasTimeline) return TimelineActivity::Idle;
    if (finished) return TimelineActivity::Ended;
    return running ? TimelineActivity::Playing : TimelineActivity::Paused;
}

// Whether a player's tracks are written this frame (TimelineStatus::writing).
// Playing: every frame. Paused and Ended: every frame when the player holds
// (whilePaused, afterEnd); when it releases, only on a frame something changed
// (the playhead got there, by time or by a jump; the timeline was replaced;
// TimelineBindings changed).
[[nodiscard]] constexpr bool WritesTracks(const TimelineActivity activity, const bool changed,
                                          const TimelineHolding whilePaused, const TimelineHolding afterEnd) noexcept {
    switch (activity) {
    case TimelineActivity::Idle: return false;
    case TimelineActivity::Playing: return true;
    case TimelineActivity::Paused: return changed || whilePaused == TimelineHolding::Hold;
    case TimelineActivity::Ended: return changed || afterEnd == TimelineHolding::Hold;
    }
    return false;
}

// One timeline played on one entity (Bevy's AnimationPlayer). The author sets
// the timeline, the playhead's speed and pause, and asks for seeks and skips;
// the advance System moves the playhead and reports what it crosses. Writing
// playhead.time directly is a jump too: the advance System treats it as
// Seek(time, Crossing::Silent).
struct TimelinePlayer final {
    TimelineRef timeline;
    Timeline::Playhead playhead;
    TimelineClock clock = TimelineClock::Active;
    // While TimelineActivity::Paused: by default the timeline keeps what it
    // drives, since a pause is expected to resume.
    TimelineHolding whilePaused = TimelineHolding::Hold;
    // While TimelineActivity::Ended: by default it lets go, so the game takes
    // the entities back when a cutscene ends.
    TimelineHolding afterEnd = TimelineHolding::Release;

    // A jump the advance System makes on its next run, before it advances,
    // reporting what Timeline::Seek or Timeline::Skip reports. A later call
    // replaces an earlier one not yet made.
    struct SeekTo final {
        float time = 0.0F;
        Timeline::Crossing crossing = Timeline::Crossing::Silent;
        friend bool operator==(const SeekTo&, const SeekTo&) = default;
    };
    struct SkipToEnd final {
        friend bool operator==(const SkipToEnd&, const SkipToEnd&) = default;
    };
    using Jump = std::variant<SeekTo, SkipToEnd>;
    std::optional<Jump> jump;

    void Seek(const float time, const Timeline::Crossing crossing) { jump = Jump{SeekTo{time, crossing}}; }
    void Skip() { jump = Jump{SkipToEnd{}}; }

    friend bool operator==(const TimelinePlayer&, const TimelinePlayer&) = default;
};

// Whom a timeline's bindings name (Unity's SetGenericBinding, Unreal's
// possessables): binding name -> entity. Given by whoever starts the player,
// so one timeline plays on different entities.
struct TimelineBindings final {
    std::vector<std::pair<std::string, Kernel::EntityId>> entities;

    // Sets the entity of name, adding the name when it is not there.
    void Set(std::string name, const Kernel::EntityId entity) {
        for (auto& entry : entities) {
            if (entry.first == name) {
                entry.second = entity;
                return;
            }
        }
        entities.emplace_back(std::move(name), entity);
    }
    [[nodiscard]] std::optional<Kernel::EntityId> Find(const std::string_view name) const {
        for (const auto& entry : entities) {
            if (entry.first == name) return entry.second;
        }
        return std::nullopt;
    }
};

// Why one track was not written. The other tracks are written as usual;
// nothing stops (the error informs, the author decides: AGENTS §1-9).
enum class TimelineIssueCode : std::uint8_t {
    // Nobody registered the track's kind name (TimelineKinds).
    UnknownKind = 1,
    // The track is not of the shape registered for its kind: a curve of
    // another value type, segments for a curve, a curve for segments.
    WrongType = 2,
    // TimelineBindings has no entity for the binding name.
    NoBinding = 3,
    // The bound entity does not have the component the kind writes, or the
    // kind cannot write it (a field of fov on an orthographic projection).
    NoTarget = 4,
    // What a segment reads is not there: its asset failed to load, or has no
    // clip or part of the segment's names (a System that samples segments).
    NoSource = 5,
    // What a track reads was still loading. A player that holds or plays
    // writes the track once it is there; one that had let go does not.
    Waiting = 6,
};

[[nodiscard]] constexpr const char* ToString(const TimelineIssueCode code) noexcept {
    switch (code) {
    case TimelineIssueCode::UnknownKind: return "UnknownKind";
    case TimelineIssueCode::WrongType: return "WrongType";
    case TimelineIssueCode::NoBinding: return "NoBinding";
    case TimelineIssueCode::NoTarget: return "NoTarget";
    case TimelineIssueCode::NoSource: return "NoSource";
    case TimelineIssueCode::Waiting: return "Waiting";
    }
    return "Unknown";
}

struct TimelineIssue final {
    std::uint32_t track = 0;
    TimelineIssueCode code = TimelineIssueCode::UnknownKind;
    friend bool operator==(const TimelineIssue&, const TimelineIssue&) = default;
};

// What the Systems found, and what the advance System keeps between frames.
// Comes with TimelinePlayer (its initial value). The advance System writes it,
// and the player, only when a value changes.
struct TimelineStatus final {
    // What the playhead is doing, as of the advance System's last run.
    TimelineActivity activity = TimelineActivity::Idle;
    // The tracks are written this frame (WritesTracks). A System that writes
    // tracks writes only when this is set.
    bool writing = false;
    // What kept tracks from being written on the last frame the tracks were
    // written: at most one issue a track, ordered by track. The advance System
    // finds those of the timeline's data (UnknownKind, WrongType), the Systems
    // that write tracks the others. Kept while nothing is written, so a player
    // that let go still shows what was not there when it did; none while there
    // is no timeline. Changed through SetIssue.
    std::vector<TimelineIssue> issues;

    // The timeline is there (loaded, or the author's).
    [[nodiscard]] bool Ready() const noexcept { return activity != TimelineActivity::Idle; }

    // The issue of a track, or nothing.
    [[nodiscard]] std::optional<TimelineIssueCode> IssueOf(const std::uint32_t track) const noexcept {
        for (const TimelineIssue& issue : issues) {
            if (issue.track == track) return issue.code;
        }
        return std::nullopt;
    }
    // Sets the issue of a track; nothing: the track was written.
    void SetIssue(const std::uint32_t track, const std::optional<TimelineIssueCode> code) {
        auto at = issues.begin();
        while (at != issues.end() && at->track < track) ++at;
        const bool has = at != issues.end() && at->track == track;
        if (!code) {
            if (has) issues.erase(at);
        } else if (has) {
            at->code = *code;
        } else {
            issues.insert(at, TimelineIssue{track, *code});
        }
    }

    // A segment playing, by (track, segment), so leaving it needs no timeline.
    struct Playing final {
        std::uint32_t track = 0;
        std::uint32_t segment = 0;
        friend bool operator==(const Playing&, const Playing&) = default;
    };
    // The advance System's memory, not the author's to write: the timeline it
    // last saw (the reference itself), for an asset AssetView::Revision, and
    // whether it was there; the time it left the playhead at; whether the
    // playhead ran last frame; the segments playing.
    struct Memory final {
        TimelineRef seen;
        std::uint64_t seenRevision = 0;
        bool hadTimeline = false;
        float lastTime = 0.0F;
        bool ran = false;
        std::vector<Playing> playing;
        friend bool operator==(const Memory&, const Memory&) = default;
    };
    Memory memory;

    friend bool operator==(const TimelineStatus&, const TimelineStatus&) = default;
};

// A marker the playhead crossed (Advance, or a jump that reports).
struct TimelineMarker final {
    Kernel::EntityId player{};
    std::uint32_t marker = 0; // index into the timeline's markers
    std::string name;
    std::string payload;
};

// The playhead reached the end it moves toward (Wrap::Clamp), or was skipped.
struct TimelineFinished final {
    Kernel::EntityId player{};
};

// Why a segment entered or left (what happened; what to do about it is the
// reader's: a sound stops on Run, a pose may hold).
enum class TimelineSegmentCause : std::uint8_t {
    // The time came into it or left it while the playhead ran.
    Time = 1,
    // The playhead started or stopped running inside it (its pause, or its
    // clock's).
    Run = 2,
    // A jump: a seek or skip asked for, or the author wrote playhead.time.
    Jump = 3,
    // Another timeline, or another value of it (a reload).
    Replace = 4,
    // A loop went round from its end to its start (or back): the clip time
    // jumped though the segment may play on both sides.
    Loop = 5,
};

// A segment started or stopped playing. Every segment playing leaves before a
// jump, a replacement or a loop's turn, and those playing after it enter again
// from where they are. Whoever plays what the segment names (a sound, a
// skeletal clip) starts it from clipTime on entering and stops it on leaving.
struct TimelineSegment final {
    Kernel::EntityId player{};
    std::uint32_t track = 0;
    std::uint32_t segment = 0;
    bool entered = false;
    TimelineSegmentCause cause = TimelineSegmentCause::Time;
    // Entering: where in its clip the segment is (Timeline::ClipTime).
    float clipTime = 0.0F;
};

// Presentation state, outside the consistency hash (Design Invariant TL-5).
inline void HashValue(Kernel::Hasher&, const TimelinePlayer&) {}
inline void HashValue(Kernel::Hasher&, const TimelineBindings&) {}
inline void HashValue(Kernel::Hasher&, const TimelineStatus&) {}
inline void HashValue(Kernel::Hasher&, const TimelineMarker&) {}
inline void HashValue(Kernel::Hasher&, const TimelineFinished&) {}
inline void HashValue(Kernel::Hasher&, const TimelineSegment&) {}

} // namespace GYO::Engine::WorldTimeline
