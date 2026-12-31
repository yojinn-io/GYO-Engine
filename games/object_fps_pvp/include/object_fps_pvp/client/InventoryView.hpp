#pragma once

// The own player's inventory page as data (inventory-i4-ui declaration 4.2, 4.4, 4.6): the inventory as the Sim (or
// Solo) World has it, handed to the Frame World with the picture, and what the page shows of it -- the cells of
// its lists, the search's progress, what the latest result says -- as pure functions (client/InventoryScreen puts them
// on the page).

#include "object_fps_pvp/client/ClientWorld.hpp"
#include "object_fps_pvp/present/InventoryTooltip.hpp"
#include "object_fps_pvp/present/UiLines.hpp"
#include "object_fps_pvp/world/Containers.hpp"
#include "object_fps_pvp/world/ItemRequests.hpp"
#include "object_fps_pvp/world/PvpWorld.hpp"
#include "object_fps_pvp/world/Search.hpp"

#include "engine/kernel/Kernel.hpp"
#include "engine/ui/UiRoot.hpp"
#include "engine/ui/UiTypes.hpp"

#include <array>
#include <cstddef>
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
// holds: others in it, as far as they are shown to the own player.
struct InventoryItemSnapshot final {
    GYO::Kernel::EntityId id = 0;
    std::string item;
    std::string name;
    std::optional<std::uint32_t> count;
    std::uint32_t rounds = 0;
    bool waiting = false;
    bool holds = false;
    friend bool operator==(const InventoryItemSnapshot&, const InventoryItemSnapshot&) = default;
};
// A slot: its holder and number (from 1, in the holder's slot list), its name, and the item in it (none: free, or nothing
// of it is shown to the own player). takes: the slot as the rules have it (none: a row of the stash, which takes any item).
struct InventorySlotSnapshot final {
    GYO::Kernel::EntityId holder = 0;
    std::uint32_t slot = 0;
    std::string name;
    std::optional<InventoryItemSnapshot> item;
    std::optional<sim::EquipmentSlot> takes = std::nullopt;
    friend bool operator==(const InventorySlotSnapshot&, const InventorySlotSnapshot&) = default;
};
// A holder that stands where it is, as the page tells it (world/Containers.hpp): what it is called (empty: nothing), and
// whether its slots are a body's (laid out as a character's, not in a grid).
struct InventoryStandingSnapshot final {
    world::DisplayName name;
    bool body = false;
    friend bool operator==(const InventoryStandingSnapshot&, const InventoryStandingSnapshot&) = default;
};
// A holder's slots in their order: the own player's (item none), a container's (the container as an item) or a standing
// holder's (standing).
struct InventoryRegionSnapshot final {
    GYO::Kernel::EntityId holder = 0;
    std::optional<InventoryItemSnapshot> item;
    std::vector<InventorySlotSnapshot> slots;
    std::optional<InventoryStandingSnapshot> standing = std::nullopt;
    friend bool operator==(const InventoryRegionSnapshot&, const InventoryRegionSnapshot&) = default;
};
// A container that is shut where it is (world::HoldsIn: carried, not worn), its slots all of them; searched: it is in the
// holder searched (its slots only what is shown), else the own player's.
struct InventoryShutSnapshot final {
    InventoryRegionSnapshot region;
    bool searched = false;
    friend bool operator==(const InventoryShutSnapshot&, const InventoryShutSnapshot&) = default;
};
// own: the own player's slots (none: no own player); worn: the containers of its tree, each a region, in its tree's
// order (none hard-coded: as deep as the tree goes); searching: its search (holder 0: none); searched: the holder it
// searches and the containers in it, what is shown to it only (empty: not searching); last: the latest result of its
// requests; refusal: the latest refused one (another's result may have come after it in the same frame); next: the
// number its next request takes; stash: what is opened is the stash (the stash page), no search; shut: the containers
// shut in either tree, which no list of the page shows; window: the one of them its window shows (0: no window).
struct InventorySnapshot final {
    std::optional<InventoryRegionSnapshot> own;
    std::vector<InventoryRegionSnapshot> worn;
    world::Searching searching;
    std::vector<InventoryRegionSnapshot> searched;
    std::optional<world::ItemRequestResult> last;
    std::optional<world::ItemRequestResult> refusal;
    std::uint64_t next = 0;
    bool stash = false;
    std::vector<InventoryShutSnapshot> shut;
    GYO::Kernel::EntityId window = 0;
    friend bool operator==(const InventorySnapshot&, const InventorySnapshot&) = default;
};
// Of the game's slots (the character's, then each item's container's, each name once), those whose slot.<name> line
// the lines do not write (present::LeftOutSlots).
[[nodiscard]] std::vector<std::string> LeftOutSlotLines(const world::GameContent& game, const present::UiLines& lines);
// Of the names' ids the game's holders are shown by (its scenes', each once; a corpse's name is its kind's own text),
// those whose holder.<name> line the lines do not write (present::LeftOutHolders).
[[nodiscard]] std::vector<std::string> LeftOutHolderLines(const world::GameContent& game, const present::UiLines& lines);
// What of the layout's places does not fit the game, one line each: a place of a slot the character does not have; a slot
// shown nowhere (more of the character's without a place of their own than the pockets' grid has cells, more of a
// container's than the window of one shut shows, the pack's grid).
[[nodiscard]] std::vector<std::string> SlotPlaceProblems(const world::GameContent& game, const present::InventoryLayout& layout);

