#pragma once

// The game screen's origin (a Frame World resource, set as the screen is built): which game it is and where it goes back
// to, and the save it plays from.

#include "object_fps_pvp/client/Screens.hpp"
#include "object_fps_pvp/world/Config.hpp"
#include "object_fps_pvp/world/ItemTables.hpp"
#include "object_fps_pvp/world/PvpWorld.hpp"

#include "engine/net/NetService.hpp"

#include <cstdint>
#include <memory>
#include <optional>
#include <string>

namespace object_fps_pvp::client {

// Which game the screen is and where it goes back to: the Gateway's room the lobby leaves (multiplayer), the player's
// save and whether the rules it plays take the carried items from it (sim::EntryRules); multiplayer's hand-in: its seconds
// (client.json's hand_in), the user it plays as, the Gateway it came through and how long the Match keeps a seat by the
// rules it plays (sim::SeatRules: the save's entry); the leave's and the reconnection's seconds (client.json's reconnect), the
// ResumeMatch whose attempt the game is (none: a game entered), and where the Client would have started
// (ClientStart::afterSplash: a ResumeMatch begun at the start goes on there).
struct GameOrigin final {
    static constexpr bool kInSummary = false;
    Screen screen = Screen::MultiGame;
    std::uint64_t room = 0;
    std::string savePath;
    // Whether the game takes the carried items from the save (the stage's entry rules), and so writes back what the
    // player has when it ends: not, it hands in nothing and writes nothing (a stash chest there only shows the stash).
    bool takesCarried = false;
    // Whether it is in the player's record (world::CountsInRecord). Multiplayer: of the stage played (EntryLeg::counted, noted
    // as the leg is reached: what is written later may come once the player is on another).
    bool counts = false;
    std::string expedition;  // the screen's (ScreenChange::expedition): the single player's room comes back to it
    std::size_t leg = 0;     // single player: the leg of that expedition (ScreenChange::leg)
    bool afterMulti = false;  // single player: come from a multiplayer game (ScreenChange::afterMulti)
    std::optional<GYO::Engine::Net::NetConnectTarget> connect;  // the screen's (ScreenChange::connect): the game again on another arena
    std::shared_ptr<const world::GameContent> game;  // the arenas and team rules this Client has
    world::HandInSeconds handIn;
    std::uint64_t user = 0;
    std::string gateway;
    std::optional<double> holdSeconds;
    // Whether the team goes on together after a round (sim::AfterExtractRules::Waits): a player cut off with nothing in the
    // save joins the Match again too.
    bool staysTogether = false;
    world::ReconnectSeconds reconnect;
    std::optional<ResumeState> resume;
    ScreenChange afterStart;
};

// The items as this Client's content has them: what the save is changed by, also once the game's World is gone.
[[nodiscard]] inline world::ItemTables ItemTablesOf(const GameOrigin& origin) { return {origin.game->weapons, origin.game->items}; }

// Where the game was entered from, and a single player's way out leads: the lobby (a multiplayer game, or a single player's
// after one), or the single player's room.
[[nodiscard]] inline Screen EntranceOf(const GameOrigin& origin) {
    return origin.screen == Screen::MultiGame || origin.afterMulti ? Screen::Lobby : Screen::SoloRoom;
}

} // namespace object_fps_pvp::client
