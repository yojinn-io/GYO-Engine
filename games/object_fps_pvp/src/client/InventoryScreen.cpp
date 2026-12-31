#include "client/InventoryScreen.hpp"

#include "client/ControlsState.hpp"
#include "client/DepartureView.hpp"
#include "client/FocusCardView.hpp"
#include "client/GameOrigin.hpp"
#include "client/ItemRequestsSent.hpp"
#include "client/Overlay.hpp"
#include "client/OwnHurt.hpp"
#include "client/OwnStash.hpp"
#include "client/Pages.hpp"
#include "client/SystemMounts.hpp"
#include "client/WorldReads.hpp"
#include "client/WornSave.hpp"
#include "gyo/GameConfig.hpp"
#include "object_fps_pvp/client/CarriedPlacer.hpp"
#include "object_fps_pvp/client/Save.hpp"
#include "object_fps_pvp/client/Stash.hpp"
#include "object_fps_pvp/sim/CombatRules.hpp"
#include "object_fps_pvp/world/ItemTree.hpp"
#include "object_fps_pvp/world/PlayerActions.hpp"
#include "object_fps_pvp/world/PvpWorld.hpp"
#include "object_fps_pvp/world/Search.hpp"

#include "object_fps_pvp/present/InventoryTooltip.hpp"

#include "engine/base/Log.hpp"
#include "engine/input/Input.hpp"
#include "engine/math/linear/Vec2.hpp"
#include "engine/picking/Events.hpp"
#include "engine/state_machine/Names.hpp"
#include "engine/ui/UiLayout.hpp"
#include "engine/ui/UiNode.hpp"
#include "engine/ui/UiRoot.hpp"
#include "engine/world_asset/AssetRequests.hpp"
#include "engine/world_time/TimeTypes.hpp"

#include <algorithm>
#include <cmath>
#include <set>
#include <span>
#include <string_view>
#include <type_traits>
#include <utility>

