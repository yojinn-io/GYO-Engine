#pragma once

// The sky of the arena a game screen plays (pvp-map-sky declaration 3.3): its cube is asked for with the game's other
// assets, and the cameras that draw the world get a Skybox. Every leg builds the Frame World anew, so the sky is the
// new arena's without a switch of its own.
//
// Only a camera that clears the colour may have a Skybox: the viewmodel camera draws after the world and clears its
// depth only, so a sky there would cover the whole world. And a Skybox does not look at RenderLayers, so the world
// camera's has no picture until the loading screen covers the game (RevealUnderCover).

#include "object_fps_pvp/present/Skies.hpp"
#include "object_fps_pvp/sim/Arena.hpp"

#include "engine/asset/Handle.hpp"
#include "engine/image/ImageData.hpp"
#include "engine/kernel/Kernel.hpp"
#include "engine/orchestration/Orchestration.hpp"
#include "engine/render/Drawables.hpp"
#include "engine/timeline/Timeline.hpp"
#include "engine/timeline/TimelineLoader.hpp"

#include <optional>
#include <vector>

namespace object_fps_pvp::client {

// The arena's sky (a Resource): its cube, or the material, the looks and the fog of one that changes with the
// round (SkyCourseView.hpp); all empty when it has none. What waits for the game's assets waits for it.
struct ClientSky final {
    static constexpr bool kInSummary = false;
    GYO::Engine::Asset::Handle<GYO::Engine::Image::ImageData> image;
    GYO::Engine::Asset::Handle<GYO::Engine::Render::Material3d> material;
    std::vector<present::SkyLook> course;
    std::vector<present::SkyFog> fog;
    std::optional<present::SkyAfterLimit> afterLimit;
    // Of a sky with a picture too.
    GYO::Engine::Asset::Handle<GYO::Engine::Timeline::Timeline> timeUpShow;
};

// The type (in every screen, with the other Frame types); and the game screen's System, which tells once that the sky did
// not load (the game shows without it): only there PrepareSky puts ClientSky.
void RegisterSkyTypes(GYO::Engine::Orchestration::WorldSetup& setup);
void BuildSkyView(GYO::Engine::Orchestration::WorldSetup& setup);

// In the game screen's prepare: puts ClientSky, the cube or the material asked for, and gives the arena's Skybox whole
// (none: the arena has no sky, and the clear colour shows, or one that changes, which has a box of its own). One that does
// not load is not drawn: the clear colour, too.
[[nodiscard]] std::optional<GYO::Engine::Render::Skybox> PrepareSky(GYO::Kernel::World& world, const sim::ArenaContent& arena,
                                                                    const present::SkySettings& skies);

} // namespace object_fps_pvp::client
