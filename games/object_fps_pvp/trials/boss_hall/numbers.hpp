#pragma once

// All that is to be settled by looking, in one place. Metres and seconds.

namespace BossHall {

struct Numbers final {
    // The play.
    float wakesAt = 8.0F;      // how near the middle the eyes begin
    float round = 5.0F;        // the eyes' way round the wall
    float held = 0.5F;         // all of them open, before it moves
    float calm = 0.8F;         // from its last pose of waking to its idle one
    float dollHeight = 6.0F;

    // The screens while nothing happens: each shows one thing for shortest to shortest + longer seconds.
    float eyes = 0.30F;        // the share of them that is an eye, snow, a dull glow; the rest is dark
    float snow = 0.17F;
    float dull = 0.13F;
    float shortest = 0.9F;
    float longer = 3.2F;

    // The picture.
    float brightness = 1.15F;  // of the screens
    float split = 0.022F;      // how far the eyes' three colours are always apart, in half widths of an eye
    float shake = 1.0F;        // ... and how much they jump while it wakes
    float lamp = 1.0F;         // the light over the middle

    // The heap: how many monitors there are comes of these (about 1,950 in front, 1,500 behind them).
    float top = 9.8F;          // how high it goes on the whole
    float size = 1.0F;         // times every monitor's size
    int loose = 70;            // what lies on the floor before it
};
inline constexpr Numbers kNumbers{};

} // namespace BossHall
