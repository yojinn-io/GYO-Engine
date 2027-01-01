#include "client/OwnQuests.hpp"

#include "object_fps_pvp/client/InventoryView.hpp"
#include "object_fps_pvp/world/ItemRequests.hpp"

#include <algorithm>
#include <iterator>
#include <optional>
#include <utility>
#include <vector>

namespace object_fps_pvp::client {

namespace PW = object_fps_pvp::world;

using present::UiLine;

namespace {

DeliveryAsked Refused(std::string why) { return {DeliveryStep::Refused, std::move(why)}; }

} // namespace

std::string AcceptOwnQuest(OwnStash& own, const present::UiLines& lines, const Quest& quest) {
    // A save that was never read is not written over with what is in memory: accepted there, it would be lost unsaid.
    if (own.inMemory && !own.read) return present::Tell(lines, UiLine::StashUnsettled);
    const auto changed = ChangeOwn(own, [&](PlayerSave& save) { return !AcceptQuest(save, quest); });
    return changed ? std::string() : SaveText(lines, changed.error());
}

DeliveryAsked AskDelivery(OwnStash& own, const ClientView& view, const present::UiLines& lines, const PW::ItemTables& tables, const Quest& quest,
                          Basket& basket, const std::span<const QuestPiece> carried) {
    if (own.requests->Waiting()) return {};
    if (const auto now = ReadOwn(own); !now) return Refused(SaveText(lines, now.error()));
    // As for a put-away (AskPutAway), also when all of it is in the stash: a delivery is one thing to the player.
    if (!own.read || Unsettled(own.save)) return Refused(present::Tell(lines, UiLine::StashUnsettled));
    std::vector<QuestPiece> there(carried.begin(), carried.end());
    std::ranges::move(StashedPiecesOf(own.save.stash, tables), std::back_inserter(there));
    if (Refresh(basket, there)) return {DeliveryStep::Changed};
    QuestStatus status = StatusOf(quest, own.save, carried, tables);
    if (status.state != QuestState::Ready || !JustFills(quest, basket)) return {};
    BasketParts parts = PartsOf(basket);
    if (parts.carried.size() > PW::kMaxItemParts) return Refused(present::Tell(lines, UiLine::RefusalBadCount));
    if (!parts.carried.empty()) {
        std::string why = AskPutAway(own, view, lines, std::move(parts.carried), AskedDelivery{quest.id, std::move(status.have), std::move(parts.stashed)});
        return why.empty() ? DeliveryAsked{DeliveryStep::Asked} : Refused(std::move(why));
    }
    std::optional<QuestRefusal> refused;
    const auto changed = ChangeOwn(own, [&](PlayerSave& save) {
        refused = DeliverQuest(save, tables, quest, {}, parts.stashed);
        return !refused;
    });
    if (!changed) return Refused(SaveText(lines, changed.error()));
    return {refused ? DeliveryStep::Nothing : DeliveryStep::Delivered};
}

} // namespace object_fps_pvp::client
