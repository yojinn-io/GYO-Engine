#pragma once

// The own player's inventory page (inventory-i4-ui declaration 4): Tab while playing opens it (GamePage::Inventory),
// Tab or Esc closes it, and so do the own player's death and departure; the world goes on meanwhile (a single player's
// too) and the page's box has the pointer, so no game input is read (the player stands still: Q3 B).
//
// The page shows the own player's tree as the Sim (or Solo) World has it (InventorySnapshot, in the picture): its own
// slots, the containers it wears (each a region, as deep as its tree goes), and the holder it searches with what is
// shown to it and how far the search has come to the next item. Nothing is predicted: an item a request waits for is
// marked until the result comes, the tree changing only as the authority's answer reaches the World. The latest result
// says what happened (a refusal's line, or what of a stack stayed). Slots read as their slot.<name> line. What it shows
// of the inventory: client/InventoryView.hpp.

#include "client/ClientExchange.hpp"
#include "object_fps_pvp/client/InventoryView.hpp"

#include "engine/kernel/Kernel.hpp"
#include "engine/orchestration/Orchestration.hpp"

namespace object_fps_pvp::client {

// Of the Sim (or Solo) World, for its picture: the own player's inventory (no own player: empty). A searched holder's
// items are those shown to the own player: a World that keeps what was revealed to it (the authority's Revealed: a Solo
// World) shows those; a Client's Sim World has only what the Match sent it, which is what was revealed (or put in).
[[nodiscard]] InventorySnapshot InventoryOf(K::World& world);

// Frame World: the inventory as of the last picture (ApplySnapshot puts it).
struct ShownInventory final {
    static constexpr bool kInSummary = false;
    InventorySnapshot inventory;
};

// Frame World: the types (in every screen, with the other Frame types) and the page's Systems (the game screen).
void RegisterInventoryTypes(O::WorldSetup& setup);
void BuildInventoryScreen(O::WorldSetup& setup);

} // namespace object_fps_pvp::client