// A place of the page: a slot (from 1) of a holder and the item in it, if any (slot 0: the holder itself, no slot).
struct InventoryRow final {
    GYO::Kernel::EntityId holder = 0;
    std::uint32_t slot = 0;
    std::optional<InventoryItemSnapshot> item;
    friend bool operator==(const InventoryRow&, const InventoryRow&) = default;
};
// The container shut that the page's window shows (nullptr: no window).
[[nodiscard]] const InventoryShutSnapshot* WindowOf(const InventorySnapshot& inventory) noexcept;
// The container of this id shut in the inventory (nullptr: none).
[[nodiscard]] const InventoryShutSnapshot* FindShut(const InventorySnapshot& inventory, GYO::Kernel::EntityId id) noexcept;
// The slot there of those the page shows, its window's too (nullptr: it has none).
[[nodiscard]] const InventorySlotSnapshot* FindSlot(const InventorySnapshot& inventory, GYO::Kernel::EntityId holder, std::uint32_t slot) noexcept;
// The slot of those that holds this item (nullptr: none).
[[nodiscard]] const InventorySlotSnapshot* FindSlotOf(const InventorySnapshot& inventory, GYO::Kernel::EntityId item) noexcept;
// Where the item of a row is now: its slot when that still holds it, else the slot it went to (an item with an id).
// None: gone.
[[nodiscard]] std::optional<InventoryRow> RowNow(const InventorySnapshot& inventory, const InventoryRow& was);

// The page's lists: the character's weapon slots, its other equipment and what a key uses, its pockets (and, while a holder
// is searched or on the page of the stash, after them those of the others that have a place there:
// present::SlotPlace::atSearched, atStash), the slots of the containers it wears, those of what is opened (the holder it searches; on the stash page, the stash),
// and those of the container its window shows.
enum class InventoryList : std::uint8_t { Weapon, Gear, Quick, Pocket, Pack, Opened, Window };
inline constexpr std::size_t kInventoryLists = static_cast<std::size_t>(InventoryList::Window) + 1;
// A list's binding, and the list of a binding (none: not one of the page's).
[[nodiscard]] std::string_view BindingOf(InventoryList list) noexcept;
[[nodiscard]] std::optional<InventoryList> InventoryListOf(std::string_view binding) noexcept;

// What the player chose of the page: the pages of the two lists that turn, and the item selected.
struct InventoryPageState final {
    std::uint32_t packPage = 0;
    std::uint32_t openedPage = 0;
    std::optional<InventoryRow> selected;
    friend bool operator==(const InventoryPageState&, const InventoryPageState&) = default;
};
// The page's cells, by InventoryList: each list's rows and the list as the canvas binds it, one list item per row: x, y
// (its place in the list), label (its slot.<name> line, empty when not written), item (the item as it reads; empty:
// none), name and count (the same in two: a stack's count or a weapon's rounds, empty when there is none), key (the
// number key of the slot; of what a key uses, that key), but for the weapons and the equipment picture (its look's icon), pictured and
// plain (it has one, or none; neither: no item), filled, selected (its item, or the container the window shows), waiting (its item waits for a request's result). A list that turns has the
// rows of its page only; pages: how many there are (from 1), page: the one shown (the last, when it is past it). The
// stash's page is filled with free rows of slot 0. A corpse's slots, its character's, are all on every page; what it wears turns.
struct InventoryCells final {
    struct List final {
        std::vector<InventoryRow> rows;
        GYO::Engine::Ui::UiList list;
        std::uint32_t page = 0;
        std::uint32_t pages = 1;
    };
    std::array<List, kInventoryLists> lists;
    std::optional<std::array<float, 2>> carried;  // where the pockets and the pack stand in the page's inv_stage (none: no layout)
    std::optional<std::array<float, 2>> window;   // where the window stands there (none: no window)
    bool wear = false;                            // the pockets' list has equipment too
    bool quick = false;                           // ... and what a key uses
    [[nodiscard]] const List& Of(const InventoryList list) const noexcept { return lists[static_cast<std::size_t>(list)]; }
};
// Without a layout no slot shows, nor the pockets' and the pack's titles.
[[nodiscard]] InventoryCells CellsOf(const InventorySnapshot& inventory, const present::UiLines& lines,
                                     const std::optional<present::InventoryLayout>& layout, const InventoryPageState& page,
                                     std::span<const sim::ItemLook> looks = {});

