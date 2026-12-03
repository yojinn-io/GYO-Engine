#pragma once

#include <cstddef>
#include <cstdint>
#include <type_traits>
#include <span>
#include <string>
#include <variant>
#include <vector>

#include "engine/base/Error.hpp"
#include "engine/base/Result.hpp"
#include "engine/math/linear/Quaternion.hpp"
#include "engine/math/linear/Vec3.hpp"
#include "engine/math/linear/Vec4.hpp"
#include "engine/math/scalar/Keyframes.hpp"

// A timeline: tracks of values and clips laid out on one time line, and
// markers (docs/architecture/target/v2/timeline.zh-Hant.md). Plain data and
// pure functions: no World, no clock, no kinds. What a track drives is its
// kind, a name the World end looks up; whom it drives is its binding, a name
// the one who plays it maps to an entity. Both are values, never fields.

namespace GYO::Engine::Timeline {

// What a time outside [0, duration] means (the model Module's clips use the
// same rule).
using Wrap = Math::TimeWrap;

// A curve's value type. The order is the order of CurveValues's alternatives.
enum class ValueType : std::uint8_t {
    Float = 1,
    Vec3 = 2,
    Quat = 3,
    Color = 4, // linear RGBA
    Bool = 5,
    String = 6,
};

// How a curve moves from one key to the next.
enum class Interp : std::uint8_t {
    // Holds the key's value until the next key.
    Step = 1,
    // Straight to the next key's value; a Quat by shortest-path slerp.
    Linear = 2,
    // A curve through every key, shaped by the keys on either side
    // (Catmull-Rom on the keys' times, Barry and Goldman's form): Float, Vec3
    // and Color only.
    Smooth = 3,
};

// Linear RGBA.
using Color = Math::Vec4;

// The keys of one curve: times strictly increasing within [0, duration], and
// for each key its value and how the curve leaves it toward the next key (the
// last key's interpolation is never used).
template <class T>
struct CurveKeys final {
    std::vector<float> times;
    std::vector<T> values;
    std::vector<Interp> interps;
};

// A curve of one value type; the alternative's index plus one is its
// ValueType.
using CurveValues = std::variant<CurveKeys<float>, CurveKeys<Math::Vec3>, CurveKeys<Math::Quaternion>,
                                 CurveKeys<Color>, CurveKeys<bool>, CurveKeys<std::string>>;

[[nodiscard]] constexpr ValueType ValueTypeOf(const CurveValues& curve) noexcept {
    return static_cast<ValueType>(curve.index() + 1);
}

// The alternatives' order is ValueType's: one place ties them.
static_assert(std::is_same_v<std::variant_alternative_t<static_cast<std::size_t>(ValueType::Float) - 1, CurveValues>,
                             CurveKeys<float>>);
static_assert(std::is_same_v<std::variant_alternative_t<static_cast<std::size_t>(ValueType::Vec3) - 1, CurveValues>,
                             CurveKeys<Math::Vec3>>);
static_assert(std::is_same_v<std::variant_alternative_t<static_cast<std::size_t>(ValueType::Quat) - 1, CurveValues>,
                             CurveKeys<Math::Quaternion>>);
static_assert(std::is_same_v<std::variant_alternative_t<static_cast<std::size_t>(ValueType::Color) - 1, CurveValues>,
                             CurveKeys<Color>>);
static_assert(std::is_same_v<std::variant_alternative_t<static_cast<std::size_t>(ValueType::Bool) - 1, CurveValues>,
                             CurveKeys<bool>>);
static_assert(std::is_same_v<std::variant_alternative_t<static_cast<std::size_t>(ValueType::String) - 1, CurveValues>,
                             CurveKeys<std::string>>);
static_assert(std::variant_size_v<CurveValues> == static_cast<std::size_t>(ValueType::String));

// "Clip asset plays from start to end": a sound, a skeletal clip, a camera
// path. Where in the clip it is at a time t in [start, end) is offset +
// (t - start) * speed.
struct Segment final {
    float start = 0.0F;
    float end = 0.0F;
    std::string asset; // an asset id
    std::string clip;  // a clip inside the asset, or empty
    float offset = 0.0F;
    float speed = 1.0F;
    // What the kind that reads the segment makes of it (timeline_model: the
    // model node followed); the core never reads it, as Marker::payload.
    std::string payload;
    friend bool operator==(const Segment&, const Segment&) = default;
};

using Segments = std::vector<Segment>;

// One track: a curve or a row of segments.
struct Track final {
    std::string kind;    // what it drives, looked up by the World end
    std::string binding; // whom it drives, mapped by the one who plays it
    std::variant<CurveValues, Segments> body;
};

// A named instant, reported when the time crosses it.
struct Marker final {
    float time = 0.0F;
    std::string name;
    std::string payload;
    // Reported by Skip too when Skip passes it.
    bool onSkip = false;
    friend bool operator==(const Marker&, const Marker&) = default;
};

struct TimelineData final {
    float duration = 0.0F;
    Wrap wrap = Wrap::Clamp;
    std::vector<Track> tracks;
    // Ascending by time (equal times keep their order).
    std::vector<Marker> markers;
};

// The code of the first rule a TimelineData breaks, in the order Validate
// checks them (tracks in order, then the markers).
enum class TimelineCode : std::uint8_t {
    // The duration is not finite or is negative.
    BadDuration = 1,
    // A track's kind or binding is empty.
    BadTrack = 2,
    // A curve has no keys; its times, values and interpolations differ in
    // count; or a time is not finite, not strictly increasing or outside
    // [0, duration]; or a value is not finite.
    BadKeys = 3,
    // A key's interpolation is one its value type does not take: a Bool or
    // String moves by Step only, a Quat by Step or Linear; or it is not one of
    // Interp's values.
    BadInterp = 4,
    // A segment's start, end, offset or speed is not finite; its start is
    // after its end or before 0, or its end after the duration; or its asset
    // is empty.
    BadSegment = 5,
    // A marker's time is not finite or is outside [0, duration]; the markers
    // are not ascending; or the duration is 0 (no time passes, so no marker
    // would ever be crossed).
    BadMarker = 6,
};

[[nodiscard]] constexpr const char* ToString(const TimelineCode code) noexcept {
    switch (code) {
    case TimelineCode::BadDuration: return "BadDuration";
    case TimelineCode::BadTrack: return "BadTrack";
    case TimelineCode::BadKeys: return "BadKeys";
    case TimelineCode::BadInterp: return "BadInterp";
    case TimelineCode::BadSegment: return "BadSegment";
    case TimelineCode::BadMarker: return "BadMarker";
    }
    return "Unknown";
}

using TimelineFailure = Base::Error<TimelineCode>;

// The rules above. The detail names the track, key, segment or marker.
[[nodiscard]] Base::Result<void, TimelineFailure> Validate(const TimelineData& data);

// A TimelineData that keeps the rules, and what playing it needs ready (the
// markers' times). Immutable once made.
class Timeline final {
public:
    [[nodiscard]] static Base::Result<Timeline, TimelineFailure> Make(TimelineData data);

    [[nodiscard]] const TimelineData& Data() const noexcept { return data_; }
    [[nodiscard]] float Duration() const noexcept { return data_.duration; }
    [[nodiscard]] Wrap WrapMode() const noexcept { return data_.wrap; }
    // markers[i].time for each marker i.
    [[nodiscard]] std::span<const float> MarkerTimes() const noexcept { return markerTimes_; }

private:
    explicit Timeline(TimelineData data);

    TimelineData data_;
    std::vector<float> markerTimes_;
};

} // namespace GYO::Engine::Timeline
