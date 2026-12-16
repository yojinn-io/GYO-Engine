#include "object_fps_pvp/client/InventoryView.hpp"

#include "object_fps_pvp/character/CharacterRig.hpp"
#include "object_fps_pvp/sim/CombatRules.hpp"

#include "engine/ui/UiLayout.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace object_fps_pvp::client {

namespace PW = object_fps_pvp::world;
namespace Ui = GYO::Engine::Ui;

namespace {

// How an item of the page reads: its name with a stack's count or a weapon's rounds.
std::string ItemText(const present::UiLines& lines, const InventoryItemSnapshot& item) {
    return present::ItemLabel(lines, item.name, item.rounds, item.count.value_or(0));
}

} // namespace

std::vector<std::string> LeftOutSlotLines(const PW::GameContent& game, const present::UiLines& lines) {
    std::vector<std::string> slots;
    const auto add = [&](const std::vector<sim::EquipmentSlot>& list) {
        for (const sim::EquipmentSlot& slot : list) {
            if (std::find(slots.begin(), slots.end(), slot.name) == slots.end()) slots.push_back(slot.name);
        }
    };
    if (game.character) add(game.character->equipmentSlots);
    for (const sim::ItemDefinition& item : game.items) add(item.container);
    return present::LeftOutSlots(lines, slots);
}

InventoryColumn ColumnOf(const std::span<const InventoryRegionSnapshot> regions, const present::UiLines& lines) {
    InventoryColumn column;
    const auto add = [&](InventoryRow row, std::string label, const bool head) {
        Ui::UiListItem item;
        item.fields["label"] = std::move(label);
        item.fields["item"] = head || !row.item ? std::string() : ItemText(lines, *row.item);
        item.fields["head"] = head;
        item.fields["slot"] = !head;
        item.fields["filled"] = !head && row.item.has_value();
        item.fields["waiting"] = row.item.has_value() && row.item->waiting;
        column.list.items.push_back(std::move(item));
        column.rows.push_back(std::move(row));
    };
    for (const InventoryRegionSnapshot& region : regions) {
        if (region.item) add(InventoryRow{region.holder, 0, region.item}, ItemText(lines, *region.item), true);
        for (const InventorySlotSnapshot& slot : region.slots) {
            add(InventoryRow{slot.holder, slot.slot, slot.item}, present::SlotLabel(lines, slot.name).value_or(std::string()), false);
        }
    }
    return column;
}

std::optional<double> SearchProgress(const PW::Searching& searching, const std::uint64_t per, const double t) {
    if (searching.holder == 0 || searching.next == 0 || per == 0) return std::nullopt;
    const double start = static_cast<double>(searching.next) - static_cast<double>(per);
    return std::clamp((t - start) / static_cast<double>(per), 0.0, 1.0);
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
    }
    return present::UiLine::RefusalNoSuchSlot;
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

Ui::UiBindings InventoryBindings(const InventorySnapshot& inventory, const present::UiLines& lines, const std::uint64_t stepNanoseconds,
                                 const double searchSeconds, const double t) {
    Ui::UiBindings bindings;
    bindings.Set("inv_own", ColumnOf(RegionsIn(inventory, InventoryList::Own), lines).list);
    bindings.Set("inv_worn", ColumnOf(RegionsIn(inventory, InventoryList::Worn), lines).list);
    bindings.Set("inv_search", ColumnOf(RegionsIn(inventory, InventoryList::Search), lines).list);
    bindings.Set("inv_no_pack", inventory.own.has_value() && inventory.worn.empty());
    bindings.Set("inv_searching", !inventory.searched.empty());
    const std::uint64_t per = sim::TicksFor(searchSeconds, stepNanoseconds);
    const std::optional<double> progress = SearchProgress(inventory.searching, per, t);
    bindings.Set("inv_search_running", progress.has_value());
    bindings.Set("inv_search_percent", static_cast<std::int64_t>(std::floor(progress.value_or(0.0) * 100.0)));
    bindings.Set("inv_result", ResultText(inventory.last, lines));
    return bindings;
}

std::optional<InventoryList> InventoryListOf(const std::string_view binding) noexcept {
    if (binding == "inv_own") return InventoryList::Own;
    if (binding == "inv_worn") return InventoryList::Worn;
    if (binding == "inv_search") return InventoryList::Search;
    return std::nullopt;
}

std::span<const InventoryRegionSnapshot> RegionsIn(const InventorySnapshot& inventory, const InventoryList list) noexcept {
    switch (list) {
    case InventoryList::Own:
        return inventory.own ? std::span<const InventoryRegionSnapshot>(&*inventory.own, 1) : std::span<const InventoryRegionSnapshot>();
    case InventoryList::Worn: return inventory.worn;
    case InventoryList::Search: return inventory.searched;
    }
    return {};
}

InventoryDrop DropOf(const InventoryRow& from, const std::optional<InventoryRow>& to, const bool onPage, const bool split) {
    if (!from.item || from.slot == 0) return {};
    const GYO::Kernel::EntityId item = from.item->id;
    if (!to) {
        if (onPage) return {};
        return {InventoryDropKind::Send, PW::ItemOp{.kind = PW::ItemOpKind::Drop, .item = item}};
    }
    if (to->slot == 0 || (to->holder == from.holder && to->slot == from.slot)) return {};
    if (split && SplitCountOf(from.item->count)) {
        return {InventoryDropKind::AskCount, PW::ItemOp{.kind = PW::ItemOpKind::Split, .item = item, .holder = to->holder, .slot = to->slot}};
    }
    return {InventoryDropKind::Send, PW::ItemOp{.kind = PW::ItemOpKind::Move, .item = item, .holder = to->holder, .slot = to->slot}};
}

StashDrop StashDropOf(const InventoryRow& from, const std::optional<InventoryRow>& to, const std::optional<InventoryList> list,
                      const GYO::Kernel::EntityId stash) {
    if (!from.item || from.slot == 0) return {};
    const bool toCarriedSlot = to && to->holder != stash && to->slot != 0;
    if (from.holder == stash) {
        if (toCarriedSlot) return {StashDropKind::TakeOut, from, *to};
        return {};
    }
    if (list == InventoryList::Search) return {StashDropKind::PutAway, from, to.value_or(InventoryRow{})};
    if (toCarriedSlot && !(to->holder == from.holder && to->slot == from.slot)) return {StashDropKind::Move, from, *to};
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

GYO::Engine::Math::Vec2 CanvasPoint(const Ui::UiRootState& state, const GYO::Engine::Math::Vec2 designSize,
                                    const GYO::Engine::Math::Vec2 logical) noexcept {
    const Ui::UiCanvasFit fit = Ui::FitDesignCanvas(designSize, state.viewport);
    const float pixelX = logical.x * state.scaleFactor - state.viewportPosition.x;
    const float pixelY = logical.y * state.scaleFactor - state.viewportPosition.y;
    const float scale = fit.scale > 0.0F ? fit.scale : 1.0F;
    return {(pixelX - fit.offset.x) / scale, (pixelY - fit.offset.y) / scale};
}

} // namespace object_fps_pvp::client
