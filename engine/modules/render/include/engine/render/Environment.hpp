#pragma once

// A camera's sky and environment light as the render World takes them (C declaration 4.3 points 1 to 4; Design
// Invariant RD-29): its Skybox's and EnvironmentMapLight's pictures made cube textures (RenderImages, CubeOf), which
// camera_render's extract puts on the ExtractedCamera; Queue3d makes the pass's sky of the first (PassSkybox),
// ViewLightingOf hands the second to the lit materials (ViewEnvironment).

#include <optional>

#include "engine/render/Drawables.hpp"
#include "engine/render/Pipeline2d.hpp"
#include "engine/render/RenderCommands.hpp"
#include "engine/render/RenderTextures.hpp"
#include "engine/world_asset/AssetView.hpp"

namespace GYO::Engine::Render {

// The cube texture of a picture (sampled linearly with its levels; an image of bytes decoded from sRGB, a sky's colours
// as a PNG holds them), made on textures the first time; nullopt: no picture, a picture not loaded yet, or one that is
// not a cube (refused: RenderImages counts it). levels: the cube's levels.
[[nodiscard]] std::optional<TextureId> CubeTextureOf(const ImageRef& image, const WorldAsset::AssetView* view, RenderImages& images,
                                                     RenderTextures& textures, std::uint32_t& levels);

// A Skybox as extracted: its cube's texture, brightness and rotation; nullopt as CubeTextureOf.
[[nodiscard]] std::optional<CameraSkybox> SkyboxOf(const Skybox& skybox, const WorldAsset::AssetView* view, RenderImages& images,
                                                   RenderTextures& textures);

// An EnvironmentMapLight as the lit materials take it: both cubes' textures, the specular cube's levels, its intensity
// and the inverse of its rotation; nullopt when either cube is not there (CubeTextureOf): no environment light.
[[nodiscard]] std::optional<ViewEnvironment> EnvironmentOf(const EnvironmentMapLight& light, const WorldAsset::AssetView* view,
                                                           RenderImages& images, RenderTextures& textures);

} // namespace GYO::Engine::Render
