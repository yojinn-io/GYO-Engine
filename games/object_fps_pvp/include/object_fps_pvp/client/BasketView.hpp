#pragma once

// The basket a quest's items are put in before they are delivered, as data (quest-board declaration 4.7): what the page shows
// while it is open, and what a drag, X and the count box do to it, as pure functions (client/QuestScreen puts them on the
// page). Its canvas: assets/object_fps_pvp/ui/pvp_quest_basket.json; where the slots stand in it: ui/quests.json.
//
// On the left the player's own items, carried or stashed; on the right the basket, a row an objective. Nothing on the page
// moves an item: one in the basket is where it was until the basket is delivered.

#include "object_fps_pvp/client/Basket.hpp"
#include "object_fps_pvp/client/InventoryView.hpp"
#include "object_fps_pvp/client/Quests.hpp"
#include "object_fps_pvp/present/InventoryTooltip.hpp"
#include "object_fps_pvp/present/UiLines.hpp"

#include "engine/ui/UiRoot.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace object_fps_pvp::client {

// The objectives of a page of the basket, and the entries of a page of one's row.
inline constexpr std::size_t kBasketRows = 3;
inline constexpr std::size_t kBasketEntries = 6;

// An item of the page, as it was shown. in: an entry of the basket; else where it is, on the left.
struct BasketSpot final {
    bool in = false;
    QuestPiece piece{};
    std::uint32_t room = 0;  // on the left: how many of it can go in
    bool full = false;       // on the left: the quest asks for it, but not with something in it
    bool shut = false;       // on the left: a container whose window opens
    friend bool operator==(const BasketSpot&, const BasketSpot&) = default;
};
// Whether it can be dragged: one on the left that goes in, or whose reason not to is said.
[[nodiscard]] constexpr bool Drags(const BasketSpot& spot) noexcept { return spot.in || spot.room != 0 || spot.full; }
// Whether they are the same item in the same place, whatever else changed.
[[nodiscard]] bool SameSpot(const BasketSpot& a, const BasketSpot& b);

// How many of an item, asked before it goes in.
struct BasketAsk final {
    BasketSpot of;
    SplitCount count;
    std::uint32_t chosen = 1;
};
// What the player chose of the page. side: which of their items are on the left. window: the container there whose window is
// open (its id in the side's inventory; 0: none). said: what the last of these came to, until the next.
struct BasketState final {
    Basket basket{};
    PieceFrom side = PieceFrom::Carried;
    std::uint32_t packPage = 0;
    std::uint32_t stashPage = 0;
    std::uint32_t goalPage = 0;
    std::array<std::uint32_t, kBasketRows> entryPages{};
    std::uint64_t window = 0;
    std::optional<BasketSpot> selected{};
    std::optional<BasketAsk> asking{};
    std::string said{};
};

// What there is to show and to give. inventory: the player's alone, nothing searched, no window. shut: why nothing can be
// delivered until something is over (empty: it can). waits: a delivery is on its way, so nothing goes in or out.
struct BasketMoment final {
    const Quest& quest;
    const world::ItemTables& tables;
    const InventorySnapshot& inventory;
    const std::vector<StashedItem>& stash;
    std::string shut{};
    bool waits = false;
};

// The stash as an inventory with it opened: a row an item, its containers shut. An item's id is its place as a QuestPiece's,
// plus one (0 is none).
[[nodiscard]] InventorySnapshot StashOpened(const world::ItemTables& tables, const std::vector<StashedItem>& stash);

// Empty, at the side that has something for it: the carried first.
[[nodiscard]] BasketState OpenBasket(const BasketMoment& moment);
// The other side shown: no window, nothing selected of the one before.
void TurnSide(BasketState& state, PieceFrom side);
// The window of a container shut on the left opened, in the place of another's.
void OpenWindow(BasketState& state, const BasketSpot& spot);
// The state after what the player has changed: out of the basket goes what is not there any more, which is said; a window, a
// selection or a count asked of an item gone is over.
void Follow(BasketState& state, const BasketMoment& moment, const present::UiLines& lines);
// An item of the left let go on the basket (or X): as many as still go in. split: the count is asked first, where more than one
// can go.
void Give(BasketState& state, const BasketMoment& moment, const present::UiLines& lines, const BasketSpot& spot, bool split);
// The count asked is answered: as many as chosen go in.
void GiveAsked(BasketState& state, const BasketMoment& moment);
// An entry of the basket out of it, whole.
void TakeBack(BasketState& state, const BasketMoment& moment, const BasketSpot& spot);

// The page. spots: what the rows of a list hold, by its binding (the basket's: nothing while a delivery is on its way, so none is
// dragged). ready: the basket can be delivered now.
struct BasketPage final {
    std::map<std::string, std::vector<std::optional<BasketSpot>>, std::less<>> spots;
    bool ready = false;
    std::uint32_t packPages = 1;
    std::uint32_t stashPages = 1;
    std::uint32_t goalPages = 1;
    std::array<std::uint32_t, kBasketRows> entryPages{1, 1, 1};
    GYO::Engine::Ui::UiBindings bindings;
    // nullptr: no such list, or nothing in that row of it; the item is not on the page.
    [[nodiscard]] const BasketSpot* SpotAt(std::string_view list, std::size_t row) const;
    [[nodiscard]] const BasketSpot* SpotNow(const BasketSpot& spot) const;
};
[[nodiscard]] BasketPage BasketPageOf(const BasketMoment& moment, const present::UiLines& lines, const present::QuestPageSettings& settings,
                                      const BasketState& state);

} // namespace object_fps_pvp::client
