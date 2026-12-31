#include "object_fps_pvp/client/Quests.hpp"

#include "object_fps_pvp/client/TakeOrder.hpp"
#include "object_fps_pvp/world/Carried.hpp"

#include <algorithm>
#include <cstddef>
#include <string_view>
#include <utility>

namespace object_fps_pvp::client {

namespace PW = object_fps_pvp::world;

namespace {

const SaveQuest* FindKept(const PlayerSave& save, const std::string_view id) {
    const auto found = std::find_if(save.quests.begin(), save.quests.end(), [&](const SaveQuest& kept) { return kept.id == id; });
    return found == save.quests.end() ? nullptr : &*found;
}

bool IsDone(const PlayerSave& save, const std::string_view id) {
    const SaveQuest* kept = FindKept(save, id);
    return kept != nullptr && kept->done;
}

bool IsLocked(const PlayerSave& save, const Quest& quest) {
    return !std::all_of(quest.after.begin(), quest.after.end(), [&](const std::string& id) { return IsDone(save, id); });
}

// An item as an objective judges it, wherever it is.
struct Judged final {
    std::string_view item;
    std::uint32_t rounds = 0;
    std::uint32_t count = 0;
    bool holds = false;
};
// How many it is, itself alone: 0 when it does not count.
std::uint32_t PiecesOf(const PW::ItemTables& tables, const Judged& judged) {
    if (judged.holds) return 0;
    const std::optional<std::uint32_t> definition = PW::FindItem(tables, judged.item);
    std::string reason;
    if (!definition || !PW::PlanInstance(tables, *definition, judged.rounds, judged.count, reason)) return 0;
    return std::max<std::uint32_t>(judged.count, 1);
}

// A list's items, each before what is inside it.
template <class Item>
void Walk(const std::vector<Item>& items, std::vector<Judged>& into) {
    for (const Item& item : items) {
        into.push_back({item.item, item.rounds, item.count, !item.contents.empty()});
        Walk(item.contents, into);
    }
}

// Those taken leave the list. taken, by Walk's order: how many of each, at its place.
template <class Item>
void Remove(std::vector<Item>& items, const std::vector<std::uint32_t>& taken, std::size_t& place) {
    std::vector<Item> kept;
    for (Item& item : items) {
        const std::uint32_t gone = taken[place++];
        Remove(item.contents, taken, place);
        if (gone != 0 && gone == std::max<std::uint32_t>(item.count, 1)) continue;
        item.count -= gone;
        kept.push_back(std::move(item));
    }
    items = std::move(kept);
}

// What the objectives still ask for (left, by their order) out of a list, as items. All are judged before one is taken: a
// container emptied by one objective would otherwise count for the next.
template <class Item>
std::vector<StashedItem> TakeOut(const PW::ItemTables& tables, std::vector<Item>& items, const std::vector<QuestObjective>& objectives,
                                 std::vector<std::uint32_t>& left) {
    std::vector<Judged> all;
    Walk(items, all);
    std::vector<StashedItem> out;
    std::vector<std::uint32_t> taken(all.size(), 0);
    for (std::size_t i = 0; i < objectives.size(); ++i) {
        std::vector<TakePlace> places;
        for (const Judged& judged : all) places.push_back({judged.item == objectives[i].item ? PiecesOf(tables, judged) : 0});
        for (const TakenFrom& from : TakeInOrder(places, left[i])) {
            const Judged& judged = all[from.place];
            out.push_back({std::string(judged.item), judged.rounds, judged.count != 0 ? from.pieces : 0});
            taken[from.place] = from.pieces;
            left[i] -= from.pieces;
        }
    }
    std::size_t place = 0;
    Remove(items, taken, place);
    return out;
}

std::vector<std::uint32_t> AskedFor(const Quest& quest) {
    std::vector<std::uint32_t> counts;
    for (const QuestObjective& objective : quest.objectives) counts.push_back(objective.count);
    return counts;
}

bool Nothing(const std::vector<std::uint32_t>& left) {
    return std::ranges::all_of(left, [](const std::uint32_t pieces) { return pieces == 0; });
}

// What a delivery takes, into the status (Ready).
void PutTaken(QuestStatus& status, const Quest& quest, const PlayerSave& save, const std::span<const CarriedPieces> carried, const PW::ItemTables& tables) {
    std::vector<std::uint32_t> left = AskedFor(quest);
    for (std::size_t i = 0; i < quest.objectives.size(); ++i) {
        std::vector<TakePlace> places;
        for (const CarriedPieces& piece : carried) places.push_back({piece.item == quest.objectives[i].item ? piece.pieces : 0, piece.inHand});
        for (const TakenFrom& from : TakeInOrder(places, left[i])) {
            status.takesCarried.push_back({carried[from.place].id, carried[from.place].stacks ? from.pieces : 0});
            left[i] -= from.pieces;
        }
    }
    std::vector<StashedItem> stash = save.stash;
    status.takesStashed = TakeOut(tables, stash, quest.objectives, left);
}

} // namespace

std::vector<CarriedPieces> CarriedPiecesOf(const InventorySnapshot& inventory, const PW::ItemTables& tables, const std::uint32_t handSlot) {
    std::vector<CarriedPieces> carried;
    const auto add = [&](const InventoryRegionSnapshot& region, const std::uint32_t hand) {
        for (const InventorySlotSnapshot& slot : region.slots) {
            if (!slot.item) continue;
            const InventoryItemSnapshot& item = *slot.item;
            const std::uint32_t pieces = PiecesOf(tables, {item.item, item.rounds, item.count.value_or(0), item.holds});
            if (pieces != 0) carried.push_back({item.id, item.item, pieces, item.count.has_value(), hand != 0 && slot.slot == hand});
        }
    };
    if (inventory.own) add(*inventory.own, handSlot);
    for (const InventoryRegionSnapshot& worn : inventory.worn) add(worn, 0);
    for (const InventoryShutSnapshot& shut : inventory.shut) {
        if (!shut.searched) add(shut.region, 0);
    }
    return carried;
}

QuestStatus StatusOf(const Quest& quest, const PlayerSave& save, const std::span<const CarriedPieces> carried, const PW::ItemTables& tables) {
    QuestStatus status{.state = QuestState::Open};
    std::vector<Judged> stashed;
    Walk(save.stash, stashed);
    bool all = true;
    for (const QuestObjective& objective : quest.objectives) {
        QuestCount count;
        for (const CarriedPieces& piece : carried) count.carried += piece.item == objective.item ? piece.pieces : 0;
        for (const Judged& judged : stashed) count.stashed += judged.item == objective.item ? PiecesOf(tables, judged) : 0;
        all = all && count.carried + count.stashed >= objective.count;
        status.have.push_back(count);
    }
    if (const SaveQuest* kept = FindKept(save, quest.id)) {
        status.state = kept->done ? QuestState::Done : all ? QuestState::Ready : QuestState::Accepted;
    } else if (IsLocked(save, quest)) {
        status.state = QuestState::Locked;
    }
    if (status.state == QuestState::Ready) PutTaken(status, quest, save, carried, tables);
    return status;
}

std::optional<QuestRefusal> AcceptQuest(PlayerSave& save, const Quest& quest) {
    if (const SaveQuest* kept = FindKept(save, quest.id)) return kept->done ? QuestRefusal::Done : QuestRefusal::Accepted;
    if (IsLocked(save, quest)) return QuestRefusal::Locked;
    save.quests.push_back(SaveQuest{quest.id, false});
    return std::nullopt;
}

std::optional<QuestRefusal> DeliverQuest(PlayerSave& save, const PW::ItemTables& tables, const Quest& quest, const std::vector<PW::CarriedItem>& brought) {
    const auto kept = std::find_if(save.quests.begin(), save.quests.end(), [&](const SaveQuest& each) { return each.id == quest.id; });
    if (kept == save.quests.end()) return QuestRefusal::NotAccepted;
    if (kept->done) return QuestRefusal::Done;
    std::vector<std::uint32_t> left = AskedFor(quest);
    // What was brought goes first: another of the stash's in its place would not be the one the player was shown.
    std::vector<PW::CarriedItem> over = brought;
    std::vector<StashedItem> stash = save.stash;
    TakeOut(tables, over, quest.objectives, left);
    TakeOut(tables, stash, quest.objectives, left);
    if (!Nothing(left)) return QuestRefusal::Short;
    save.stash = std::move(stash);
    for (const PW::CarriedItem& item : over) AddToStash(save, item);
    for (const PW::QuestReward& given : quest.reward) AddToStash(save, {given.item, {}, given.rounds, given.count});
    kept->done = true;
    return std::nullopt;
}

} // namespace object_fps_pvp::client
