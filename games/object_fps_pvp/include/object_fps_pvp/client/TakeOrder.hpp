#pragma once

// Which of a player's stacks so many pieces of an item are taken from, whatever they are handed over for (a merchant's price,
// a quest's delivery): one order for all, so a player learns it once. Which places may be taken from is the caller's to say.

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace object_fps_pvp::client {

// A place with some of the item: how many (one that does not stack: 1; 0: nothing to take), and whether it is the one in hand.
struct TakePlace final {
    std::uint32_t pieces = 0;
    bool inHand = false;
};
// So many out of a place, by its index in those given.
struct TakenFrom final {
    std::size_t place = 0;
    std::uint32_t pieces = 0;
    friend bool operator==(const TakenFrom&, const TakenFrom&) = default;
};
// wanted of them, or all there are when that is fewer, in the order they are taken: the smallest stacks first, as a slot
// freed is room for what comes back (the user's Q1 A of pvp-merchant-rules). Of those as large the last place first, the
// one in hand after the others.
[[nodiscard]] std::vector<TakenFrom> TakeInOrder(std::span<const TakePlace> places, std::uint32_t wanted);

} // namespace object_fps_pvp::client
