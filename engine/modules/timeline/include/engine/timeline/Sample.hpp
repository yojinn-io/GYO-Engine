#pragma once

#include <string>

#include "engine/timeline/Timeline.hpp"

// Reading a timeline at a time: pure functions of their arguments. Curves have
// a value at every time, whatever came before; segments say whether they play
// and where in their clip they are. The keys come from a Timeline (or a
// TimelineData Validate accepts); other keys are a Programmer Error.

namespace GYO::Engine::Timeline {

// The curve's value at time t in seconds. Before the first key is the first
// key's value, after the last key the last key's; between two keys the
// earlier key's interpolation decides. Smooth takes the keys on either side
// of the two (or the two themselves at the ends), with their times
// (Godot's Math::cubic_interpolate_in_time, core/math/math_funcs.h:422-432).
[[nodiscard]] float Sample(const CurveKeys<float>& keys, float t);
[[nodiscard]] Math::Vec3 Sample(const CurveKeys<Math::Vec3>& keys, float t);
[[nodiscard]] Math::Quaternion Sample(const CurveKeys<Math::Quaternion>& keys, float t);
[[nodiscard]] Color Sample(const CurveKeys<Color>& keys, float t);
[[nodiscard]] bool Sample(const CurveKeys<bool>& keys, float t);
[[nodiscard]] const std::string& Sample(const CurveKeys<std::string>& keys, float t);

// Whether the segment plays at time t: start <= t < end.
[[nodiscard]] constexpr bool Plays(const Segment& segment, const float t) noexcept {
    return segment.start <= t && t < segment.end;
}

// Where in its clip the segment is at time t: offset + (t - start) * speed.
[[nodiscard]] constexpr float ClipTime(const Segment& segment, const float t) noexcept {
    return segment.offset + (t - segment.start) * segment.speed;
}

} // namespace GYO::Engine::Timeline
