#pragma once

// A camera's sky and environment light as the render World takes them (C declaration 4.3 points 1 to 4; Design
// Invariant RD-29): its Skybox's and EnvironmentMapLight's pictures made cube textures (RenderImages, CubeOf), which
// mesh_render's extract puts on the ExtractedCamera; Queue3d makes the pass's sky of the first (PassSkybox),
// ViewLightingOf hands the second to the lit materials (ViewEnvironment). Each picture is sampled linearly with its
// levels; an image of bytes decoded from sRGB (a sky's colours as a PNG holds them). A picture not loaded yet, or not a
// cube (refused: RenderImages counts it), is none this frame.

#include <optional>

#include "engine/render/Drawables.hpp"
#include "engine/render/Pipeline2d.hpp"
#include "engine/render/RenderCommands.hpp"
#include "engine/render/RenderTextures.hpp"
#include "engine/world_asset/AssetView.hpp"

namespace GYO::Engine::Render {

// A Skybox as extracted: its cube's texture, brightness and the inverse of its rotation; nullopt: no cube this frame.
[[nodiscard]] std::optional<CameraSkybox> SkyboxOf(const Skybox& skybox, const WorldAsset::AssetView* view, RenderImages& images,
                                                   RenderTextures& textures);

// An EnvironmentMapLight as the lit materials take it: both cubes' textures, the specular cube's levels, its intensity
// and the inverse of its rotation; nullopt when either cube is not there this frame: no environment light.
[[nodiscard]] std::optional<ViewEnvironment> EnvironmentOf(const EnvironmentMapLight& light, const WorldAsset::AssetView* view,
                                                           RenderImages& images, RenderTextures& textures);

} // namespace GYO::Engine::Render
