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

// Whether a player keeps writing what its tracks drive while it does not
// move. Hold: every frame, so nothing else can change those values (Bevy
// keeps applying a paused or finished animation until it is stopped,
// bevy_animation lib.rs:1235-1290, :580-582, :888-891). Release: once
// everything is written it writes nothing, and the entities are the author's
// (Godot stops processing on pause and at the end, animation_player.cpp:651-653,
// :363-364, :835).
enum class TimelineHolding : std::uint8_t { Hold = 1, Release = 2 };

// One timeline played on one entity (Bevy's AnimationPlayer). The author sets
// the timeline, the playhead's speed and pause, and asks for seeks and skips;
// the advance System moves the playhead and reports what it crosses. Writing
// playhead.time directly is a jump too: the advance System treats it as
// Seek(time, Crossing::Silent).
struct TimelinePlayer final {
    TimelineRef timeline;
    Timeline::Playhead playhead;
    TimelineClock clock = TimelineClock::Active;
    // While paused (the playhead's pause, or its clock's): by default the
    // timeline keeps the entities, since a pause is expected to resume.
    TimelineHolding whilePaused = TimelineHolding::Hold;
    // After the end (finished, a skip included): by default it lets them go,
    // so the game takes them back when a cutscene ends.
    TimelineHolding afterEnd = TimelineHolding::Release;

    // A jump the advance System makes on its next run, before it advances,
    // reporting what Timeline::Seek or Timeline::Skip reports. A later call
    // replaces an earlier one not yet made.
    struct SeekTo final {
        float time = 0.0F;
        Timeline::Crossing crossing = Timeline::Crossing::Silent;
    };
    struct SkipToEnd final {};
    using Jump = std::variant<SeekTo, SkipToEnd>;
    std::optional<Jump> jump;

    void Seek(const float time, const Timeline::Crossing crossing) { jump = Jump{SeekTo{time, crossing}}; }
    void Skip() { jump = Jump{SkipToEnd{}}; }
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

// Why one track wrote nothing this frame. The other tracks are written as
// usual; nothing stops (the error informs, the author decides: AGENTS §1-9).
enum class TimelineIssueCode : std::uint8_t {
    // No registered kind has the curve's kind name.
    UnknownKind = 1,
    // The kind's value type is not the curve's.
    WrongType = 2,
    // TimelineBindings has no entity for the binding name.
    NoBinding = 3,
    // The bound entity does not have the component the kind writes, or the
    // kind cannot write it (a field of fov on an orthographic projection).
    NoTarget = 4,
    // What a segment reads is not there: its asset failed to load, or has no
    // clip or part of the segment's names (a System that samples segments).
    NoSource = 5,
};

[[nodiscard]] constexpr const char* ToString(const TimelineIssueCode code) noexcept {
    switch (code) {
    case TimelineIssueCode::UnknownKind: return "UnknownKind";
    case TimelineIssueCode::WrongType: return "WrongType";
    case TimelineIssueCode::NoBinding: return "NoBinding";
    case TimelineIssueCode::NoTarget: return "NoTarget";
    case TimelineIssueCode::NoSource: return "NoSource";
    }
    return "Unknown";
}

struct TimelineIssue final {
    std::uint32_t track = 0;
    TimelineIssueCode code = TimelineIssueCode::UnknownKind;
    friend bool operator==(const TimelineIssue&, const TimelineIssue&) = default;
};

// What the Systems found this frame, and what the advance System keeps
// between frames. Comes with TimelinePlayer (its initial value).
struct TimelineStatus final {
    // The timeline is there (loaded, or the author's); no track is written
    // while it is not.
    bool ready = false;
    // This frame's issues. A track that cannot be written is tried again
    // every frame, and its issue is there every frame, until it is written.
    std::vector<TimelineIssue> issues;
    // Counts the times the segments started over (another timeline or another
    // value of it, a jump, a loop's turn): with the playhead's time, it tells
    // a System that writes tracks whether a value it wrote may have changed
    // (TimelineWrites).
    std::uint64_t generation = 0;

    // The advance System's memory, not the author's to write: the timeline it
    // last saw (the reference itself, so a replaced one is told apart without
    // reading it), for an asset AssetView::Revision, and whether it was there;
    // the time it left the playhead at; whether the playhead was running; the
    // segments playing, by (track, segment), so leaving them needs no timeline.
    struct Playing final {
        std::uint32_t track = 0;
        std::uint32_t segment = 0;
        friend bool operator==(const Playing&, const Playing&) = default;
    };
    TimelineRef seen;
    std::uint64_t seenRevision = 0;
    bool hadTimeline = false;
    float lastTime = 0.0F;
    bool wasRunning = false;
    std::vector<Playing> playing;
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
