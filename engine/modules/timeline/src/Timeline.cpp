#include "engine/timeline/Timeline.hpp"

#include <cmath>
#include <cstddef>
#include <string>
#include <utility>

#include "engine/math/linear/Quaternion.hpp"
#include "engine/math/linear/Vec3.hpp"

namespace GYO::Engine::Timeline {
namespace {

using Failure = Base::Result<void, TimelineFailure>;

Failure Fail(const TimelineCode code, std::string message, std::string detail) {
    return Base::Err(TimelineFailure::Make(code, std::move(message), std::move(detail)));
}

std::string Where(const std::size_t track) { return "track " + std::to_string(track); }
std::string Where(const std::size_t track, const char* what, const std::size_t index) {
    return Where(track) + " " + what + " " + std::to_string(index);
}

bool Finite(const float v) noexcept { return std::isfinite(v); }
bool Finite(const Math::Vec3 v) noexcept { return Math::IsFinite(v); }
bool Finite(const Math::Quaternion q) noexcept { return Math::IsFinite(q); }
bool Finite(const Color c) noexcept { return Finite(c.x) && Finite(c.y) && Finite(c.z) && Finite(c.w); }
bool Finite(bool) noexcept { return true; }
bool Finite(const std::string&) noexcept { return true; }

template <class T>
constexpr bool TakesInterp(const Interp interp) noexcept {
    switch (interp) {
    case Interp::Step: return true;
    case Interp::Linear: return !std::is_same_v<T, bool> && !std::is_same_v<T, std::string>;
    case Interp::Smooth:
        return std::is_same_v<T, float> || std::is_same_v<T, Math::Vec3> || std::is_same_v<T, Color>;
    }
    return false;
}

template <class T>
Failure CheckCurve(const CurveKeys<T>& keys, const float duration, const std::size_t track) {
    if (keys.times.empty()) return Fail(TimelineCode::BadKeys, "a curve has no keys", Where(track));
    if (keys.values.size() != keys.times.size() || keys.interps.size() != keys.times.size()) {
        return Fail(TimelineCode::BadKeys, "a curve's times, values and interpolations differ in count", Where(track));
    }
    for (std::size_t i = 0; i < keys.times.size(); ++i) {
        const float t = keys.times[i];
        if (!Finite(t) || t < 0.0F || duration < t || (i > 0 && !(keys.times[i - 1] < t))) {
            return Fail(TimelineCode::BadKeys,
                        "a key's time is not finite, not strictly increasing or outside [0, duration]",
                        Where(track, "key", i));
        }
        if (!Finite(keys.values[i])) {
            return Fail(TimelineCode::BadKeys, "a key's value is not finite", Where(track, "key", i));
        }
    }
    for (std::size_t i = 0; i < keys.interps.size(); ++i) {
        if (!TakesInterp<T>(keys.interps[i])) {
            return Fail(TimelineCode::BadInterp, "a key's interpolation is not one its value type takes",
                        Where(track, "key", i));
        }
    }
    return {};
}

Failure CheckSegments(const Segments& segments, const float duration, const std::size_t track) {
    for (std::size_t i = 0; i < segments.size(); ++i) {
        const Segment& s = segments[i];
        if (!Finite(s.start) || !Finite(s.end) || !Finite(s.offset) || !Finite(s.speed) || s.start < 0.0F ||
            s.end < s.start || duration < s.end || s.asset.empty()) {
            return Fail(TimelineCode::BadSegment,
                        "a segment is not finite, not within [0, duration], ends before it starts or has no asset",
                        Where(track, "segment", i));
        }
    }
    return {};
}

} // namespace

Base::Result<void, TimelineFailure> Validate(const TimelineData& data) {
    const float duration = data.duration;
    if (!Finite(duration) || duration < 0.0F) {
        return Fail(TimelineCode::BadDuration, "the duration is not finite or is negative", {});
    }
    for (std::size_t track = 0; track < data.tracks.size(); ++track) {
        const Track& t = data.tracks[track];
        if (t.kind.empty() || t.binding.empty()) {
            return Fail(TimelineCode::BadTrack, "a track's kind or binding is empty", Where(track));
        }
        Failure checked = std::visit(
            [&](const auto& body) -> Failure {
                using Body = std::decay_t<decltype(body)>;
                if constexpr (std::is_same_v<Body, Segments>) {
                    return CheckSegments(body, duration, track);
                } else {
                    return std::visit([&](const auto& keys) { return CheckCurve(keys, duration, track); }, body);
                }
            },
            t.body);
        if (!checked) return checked;
    }
    if (!data.markers.empty() && !(duration > 0.0F)) {
        return Fail(TimelineCode::BadMarker, "a timeline of duration 0 has markers (no time passes, so none is crossed)",
                    "markers");
    }
    for (std::size_t i = 0; i < data.markers.size(); ++i) {
        const float t = data.markers[i].time;
        if (!Finite(t) || t < 0.0F || duration < t || (i > 0 && t < data.markers[i - 1].time)) {
            return Fail(TimelineCode::BadMarker, "a marker's time is not finite, outside [0, duration] or out of order",
                        "marker " + std::to_string(i));
        }
    }
    return {};
}

Base::Result<Timeline, TimelineFailure> Timeline::Make(TimelineData data) {
    if (auto checked = Validate(data); !checked) return Base::Err(std::move(checked).error());
    return Timeline(std::move(data));
}

Timeline::Timeline(TimelineData data) : data_(std::move(data)) {
    markerTimes_.reserve(data_.markers.size());
    for (const Marker& marker : data_.markers) markerTimes_.push_back(marker.time);
}

} // namespace GYO::Engine::Timeline
