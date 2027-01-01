#pragma once

// All that is to be settled by looking, in one place. Metres and seconds.

namespace BossHall {

struct Numbers final {
    // How large it is, whichever size the hall has.
    float top = 13.0F;         // how high the heap goes on the whole
    float roof = 20.0F;
    float dollHeight = 8.0F;

    // The play.
    float inside = 3.5F;       // how far inside the wall the player has come in
    float scan = 2.5F;         // then red eyes go once round the dark wall; after them the way in is shut
    float scanWide = 9.0F;     // how much of the wall they are on at once, in hundredths
    float falls = 24.0F;       // how fast what shuts it falls: metres per second, each second
    float dark = 1.9F;         // from when it is shut to the first light in the hall; before, there is none
    float lights = 2.4F;       // ... and until all of it is on: the lamp over the middle first, then the screens
    float round = 5.0F;        // the eyes' way round the wall
    float held = 0.5F;         // all of them open, before it moves
    float calm = 0.8F;         // from its last pose of waking to its idle one

    // The other play: the way in comes down behind the player, and who is under it begins again. Metres are along the way.
    float trigger = 9.5F;      // how far the player has come when it begins: a third of the way
    float warns = 1.5F;        // the screens behind them flash red first
    float behind = 5.0F;       // all that is farther behind them than this comes down at once, then row by row
    float speed = 3.75F;       // ... this fast: a player runs 4.5 and walks crouched 1.9
    float ahead = 4.0F;        // the rows that flash before they come down
    float hush = 1.5F;         // all dark, from when the way in is shut to the red eyes
    float pause = 0.8F;        // ... and from them to the lamp
    float black = 1.1F;        // the one who was hit sees nothing, then it comes back
    float back = 0.6F;
    float quake = 0.03F;       // how far it shakes, in metres, when it is near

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
    float lamp = 1.6F;         // the light over the middle

    // The heap: how many monitors there are comes of these (the log says how many).
    float size = 1.0F;         // times every monitor's size
    float loose = 4.2F;        // for each metre of the radius: what lies on the floor before it
};
inline constexpr Numbers kNumbers{};

// The way in, from the hall's wall outwards: straight, then a right angle to +X. Nothing of the hall is seen from its far end.
inline constexpr float kHalfWide = 2.1F, kCorner = 4.3F, kOuter = 8.5F, kFarEnd = 24.0F;
inline constexpr float kStartX = kFarEnd - 2.0F, kStartZ = (kCorner + kOuter) / 2;  // where a player begins, facing -X
inline constexpr float kWay = kStartX + kHalfWide + kCorner;  // from there to the hall's wall, along the middle

// The sizes to choose from: each is an arena of its own.
struct Size final {
    const char* arena;
    float radius;   // to the wall's front; the map has room for 28 (make_content.py)
    float wakesAt;  // how near the middle the eyes begin
};
inline constexpr Size kSizes[]{{"boss_hall_45", 22.5F, 11.0F}, {"boss_hall_56", 28.0F, 13.0F}};

} // namespace BossHall
