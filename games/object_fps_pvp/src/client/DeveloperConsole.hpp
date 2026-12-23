#pragma once

// The developer console (the settings' developer mode; assets/object_fps_pvp/ui/pvp_console.json): ~ while playing opens
// a page over the game that turns each check on or off; ~, Esc or 閉じる closes it. What is on stays on in the game:
//
//   the hit shapes   every other living player's hit shapes in the pose this Client draws it in, and the scene's targets'
//                    boxes. The Match judges a shot on its own poses at the time the shooter saw, so a hit near an edge
//                    may be judged otherwise than the outline says
//   the reachables   the collider of every thing the interaction key can use, as the view's ray meets it
//                    (world::FindInteraction), and the one it would use now in another color
//
// The outlines are seen through the walls, in a multiplayer game too.
//
// Frame World:
//   Main/Update            OpenConsole     Playing -> Console on ~, in the developer mode
//   GamePage.Enter.Console EnterConsole
//   Main/Update            ConsoleActions  the switches: the settings in force, saved at once
//   Main/PostUpdate        ShowOutlines    after this frame's cameras (ClientWorld.cpp)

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

// The things the interaction key can use, of the last picture (a Resource of the Frame World; empty while not shown).
struct ShownReachables final {
    static constexpr bool kInSummary = false;
    std::vector<ReachableSnapshot> things;
};

// An outline's lines in the world and its color.
struct Outline final {
    std::vector<WorldLine> lines;
    GYO::Engine::Render::Color8 color{};
};

// The outlines the settings ask for. bodies: the drawn players' hit shapes; targets: the scene's targets' boxes; focus:
// what the interaction key would use now.
[[nodiscard]] std::vector<Outline> OutlinesOf(const ClientSettings& settings, std::span<const AimShape> bodies, std::span<const OccluderBox> targets,
                                              std::span<const ReachableSnapshot> reachables, std::optional<K::EntityId> focus);

// The game screen's part: the page and its resources (ShowOutlines is ClientWorld.cpp's).
void BuildDeveloperConsole(O::WorldSetup& setup);

} // namespace object_fps_pvp::client
