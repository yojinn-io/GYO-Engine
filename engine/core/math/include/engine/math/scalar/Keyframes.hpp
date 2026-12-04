#pragma once

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>

#include "engine/base/Assert.hpp"
#include "engine/math/scalar/Scalar.hpp"

// Times of keyed values: the key search, wrapping a time into a duration and
// the instants a moving time crosses. Shared by the model Module's skeletal
// clips and the timeline Module's tracks, so the two keep one rule for each
// (docs/architecture/target/v2/cutscene-declaration.zh-Hant.md section 5.2).
// Pure functions of their arguments; times are seconds.

namespace GYO::Engine::Math {

// What a time outside [0, duration] means.
enum class TimeWrap : std::uint8_t {
    // Holds the ends: before 0 is the value at 0, after the duration the value
    // at the duration.
    Clamp = 1,
    // Repeats: the time modulo the duration (negative times count back from
    // the end). A duration of 0 is always at 0.
    Loop = 2,
};

// The first index whose time is not less than t, and the first whose time is
// greater than t, in ascending times: std::lower_bound and std::upper_bound
// without <algorithm> (see Scalar.hpp).
[[nodiscard]] inline std::size_t FirstAtLeast(const std::span<const float> times, const float t) noexcept {
    std::size_t first = 0;
    std::size_t count = times.size();
    while (count > 0) {
        const std::size_t half = count / 2;
        if (times[first + half] < t) {
            first += half + 1;
            count -= half + 1;
        } else {
            count = half;
        }
    }
    return first;
}

[[nodiscard]] inline std::size_t FirstAbove(const std::span<const float> times, const float t) noexcept {
    std::size_t first = 0;
    std::size_t count = times.size();
    while (count > 0) {
        const std::size_t half = count / 2;
        if (!(t < times[first + half])) {
            first += half + 1;
            count -= half + 1;
        } else {
            count = half;
        }
    }
    return first;
}

// The time as keyed values read it. Clamp needs no change of the time: every
// key lies in [0, duration], so a time outside it already takes the first or
// last value. Loop gives a time in [0, duration).
[[nodiscard]] inline float WrapTime(const float seconds, const float duration, const TimeWrap wrap) noexcept {
    if (wrap == TimeWrap::Clamp) return seconds;
    if (!(duration > 0.0F)) return 0.0F;
    float t = std::fmod(seconds, duration);
    if (t < 0.0F) t += duration;
    // A negative time just below a multiple rounds t + duration up to
    // duration itself; that is the same instant as 0.
    return t < duration ? t : 0.0F;
}

// Where a time falls among strictly increasing key times: between key low and
// key high = low + 1, a fraction s of the way, or on one key alone (low ==
// high, s == 0) before the first key, after the last or with a single key.
struct KeySpan final {
    std::size_t low = 0;
    std::size_t high = 0;
    float s = 0.0F;
};

// times must not be empty (Jolt SkeletalAnimation::Sample, binary search;
// Bevy's keyframe curves give the first and last values outside).
[[nodiscard]] inline KeySpan FindKeySpan(const std::span<const float> times, const float t) noexcept {
    GYO_ASSERT(!times.empty());
    // The first key later than t.
    const std::size_t high = FirstAbove(times, t);
    if (high == 0) return KeySpan{0, 0, 0.0F};
    if (high == times.size()) return KeySpan{high - 1, high - 1, 0.0F};
    const std::size_t low = high - 1;
    const float s = (t - times[low]) / (times[high] - times[low]);
    return KeySpan{low, high, s};
}

// The instants that a time crosses moving from `from` to `to` (TimeWrap::Loop
// times need not be wrapped). times are the instants, ascending, each within
// [0, duration]. Writes their indices to out in the order they are crossed and
// returns how many.
//
// Forward (from < to) crosses [from, to); backward (to < from) crosses
// (to, from]: consecutive intervals in one direction cross each instant once.
// TimeWrap::Clamp holds the time within [0, duration], and the interval that
// reaches the end (or, backward, the start) also crosses an instant there;
// turning back at that end crosses it again, as turning back anywhere leaves
// the instant the time stands on. TimeWrap::Loop crosses the end into the
// start (or back): the interval that reaches the end crosses the end's
// instants and the one leaving the start those on 0 (backward, the one that
// reaches the start those on 0 and the one leaving it the end's); an interval
// of a whole duration or more crosses each instant once, from where it starts.
// from == to, or a duration of 0, crosses nothing. out must hold times.size()
// indices.
[[nodiscard]] inline std::size_t CrossedInstants(const std::span<const float> times, const float from, const float to,
                                                 const float duration, const TimeWrap wrap,
                                                 const std::span<std::uint32_t> out) {
    GYO_ASSERT(out.size() >= times.size());
    GYO_ASSERT(std::isfinite(from) && std::isfinite(to) && std::isfinite(duration) && duration >= 0.0F);
    if (from == to || !(duration > 0.0F)) return 0;
    // Bevy's TriggeredEvents::from_animation (bevy_animation lib.rs:1455-1528):
    // forward [from, to), backward (to, from], split in two where a loop
    // crosses its end.
    const std::size_t count = times.size();
    const auto atLeast = [&times](const float t) { return FirstAtLeast(times, t); };
    const auto above = [&times](const float t) { return FirstAbove(times, t); };
    std::size_t written = 0;
    const auto up = [&](const std::size_t begin, const std::size_t end) {
        for (std::size_t i = begin; i < end; ++i) out[written++] = static_cast<std::uint32_t>(i);
    };
    const auto down = [&](const std::size_t begin, const std::size_t end) {
        for (std::size_t i = end; i > begin; --i) out[written++] = static_cast<std::uint32_t>(i - 1);
    };
    const bool forward = from < to;
    if (wrap == TimeWrap::Clamp) {
        const float f = Clamp(from, 0.0F, duration);
        const float g = Clamp(to, 0.0F, duration);
        if (forward) {
            // The interval that reaches the end also crosses the instants on it.
            up(atLeast(f), g == duration && f < duration ? count : atLeast(g));
        } else {
            down(g == 0.0F && f > 0.0F ? 0 : above(g), above(f));
        }
        return written;
    }
    const float span = forward ? to - from : from - to;
    const float p = WrapTime(from, duration, wrap);
    if (forward) {
        if (span >= duration) {
            // A whole loop or more: each instant once, from where it starts.
            up(atLeast(p), count);
            up(0, atLeast(p));
            return written;
        }
        const float q = p + span;
        // The interval that reaches the end crosses the instants on it, as
        // with TimeWrap::Clamp; the one that leaves the start crosses those on 0.
        up(atLeast(p), q >= duration ? count : atLeast(q));
        if (q > duration) up(0, atLeast(q - duration));
    } else {
        if (span >= duration) {
            const float top = p == 0.0F ? duration : p;
            down(0, above(top));
            down(above(top), count);
            return written;
        }
        // Backward the start is where the loop ends: the interval that
        // reaches it crosses the instants on 0, the one that leaves it those
        // on the end (from the end of the loop before).
        const float top = p == 0.0F ? duration : p;
        const float q = top - span;
        down(q <= 0.0F ? 0 : above(q), above(top));
        if (q < 0.0F) down(above(q + duration), count);
    }
    return written;
}

} // namespace GYO::Engine::Math
