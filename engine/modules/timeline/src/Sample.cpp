// SmoothBetween is ported from Godot (core/math/math_funcs.h, cubic_interpolate_in_time; 94fc09c62), modified. MIT
// License: licenses/Godot-LICENSE.txt.
#include "engine/timeline/Sample.hpp"

#include <cstddef>

#include "engine/base/Assert.hpp"
#include "engine/math/scalar/Keyframes.hpp"

namespace GYO::Engine::Timeline {
namespace {

float Mix(const float a, const float b, const float s) noexcept { return a + (b - a) * s; }
Math::Vec3 Mix(const Math::Vec3 a, const Math::Vec3 b, const float s) noexcept { return Math::Lerp(a, b, s); }
Color Mix(const Color a, const Color b, const float s) noexcept { return Math::Lerp(a, b, s); }

// Barry and Goldman's pyramid for a Catmull-Rom curve on non-uniform times,
// as Godot's Math::cubic_interpolate_in_time (core/math/math_funcs.h:422-432):
// from at time 0, to at toT, pre at preT (not after 0), post at postT (not
// before toT); weight is the fraction of the way from from to to. A
// neighbour that is the key itself (preT == 0, postT == toT) is the end case.
template <class T>
T SmoothBetween(const T& pre, const T& from, const T& to, const T& post, const float weight, const float toT,
                const float preT, const float postT) noexcept {
    const float t = toT * weight;
    const T a1 = Mix(pre, from, preT == 0.0F ? 0.0F : (t - preT) / -preT);
    const T a2 = Mix(from, to, toT == 0.0F ? 0.5F : t / toT);
    const T a3 = Mix(to, post, postT - toT == 0.0F ? 1.0F : (t - toT) / (postT - toT));
    const T b1 = Mix(a1, a2, toT - preT == 0.0F ? 0.0F : (t - preT) / (toT - preT));
    const T b2 = Mix(a2, a3, postT == 0.0F ? 1.0F : t / postT);
    return Mix(b1, b2, toT == 0.0F ? 0.5F : t / toT);
}

template <class T>
T Between(const CurveKeys<T>& keys, const Math::KeySpan& span) noexcept {
    const T& from = keys.values[span.low];
    const T& to = keys.values[span.high];
    switch (keys.interps[span.low]) {
    case Interp::Step: return from;
    case Interp::Linear:
        if constexpr (std::is_same_v<T, Math::Quaternion>) {
            return Math::Slerp(from, to, span.s);
        } else if constexpr (std::is_same_v<T, bool> || std::is_same_v<T, std::string>) {
            return from; // Validate refuses it
        } else {
            return Mix(from, to, span.s);
        }
    case Interp::Smooth:
        if constexpr (std::is_same_v<T, float> || std::is_same_v<T, Math::Vec3> || std::is_same_v<T, Color>) {
            // The neighbours outside the two keys, or the keys themselves at the ends.
            const std::size_t before = span.low == 0 ? span.low : span.low - 1;
            const std::size_t after = span.high + 1 == keys.times.size() ? span.high : span.high + 1;
            const float base = keys.times[span.low];
            return SmoothBetween(keys.values[before], from, to, keys.values[after], span.s,
                                 keys.times[span.high] - base, keys.times[before] - base,
                                 keys.times[after] - base);
        } else {
            return from; // Validate refuses it
        }
    }
    return from;
}

template <class T>
T SampleKeys(const CurveKeys<T>& keys, const float t) {
    GYO_ASSERT(!keys.times.empty() && keys.values.size() == keys.times.size() &&
               keys.interps.size() == keys.times.size());
    const Math::KeySpan span = Math::FindKeySpan(keys.times, t);
    if (span.low == span.high) return keys.values[span.low];
    return Between(keys, span);
}

} // namespace

float Sample(const CurveKeys<float>& keys, const float t) { return SampleKeys(keys, t); }
Math::Vec3 Sample(const CurveKeys<Math::Vec3>& keys, const float t) { return SampleKeys(keys, t); }
Math::Quaternion Sample(const CurveKeys<Math::Quaternion>& keys, const float t) { return SampleKeys(keys, t); }
Color Sample(const CurveKeys<Color>& keys, const float t) { return SampleKeys(keys, t); }
bool Sample(const CurveKeys<bool>& keys, const float t) { return SampleKeys(keys, t); }

// Step only: the value of the key at or before t, by reference.
const std::string& Sample(const CurveKeys<std::string>& keys, const float t) {
    GYO_ASSERT(!keys.times.empty() && keys.values.size() == keys.times.size());
    return keys.values[Math::FindKeySpan(keys.times, t).low];
}

} // namespace GYO::Engine::Timeline
