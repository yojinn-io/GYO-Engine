#pragma once

// The own player's inventory page as data (inventory-i4-ui declaration 4.2, 4.4, 4.6): the inventory as the Sim (or
// Solo) World has it, handed to the Frame World with the picture, and what the page shows of it -- its columns, the
// search's progress, what the latest result says -- as pure functions (client/InventoryScreen puts them on the page).

#include "object_fps_pvp/client/ClientWorld.hpp"
#include "object_fps_pvp/present/UiLines.hpp"
#include "object_fps_pvp/world/ItemRequests.hpp"
#include "object_fps_pvp/world/PvpWorld.hpp"
#include "object_fps_pvp/world/Search.hpp"

#include "engine/kernel/Kernel.hpp"
#include "engine/ui/UiRoot.hpp"
#include "engine/ui/UiTypes.hpp"

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace object_fps_pvp::client {

// The own player's inventory as the Sim World has it (inventory-i4-ui declaration 4.2, 4.4, 4.6), for its page.
// An item: its entity, its item's id and name, its stack's count, a weapon's rounds (0: none), and whether a request of
// the own player's about it waits for its result (nothing is predicted: the page shows the tree, the item marked).
struct InventoryItemSnapshot final {
    GYO::Kernel::EntityId id = 0;
    std::string item;
    std::string name;
    std::optional<std::uint32_t> count;
    std::uint32_t rounds = 0;
    bool waiting = false;
    friend bool operator==(const InventoryItemSnapshot&, const InventoryItemSnapshot&) = default;
};
// A slot: its holder and number (from 1, in the holder's slot list), its name, and the item in it (none: free, or nothing
// of it is shown to the own player).
struct InventorySlotSnapshot final {
    GYO::Kernel::EntityId holder = 0;
    std::uint32_t slot = 0;
    std::string name;
    std::optional<InventoryItemSnapshot> item;
    friend bool operator==(const InventorySlotSnapshot&, const InventorySlotSnapshot&) = default;
};
// A holder's slots in their order: the own player's (item none) or a container's (the container as an item).
struct InventoryRegionSnapshot final {
    GYO::Kernel::EntityId holder = 0;
    std::optional<InventoryItemSnapshot> item;
    std::vector<InventorySlotSnapshot> slots;
    friend bool operator==(const InventoryRegionSnapshot&, const InventoryRegionSnapshot&) = default;
};
// own: the own player's slots (none: no own player); worn: the containers of its tree, each a region, in its tree's
// order (none hard-coded: as deep as the tree goes); searching: its search (holder 0: none); searched: the holder it
// searches and the containers in it, what is shown to it only (empty: not searching); last: the latest result of its
// requests.
struct InventorySnapshot final {
    std::optional<InventoryRegionSnapshot> own;
    std::vector<InventoryRegionSnapshot> worn;
    world::Searching searching;
    std::vector<InventoryRegionSnapshot> searched;
    std::optional<world::ItemRequestResult> last;
    friend bool operator==(const InventorySnapshot&, const InventorySnapshot&) = default;
};
// Of the game's slots (the character's, then each item's container's, each name once), those whose slot.<name> line
// the lines do not write (present::LeftOutSlots).
[[nodiscard]] std::vector<std::string> LeftOutSlotLines(const world::GameContent& game, const present::UiLines& lines);

// A row of a column of the page: a region's head (slot 0: its container, item) or one of its slots (its item, if any).
struct InventoryRow final {
    GYO::Kernel::EntityId holder = 0;
    std::uint32_t slot = 0;
    std::optional<InventoryItemSnapshot> item;
    friend bool operator==(const InventoryRow&, const InventoryRow&) = default;
};

// A column's rows and its list as the canvas binds it, one list item per row: label (a head's: its container as it
// reads; a slot's: its slot.<name> line, empty when not written), item (the item in a slot as it reads; empty: none),
// head, slot (which of the two it is), filled (a slot with an item), waiting (its item waits for a request's result).
struct InventoryColumn final {
    std::vector<InventoryRow> rows;
    GYO::Engine::Ui::UiList list;
};
[[nodiscard]] InventoryColumn ColumnOf(std::span<const InventoryRegionSnapshot> regions, const present::UiLines& lines);

// How far a search has come toward its next item at tick t, 0 to 1 (the first item's too): from next - per to next.
// None: not searching, or nothing left to reveal (next 0).
[[nodiscard]] std::optional<double> SearchProgress(const world::Searching& searching, std::uint64_t per, double t);
// The tick a search's progress is read at: once the clock sync has an estimate, the Match's state the Client can have
// now (its tick less half the round trip; not the Sim World's, whose prediction runs ahead); without one (a Local World
// has none), the World's own tick.
[[nodiscard]] double SearchClock(const ClientView& view);

// The line of a refusal: refusal.item.<its name in snake_case>, in ItemRefusal's order.
[[nodiscard]] present::UiLine RefusalLine(world::ItemRefusal refusal) noexcept;
// What a result says: a refusal's line, or done with part of a stack left where it was, item.left; empty: done whole, or
// the line is not written (what it says does not show).
[[nodiscard]] std::string ResultText(const std::optional<world::ItemRequestResult>& result, const present::UiLines& lines);

// The page's bindings (assets/object_fps_pvp/ui/pvp_game.json, canvas "inventory"): inv_own, inv_worn and inv_search
// (ColumnOf's lists), inv_no_pack (no container worn), inv_searching (a holder searched), inv_search_running and
// inv_search_percent (its progress, while something is left to reveal), inv_result (ResultText of the latest result).
// stepNanoseconds and searchSeconds: the search's pace (its seconds a step); t: SearchClock.
[[nodiscard]] GYO::Engine::Ui::UiBindings InventoryBindings(const InventorySnapshot& inventory, const present::UiLines& lines,
                                                            std::uint64_t stepNanoseconds, double searchSeconds, double t);

} // namespace object_fps_pvp::client
