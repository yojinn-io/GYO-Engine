// The built-in PBR material (render-pipeline declaration 19.3 point 4; Design Invariant RD-18; StandardMaterial.hpp).
#include "engine/render/StandardMaterial.hpp"

#include <algorithm>
#include <cstring>
#include <memory>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "engine/base/Assert.hpp"
#include "engine/model/Tangents.hpp"
#include "engine/render/ShaderAbi.hpp"

namespace GYO::Engine::Render {

namespace {

ShaderAbi::StandardMaterialParameters ParametersOf(const StandardMaterial& material) {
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
    return p;
}

template <class Parameters>
std::vector<std::uint8_t> BytesOf(const Parameters& p) {
    std::vector<std::uint8_t> bytes(sizeof(p));
    std::memcpy(bytes.data(), &p, sizeof(p));
    return bytes;
}

} // namespace

Material3d StandardMaterialOf(const StandardMaterial& material) {
    Material3d out;
    const std::string_view encoded = material.unlit ? ShaderAbi::kStandardUnlitFragmentSource : ShaderAbi::kStandardFragmentSource;
    const std::string_view linear = material.unlit ? ShaderAbi::kStandardUnlitLinearFragmentSource : ShaderAbi::kStandardLinearFragmentSource;
    out.shader = MaterialShaderOf(ShaderAbi::ShaderName(encoded), ShaderAbi::ShaderName(linear));
    // Unlit, the base colour picture alone (the others are not read, so not loaded).
    out.textures.resize(material.unlit ? 1 : ShaderAbi::kStandardTextures);
    out.textures[ShaderAbi::kStandardBaseColorTexture] = MaterialTexture{material.baseColorTexture, material.filter, TextureFormat::Rgba8UnormSrgb};
    if (!material.unlit) {
        out.textures[ShaderAbi::kStandardEmissiveTexture] = MaterialTexture{material.emissiveTexture, material.filter, TextureFormat::Rgba8UnormSrgb};
        out.textures[ShaderAbi::kStandardOrmTexture] = MaterialTexture{material.ormTexture, material.filter, TextureFormat::Rgba8Unorm};
        out.textures[ShaderAbi::kStandardNormalMapTexture] = MaterialTexture{material.normalMapTexture, material.filter, TextureFormat::Rgba8Unorm};
    }
    out.parameters = BytesOf(ParametersOf(material));
    out.blend = material.blend;
    out.depthTest = material.depthTest;
    out.depthWrite = material.depthWrite;
    out.cull = material.cull;
    return out;
}

std::shared_ptr<const Model::ModelData> ForwardDecalModel() {
    static const std::shared_ptr<const Model::ModelData> kQuad = [] {
        Model::ModelData model;
        model.nodes.push_back(Model::Node{});
        Model::Mesh mesh;
        mesh.name = "forward_decal";
        mesh.positions = {{-0.5F, 0.0F, -0.5F}, {0.5F, 0.0F, -0.5F}, {0.5F, 0.0F, 0.5F}, {-0.5F, 0.0F, 0.5F}};
        mesh.normals.assign(4, Math::Vec3{0.0F, 1.0F, 0.0F});
        mesh.uvs = {{0.0F, 0.0F}, {1.0F, 0.0F}, {1.0F, 1.0F}, {0.0F, 1.0F}};
        // The front seen from +Y in the engine's left-handed space (as model's TangentTests square: the corners in
        // order turn clockwise by the right-hand rule's sign), so a decal culled Back shows its +Y side.
        mesh.indices = {0, 1, 2, 0, 2, 3};
        [[maybe_unused]] const bool made = Model::GenerateTangents(mesh);
        GYO_ASSERT(made && "the decal's quad has a normal and a uv per vertex");
        model.meshes.push_back(std::move(mesh));
        return std::make_shared<const Model::ModelData>(std::move(model));
    }();
    return kQuad;
}

Material3d ForwardDecalMaterialOf(const StandardMaterial& material, const float depthFadeFactor) {
    Material3d out = StandardMaterialOf(material);
    const std::string_view encoded = material.unlit ? ShaderAbi::kStandardUnlitDecalFragmentSource : ShaderAbi::kStandardDecalFragmentSource;
    const std::string_view linear = material.unlit ? ShaderAbi::kStandardUnlitDecalLinearFragmentSource : ShaderAbi::kStandardDecalLinearFragmentSource;
    out.shader = MaterialShaderOf(ShaderAbi::ShaderName(encoded), ShaderAbi::ShaderName(linear));
    ShaderAbi::ForwardDecalParameters p{};
    p.standard = ParametersOf(material);
    p.decal[0] = 1.0F / std::max(depthFadeFactor, 0.001F);
    out.parameters = BytesOf(p);
    out.depthTest = false;
    out.depthWrite = false;
    return out;
}

} // namespace GYO::Engine::Render
