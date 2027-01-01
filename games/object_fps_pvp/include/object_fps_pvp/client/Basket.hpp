#pragma once

// What the player puts in for a quest before it is delivered (quest-board declaration 4.5). Nothing moves until then: an item
// in the basket is where it was, and may change or go meanwhile, so what is in the basket is compared with what is there every
// time it is shown or used (Refresh).

#include "object_fps_pvp/client/Quests.hpp"
#include "object_fps_pvp/world/ItemRequests.hpp"

#include <cstdint>
#include <span>
#include <vector>

namespace object_fps_pvp::client {

// Each item once, with how many of it are given.
using Basket = std::vector<QuestPiece>;

// there, below: the pieces the player has now, carried and stashed.

// Puts in as many as wanted of the item, no more than are left of it and than the quest asks for; how many went in. shown: the
// item as the player saw it when they chose it; another in its place by now is not put in.
std::uint32_t PutIn(Basket& basket, const Quest& quest, std::span<const QuestPiece> there, const QuestPiece& shown, std::uint32_t wanted);
// Out of the basket what is not there any more, or less of it than is in the basket; whether anything went. A gun fired or
// reloaded since is the same one, with the rounds it has now.
[[nodiscard]] bool Refresh(Basket& basket, std::span<const QuestPiece> there);
// How many more the quest asks for, by its objectives' order.
[[nodiscard]] std::vector<std::uint32_t> Missing(const Quest& quest, const Basket& basket);

// What is asked of the World, and what is taken out of the stash, for the basket given.
struct BasketParts final {
    std::vector<world::ItemPart> carried;  // a part of a stack says how many, never the stack whole: it may have grown by then
    std::vector<QuestPiece> stashed;
};
[[nodiscard]] BasketParts PartsOf(const Basket& basket);

} // namespace object_fps_pvp::client
