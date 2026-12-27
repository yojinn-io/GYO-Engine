#pragma once

// The settings page (settings-page declaration section 4; assets/object_fps_pvp/ui/pvp_settings.json), the same one over
// the main menu and over a game's pause: three tabs over one set of rows. What a tab's rows are, how each is said and
// changed, is one table (SettingsPage.cpp); the document knows only rows.
//
// A choice starts from the settings in force and is in force, and saved, once 適用 is pressed; leaving drops the rest.
//
// The screen's World registers it for the page that shows it (BuildSettingsPage) and puts its resource (PlaceSettingsPage).
// On that page:
//   Enter        EnterSettings     the choice from the settings in force, and the page's root
//   Main/Update  CloseUnshown      a document that cannot be shown closes the page: the player must not be stuck on it
//                SettingsActions   the page's buttons and sliders; Q and E turn the tab, left and right the focused row
//   Exit         ExitSettings
// The page does not know what is under it: it says it is to close (SettingsPage::closing), and the screen's own System,
// after SettingsActions, asks for the page it goes back to.

#include "object_fps_pvp/client/Settings.hpp"

#include "engine/asset/Handle.hpp"
#include "engine/kernel/Kernel.hpp"
#include "engine/orchestration/Orchestration.hpp"
#include "engine/ui/UiAsset.hpp"

#include <cstdint>
#include <string>
#include <string_view>

namespace object_fps_pvp::client {

enum class SettingsTab : std::uint8_t { Display, Sound, Controls };

struct SettingsPage final {
    static constexpr bool kInSummary = false;
    // Held for the screen, so the page finds it loaded.
    GYO::Engine::Asset::Handle<GYO::Engine::Ui::UiAsset> document;
    // The entity the page's root goes on, and the camera it is drawn over.
    GYO::Kernel::EntityId root = 0;
    GYO::Kernel::EntityId camera = 0;
    // Over a game the game shows beside the page.
    bool overGame = false;
    // What it says once the developer mode was turned on (DeveloperModeNote; empty: nothing more).
    std::string developerNote;

    // What the player is choosing, and where.
    ClientSettings edited;
    SettingsTab tab = SettingsTab::Display;
    std::string status;
    bool closing = false;
    // Why the page could not be shown; empty: it was the player who closed it.
    std::string problem;
};

struct SettingsActionsSystem final {
    static constexpr std::string_view kName = "object_fps_pvp.SettingsActions";
};

// enter, exit: the schedules of the state that shows the page; shown: in that state.
void BuildSettingsPage(GYO::Engine::Orchestration::WorldSetup& setup, std::string enter, std::string exit, const GYO::Kernel::ConditionRef& shown);
void PlaceSettingsPage(GYO::Kernel::World& world, GYO::Kernel::EntityId root, GYO::Kernel::EntityId camera, bool overGame, std::string developerNote);

} // namespace object_fps_pvp::client