namespace object_fps_pvp::client {

namespace Base = GYO::Engine::Base;
namespace I = GYO::Engine::Input;
namespace M = GYO::Engine::Math;
namespace P = GYO::Engine::Picking;
namespace SM = GYO::Engine::StateMachine;
namespace Ui = GYO::Engine::Ui;
namespace WT = GYO::Engine::WorldTime;

namespace {

// The regions a holder's tree shows, in open: the holder's own slots (item: the holder as an item; none for a player),
// then each container in it, in the tree's order, whose item shows (shows: whether an item of the tree is shown to the own
// player; an item not shown leaves its slot free and its container out); in shut, those of the containers shut in it.
struct TreeRegions final {
    std::vector<InventoryRegionSnapshot> open;
    std::vector<InventoryRegionSnapshot> shut;
};
template <class Shows, class ItemOf>
TreeRegions RegionsOf(const PW::ItemTree& tree, std::optional<InventoryItemSnapshot> holder, const Shows& shows, const ItemOf& itemOf) {
    TreeRegions regions;
    const auto region = [&](std::vector<InventoryRegionSnapshot>& into, const K::EntityId id, std::optional<InventoryItemSnapshot> item) {
        InventoryRegionSnapshot made{id, std::move(item), {}};
        const std::span<const sim::EquipmentSlot> slots = tree.AllSlotsOf(id);
        for (std::uint32_t slot = 1; slot <= slots.size(); ++slot) {
            InventorySlotSnapshot shown{id, slot, slots[slot - 1].name, std::nullopt, slots[slot - 1]};
            if (const PW::HeldEntry* entry = tree.In(id, slot); entry != nullptr && shows(*entry)) {
                shown.item = itemOf(*entry);
                shown.item->holds = std::ranges::any_of(tree.Entries(), [&](const PW::HeldEntry& in) { return in.in == entry->id && shows(in); });
            }
            made.slots.push_back(std::move(shown));
        }
        into.push_back(std::move(made));
    };
    region(regions.open, tree.Root(), std::move(holder));
    std::set<K::EntityId> hidden;
    for (const PW::HeldEntry& entry : tree.Entries()) {
        // Pre-order: a container comes before what is inside it.
        if (hidden.contains(entry.in) || !shows(entry)) {
            hidden.insert(entry.id);
            continue;
        }
        if (tree.AllSlotsOf(entry.id).empty()) continue;
        region(tree.SlotsOf(entry.id).empty() ? regions.shut : regions.open, entry.id, itemOf(entry));
    }
    return regions;
}
// Those of the own player's tree put into the inventory.
void PutOwn(InventorySnapshot& inventory, TreeRegions regions) {
    inventory.own = std::move(regions.open.front());
    inventory.worn.assign(std::make_move_iterator(regions.open.begin() + 1), std::make_move_iterator(regions.open.end()));
    for (InventoryRegionSnapshot& shut : regions.shut) inventory.shut.push_back({std::move(shut), false});
}

} // namespace

InventorySnapshot InventoryOf(K::World& world) {
    InventorySnapshot inventory;
    const auto* rules = FindResource<PW::GameRules>(world);
    if (rules == nullptr || !world.Types().ComponentIdOf<PW::Item>()) return inventory;
    const K::EntityId own = PW::OwnPlayer(world);
    if (own == 0) return inventory;
    std::set<K::EntityId> waiting;
    if (const auto* requests = FindResource<ClientItemRequests>(world)) {
        inventory.next = requests->next;
        for (const PW::ItemRequest& request : requests->pending) waiting.insert(request.op.item);
        if (!requests->recent.empty()) inventory.last = requests->recent.back();
        inventory.refusal = LastRefused(requests->recent);
    }
    const auto itemOf = [&](const PW::HeldEntry& entry) {
        InventoryItemSnapshot item;
        item.id = entry.id;
        if (entry.item.definition < rules->items.size()) {
            item.item = rules->items[entry.item.definition].id;
            item.name = rules->items[entry.item.definition].name.text;
        }
        item.count = entry.count;
        if (const auto* magazine = FindComponent<PW::Magazine>(world, entry.id)) item.rounds = magazine->rounds;
        item.waiting = waiting.contains(entry.id);
        return item;
    };
    const auto all = [](const PW::HeldEntry&) { return true; };
    const PW::ItemTree tree = PW::ItemTree::OfPlayer(*rules, world, world, world, own);
    PutOwn(inventory, RegionsOf(tree, std::nullopt, all, itemOf));
    const auto* searching = FindComponent<PW::Searching>(world, own);
    if (searching == nullptr) return inventory;
    inventory.searching = *searching;
    if (searching->holder == 0) return inventory;
    // The holder searched: a standing one (world::Container; no item, so no head) or a container on the ground (its
    // head the container).
    std::optional<PW::ItemTree> searched;
    std::optional<InventoryItemSnapshot> head;
    std::optional<InventoryStandingSnapshot> standing;
    if (const auto* container = FindComponent<PW::Container>(world, searching->holder)) {
        searched.emplace(PW::ItemTree::OfStanding(*rules, world, world, world, searching->holder, PW::SlotsOf(*rules, *container)));
        const auto* name = FindComponent<PW::DisplayName>(world, searching->holder);
        const bool body = std::holds_alternative<PW::BodySlots>(container->slots);
        standing = InventoryStandingSnapshot{name != nullptr ? *name : PW::DisplayName{}, body};
    } else if (const auto* holder = FindComponent<PW::Item>(world, searching->holder); holder != nullptr && holder->definition < rules->items.size()) {
        searched.emplace(PW::ItemTree::OfGround(*rules, world, world, world, searching->holder, holder->definition));
        head = itemOf(PW::HeldEntry{searching->holder, 0, *holder, std::nullopt, 0});
    } else {
        return inventory;
    }
    const auto* revealed = FindComponent<PW::Revealed>(world, own);
    const auto shown = [&](const PW::HeldEntry& entry) { return revealed == nullptr || revealed->Has(searching->holder, entry.id); };
    TreeRegions regions = RegionsOf(*searched, std::move(head), shown, itemOf);
    inventory.searched = std::move(regions.open);
    for (InventoryRegionSnapshot& shut : regions.shut) inventory.shut.push_back({std::move(shut), true});
    inventory.searched.front().standing = std::move(standing);
    return inventory;
}

namespace {

// The pages' gestures (inventory-i4-ui declaration 4.3, 4.5). shown: the inventory as the page last wrote it, and cells
// its cells (what is laid out, so what the picking hits: a list item's index is its row there); page: what the player
// chose of it, laid what it was then (none: nothing written yet); opened: the holder opened then. drag: the item
// dragged, from its row, and whether Shift was held as it began. released: a drag released, not yet taken by the page
// (where: the row it was released on, the list, whether on the page at all). pointer: where the pointer is (the window's
// logical pixels; none: not known yet). asking: a split's count box open, the Split it asks and the count chosen.
// clicked: the item last clicked and when (real seconds), the first of a double click.
// hovered: the row the pointer rests on (free or not) and the element under it. tooltip: its wait. ops: those asked, not yet taken by
// the exchange. asked: those whose request the picture does not have yet, by the number it will take (seen: the number
// next as it was asked). refused: why the last thing asked moved nothing, until the next click, drag or request. result: what the last thing asked
// between the World and the stash did (the stash's page).
struct InventoryGesture final {
    static constexpr bool kInSummary = false;
    struct Drag final {
        InventoryRow from;
        bool split = false;
    };
    struct Release final {
        InventoryRow from;
        std::optional<InventoryRow> to;
        std::optional<InventoryList> list;
        bool onPage = false;
        bool split = false;
    };
    struct CountAsk final {
        PW::ItemOp op;
        SplitCount count;
        std::uint32_t chosen = 1;
    };
    struct Clicked final {
        K::EntityId item = 0;
        double at = 0.0;
    };
    struct Asked final {
        K::EntityId item = 0;
        std::uint64_t seen = 0;
        std::uint64_t number = 0;
    };
    InventorySnapshot shown;
    InventoryCells cells;
    InventoryPageState page;
    std::optional<InventoryPageState> laid;
    K::EntityId opened = 0;
    std::optional<Drag> drag;
    std::optional<Release> released;
    std::optional<M::Vec2> pointer;
    std::optional<CountAsk> asking;
    std::optional<Clicked> clicked;
    std::optional<InventoryRow> hovered;
    K::EntityId hoveredElement = 0;
    present::TooltipWait tooltip;
    std::vector<PW::ItemOp> ops;
    std::vector<Asked> asked;
    std::string refused;
    std::string result;
};

// The presentation (the page's settings, the items' looks) and the page's document, held for the screen.
struct InventoryPresentation final {
    static constexpr bool kInSummary = false;
    std::shared_ptr<const PresentationContent> presentation;
    GYO::Engine::Asset::Handle<Ui::UiAsset> document;
};

// The save as a page of it shows it (the stash page; the inventory page where the player wears the save's items): the
// save; its inventory (own and worn: the carried tree, each carried item's id its CarriedPlacer id; searched, on the
// stash page: the stash, one region of kStashHolder); the indices that reach each carried
// item (by id less one); and what the last move says.
struct ShownStash final {
    static constexpr bool kInSummary = false;
    PlayerSave save;
    InventorySnapshot inventory;
    std::vector<std::vector<std::size_t>> paths;
    std::string result;
};
constexpr K::EntityId kStashHolder = CarriedPlacer::kRoot - 1;

struct CloseInventorySystem final {
    static constexpr std::string_view kName = "object_fps_pvp.CloseInventory";
};
struct CloseStashSystem final {
    static constexpr std::string_view kName = "object_fps_pvp.CloseStash";
};
struct DragInventorySystem final {
    static constexpr std::string_view kName = "object_fps_pvp.DragInventory";
};
struct AskItemOpsSystem final {
    static constexpr std::string_view kName = "object_fps_pvp.AskItemOps";
};
struct MoveInWornSystem final {
    static constexpr std::string_view kName = "object_fps_pvp.MoveInWorn";
};
struct DragStashSystem final {
    static constexpr std::string_view kName = "object_fps_pvp.DragStash";
};
struct AskStashOpsSystem final {
    static constexpr std::string_view kName = "object_fps_pvp.AskStashOps";
};
struct MoveInStashSystem final {
    static constexpr std::string_view kName = "object_fps_pvp.MoveInStash";
};

using UiNodes = K::Query<K::Read<Ui::UiNode>>;
using LaidOut = K::Query<K::Read<Ui::UiComputedNode>>;
using PageRoots = K::Query<K::Write<Ui::UiBindings>, K::Read<Ui::UiRootState>>;
using Uses = K::Query<K::Read<PW::ItemUse>>;

// The carried item at path in a save's carried list.
const PW::CarriedItem& CarriedAt(const std::vector<PW::CarriedItem>& carried, const std::span<const std::size_t> path) {
    const PW::CarriedItem* item = &carried[path.front()];
    for (std::size_t i = 1; i < path.size(); ++i) item = &item->contents[path[i]];
    return *item;
}

// An item that is in no World, as a page shows it.
InventoryItemSnapshot ItemOutside(const PW::GameRules& rules, const std::string& id, const std::uint32_t rounds, const std::uint32_t count) {
    InventoryItemSnapshot item;
    item.item = id;
    item.name = present::ItemName(rules.items, id);
    const std::optional<std::uint32_t> definition = PW::FindItem(rules, id);
    if (definition && rules.items[*definition].stack) item.count = count;
    item.rounds = rounds;
    return item;
}
// The stash as the holder opened: a row an item.
void AddStashRow(const PW::GameRules& rules, InventoryRegionSnapshot& stash, const StashedItem& stashed, const bool waiting) {
    stash.slots.push_back({kStashHolder, static_cast<std::uint32_t>(stash.slots.size() + 1), {}, ItemOutside(rules, stashed.item, stashed.rounds, stashed.count)});
    stash.slots.back().item->holds = !stashed.contents.empty();
    stash.slots.back().item->waiting = waiting;
}

// A page's view of a save (withStash: the stash page's), with what its last move says.
ShownStash StashOf(const PW::GameRules& rules, PlayerSave save, std::string result, const bool withStash) {
    ShownStash shown;
    const CarriedPlacer placer(rules, save.body.items);
    const auto carriedOf = [&](const PW::HeldEntry& entry) {
        const PW::CarriedItem& carried = CarriedAt(save.body.items, placer.PathOf(entry.id));
        InventoryItemSnapshot item = ItemOutside(rules, carried.item, carried.rounds, carried.count);
        item.id = entry.id;
        return item;
    };
    const auto all = [](const PW::HeldEntry&) { return true; };
    PutOwn(shown.inventory, RegionsOf(placer.Tree(), std::nullopt, all, carriedOf));
    if (withStash) {
        InventoryRegionSnapshot stash{kStashHolder, std::nullopt, {}};
        for (const StashedItem& stashed : save.stash) AddStashRow(rules, stash, stashed, false);
        shown.inventory.searched.push_back(std::move(stash));
    }
    shown.inventory.stash = withStash;
    for (std::size_t id = 1; id <= placer.Tree().Entries().size(); ++id) {
        const std::span<const std::size_t> path = placer.PathOf(static_cast<K::EntityId>(id));
        shown.paths.emplace_back(path.begin(), path.end());
    }
    shown.save = std::move(save);
    shown.result = std::move(result);
    return shown;
}

// The save read into the page; one that does not read: empty lists, and what it says.
ShownStash ReadStash(const PW::GameRules& rules, const present::UiLines& lines, const std::string& path, const bool withStash) {
    auto save = ReadSave(path);
    if (!save) return StashOf(rules, PlayerSave{}, SaveText(lines, save.error()), withStash);
    return StashOf(rules, std::move(*save), {}, withStash);
}

// Whether the own player is there and alive (the Frame World's copy of it).
bool OwnAlive(const ClientView& view, const K::Query<K::Read<PW::PlayerCombat>>& combats) {
    const PW::PlayerCombat* combat = view.ownPlayer != 0 ? combats.Get<PW::PlayerCombat>(view.ownPlayer) : nullptr;
    return combat != nullptr && combat->life == sim::LifeState::Alive;
}

// Where on the page an element is: the row of one of its lists it is in (none: no row; cells: as last written), the
// list it is in (a row or between them; none: in none), and whether it is on the page at all (one of the overlay's
// elements: a list, the panel, a title). From the element up along ChildOf to the first list.
struct PagePlace final {
    std::optional<InventoryRow> row;
    std::optional<InventoryList> list;
    bool onPage = false;
};
PagePlace PlaceOf(const K::EntityId element, const std::span<const K::EntityId> path, const UiNodes& nodes, const InventoryCells& cells) {
    PagePlace place;
    std::optional<std::size_t> row;
    // True once the walk is over (a list reached).
    const auto look = [&](const K::EntityId entity) {
        const Ui::UiNode* node = nodes.Get<Ui::UiNode>(entity);
        if (node == nullptr || node->element == nullptr) return false;
        place.onPage = place.onPage || node->root == kOverlay;
        if (!row && node->listItem) row = node->listItem;
        if (node->element->type != Ui::UiElementType::FixedStepList) return false;
        place.list = InventoryListOf(node->element->binding);
        if (place.list && row) {
            const std::vector<InventoryRow>& shown = cells.Of(*place.list).rows;
            if (*row < shown.size()) place.row = shown[*row];
        }
        return true;
    };
    if (look(element)) return place;
    for (const K::EntityId entity : path) {
        if (look(entity)) break;
    }
    return place;
}

// What the pages move, in the log: a drag refused leaves nothing else behind to tell it from one that was not made.
void Note(const std::string& text) { Base::Log(Base::LogLevel::Info, GYO_GAME_ID, "items: " + text); }

// A row's slot by its name; the stash.
std::string SlotText(const InventorySnapshot& inventory, const InventoryRow& row) {
    if (row.holder == kStashHolder) return "the stash";
    const InventorySlotSnapshot* slot = FindSlot(inventory, row.holder, row.slot);
    return slot != nullptr ? slot->name : "no slot";
}

// Why an item of a page may not be dropped now (none: it may).
std::optional<PW::ItemRefusal> DropRefusal(const PW::GameRules& rules, const ClientView& view, const InventoryItemSnapshot& item) {
    std::optional<PW::Item> dropped;
    if (const auto definition = PW::FindItem(rules, item.item)) dropped = PW::Item{*definition};
    // A page is open only while the own player lives.
    return PW::JudgeAction({.action = PW::PlayerAction::Drop, .rules = rules, .playing = view.begun, .alive = true, .item = dropped ? &*dropped : nullptr});
}

// A drag released on no slot moves nothing: the page says so (refused: why it is not dropped either, where that is why).
void Miss(InventoryGesture& g, const InventoryRow& from, const present::UiLines& lines, const std::optional<PW::ItemRefusal> refused = std::nullopt) {
    g.refused = present::Say(lines, refused ? RefusalLine(*refused) : present::UiLine::ItemMissed, {}).value_or(std::string());
    Note(from.item->item + " from " + SlotText(g.shown, from) + ": released on no slot");
}

// The inventory laid out as the page's cells, when it or what the player chose of the page changed since the last time;
// true: it did. The items asked about whose request is not in the picture yet are marked as waiting too; the item
// selected is followed to where it went, and gone is no longer selected; another holder opened shows its first page. A
// refusal that came while the page is open is said.
bool LayOut(InventoryGesture& g, const InventorySnapshot& inventory, const present::UiLines& lines, const PresentationContent& presentation) {
    // Below the number seen, the numbers are another World's: the op went with the one it was asked of.
    std::erase_if(g.asked, [&](const InventoryGesture::Asked& asked) { return inventory.next > asked.number || inventory.next < asked.seen; });
    std::optional<InventorySnapshot> marked;
    if (!g.asked.empty()) {
        marked = inventory;
        const auto mark = [&](InventoryRegionSnapshot& region) {
            for (InventorySlotSnapshot& slot : region.slots) {
                if (slot.item && std::any_of(g.asked.begin(), g.asked.end(), [&](const auto& asked) { return asked.item == slot.item->id; })) {
                    slot.item->waiting = true;
                }
            }
        };
        if (marked->own) mark(*marked->own);
        std::for_each(marked->worn.begin(), marked->worn.end(), mark);
        std::for_each(marked->searched.begin(), marked->searched.end(), mark);
        for (InventoryShutSnapshot& shut : marked->shut) mark(shut.region);
    }
    const InventorySnapshot& now = marked ? *marked : inventory;
    const K::EntityId opened = now.searched.empty() ? 0 : now.searched.front().holder;
    if (std::exchange(g.opened, opened) != opened) g.page.openedPage = 0;
    if (g.page.selected) g.page.selected = RowNow(now, *g.page.selected);
    if (g.laid && *g.laid == g.page && g.shown == now) return false;
    if (g.laid && now.refusal && now.refusal != g.shown.refusal) g.refused = ResultText(now.refusal, lines);
    g.shown = now;
    g.cells = CellsOf(g.shown, lines, presentation.inventory.layout, g.page, presentation.itemLooks);
    g.page.packPage = g.cells.Of(InventoryList::Pack).page;
    g.page.openedPage = g.cells.Of(InventoryList::Opened).page;
    g.laid = g.page;
    return true;
}

// Asks an op, unless a request of its item is not answered yet: the item may be about to go (a second drop, a second
// move from where it no longer is).
void Ask(InventoryGesture& g, const PW::ItemOp& op) {
    const InventorySlotSnapshot* slot = FindSlotOf(g.shown, op.item);
    if (slot != nullptr && slot->item->waiting) return;
    if (std::any_of(g.asked.begin(), g.asked.end(), [&](const InventoryGesture::Asked& asked) { return asked.item == op.item; })) return;
    const std::uint64_t number = g.asked.empty() ? g.shown.next : std::max(g.shown.next, g.asked.back().number + 1);
    g.asked.push_back({op.item, g.shown.next, number});
    g.ops.push_back(op);
    g.refused.clear();
    g.result.clear();
    if (slot == nullptr) return;
    const std::string to = op.kind == PW::ItemOpKind::Drop ? "the ground"
                           : op.kind == PW::ItemOpKind::Use ? "be used"
                           : op.slot == 0                  ? "into " + std::to_string(op.holder)
                                                           : SlotText(g.shown, InventoryRow{op.holder, op.slot, std::nullopt});
    // By the item's id: NoteItemResults notes its result (an item has one request at a time).
    Note("item " + std::to_string(op.item) + " asked: " + slot->item->item + " from " + SlotText(g.shown, {slot->holder, slot->slot, std::nullopt}) + " to " + to);
}

// A list turned a page by its ◀ and ▶ (past an end: LayOut keeps it).
void TurnPage(InventoryPageState& page, const std::string_view action) {
    const auto back = [](std::uint32_t& at) { at -= at > 0 ? 1 : 0; };
    if (action == "pvp.pack_prev") back(page.packPage);
    if (action == "pvp.pack_next") ++page.packPage;
    if (action == "pvp.opened_prev") back(page.openedPage);
    if (action == "pvp.opened_next") ++page.openedPage;
}

// What the page says of an item: its label, what using it does and, when it has one, its description; that it has others in it, first.
present::TooltipContent ContentOf(const InventoryItemSnapshot& item, const present::UiLines& lines, const PW::GameRules& rules,
                                  const PresentationContent& presentation) {
    present::TooltipContent content;
    if (const std::optional<std::uint32_t> definition = PW::FindItem(rules, item.item)) {
        content = present::TooltipOf(lines, rules.items[*definition], item.rounds, item.count.value_or(0), presentation.itemLooks, rules.effects);
    } else {
        content.label = present::ItemLabel(lines, item.name, item.rounds, item.count.value_or(0));
    }
    if (const auto holds = item.holds ? present::Say(lines, present::UiLine::ItemHolds, {}) : std::nullopt) {
        content.description = content.description ? *holds + "\n" + *content.description : *holds;
    }
    return content;
}

// The gestures' bindings added to a page's: inv_dragging, inv_drag_x, inv_drag_y and inv_drag_label (the dragged item
// following the pointer; over one's own slot that wears it, whether letting it go does), inv_split_open, inv_split_fraction and inv_split_count (the count box), inv_tip_shown,
// inv_tip_x, inv_tip_y and inv_tip_text (the tooltip: its label, what using it does and its description, each on the next line; placed by the
// size it was laid out at), inv_detail_name and inv_detail_text (the item selected; of one that is used what that does alone:
// the box has room for its two lines), inv_refused (why the last thing asked
// moved nothing, in the description's place; inv_result says nothing meanwhile) and inv_equip_shown (装備 offered).
Ui::UiBindings WithGestures(Ui::UiBindings bindings, const InterfaceLines& lines, const PW::GameRules& rules, const InventoryGesture& gesture,
                            const Ui::UiRootState* state, const LaidOut& laidOut, const PresentationContent& presentation, const double now) {
    std::optional<M::Vec2> at;
    if (state != nullptr && gesture.pointer) at = Ui::ToCanvasPoint(*state, *gesture.pointer);
    present::TooltipContent detail;
    if (gesture.page.selected) detail = ContentOf(*gesture.page.selected->item, lines.lines, rules, presentation);
    bindings.Set("inv_detail_name", detail.label);
    bindings.Set("inv_detail_text", gesture.refused.empty() ? detail.use.value_or(detail.description.value_or(std::string())) : std::string());
    bindings.Set("inv_refused", gesture.refused);
    if (!gesture.refused.empty()) bindings.Set("inv_result", std::string());
    bindings.Set("inv_equip_shown", EquipOf(rules, gesture.shown, gesture.page.selected).offered);
    const bool dragging = gesture.drag.has_value() && at.has_value();
    bindings.Set("inv_dragging", dragging);
    bindings.Set("inv_drag_x", static_cast<double>(at ? at->x : 0.0F));
    bindings.Set("inv_drag_y", static_cast<double>(at ? at->y : 0.0F));
    std::string dragged = gesture.drag ? ContentOf(*gesture.drag->from.item, lines.lines, rules, presentation).label : std::string();
    if (const WearDrop wear = gesture.drag ? WearDropOf(rules, gesture.shown, gesture.drag->from, gesture.hovered) : WearDrop::Nothing; wear != WearDrop::Nothing) {
        const present::UiLine line = wear == WearDrop::Wears ? present::UiLine::ItemWear : present::UiLine::ItemWearTaken;
        dragged = present::Say(lines.lines, line, {{"item", dragged}}).value_or(dragged);
    } else if (gesture.drag && OverWrongKind(rules, gesture.shown, gesture.drag->from, gesture.hovered)) {
        dragged = present::Say(lines.lines, present::UiLine::ItemNotHere, {{"item", dragged}}).value_or(dragged);
    }
    bindings.Set("inv_drag_label", std::move(dragged));
    bindings.Set("inv_split_open", gesture.asking.has_value());
    bindings.Set("inv_split_fraction", gesture.asking ? FractionOf(gesture.asking->count, gesture.asking->chosen) : 0.0);
    bindings.Set("inv_split_count", static_cast<std::int64_t>(gesture.asking ? gesture.asking->chosen : 0));
    // The tooltip: shown once the wait is over, at the pointer, flipped by its laid-out size.
    const std::optional<present::TooltipSettings>& settings = presentation.inventory.tooltip;
    // The hovered slot's item as the page shows it now (not as it was when the pointer came to rest).
    const InventorySlotSnapshot* hoveredSlot = gesture.hovered ? FindSlot(gesture.shown, gesture.hovered->holder, gesture.hovered->slot) : nullptr;
    const InventoryItemSnapshot* hoveredItem = hoveredSlot != nullptr && hoveredSlot->item ? &*hoveredSlot->item : nullptr;
    const bool tip = settings && !dragging && !gesture.asking && at && hoveredItem != nullptr && present::TooltipShows(gesture.tooltip, now, *settings);
    std::array<float, 2> place{};
    present::TooltipContent content;
    if (const std::optional<Ui::UiCanvasFit> fit = tip ? Ui::CanvasFitOf(*state) : std::nullopt; fit) {
        content = ContentOf(*hoveredItem, lines.lines, rules, presentation);
        std::array<float, 2> size{};
        for (const auto& [id, entity] : state->nodes) {
            if (id != "inv_tip") continue;
            if (const Ui::UiComputedNode* node = laidOut.Get<Ui::UiComputedNode>(entity); node != nullptr) {
                size = {node->boundsPixels.width / fit->scale, node->boundsPixels.height / fit->scale};
            }
        }
        place = present::PlaceTooltip({at->x, at->y}, size, {fit->size.x, fit->size.y}, *settings);
    }
    bindings.Set("inv_tip_shown", tip);
    bindings.Set("inv_tip_x", static_cast<double>(place[0]));
    bindings.Set("inv_tip_y", static_cast<double>(place[1]));
    std::string text = content.label;
    for (const std::optional<std::string>& more : {content.use, content.description}) {
        if (more) text += "\n" + *more;
    }
    bindings.Set("inv_tip_text", std::move(text));
    return bindings;
}

// The inventory page's own bindings: InventoryBindings, and inv_drop_shown (X drops the item selected; not where it may not
// be dropped), and 使う (uses: the own player's).
Ui::UiBindings InventoryPageBindings(const InventoryGesture& gesture, const InterfaceLines& lines, const ClientView& view, const PW::GameRules& rules, const Uses& uses) {
    Ui::UiBindings bindings =
        InventoryBindings(gesture.shown, gesture.cells, lines.lines, view.stepNanoseconds, rules.tables.search.seconds, SearchClock(view));
    bindings.Set("inv_drop_shown", gesture.page.selected && !DropRefusal(rules, view, *gesture.page.selected->item));
    bindings.Set("inv_drop_label", present::Say(lines.lines, present::UiLine::ItemDrop, {}).value_or(std::string()));
    SetUse(bindings, gesture.shown, lines.lines, UseOffered(rules, gesture.shown, gesture.page.selected, view.begun), uses.Get<PW::ItemUse>(view.ownPlayer), view.tick);
    return bindings;
}

// The own bindings of a page of the save: InventoryBindings (nothing searched), inv_drop_shown (X puts the carried item
// selected into the stash: there is no ground here), inv_result what the last move says; nothing is used there.
Ui::UiBindings StashPageBindings(const InventoryGesture& gesture, const std::string& result, const InterfaceLines& lines, const ClientView& view,
                                 const PW::GameRules& rules) {
    Ui::UiBindings bindings =
        InventoryBindings(gesture.shown, gesture.cells, lines.lines, view.stepNanoseconds, rules.tables.search.seconds, SearchClock(view));
    bindings.Set("inv_drop_shown", gesture.page.selected && gesture.page.selected->holder != kStashHolder);
    bindings.Set("inv_drop_label", present::Say(lines.lines, present::UiLine::ItemPutAway, {}).value_or(std::string()));
    SetUse(bindings, gesture.shown, lines.lines, false, nullptr, 0);
    bindings.Set("inv_result", result);
    return bindings;
}

// A page's bindings made now's (a binding written only when it changed).
void Follow(PageRoots& roots, const Ui::UiBindings& now) {
    auto bindings = roots.GetMut<Ui::UiBindings>(kOverlay);
    if (!bindings) return;
    for (const auto& [id, value] : now.values) {
        const Ui::UiBindingValue* was = bindings.Read().Find(id);
        if (was == nullptr || *was != value) bindings.Get().Set(id, value);
    }
}

// The real time in seconds (the tooltip's: a pause does not hold it).
double RealSeconds(const WT::RealTime& real) { return static_cast<double>(real.elapsed) * 1e-9; }

// Whether the Match has taken every E pressed at something to search. Until then what it searches may be from before that E.
bool SearchAnswered(const ClientControls& controls, const ClientView& view) { return controls.searchesAsked == view.searchesAnswered; }

// What E was pressed at is forgotten once no page will show it: the Match took the E and does not search it, or another
// page came first, or the stash's page was left. The inventory page forgets it as it is left (LeaveOpened): the search may
// go on for some frames more, and would open the page again.
K::SystemResult ForgetOpened(K::Res<GamePageState> page, K::Res<ClientControls> controls, K::Res<ClientView> view, K::Res<ShownInventory> shown,
                             K::ResMut<Opened> opened) {
    if (opened.Read().things.empty() || page->Current() == GamePage::Inventory || page->Current() == GamePage::Stash) return {};
    const bool begun = Searches(shown->inventory, opened.Read()) && !shown->gone;
    if (page->Current() != GamePage::Playing || (SearchAnswered(*controls, *view) && !begun)) opened->things.clear();
    return {};
}

// GamePage.Exit.Inventory.
K::SystemResult LeaveOpened(K::ResMut<Opened> opened) {
    opened->things.clear();
    return {};
}

// Playing: Tab opens the inventory at one's own alone, E at something to search opens it at that (Opened, which UseFocus
// writes; the same press begins its search in the World), while the own player is alive (not once set off:
// DepartureStaying). E opens it once the Match has begun that search, not at the press: until then what the page shows is
// not known, and it would change its layout before the player's eyes; a search the Match does not begin opens none. Tab over
// an E, of the same frame or not answered yet. From E at a way out (UseFocus), over a Tab of the same frame, Tab opens none
// (and is not kept) until the authority has answered; answered and not set off (the others still to come), it opens again.
K::SystemResult OpenInventory(K::Res<ClientControls> controls, K::Res<ClientView> view, K::Query<K::Read<PW::PlayerCombat>> combats,
                              K::Res<ShownInventory> shown, K::ResMut<Opened> opened, K::ResMut<GamePageRequest> page) {
    if (controls->tabPressed) opened->things.clear();
    const bool begun = Searches(shown->inventory, opened.Read()) && !shown->gone;
    const bool asked = controls->tabPressed || begun;
    const bool answered = controls->exitsAsked == view->exitsAnswered;
    if (asked && answered && OwnAlive(*view, combats)) page->Request(GamePage::Inventory);
    return {};
}

// What the inventory's window is of: the last opened of the containers shut in it (0: no window).
K::EntityId OpenedWindow(const Opened& opened, const InventorySnapshot& inventory) {
    const auto last = std::find_if(opened.things.rbegin(), opened.things.rend(), [&](const K::EntityId id) { return FindShut(inventory, id) != nullptr; });
    return last != opened.things.rend() ? *last : 0;
}
InventorySnapshot WithWindow(InventorySnapshot inventory, const Opened& opened) {
    inventory.window = OpenedWindow(opened, inventory);
    return inventory;
}

// What the page shows of the inventory: what is searched only when it is what was opened.
InventorySnapshot OnPage(const ShownInventory& shown, const Opened& opened) {
    InventorySnapshot page = shown.inventory;
    if (!Searches(page, opened)) HideSearched(page);
    return WithWindow(std::move(page), opened);
}

// A container shut in the inventory opened: its window in the place of another's (one at a time).
void OpenWindow(K::ResMut<Opened>& opened, const InventorySnapshot& inventory, const K::EntityId id) {
    if (OpenedWindow(opened.Read(), inventory) == id) return;
    std::erase_if(opened->things, [&](const K::EntityId thing) { return FindShut(inventory, thing) != nullptr; });
    opened->things.push_back(id);
}

// The page's window closed, by Esc (false: there is none).
bool CloseWindow(K::ResMut<Opened>& opened, const InventorySnapshot& shown) {
    if (shown.window == 0) return false;
    std::erase(opened->things, shown.window);
    return true;
}

// A container opened that is shut in the inventory no more (worn, dropped, out of reach) is forgotten: it does not open
// again by itself. What is searched stays: what becomes of it is the page's to say (CloseInventory).
void ForgetGone(K::ResMut<Opened>& opened, const InventorySnapshot& inventory, const K::EntityId searched) {
    const auto gone = [&](const K::EntityId id) { return id != searched && FindShut(inventory, id) == nullptr; };
    if (std::ranges::any_of(opened.Read().things, gone)) std::erase_if(opened->things, gone);
}

// The stash's page where the World has the items: one's own as the picture has it, and the stash (OwnStash). An item on its way
// between the two waits where it was.
InventorySnapshot OnStashPage(const PW::GameRules& rules, const ShownInventory& shown, const OwnStash& own, const Opened& opened) {
    InventorySnapshot page = shown.inventory;
    HideSearched(page);
    std::set<K::EntityId> waiting;
    for (const StashAsked& asked : own.requests->All()) {
        for (const PW::ItemPart& part : asked.request.parts) waiting.insert(part.item);
    }
    const auto mark = [&](InventoryRegionSnapshot& region) {
        for (InventorySlotSnapshot& slot : region.slots) {
            if (slot.item && waiting.contains(slot.item->id)) slot.item->waiting = true;
        }
    };
    if (page.own) mark(*page.own);
    std::ranges::for_each(page.worn, mark);
    for (InventoryShutSnapshot& shut : page.shut) mark(shut.region);
    InventoryRegionSnapshot stash{kStashHolder, std::nullopt, {}};
    for (const StashRow& row : RowsOf(own)) AddStashRow(rules, stash, row.item, !row.place);
    page.searched.push_back(std::move(stash));
    page.stash = true;
    return WithWindow(std::move(page), opened);
}

// No gesture under way: where the pointer is stays known, and the ops asked still go, their items still waiting.
InventoryGesture Afresh(InventoryGesture& was) {
    InventoryGesture next;
    next.pointer = was.pointer;
    next.ops = std::move(was.ops);
    next.asked = std::move(was.asked);
    return next;
}

// GamePage.Enter.Inventory, and (withStash) GamePage.Enter.Stash where the World has the items: no gesture under way; the
// page as the last picture has it. The stash's shows nothing opened before it, and the stash as the save has it by now.
template <bool withStash>
K::SystemResult EnterInventory(K::Res<ShownInventory> shown, K::ResMut<Opened> opened, K::Res<InterfaceLines> lines, K::Res<ClientView> view,
                               K::Res<PW::GameRules> rules, K::ResMut<OwnStash> own, K::ResMut<InventoryGesture> gesture, LaidOut laidOut, K::Res<InventoryPresentation> presentation,
                               K::Res<WT::RealTime> real, Uses uses, OverlayRoots roots) {
    InventoryGesture& g = gesture.Get();
    g = Afresh(g);
    if constexpr (withStash) {
        if (!opened.Read().things.empty()) opened->things.clear();
        if (const auto read = ReadOwn(own.Get()); !read) g.result = SaveText(lines->lines, read.error());
    }
    LayOut(g, withStash ? OnStashPage(*rules, *shown, own.Read(), opened.Read()) : OnPage(*shown, opened.Read()), lines->lines, *presentation->presentation);
    Ui::UiBindings bindings = WithGestures(withStash ? StashPageBindings(g, g.result, *lines, *view, *rules) : InventoryPageBindings(g, *lines, *view, *rules, uses), *lines, *rules, g, nullptr, laidOut,
                                           *presentation->presentation, RealSeconds(*real));
    SetCells(bindings, g.cells);
    PutOverlay(roots, presentation->document, "inventory", std::move(bindings));
    return {};
}

// A page (the inventory or the stash): the picking's events of the page (the Mouse's left button). A drag begun at an
// item's slot is followed; released, it is left for the page (released) with where: the elements under the pointer as
// the button went up (PointerReleased, then DragEnded: picking's order), the dragged one among them (picking sends it no
// Dropped: an entity is never its own drop target). A click on an item selects it; a second one on the same item within the
// time of a double click opens its window when it is a container shut (not with Ctrl held). The count is of the item, not
// of the element (picking's own): a cell has several, and another item may come under the pointer in between. The row the pointer rests on is followed for
// the tooltip. While the count box is open no drag begins and nothing is selected.
K::SystemResult DragOnPage(K::MessageReader<P::PickingMessage> messages, UiNodes nodes, K::ResMut<InventoryGesture> gesture, K::ResMut<Opened> opened,
                           K::Res<I::ButtonInput<I::KeyCode>> keys, K::Res<InventoryPresentation> presentation, K::Res<WT::RealTime> real) {
    const std::vector<const P::PickingMessage*> read = messages.Read();
    InventoryGesture& g = gesture.Get();
    std::optional<InventoryRow> releasedOn;
    std::optional<InventoryList> releasedList;
    bool releasedOnPage = false;
    const auto click = [&](const K::EntityId item, const bool counts) {
        const std::optional<double>& within = presentation->presentation->inventory.doubleClickSeconds;
        const double now = RealSeconds(*real);
        const std::optional<InventoryGesture::Clicked> before = std::exchange(g.clicked, std::nullopt);
        // An item of the stash has no id.
        if (!counts || !within || item == 0) return;
        if (!before || before->item != item || now - before->at > *within) {
            g.clicked = InventoryGesture::Clicked{item, now};
        } else if (FindShut(g.shown, item) != nullptr) {
            OpenWindow(opened, g.shown, item);
        }
    };
    for (const P::PickingMessage* message : read) {
        std::visit(
            [&](const auto& event) {
                using Event = std::decay_t<decltype(event)>;
                if (event.pointer.kind != P::PointerId::Kind::Mouse) return;
                g.pointer = event.location.position;
                if constexpr (std::is_same_v<Event, P::DragStarted>) {
                    if (event.button != P::PointerButton::Primary || g.asking) return;
                    PagePlace place = PlaceOf(event.target, event.path, nodes, g.cells);
                    if (place.row && place.row->item && place.row->slot != 0) {
                        g.drag = InventoryGesture::Drag{std::move(*place.row), event.modifiers.Has(I::KeyModifier::Shift)};
                        g.refused.clear();
                        g.clicked.reset();
                    }
                } else if constexpr (std::is_same_v<Event, P::PointerClicked>) {
                    if (event.button != P::PointerButton::Primary || g.asking) return;
                    g.refused.clear();
                    PagePlace place = PlaceOf(event.target, event.path, nodes, g.cells);
                    const bool item = place.row && place.row->item;
                    click(item ? place.row->item->id : 0, !(keys->Pressed(I::KeyCode::ControlLeft) || keys->Pressed(I::KeyCode::ControlRight)));
                    if (item) g.page.selected = std::move(place.row);
                } else if constexpr (std::is_same_v<Event, P::PointerReleased>) {
                    if (event.button != P::PointerButton::Primary || !g.drag) return;
                    PagePlace place = PlaceOf(event.target, event.path, nodes, g.cells);
                    if (!releasedList) releasedList = place.list;
                    if (!releasedOn && place.row) releasedOn = std::move(place.row);
                    releasedOnPage = releasedOnPage || place.onPage;
                } else if constexpr (std::is_same_v<Event, P::DragEnded>) {
                    if (event.button != P::PointerButton::Primary || !g.drag) return;
                    if (!event.cancelled) g.released = InventoryGesture::Release{g.drag->from, releasedOn, releasedList, releasedOnPage, g.drag->split};
                    g.drag.reset();
                    releasedOn.reset();
                    releasedList.reset();
                    releasedOnPage = false;
                } else if constexpr (std::is_same_v<Event, P::PointerWentOver>) {
                    PagePlace place = PlaceOf(event.target, event.path, nodes, g.cells);
                    g.hoveredElement = event.target;
                    g.hovered = std::move(place.row);
                } else if constexpr (std::is_same_v<Event, P::PointerWentOut>) {
                    if (event.target == g.hoveredElement) {
                        g.hoveredElement = 0;
                        g.hovered.reset();
                    }
                }
            },
            message->event);
    }
    // The tooltip's wait follows the item under the pointer (none while dragging).
    const std::optional<present::TooltipSettings>& settings = presentation->presentation->inventory.tooltip;
    if (settings) {
        std::optional<present::TooltipHover> hover;
        if (g.hovered && g.pointer && !g.drag) {
            hover = present::TooltipHover{g.hovered->holder, g.hovered->slot, g.pointer->x, g.pointer->y};
        }
        g.tooltip = present::FollowHover(g.tooltip, hover, RealSeconds(*real), *settings);
    }
    return {};
}

// An item asked between the World and the stash (drop: its way), by StashDropOf: refused at once where the save says so.
void AskAcross(const StashDrop& drop, const ClientView& view, const present::UiLines& lines, OwnStash& own, InventoryGesture& g) {
    const InventoryItemSnapshot& item = *drop.from.item;
    const InventorySlotSnapshot* slot = FindSlot(g.shown, drop.from.holder, drop.from.slot);
    if (slot == nullptr || !slot->item || slot->item->waiting) return;
    g.refused.clear();
    g.result.clear();
    if (drop.kind == StashDropKind::PutAway) {
        g.refused = AskPutAway(own, view, lines, item.id);
    } else {
        const std::vector<StashRow> rows = RowsOf(own);
        const std::optional<std::size_t> place = drop.from.slot <= rows.size() ? rows[drop.from.slot - 1].place : std::nullopt;
        if (!place) return;
        g.refused = AskTakeOut(own, view, lines, *place, item.item, drop.stow ? drop.to.item->id : drop.to.holder, drop.stow ? 0 : drop.to.slot);
    }
    Note(item.item + " from " + SlotText(g.shown, drop.from) + (drop.kind == StashDropKind::PutAway ? " to the stash" : " out of the stash") + (g.refused.empty() ? " asked" : " refused"));
}

// What came of those, said: where the item went, what of a stack had no room, or why nothing moved.
void SayAnswers(const OwnStash& own, const PW::GameRules& rules, const present::UiLines& lines, InventoryGesture& g) {
    for (const StashAnswer& answer : own.answers) {
        const PW::ItemRequest& asked = answer.asked.request;
        const bool in = asked.op.kind == PW::ItemOpKind::TakeOut;
        if (asked.op.kind == PW::ItemOpKind::Give) continue;
        if (answer.result.refused || (asked.op.slot == 0 && answer.result.left != 0)) {
            (answer.result.refused ? g.refused : g.result) = ResultText(answer.result, lines);
            continue;
        }
        if (!in && answer.result.back.empty()) continue;  // a Match that says done and gives nothing back
        const PW::CarriedItem& item = in ? asked.brought.front() : answer.result.back.front();
        const std::string label = present::ItemLabel(lines, present::ItemName(rules.items, item.item), item.rounds, item.count - answer.result.left);
        if (!in) {
            g.result = present::Say(lines, present::UiLine::StashPutAway, {{"item", label}}).value_or(std::string());
            continue;
        }
        // Into a container: the authority chose where in it.
        const InventorySlotSnapshot* holder = asked.op.slot == 0 ? FindSlotOf(g.shown, asked.op.holder) : nullptr;
        const InventorySlotSnapshot* slot = FindSlot(g.shown, asked.op.holder, asked.op.slot);
        const std::string to = holder != nullptr ? holder->item->name : slot != nullptr ? present::SlotLabel(lines, slot->name).value_or(slot->name) : std::string();
        g.result = present::Say(lines, present::UiLine::StashMoved, {{"item", label}, {"slot", to}}).value_or(std::string());
    }
}

// Inventory: a drag released asks what DropOf says (a split: its count box first), but what another holder has onto one's
// own worn (WearDropOf): nothing is asked, and the page says what to do first. The count box open: the slider
// picks the count, 確定 asks the Split of it, 取消 closes the box. 装備 asks the item selected to the slot EquipOf gives (all
// taken: the page says so), 使う its Use (nothing while one is used), X its Drop (none with the box open; X not during a drag). ◀ and ▶ turn a list's page.
// The stash's page where the World has the items is the same, but for what goes between one's own and the stash (AskAcross;
// X: into the stash), and nothing is dropped off the page.
K::SystemResult AskItemOps(K::MessageReader<Ui::UiAction> actions, K::Res<ClientControls> controls, K::Res<PW::GameRules> rules,
                           K::Res<InterfaceLines> lines, K::Res<ClientView> view, Uses uses, K::ResMut<OwnStash> own, K::ResMut<InventoryGesture> gesture) {
    const bool withStash = gesture.Read().shown.stash;
    if (withStash && !own.Read().answers.empty()) SayAnswers(own.Read(), *rules, lines->lines, gesture.Get());
    if (gesture.Read().released) {
        InventoryGesture& g = gesture.Get();
        const InventoryGesture::Release released = *std::exchange(g.released, std::nullopt);
        const StashDrop across = withStash ? StashDropOf(*rules, released.from, released.to, released.list, kStashHolder) : StashDrop{};
        const InventoryDrop drop = DropOf(*rules, released.from, released.to, released.onPage || withStash, released.split);
        if (across.kind == StashDropKind::PutAway || across.kind == StashDropKind::TakeOut) {
            AskAcross(across, *view, lines->lines, own.Get(), g);
        } else if (released.from.holder == kStashHolder) {
            if (!released.to && released.list != InventoryList::Opened) Miss(g, released.from, lines->lines);
        } else if (WearDropOf(*rules, g.shown, released.from, released.to) == WearDrop::Taken) {
            const std::string& worn = FindSlot(g.shown, released.to->holder, released.to->slot)->item->name;
            g.refused = present::Say(lines->lines, present::UiLine::ItemWornFirst, {{"item", worn}}).value_or(std::string());
            Note(released.from.item->item + " from " + SlotText(g.shown, released.from) + ": one is worn already");
        } else if (drop.kind == InventoryDropKind::Send) {
            Ask(g, drop.op);
        } else if (drop.kind == InventoryDropKind::AskCount) {
            const SplitCount count = *SplitCountOf(released.from.item->count);
            g.asking = InventoryGesture::CountAsk{drop.op, count, count.initial};
        } else if (!released.to) {
            Miss(g, released.from, lines->lines);
        }
    }
    for (const Ui::UiAction* action : actions.Read()) {
        InventoryGesture& g = gesture.Get();
        TurnPage(g.page, action->action);
        if (!g.asking) {
            if (action->action == "pvp.use" && UseOffered(*rules, g.shown, g.page.selected, view->begun)) {
                const PW::ItemUse* use = uses.Get<PW::ItemUse>(view->ownPlayer);
                if (use == nullptr || !use->Using()) Ask(g, PW::ItemOp{.kind = PW::ItemOpKind::Use, .item = g.page.selected->item->id});
                continue;
            }
            const InventoryEquip equip = action->action == "pvp.equip" ? EquipOf(*rules, g.shown, g.page.selected) : InventoryEquip{};
            if (equip.to) {
                Ask(g, PW::ItemOp{.kind = PW::ItemOpKind::Move, .item = g.page.selected->item->id, .holder = equip.to->holder, .slot = equip.to->slot});
            } else if (equip.offered) {
                g.refused = present::Say(lines->lines, RefusalLine(PW::ItemRefusal::SlotTaken), {}).value_or(std::string());
            }
            continue;
        }
        if (action->action == "pvp.split_count") {
            if (const double* fraction = std::get_if<double>(&action->payload)) g.asking->chosen = CountAt(g.asking->count, *fraction);
        } else if (action->action == "pvp.split_ok") {
            PW::ItemOp op = g.asking->op;
            op.count = g.asking->chosen;
            Ask(g, op);
            g.asking.reset();
        } else if (action->action == "pvp.split_cancel") {
            g.asking.reset();
        }
    }
    if (const InventoryGesture& now = gesture.Read(); controls->discardPressed && !now.asking && !now.drag && now.page.selected) {
        if (!withStash) {
            Ask(gesture.Get(), PW::ItemOp{.kind = PW::ItemOpKind::Drop, .item = now.page.selected->item->id});
        } else if (now.page.selected->holder != kStashHolder) {
            AskAcross({StashDropKind::PutAway, *now.page.selected, {}}, *view, lines->lines, own.Get(), gesture.Get());
        }
    }
    return {};
}

// Inventory: Tab or Esc closes it (the game takes the pointer as the box goes: EnterPlaying), and so does what was opened
// gone (taken by another, out of reach), once the Match has taken the E that opened it; Esc with the count box open
// closes the box only, during a drag ends the drag only (nothing asked), and with a pack's window open closes the window only.
// The own player hurt closes it too, whatever it shows (the user's 2026-12-25), its death with it: the page opens only
// while the player is alive (OpenInventory), so a death under it is always seen (OwnHurt). Asked first: it is said for
// one frame, so an Esc of that frame that only closed the count box would leave the page open.
// Before the frame's picking events: the keys are about the gestures as the frame found them (picking may end the drag
// in the same frame).
K::SystemResult CloseInventory(K::Res<ClientControls> controls, K::Res<ClientView> view, K::Res<ShownInventory> shown, K::Res<OwnHurt> hurt,
                               K::ResMut<GamePageRequest> page, K::ResMut<InventoryGesture> gesture, K::ResMut<Opened> opened) {
    const bool gone = shown->gone && SearchAnswered(*controls, *view);
    if (hurt->now) {
        page->Request(GamePage::Playing);
    } else if (controls->escapePressed && gesture.Read().asking) {
        gesture->asking.reset();
    } else if (controls->escapePressed && gesture.Read().drag) {
        gesture->drag.reset();
    } else if (controls->escapePressed && CloseWindow(opened, gesture.Read().shown)) {
        return {};
    } else if (controls->tabPressed || controls->escapePressed || gone) {
        page->Request(GamePage::Playing);
    }
    return {};
}

// Inventory (withStash: the stash's page where the World has the items): each frame the page follows the picture and the
// gestures.
template <bool withStash>
K::SystemResult ShowInventory(K::Res<ShownInventory> shown, K::ResMut<Opened> opened, K::Res<InterfaceLines> lines, K::Res<ClientView> view,
                              K::Res<PW::GameRules> rules, K::Res<OwnStash> own, K::ResMut<InventoryGesture> gesture, LaidOut laidOut,
                              K::Res<InventoryPresentation> presentation, K::Res<WT::RealTime> real, Uses uses, PageRoots roots) {
    InventoryGesture& g = gesture.Get();
    ForgetGone(opened, shown->inventory, shown->inventory.searching.holder);
    const bool laid = LayOut(g, withStash ? OnStashPage(*rules, *shown, *own, opened.Read()) : OnPage(*shown, opened.Read()), lines->lines, *presentation->presentation);
    Ui::UiBindings bindings = WithGestures(withStash ? StashPageBindings(g, g.result, *lines, *view, *rules) : InventoryPageBindings(g, *lines, *view, *rules, uses), *lines, *rules, g, roots.Get<Ui::UiRootState>(kOverlay), laidOut,
                                           *presentation->presentation, RealSeconds(*real));
    if (laid) SetCells(bindings, g.cells);
    Follow(roots, bindings);
    return {};
}

// The page shows the save as just read. What it shows is what is worn, whatever changed the file since it was last read (a
// result: it does not read).
void ShowRead(ShownStash& shown, WornSave& worn, ShownStash read) {
    shown = std::move(read);
    if (shown.result.empty()) WearWritten(worn, shown.save.body.items);
}

// GamePage.Enter.Stash, and (withStash false) GamePage.Enter.Inventory where the player wears the save's items: the save
// read, no result yet (or why it does not read); no gesture under way. The stash's page shows nothing opened before it.
template <bool withStash>
K::SystemResult EnterSavePage(K::Res<GameOrigin> origin, K::Res<InterfaceLines> lines, K::Res<ClientView> view,
                             K::Res<PW::GameRules> rules, K::ResMut<ShownStash> stash, K::ResMut<InventoryGesture> gesture, K::ResMut<WornSave> worn,
                             K::ResMut<Opened> opened, LaidOut laidOut, K::Res<InventoryPresentation> presentation, K::Res<WT::RealTime> real,
                             OverlayRoots roots) {
    if (withStash && !opened.Read().things.empty()) opened->things.clear();
    ShowRead(stash.Get(), worn.Get(), ReadStash(*rules, lines->lines, origin->savePath, withStash));
    InventoryGesture& g = gesture.Get();
    g = Afresh(g);
    LayOut(g, stash->inventory, lines->lines, *presentation->presentation);
    Ui::UiBindings bindings = WithGestures(StashPageBindings(g, stash->result, *lines, *view, *rules), *lines, *rules, g, nullptr, laidOut,
                                           *presentation->presentation, RealSeconds(*real));
    SetCells(bindings, g.cells);
    PutOverlay(roots, presentation->document, "inventory", std::move(bindings));
    return {};
}

// What a refused move of item says: a slot's refusal as the item ops' (refusal.item lines), the save's own its refusal.stash line.
std::string StashRefusalText(const StashRefusal& refusal, const std::string& item, const present::UiLines& lines) {
    using present::UiLine;
    const auto say = [&](const UiLine line, const std::initializer_list<present::Filled> values) {
        return present::Say(lines, line, values).value_or(std::string());
    };
    const auto said = [&](const PW::ItemRefusal like) { return say(RefusalLine(like), {}); };
    switch (refusal.code) {
    case StashRefusalCode::NoEntry: return say(UiLine::StashNoEntry, {});
    case StashRefusalCode::UnknownItem: return say(UiLine::StashUnknownItem, {{"item", item}});
    case StashRefusalCode::BadState: return say(UiLine::StashBadState, {{"item", item}, {"reason", refusal.detail}});
    case StashRefusalCode::NoSlot: return say(UiLine::StashNoSlot, {});
    case StashRefusalCode::NoRoom: return say(UiLine::StashNoRoom, {});
    case StashRefusalCode::NoSuchSlot: return said(PW::ItemRefusal::NoSuchSlot);
    case StashRefusalCode::WrongKind: return said(PW::ItemRefusal::WrongKind);
    case StashRefusalCode::Cycle: return said(PW::ItemRefusal::Cycle);
    case StashRefusalCode::TooDeep: return said(PW::ItemRefusal::TooDeep);
    case StashRefusalCode::SlotTaken: return said(PW::ItemRefusal::SlotTaken);
    case StashRefusalCode::NotEmpty: return said(PW::ItemRefusal::NotEmpty);
    case StashRefusalCode::Unsettled: return say(UiLine::StashUnsettled, {});
    }
    return {};
}

// What a move says: where the item went (put away: the stash; else its slot, by its label; it was there: nothing), what
// of a stack a container had no room for (stow), or why nothing moved.
std::string StashMoveText(const StashMove& moved, const StashDrop& drop, const PW::GameRules& rules, const present::UiLines& lines) {
    if (moved.refused) return StashRefusalText(*moved.refused, moved.item.item, lines);
    const std::string item = present::ItemLabel(lines, present::ItemName(rules.items, moved.item.item), moved.item.rounds, moved.item.count);
    if (drop.kind == StashDropKind::PutAway) return present::Say(lines, present::UiLine::StashPutAway, {{"item", item}}).value_or(std::string());
    if (drop.stow && moved.left != 0) return present::Say(lines, present::UiLine::ItemLeft, {{"count", std::to_string(moved.left)}}).value_or(std::string());
    // It was there already (also when the save was written elsewhere since it was shown).
    if (moved.slots.empty()) return {};
    // Dragged or equipped to one slot; into a container, the first it went to.
    const std::string& slot = moved.slots.front();
    const std::string label = present::SlotLabel(lines, slot).value_or(slot);
    return present::Say(lines, present::UiLine::StashMoved, {{"item", item}, {"slot", label}}).value_or(std::string());
}

// What a page of the save asks done to it (one read and, when it moved, one write); the page then shows the save the move
// left and what it says, and where the player wears the save's items it wears those now. A pack whose window is open keeps
// it where it is then (the items' ids are their places in the list: Followed). Where the player wears none of them (a stage
// that takes nothing) nothing moves.
void MoveShown(const StashDrop& drop, const GameOrigin& origin, const PW::GameRules& rules, const present::UiLines& lines, ShownStash& shown,
               InventoryGesture& g, K::ResMut<Opened>& opened, WornSave& worn) {
    g.refused.clear();
    // The page's slots are the window's too, which the shown list itself does not have.
    const InventorySnapshot page = WithWindow(shown.inventory, opened.Read());
    const std::string what = drop.from.item->item + " from " + SlotText(page, drop.from) + " to " +
                             (drop.kind == StashDropKind::PutAway ? "the stash" : (drop.stow ? "into " : "") + SlotText(page, drop.to));
    if (!origin.wearsCarried) {
        g.refused = present::Say(lines, present::UiLine::StashCarriedStage, {}).value_or(std::string());
        Note(what + " refused: " + std::string(present::LineId(present::UiLine::StashCarriedStage)));
        return;
    }
    const std::string& path = origin.savePath;
    // A carried item's indices in the list (the character: none; an id the page does not show: not known).
    const auto pathOf = [&](const K::EntityId id) -> std::optional<std::span<const std::size_t>> {
        if (id == CarriedPlacer::kRoot) return std::span<const std::size_t>{};
        if (id == 0 || id > shown.paths.size()) return std::nullopt;
        return std::span<const std::size_t>(shown.paths[id - 1]);
    };
    // The name of a carried holder's slot.
    const auto slotOf = [&](const InventoryRow& row) -> std::string {
        const InventorySlotSnapshot* slot = FindSlot(page, row.holder, row.slot);
        return slot != nullptr ? slot->name : std::string();
    };
    const std::optional<std::span<const std::size_t>> item = drop.kind == StashDropKind::TakeOut ? std::span<const std::size_t>{} : pathOf(drop.from.item->id);
    const std::optional<std::span<const std::size_t>> holder = drop.kind == StashDropKind::PutAway ? std::span<const std::size_t>{} : pathOf(drop.stow ? drop.to.item->id : drop.to.holder);
    if (!item || !holder) return;
    const std::string named = drop.stow ? std::string() : slotOf(drop.to);
    const std::optional<std::string_view> slot = drop.stow ? std::nullopt : std::optional<std::string_view>(named);
    auto moved = [&]() -> Base::Result<StashMove, SaveFailure> {
        if (drop.kind == StashDropKind::PutAway) return PutAwayInSave(path, rules, *item, drop.from.item->item);
        if (drop.kind == StashDropKind::TakeOut) return TakeOutToSave(path, rules, drop.from.slot - 1, *holder, slot, drop.from.item->item);
        return MoveCarriedInSave(path, rules, *item, *holder, slot, drop.from.item->item);
    }();
    // The items' ids are their places in the list: in another list (moved, or changed behind the page) the one selected or
    // clicked may name another item.
    if (!moved || moved->save != shown.save) {
        g.page.selected.reset();
        g.clicked.reset();
    }
    const CarriedPlacer was(rules, shown.save.body.items);
    std::optional<SlotPath> from;
    std::optional<SlotPath> to;
    if (moved && !moved->refused) {
        if (drop.kind != StashDropKind::TakeOut) from = SlotPathOf(was.Tree(), drop.from.item->id);
        if (drop.kind != StashDropKind::PutAway && !drop.stow) {
            to = SlotPathOf(was.Tree(), drop.to.holder);
            to->push_back(drop.to.slot);
        }
    }
    if (moved) {
        WearWritten(worn, moved->save.body.items);  // refused too: the save as it is now, which may have changed behind the page
        std::string said = StashMoveText(*moved, drop, rules, lines);
        if (moved->refused) g.refused = std::exchange(said, {});
        shown = StashOf(rules, std::move(moved->save), std::move(said), shown.inventory.stash);
        Note(what + (moved->refused ? std::string(" refused: ") + ToString(moved->refused->code) : " done"));
    } else {
        // Not read or not written: the lists as the file is now.
        LogSaveFailure("a stash move", moved.error());
        ShowRead(shown, worn, ReadStash(rules, lines, path, shown.inventory.stash));
        g.refused = SaveText(lines, moved.error());
        Note(what + " refused: the save");
    }
    if (page.window == 0) return;
    const K::EntityId now = Followed(was.Tree(), CarriedPlacer(rules, shown.save.body.items).Tree(), page.window, from, to);
    if (now == page.window) return;
    std::erase(opened->things, page.window);
    if (now != 0) opened->things.push_back(now);
}

// A page of the save (the stash; the inventory where the player wears the save's items): a drag released does what
// StashDropOf says; one released on no slot, or off the page (there is no ground here to drop on), moves nothing and is
// said: off the page, that nothing is dropped here where the rules say so. A stashed item let go over the stash stays,
// unsaid. X puts the carried item selected into the stash. 装備 (the stash page offers none) moves the item selected to
// the slot EquipOf gives (all taken: the page says so). ◀ and ▶ turn a list's page.
K::SystemResult MoveInSavePage(K::MessageReader<Ui::UiAction> actions, K::Res<ClientControls> controls, K::Res<GameOrigin> origin, K::Res<PW::GameRules> rules,
                               K::Res<ClientView> view, K::Res<InterfaceLines> lines, K::ResMut<ShownStash> stash, K::ResMut<InventoryGesture> gesture,
                               K::ResMut<Opened> opened, K::ResMut<WornSave> worn) {
    StashDrop drop;
    if (gesture.Read().released) {
        InventoryGesture& g = gesture.Get();
        const InventoryGesture::Release released = *std::exchange(g.released, std::nullopt);
        drop = StashDropOf(*rules, released.from, released.to, released.list, kStashHolder);
        const bool back = released.from.holder == kStashHolder && released.list == InventoryList::Opened;
        if (drop.kind == StashDropKind::Nothing && !released.to && !back) {
            Miss(g, released.from, lines->lines, released.onPage ? std::nullopt : DropRefusal(*rules, *view, *released.from.item));
        }
    }
    for (const Ui::UiAction* action : actions.Read()) {
        InventoryGesture& g = gesture.Get();
        TurnPage(g.page, action->action);
        if (action->action != "pvp.equip" || drop.kind != StashDropKind::Nothing) continue;
        const InventoryEquip equip = EquipOf(*rules, g.shown, g.page.selected);
        if (equip.to) {
            drop = StashDrop{StashDropKind::Move, *g.page.selected, *equip.to};
        } else if (equip.offered) {
            g.refused = present::Say(lines->lines, RefusalLine(PW::ItemRefusal::SlotTaken), {}).value_or(std::string());
        }
    }
    if (const InventoryGesture& now = gesture.Read(); controls->discardPressed && drop.kind == StashDropKind::Nothing && !now.drag && now.page.selected &&
                                                      now.page.selected->holder != kStashHolder) {
        drop = StashDrop{StashDropKind::PutAway, *now.page.selected, {}};
    }
    if (drop.kind != StashDropKind::Nothing) MoveShown(drop, *origin, *rules, lines->lines, stash.Get(), gesture.Get(), opened, worn.Get());
    return {};
}

// Stash: Tab or Esc goes back to the game (which takes the pointer as the box goes: EnterPlaying); during a drag Esc
// ends the drag only, with the count box open closes the box only, and with a pack's window open the window only. The own
// player hurt closes it, as the inventory. Before the frame's picking events, as CloseInventory.
K::SystemResult CloseStash(K::Res<ClientControls> controls, K::Res<OwnHurt> hurt, K::ResMut<GamePageRequest> page, K::ResMut<InventoryGesture> gesture, K::ResMut<Opened> opened) {
    if (hurt->now) {
        page->Request(GamePage::Playing);
    } else if (controls->escapePressed && gesture.Read().asking) {
        gesture->asking.reset();
    } else if (controls->escapePressed && gesture.Read().drag) {
        gesture->drag.reset();
    } else if (controls->escapePressed && CloseWindow(opened, gesture.Read().shown)) {
        return {};
    } else if (controls->tabPressed || controls->escapePressed) {
        page->Request(GamePage::Playing);
    }
    return {};
}

// GamePage.Exit.Stash, whatever closed it.
K::SystemResult WriteAsStashCloses(K::ResMut<OwnStash> own) {
    AskOwnSave(own.Get());
    return {};
}

// A page of the save: each frame it follows the save it shows and the gestures.
K::SystemResult ShowSavePage(K::Res<ShownStash> stash, K::Res<ShownInventory> world, K::ResMut<Opened> opened, K::Res<InterfaceLines> lines, K::Res<ClientView> view, K::Res<PW::GameRules> rules,
                          K::ResMut<InventoryGesture> gesture, LaidOut laidOut, K::Res<InventoryPresentation> presentation, K::Res<WT::RealTime> real,
                          PageRoots roots) {
    InventoryGesture& g = gesture.Get();
    ForgetGone(opened, stash->inventory, world->inventory.searching.holder);
    const bool laid = LayOut(g, WithWindow(stash->inventory, opened.Read()), lines->lines, *presentation->presentation);
    Ui::UiBindings bindings = WithGestures(StashPageBindings(g, stash->result, *lines, *view, *rules), *lines, *rules, g,
                                           roots.Get<Ui::UiRootState>(kOverlay), laidOut, *presentation->presentation, RealSeconds(*real));
    if (laid) SetCells(bindings, g.cells);
    Follow(roots, bindings);
    return {};
}

bool ShowsSave(K::Res<GameOrigin> origin) { return origin->wearsCarried; }
bool ShowsWorld(K::Res<GameOrigin> origin) { return !origin->wearsCarried; }
bool StashOfWorld(K::Res<GameOrigin> origin) { return origin->takesCarried; }
bool StashOfSave(K::Res<GameOrigin> origin) { return !origin->takesCarried; }

} // namespace

void RegisterInventoryTypes(O::WorldSetup& setup) {
    setup.Registrar().Resource<ShownInventory>({.name = "object_fps_pvp.ShownInventory"});
    setup.Registrar().Resource<Opened>({.name = "object_fps_pvp.Opened"});
}

void BuildInventoryScreen(O::WorldSetup& setup, std::shared_ptr<const PresentationContent> presentation) {
    K::Registrar& r = setup.Registrar();
    r.Resource<InventoryGesture>({.name = "object_fps_pvp.InventoryGesture"});
    r.Resource<InventoryPresentation>({.name = "object_fps_pvp.InventoryPresentation"});
    r.Resource<ShownStash>({.name = "object_fps_pvp.ShownStash"});
    r.AddSystem<&ForgetOpened>(InUpdate(std::string(ForgetOpenedSystem::kName)));
    r.AddSystem<&OpenInventory>(InUpdate("object_fps_pvp.OpenInventory", {ForgetOpenedSystem{}, UseFocusSystem{}}, {SM::InState<GamePage, GamePage::Playing>(), DepartureStaying()}));
    r.AddSystem<&LeaveOpened>(OnState("object_fps_pvp.LeaveOpened", SM::ExitScheduleName(GamePage::Inventory)));
    // Where the player wears the save's items the inventory page is one of the save, as the stash's: what the World has is
    // a copy, which only a change of the save changes.
    const auto entering = [](std::string name, const GamePage page, std::vector<K::ConditionRef> conditions) {
        K::SystemOptions options = OnState(std::move(name), SM::EnterScheduleName(page));
        options.mounts.front().conditions = std::move(conditions);
        return options;
    };
    const K::ConditionRef inventory = SM::InState<GamePage, GamePage::Inventory>();
    const K::ConditionRef stash = SM::InState<GamePage, GamePage::Stash>();
    const K::ConditionRef fromWorld = K::Condition<&ShowsWorld>("object_fps_pvp.InventoryOfWorld");
    const K::ConditionRef fromSave = K::Condition<&ShowsSave>("object_fps_pvp.InventoryOfSave");
    const K::ConditionRef stashOfWorld = K::Condition<&StashOfWorld>("object_fps_pvp.StashOfWorld");
    const K::ConditionRef stashOfSave = K::Condition<&StashOfSave>("object_fps_pvp.StashOfSave");
    r.AddSystem<&EnterInventory<false>>(entering("object_fps_pvp.EnterInventory", GamePage::Inventory, {fromWorld}));
    r.AddSystem<&EnterSavePage<false>>(entering("object_fps_pvp.EnterWornInventory", GamePage::Inventory, {fromSave}));
    r.AddSystem<&TakeOverlay>(OnState("object_fps_pvp.ExitInventory", SM::ExitScheduleName(GamePage::Inventory)));
    r.AddSystem<&CloseInventory>(InUpdate(std::string(CloseInventorySystem::kName), {}, {inventory}));
    r.AddSystem<&DragOnPage>(InUpdate(std::string(DragInventorySystem::kName), {CloseInventorySystem{}}, {inventory}));
    r.AddSystem<&AskItemOps>(InUpdate(std::string(AskItemOpsSystem::kName), {DragInventorySystem{}}, {inventory, fromWorld}));
    r.AddSystem<&ShowInventory<false>>(InUpdate("object_fps_pvp.ShowInventory", {DragInventorySystem{}, AskItemOpsSystem{}}, {inventory, fromWorld}));
    r.AddSystem<&MoveInSavePage>(InUpdate(std::string(MoveInWornSystem::kName), {DragInventorySystem{}}, {inventory, fromSave}));
    r.AddSystem<&ShowSavePage>(InUpdate("object_fps_pvp.ShowWornInventory", {DragInventorySystem{}, MoveInWornSystem{}}, {inventory, fromSave}));
    r.AddSystem<&EnterSavePage<true>>(entering("object_fps_pvp.EnterStash", GamePage::Stash, {stashOfSave}));
    r.AddSystem<&EnterInventory<true>>(entering("object_fps_pvp.EnterStashOfWorld", GamePage::Stash, {stashOfWorld}));
    r.AddSystem<&WriteAsStashCloses>(OnState("object_fps_pvp.WriteAsStashCloses", SM::ExitScheduleName(GamePage::Stash)));
    r.AddSystem<&TakeOverlay>(OnState("object_fps_pvp.ExitStash", SM::ExitScheduleName(GamePage::Stash)));
    r.AddSystem<&CloseStash>(InUpdate(std::string(CloseStashSystem::kName), {}, {stash}));
    r.AddSystem<&DragOnPage>(InUpdate(std::string(DragStashSystem::kName), {CloseStashSystem{}}, {stash}));
    r.AddSystem<&MoveInSavePage>(InUpdate(std::string(MoveInStashSystem::kName), {DragStashSystem{}}, {stash, stashOfSave}));
    r.AddSystem<&ShowSavePage>(InUpdate("object_fps_pvp.ShowStash", {DragStashSystem{}, MoveInStashSystem{}}, {stash, stashOfSave}));
    r.AddSystem<&AskItemOps>(InUpdate(std::string(AskStashOpsSystem::kName), {DragStashSystem{}}, {stash, stashOfWorld}));
    r.AddSystem<&ShowInventory<true>>(InUpdate("object_fps_pvp.ShowStashOfWorld", {DragStashSystem{}, AskStashOpsSystem{}}, {stash, stashOfWorld}));
    setup.Prepare([presentation = std::move(presentation)](K::World& world) -> Base::Result<void, O::OrchestrationError> {
        world.SetResource(InventoryGesture{});
        world.SetResource(InventoryPresentation{
            presentation, world.ResourceMut<GYO::Engine::WorldAsset::AssetRequests>()->Load<Ui::UiAsset>(GYO::Engine::Asset::AssetId("object_fps_pvp.ui.inventory_page"))});
        world.SetResource(ShownStash{});
        return {};
    });
}

std::vector<world::ItemOp> TakeInventoryOps(K::World& world) {
    if (!world.Types().ResourceIdOf<InventoryGesture>()) return {};
    InventoryGesture* gesture = world.ResourceMut<InventoryGesture>();
    if (gesture == nullptr || gesture->ops.empty()) return {};
    return std::exchange(gesture->ops, {});
}

} // namespace object_fps_pvp::client
