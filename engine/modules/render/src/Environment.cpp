#include "engine/render/Environment.hpp"

#include <utility>
#include <variant>

namespace GYO::Engine::Render {

std::optional<TextureId> CubeTextureOf(const ImageRef& image, const WorldAsset::AssetView* view, RenderImages& images,
                                       RenderTextures& textures, std::uint32_t& levels) {
    if (std::holds_alternative<std::monostate>(image)) return std::nullopt;
    ResolvedImage resolved = ResolveImage(image, TextureFilter::Linear, view);
    resolved.key.format = TextureFormat::Rgba8UnormSrgb;
    resolved.key.shape = TextureShape::Cube;
    Math::Vec2 size;
    const std::optional<TextureId> texture = images.Use(resolved.key, resolved.data, std::move(resolved.holder), textures, size);
    if (!texture || resolved.data == nullptr) return std::nullopt;
    const std::optional<CubeFaces> cube = CubeOf(*resolved.data);
    levels = cube ? cube->levels : 1;
    return texture;
}

std::optional<CameraSkybox> SkyboxOf(const Skybox& skybox, const WorldAsset::AssetView* view, RenderImages& images,
                                     RenderTextures& textures) {
    std::uint32_t levels = 1;
    const std::optional<TextureId> cube = CubeTextureOf(skybox.image, view, images, textures, levels);
    if (!cube) return std::nullopt;
    return CameraSkybox{*cube, skybox.brightness, skybox.rotation};
}

std::optional<ViewEnvironment> EnvironmentOf(const EnvironmentMapLight& light, const WorldAsset::AssetView* view,
                                             RenderImages& images, RenderTextures& textures) {
    std::uint32_t diffuseLevels = 1;
    std::uint32_t specularLevels = 1;
    const std::optional<TextureId> diffuse = CubeTextureOf(light.diffuseMap, view, images, textures, diffuseLevels);
    const std::optional<TextureId> specular = CubeTextureOf(light.specularMap, view, images, textures, specularLevels);
    if (!diffuse || !specular) return std::nullopt;
    return ViewEnvironment{*diffuse, *specular, specularLevels, light.intensity, Math::Inverse(light.rotation)};
}

} // namespace GYO::Engine::Render
