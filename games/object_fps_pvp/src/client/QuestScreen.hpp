#pragma once

// The quests' page (quest-board declaration 4.7): E at a quest board while playing opens it (GamePage::Quests), Esc, 閉じる, the
// own player hurt and a teammate's departure close it; the world goes on meanwhile. It is one of two canvases: the list
// (client/QuestView.hpp), and in its place the basket of the quest to be delivered (client/BasketView.hpp). What accepting and
// delivering do: client/OwnQuests.hpp.
//
//   GamePage.Enter.Quests  EnterQuests   the save read again, the first quest of those to do selected
//   Main/Update            CloseQuests   Esc and being hurt
//                          DragBasket    the mouse on the basket's canvas
//                          UseQuests     the keys and the buttons, what came of a delivery, and the page as it is by now
//   GamePage.Exit.Quests   LeaveQuests   what was accepted or delivered goes into the file (AskOwnSave)
//
// While a delivery is on its way the player's slots stay as they were at the press: else a frame would show them taken and the
// quest not done. That the quest waits is the requests' (StashRequests), so a page opened again knows it too.

#include "object_fps_pvp/client/ClientWorld.hpp"

#include "engine/orchestration/Orchestration.hpp"

#include <memory>

namespace object_fps_pvp::client {

void BuildQuestScreen(O::WorldSetup& setup, std::shared_ptr<const PresentationContent> presentation);

} // namespace object_fps_pvp::client
