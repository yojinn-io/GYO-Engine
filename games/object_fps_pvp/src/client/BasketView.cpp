#include "object_fps_pvp/client/BasketView.hpp"

#include "client/ListRows.hpp"
#include "client/QuestText.hpp"
#include "object_fps_pvp/world/Carried.hpp"

#include <algorithm>
#include <iterator>
#include <limits>
#include <span>
#include <utility>

namespace object_fps_pvp::client {

namespace PW = object_fps_pvp::world;
namespace Ui = GYO::Engine::Ui;

using present::Tell;
using present::UiLine;

namespace {

// The holder of the stash's rows: no item of the stash has this id.
constexpr GYO::Kernel::EntityId kStashRows = std::numeric_limits<GYO::Kernel::EntityId>::max();

std::string Text(const std::uint64_t number) { return std::to_string(number); }

const InventorySnapshot& SideOf(const BasketMoment& moment, const PieceFrom side, const InventorySnapshot& stash) {
    return side == PieceFrom::Carried ? moment.inventory : stash;
}

std::vector<QuestPiece> PiecesThere(const BasketMoment& moment) {
    std::vector<QuestPiece> there = CarriedPiecesOf(moment.inventory, moment.tables);
    std::ranges::move(StashedPiecesOf(moment.stash, moment.tables), std::back_inserter(there));
    return there;
}

std::uint32_t InBasket(const Basket& basket, const QuestPiece& piece) {
    const auto in = std::ranges::find_if(basket, [&](const QuestPiece& entry) { return entry.from == piece.from && entry.at == piece.at; });
    return in != basket.end() ? in->pieces : 0;
}
std::uint32_t LeftOf(const Basket& basket, const QuestPiece& piece) {
    const std::uint32_t in = InBasket(basket, piece);
    return piece.pieces > in ? piece.pieces - in : 0;
}

// How many of the pieces picked the basket still takes: of each objective no more than it misses.
template <class Picked>
std::uint64_t Takes(const Quest& quest, const Basket& basket, const std::span<const QuestPiece> there, const Picked& picked) {
    const std::vector<std::uint32_t> missing = Missing(quest, basket);
    std::uint64_t takes = 0;
    for (std::size_t i = 0; i < missing.size(); ++i) {
        std::uint64_t left = 0;
        for (const QuestPiece& piece : there) left += piece.item == quest.objectives[i].item && picked(piece) ? LeftOf(basket, piece) : 0;
        takes += std::min<std::uint64_t>(left, missing[i]);
    }
    return takes;
}
std::uint64_t TakesOf(const Quest& quest, const Basket& basket, const std::span<const QuestPiece> there, const PieceFrom side) {
    return Takes(quest, basket, there, [&](const QuestPiece& piece) { return piece.from == side; });
}
std::uint32_t RoomFor(const Quest& quest, const Basket& basket, const QuestPiece& piece) {
    return static_cast<std::uint32_t>(Takes(quest, basket, std::span(&piece, 1), [](const QuestPiece&) { return true; }));
}

// The place of a side's item as a QuestPiece has it, by its id in the side's inventory (StashOpened), and back.
std::uint64_t PlaceOf(const PieceFrom side, const GYO::Kernel::EntityId id) { return side == PieceFrom::Carried ? id : id - 1; }
GYO::Kernel::EntityId IdAt(const PieceFrom side, const std::uint64_t at) { return side == PieceFrom::Carried ? at : at + 1; }

// What is inside a container shut in the inventory, however deep, by the items' ids.
void AddInside(const InventorySnapshot& inventory, const GYO::Kernel::EntityId container, std::vector<GYO::Kernel::EntityId>& into) {
    const InventoryShutSnapshot* shut = FindShut(inventory, container);
    if (shut == nullptr) return;
    for (const InventorySlotSnapshot& slot : shut->region.slots) {
        if (!slot.item) continue;
        into.push_back(slot.item->id);
        AddInside(inventory, slot.item->id, into);
    }
}

// The left of the page as it is worked out.
struct Left final {
    const BasketMoment& moment;
    const BasketState& state;
    const InventorySnapshot& inventory;  // the side's
    std::span<const QuestPiece> there;

