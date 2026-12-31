#include "client/OwnQuests.hpp"

#include "object_fps_pvp/client/InventoryView.hpp"
#include "object_fps_pvp/world/ItemRequests.hpp"

#include <optional>
#include <utility>

namespace object_fps_pvp::client {

namespace PW = object_fps_pvp::world;

using present::UiLine;

std::string AcceptOwnQuest(OwnStash& own, const present::UiLines& lines, const Quest& quest) {
    // A save that was never read is not written over with what is in memory: accepted there, it would be lost unsaid.
    if (own.inMemory && !own.read) return present::Tell(lines, UiLine::StashUnsettled);
    const auto changed = ChangeOwn(own, [&](PlayerSave& save) { return !AcceptQuest(save, quest); });
    return changed ? std::string() : SaveText(lines, changed.error());
}

DeliveryAsked AskDelivery(OwnStash& own, const ClientView& view, const present::UiLines& lines, const PW::ItemTables& tables, const Quest& quest,
                          const std::span<const CarriedPieces> carried) {
    if (own.requests->Waiting()) return {};
    if (const auto now = ReadOwn(own); !now) return {.refused = SaveText(lines, now.error())};
    // As for a put-away (AskPutAway), also when all of it is in the stash: a delivery is one thing to the player.
    if (!own.read || Unsettled(own.save)) return {.refused = present::Tell(lines, UiLine::StashUnsettled)};
    QuestStatus status = StatusOf(quest, own.save, carried, tables);
    if (status.state != QuestState::Ready) return {};
    if (status.takesCarried.size() > PW::kMaxItemParts) return {.refused = present::Tell(lines, UiLine::RefusalBadCount)};
    if (!status.takesCarried.empty()) {
        return {.refused = AskPutAway(own, view, lines, std::move(status.takesCarried), AskedDelivery{quest.id, std::move(status.have)})};
    }
    std::optional<QuestRefusal> refused;
    const auto changed = ChangeOwn(own, [&](PlayerSave& save) {
        refused = DeliverQuest(save, tables, quest, {});
        return !refused;
    });
    if (!changed) return {.refused = SaveText(lines, changed.error())};
    return {.delivered = !refused};
}

std::optional<AskedDelivery> WaitingDelivery(const OwnStash& own) {
    for (StashAsked& asked : own.requests->All()) {
        if (asked.delivery) return std::move(asked.delivery);
    }
    return std::nullopt;
}

} // namespace object_fps_pvp::client
