#include "client/InventoryScreen.hpp"

#include "client/ControlsState.hpp"
#include "client/DepartureView.hpp"
#include "client/GameOrigin.hpp"
#include "client/ItemRequestsSent.hpp"
#include "client/Overlay.hpp"
#include "client/Pages.hpp"
#include "client/SystemMounts.hpp"
#include "object_fps_pvp/client/CarriedPlacer.hpp"
#include "object_fps_pvp/client/Save.hpp"
#include "object_fps_pvp/client/Stash.hpp"
#include "object_fps_pvp/sim/CombatRules.hpp"
#include "object_fps_pvp/world/ItemTree.hpp"
#include "object_fps_pvp/world/PvpWorld.hpp"
#include "object_fps_pvp/world/Search.hpp"

#include "object_fps_pvp/present/InventoryTooltip.hpp"

#include "engine/picking/Events.hpp"
#include "engine/state_machine/Names.hpp"
#include "engine/ui/UiNode.hpp"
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
namespace M = GYO::Engine::Math;
namespace P = GYO::Engine::Picking;
namespace SM = GYO::Engine::StateMachine;
namespace Ui = GYO::Engine::Ui;
namespace WT = GYO::Engine::WorldTime;

namespace {

// T's value in the World, or null (also when the World does not register T).
template <class T>
const T* FindResource(const K::World& world) {
    return world.Types().ResourceIdOf<T>() ? world.Resource<T>() : nullptr;
}
template <class T>
const T* FindComponent(const K::World& world, const K::EntityId id) {
    return world.Types().ComponentIdOf<T>() ? world.Get<T>(id) : nullptr;
}

// The regions a holder's tree shows: the holder's own slots (item: the holder as an item; none for a player), then each
// container in it, in the tree's order, whose item shows (shows: whether an item of the tree is shown to the own player;
// an item not shown leaves its slot free and its container out).
template <class Shows, class ItemOf>
std::vector<InventoryRegionSnapshot> RegionsOf(const PW::ItemTree& tree, std::optional<InventoryItemSnapshot> holder, const Shows& shows,
                                               const ItemOf& itemOf) {
    std::vector<InventoryRegionSnapshot> regions;
    const auto region = [&](const K::EntityId id, std::optional<InventoryItemSnapshot> item) {
        InventoryRegionSnapshot made{id, std::move(item), {}};
        const std::span<const sim::EquipmentSlot> slots = tree.SlotsOf(id);
        for (std::uint32_t slot = 1; slot <= slots.size(); ++slot) {
            InventorySlotSnapshot shown{id, slot, slots[slot - 1].name, std::nullopt};
            if (const PW::HeldEntry* entry = tree.In(id, slot); entry != nullptr && shows(*entry)) shown.item = itemOf(*entry);
            made.slots.push_back(std::move(shown));
        }
        regions.push_back(std::move(made));
    };
    region(tree.Root(), std::move(holder));
    std::set<K::EntityId> hidden;
    for (const PW::HeldEntry& entry : tree.Entries()) {
        // Pre-order: a container comes before what is inside it.
        if (hidden.contains(entry.in) || !shows(entry)) {
            hidden.insert(entry.id);
            continue;
        }
        if (!tree.SlotsOf(entry.id).empty()) region(entry.id, itemOf(entry));
    }
    return regions;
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
        for (const PW::ItemRequest& request : requests->pending) waiting.insert(request.op.item);
        if (!requests->recent.empty()) inventory.last = requests->recent.back();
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
    std::vector<InventoryRegionSnapshot> regions = RegionsOf(tree, std::nullopt, all, itemOf);
    inventory.own = std::move(regions.front());
    inventory.worn.assign(std::make_move_iterator(regions.begin() + 1), std::make_move_iterator(regions.end()));
    const auto* searching = FindComponent<PW::Searching>(world, own);
    if (searching == nullptr) return inventory;
    inventory.searching = *searching;
    if (searching->holder == 0) return inventory;
    // The holder searched: a corpse (its slots its character's: CorpseSlots; no item, so no head) or a container on the
    // ground (its head the container).
    std::optional<PW::ItemTree> searched;
    std::optional<InventoryItemSnapshot> head;
    if (const auto* corpse = FindComponent<PW::Corpse>(world, searching->holder)) {
        searched.emplace(PW::ItemTree::OfCorpse(*rules, world, world, world, searching->holder, *corpse));
    } else if (const auto* holder = FindComponent<PW::Item>(world, searching->holder); holder != nullptr && holder->definition < rules->items.size()) {
        searched.emplace(PW::ItemTree::OfGround(*rules, world, world, world, searching->holder, holder->definition));
        head = itemOf(PW::HeldEntry{searching->holder, 0, *holder, std::nullopt, 0});
    } else {
        return inventory;
    }
    const auto* revealed = FindComponent<PW::Revealed>(world, own);
    const auto shown = [&](const PW::HeldEntry& entry) { return revealed == nullptr || revealed->Has(searching->holder, entry.id); };
    inventory.searched = RegionsOf(*searched, std::move(head), shown, itemOf);
    return inventory;
}

namespace {

// The pages' gestures (inventory-i4-ui declaration 4.3, 4.5). rows: each list's rows as the page last wrote them (what
// is laid out, so what the picking hits: a list item's index is its row there). drag: the item dragged, from its row,
// and whether Shift was held as it began. released: a drag released, not yet taken by the page (where: the row it was
// released on, the list, whether on the page at all). pointer: where the pointer is (the window's logical pixels;
// none: not known yet). asking: a split's count box open, the Split it asks and the count chosen. hovered: the row
// the pointer rests on and the element under it. tooltip: its wait. ops: those asked, not yet taken by the exchange.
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
    std::array<std::vector<InventoryRow>, 3> rows;
    std::optional<Drag> drag;
    std::optional<Release> released;
    std::optional<M::Vec2> pointer;
    std::optional<CountAsk> asking;
    std::optional<InventoryRow> hovered;
    K::EntityId hoveredElement = 0;
    present::TooltipWait tooltip;
    std::vector<PW::ItemOp> ops;
};

// The presentation (the tooltip's settings, the items' looks), held for the screen.
struct InventoryPresentation final {
    static constexpr bool kInSummary = false;
    std::shared_ptr<const PresentationContent> presentation;
};

// The stash page's save as the page shows it: the save; its inventory (own and worn: the carried tree, each carried
// item's id its CarriedPlacer id; searched: the stash, one region of kStashHolder); the indices that reach each carried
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
struct DragStashSystem final {
    static constexpr std::string_view kName = "object_fps_pvp.DragStash";
};
struct MoveInStashSystem final {
    static constexpr std::string_view kName = "object_fps_pvp.MoveInStash";
};

using UiNodes = K::Query<K::Read<Ui::UiNode>>;
using LaidOut = K::Query<K::Read<Ui::UiComputedNode>>;
using PageRoots = K::Query<K::Write<Ui::UiBindings>, K::Read<Ui::UiRootState>>;

// The carried item at path in a save's carried list.
const PW::CarriedItem& CarriedAt(const std::vector<PW::CarriedItem>& carried, const std::span<const std::size_t> path) {
    const PW::CarriedItem* item = &carried[path.front()];
    for (std::size_t i = 1; i < path.size(); ++i) item = &item->contents[path[i]];
    return *item;
}

// The stash page's view of a save, with what its last move says.
ShownStash StashOf(const PW::GameRules& rules, PlayerSave save, std::string result) {
    ShownStash shown;
    const CarriedPlacer placer(rules, save.carried);
    const auto itemOf = [&](const std::string& id, const std::uint32_t rounds, const std::uint32_t count) {
        InventoryItemSnapshot item;
        item.item = id;
        item.name = present::ItemName(rules.items, id);
        const std::optional<std::uint32_t> definition = PW::FindItem(rules, id);
        if (definition && rules.items[*definition].stack) item.count = count;
        item.rounds = rounds;
        return item;
    };
    const auto carriedOf = [&](const PW::HeldEntry& entry) {
        const PW::CarriedItem& carried = CarriedAt(save.carried, placer.PathOf(entry.id));
        InventoryItemSnapshot item = itemOf(carried.item, carried.rounds, carried.count);
        item.id = entry.id;
        return item;
    };
    const auto all = [](const PW::HeldEntry&) { return true; };
    std::vector<InventoryRegionSnapshot> regions = RegionsOf(placer.Tree(), std::nullopt, all, carriedOf);
    shown.inventory.own = std::move(regions.front());
    shown.inventory.worn.assign(std::make_move_iterator(regions.begin() + 1), std::make_move_iterator(regions.end()));
    InventoryRegionSnapshot stash{kStashHolder, std::nullopt, {}};
    for (std::size_t i = 0; i < save.stash.size(); ++i) {
        const StashedItem& stashed = save.stash[i];
        stash.slots.push_back({kStashHolder, static_cast<std::uint32_t>(i + 1), {}, itemOf(stashed.item, stashed.rounds, stashed.count)});
    }
    shown.inventory.searched.push_back(std::move(stash));
    for (std::size_t id = 1; id <= placer.Tree().Entries().size(); ++id) {
        const std::span<const std::size_t> path = placer.PathOf(static_cast<K::EntityId>(id));
        shown.paths.emplace_back(path.begin(), path.end());
    }
    shown.save = std::move(save);
    shown.result = std::move(result);
    return shown;
}

// The save read into the page; one that does not read: empty lists, and what it says.
ShownStash ReadStash(const PW::GameRules& rules, const std::string& path) {
    auto save = ReadSave(path);
    if (!save) return StashOf(rules, PlayerSave{}, SaveText(save.error()));
    return StashOf(rules, std::move(*save), {});
}

// Whether the own player is there and alive (the Frame World's copy of it).
bool OwnAlive(const ClientView& view, const K::Query<K::Read<PW::PlayerCombat>>& combats) {
    const PW::PlayerCombat* combat = view.ownPlayer != 0 ? combats.Get<PW::PlayerCombat>(view.ownPlayer) : nullptr;
    return combat != nullptr && combat->life == sim::LifeState::Alive;
}

// Where on the page an element is: the row of one of its lists it is in (none: no row; rows: as last written), the
// list it is in (a row or between them; none: in none), and whether it is on the page at all (one of the overlay's
// elements: a list, the panel, a title). From the element up along ChildOf to the first list.
struct PagePlace final {
    std::optional<InventoryRow> row;
    std::optional<InventoryList> list;
    bool onPage = false;
};
PagePlace PlaceOf(const K::EntityId element, const std::span<const K::EntityId> path, const UiNodes& nodes,
                  const std::array<std::vector<InventoryRow>, 3>& rows) {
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
            const std::vector<InventoryRow>& shown = rows[static_cast<std::size_t>(*place.list)];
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

// Each list's rows of an inventory as its page writes them (ColumnOf), by InventoryList.
std::array<std::vector<InventoryRow>, 3> RowsOf(const InventorySnapshot& inventory, const present::UiLines& lines) {
    std::array<std::vector<InventoryRow>, 3> rows;
    for (const InventoryList list : {InventoryList::Own, InventoryList::Worn, InventoryList::Search}) {
        rows[static_cast<std::size_t>(list)] = ColumnOf(RegionsIn(inventory, list), lines).rows;
    }
    return rows;
}

// The item in the slot a row is of, as the rows have it now (none: gone, or the slot free).
const InventoryItemSnapshot* ItemNow(const std::array<std::vector<InventoryRow>, 3>& rows, const InventoryRow& of) {
    for (const std::vector<InventoryRow>& list : rows) {
        for (const InventoryRow& row : list) {
            if (row.holder == of.holder && row.slot == of.slot) return row.item ? &*row.item : nullptr;
        }
    }
    return nullptr;
}

// The gestures' bindings added to a page's: inv_dragging, inv_drag_x, inv_drag_y and inv_drag_label (the dragged item
// following the pointer), inv_split_open, inv_split_fraction and inv_split_count (the count box), inv_tip_shown,
// inv_tip_x, inv_tip_y and inv_tip_text (the tooltip: its label, and its description on the next line; placed by the
// size it was laid out at).
Ui::UiBindings WithGestures(Ui::UiBindings bindings, const InterfaceLines& lines, const PW::GameRules& rules, const InventoryGesture& gesture,
                            const Ui::UiRootState* state, const LaidOut& laidOut, const PresentationContent& presentation, const double now) {
    const Ui::UiDocument* document = state != nullptr ? state->spawnedDocument.get() : nullptr;
    std::optional<M::Vec2> at;
    if (document != nullptr && gesture.pointer) at = CanvasPoint(*state, document->designCanvas.size, *gesture.pointer);
    const auto label = [&](const InventoryItemSnapshot& item) {
        return present::ItemLabel(lines.lines, item.name, item.rounds, item.count.value_or(0));
    };
    const bool dragging = gesture.drag.has_value() && at.has_value();
    bindings.Set("inv_dragging", dragging);
    bindings.Set("inv_drag_x", static_cast<double>(at ? at->x : 0.0F));
    bindings.Set("inv_drag_y", static_cast<double>(at ? at->y : 0.0F));
    bindings.Set("inv_drag_label", gesture.drag ? label(*gesture.drag->from.item) : std::string());
    bindings.Set("inv_split_open", gesture.asking.has_value());
    bindings.Set("inv_split_fraction", gesture.asking ? FractionOf(gesture.asking->count, gesture.asking->chosen) : 0.0);
    bindings.Set("inv_split_count", static_cast<std::int64_t>(gesture.asking ? gesture.asking->chosen : 0));
    // The tooltip: shown once the wait is over, at the pointer, flipped by its laid-out size.
    const std::optional<present::TooltipSettings>& settings = presentation.inventory.tooltip;
    // The hovered slot's item as the page shows it now (not as it was when the pointer came to rest).
    const InventoryItemSnapshot* hoveredItem = gesture.hovered ? ItemNow(gesture.rows, *gesture.hovered) : nullptr;
    const bool tip = settings && !dragging && !gesture.asking && at && hoveredItem != nullptr && present::TooltipShows(gesture.tooltip, now, *settings);
    std::array<float, 2> place{};
    present::TooltipContent content;
    if (tip) {
        const InventoryItemSnapshot& item = *hoveredItem;
        if (const std::optional<std::uint32_t> definition = PW::FindItem(rules, item.item)) {
            content = present::TooltipOf(lines.lines, rules.items[*definition], item.rounds, item.count.value_or(0), presentation.itemLooks);
        } else {
            content.label = label(item);
        }
        std::array<float, 2> size{};
        const Ui::UiCanvasFit fit = Ui::FitDesignCanvas(document->designCanvas.size, state->viewport);
        for (const auto& [id, entity] : state->nodes) {
            if (id != "inv_tip") continue;
            if (const Ui::UiComputedNode* node = laidOut.Get<Ui::UiComputedNode>(entity); node != nullptr && fit.scale > 0.0F) {
                size = {node->boundsPixels.width / fit.scale, node->boundsPixels.height / fit.scale};
            }
        }
        place = present::PlaceTooltip({at->x, at->y}, size, {document->designCanvas.size.x, document->designCanvas.size.y}, *settings);
    }
    bindings.Set("inv_tip_shown", tip);
    bindings.Set("inv_tip_x", static_cast<double>(place[0]));
    bindings.Set("inv_tip_y", static_cast<double>(place[1]));
    bindings.Set("inv_tip_text", content.description ? content.label + "\n" + *content.description : content.label);
    return bindings;
}

// The inventory page's own bindings (InventoryBindings), inv_stash false (its titles: the inventory's).
Ui::UiBindings InventoryPageBindings(const ShownInventory& shown, const InterfaceLines& lines, const ClientView& view, const PW::GameRules& rules) {
    Ui::UiBindings bindings = InventoryBindings(shown.inventory, lines.lines, view.stepNanoseconds, rules.tables.search.seconds, SearchClock(view));
    bindings.Set("inv_stash", false);
    return bindings;
}

// The stash page's own bindings: its lists (InventoryBindings: the right one the stash, always shown, nothing searched),
// inv_stash true (its titles: the stash's), inv_result what the last move says.
Ui::UiBindings StashPageBindings(const ShownStash& shown, const InterfaceLines& lines, const ClientView& view, const PW::GameRules& rules) {
    Ui::UiBindings bindings = InventoryBindings(shown.inventory, lines.lines, view.stepNanoseconds, rules.tables.search.seconds, SearchClock(view));
    bindings.Set("inv_stash", true);
    bindings.Set("inv_searching", true);
    bindings.Set("inv_result", shown.result);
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

// Playing: Tab opens the inventory, while the own player is alive (not once set off: DepartureStaying).
K::SystemResult OpenInventory(K::Res<ClientControls> controls, K::Res<ClientView> view, K::Query<K::Read<PW::PlayerCombat>> combats,
                              K::ResMut<GamePageRequest> page) {
    if (controls->tabPressed && OwnAlive(*view, combats)) page->Request(GamePage::Inventory);
    return {};
}

// GamePage.Enter.Inventory: no gesture under way; the page as the last picture has it.
K::SystemResult EnterInventory(K::Res<OverlayDocument> overlay, K::Res<ShownInventory> shown, K::Res<InterfaceLines> lines, K::Res<ClientView> view,
                               K::Res<PW::GameRules> rules, K::ResMut<InventoryGesture> gesture, LaidOut laidOut, K::Res<InventoryPresentation> presentation,
                               K::Res<WT::RealTime> real, OverlayRoots roots) {
    InventoryGesture& g = gesture.Get();
    InventoryGesture next;
    next.rows = RowsOf(shown->inventory, lines->lines);
    next.pointer = g.pointer;
    next.ops = std::move(g.ops);
    g = std::move(next);
    PutOverlay(roots, *overlay, "inventory",
               WithGestures(InventoryPageBindings(*shown, *lines, *view, *rules), *lines, *rules, g, nullptr, laidOut, *presentation->presentation,
                            RealSeconds(*real)));
    return {};
}

// A page (the inventory or the stash): the picking's events of the page (the Mouse's left button). A drag begun at an
// item's slot is followed; released, it is left for the page (released) with where: the elements under the pointer as
// the button went up (PointerReleased, then DragEnded: picking's order), the dragged one among them (picking sends it no
// Dropped: an entity is never its own drop target). The row the pointer rests on is followed for the tooltip. While the
// count box is open no drag begins.
K::SystemResult DragOnPage(K::MessageReader<P::PickingMessage> messages, UiNodes nodes, K::ResMut<InventoryGesture> gesture,
                           K::Res<InventoryPresentation> presentation, K::Res<WT::RealTime> real) {
    const std::vector<const P::PickingMessage*> read = messages.Read();
    InventoryGesture& g = gesture.Get();
    std::optional<InventoryRow> releasedOn;
    std::optional<InventoryList> releasedList;
    bool releasedOnPage = false;
    for (const P::PickingMessage* message : read) {
        std::visit(
            [&](const auto& event) {
                using Event = std::decay_t<decltype(event)>;
                if (event.pointer.kind != P::PointerId::Kind::Mouse) return;
                g.pointer = event.location.position;
                if constexpr (std::is_same_v<Event, P::DragStarted>) {
                    if (event.button != P::PointerButton::Primary || g.asking) return;
                    PagePlace place = PlaceOf(event.target, event.path, nodes, g.rows);
                    if (place.row && place.row->item && place.row->slot != 0) {
                        g.drag = InventoryGesture::Drag{std::move(*place.row), event.modifiers.Has(GYO::Engine::Input::KeyModifier::Shift)};
                    }
                } else if constexpr (std::is_same_v<Event, P::PointerReleased>) {
                    if (event.button != P::PointerButton::Primary || !g.drag) return;
                    PagePlace place = PlaceOf(event.target, event.path, nodes, g.rows);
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
                    PagePlace place = PlaceOf(event.target, event.path, nodes, g.rows);
                    g.hoveredElement = event.target;
                    g.hovered = place.row && place.row->item ? std::move(place.row) : std::nullopt;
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

// Inventory: a drag released asks what DropOf says (a split: its count box first). The count box open: the slider
// picks the count, 確定 asks the Split of it, 取消 closes the box.
K::SystemResult AskItemOps(K::MessageReader<Ui::UiAction> actions, K::ResMut<InventoryGesture> gesture) {
    if (gesture.Read().released) {
        InventoryGesture& g = gesture.Get();
        const InventoryGesture::Release released = *std::exchange(g.released, std::nullopt);
        const InventoryDrop drop = DropOf(released.from, released.to, released.onPage, released.split);
        if (drop.kind == InventoryDropKind::Send) {
            g.ops.push_back(drop.op);
        } else if (drop.kind == InventoryDropKind::AskCount) {
            const SplitCount count = *SplitCountOf(released.from.item->count);
            g.asking = InventoryGesture::CountAsk{drop.op, count, count.initial};
        }
    }
    for (const Ui::UiAction* action : actions.Read()) {
        if (!gesture.Read().asking) continue;
        InventoryGesture& g = gesture.Get();
        if (action->action == "pvp.split_count") {
            if (const double* fraction = std::get_if<double>(&action->payload)) g.asking->chosen = CountAt(g.asking->count, *fraction);
        } else if (action->action == "pvp.split_ok") {
            PW::ItemOp op = g.asking->op;
            op.count = g.asking->chosen;
            g.ops.push_back(op);
            g.asking.reset();
        } else if (action->action == "pvp.split_cancel") {
            g.asking.reset();
        }
    }
    return {};
}

// Inventory: Tab or Esc closes it (the game takes the pointer as the box goes: EnterPlaying), and so does the own
// player's death; Esc with the count box open closes the box only, and during a drag ends the drag only (nothing asked).
// Before the frame's picking events: the keys are about the gestures as the frame found them (picking may end the drag
// in the same frame).
K::SystemResult CloseInventory(K::Res<ClientControls> controls, K::Res<ClientView> view, K::Query<K::Read<PW::PlayerCombat>> combats,
                               K::ResMut<GamePageRequest> page, K::ResMut<InventoryGesture> gesture) {
    if (controls->escapePressed && gesture.Read().asking) {
        gesture->asking.reset();
    } else if (controls->escapePressed && gesture.Read().drag) {
        gesture->drag.reset();
    } else if (controls->tabPressed || controls->escapePressed || !OwnAlive(*view, combats)) {
        page->Request(GamePage::Playing);
    }
    return {};
}

// Inventory: each frame the page follows the picture and the gestures.
K::SystemResult ShowInventory(K::Res<ShownInventory> shown, K::Res<InterfaceLines> lines, K::Res<ClientView> view, K::Res<PW::GameRules> rules,
                              K::ResMut<InventoryGesture> gesture, LaidOut laidOut, K::Res<InventoryPresentation> presentation, K::Res<WT::RealTime> real,
                              PageRoots roots) {
    gesture->rows = RowsOf(shown->inventory, lines->lines);
    Follow(roots, WithGestures(InventoryPageBindings(*shown, *lines, *view, *rules), *lines, *rules, gesture.Read(), roots.Get<Ui::UiRootState>(kOverlay),
                               laidOut, *presentation->presentation, RealSeconds(*real)));
    return {};
}

// GamePage.Enter.Stash: the save read, no result yet (or why it does not read); no gesture under way.
K::SystemResult EnterStash(K::Res<OverlayDocument> overlay, K::Res<GameOrigin> origin, K::Res<InterfaceLines> lines, K::Res<ClientView> view,
                           K::Res<PW::GameRules> rules, K::ResMut<ShownStash> stash, K::ResMut<InventoryGesture> gesture, LaidOut laidOut,
                           K::Res<InventoryPresentation> presentation, K::Res<WT::RealTime> real, OverlayRoots roots) {
    stash.Get() = ReadStash(*rules, origin->savePath);
    InventoryGesture& g = gesture.Get();
    InventoryGesture next;
    next.rows = RowsOf(stash->inventory, lines->lines);
    next.pointer = g.pointer;
    next.ops = std::move(g.ops);
    g = std::move(next);
    PutOverlay(roots, *overlay, "inventory",
               WithGestures(StashPageBindings(stash.Read(), *lines, *view, *rules), *lines, *rules, g, nullptr, laidOut, *presentation->presentation,
                            RealSeconds(*real)));
    return {};
}

// What a refused move of item says: a slot's refusal as the item ops' (refusal.item lines), the save's own as before.
std::string StashRefusalText(const StashRefusal& refusal, const std::string& item, const present::UiLines& lines) {
    const auto said = [&](const PW::ItemRefusal like) { return present::Say(lines, RefusalLine(like), {}).value_or(std::string()); };
    switch (refusal.code) {
    case StashRefusalCode::NoEntry: return "選んだ物がありません";
    case StashRefusalCode::UnknownItem: return "「" + item + "」はこのゲームの物ではありません";
    case StashRefusalCode::BadState: return "「" + item + "」の状態が合いません（" + refusal.detail + "）";
    case StashRefusalCode::NoSlot: return "空いている枠がありません";
    case StashRefusalCode::NoRoom: return "入る場所がありません";
    case StashRefusalCode::NoSuchSlot: return said(PW::ItemRefusal::NoSuchSlot);
    case StashRefusalCode::WrongKind: return said(PW::ItemRefusal::WrongKind);
    case StashRefusalCode::Cycle: return said(PW::ItemRefusal::Cycle);
    case StashRefusalCode::TooDeep: return said(PW::ItemRefusal::TooDeep);
    case StashRefusalCode::SlotTaken: return said(PW::ItemRefusal::SlotTaken);
    }
    return "動かせません";
}

// What a move says: where the item went (put away: the stash; else its slot, by its label), or why nothing moved.
std::string StashMoveText(const StashMove& moved, const bool away, const PW::GameRules& rules, const present::UiLines& lines) {
    if (moved.refused) return StashRefusalText(*moved.refused, moved.item.item, lines);
    const std::string item = present::ItemLabel(lines, present::ItemName(rules.items, moved.item.item), moved.item.rounds, moved.item.count);
    if (away) return item + " → 倉庫";
    std::string text = item + " →";
    for (std::size_t s = 0; s < moved.slots.size(); ++s) {
        text += (s == 0 ? " " : ", ") + present::SlotLabel(lines, moved.slots[s]).value_or(moved.slots[s]);
    }
    if (moved.left != 0) text += "（倉庫に " + std::to_string(moved.left) + " 残り）";
    return text;
}

// Stash: a drag released does what StashDropOf says to the save (one read and, when it moved, one write); the page then
// shows the save the move left and what it says. A stage that takes the carried items moves nothing.
K::SystemResult MoveInStash(K::Res<GameOrigin> origin, K::Res<PW::GameRules> rules, K::Res<InterfaceLines> lines, K::ResMut<ShownStash> stash,
                            K::ResMut<InventoryGesture> gesture) {
    if (!gesture.Read().released) return {};
    const InventoryGesture::Release released = *std::exchange(gesture->released, std::nullopt);
    const StashDrop drop = StashDropOf(released.from, released.to, released.list, kStashHolder);
    if (drop.kind == StashDropKind::Nothing) return {};
    ShownStash& shown = stash.Get();
    if (origin->takesCarried) {
        shown.result = "ここでは使えません";
        return {};
    }
    const std::string& path = origin->savePath;
    // A carried item's indices in the list (the character: none; an id the page does not show: not known).
    const auto pathOf = [&](const K::EntityId id) -> std::optional<std::span<const std::size_t>> {
        if (id == CarriedPlacer::kRoot) return std::span<const std::size_t>{};
        if (id == 0 || id > shown.paths.size()) return std::nullopt;
        return std::span<const std::size_t>(shown.paths[id - 1]);
    };
    // The name of a carried holder's slot.
    const auto slotOf = [&](const InventoryRow& row) -> std::string {
        for (const InventoryRegionSnapshot& region : RegionsIn(shown.inventory, InventoryList::Own)) {
            if (region.holder == row.holder && row.slot <= region.slots.size()) return region.slots[row.slot - 1].name;
        }
        for (const InventoryRegionSnapshot& region : RegionsIn(shown.inventory, InventoryList::Worn)) {
            if (region.holder == row.holder && row.slot <= region.slots.size()) return region.slots[row.slot - 1].name;
        }
        return {};
    };
    const std::optional<std::span<const std::size_t>> item = drop.kind == StashDropKind::TakeOut ? std::span<const std::size_t>{} : pathOf(drop.from.item->id);
    const std::optional<std::span<const std::size_t>> holder = drop.kind == StashDropKind::PutAway ? std::span<const std::size_t>{} : pathOf(drop.to.holder);
    if (!item || !holder) return {};
    auto moved = [&]() -> Base::Result<StashMove, SaveFailure> {
        if (drop.kind == StashDropKind::PutAway) return PutAwayInSave(path, *item);
        if (drop.kind == StashDropKind::TakeOut) return TakeOutToSave(path, *rules, drop.from.slot - 1, *holder, slotOf(drop.to));
        return MoveCarriedInSave(path, *rules, *item, *holder, slotOf(drop.to));
    }();
    if (moved) {
        shown = StashOf(*rules, std::move(moved->save), StashMoveText(*moved, drop.kind == StashDropKind::PutAway, *rules, lines->lines));
    } else {
        // Not read or not written: the lists as the file is now, the result why.
        LogSaveFailure("a stash move", moved.error());
        shown = ReadStash(*rules, path);
        shown.result = SaveText(moved.error());
    }
    return {};
}

// Stash: Esc goes back to the game (which takes the pointer as the box goes: EnterPlaying); during a drag it ends the
// drag only. Before the frame's picking events, as CloseInventory.
K::SystemResult CloseStash(K::Res<ClientControls> controls, K::ResMut<GamePageRequest> page, K::ResMut<InventoryGesture> gesture) {
    if (controls->escapePressed && gesture.Read().drag) {
        gesture->drag.reset();
    } else if (controls->escapePressed) {
        page->Request(GamePage::Playing);
    }
    return {};
}

// Stash: each frame the page follows the save it shows and the gestures.
K::SystemResult ShowStash(K::Res<ShownStash> stash, K::Res<InterfaceLines> lines, K::Res<ClientView> view, K::Res<PW::GameRules> rules,
                          K::ResMut<InventoryGesture> gesture, LaidOut laidOut, K::Res<InventoryPresentation> presentation, K::Res<WT::RealTime> real,
                          PageRoots roots) {
    gesture->rows = RowsOf(stash->inventory, lines->lines);
    Follow(roots, WithGestures(StashPageBindings(*stash, *lines, *view, *rules), *lines, *rules, gesture.Read(), roots.Get<Ui::UiRootState>(kOverlay), laidOut,
                               *presentation->presentation, RealSeconds(*real)));
    return {};
}

} // namespace

void RegisterInventoryTypes(O::WorldSetup& setup) { setup.Registrar().Resource<ShownInventory>({.name = "object_fps_pvp.ShownInventory"}); }

void BuildInventoryScreen(O::WorldSetup& setup, std::shared_ptr<const PresentationContent> presentation) {
    K::Registrar& r = setup.Registrar();
    r.Resource<InventoryGesture>({.name = "object_fps_pvp.InventoryGesture"});
    r.Resource<InventoryPresentation>({.name = "object_fps_pvp.InventoryPresentation"});
    r.Resource<ShownStash>({.name = "object_fps_pvp.ShownStash"});
    r.AddSystem<&OpenInventory>(InUpdate("object_fps_pvp.OpenInventory", {}, {SM::InState<GamePage, GamePage::Playing>(), DepartureStaying()}));
    r.AddSystem<&EnterInventory>(OnState("object_fps_pvp.EnterInventory", SM::EnterScheduleName(GamePage::Inventory)));
    r.AddSystem<&TakeOverlay>(OnState("object_fps_pvp.ExitInventory", SM::ExitScheduleName(GamePage::Inventory)));
    r.AddSystem<&CloseInventory>(InUpdate(std::string(CloseInventorySystem::kName), {}, {SM::InState<GamePage, GamePage::Inventory>()}));
    r.AddSystem<&DragOnPage>(InUpdate(std::string(DragInventorySystem::kName), {CloseInventorySystem{}}, {SM::InState<GamePage, GamePage::Inventory>()}));
    r.AddSystem<&AskItemOps>(InUpdate(std::string(AskItemOpsSystem::kName), {DragInventorySystem{}}, {SM::InState<GamePage, GamePage::Inventory>()}));
    r.AddSystem<&ShowInventory>(InUpdate("object_fps_pvp.ShowInventory", {DragInventorySystem{}, AskItemOpsSystem{}},
                                         {SM::InState<GamePage, GamePage::Inventory>()}));
    r.AddSystem<&EnterStash>(OnState("object_fps_pvp.EnterStash", SM::EnterScheduleName(GamePage::Stash)));
    r.AddSystem<&TakeOverlay>(OnState("object_fps_pvp.ExitStash", SM::ExitScheduleName(GamePage::Stash)));
    r.AddSystem<&CloseStash>(InUpdate(std::string(CloseStashSystem::kName), {}, {SM::InState<GamePage, GamePage::Stash>()}));
    r.AddSystem<&DragOnPage>(InUpdate(std::string(DragStashSystem::kName), {CloseStashSystem{}}, {SM::InState<GamePage, GamePage::Stash>()}));
    r.AddSystem<&MoveInStash>(InUpdate(std::string(MoveInStashSystem::kName), {DragStashSystem{}}, {SM::InState<GamePage, GamePage::Stash>()}));
    r.AddSystem<&ShowStash>(InUpdate("object_fps_pvp.ShowStash", {DragStashSystem{}, MoveInStashSystem{}}, {SM::InState<GamePage, GamePage::Stash>()}));
    setup.Prepare([presentation = std::move(presentation)](K::World& world) -> Base::Result<void, O::OrchestrationError> {
        world.SetResource(InventoryGesture{});
        world.SetResource(InventoryPresentation{presentation});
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