// What 装備 does with the item selected: whether it is offered (nothing is opened, the item goes in a slot whose item can be held in the
// hand, sim::EquipmentSlot::wield, and is not in one already) and the first free one of them (none: all taken; nothing
// is swapped).
struct InventoryEquip final {
    bool offered = false;
    std::optional<InventoryRow> to;
    friend bool operator==(const InventoryEquip&, const InventoryEquip&) = default;
};
[[nodiscard]] InventoryEquip EquipOf(const world::GameRules& rules, const InventorySnapshot& inventory, const std::optional<InventoryRow>& selected);

// Whether 使う is offered for the item selected: one of the player's own that is used (sim::ItemDefinition::take), where
// the rules let it be; not on the page of the stash. playing: the game has begun. That it would do something now, or that the
// hands are free, is the authority's to say (a refusal comes back as the result).
[[nodiscard]] bool UseOffered(const world::GameRules& rules, const InventorySnapshot& inventory, const std::optional<InventoryRow>& selected, bool playing);
// How much of its time an item in use has had at tick, in [0, 1].
[[nodiscard]] double UseDone(const world::ItemUse& use, std::uint64_t tick) noexcept;

// Whether an item let go on this row goes into the container that is in it: one of the container's slots takes the item
// (a pack goes in none of a pack's: the two change places).
[[nodiscard]] bool StowsInto(const world::GameRules& rules, const InventoryRow& from, const std::optional<InventoryRow>& to);

// What a drag of an item released asks (inventory-i4-ui declaration 4.3): nothing; a request to send (op); or, a stack
// split, the count to ask first (op: the Split without its count).
enum class InventoryDropKind : std::uint8_t { Nothing, Send, AskCount };
struct InventoryDrop final {
    InventoryDropKind kind = InventoryDropKind::Nothing;
    world::ItemOp op;
    friend bool operator==(const InventoryDrop&, const InventoryDrop&) = default;
};
// from: the row the drag began at; to: the row it was released on (none: no row); onPage: released on the page (a list
// or not; its bottom bar is off it); split: Shift held as the drag began. Onto another slot: Move there (a stack of two
// or more with split: the count asked, then Split), or onto a container it goes into (StowsInto): Stow (with split: the
// count asked first; already in it: nothing); off the page: Drop; back onto its own slot or anywhere else on the
// page: nothing. Whether it may move is the authority's (a refusal comes back as the result).
[[nodiscard]] InventoryDrop DropOf(const world::GameRules& rules, const InventoryRow& from, const std::optional<InventoryRow>& to, bool onPage, bool split);

// What letting go of a row dragged on another would do to what one wears: nothing (the slot is none of one's own that
// wears the item, or it changes places with one's own); wears it; or cannot, one's own being worn and the item another
// holder's (world::PlanMove changes no places there), which the page says before it asks. One's own that a request is
// about already counts as gone: the Match takes the requests in their order.
enum class WearDrop : std::uint8_t { Nothing, Wears, Taken };
[[nodiscard]] WearDrop WearDropOf(const world::GameRules& rules, const InventorySnapshot& inventory, const InventoryRow& from, const std::optional<InventoryRow>& to);
// Whether the row dragged is over another slot that its item goes neither in (sim::GoesIn) nor into the container there
// (StowsInto), which the page says before it is let go; false over the stash.
[[nodiscard]] bool OverWrongKind(const world::GameRules& rules, const InventorySnapshot& inventory, const InventoryRow& from, const std::optional<InventoryRow>& to);

