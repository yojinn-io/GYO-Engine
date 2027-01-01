#include "object_fps_pvp/client/Quests.hpp"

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
std::uint32_t CountFor(const PW::ItemTables& tables, const Judged& judged) {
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

std::uint32_t TakenAt(const std::span<const QuestPiece> taken, const std::uint64_t at) {
    std::uint32_t pieces = 0;
    for (const QuestPiece& piece : taken) pieces += piece.at == at ? piece.pieces : 0;
    return pieces;
}

// Those taken leave the list. at: the next item's, by Walk's order.
template <class Item>
void Remove(std::vector<Item>& items, const std::span<const QuestPiece> taken, std::uint64_t& at) {
    std::vector<Item> kept;
    for (Item& item : items) {
        const std::uint32_t gone = TakenAt(taken, at++);
        Remove(item.contents, taken, at);
        if (gone != 0 && gone == std::max<std::uint32_t>(item.count, 1)) continue;
        item.count -= gone;
        kept.push_back(std::move(item));
    }
    items = std::move(kept);
}

} // namespace

std::vector<QuestPiece> CarriedPiecesOf(const InventorySnapshot& inventory, const PW::ItemTables& tables) {
    std::vector<QuestPiece> carried;
    const auto add = [&](const InventoryRegionSnapshot& region) {
        for (const InventorySlotSnapshot& slot : region.slots) {
            if (!slot.item) continue;
            const InventoryItemSnapshot& item = *slot.item;
            const std::uint32_t pieces = CountFor(tables, {item.item, item.rounds, item.count.value_or(0), item.holds});
            if (pieces != 0) carried.push_back({PieceFrom::Carried, item.id, item.item, item.rounds, pieces, item.count.has_value()});
        }
    };
    if (inventory.own) add(*inventory.own);
    for (const InventoryRegionSnapshot& worn : inventory.worn) add(worn);
    for (const InventoryShutSnapshot& shut : inventory.shut) {
        if (!shut.searched) add(shut.region);
    }
    return carried;
}

std::vector<QuestPiece> StashedPiecesOf(const std::vector<StashedItem>& stash, const PW::ItemTables& tables) {
    std::vector<Judged> all;
    Walk(stash, all);
    std::vector<QuestPiece> stashed;
    for (std::size_t at = 0; at < all.size(); ++at) {
        const std::uint32_t pieces = CountFor(tables, all[at]);
        if (pieces != 0) stashed.push_back({PieceFrom::Stash, at, std::string(all[at].item), all[at].rounds, pieces, all[at].count != 0});
    }
    return stashed;
}

const QuestPiece* FindPiece(const std::span<const QuestPiece> there, const QuestPiece& piece) {
    const auto found = std::ranges::find_if(there, [&](const QuestPiece& now) {
        return now.from == piece.from && now.at == piece.at && now.item == piece.item && (now.from == PieceFrom::Carried || now.rounds == piece.rounds);
    });
    return found == there.end() ? nullptr : &*found;
}

std::uint64_t PiecesOf(const std::span<const QuestPiece> pieces, const std::string_view item) {
    std::uint64_t count = 0;
    for (const QuestPiece& piece : pieces) count += piece.item == item ? piece.pieces : 0;
    return count;
}

QuestStatus StatusOf(const Quest& quest, const PlayerSave& save, const std::span<const QuestPiece> carried, const PW::ItemTables& tables) {
    QuestStatus status{.state = QuestState::Open};
    const std::vector<QuestPiece> stashed = StashedPiecesOf(save.stash, tables);
    bool all = true;
    for (const QuestObjective& objective : quest.objectives) {
        const QuestCount count{PiecesOf(carried, objective.item), PiecesOf(stashed, objective.item)};
        all = all && count.carried + count.stashed >= objective.count;
        status.have.push_back(count);
    }
    if (const SaveQuest* kept = FindKept(save, quest.id)) {
        status.state = kept->done ? QuestState::Done : all ? QuestState::Ready : QuestState::Accepted;
    } else if (IsLocked(save, quest)) {
        status.state = QuestState::Locked;
    }
    return status;
}

std::optional<QuestRefusal> AcceptQuest(PlayerSave& save, const Quest& quest) {
    if (const SaveQuest* kept = FindKept(save, quest.id)) return kept->done ? QuestRefusal::Done : QuestRefusal::Accepted;
    if (IsLocked(save, quest)) return QuestRefusal::Locked;
    save.quests.push_back(SaveQuest{quest.id, false});
    return std::nullopt;
}

bool JustFills(const Quest& quest, const std::span<const QuestPiece> given) {
    const auto asked = [&](const QuestPiece& piece) {
        return piece.pieces != 0 && std::ranges::find(quest.objectives, piece.item, &QuestObjective::item) != quest.objectives.end();
    };
    return std::ranges::all_of(given, asked) &&
           std::ranges::all_of(quest.objectives, [&](const QuestObjective& objective) { return PiecesOf(given, objective.item) == objective.count; });
}

std::optional<QuestRefusal> DeliverQuest(PlayerSave& save, const PW::ItemTables& tables, const Quest& quest, const std::vector<PW::CarriedItem>& brought,
                                         const std::span<const QuestPiece> stashed) {
    const auto kept = std::find_if(save.quests.begin(), save.quests.end(), [&](const SaveQuest& each) { return each.id == quest.id; });
    if (kept == save.quests.end()) return QuestRefusal::NotAccepted;
    if (kept->done) return QuestRefusal::Done;
    // All are judged before one is taken: a container emptied here would otherwise count, and the places after it move.
    std::vector<QuestPiece> given;
    for (const PW::CarriedItem& item : brought) {
        const std::uint32_t pieces = CountFor(tables, {item.item, item.rounds, item.count, !item.contents.empty()});
        given.push_back({.item = item.item, .rounds = item.rounds, .pieces = pieces, .stacks = item.count != 0});
    }
    const std::vector<QuestPiece> there = StashedPiecesOf(save.stash, tables);
    for (const QuestPiece& piece : stashed) {
        const QuestPiece* now = piece.from == PieceFrom::Stash ? FindPiece(there, piece) : nullptr;
        if (now == nullptr || TakenAt(stashed, piece.at) > now->pieces) return QuestRefusal::Unfit;
        given.push_back(piece);
    }
    if (!JustFills(quest, given)) return QuestRefusal::Unfit;
    std::uint64_t first = 0;
    Remove(save.stash, stashed, first);
    for (const PW::QuestReward& reward : quest.reward) AddToStash(save, tables, {reward.item, {}, reward.rounds, reward.count});
    kept->done = true;
    return std::nullopt;
}

} // namespace object_fps_pvp::client
