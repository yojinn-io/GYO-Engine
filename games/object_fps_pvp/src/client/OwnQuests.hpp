#pragma once

// The player's quests during a game (quest-board declaration 4.6), what the board's page asks for. They are in the save as
// the stash is, and change as it does (OwnStash: a single player's in memory until the file is written whole).
//
// A delivery whose items are all in the stash is one change of the save. One that takes what the player carries asks it out
// of the World first, as a put-away that says which quest it is for; TakeStashAnswers delivers it once that is answered.

#include "client/ClientExchange.hpp"
#include "client/OwnStash.hpp"
#include "object_fps_pvp/client/Basket.hpp"
#include "object_fps_pvp/client/Quests.hpp"
#include "object_fps_pvp/present/UiLines.hpp"
#include "object_fps_pvp/world/ItemTables.hpp"

#include <cstdint>
#include <span>
#include <string>

namespace object_fps_pvp::client {

// The quest accepted. The player's words for why the save did not take it (empty: accepted, or it could not be by now, as
// StatusOf of own.save says).
[[nodiscard]] std::string AcceptOwnQuest(OwnStash& own, const present::UiLines& lines, const Quest& quest);

enum class DeliveryStep : std::uint8_t {
    // Not to be delivered now: the basket is not just what the quest asks for, the quest is not accepted or done, or something
    // asked waits, which would change what the basket says of the stash.
    Nothing = 1,
    Refused,    // nothing asked or changed; why has the player's words for it
    Changed,    // the same: something in the basket was not there as it was, and is out of it now
    Asked,      // of the World; answers will have it (OwnStash::answers)
    Delivered,  // over at once
};
struct DeliveryAsked final {
    DeliveryStep step = DeliveryStep::Nothing;
    std::string why{};
};
// The basket given for the quest. carried: what the player carries as the picture has it. Not for a stage that takes nothing
// of the save (GameOrigin::takesCarried): what is carried there is not the save's to give.
[[nodiscard]] DeliveryAsked AskDelivery(OwnStash& own, const ClientView& view, const present::UiLines& lines, const world::ItemTables& tables,
                                        const Quest& quest, Basket& basket, std::span<const QuestPiece> carried);

} // namespace object_fps_pvp::client
