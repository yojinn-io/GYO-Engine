#pragma once

// The pages inside one screen (game-flow declaration 3.7): a state of the Engine's state_machine Module per screen that
// has more than one page (Bevy's States). Each value has its enter and exit schedule: entering a page puts its UI root,
// leaving takes it away; the Systems of a page run on InState<page>; a page asks for another with a request. Changing
// screen is not a page: it replaces the World (Screens.hpp).

#include "engine/state_machine/Conditions.hpp"
#include "engine/state_machine/StateMachine.hpp"
#include "engine/state_machine/Traits.hpp"

#include <array>
#include <cstdint>
#include <optional>
#include <string_view>

namespace object_fps_pvp::client {

// The main menu's pages: the menu, the settings.
enum class MenuPage : std::uint8_t { Main, Settings };
// The game screen's overlay: the loading screen until ready and started, then nothing (the game), or the pause while the
// pointer is the player's; Leaving: a multiplayer game's leave, confirmed and under way (disconnect-keep-seat
// declaration 4.11); Talk and Shop: a merchant's talk and its shop (merchant declaration 4.1); Stash: the stash page
// (safehouse phase 1 declaration section 4); Quests: the player's quests, opened at a board (client/QuestScreen.hpp); Inventory: the own player's inventory, opened by Tab while playing
// (inventory-i4-ui declaration 4.1); Round: the box of the round a single player came back from, between the loading
// screen and the game (client/RoundPage.hpp); Waiting: the player's round is settled and the others' are not
// (client/WaitingPage.hpp), WaitingLeave: its leave, being confirmed; Console: the developer mode's, opened by its key while playing
// (client/DeveloperConsole.hpp); Settings: the settings page, opened from the pause and back to it
// (client/SettingsPage.hpp); TimeUp: the time limit reached under a sky that shows it (client/TimeUpPage.hpp).
enum class GamePage : std::uint8_t { Loading, Playing, Paused, Leaving, Talk, Shop, Stash, Quests, Inventory, Round, Waiting, WaitingLeave, Console, Settings, TimeUp };

// The pages the own player's departure closes (a visit opened from the game: the merchant's talk and shop, the stash, the
// quests;
// cutscene product-deploy-shot; the inventory and the console): the game goes back to Playing (DeparturePhase::pageToClose).
[[nodiscard]] constexpr bool ClosesOnDeparture(const GamePage page) noexcept {
    return page == GamePage::Talk || page == GamePage::Shop || page == GamePage::Stash || page == GamePage::Quests ||
           page == GamePage::Inventory || page == GamePage::Console;
}

// The pages that ask whether to leave a multiplayer game: the screen is the player's until it is answered.
[[nodiscard]] constexpr bool ConfirmsLeave(const std::optional<GamePage> page) noexcept {
    return page == GamePage::Leaving || page == GamePage::WaitingLeave;
}

// The pages that hold a single player's game: the pause, the settings opened from it, and its time being up.
[[nodiscard]] constexpr bool HoldsSoloGame(const std::optional<GamePage> page) noexcept {
    return page == GamePage::Paused || page == GamePage::Settings || page == GamePage::TimeUp;
}

// The pages with the arena's picture alone, where the player looks round and does nothing else.
[[nodiscard]] constexpr bool OnlyLooks(const std::optional<GamePage> page) noexcept { return page == GamePage::TimeUp; }

} // namespace object_fps_pvp::client

template <>
struct GYO::Engine::StateMachine::StateMachineTraits<object_fps_pvp::client::MenuPage> {
    static constexpr std::string_view name = "MenuPage";
    static constexpr std::array values{ValueName<object_fps_pvp::client::MenuPage>{object_fps_pvp::client::MenuPage::Main, "Main"},
                                       ValueName<object_fps_pvp::client::MenuPage>{object_fps_pvp::client::MenuPage::Settings, "Settings"}};
    static constexpr object_fps_pvp::client::MenuPage initial = object_fps_pvp::client::MenuPage::Main;
};

template <>
struct GYO::Engine::StateMachine::StateMachineTraits<object_fps_pvp::client::GamePage> {
    static constexpr std::string_view name = "GamePage";
    static constexpr std::array values{ValueName<object_fps_pvp::client::GamePage>{object_fps_pvp::client::GamePage::Loading, "Loading"},
                                       ValueName<object_fps_pvp::client::GamePage>{object_fps_pvp::client::GamePage::Playing, "Playing"},
                                       ValueName<object_fps_pvp::client::GamePage>{object_fps_pvp::client::GamePage::Paused, "Paused"},
                                       ValueName<object_fps_pvp::client::GamePage>{object_fps_pvp::client::GamePage::Leaving, "Leaving"},
                                       ValueName<object_fps_pvp::client::GamePage>{object_fps_pvp::client::GamePage::Talk, "Talk"},
                                       ValueName<object_fps_pvp::client::GamePage>{object_fps_pvp::client::GamePage::Shop, "Shop"},
                                       ValueName<object_fps_pvp::client::GamePage>{object_fps_pvp::client::GamePage::Stash, "Stash"},
                                       ValueName<object_fps_pvp::client::GamePage>{object_fps_pvp::client::GamePage::Quests, "Quests"},
                                       ValueName<object_fps_pvp::client::GamePage>{object_fps_pvp::client::GamePage::Inventory, "Inventory"},
                                       ValueName<object_fps_pvp::client::GamePage>{object_fps_pvp::client::GamePage::Round, "Round"},
                                       ValueName<object_fps_pvp::client::GamePage>{object_fps_pvp::client::GamePage::Waiting, "Waiting"},
                                       ValueName<object_fps_pvp::client::GamePage>{object_fps_pvp::client::GamePage::WaitingLeave, "WaitingLeave"},
                                       ValueName<object_fps_pvp::client::GamePage>{object_fps_pvp::client::GamePage::Console, "Console"},
                                       ValueName<object_fps_pvp::client::GamePage>{object_fps_pvp::client::GamePage::Settings, "Settings"},
                                       ValueName<object_fps_pvp::client::GamePage>{object_fps_pvp::client::GamePage::TimeUp, "TimeUp"}};
    static constexpr object_fps_pvp::client::GamePage initial = object_fps_pvp::client::GamePage::Loading;
};

namespace object_fps_pvp::client {

using MenuPageState = GYO::Engine::StateMachine::StateMachine<MenuPage>;
using MenuPageRequest = GYO::Engine::StateMachine::StateMachineRequest<MenuPage>;
using GamePageState = GYO::Engine::StateMachine::StateMachine<GamePage>;
using GamePageRequest = GYO::Engine::StateMachine::StateMachineRequest<GamePage>;

} // namespace object_fps_pvp::client
