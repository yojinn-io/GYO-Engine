#pragma once

#include <cstddef>
#include <cstdint>
#include <span>

#include "engine/timeline/Timeline.hpp"

// Where a timeline is being played: a plain value the player keeps and these
// functions move. They take the time that passed (no clock here) and report
// the markers crossed, as indices into the timeline's markers, in the order
// crossed; the crossing rule is Math::CrossedInstants's, the same as the
// model Module's clip events. Every out span must hold as many indices as the
// timeline has markers.

namespace GYO::Engine::Timeline {

struct Playhead final {
    // Seconds: within [0, duration] for Wrap::Clamp, [0, duration) for
    // Wrap::Loop (Skip leaves it on the end for either).
    float time = 0.0F;
    // Seconds of the timeline per second that passes; negative plays
    // backward. Finite.
    float speed = 1.0F;
    // A paused playhead does not move.
    bool paused = false;
    // It has reported reaching the end it moves toward; cleared when it moves
    // again or seeks.
    bool finished = false;
    friend bool operator==(const Playhead&, const Playhead&) = default;
};

// What one move did.
struct Step final {
    std::size_t crossed = 0; // marker indices written
    // Advance: Wrap::Clamp only, the time reached the end it moves toward
    // (the duration, or 0 playing backward) and had not reported it yet; once
    // per arrival. A loop never finishes by playing. Skip: either wrap, since
    // skipping is the author's "end it now" (a loop's only end).
    bool finished = false;
    // Advance, Wrap::Loop only: the time went round from one end to the other.
    bool wrapped = false;
};

// The time the timeline keeps for t: held within [0, duration] (Wrap::Clamp)
// or wrapped into [0, duration) (Wrap::Loop). What a player puts its playhead's
// time through when the timeline it plays is replaced (a reload), so the time
// stays where it was as far as the new duration allows.
[[nodiscard]] float Place(const Timeline& timeline, float t) noexcept;

// Moves by delta seconds (finite, not negative) times the speed; a paused
// playhead does not move and reports nothing. Wrap::Clamp stops at the ends;
// Wrap::Loop goes round.
[[nodiscard]] Step Advance(Playhead& playhead, const Timeline& timeline, float delta, std::span<std::uint32_t> crossed);

// What Seek reports of the markers between the old time and the new.
enum class Crossing : std::uint8_t {
    // As if it had played there (Bevy's seek_to, bevy_animation
    // lib.rs:724-728, whose next update triggers the events between): forward
    // or backward by the shortest way the wrap allows.
    Report = 1,
    // None (Bevy's set_seek_time, lib.rs:713-717).
    Silent = 2,
};

// Jumps to time t (finite; held or wrapped into the duration). Clears
// finished, so arriving at the end afterward reports it. Returns the markers
// written (none for Crossing::Silent).
[[nodiscard]] std::size_t Seek(Playhead& playhead, const Timeline& timeline, float t, Crossing crossing,
                               std::span<std::uint32_t> crossed);

// Goes to the end the playhead moves toward (the duration, or 0 playing
// backward) and pauses there, so the curves read their last values. Reports
// only the markers marked onSkip that lie on the way, and finished if it had
// not been reported (for either wrap: a skipped loop ends too).
[[nodiscard]] Step Skip(Playhead& playhead, const Timeline& timeline, std::span<std::uint32_t> crossed);

} // namespace GYO::Engine::Timeline
