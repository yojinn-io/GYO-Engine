#pragma once

// How a changing sky (Skies.hpp, Sky::course) looks at a moment of the round (v8-product-pvp-black-hole-sky declaration
// 2.1 and 3): how much of the leg's time limit is gone says which two looks it is between, and everything a look has is
// mixed by how far between them it is (its numbers along a smooth curve through all the looks); the fog likewise, by its
// own list. The round's part of the data knows no seconds: a shorter limit goes through the same looks faster.

#include "object_fps_pvp/present/Skies.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace object_fps_pvp::present {

// The share of the time limit that is gone: 0 up to the start, 1 from the limit on; 0 where there is no limit.
[[nodiscard]] float CourseProgress(std::uint64_t tick, std::uint64_t startTick, std::optional<std::uint64_t> limitTick) noexcept;

// Two looks of a course, by index, and the share of the second (0: the first alone). Past the last look: that one, twice.
struct CoursePlace final {
    std::size_t from = 0;
    std::size_t to = 0;
    float share = 0.0F;

    friend bool operator==(const CoursePlace&, const CoursePlace&) = default;
};

// The course has at least one look (ParseSkySettings).
[[nodiscard]] CoursePlace PlaceIn(std::span<const SkyLook> course, float progress) noexcept;

// Where a sky is at a moment: up to 1 how far the round is (CourseProgress), in its course; beyond, how far the time after
// the limit is, in the looks it has for that (none: its last look stays).
struct SkyMoment final {
    std::span<const SkyLook> looks;
    CoursePlace place;
};
[[nodiscard]] SkyMoment MomentOf(std::span<const SkyLook> course, const std::optional<SkyAfterLimit>& after, float moment) noexcept;

// The share of the light there.
[[nodiscard]] float LightScaleAt(std::span<const SkyLook> course, const CoursePlace& place) noexcept;

// The numbers at a moment as MomentOf's: each look has its own on its time, and between them each number goes on without a
// sudden change of its speed, never past the looks on either side of it (but one that surges: its growth is on top of them). The round and the time after the limit are one
// curve on the clock, so the speed goes on across the limit too: limitSeconds, more than 0, is what the round's part of
// the moment is a share of; none, a round without a limit: the first look. After the last look, or at a course's only one: as it is.
[[nodiscard]] std::vector<SkyNumbers> NumbersAt(std::span<const SkyLook> course, const std::optional<SkyAfterLimit>& after, float moment,
                                                std::optional<double> limitSeconds);

// The fog at that moment (nullopt: none, where the list is empty or the density 0).
[[nodiscard]] std::optional<SkyFog> FogAt(std::span<const SkyFog> fog, float progress) noexcept;
// ... at a moment as MomentOf's.
[[nodiscard]] std::optional<SkyFog> FogOf(std::span<const SkyFog> fog, const std::optional<SkyAfterLimit>& after, float moment) noexcept;

// How far the camera is off, up and to its side (radians), never further than its shake says ...
struct CameraTilt final {
    float pitch = 0.0F;
    float roll = 0.0F;
};
// ... of a shake of this many degrees that has gone on for so long.
[[nodiscard]] CameraTilt SwingOf(float degrees, float seconds) noexcept;
// ... at that share of the time after the limit (SkyAfterLimit::cameraShake).
[[nodiscard]] CameraTilt CameraTiltAt(const SkyAfterLimit& after, float gone) noexcept;

} // namespace object_fps_pvp::present
