#pragma once

// The player's quests during a game (quest-board declaration 4.6), what the board's page asks for. They are in the save as
// the stash is, and change as it does (OwnStash: a single player's in memory until the file is written whole).
//
// A delivery whose items are all in the stash is one change of the save. One that takes what the player carries asks it out
// of the World first, as a put-away that says which quest it is for; TakeStashAnswers delivers it once that is answered.

#include "client/ClientExchange.hpp"
#include "client/OwnStash.hpp"
#include "object_fps_pvp/client/Quests.hpp"
#include "object_fps_pvp/present/UiLines.hpp"
#include "object_fps_pvp/world/ItemTables.hpp"

#include <optional>
#include <span>
#include <string>

namespace object_fps_pvp::client {

// The quest accepted. The player's words for why the save did not take it (empty: accepted, or it could not be by now, as
// StatusOf of own.save says).
[[nodiscard]] std::string AcceptOwnQuest(OwnStash& own, const present::UiLines& lines, const Quest& quest);

// refused: the player's words for why nothing was asked or changed. delivered: over at once. Neither: it is asked of the
// World and answers will have it (OwnStash::answers), or it is not to be delivered now, as StatusOf says or as something asked waits: what
// that brings back or takes would change what is delivered.
struct DeliveryAsked final {
    std::string refused;
    bool delivered = false;
};
// carried: what the player carries as the picture has it. Not for a stage that takes nothing of the save
// (GameOrigin::takesCarried): what is carried there is not the save's to give.
[[nodiscard]] DeliveryAsked AskDelivery(OwnStash& own, const ClientView& view, const present::UiLines& lines, const world::ItemTables& tables,
                                        const Quest& quest, std::span<const CarriedPieces> carried);
// The delivery asked and not over (none: none is).
[[nodiscard]] std::optional<AskedDelivery> WaitingDelivery(const OwnStash& own);

} // namespace object_fps_pvp::client
