#pragma once

// imgui_render (docs/architecture/target/v2/tools-port-declaration.zh-Hant.md, section 4.2): Dear ImGui's draw data in
// the render World (with extractFrom the World world_imgui is in; render_world and camera_render before it). It
// never touches Dear ImGui's context: it reads world_imgui's ImguiFrame and ImguiTextureSet, plain data, through the
// Extract.
//
// - ExtractImgui, in render_world's extract schedule: copies the source's ImguiFrame into ExtractedImgui and brings
//   the RenderTextures it made for Dear ImGui's textures up to the set's revisions (a new key is made whole, a known
//   one gets the regions changed since the revision it has, or all of it when those are no longer kept, a key gone is
//   let go), keeping which TextureId each key got (ImguiTextures; another context, as after the source World is
//   replaced, lets the old ones go). Seeing the same set twice asks nothing more.
// - QueueImgui, in ImguiRenderOptions::schedule / stage (Main / PostUpdate, before camera_render's
//   ComposeCameraPasses): one Pass2D over the one camera the frame names (ImguiFrame::camera; none: nothing), in the
//   Overlay phase of that camera's slot of CameraPasses, so the UI lies over what the camera drew. Its view is the
//   display Dear ImGui laid the UI out in (ImguiFrame::displaySize); vertices, indices and draws as Dear ImGui made
//   them.
//   A draw's texture: one of Dear ImGui's own by its key, a render target of the source (ImguiTargetTexture) by
//   render's TargetTextures; one that names nothing live (a target let go, not made yet) is left out.

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "engine/orchestration/Plugin.hpp"
#include "engine/orchestration/ScheduleSkeleton.hpp"
#include "engine/orchestration/Setup.hpp"
#include "engine/render/RenderTextures.hpp"
#include "plugins/imgui/ImguiFrame.hpp"

namespace GYO::Plugins::ImguiRender {

// imgui_render's Resource: this frame's draw data, as extracted. Not in the World summary (render state).
struct ExtractedImgui final {
    static constexpr bool kInSummary = false;
    Imgui::ImguiFrame frame;
};

// imgui_render's Resource: the TextureId each of Dear ImGui's textures got, the revision it holds, and which context
// they are of. Not in the World summary (render state).
struct ImguiTextures final {
    static constexpr bool kInSummary = false;
    struct Made final {
        std::uint64_t key = 0;
        Engine::Render::TextureId texture{};
        std::uint32_t width = 0;
        std::uint32_t height = 0;
        std::uint64_t revision = 0;
    };
    std::uint64_t context = 0;
    std::vector<Made> made;

    // The texture made for a key; nullopt: none.
    [[nodiscard]] std::optional<Engine::Render::TextureId> Find(std::uint64_t key) const noexcept;
};

// Where QueueImgui runs (WorldDescription::options; none given: the default skeleton).
struct ImguiRenderOptions final {
    std::string schedule = std::string(Engine::Orchestration::DefaultSchedules::frame);
    std::string stage = std::string(Engine::Orchestration::DefaultSchedules::postUpdate);
};

class ImguiRenderPlugin final : public Engine::Orchestration::Plugin {
public:
    ImguiRenderPlugin() = default;

    void Build(Engine::Orchestration::WorldSetup& setup) override;
};

} // namespace GYO::Plugins::ImguiRender
