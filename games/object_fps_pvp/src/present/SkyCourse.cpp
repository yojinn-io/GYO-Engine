#include "object_fps_pvp/present/SkyCourse.hpp"

#include <algorithm>
#include <cmath>
#include <iterator>

namespace object_fps_pvp::present {

namespace {

// Of a list that has an entry at 0 and goes forward.
template <typename Entry> CoursePlace PlaceAmong(const std::span<const Entry> entries, const float progress) noexcept {
    const auto next = std::ranges::upper_bound(entries, progress, {}, &Entry::at);
    const auto to = static_cast<std::size_t>(std::distance(entries.begin(), next));
    if (to == 0) return {};
    const std::size_t from = to - 1;
    if (to == entries.size()) return {from, from, 0.0F};
    return {from, to, (progress - entries[from].at) / (entries[to].at - entries[from].at)};
}

// A look and when it is, in seconds from the round's start.
struct TimedLook final {
    double at = 0.0;
    const SkyLook* look = nullptr;
};

std::vector<TimedLook> OnTheClock(const std::span<const SkyLook> course, const std::optional<SkyAfterLimit>& after, const double limitSeconds) {
    std::vector<TimedLook> timed;
    for (const SkyLook& look : course) timed.push_back({static_cast<double>(look.at) * limitSeconds, &look});
    if (!after) return timed;
    for (const SkyLook& look : after->looks) {
        const double at = limitSeconds + static_cast<double>(look.at) * static_cast<double>(after->seconds);
        // The first is the course's last look: there already, where that one is at the limit itself.
        if (at > timed.back().at) timed.push_back({at, &look});
    }
    return timed;
}

// The speed on a point of a curve, of those of the straight ways to it and from it and how long they are: their weighted
// harmonic mean, and 0 where the values turn or stand (Fritsch and Butland's, as the usual PCHIP). With it the curve does
// not go past a point, which a mean of the two does.
double SpeedOn(const double before, const double beforeLong, const double after, const double afterLong) noexcept {
    if (before * after <= 0.0) return 0.0;
    const double weightBefore = 2.0 * afterLong + beforeLong;
    const double weightAfter = afterLong + 2.0 * beforeLong;
    return (weightBefore + weightAfter) / (weightBefore / before + weightAfter / after);
}

// The speed on every point of a curve, by the straight ways' speeds and how long they are (two at least).
std::vector<double> SpeedsOn(const std::vector<double>& straight, const std::vector<double>& longs) {
    const std::size_t last = straight.size();
    if (last == 1) return {straight[0], straight[0]};
    std::vector<double> speeds(last + 1);
    for (std::size_t i = 1; i < last; ++i) speeds[i] = SpeedOn(straight[i - 1], longs[i - 1], straight[i], longs[i]);
    // The ends have one way only: the speed with which the curve is not bent there, so that it neither starts nor ends slower.
    speeds.front() = (3.0 * straight.front() - speeds[1]) / 2.0;
    speeds.back() = (3.0 * straight.back() - speeds[last - 1]) / 2.0;
    // Before a much faster way the mean is so fast that the slower one, whose length is given, would first slow down to make
    // up for it. This is the most with which it does not.
    for (std::size_t i = 1; i < last; ++i) {
        if (std::abs(straight[i]) <= std::abs(straight[i - 1])) continue;
        const double most = 3.0 * straight[i - 1] - 2.0 * speeds[i - 1];
        if (most * straight[i - 1] > 0.0 && std::abs(speeds[i]) > std::abs(most)) speeds[i] = most;
    }
    return speeds;
}

} // namespace

float CourseProgress(const std::uint64_t tick, const std::uint64_t startTick, const std::optional<std::uint64_t> limitTick) noexcept {
    if (!limitTick || tick <= startTick) return 0.0F;
    if (tick >= *limitTick) return 1.0F;
    return static_cast<float>(static_cast<double>(tick - startTick) / static_cast<double>(*limitTick - startTick));
}

CoursePlace PlaceIn(const std::span<const SkyLook> course, const float progress) noexcept { return PlaceAmong(course, progress); }

SkyMoment MomentOf(const std::span<const SkyLook> course, const std::optional<SkyAfterLimit>& after, const float moment) noexcept {
    if (moment <= 1.0F || !after) return {course, PlaceIn(course, moment)};
    return {after->looks, PlaceIn(after->looks, moment - 1.0F)};
}

float LightScaleAt(const std::span<const SkyLook> course, const CoursePlace& place) noexcept {
    return std::lerp(course[place.from].lightScale, course[place.to].lightScale, place.share);
}

std::vector<SkyNumbers> NumbersAt(const std::span<const SkyLook> course, const std::optional<SkyAfterLimit>& after, const float moment,
                                  const double limitSeconds) {
    const std::vector<TimedLook> timed = OnTheClock(course, after, limitSeconds);
    const double now = moment <= 1.0F || !after ? static_cast<double>(moment) * limitSeconds
                                                : limitSeconds + (static_cast<double>(moment) - 1.0) * static_cast<double>(after->seconds);
    const auto next = std::ranges::upper_bound(timed, now, {}, &TimedLook::at);
    if (next == timed.begin()) return timed.front().look->numbers;
    if (next == timed.end()) return timed.back().look->numbers;
    const auto to = static_cast<std::size_t>(std::distance(timed.begin(), next));
    const std::size_t from = to - 1;
    std::vector<SkyNumbers> mixed = timed[from].look->numbers;
    std::vector<double> longs(timed.size() - 1);
    for (std::size_t part = 0; part < longs.size(); ++part) longs[part] = timed[part + 1].at - timed[part].at;
    std::vector<double> straight(longs.size());
    const double share = (now - timed[from].at) / longs[from];
    const double rest = 1.0 - share;
    for (std::size_t i = 0; i < mixed.size(); ++i) {
        for (std::size_t k = 0; k < mixed[i].values.size(); ++k) {
            const auto value = [&](const std::size_t look) { return timed[look].look->numbers[i].values[k]; };
            for (std::size_t part = 0; part < longs.size(); ++part) straight[part] = (value(part + 1) - value(part)) / longs[part];
            const std::vector<double> speeds = SpeedsOn(straight, longs);
            // The cubic with these values and speeds at its two ends, from the straight way between them.
            mixed[i].values[k] = std::lerp(value(from), value(to), share) +
                                 share * rest * longs[from] * (rest * (speeds[from] - straight[from]) - share * (speeds[to] - straight[from]));
        }
    }
    return mixed;
}

std::optional<SkyFog> FogAt(const std::span<const SkyFog> fog, const float progress) noexcept {
    if (fog.empty()) return std::nullopt;
    const CoursePlace place = PlaceAmong(fog, progress);
    const SkyFog& a = fog[place.from];
    const SkyFog& b = fog[place.to];
    const float density = std::lerp(a.density, b.density, place.share);
    if (density <= 0.0F) return std::nullopt;
    return SkyFog{progress, a.color + (b.color - a.color) * place.share, density};
}

std::optional<SkyFog> FogOf(const std::span<const SkyFog> fog, const std::optional<SkyAfterLimit>& after, const float moment) noexcept {
    return moment <= 1.0F || !after ? FogAt(fog, moment) : FogAt(after->fog, moment - 1.0F);
}

} // namespace object_fps_pvp::present
