#pragma once

// imgui_tool_window (config/plugins.csv; docs/architecture/target/v2/tools-port-declaration.zh-Hant.md, section 4.2, points
// 5 and 8): what every tool's window repeats, in its document World.
//
// - The camera Dear ImGui is drawn over: 2D, on the main target, order ImguiToolWindowOptions::uiCameraOrder (above the
//   tools' preview cameras, so their render targets are drawn first). It is spawned from the World's allotter in the
//   first frame (Main/First), so the entities a tool spawns never meet a fixed id, and named to world_imgui
//   (ImguiCamera), so another camera on the main target never takes Dear ImGui.
// - DialogTags (Dialogs.hpp): the World's file dialog tags.
// - CloseGuard (CloseGuard.hpp) and the ClosePrompt System (Main/Update, between world_imgui's ImguiBegin and
//   ImguiEnd at their default stages): the prompt before a window with unsaved changes closes. The window Module's
//   own closing is turned off (WindowRequest::closeWhenRequested).
//
// ToolProduct.hpp gives the Product a tool's window runs, these units included. The World needs window, camera,
// transform and world_imgui.

#include <cstdint>
#include <string>
#include <string_view>

#include "engine/orchestration/Plugin.hpp"
#include "engine/orchestration/Setup.hpp"

namespace GYO::Plugins::ImguiToolWindow {

// WorldDescription::options; none given: these.
struct ImguiToolWindowOptions final {
    std::int32_t uiCameraOrder = 1000;
    // What the close prompt says (CloseGuard::Message); empty: CloseGuard's own.
    std::string closeMessage;
};

// The ClosePrompt System, as an order target: a tool's System that writes CloseGuard runs before it, so the prompt
// sees this frame's unsaved state.
struct ClosePromptSystem final {
    static constexpr std::string_view kName = "imgui_tool_window.ClosePrompt";
};

class ImguiToolWindowPlugin final : public Engine::Orchestration::Plugin {
public:
    ImguiToolWindowPlugin() = default;

    void Build(Engine::Orchestration::WorldSetup& setup) override;
};

} // namespace GYO::Plugins::ImguiToolWindow
