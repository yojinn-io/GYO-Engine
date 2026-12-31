#pragma once

// The developer console (the settings' developer mode; assets/object_fps_pvp/ui/pvp_console.json): the key left of 1
// while playing opens a command line over the game (Console.hpp has its names and their running); the same key or Esc
// closes it. What is turned on stays on in the game:
//
//   show_hitboxes   every other living player's and every living monster's hit shapes in the pose this Client draws it in,
//                   and the scene's targets' boxes. The Match judges a shot on its own poses at the time the shooter saw, so a hit near an edge
//                   may be judged otherwise than the outline says
//   show_usables    the collider of every thing the interaction key can use, as the view's ray meets it
//                   (world::FindInteraction), and the one it would use now in another color
//
// The outlines are seen through the walls, in a multiplayer game too, while DeveloperRights lets them be.
//
// The console keeps its own line and reads input's Messages (Doom 3's console has its own idEditField): ui's text_field
// starts an edit on Enter and ends it as it is submitted, and what it holds is world_ui's to write.
//
// Frame World:
//   Main/Update            OpenConsole     Playing -> Console on the key, in the developer mode
//   GamePage.Enter.Console EnterConsole    the page, and the backend's text input on
//   Main/Update            TypeInConsole   the keys and the text; a line run changes the settings in force, saved at once
//   Main/Update            SayNothingToShow  after it: a check just turned on with nothing to outline says so
//   GamePage.Exit.Console  StopTyping, ExitConsole
//   Main/PostUpdate        ShowOutlines    after this frame's cameras (ClientWorld.cpp)

#include "object_fps_pvp/client/Console.hpp"
#include "object_fps_pvp/client/Overhead.hpp"
#include "object_fps_pvp/client/WireShapes.hpp"

#include "client/ClientExchange.hpp"

#include "engine/input/Input.hpp"
#include "engine/kernel/Kernel.hpp"
#include "engine/orchestration/Orchestration.hpp"
#include "engine/render/RenderCommands.hpp"

#include <optional>
#include <span>
#include <vector>

namespace object_fps_pvp::client {

// The key left of 1 (the user's decision, 2026-12-23), by its place: ~ on a US keyboard, whatever the layout prints on it.
inline constexpr GYO::Engine::Input::KeyCode kConsoleKey = GYO::Engine::Input::KeyCode::Backquote;

// The things the interaction key can use, of the last picture (a Resource of the Frame World; none while not gathered:
// the check off, or on and the Sim World not yet there).
struct ShownInteractables final {
    static constexpr bool kInSummary = false;
    std::optional<std::vector<InteractableSnapshot>> things;
};

// An outline's lines in the world and its color.
struct Outline final {
    std::vector<WorldLine> lines;
    GYO::Engine::Render::Color8 color{};
};

// The outlines the settings ask for and the rights let be. bodies: the drawn players' hit shapes; targets: the scene's targets' boxes; focus:
// what the interaction key would use now.
[[nodiscard]] std::vector<Outline> OutlinesOf(const ClientSettings& settings, const DeveloperRights& rights, std::span<const AimShape> bodies,
                                              std::span<const OccluderBox> targets, std::span<const InteractableSnapshot> interactables,
                                              std::optional<K::EntityId> focus);

// The game screen's part: the page and its resources (ShowOutlines is ClientWorld.cpp's).
void BuildDeveloperConsole(O::WorldSetup& setup);

} // namespace object_fps_pvp::client
