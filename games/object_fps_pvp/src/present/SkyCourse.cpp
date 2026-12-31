#include "object_fps_pvp/present/SkyCourse.hpp"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <numbers>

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

struct TimedValue final {
    double at = 0.0;
    double value = 0.0;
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
    return speeds;
}

// A number at a time, by those it has at some times (one at least, forward). After the last: as it is, or going on with the
// speed it has there.
double Through(const std::vector<TimedValue>& points, const double now, const bool goesOn) {
    if (points.size() == 1) return points.front().value;
    std::vector<double> longs(points.size() - 1);
    std::vector<double> straight(longs.size());
    for (std::size_t part = 0; part < longs.size(); ++part) {
        longs[part] = points[part + 1].at - points[part].at;
        straight[part] = (points[part + 1].value - points[part].value) / longs[part];
    }
    const std::vector<double> speeds = SpeedsOn(straight, longs);
    if (now >= points.back().at) return points.back().value + (goesOn ? speeds.back() * (now - points.back().at) : 0.0);
    const auto next = std::ranges::upper_bound(points, now, {}, &TimedValue::at);
    const auto to = static_cast<std::size_t>(std::distance(points.begin(), next));
    const std::size_t from = to - 1;
    const double share = (now - points[from].at) / longs[from];
    const double rest = 1.0 - share;
    // The cubic with these values and speeds at its two ends, from the straight way between them.
    return std::lerp(points[from].value, points[to].value, share) +
           share * rest * longs[from] * (rest * (speeds[from] - straight[from]) - share * (speeds[to] - straight[from]));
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
                                  const std::optional<double> limit) {
    if (!limit) return course.front().numbers;
    const double limitSeconds = *limit;
    const std::vector<TimedLook> timed = OnTheClock(course, after, limitSeconds);
    const double now = moment <= 1.0F || !after ? static_cast<double>(moment) * limitSeconds
                                                : limitSeconds + (static_cast<double>(moment) - 1.0) * static_cast<double>(after->seconds);
    const double end = timed.back().at;
    std::vector<SkyNumbers> mixed = timed.back().look->numbers;
    for (std::size_t i = 0; i < mixed.size(); ++i) {
        const SkyNumbers* surged = nullptr;
        if (after && after->surge) {
            const auto found = std::ranges::find(after->surge->to, mixed[i].name, &SkyNumbers::name);
            if (found != after->surge->to.end()) surged = &*found;
        }
        for (std::size_t k = 0; k < mixed[i].values.size(); ++k) {
            std::vector<TimedValue> points;
            for (const TimedLook& each : timed) {
                // One that surges goes on past the limit as the round had it: held there, it would slow down before it.
                if (surged == nullptr || each.at <= limitSeconds) points.push_back({each.at, each.look->numbers[i].values[k]});
            }
            double& value = mixed[i].values[k];
            value = Through(points, now, surged != nullptr);
            if (surged == nullptr) continue;
            const double to = surged->values[k];
            value = now >= end ? to : value + (to - Through(points, end, true)) * std::exp2((now - end) / static_cast<double>(after->surge->doublesSeconds));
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

CameraTilt SwingOf(const float degrees, const float seconds) noexcept {
    const float most = degrees * std::numbers::pi_v<float> / 180.0F;
    // Two notes each, so that it does not swing evenly; their shares are 1 together, so that it is never past the most.
    const auto swing = [&](const float slow, const float fast) { return most * (0.65F * std::sin(seconds * slow) + 0.35F * std::sin(seconds * fast)); };
    return {swing(62.0F, 97.0F), swing(53.0F, 88.0F)};
}

CameraTilt CameraTiltAt(const SkyAfterLimit& after, const float gone) noexcept {
    const std::vector<SkyCameraShake>& shake = after.cameraShake;
    if (shake.empty()) return {};
    const float at = std::min(gone, shake.back().at);
    const CoursePlace place = PlaceAmong(std::span<const SkyCameraShake>(shake), at);
    return SwingOf(std::lerp(shake[place.from].degrees, shake[place.to].degrees, place.share), at * after.seconds);
}

} // namespace object_fps_pvp::present
