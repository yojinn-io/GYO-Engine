// The built-in PBR material (render-pipeline declaration 19.3 point 4; Design Invariant RD-18; StandardMaterial.hpp).
#include "engine/render/StandardMaterial.hpp"

#include <cstring>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "engine/render/ShaderAbi.hpp"

namespace GYO::Engine::Render {

Material3d StandardMaterialOf(const StandardMaterial& material) {
    Material3d out;
    const std::string_view encoded = material.unlit ? ShaderAbi::kStandardUnlitFragmentSource : ShaderAbi::kStandardFragmentSource;
    const std::string_view linear = material.unlit ? ShaderAbi::kStandardUnlitLinearFragmentSource : ShaderAbi::kStandardLinearFragmentSource;
    const std::string_view encodedDither = material.unlit ? ShaderAbi::kStandardUnlitDitherFragmentSource : ShaderAbi::kStandardDitherFragmentSource;
    const std::string_view linearDither =
        material.unlit ? ShaderAbi::kStandardUnlitLinearDitherFragmentSource : ShaderAbi::kStandardLinearDitherFragmentSource;
    out.shader = MaterialShaderOf(ShaderAbi::ShaderName(encoded), ShaderAbi::ShaderName(linear), ShaderAbi::ShaderName(encodedDither),
                                  ShaderAbi::ShaderName(linearDither));
    // Unlit, the base colour picture alone (the others are not read, so not loaded).
    out.textures.resize(material.unlit ? 1 : ShaderAbi::kStandardTextures);
    out.textures[ShaderAbi::kStandardBaseColorTexture] = MaterialTexture{material.baseColorTexture, material.filter, TextureFormat::Rgba8UnormSrgb};
    if (!material.unlit) {
        out.textures[ShaderAbi::kStandardEmissiveTexture] = MaterialTexture{material.emissiveTexture, material.filter, TextureFormat::Rgba8UnormSrgb};
        out.textures[ShaderAbi::kStandardOrmTexture] = MaterialTexture{material.ormTexture, material.filter, TextureFormat::Rgba8Unorm};
        out.textures[ShaderAbi::kStandardNormalMapTexture] = MaterialTexture{material.normalMapTexture, material.filter, TextureFormat::Rgba8Unorm};
    }
    ShaderAbi::StandardMaterialParameters p{};
    for (std::size_t i = 0; i < 4; ++i) p.baseColor[i] = material.baseColor[i];
    for (std::size_t i = 0; i < 3; ++i) p.emissive[i] = material.emissive[i];
    p.emissive[3] = material.emissiveExposureWeight;
    p.surface[0] = material.perceptualRoughness;
    p.surface[1] = material.metallic;
    p.surface[2] = material.reflectance;
    p.flags[0] = std::holds_alternative<std::monostate>(material.normalMapTexture) ? 0.0F : 1.0F;
    p.flags[1] = material.flipNormalMapY ? 1.0F : 0.0F;
    p.flags[2] = material.cull == CullMode::None ? 1.0F : 0.0F;
    p.flags[3] = material.fogEnabled ? 1.0F : 0.0F;
    std::vector<std::uint8_t> parameters(sizeof(p));
    std::memcpy(parameters.data(), &p, sizeof(p));
    out.parameters = std::move(parameters);
    out.blend = material.blend;
    out.depthTest = material.depthTest;
    out.depthWrite = material.depthWrite;
    out.cull = material.cull;
    return out;
}

} // namespace GYO::Engine::Render
