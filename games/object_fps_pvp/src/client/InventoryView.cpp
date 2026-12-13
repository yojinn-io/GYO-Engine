#include "object_fps_pvp/client/InventoryView.hpp"

#include "object_fps_pvp/character/CharacterRig.hpp"
#include "object_fps_pvp/sim/CombatRules.hpp"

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
    static_assert(static_cast<std::size_t>(present::UiLine::RefusalNotRevealed) - static_cast<std::size_t>(present::UiLine::RefusalNoPlayer) + 1 ==
                      PW::kItemRefusals,
                  "a refusal.item line for each ItemRefusal, in its order");
    return static_cast<present::UiLine>(static_cast<std::size_t>(present::UiLine::RefusalNoPlayer) + static_cast<std::size_t>(refusal));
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
    const auto regions = [](const std::optional<InventoryRegionSnapshot>& region) {
        return region ? std::span<const InventoryRegionSnapshot>(&*region, 1) : std::span<const InventoryRegionSnapshot>();
    };
    bindings.Set("inv_own", ColumnOf(regions(inventory.own), lines).list);
    bindings.Set("inv_worn", ColumnOf(inventory.worn, lines).list);
    bindings.Set("inv_search", ColumnOf(inventory.searched, lines).list);
    bindings.Set("inv_no_pack", inventory.own.has_value() && inventory.worn.empty());
    bindings.Set("inv_searching", !inventory.searched.empty());
    const std::uint64_t per = sim::TicksFor(searchSeconds, stepNanoseconds);
    const std::optional<double> progress = SearchProgress(inventory.searching, per, t);
    bindings.Set("inv_search_running", progress.has_value());
    bindings.Set("inv_search_percent", static_cast<std::int64_t>(std::floor(progress.value_or(0.0) * 100.0)));
    bindings.Set("inv_result", ResultText(inventory.last, lines));
    return bindings;
}

} // namespace object_fps_pvp::client