    [[nodiscard]] BasketSpot SpotOf(const InventoryItemSnapshot& item) const {
        const auto same = [&](const QuestPiece& piece) { return piece.from == state.side && piece.at == PlaceOf(state.side, item.id); };
        const auto piece = std::ranges::find_if(there, same);
        BasketSpot spot;
        spot.piece = piece != there.end() ? *piece : QuestPiece{.from = state.side, .at = PlaceOf(state.side, item.id), .item = item.item, .rounds = item.rounds};
        const bool asked = std::ranges::find(moment.quest.objectives, item.item, &QuestObjective::item) != moment.quest.objectives.end();
        const bool free = !moment.waits && !item.waiting;
        if (free && piece != there.end()) spot.room = RoomFor(moment.quest, state.basket, *piece);
        spot.full = free && asked && item.holds;
        spot.shut = FindShut(inventory, item.id) != nullptr;
        return spot;
    }
    // How many can go in of what is in a container shut there.
    [[nodiscard]] std::uint64_t Inside(const GYO::Kernel::EntityId container) const {
        std::vector<GYO::Kernel::EntityId> inside;
        AddInside(inventory, container, inside);
        return Takes(moment.quest, state.basket, there, [&](const QuestPiece& piece) {
            return piece.from == state.side && std::ranges::any_of(inside, [&](const GYO::Kernel::EntityId id) { return PlaceOf(state.side, id) == piece.at; });
        });
    }
};

bool IsSelected(const BasketState& state, const BasketSpot& spot) { return state.selected && SameSpot(*state.selected, spot); }

// A list of the left's cells marked: what can go in, what is in the basket already (with what stays of a stack), and what the
// quest has no use for. The badge of a container shut: how many of what is in it can go in.
void Mark(BasketPage& page, const Left& left, const present::UiLines& lines, InventoryCells& cells, const InventoryList list, const std::string& binding) {
    InventoryCells::List& marked = cells.lists[static_cast<std::size_t>(list)];
    std::vector<std::optional<BasketSpot>>& spots = page.spots[binding];
    for (std::size_t i = 0; i < marked.rows.size(); ++i) {
        const std::optional<InventoryItemSnapshot>& item = marked.rows[i].item;
        const std::optional<BasketSpot> spot = item ? std::optional(left.SpotOf(*item)) : std::nullopt;
        const std::uint32_t in = spot ? InBasket(left.state.basket, spot->piece) : 0;
        const bool part = in != 0 && in < spot->piece.pieces;
        const std::uint64_t inside = item && spot->shut ? left.Inside(item->id) : 0;
        auto& fields = marked.list.items[i].fields;
        fields.erase("unknown");  // a search's
        fields["selected"] = spot && IsSelected(left.state, *spot);
        fields["can"] = spot && in == 0 && spot->room != 0;
        fields["given"] = in != 0;
        fields["dim"] = spot && in == 0 && spot->room == 0 && inside == 0;
        fields["whole"] = !part;
        fields["part"] = part;
        fields["left"] = part ? Tell(lines, UiLine::QuestLeft, {{"count", Text(spot->piece.pieces - in)}}) : std::string();
        fields["badged"] = inside != 0;
        fields["badge"] = inside != 0 ? Text(inside) : std::string();
        spots.push_back(spot);
    }
}

// What an entry of the basket is, beside its name: a stack's count, or a gun's rounds.
std::string EntryText(const present::UiLines& lines, const PW::ItemTables& tables, const QuestPiece& entry) {
    if (entry.stacks) return Text(entry.pieces);
    const std::optional<std::uint32_t> definition = PW::FindItem(tables, entry.item);
    const bool gun = definition && tables.items[*definition].weapon;
    return gun ? Tell(lines, UiLine::BasketRounds, {{"rounds", Text(entry.rounds)}}) : std::string();
}

// An objective's row (row_<n>…): its entries, then a cell for each still missing -- one for all of a stack's.
void SetRow(BasketPage& page, const BasketMoment& moment, const present::UiLines& lines, const BasketState& state, const std::size_t row, const std::size_t goal) {
    const std::string name = "row_" + Text(row);
    const std::string binding = name + "_entries";
    std::vector<std::optional<BasketSpot>>& spots = page.spots[binding];
    Ui::UiList list;
    const bool shown = goal < moment.quest.objectives.size();
    std::uint64_t in = 0;
    std::vector<const QuestPiece*> entries;
    std::size_t missing = 0;
    if (shown) {
        const QuestObjective& objective = moment.quest.objectives[goal];
        for (const QuestPiece& entry : state.basket) {
            if (entry.item != objective.item) continue;
            entries.push_back(&entry);
            in += entry.pieces;
        }
        const std::optional<std::uint32_t> definition = PW::FindItem(moment.tables, objective.item);
        const bool stacks = definition && moment.tables.items[*definition].stack;
        missing = in >= objective.count ? 0 : stacks ? 1 : static_cast<std::size_t>(objective.count - in);
    }
    page.entryPages[row] = static_cast<std::uint32_t>(PageCount(entries.size() + missing, kBasketEntries));
    const std::size_t at = std::min(state.entryPages[row], page.entryPages[row] - 1);
    const std::string item = shown ? NameOfItem(moment.tables, moment.quest.objectives[goal].item) : std::string();
    for (std::size_t i = at * kBasketEntries; i < std::min(entries.size() + missing, (at + 1) * kBasketEntries); ++i) {
        const QuestPiece* entry = i < entries.size() ? entries[i] : nullptr;
        const std::optional<BasketSpot> spot = entry != nullptr ? std::optional(BasketSpot{.in = true, .piece = *entry}) : std::nullopt;
        Ui::UiListItem cell;
        cell.fields["name"] = item;
        cell.fields["count"] = entry != nullptr ? EntryText(lines, moment.tables, *entry) : std::string();
        cell.fields["from"] = entry == nullptr ? std::string() : Tell(lines, entry->from == PieceFrom::Carried ? UiLine::BasketFromCarried : UiLine::BasketFromStash);
        cell.fields["filled"] = entry != nullptr;
        cell.fields["missing"] = entry == nullptr;
        cell.fields["selected"] = spot && IsSelected(state, *spot);
        list.items.push_back(std::move(cell));
        spots.push_back(moment.waits ? std::nullopt : spot);
    }
    page.bindings.Set(name, shown);
    page.bindings.Set(name + "_name", item);
    page.bindings.Set(name + "_count", !shown ? std::string()
                                              : Tell(lines, UiLine::BasketHave,
                                                     {{"have", Text(in)},
                                                      {"counted", present::ItemCounted(lines, moment.tables.items, moment.quest.objectives[goal].item,
                                                                                       moment.quest.objectives[goal].count)}}));
    page.bindings.Set(name + "_met", shown && missing == 0);
    page.bindings.Set(binding, std::move(list));
    SetPages(page.bindings, name, at, page.entryPages[row]);
}

// One at a time, the first of these that there is: a delivery on its way; what the last thing done came to; what holds a
// delivery up; that the basket is empty; what it misses; what is about to go.
Sentence SentenceOf(const BasketMoment& moment, const present::UiLines& lines, const BasketState& state) {
    if (moment.waits) return {Tell(lines, UiLine::QuestHanding), Tone::Quiet};
    if (!state.said.empty()) return {state.said, Tone::Bad};
    if (!moment.shut.empty()) return {moment.shut, Tone::Bad};
    if (state.basket.empty()) return {Tell(lines, UiLine::BasketEmpty), Tone::Quiet};
    if (std::string few = ShortText(lines, moment.tables, moment.quest, Missing(moment.quest, state.basket)); !few.empty()) return {std::move(few), Tone::Quiet};
    const bool loaded = std::ranges::any_of(state.basket, [](const QuestPiece& entry) { return entry.rounds != 0; });
    return {Tell(lines, loaded ? UiLine::BasketGivesRounds : UiLine::BasketGives), Tone::Plain};
}

std::string RewardLine(const BasketMoment& moment, const present::UiLines& lines) {
    std::string line;
    for (std::string& text : RewardTexts(lines, moment.tables, moment.quest)) {
        line = line.empty() ? std::move(text) : Tell(lines, UiLine::BasketAnd, {{"before", std::move(line)}, {"next", std::move(text)}});
    }
    return line;
}

} // namespace

bool SameSpot(const BasketSpot& a, const BasketSpot& b) {
    return a.in == b.in && a.piece.from == b.piece.from && a.piece.at == b.piece.at && a.piece.item == b.piece.item;
}

InventorySnapshot StashOpened(const PW::ItemTables& tables, const std::vector<StashedItem>& stash) {
    InventorySnapshot opened;
    opened.stash = true;
    std::uint64_t id = 0;
    // The ids count each item before what is inside it, as StashedPiecesOf does.
    const auto add = [&](const auto& self, const auto& item) -> InventoryItemSnapshot {
        InventoryItemSnapshot shown{.id = ++id, .item = item.item, .name = NameOfItem(tables, item.item), .count = {}, .rounds = item.rounds};
        if (item.count != 0) shown.count = item.count;
        shown.holds = !item.contents.empty();
        const std::optional<std::uint32_t> definition = PW::FindItem(tables, item.item);
        InventoryRegionSnapshot region{shown.id, shown, {}};
        if (definition) {
            for (const sim::EquipmentSlot& slot : tables.items[*definition].container) {
                region.slots.push_back({shown.id, static_cast<std::uint32_t>(region.slots.size() + 1), slot.name, std::nullopt, slot});
            }
        }
        for (const PW::CarriedItem& each : item.contents) {
            InventoryItemSnapshot inside = self(self, each);
            const auto slot = std::ranges::find(region.slots, each.slot, &InventorySlotSnapshot::name);
            if (slot != region.slots.end()) slot->item = std::move(inside);
        }
        if (!region.slots.empty()) opened.shut.push_back({std::move(region), false});
        return shown;
    };
    InventoryRegionSnapshot rows{kStashRows, std::nullopt, {}};
    for (const StashedItem& item : stash) rows.slots.push_back({kStashRows, static_cast<std::uint32_t>(rows.slots.size() + 1), {}, add(add, item)});
    opened.searched.push_back(std::move(rows));
    return opened;
}

BasketState OpenBasket(const BasketMoment& moment) {
    BasketState state;
    const std::vector<QuestPiece> there = PiecesThere(moment);
    const bool stashAlone = TakesOf(moment.quest, {}, there, PieceFrom::Carried) == 0 && TakesOf(moment.quest, {}, there, PieceFrom::Stash) != 0;
    if (stashAlone) state.side = PieceFrom::Stash;
    return state;
}

void TurnSide(BasketState& state, const PieceFrom side) {
    if (state.side == side) return;
    state.side = side;
    state.window = 0;
    if (state.selected && !state.selected->in) state.selected.reset();
}

void OpenWindow(BasketState& state, const BasketSpot& spot) {
    if (spot.shut) state.window = IdAt(state.side, spot.piece.at);
}

void Follow(BasketState& state, const BasketMoment& moment, const present::UiLines& lines) {
    // What a delivery takes of the player's own is out of the World before the answer: the basket is as it was asked.
    if (moment.waits) return;
    const std::vector<QuestPiece> there = PiecesThere(moment);
    if (Refresh(state.basket, there)) state.said = Tell(lines, UiLine::BasketChanged);
    const InventorySnapshot stash = StashOpened(moment.tables, moment.stash);
    if (state.window != 0 && FindShut(SideOf(moment, state.side, stash), state.window) == nullptr) state.window = 0;
    if (state.asking) {
        const QuestPiece* now = FindPiece(there, state.asking->of.piece);
        if (now == nullptr || RoomFor(moment.quest, state.basket, *now) < state.asking->count.maximum) state.asking.reset();
    }
    if (state.selected && state.selected->in && InBasket(state.basket, state.selected->piece) == 0) state.selected.reset();
}

void Give(BasketState& state, const BasketMoment& moment, const present::UiLines& lines, const BasketSpot& spot, const bool split) {
    if (moment.waits || spot.in) return;
    state.said.clear();
    if (spot.full) {
        state.said = Tell(lines, UiLine::BasketFull, {{"item", NameOfItem(moment.tables, spot.piece.item)}});
        return;
    }
    if (split && spot.piece.stacks && spot.room > 1) {
        const SplitCount count{spot.room, spot.room / 2};
        state.asking = BasketAsk{spot, count, count.initial};
        return;
    }
    if (spot.room != 0) PutIn(state.basket, moment.quest, PiecesThere(moment), spot.piece, spot.room);
}

void GiveAsked(BasketState& state, const BasketMoment& moment) {
    const std::optional<BasketAsk> asked = std::exchange(state.asking, std::nullopt);
    if (asked && !moment.waits) PutIn(state.basket, moment.quest, PiecesThere(moment), asked->of.piece, asked->chosen);
}

void TakeBack(BasketState& state, const BasketMoment& moment, const BasketSpot& spot) {
    if (moment.waits || !spot.in) return;
    state.said.clear();
    std::erase_if(state.basket, [&](const QuestPiece& entry) { return entry.from == spot.piece.from && entry.at == spot.piece.at; });
    if (state.selected && SameSpot(*state.selected, spot)) state.selected.reset();
}

const BasketSpot* BasketPage::SpotAt(const std::string_view list, const std::size_t row) const {
    const auto found = spots.find(list);
    return found != spots.end() && row < found->second.size() && found->second[row] ? &*found->second[row] : nullptr;
}

const BasketSpot* BasketPage::SpotNow(const BasketSpot& spot) const {
    for (const auto& [list, rows] : spots) {
        const auto found = std::ranges::find_if(rows, [&](const std::optional<BasketSpot>& row) { return row && SameSpot(*row, spot); });
        if (found != rows.end()) return &**found;
    }
    return nullptr;
}

BasketPage BasketPageOf(const BasketMoment& moment, const present::UiLines& lines, const present::QuestPageSettings& settings, const BasketState& state) {
    BasketPage page;
    Ui::UiBindings& bindings = page.bindings;
    const std::vector<QuestPiece> there = PiecesThere(moment);
    const InventorySnapshot stash = StashOpened(moment.tables, moment.stash);
    const bool carried = state.side == PieceFrom::Carried;

    InventorySnapshot side = SideOf(moment, state.side, stash);
    side.window = state.window;
    InventoryPageState turned;
    turned.packPage = state.packPage;
    turned.openedPage = state.stashPage;
    InventoryCells cells = CellsOf(side, lines, settings.layout, turned);
    const Left left{moment, state, side, there};
    Mark(page, left, lines, cells, InventoryList::Weapon, "weapons");
    Mark(page, left, lines, cells, InventoryList::Gear, "gear");
    Mark(page, left, lines, cells, InventoryList::Pocket, "pockets");
    Mark(page, left, lines, cells, InventoryList::Pack, "pack");
    Mark(page, left, lines, cells, InventoryList::Opened, "stash");
    Mark(page, left, lines, cells, InventoryList::Window, "window");
    SetOwnSlots(bindings, cells, !moment.inventory.worn.empty());
    page.packPages = cells.Of(InventoryList::Pack).pages;
    page.stashPages = cells.Of(InventoryList::Opened).pages;
    bindings.Set("stash", cells.Of(InventoryList::Opened).list);
    SetPages(bindings, "stash", cells.Of(InventoryList::Opened).page, page.stashPages);
    bindings.Set("stash_count", Tell(lines, UiLine::BasketPieces, {{"count", Text(moment.stash.size())}}));
    bindings.Set("side", std::string(carried ? "carried" : "stash"));
    bindings.Set("on_carried", carried);
    bindings.Set("on_stash", !carried);
    bindings.Set("side_carried", Tell(lines, UiLine::BasketCarried, {{"count", Text(TakesOf(moment.quest, state.basket, there, PieceFrom::Carried))}}));
    bindings.Set("side_stash", Tell(lines, UiLine::BasketStash, {{"count", Text(TakesOf(moment.quest, state.basket, there, PieceFrom::Stash))}}));

    const InventoryShutSnapshot* window = WindowOf(side);
    std::string title = window != nullptr && window->region.item ? window->region.item->name : std::string();
    if (window != nullptr && !carried) title = Tell(lines, UiLine::ItemWindow, {{"item", std::move(title)}, {"place", Tell(lines, UiLine::BasketFromStash)}});
    bindings.Set("window_open", window != nullptr);
    bindings.Set("window_title", std::move(title));
    bindings.Set("window", cells.Of(InventoryList::Window).list);

    bindings.Set("title", Tell(lines, UiLine::BasketTitle, {{"quest", moment.quest.name.text}}));
    page.goalPages = static_cast<std::uint32_t>(PageCount(moment.quest.objectives.size(), kBasketRows));
    const std::uint32_t goalPage = std::min(state.goalPage, page.goalPages - 1);
    SetPages(bindings, "goals", goalPage, page.goalPages);
    for (std::size_t row = 0; row < kBasketRows; ++row) SetRow(page, moment, lines, state, row, goalPage * kBasketRows + row);
    bindings.Set("reward", RewardLine(moment, lines));
    SetSaid(bindings, SentenceOf(moment, lines, state));
    page.ready = !moment.waits && moment.shut.empty() && JustFills(moment.quest, state.basket);
    bindings.Set("ready", page.ready);
    bindings.Set("locked", moment.waits);

    bindings.Set("asking", state.asking.has_value());
    bindings.Set("ask_fraction", state.asking ? FractionOf(state.asking->count, state.asking->chosen) : 0.0);
    bindings.Set("ask_count", static_cast<std::int64_t>(state.asking ? state.asking->chosen : 0));
    return page;
}

} // namespace object_fps_pvp::client
