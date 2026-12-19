#pragma once

#include <cstdint>
#include <string>
#include <string_view>

#include "engine/base/Error.hpp"
#include "engine/base/Result.hpp"
#include "engine/timeline/Timeline.hpp"

// Reading and writing the gyo.timeline Data Contract, version 1
// (docs/architecture/target/v2/timeline.zh-Hant.md section 3). Reading goes
// through the JSON Module and ends in Timeline::Make, so a read timeline keeps
// every rule of Validate. A tool writes the same format with Serialize.

namespace GYO::Engine::Timeline {

inline constexpr std::string_view kSchema = "gyo.timeline";
inline constexpr std::int64_t kVersion = 1;

enum class TimelineFileCode : std::uint8_t {
    // The text is not JSON.
    BadJson = 1,
    // schema is not gyo.timeline, or version is not 1.
    BadVersion = 2,
    // A field is missing, has the wrong kind, holds a word the contract does
    // not have, or is one the contract does not have.
    BadField = 3,
    // The fields are well formed but the timeline breaks a rule of Validate;
    // the detail starts with Validate's code.
    BadTimeline = 4,
};

[[nodiscard]] constexpr const char* ToString(const TimelineFileCode code) noexcept {
    switch (code) {
    case TimelineFileCode::BadJson: return "BadJson";
    case TimelineFileCode::BadVersion: return "BadVersion";
    case TimelineFileCode::BadField: return "BadField";
    case TimelineFileCode::BadTimeline: return "BadTimeline";
    }
    return "Unknown";
}

using TimelineFileFailure = Base::Error<TimelineFileCode>;

// Reads a gyo.timeline document. A failure's detail names the field by JSON
// pointer (for BadTimeline, Validate's code and detail).
[[nodiscard]] Base::Result<Timeline, TimelineFileFailure> ParseTimeline(std::string_view utf8Json);

// The document of a timeline: two-space indentation, the contract's field
// order, every field written (optional ones too), one trailing newline.
// ParseTimeline of it gives the same TimelineData. A text field that is not
// valid UTF-8 (a timeline built by hand; a read one always is) cannot be
// written: BadField, with the JSON Module's message.
[[nodiscard]] Base::Result<std::string, TimelineFileFailure> SerializeTimeline(const Timeline& timeline);

} // namespace GYO::Engine::Timeline
