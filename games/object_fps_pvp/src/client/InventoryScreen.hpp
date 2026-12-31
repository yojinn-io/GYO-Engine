#pragma once

// The own player's inventory page (inventory-i4-ui declaration 4): Tab while playing opens it (GamePage::Inventory) at
// one's own alone, E at a loot chest, a corpse or a container on the ground at that too (loot-tables declaration, section
// 0: what lies in it shows as the search reveals it), Tab or Esc closes it, and so do the own player's hurt (OwnHurt),
// death and departure and what was opened gone; the world goes on meanwhile (a single player's too) and the page's box has the
// pointer, so no game input is read (the player stands still: Q3 B).
//
// The page shows the own player's tree as the Sim (or Solo) World has it (InventorySnapshot, in the picture): its own
// slots, the containers it wears (each a region, as deep as its tree goes), and the holder it searches with what is
// shown to it and how far the search has come to the next item. Nothing is predicted: an item a request waits for is
// marked until the result comes, the tree changing only as the authority's answer reaches the World. The latest result
// says what happened (a refusal's line, or what of a stack stayed). Slots read as their slot.<name> line. What it shows
// of the inventory: client/InventoryView.hpp; its canvas: assets/object_fps_pvp/ui/pvp_inventory.json, where each slot
// stands in it: ui/inventory.json. On the left the equipment, or while something is searched that instead, a page at a
// time (the weapons and the backpack stay); on the right the pockets and what the worn containers hold.
//
// A click on an item selects it: the page says what it is, 装備 asks it to the first free slot whose item can be held
// (none free: the page says so; nothing is swapped), X asks its Drop. An item is asked about once until the answer comes.
//
// A double click on a pack that is not worn opens its window (InventorySnapshot::window; one at a time, over the other
// column than the carried): its slots, dragged from and to as any. Esc closes it before the page; it closes as the pack is
// worn, dropped or out of reach.
//
// Its gestures come from the picking (inventory-i4-ui declaration 4.3): an item dragged from its slot and released onto
// another slot asks a Move there, onto a pack a Stow into it; with Shift held as the drag began, a stack asks its count in a box first (Esc or
// 取消 closes the box, 確定 asks the Split); released off every list, a Drop; back onto its own slot or between slots,
// nothing. Off every list is the page's bottom bar or outside the window. The ops go to the Sim (or Solo) World through
// the exchange, which sends each as a request. The pointer resting on an item shows its tooltip after the delay
// (ui/inventory.json; not while dragging).
//
// The stash page (GamePage::Stash; inventory-i4-ui declaration 4.7) is the same screen over the player's save: what is
// opened is the stash, the other lists the save's carried tree. A drag released asks what StashDropOf says, each move
// done to the save file at once (client/Stash.hpp: one read and, when it moved, one write), the page then showing the
// save the move left and what the move says. No count box (a save's move is of a whole item); Tab or Esc goes back
// to the game. Like a merchant's pages it goes through no Match and the world goes on. So where the player wears the save's
// items; where the stage takes them, the items are the World's: the page is the inventory's own, with the stash
// (client/OwnStash.hpp) opened, and what goes between the two is asked of the authority. A stage that does neither moves
// nothing.

#include "client/ClientExchange.hpp"
#include "object_fps_pvp/client/InventoryView.hpp"

#include "engine/kernel/Kernel.hpp"
#include "engine/orchestration/Orchestration.hpp"

#include <algorithm>
#include <memory>
#include <string_view>
#include <vector>

namespace object_fps_pvp::client {

// Of the Sim (or Solo) World, for its picture: the own player's inventory (no own player: empty). A searched holder's
// items are those shown to the own player: a World that keeps what was revealed to it (the authority's Revealed: a Solo
// World) shows those; a Client's Sim World has only what the Match sent it, which is what was revealed (or put in).
[[nodiscard]] InventorySnapshot InventoryOf(K::World& world);

// Frame World: the inventory as of the last picture (ApplySnapshot puts it). gone: what was opened (Opened) is no longer
// searched; the inventory is then the last one with it, so that the page never changes into another before it closes.
struct ShownInventory final {
    static constexpr bool kInSummary = false;
    InventorySnapshot inventory;
    bool gone = false;
};

// Frame World: what the player opened, in the order it did (none: the inventory page is one's own alone). E writes what it
// was pressed at, Tab none; a double click on a container shut in it or in one's own adds that; the page left forgets all.
// Of what kind each is says where it is: the holder searched is the page's other column, a container in a tree its
// window. A page of the save has ids of its own (places in its list), never beside a search: a stage that wears the
// save's items searches nothing, and each page forgets all as it is left. Not what the Match has searched: that stays
// after all is found (for what is dragged out of it), so a holder closed long ago would open again.
struct Opened final {
    static constexpr bool kInSummary = false;
    std::vector<GYO::Kernel::EntityId> things;
    [[nodiscard]] bool Has(const GYO::Kernel::EntityId id) const noexcept { return std::ranges::find(things, id) != things.end(); }
};
// ForgetOpened as an order target (UseFocus writes Opened after it).
struct ForgetOpenedSystem final {
    static constexpr std::string_view kName = "object_fps_pvp.ForgetOpened";
};
// Whether the inventory has one of what was opened searched, and what is in it.
[[nodiscard]] inline bool Searches(const InventorySnapshot& inventory, const Opened& opened) noexcept {
    return inventory.searching.holder != 0 && opened.Has(inventory.searching.holder) && !inventory.searched.empty();
}
// The inventory without what is searched.
inline void HideSearched(InventorySnapshot& inventory) {
    inventory.searching = {};
    inventory.searched.clear();
    std::erase_if(inventory.shut, [](const InventoryShutSnapshot& shut) { return shut.searched; });
}

// Frame World: the types (in every screen, with the other Frame types) and the pages' Systems (the game screen).
void RegisterInventoryTypes(O::WorldSetup& setup);
void BuildInventoryScreen(O::WorldSetup& setup, std::shared_ptr<const PresentationContent> presentation);
// Frame World: the ops the page asked since the last take (the exchange's out sends them on; none without the page).
[[nodiscard]] std::vector<world::ItemOp> TakeInventoryOps(K::World& world);

} // namespace object_fps_pvp::client
