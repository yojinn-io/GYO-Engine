#include "object_fps_pvp/client/Basket.hpp"

#include <algorithm>
#include <utility>

namespace object_fps_pvp::client {

namespace {

std::uint32_t MissingOf(const QuestObjective& objective, const Basket& basket) {
    const std::uint64_t in = PiecesOf(basket, objective.item);
    return in < objective.count ? objective.count - static_cast<std::uint32_t>(in) : 0;
}

} // namespace

std::uint32_t PutIn(Basket& basket, const Quest& quest, const std::span<const QuestPiece> there, const QuestPiece& shown, const std::uint32_t wanted) {
    const QuestPiece* now = FindPiece(there, shown);
    if (now == nullptr) return 0;
    const auto objective = std::ranges::find(quest.objectives, now->item, &QuestObjective::item);
    if (objective == quest.objectives.end()) return 0;
    // The authority refuses an item named twice, so what is in the basket already grows.
    const auto in = std::ranges::find_if(basket, [&](const QuestPiece& entry) { return entry.from == now->from && entry.at == now->at; });
    const std::uint32_t before = in != basket.end() ? in->pieces : 0;
    const std::uint32_t left = now->pieces > before ? now->pieces - before : 0;
    const std::uint32_t put = std::min({wanted, left, MissingOf(*objective, basket)});
    if (put == 0) return 0;
    if (in != basket.end()) {
        in->pieces += put;
    } else {
        basket.push_back(*now);
        basket.back().pieces = put;
    }
    return put;
}

bool Refresh(Basket& basket, const std::span<const QuestPiece> there) {
    Basket kept;
    for (const QuestPiece& entry : basket) {
        const QuestPiece* now = FindPiece(there, entry);
        if (now == nullptr || now->pieces < entry.pieces) continue;
        kept.push_back(*now);
        kept.back().pieces = entry.pieces;
    }
    const bool changed = kept.size() != basket.size();
    basket = std::move(kept);
    return changed;
}

std::vector<std::uint32_t> Missing(const Quest& quest, const Basket& basket) {
    std::vector<std::uint32_t> missing;
    for (const QuestObjective& objective : quest.objectives) missing.push_back(MissingOf(objective, basket));
    return missing;
}

BasketParts PartsOf(const Basket& basket) {
    BasketParts parts;
    for (const QuestPiece& piece : basket) {
        if (piece.from == PieceFrom::Carried) parts.carried.push_back({piece.at, piece.stacks ? piece.pieces : 0});
        else parts.stashed.push_back(piece);
    }
    return parts;
}

} // namespace object_fps_pvp::client
