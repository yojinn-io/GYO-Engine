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

// One timeline played on one entity (Bevy's AnimationPlayer). The author sets
// the timeline, the playhead's speed and pause, and asks for seeks and skips;
// the advance System moves the playhead and reports what it crosses.
struct TimelinePlayer final {
    TimelineRef timeline;
    Timeline::Playhead playhead;
    TimelineClock clock = TimelineClock::Active;

    // A jump the advance System makes on its next run, before it advances,
    // reporting what Timeline::Seek or Timeline::Skip reports. A later call
    // replaces an earlier one not yet made.
    struct Jump final {
        bool skip = false;
        float time = 0.0F;
        Timeline::Crossing crossing = Timeline::Crossing::Silent;
    };
    std::optional<Jump> jump;

    void Seek(const float time, const Timeline::Crossing crossing) { jump = Jump{false, time, crossing}; }
    void Skip() { jump = Jump{true, 0.0F, Timeline::Crossing::Silent}; }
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
};

[[nodiscard]] constexpr const char* ToString(const TimelineIssueCode code) noexcept {
    switch (code) {
    case TimelineIssueCode::UnknownKind: return "UnknownKind";
    case TimelineIssueCode::WrongType: return "WrongType";
    case TimelineIssueCode::NoBinding: return "NoBinding";
    case TimelineIssueCode::NoTarget: return "NoTarget";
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
    // This frame's issues, in track order within each System.
    std::vector<TimelineIssue> issues;

    // The advance System's memory: which value of the timeline it last saw
    // (the value, and for an asset AssetView::Revision), the time it left the
    // playhead at, and which segments were playing (one flag per segment,
    // segment tracks in order).
    const Timeline::Timeline* seen = nullptr;
    std::uint64_t seenRevision = 0;
    float lastTime = 0.0F;
    std::vector<std::uint8_t> playing;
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

// A segment started or stopped playing: entered when the time comes into it
// while the playhead runs, the playhead starts running inside it, or a jump
// or reload lands in it; left when the time leaves it, the playhead stops
// running (paused, or its clock paused) or a jump or reload leaves it. Whoever
// plays what the segment names (a sound, a skeletal clip) starts it from
// clipTime on entering and stops it on leaving.
struct TimelineSegment final {
    Kernel::EntityId player{};
    std::uint32_t track = 0;
    std::uint32_t segment = 0;
    bool entered = false;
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
