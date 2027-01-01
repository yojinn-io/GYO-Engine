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

    // The rooms before it: the doors ahead slide open one by one, those behind stay open
    // or shut, as is chosen (Hall::Stay); the last always shuts. Metres are along the rooms.
    float opensAt = 0.5F;      // of a room's depth: who is that far in has its next door open
    float opens = 0.45F;       // how long a door takes to
    float shuts = 0.16F;       // ... and to shut, once the player is this far past it:
    float past = 0.9F;
    float mouth = 1.5F;        // two more in the hall, before the way in: dark until the last door has shut behind the player

    // The red eyes that come after the player over the floor and the walls. Who is among them loses health, until out of them.
    int eyesFrom = 2;          // how many doors have shut behind the player before they come
    float eyesAfter = 1.3F;    // ... and how long after the last of those
    float creeps = 2.2F;       // how fast they come: a player runs 4.5 and walks crouched 1.9
    float leash = 4.5F;        // never farther behind than this, or who runs would not see them
    float catches = 1.5F;      // where the doors stay open they come from the first room, and faster the farther behind: each metre
    float floods = 7.0F;       // over the leash adds this much a second, up to this
    float over = 1.2F;         // nor farther before the player: how much of them there is to run out of
    float drains = 5.0F;       // who stays among them has lost all of a full health after this
    float bites = 0.4F;        // ... some of it this often
    float hush = 1.8F;         // no eyes and no sound, from when the last door has shut to the red eyes of the hall
    float black = 1.1F;        // who has none left sees nothing, then it comes back
    float back = 0.6F;
    float room = 0.6F;         // how bright the rooms' own lamps are; the last one's half of the first's
    // A lantern on each side of the door ahead, never of the one behind, so that who looked back knows the way on again. What comes
    // puts the rooms' lamps out, not these.
    float lantern = 1.0F;      // how bright they are
    float lastLantern = 1.6F;  // ... times this at the last door, which opens on the dark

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
// Of its height, how high the top of its head is as it is awake: the rest is the fan behind it (run_mac.sh tall).
inline constexpr float kHead = 0.834F;
// How tall the doll can be made to compare, by turns; the first is the trial's own.
inline constexpr float kDollHeights[]{kNumbers.dollHeight, 10.0F, 12.0F};

// The way in: rooms of tatami in a row, straight to the hall; the first begins at 0 along them. The last one's door is before
// the heap, and under the heap it is dark.
inline constexpr int kRooms = 7;
inline constexpr float kDeep = 5.4F, kRoomHalf = 2.7F, kCeiling = 3.0F;  // three mats' lengths each way
inline constexpr float kPanel = 0.9F, kDoorHigh = 2.1F;                 // a door is four panels; the two in its middle slide
inline constexpr float kHalfWide = 2.1F;                                // of the way under the heap
inline constexpr float kHeapDeep = 2.25F;                               // from the last door to the hall's wall
inline constexpr float kWay = kRooms * kDeep;
inline constexpr float kStart = 1.5F;                                   // where a player begins, facing the hall
// The lanterns' middle aside from the rooms' and before the door, half their width, their height (the last ones are higher).
inline constexpr float kLantern[]{2.28F, 0.30F, 0.13F, 0.72F};
inline constexpr float kLastLantern = 1.35F;
// The two in the hall: their middle aside from the way in, and how far before the wall: clear of what falls to shut it.
inline constexpr float kMouth[]{1.85F, 1.35F};
// How far along the rooms a place is, by its z with the hall's middle 0; past kWay: under the heap or in the hall.
inline constexpr float AlongTheRooms(const float z, const float hall) { return z + hall + kHeapDeep + kWay; }
inline constexpr float OnTheRooms(const float along, const float hall) { return along - kWay - kHeapDeep - hall; }

// The sizes to choose from: each is an arena of its own.
struct Size final {
    const char* arena;
    float radius;   // to the wall's front; the map has room for 28 (make_content.py)
    float wakesAt;  // how near the middle the eyes begin
};
inline constexpr Size kSizes[]{{"boss_hall_35", 17.5F, 8.5F}, {"boss_hall_45", 22.5F, 11.0F}};

} // namespace BossHall
