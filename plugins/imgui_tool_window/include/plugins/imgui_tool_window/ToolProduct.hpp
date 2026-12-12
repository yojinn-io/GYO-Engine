#pragma once

// The Product of a tool's window (imgui_tool_window, docs/architecture/target/v2/tools-port-declaration.zh-Hant.md, section
// 4.2, point 5): a document World with Dear ImGui and imgui_tool_window, and a render World extracting it. Its backend is the
// caller's: without backend units the Product runs headless, frame by frame (a test).

#include <functional>
#include <string>
#include <string_view>
#include <vector>

#include "engine/math/linear/VecInt.hpp"
#include "engine/orchestration/Product.hpp"
#include "engine/orchestration/Setup.hpp"

namespace GYO::Plugins::ImguiToolWindow {

inline constexpr std::string_view kDocumentWorld = "Document";
inline constexpr std::string_view kRenderWorld = "Render";

struct ToolProductOptions final {
    std::string name;
    std::string title;
    Engine::Math::Vec2i size{1280, 800};
    // world_imgui keeps imgui.ini under the user's data directory for this name (WorldImguiOptions).
    std::string settingsApplication;
    // What the close prompt says (ImguiToolWindowOptions::closeMessage).
    std::string closeMessage;
    // Units after the tool window's own, in each World.
    std::vector<std::string> documentUnits;
    std::vector<std::string> renderUnits;
    // The backend: the window's unit in the document World (sdl_window) and the GPU's in the render World
    // (sdl_gpu); none: headless.
    std::vector<std::string> documentBackend;
    std::vector<std::string> renderBackend;
    // The tool's own Systems and Resources, run after the units' Builds (WorldDescription::build).
    std::function<void(Engine::Orchestration::WorldSetup&)> documentBuild;
    std::function<void(Engine::Orchestration::WorldSetup&)> renderBuild;
};

// Two Worlds:
// - kDocumentWorld: entity_ids, world_time, transform, camera, input, window, window_camera, world_render,
//   world_imgui, imgui_tool_window, documentUnits, documentBackend.
// - kRenderWorld, extracting kDocumentWorld: entity_ids, render_world, camera_render, imgui_render, renderUnits,
//   renderBackend.
[[nodiscard]] Engine::Orchestration::ProductDescription DescribeToolProduct(const ToolProductOptions& options);

} // namespace GYO::Plugins::ImguiToolWindow
