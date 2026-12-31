#include "object_fps_pvp/client/InventoryView.hpp"

#include "object_fps_pvp/character/CharacterRig.hpp"
#include "object_fps_pvp/sim/CombatRules.hpp"
#include "object_fps_pvp/world/Carried.hpp"
#include "object_fps_pvp/world/Containers.hpp"
#include "object_fps_pvp/world/PlayerActions.hpp"
#include "object_fps_pvp/world/UseItems.hpp"

#include <algorithm>
#include <cmath>
#include <utility>
#include <variant>

namespace object_fps_pvp::client {

namespace PW = object_fps_pvp::world;
namespace Ui = GYO::Engine::Ui;

namespace {

InventoryList ListOf(const present::SlotList list) {
    switch (list) {
    case present::SlotList::Weapon: return InventoryList::Weapon;
    case present::SlotList::Gear: return InventoryList::Gear;
    case present::SlotList::Quick: return InventoryList::Quick;
    }
    return InventoryList::Gear;
}

// How an item of the page reads: its name with a stack's count or a weapon's rounds.
std::string ItemText(const present::UiLines& lines, const InventoryItemSnapshot& item) {
    return present::ItemLabel(lines, item.name, item.rounds, item.count.value_or(0));
}

// Each slot the page shows (the own ones, the worn containers', what is opened, then the window's) until visit returns true.
template <class Visit>
void EachSlot(const InventorySnapshot& inventory, const Visit& visit) {
    const auto region = [&](const InventoryRegionSnapshot& of) { return std::any_of(of.slots.begin(), of.slots.end(), visit); };
    if (inventory.own && region(*inventory.own)) return;
    if (std::any_of(inventory.worn.begin(), inventory.worn.end(), region)) return;
    if (std::any_of(inventory.searched.begin(), inventory.searched.end(), region)) return;
    if (const InventoryShutSnapshot* window = WindowOf(inventory)) (void)region(window->region);
}

std::string PageText(const InventoryCells::List& list) { return std::to_string(list.page + 1) + " / " + std::to_string(list.pages); }

} // namespace

std::vector<std::string> LeftOutSlotLines(const PW::GameContent& game, const present::UiLines& lines) {
    std::vector<std::string> slots;
    const auto add = [&](const std::vector<sim::EquipmentSlot>& list) {
        for (const sim::EquipmentSlot& slot : list) {
            if (std::find(slots.begin(), slots.end(), slot.name) == slots.end()) slots.push_back(slot.name);
        }
    };
    add(game.characters.Player().equipmentSlots);
    for (const sim::ItemDefinition& item : game.items) add(item.container);
    return present::LeftOutSlots(lines, slots);
}

std::vector<std::string> LeftOutHolderLines(const PW::GameContent& game, const present::UiLines& lines) {
    std::vector<std::string> names;
    const auto add = [&](const std::string& name) {
        if (std::find(names.begin(), names.end(), name) == names.end()) names.push_back(name);
    };
    for (const PW::SceneContent& scene : game.scenes) {
        for (const PW::SceneObject& object : scene.objects) std::ranges::for_each(object.data.names, add);
    }
    return present::LeftOutHolders(lines, names);
}

std::vector<std::string> SlotPlaceProblems(const PW::GameContent& game, const present::InventoryLayout& layout) {
    std::vector<std::string> problems;
    const std::vector<sim::EquipmentSlot>& slots = game.characters.Player().equipmentSlots;
    for (const present::SlotPlace& place : layout.places) {
        const bool known = std::any_of(slots.begin(), slots.end(), [&](const sim::EquipmentSlot& slot) { return slot.name == place.slot; });
        if (!known) problems.push_back("places " + place.slot + ", which is no slot of the character");
    }
    std::uint32_t cells = 0;
    for (const sim::EquipmentSlot& slot : slots) {
        if (layout.PlaceOf(slot.name) != nullptr) continue;
        if (++cells > present::PageSize(layout.pocket)) problems.push_back("does not write a place for the slot " + slot.name + " (it does not show)");
    }
    const std::size_t shown = present::PageSize(layout.pack);
    for (const sim::ItemDefinition& item : game.items) {
        if (item.container.size() > shown) problems.push_back("shows " + std::to_string(shown) + " of the slots of " + item.id + " in its window");
    }
    return problems;
}

const InventoryShutSnapshot* FindShut(const InventorySnapshot& inventory, const GYO::Kernel::EntityId id) noexcept {
    const auto found = std::ranges::find_if(inventory.shut, [&](const InventoryShutSnapshot& shut) { return shut.region.holder == id; });
    return found != inventory.shut.end() ? &*found : nullptr;
}

const InventoryShutSnapshot* WindowOf(const InventorySnapshot& inventory) noexcept {
    return inventory.window != 0 ? FindShut(inventory, inventory.window) : nullptr;
}

const InventorySlotSnapshot* FindSlot(const InventorySnapshot& inventory, const GYO::Kernel::EntityId holder, const std::uint32_t slot) noexcept {
    const InventorySlotSnapshot* found = nullptr;
    EachSlot(inventory, [&](const InventorySlotSnapshot& each) {
        if (each.holder != holder || each.slot != slot) return false;
        found = &each;
        return true;
    });
    return found;
}

const InventorySlotSnapshot* FindSlotOf(const InventorySnapshot& inventory, const GYO::Kernel::EntityId item) noexcept {
    const InventorySlotSnapshot* found = nullptr;
    EachSlot(inventory, [&](const InventorySlotSnapshot& each) {
        if (!each.item || each.item->id != item) return false;
        found = &each;
        return true;
    });
    return found;
}

std::optional<InventoryRow> RowNow(const InventorySnapshot& inventory, const InventoryRow& was) {
    if (!was.item) return std::nullopt;
    if (const InventorySlotSnapshot* slot = FindSlot(inventory, was.holder, was.slot);
        slot != nullptr && slot->item && slot->item->id == was.item->id && slot->item->item == was.item->item) {
        return InventoryRow{slot->holder, slot->slot, slot->item};
    }
    // A stashed item has no id: nothing to follow it by.
    if (was.item->id == 0) return std::nullopt;
    const InventorySlotSnapshot* now = FindSlotOf(inventory, was.item->id);
    if (now == nullptr) return std::nullopt;
    return InventoryRow{now->holder, now->slot, now->item};
}

namespace {
// Whether something is opened: a holder searched, or the stash.
bool SomethingOpened(const InventorySnapshot& inventory) { return inventory.stash || !inventory.searched.empty(); }
// The standing holder searched (nullptr: none, or a container on the ground).
const InventoryStandingSnapshot* StandingSearched(const InventorySnapshot& inventory) {
    return !inventory.searched.empty() && inventory.searched.front().standing ? &*inventory.searched.front().standing : nullptr;
}
// What it is called (empty: nothing, or its line is not written).
std::string StandingName(const InventoryStandingSnapshot& standing, const present::UiLines& lines) {
    if (const auto* own = std::get_if<PW::OwnName>(&standing.name.name)) return own->text;
    return present::HolderLabel(lines, std::get<PW::NameId>(standing.name.name).id).value_or(std::string());
}
bool BodySearched(const InventorySnapshot& inventory) {
    const InventoryStandingSnapshot* standing = StandingSearched(inventory);
    return standing != nullptr && standing->body;
}
// Whether this holder is what is searched, or in it.
bool OfSearched(const InventorySnapshot& inventory, const GYO::Kernel::EntityId holder) {
    if (inventory.stash) return false;
    const InventoryShutSnapshot* shut = FindShut(inventory, holder);
    return (shut != nullptr && shut->searched) ||
           std::ranges::any_of(inventory.searched, [&](const InventoryRegionSnapshot& region) { return region.holder == holder; });
}
// What the window says it shows: its container's name and, where the page knows one, where that is (its slot, of whose).
std::string WindowTitle(const InventorySnapshot& inventory, const InventoryShutSnapshot& window, const present::UiLines& lines) {
    const std::string item = window.region.item ? ItemText(lines, *window.region.item) : std::string();
    const InventorySlotSnapshot* slot = FindSlotOf(inventory, window.region.holder);
    std::string place = slot != nullptr ? present::SlotLabel(lines, slot->name).value_or(std::string()) : std::string();
    if (window.searched && !inventory.searched.empty()) {
        const InventoryRegionSnapshot& searched = inventory.searched.front();
        const std::string holder = searched.standing ? StandingName(*searched.standing, lines)
                                                     : (searched.item ? searched.item->name : std::string());
        if (place.empty()) {
            place = holder;
        } else if (!holder.empty()) {
            place = present::Say(lines, present::UiLine::ItemPlaceOf, {{"holder", holder}, {"slot", place}}).value_or(place);
        }
    }
    return place.empty() ? item : present::Say(lines, present::UiLine::ItemWindow, {{"item", item}, {"place", place}}).value_or(item);
}
} // namespace

InventoryCells CellsOf(const InventorySnapshot& inventory, const present::UiLines& lines, const std::optional<present::InventoryLayout>& layout,
                       const InventoryPageState& page, const std::span<const sim::ItemLook> looks) {
    InventoryCells cells;
    if (!layout) return cells;
    const auto add = [&](const InventoryList to, const InventorySlotSnapshot& slot, const std::array<float, 2> at) {
        InventoryCells::List& list = cells.lists[static_cast<std::size_t>(to)];
        const std::optional<InventoryItemSnapshot>& in = slot.item;
        const std::uint32_t number = in ? in->count.value_or(in->rounds) : 0;
        const bool selected = in && ((page.selected && page.selected->holder == slot.holder && page.selected->slot == slot.slot) ||
                                     (inventory.window != 0 && in->id == inventory.window));
        Ui::UiListItem item;
        item.fields["x"] = static_cast<double>(at[0]);
        item.fields["y"] = static_cast<double>(at[1]);
        item.fields["label"] = present::SlotLabel(lines, slot.name).value_or(std::string());
        item.fields["item"] = in ? ItemText(lines, *in) : std::string();
        item.fields["name"] = in ? in->name : std::string();
        item.fields["count"] = number != 0 ? std::to_string(number) : std::string();
        item.fields["key"] = to == InventoryList::Quick ? std::string(kQuickUseKey.name) : std::to_string(slot.slot);
        item.fields["filled"] = in.has_value();
        item.fields["selected"] = selected;
        item.fields["waiting"] = in && in->waiting;
        if (to != InventoryList::Weapon && to != InventoryList::Gear) {
            const auto look = in ? std::ranges::find(looks, in->item, &sim::ItemLook::id) : looks.end();
            std::string picture = look != looks.end() ? look->icon : std::string();
            item.fields["pictured"] = !picture.empty();
            item.fields["plain"] = in && picture.empty();
            item.fields["picture"] = std::move(picture);
        }
        // While the search has something left, a slot of what is searched that shows nothing is not known to be free: the
        // Client is not told which of them holds something.
        if (to == InventoryList::Opened || to == InventoryList::Window) {
            item.fields["unknown"] = !in && OfSearched(inventory, slot.holder) && inventory.searching.left != 0;
        }
        list.list.items.push_back(std::move(item));
        list.rows.push_back(InventoryRow{slot.holder, slot.slot, in});
    };
    cells.carried = SomethingOpened(inventory) ? layout->carried.atOpened : layout->carried.at;
    const auto from = [](const std::array<float, 2> origin, const std::array<float, 2> at) { return std::array<float, 2>{origin[0] + at[0], origin[1] + at[1]}; };
    // A character's slots, one's own or a corpse's: each with a place of its own there, the others in the pockets' grid.
    const auto character = [&](const InventoryRegionSnapshot& body, const InventoryList pockets, const std::array<float, 2> origin, const auto& placed) {
        std::uint32_t pocket = 0;
        for (const InventorySlotSnapshot& slot : body.slots) {
            if (const present::SlotPlace* place = layout->PlaceOf(slot.name)) {
                placed(slot, *place);
            } else if (pocket < present::PageSize(layout->pocket)) {
                add(pockets, slot, from(origin, present::PlaceIn(layout->pocket, pocket++)));
            }
        }
    };
    if (inventory.own) {
        character(*inventory.own, InventoryList::Pocket, {}, [&](const InventorySlotSnapshot& slot, const present::SlotPlace& place) {
            add(ListOf(place.list), slot, place.at);
        });
        for (const InventorySlotSnapshot& slot : inventory.own->slots) {
            const present::SlotPlace* place = layout->PlaceOf(slot.name);
            if (place == nullptr || !SomethingOpened(inventory)) continue;
            const std::optional<std::array<float, 2>>& at = inventory.stash ? place->atStash : place->atSearched;
            if (!at) continue;
            add(InventoryList::Pocket, slot, *at);
            if (place->list == present::SlotList::Quick) cells.quick = true;
            if (place->list == present::SlotList::Gear) cells.wear = true;
        }
    }
    // filled: the page's cells past the last slot are drawn too, as cells of no slot (0).
    const auto turn = [&](const InventoryList to, const std::span<const InventoryRegionSnapshot> regions, const present::SlotGrid& grid, const std::uint32_t asked,
                          const bool filled, const std::array<float, 2> origin = {}) {
        std::vector<const InventorySlotSnapshot*> slots;
        for (const InventoryRegionSnapshot& region : regions) {
            for (const InventorySlotSnapshot& slot : region.slots) slots.push_back(&slot);
        }
        const std::uint32_t size = present::PageSize(grid);
        InventoryCells::List& list = cells.lists[static_cast<std::size_t>(to)];
        list.pages = std::max<std::uint32_t>(1, (static_cast<std::uint32_t>(slots.size()) + size - 1) / size);
        list.page = std::min(asked, list.pages - 1);
        for (std::size_t i = std::size_t{list.page} * size; i < slots.size() && i < (std::size_t{list.page} + 1) * size; ++i) {
            add(to, *slots[i], from(origin, present::PlaceIn(grid, static_cast<std::uint32_t>(i % size))));
        }
        if (!filled || regions.empty()) return;
        while (list.rows.size() < size) {
            add(to, InventorySlotSnapshot{regions.front().holder, 0, {}, std::nullopt}, present::PlaceIn(grid, static_cast<std::uint32_t>(list.rows.size())));
        }
    };
    turn(InventoryList::Pack, inventory.worn, layout->pack, page.packPage, false);
    if (const InventoryShutSnapshot* window = WindowOf(inventory)) {
        cells.window = SomethingOpened(inventory) ? layout->window.atOpened : layout->window.at;
        turn(InventoryList::Window, std::span(&window->region, 1), layout->pack, 0, false);
    }
    if (BodySearched(inventory)) {
        character(inventory.searched.front(), InventoryList::Opened, layout->corpse.pocket,
                  [&](const InventorySlotSnapshot& slot, const present::SlotPlace& place) { add(InventoryList::Opened, slot, place.atCorpse); });
        turn(InventoryList::Opened, std::span(inventory.searched).subspan(1), layout->pack, page.openedPage, false, layout->corpse.pack);
        return cells;
    }
    // The stash has no slots of its own to show as free: its page is filled.
    turn(InventoryList::Opened, inventory.searched, layout->opened, page.openedPage, inventory.stash);
    return cells;
}

InventoryEquip EquipOf(const PW::GameRules& rules, const InventorySnapshot& inventory, const std::optional<InventoryRow>& selected) {
    InventoryEquip equip;
    // Something opened, the page shows no weapon slot: nothing is put in one out of sight (the user's 2026-12-23).
    if (SomethingOpened(inventory) || !inventory.own || !selected || !selected->item) return equip;
    const std::optional<std::uint32_t> definition = PW::FindItem(rules, selected->item->item);
    if (!definition) return equip;
    for (const InventorySlotSnapshot& slot : inventory.own->slots) {
        if (!PW::CanWield(rules, slot.slot)) continue;
        if (selected->holder == slot.holder && selected->slot == slot.slot) return {};
        if (!sim::GoesIn(rules.items[*definition], rules.characters.Player().equipmentSlots[slot.slot - 1])) continue;
        equip.offered = true;
        if (!equip.to && !slot.item) equip.to = InventoryRow{slot.holder, slot.slot, std::nullopt};
    }
    return equip;
}

bool UseOffered(const PW::GameRules& rules, const InventorySnapshot& inventory, const std::optional<InventoryRow>& selected, const bool playing) {
    if (inventory.stash || !selected || !selected->item || OfSearched(inventory, selected->holder)) return false;
    const std::optional<std::uint32_t> definition = PW::FindItem(rules, selected->item->item);
    if (!definition || PW::TakeOf(rules, *definition) == nullptr) return false;
    const PW::Item item{*definition};
    // A page is open only while the own player lives.
    return !PW::JudgeAction({.action = PW::PlayerAction::Use, .rules = rules, .playing = playing, .alive = true, .item = &item});
}

double UseDone(const PW::ItemUse& use, const std::uint64_t tick) noexcept {
    if (tick >= use.endTick) return 1.0;
    return tick > use.startTick ? static_cast<double>(tick - use.startTick) / static_cast<double>(use.endTick - use.startTick) : 0.0;
}

std::optional<double> SearchProgress(const PW::Searching& searching, const std::uint64_t per, const double t) {
    if (searching.holder == 0 || searching.next == 0 || searching.left == 0 || per == 0) return std::nullopt;
    const double start = static_cast<double>(searching.next) - static_cast<double>(per);
    const double next = std::clamp((t - start) / static_cast<double>(per), 0.0, 1.0);
    return (searching.found + next) / (searching.found + searching.left);
}

double SearchClock(const ClientView& view) {
    return view.synced ? view.remoteTick - view.rttTicks / 2.0 : static_cast<double>(view.tick);
}

present::UiLine RefusalLine(const PW::ItemRefusal refusal) noexcept {
    switch (refusal) {
    case PW::ItemRefusal::NoPlayer: return present::UiLine::RefusalNoPlayer;
    case PW::ItemRefusal::NotPlaying: return present::UiLine::RefusalNotPlaying;
    case PW::ItemRefusal::NotAlive: return present::UiLine::RefusalNotAlive;
    case PW::ItemRefusal::Gone: return present::UiLine::RefusalGone;
    case PW::ItemRefusal::OutOfReach: return present::UiLine::RefusalOutOfReach;
    case PW::ItemRefusal::NoSuchSlot: return present::UiLine::RefusalNoSuchSlot;
    case PW::ItemRefusal::WrongKind: return present::UiLine::RefusalWrongKind;
    case PW::ItemRefusal::Cycle: return present::UiLine::RefusalCycle;
    case PW::ItemRefusal::TooDeep: return present::UiLine::RefusalTooDeep;
    case PW::ItemRefusal::SlotTaken: return present::UiLine::RefusalSlotTaken;
    case PW::ItemRefusal::BadCount: return present::UiLine::RefusalBadCount;
    case PW::ItemRefusal::NotRevealed: return present::UiLine::RefusalNotRevealed;
    case PW::ItemRefusal::WornFromSave: return present::UiLine::RefusalWornFromSave;
    case PW::ItemRefusal::NotEmpty: return present::UiLine::RefusalNotEmpty;
    case PW::ItemRefusal::NotAllowedHere: return present::UiLine::RefusalNotAllowedHere;
    case PW::ItemRefusal::HandsBusy: return present::UiLine::RefusalHandsBusy;
    case PW::ItemRefusal::UseDoesNothing: return present::UiLine::RefusalUseDoesNothing;
    case PW::ItemRefusal::OtherLeg: return present::UiLine::RefusalOtherLeg;
    case PW::ItemRefusal::BadItem: return present::UiLine::RefusalBadItem;
    }
    return present::UiLine::RefusalNoSuchSlot;
}

std::optional<PW::ItemRequestResult> LastRefused(const std::span<const PW::ItemRequestResult> recent) {
    const auto found = std::find_if(recent.rbegin(), recent.rend(), [](const PW::ItemRequestResult& result) { return result.refused.has_value(); });
    return found != recent.rend() ? std::optional(*found) : std::nullopt;
}

std::string ResultText(const std::optional<PW::ItemRequestResult>& result, const present::UiLines& lines) {
    if (!result) return {};
    std::optional<std::string> said;
    if (result->refused) {
        said = present::Say(lines, RefusalLine(*result->refused), {});
    } else if (result->left != 0) {
        said = present::Say(lines, present::UiLine::ItemLeft, {{"count", std::to_string(result->left)}});
    }
    return said.value_or(std::string());
}

void SetUse(Ui::UiBindings& bindings, const InventorySnapshot& inventory, const present::UiLines& lines, const bool offered, const PW::ItemUse* use,
            const std::uint64_t tick) {
    const bool something = SomethingOpened(inventory);
    const bool running = use != nullptr && use->Using();
    bindings.Set("inv_use_shown", offered && !something);
    bindings.Set("inv_use_opened_shown", offered && something);
    bindings.Set("inv_detail_wide_shown", something && !offered);
    bindings.Set("inv_use_label", present::Say(lines, running ? present::UiLine::ItemUsing : present::UiLine::ItemUse, {}).value_or(std::string()));
    bindings.Set("inv_use_running", running);
    bindings.Set("inv_use_done", running ? UseDone(*use, tick) : 0.0);
}

void SetCells(Ui::UiBindings& bindings, const InventoryCells& cells) {
    for (std::size_t list = 0; list < kInventoryLists; ++list) {
        bindings.Set(std::string(BindingOf(static_cast<InventoryList>(list))), cells.lists[list].list);
    }
}

Ui::UiBindings InventoryBindings(const InventorySnapshot& inventory, const InventoryCells& cells, const present::UiLines& lines,
                                 const std::uint64_t stepNanoseconds, const double searchSeconds, const double t) {
    Ui::UiBindings bindings;
    const InventoryCells::List& pack = cells.Of(InventoryList::Pack);
    const InventoryCells::List& opened = cells.Of(InventoryList::Opened);
    const bool stash = inventory.stash;
    const bool something = SomethingOpened(inventory);
    bindings.Set("inv_pack_paged", pack.pages > 1);
    bindings.Set("inv_pack_page", PageText(pack));
    bindings.Set("inv_opened_paged", opened.pages > 1);
    bindings.Set("inv_opened_page", PageText(opened));
    const InventoryStandingSnapshot* standing = StandingSearched(inventory);
    bindings.Set("inv_page", std::string(stash ? "stash" : standing != nullptr ? "standing" : something ? "ground" : "worn"));
    bindings.Set("inv_standing_name", standing != nullptr ? StandingName(*standing, lines) : std::string());
    bindings.Set("inv_worn_shown", !something);
    bindings.Set("inv_wear_shown", cells.wear);
    bindings.Set("inv_quick_shown", cells.quick);
    bindings.Set("inv_quick_key", std::string(kQuickUseKey.name));
    const bool body = BodySearched(inventory);
    bindings.Set("inv_corpse_shown", body);
    bindings.Set("inv_corpse_pack_shown", body && inventory.searched.size() > 1);
    // Something opened: of what is carried only the pockets and the pack worn show; with none, nothing of a pack.
    bindings.Set("inv_pack_shown", !something || !inventory.worn.empty());
    bindings.Set("inv_placed", cells.carried.has_value());
    const std::array<float, 2> carried = cells.carried.value_or(std::array<float, 2>{});
    bindings.Set("inv_carried_x", static_cast<double>(carried[0]));
    bindings.Set("inv_carried_y", static_cast<double>(carried[1]));
    bindings.Set("inv_opened_shown", something);
    const InventoryShutSnapshot* window = WindowOf(inventory);
    const std::array<float, 2> windowAt = cells.window.value_or(std::array<float, 2>{});
    bindings.Set("inv_window_shown", window != nullptr && cells.window.has_value());
    bindings.Set("inv_window_x", static_cast<double>(windowAt[0]));
    bindings.Set("inv_window_y", static_cast<double>(windowAt[1]));
    bindings.Set("inv_window_title", window != nullptr ? WindowTitle(inventory, *window, lines) : std::string());
    // A standing holder is no item: its name alone says it. The stash says how many items it has.
    const std::optional<InventoryItemSnapshot> container = !inventory.searched.empty() ? inventory.searched.front().item : std::nullopt;
    std::string title = container ? ItemText(lines, *container) : std::string();
    if (stash && !inventory.searched.empty()) {
        const auto items = std::ranges::count_if(inventory.searched.front().slots, [](const InventorySlotSnapshot& slot) { return slot.item.has_value(); });
        title = present::Say(lines, present::UiLine::StashCount, {{"count", std::to_string(items)}}).value_or(std::string());
    }
    bindings.Set("inv_opened_title", std::move(title));
    bindings.Set("inv_no_pack", !something && inventory.own.has_value() && inventory.worn.empty());
    const std::uint64_t per = sim::TicksFor(searchSeconds, stepNanoseconds);
    const std::optional<double> progress = SearchProgress(inventory.searching, per, t);
    bindings.Set("inv_search_running", progress.has_value());
    const auto percent = static_cast<std::int64_t>(std::floor(progress.value_or(0.0) * 100.0));
    bindings.Set("inv_search_percent", percent);
    // A canvas binds no element's size: the bar is as many parts as percents, set side by side by the canvas.
    Ui::UiList bar;
    for (std::int64_t part = 0; part < percent; ++part) bar.items.push_back({{{"part", part}}});
    bindings.Set("inv_search_bar", std::move(bar));
    // What was done; a refusal is the gestures' to say (inv_refused).
    bindings.Set("inv_result", inventory.last && inventory.last->refused ? std::string() : ResultText(inventory.last, lines));
    return bindings;
}

std::string_view BindingOf(const InventoryList list) noexcept {
    switch (list) {
    case InventoryList::Weapon: return "inv_weapon";
    case InventoryList::Gear: return "inv_gear";
    case InventoryList::Quick: return "inv_quick";
    case InventoryList::Pocket: return "inv_pocket";
    case InventoryList::Pack: return "inv_pack";
    case InventoryList::Opened: return "inv_opened";
    case InventoryList::Window: return "inv_window";
    }
    return {};
}

std::optional<InventoryList> InventoryListOf(const std::string_view binding) noexcept {
    for (std::size_t list = 0; list < kInventoryLists; ++list) {
        if (BindingOf(static_cast<InventoryList>(list)) == binding) return static_cast<InventoryList>(list);
    }
    return std::nullopt;
}

bool StowsInto(const PW::GameRules& rules, const InventoryRow& from, const std::optional<InventoryRow>& to) {
    if (!from.item || !to || !to->item) return false;
    const std::optional<std::uint32_t> what = PW::FindItem(rules, from.item->item);
    const std::optional<std::uint32_t> into = PW::FindItem(rules, to->item->item);
    return what && into && std::ranges::any_of(rules.items[*into].container, [&](const sim::EquipmentSlot& slot) { return sim::GoesIn(rules.items[*what], slot); });
}

InventoryDrop DropOf(const PW::GameRules& rules, const InventoryRow& from, const std::optional<InventoryRow>& to, const bool onPage, const bool split) {
    if (!from.item || from.slot == 0) return {};
    const GYO::Kernel::EntityId item = from.item->id;
    if (!to) {
        if (onPage) return {};
        return {InventoryDropKind::Send, PW::ItemOp{.kind = PW::ItemOpKind::Drop, .item = item}};
    }
    if (to->slot == 0 || (to->holder == from.holder && to->slot == from.slot)) return {};
    const bool asks = split && SplitCountOf(from.item->count);
    if (StowsInto(rules, from, to)) {
        if (from.holder == to->item->id) return {};
        return {asks ? InventoryDropKind::AskCount : InventoryDropKind::Send, PW::ItemOp{.kind = PW::ItemOpKind::Stow, .item = item, .holder = to->item->id}};
    }
    if (asks) {
        return {InventoryDropKind::AskCount, PW::ItemOp{.kind = PW::ItemOpKind::Split, .item = item, .holder = to->holder, .slot = to->slot}};
    }
    return {InventoryDropKind::Send, PW::ItemOp{.kind = PW::ItemOpKind::Move, .item = item, .holder = to->holder, .slot = to->slot}};
}

WearDrop WearDropOf(const PW::GameRules& rules, const InventorySnapshot& inventory, const InventoryRow& from, const std::optional<InventoryRow>& to) {
    if (!inventory.own || !from.item || !to || to->holder != inventory.own->holder) return WearDrop::Nothing;
    if (from.holder == to->holder && from.slot == to->slot) return WearDrop::Nothing;
    const std::optional<std::uint32_t> definition = PW::FindItem(rules, from.item->item);
    const InventorySlotSnapshot* slot = FindSlot(inventory, to->holder, to->slot);
    if (slot == nullptr || !slot->takes || !slot->takes->wear) return WearDrop::Nothing;
    if (!definition || !sim::GoesIn(rules.items[*definition], *slot->takes)) return WearDrop::Nothing;
    if (!slot->item || slot->item->waiting) return WearDrop::Wears;
    // The stash is no holder of the World: what is worn changes places with an item of it.
    return OfSearched(inventory, from.holder) ? WearDrop::Taken : WearDrop::Nothing;
}

bool OverWrongKind(const PW::GameRules& rules, const InventorySnapshot& inventory, const InventoryRow& from, const std::optional<InventoryRow>& to) {
    if (!from.item || !to || (from.holder == to->holder && from.slot == to->slot)) return false;
    const std::optional<std::uint32_t> definition = PW::FindItem(rules, from.item->item);
    const InventorySlotSnapshot* slot = FindSlot(inventory, to->holder, to->slot);
    return definition && slot != nullptr && slot->takes && !sim::GoesIn(rules.items[*definition], *slot->takes) && !StowsInto(rules, from, to);
}

StashDrop StashDropOf(const PW::GameRules& rules, const InventoryRow& from, const std::optional<InventoryRow>& to,
                      const std::optional<InventoryList> list, const GYO::Kernel::EntityId stash) {
    if (!from.item || from.slot == 0) return {};
    const bool toCarriedSlot = to && to->holder != stash && to->slot != 0;
    const bool stow = toCarriedSlot && StowsInto(rules, from, to);
    if (from.holder == stash) {
        if (toCarriedSlot) return {StashDropKind::TakeOut, from, *to, stow};
        return {};
    }
    if (list == InventoryList::Opened) return {StashDropKind::PutAway, from, to.value_or(InventoryRow{})};
    if (stow && from.holder == to->item->id) return {};
    if (toCarriedSlot && !(to->holder == from.holder && to->slot == from.slot)) return {StashDropKind::Move, from, *to, stow};
    return {};
}

std::optional<SplitCount> SplitCountOf(const std::optional<std::uint32_t>& count) noexcept {
    if (!count || *count < 2) return std::nullopt;
    return SplitCount{*count - 1, *count / 2};
}

std::uint32_t CountAt(const SplitCount& split, const double fraction) noexcept {
    if (split.maximum <= 1 || !std::isfinite(fraction)) return 1;
    const double place = std::clamp(fraction, 0.0, 1.0) * static_cast<double>(split.maximum - 1);
    return 1 + static_cast<std::uint32_t>(std::lround(place));
}

double FractionOf(const SplitCount& split, const std::uint32_t count) noexcept {
    if (split.maximum <= 1) return 0.0;
    const std::uint32_t within = std::clamp<std::uint32_t>(count, 1, split.maximum);
    return static_cast<double>(within - 1) / static_cast<double>(split.maximum - 1);
}

} // namespace object_fps_pvp::client
