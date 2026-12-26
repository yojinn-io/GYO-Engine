#pragma once

// sprite_render (docs/architecture/target/v2/render.zh-Hant.md, section 7; Bevy's bevy_sprite_render): the 2D items of
// the render World (with extractFrom; render_world and camera_render before it).
//
// - ExtractSprites2d, in render_world's extract schedule: rebuilds render's Extracted2dItems from the source World's
//   Sprites and Shape2ds that have a GlobalTransform (RenderLayers: layer 0 when none), and makes the textures of
//   their images through render_world's RenderImages and RenderTextures (an image asset not loaded yet: the item is
//   skipped this frame).
// - Queue2dPasses, in SpriteRenderOptions::schedule / stage (Main / Update): puts each extracted 2D camera's Queue2d
//   pass in the Transparent phase of its slot of CameraPasses (Bevy's Transparent2d); camera_render composes them
//   (before render_world's Submit stage).
//
// The source World needs transform and world_render (else R-E4); an image asset is read through the source's
// AssetView (world_asset), so a handle loaded in the source this frame is drawn this frame.

#include <string>
#include <string_view>

#include "engine/orchestration/Module.hpp"
#include "engine/orchestration/ScheduleSkeleton.hpp"
#include "engine/orchestration/Setup.hpp"

namespace GYO::Engine::SpriteRender {

// The System that queues the 2D passes, as an order target: a System that puts a pass before the pipelines' runs
// before it.
struct Queue2dPassesSystem final {
    static constexpr std::string_view kName = "Queue2dPasses";
};

// Where Queue2dPasses runs (WorldDescription::options; none given: the default skeleton).
struct SpriteRenderOptions final {
    std::string schedule = std::string(Orchestration::DefaultSchedules::frame);
    std::string stage = std::string(Orchestration::DefaultSchedules::update);
};

class SpriteRenderModule final : public Orchestration::Module {
public:
    SpriteRenderModule() = default;

    void Build(Orchestration::WorldSetup& setup) override;
};

} // namespace GYO::Engine::SpriteRender
