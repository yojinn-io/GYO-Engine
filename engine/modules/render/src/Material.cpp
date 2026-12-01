// Materials (render-pipeline declaration 17, Design Invariant RD-16): the shaders' ids (RenderShaders.hpp), the
// built-in unlit material (Drawables.hpp) and a material as a frame draws it (Pipeline3d.hpp).
#include <algorithm>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "engine/math/linear/Vec2.hpp"
#include "engine/render/Drawables.hpp"
#include "engine/render/Pipeline2d.hpp"
#include "engine/render/Pipeline3d.hpp"
#include "engine/render/RenderShaders.hpp"
#include "engine/render/ShaderAbi.hpp"

namespace GYO::Engine::Render {

ShaderId RenderShaders::Named(const std::string_view name) {
    if (name.empty()) return ShaderId{};
    if (const auto found = ids_.find(name); found != ids_.end()) return ShaderId{found->second};
    names_.emplace_back(name);
    const auto id = static_cast<std::uint32_t>(names_.size());
    ids_.emplace(std::string(name), id);
    return ShaderId{id};
}

const std::string* RenderShaders::NameOf(const ShaderId id) const noexcept {
    if (id.value == 0 || id.value > names_.size()) return nullptr;
    return &names_[id.value - 1];
}

Material3d UnlitMaterial(ImageRef image, const TextureFilter filter, const BlendMode blend, const bool depthTest,
                         const std::optional<bool> depthWrite, const CullMode cull) {
    Material3d material;
    material.shader.encoded = std::string(ShaderAbi::ShaderName(ShaderAbi::kMesh3DFragmentSource));
    material.shader.linear = std::string(ShaderAbi::ShaderName(ShaderAbi::kMesh3DLinearFragmentSource));
    material.textures.push_back(MaterialTexture{std::move(image), filter});
    material.blend = blend;
    material.depthTest = depthTest;
    material.depthWrite = depthWrite;
    material.cull = cull;
    return material;
}

Material3d MaterialOf(const Mesh3d& mesh, const MeshMaterial3d* given) {
    if (given != nullptr && given->material != nullptr) return *given->material;
    return UnlitMaterial(mesh.image, mesh.filter, mesh.blend, mesh.depthTest, mesh.depthWrite, mesh.cull);
}

std::optional<ExtractedMaterial> ExtractMaterial(const Material3d& material, const WorldAsset::AssetView* view, RenderImages& images,
                                                 RenderTextures& textures, RenderShaders& shaders) {
    ExtractedMaterial out;
    out.textures.reserve(material.textures.size());
    for (const MaterialTexture& texture : material.textures) {
        ResolvedImage image = ResolveImage(texture.image, texture.filter, view);
        image.key.format = texture.format;
        Math::Vec2 size{};
        const std::optional<TextureId> id = images.Use(image.key, image.data, std::move(image.holder), textures, size);
        if (!id) return std::nullopt;
        out.textures.push_back(*id);
    }
    out.encoded = shaders.Named(material.shader.encoded);
    out.linear = shaders.Named(material.shader.linear);
    out.parameters = material.parameters;
    return out;
}

std::uint32_t AddMaterial(std::vector<ExtractedMaterial>& materials, ExtractedMaterial material) {
    const auto found = std::find(materials.begin(), materials.end(), material);
    if (found != materials.end()) return static_cast<std::uint32_t>(found - materials.begin());
    materials.push_back(std::move(material));
    return static_cast<std::uint32_t>(materials.size() - 1);
}

} // namespace GYO::Engine::Render
