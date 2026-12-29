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

std::vector<SkyNumbers> NumbersAt(const std::span<const SkyLook> course, const CoursePlace& place) {
    std::vector<SkyNumbers> mixed = course[place.from].numbers;
    const std::vector<SkyNumbers>& to = course[place.to].numbers;
    for (std::size_t i = 0; i < mixed.size(); ++i) {
        for (std::size_t k = 0; k < mixed[i].values.size(); ++k) {
            mixed[i].values[k] = std::lerp(mixed[i].values[k], to[i].values[k], static_cast<double>(place.share));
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
