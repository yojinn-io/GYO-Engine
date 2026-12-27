#include "engine/render/Environment.hpp"

#include <utility>
#include <variant>

namespace GYO::Engine::Render {
namespace {

// The cube texture of a picture, made on textures the first time (Environment.hpp); nullopt: none this frame. The key's
// format is the one it is sampled as (ImageKey): decoded, which TextureFormatOf makes the picture's own for half floats.
std::optional<TextureId> CubeTextureOf(const ImageRef& image, const WorldAsset::AssetView* view, RenderImages& images,
                                       RenderTextures& textures) {
    if (std::holds_alternative<std::monostate>(image)) return std::nullopt;
    ResolvedImage resolved = ResolveImage(image, TextureFilter::Linear, view);
    if (std::holds_alternative<Camera::CameraTarget>(image)) {
        images.Refuse(resolved.key, "a camera's picture as a sky or an environment's light: it is a plane, not a cube");
        return std::nullopt;
    }
    resolved.key.format = TextureFormat::Rgba8UnormSrgb;
    resolved.key.shape = TextureShape::Cube;
    Math::Vec2 size;
    return images.Use(resolved.key, resolved.data, std::move(resolved.holder), textures, size);
}

} // namespace

std::optional<CameraSkybox> SkyboxOf(const Skybox& skybox, const WorldAsset::AssetView* view, RenderImages& images,
                                     RenderTextures& textures) {
    const std::optional<TextureId> cube = CubeTextureOf(skybox.image, view, images, textures);
    if (!cube) return std::nullopt;
    return CameraSkybox{*cube, skybox.brightness, Math::Inverse(skybox.rotation)};
}

std::optional<ViewEnvironment> EnvironmentOf(const EnvironmentMapLight& light, const WorldAsset::AssetView* view,
                                             RenderImages& images, RenderTextures& textures) {
    const std::optional<TextureId> diffuse = CubeTextureOf(light.diffuseMap, view, images, textures);
    const std::optional<TextureId> specular = CubeTextureOf(light.specularMap, view, images, textures);
    if (!diffuse || !specular) return std::nullopt;
    const TextureDesc* specularTexture = textures.Find(*specular);
    const std::uint32_t specularLevels = specularTexture != nullptr ? specularTexture->levels : 1;
    return ViewEnvironment{*diffuse, *specular, specularLevels, light.intensity, Math::Inverse(light.rotation)};
}

} // namespace GYO::Engine::Render