// What a drag released on the stash page asks (inventory-i4-ui declaration 4.7). What is opened there is the stash: its
// rows' holder is stash, their slot the stashed item's place in it plus one. A carried item onto the stash (a row of it
// or between them): put away; a stashed item onto a carried slot: taken out into it; a carried item onto another carried
// slot: moved there; either onto a carried container it goes into (StowsInto): into that (stow), where there is room. Anything else (its own slot, off every list): nothing. Whether it may move is the save's (the
// move's refusal says why not).
enum class StashDropKind : std::uint8_t { Nothing, PutAway, TakeOut, Move };
struct StashDrop final {
    StashDropKind kind = StashDropKind::Nothing;
    InventoryRow from;
    InventoryRow to;
    bool stow = false;
    friend bool operator==(const StashDrop&, const StashDrop&) = default;
};
[[nodiscard]] StashDrop StashDropOf(const world::GameRules& rules, const InventoryRow& from, const std::optional<InventoryRow>& to,
                                   std::optional<InventoryList> list, GYO::Kernel::EntityId stash);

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

// How far a search has come through the whole holder at tick t, 0 to 1: the items found, and of the next one its share of
// the time from next - per to next, of all there are (found and left). None: not searching, or nothing left to reveal.
[[nodiscard]] std::optional<double> SearchProgress(const world::Searching& searching, std::uint64_t per, double t);
// The tick a search's progress is read at: once the clock sync has an estimate, the Match's state the Client can have
// now (its tick less half the round trip; not the Sim World's, whose prediction runs ahead); without one (a Local World
// has none), the World's own tick.
[[nodiscard]] double SearchClock(const ClientView& view);

// The line of a refusal: refusal.item.<its name in snake_case>, in ItemRefusal's order.
[[nodiscard]] present::UiLine RefusalLine(world::ItemRefusal refusal) noexcept;
// The latest refused of recent (oldest first; none: none refused).
[[nodiscard]] std::optional<world::ItemRequestResult> LastRefused(std::span<const world::ItemRequestResult> recent);
// What a result says: a refusal's line, or done with part of a stack left where it was, item.left; empty: done whole, or
// the line is not written (what it says does not show).
[[nodiscard]] std::string ResultText(const std::optional<world::ItemRequestResult>& result, const present::UiLines& lines);

// The use of the page's item in its bindings: inv_use_shown and inv_use_opened_shown (使う, offered: where nothing is opened,
// and where something is: there it stands in the box of what the page says of the item), inv_detail_wide_shown (that box,
// something opened, without it), inv_use_label (what it says), inv_use_running and inv_use_done (use: the item the player
// uses now, whichever it is, as far as it has come at tick; nullptr or none: none).
void SetUse(GYO::Engine::Ui::UiBindings& bindings, const InventorySnapshot& inventory, const present::UiLines& lines, bool offered, const world::ItemUse* use,
            std::uint64_t tick);
// The lists of a page's cells set in its bindings (BindingOf).
void SetCells(GYO::Engine::Ui::UiBindings& bindings, const InventoryCells& cells);
// The page's bindings (assets/object_fps_pvp/ui/pvp_inventory.json) but for its lists (SetCells) and the use of an item (SetUse): inv_pack_paged,
// inv_pack_page, inv_opened_paged and inv_opened_page (a list of more than one page, and "page / pages"), inv_page,
// inv_standing_name (what the standing holder searched is called: its own text, or its holder.<name> line, empty when not written),
// inv_worn_shown and inv_opened_shown (the equipment, on the left, or what is opened, on the right), inv_corpse_shown and
// inv_corpse_pack_shown (a corpse's titles, and those of the pack it wears), inv_wear_shown and inv_quick_shown (InventoryCells::wear and quick), inv_quick_key (the key that uses it), inv_placed (there is
// a layout: the carried part, the pockets and the pack, shows), inv_carried_x and inv_carried_y (its place),
// inv_pack_shown (the pack's titles) and inv_no_pack (the line that none is worn, nothing opened), inv_search_running, inv_search_percent and
// inv_search_bar (the search's progress, while something is left to reveal: shown, in whole percents, and a part of the bar
// for each),
// inv_result (ResultText of the latest result). stepNanoseconds and searchSeconds: the search's pace (its seconds a
// step); t: SearchClock.
[[nodiscard]] GYO::Engine::Ui::UiBindings InventoryBindings(const InventorySnapshot& inventory, const InventoryCells& cells, const present::UiLines& lines,
                                                            std::uint64_t stepNanoseconds, double searchSeconds, double t);

} // namespace object_fps_pvp::client
