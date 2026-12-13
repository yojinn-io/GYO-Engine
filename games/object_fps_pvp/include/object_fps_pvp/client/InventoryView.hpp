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
#include "engine/math/linear/Vec2.hpp"
#include "engine/ui/UiRoot.hpp"
#include "engine/ui/UiTypes.hpp"

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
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

// The page's lists (canvas "inventory"), by their binding: inv_own (the own player's slots), inv_worn (the containers it
// wears), inv_search (the holder it searches). None: not one of the page's.
enum class InventoryList : std::uint8_t { Own, Worn, Search };
[[nodiscard]] std::optional<InventoryList> InventoryListOf(std::string_view binding) noexcept;
// The regions a list shows (its rows: ColumnOf of them).
[[nodiscard]] std::span<const InventoryRegionSnapshot> RegionsIn(const InventorySnapshot& inventory, InventoryList list) noexcept;

// What a drag of an item released asks (inventory-i4-ui declaration 4.3): nothing; a request to send (op); or, a stack
// split, the count to ask first (op: the Split without its count).
enum class InventoryDropKind : std::uint8_t { Nothing, Send, AskCount };
struct InventoryDrop final {
    InventoryDropKind kind = InventoryDropKind::Nothing;
    world::ItemOp op;
    friend bool operator==(const InventoryDrop&, const InventoryDrop&) = default;
};
// from: the row the drag began at; to: the row it was released on (none: no row); onList: released on one of the page's
// lists (on a row or between them); split: Shift held as the drag began. Onto another slot: Move there (a stack of two or
// more with split: the count asked, then Split); off every list: Drop; back onto its own slot, onto a region's head, or
// between rows: nothing. Whether it may move is the authority's (a refusal comes back as the result).
[[nodiscard]] InventoryDrop DropOf(const InventoryRow& from, const std::optional<InventoryRow>& to, bool onList, bool split);

// What a drag released on the stash page asks (inventory-i4-ui declaration 4.7), its right list (inv_search) the
// stash, whose rows' holder is stash and slot the stashed item's place in it plus one: a carried item onto the stash
// list (a row of it or between them): put away; a stashed item onto a carried slot: taken out into it; a carried item
// onto another carried slot: moved there. Anything else (a head, its own slot, off every list): nothing. Whether it
// may move is the save's (the move's refusal says why not).
enum class StashDropKind : std::uint8_t { Nothing, PutAway, TakeOut, Move };
struct StashDrop final {
    StashDropKind kind = StashDropKind::Nothing;
    InventoryRow from;
    InventoryRow to;
    friend bool operator==(const StashDrop&, const StashDrop&) = default;
};
[[nodiscard]] StashDrop StashDropOf(const InventoryRow& from, const std::optional<InventoryRow>& to, std::optional<InventoryList> list,
                                   GYO::Kernel::EntityId stash);

// The count box of a split (a slider from 0 to 1): from 1 to maximum (the stack less one, so a part stays), at initial
// (half) as it opens. None: the stack does not split (no count, or fewer than two).
struct SplitCount final {
    std::uint32_t maximum = 1;
    std::uint32_t initial = 1;
    friend bool operator==(const SplitCount&, const SplitCount&) = default;
};
[[nodiscard]] std::optional<SplitCount> SplitCountOf(const std::optional<std::uint32_t>& count) noexcept;
// The count at a slider's place (0 to 1, the nearest count), and the place of a count.
[[nodiscard]] std::uint32_t CountAt(const SplitCount& split, double fraction) noexcept;
[[nodiscard]] double FractionOf(const SplitCount& split, std::uint32_t count) noexcept;

// A point of the window (logical pixels, the pointer's) on a root's design canvas of designSize, as its layout fits it
// into the root's viewport.
[[nodiscard]] GYO::Engine::Math::Vec2 CanvasPoint(const GYO::Engine::Ui::UiRootState& state, GYO::Engine::Math::Vec2 designSize,
                                                  GYO::Engine::Math::Vec2 logical) noexcept;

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
