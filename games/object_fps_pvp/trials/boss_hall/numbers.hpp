#pragma once

// All that is to be settled by looking, in one place. Metres and seconds.

namespace BossHall {

struct Numbers final {
    // How large it is, whichever size the hall has.
    float top = 13.0F;         // how high the heap goes on the whole
    float roof = 20.0F;
    float dollHeight = 12.0F;

    // The play. The red eyes that came after the player through the rooms go on like a fuse: out of the way in, to both sides at once along
    // the dark wall, and where they meet, behind the doll, it begins to wake.
    float inside = 1.8F;       // how far inside the wall the player has come in: past the heap's foot
    float arrives = 1.2F;      // from then the red eyes are at the wall after this at the latest, however far behind they were
    float scan = 2.5F;         // ... and have met after this
    float slow = 0.35F;        // how much of their speed on the wall they begin with, the rest comes as they go
    float scanWide = 9.0F;     // how much of the wall they are on at once on each side, in hundredths of all of it
    float clears = 1.0F;       // from when they are on the wall until none are left in the rooms, the first room's first; then the way in is shut
    float falls = 24.0F;       // how fast what shuts it falls: metres per second, each second
    float dark = 1.9F;         // how long all of that takes
    float lights = 1.2F;       // from when they have met until all of the hall is on: the lamp over the middle first
    float returns = 2.75F;     // from when they have met until the white eyes are back at the way in and all of them begin to shake: as its head is
                               // thrown back, whatever all of its rising takes
    float returnsFast = 0.35F;  // the white eyes on their way back from there to the way in: this much faster at first, slower at last
    float held = 0.5F;         // all of the screens eyes, once it is awake
    float calm = 0.8F;         // from its last pose of waking to its idle one

    // The rooms before it: the doors ahead slide open one by one, and stay open. Metres are along the rooms.
    float opensAt = 0.5F;      // of a room's depth: who is that far in has its next door open
    float opens = 0.45F;       // how long a door takes to
    float past = 0.9F;         // the player is through it, this far past it
    float mouth = 1.5F;        // two more on the other side of the last door: dark until the player is through it

    // The red eyes that come after the player over the floor and the walls. Who is among them loses health, until out of them.
    int eyesFrom = 2;          // how many doors the player is through before they come
    float eyesAfter = 1.3F;    // ... and how long after the last of those
    float creeps = 2.2F;       // how fast they come: a player runs 4.5 and walks crouched 1.9
    float leash = 4.5F;        // how far behind they are no faster than that
    float catches = 1.5F;      // they come from the first room, and faster the farther behind: each metre
    float floods = 7.0F;       // over the leash adds this much a second, up to this
    float over = 1.2F;         // nor farther before the player: how much of them there is to run out of
    float drains = 5.0F;       // who stays among them has lost all of a full health after this
    float bites = 0.4F;        // ... some of it this often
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
    float shake = 1.0F;        // ... and how much they jump from when all of them are white
    float lamp = 1.6F;         // the light over the middle

    // The heap: how many monitors there are comes of these (the log says how many).
    float size = 1.0F;         // times every monitor's size
    float loose = 4.2F;        // for each metre of the radius: what lies on the floor before it
};
inline constexpr Numbers kNumbers{};
// Of its height, how high the top of its head is as it is awake: the rest is the fan behind it (run_mac.sh tall).
inline constexpr float kHead = 0.834F;
// How tall the doll can be made to compare, by turns; the first is the trial's own.
inline constexpr float kDollHeights[]{kNumbers.dollHeight, 8.0F, 10.0F};

// The way in: rooms of tatami in a row, straight to the hall; the first begins at 0 along them. The last one's door is before
// the heap, and under the heap it is dark.
inline constexpr int kRooms = 7;
inline constexpr float kDeep = 5.4F, kRoomHalf = 2.7F, kCeiling = 3.0F;  // three mats' lengths each way
inline constexpr float kPanel = 0.9F, kDoorHigh = 2.1F;                 // a door is four panels; the two in its middle slide
inline constexpr float kHalfWide = 2.1F;                                // of the way under the heap
inline constexpr float kHeapDeep = 2.25F;                               // from the last door to the hall's wall
inline constexpr float kWay = kRooms * kDeep;
inline constexpr float kWall = kWay + kHeapDeep;                        // how far along them the hall's wall is
inline constexpr float kStart = 1.5F;                                   // where a player begins, facing the hall
// The lanterns' middle aside from the rooms' and before the door, half their width, their height (the last ones are higher).
inline constexpr float kLantern[]{2.28F, 0.30F, 0.13F, 0.72F};
inline constexpr float kLastLantern = 1.35F;
// The two past the last door: their middle aside from the way, and how far past it.
inline constexpr float kMouth[]{1.85F, 0.35F};
// How far along the rooms a place is, by its z with the hall's middle 0; past kWay: under the heap or in the hall.
inline constexpr float AlongTheRooms(const float z, const float hall) { return z + hall + kHeapDeep + kWay; }
inline constexpr float OnTheRooms(const float along, const float hall) { return along - kWay - kHeapDeep - hall; }

// The sizes to choose from: each is an arena of its own.
struct Size final {
    const char* arena;
    float radius;  // to the wall's front; the map has room for 28 (make_content.py)
};
inline constexpr Size kSizes[]{{"boss_hall_35", 17.5F}, {"boss_hall_45", 22.5F}};

} // namespace BossHall
