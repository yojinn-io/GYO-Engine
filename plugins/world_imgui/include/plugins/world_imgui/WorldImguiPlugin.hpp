#pragma once

// world_imgui (docs/architecture/target/v2/tools-port-declaration.zh-Hant.md, section 4.2): Dear ImGui in the World
// the tool's document lives in (source side). It owns this World's ImGui context, feeds it input's and window's data,
// and copies its draw data out at the end of the frame for imgui_render to draw (P4: no picture comes back here).
//
// - ImguiBegin (WorldImguiOptions::schedule / beginStage, Main / PreUpdate, after input's InputSet and window's
//   WindowSet): makes the context
//   current, feeds Dear ImGui this frame's input Messages in the order they happened (keys: letters and digits by the
//   layout's character, the rest by their place, as Dear ImGui's SDL3 backend does; modifiers; mouse buttons, place
//   and wheel; committed text; focus), the display size (the camera's viewport in logical pixels), the clipboard and
//   the frame's real time, then starts Dear ImGui's frame. A tool's widget Systems run after it (Update by default).
// - ImguiEnd (endStage, Main / PostUpdate): draws the input method's composition at Dear ImGui's text cursor (Dear
//   ImGui draws none), ends the frame, copies the draw data into ImguiFrame and keeps Dear ImGui's textures as they
//   stand in ImguiTextureSet (each texture gets a key of its own: SetTexID, then the status OK), writes input's
//   TextInputRequest and window's cursor (WindowRequest::cursorIcon, cursorVisible) when Dear ImGui's wish changes,
//   sends CopyToClipboard, and gives the thread back its previous context.
//
// The context (section 4.2, point 2): made when the World is built and destroyed with it (the ImguiContextOwner
// Resource, bound to the World's thread). Each World has its own; "which context is current" is Dear ImGui's one
// global, made per thread (ImguiConfig.hpp), set by ImguiBegin and given back by ImguiEnd, so two Products in one
// process never see each other's. A tool's widget System runs between the two (any System of Update does).
//
// The camera (point 6, L-8): the UI is drawn over one camera, ImguiCamera's, or by default the active camera on the
// main target with the largest (order, entity) (as world_ui's default camera, Bevy's DefaultUiCamera). With no such
// camera Dear ImGui still runs (its display is the window's logical size, or nothing) and nothing is drawn.
//
// The World needs input, window, camera and world_time (carried by default).

#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "engine/default_fonts/DefaultFonts.hpp"
#include "engine/kernel/Params.hpp"
#include "engine/orchestration/Plugin.hpp"
#include "engine/orchestration/ScheduleSkeleton.hpp"
#include "engine/orchestration/Setup.hpp"
#include "plugins/imgui/ImguiFont.hpp"

namespace GYO::Plugins::WorldImgui {

// The two Systems as order targets, for a tool that orders its own around them.
struct ImguiBeginSystem final {
    static constexpr std::string_view kName = "ImguiBegin";
};
struct ImguiEndSystem final {
    static constexpr std::string_view kName = "ImguiEnd";
};

// The bytes of the engine's fonts after the first (default_fonts' Fonts()), in their order: WorldImguiOptions's
// fallbackFonts by default.
[[nodiscard]] std::vector<std::span<const std::byte>> EngineFallbackFonts();

// WorldDescription::options; none given: these.
struct WorldImguiOptions final {
    std::string schedule = std::string(Engine::Orchestration::DefaultSchedules::frame);
    std::string beginStage = std::string(Engine::Orchestration::DefaultSchedules::preUpdate);
    std::string endStage = std::string(Engine::Orchestration::DefaultSchedules::postUpdate);
    // The font file's bytes, which must outlive the World: the engine's first font (default_fonts' Fonts()[0], BIZ
    // UDPGothic) by default; empty: Dear ImGui's own (Latin only). Bytes that are not a font stop at Dear ImGui's
    // assertion (a programmer error).
    std::span<const std::byte> font = Engine::DefaultFonts::Fonts()[0].bytes;
    // Fonts merged into that one, in this order (Imgui::MergeFontFromBytes): a character the font has no glyph for is
    // drawn from the first of these that has one. Each file's bytes must outlive the World, as font's. By default the
    // engine's other fonts (EngineFallbackFonts: Noto Sans CJK TC).
    std::vector<std::span<const std::byte>> fallbackFonts = EngineFallbackFonts();
    // The size Dear ImGui draws text at, in logical pixels.
    float fontSize = 18.0F;
    // Where Dear ImGui keeps its windows' places (imgui.ini; section 4.2, point 10): the directory given, or core/os's
    // UserDataDirectory(settingsOrganization, settingsApplication) when settingsApplication is not empty. Not kept
    // (Dear ImGui's IniFilename null) when neither is given or the directory cannot be had.
    std::optional<std::string> settingsDirectory;
    std::string settingsOrganization = "GYO";
    std::string settingsApplication;
};

// The camera the UI is drawn over (world_imgui's Resource): nullopt, the default camera (above). Not in the World
// summary (the tool's view, not the document).
struct ImguiCamera final {
    static constexpr bool kInSummary = false;
    std::optional<Kernel::EntityId> camera;
};

class WorldImguiPlugin final : public Engine::Orchestration::Plugin {
public:
    WorldImguiPlugin() = default;

    void Build(Engine::Orchestration::WorldSetup& setup) override;
};

} // namespace GYO::Plugins::WorldImgui
