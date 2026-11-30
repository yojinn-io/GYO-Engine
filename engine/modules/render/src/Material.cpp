// Materials (render-pipeline declaration 17, Design Invariant RD-16): the shaders' ids (RenderShaders.hpp), the
// built-in unlit material (Drawables.hpp) and a material as a frame draws it (Pipeline3d.hpp).
#include <algorithm>
#include <memory>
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
    if (const auto found = named_.find(name); found != named_.end()) return ShaderId{found->second};
    entries_.push_back(Entry{std::string(name), nullptr, ColourSpace::Encoded, false});
    const auto id = static_cast<std::uint32_t>(entries_.size());
    named_.emplace(std::string(name), id);
    return ShaderId{id};
}

ShaderId RenderShaders::Loaded(const ShaderKey& key, const ShaderData* data, std::shared_ptr<const ShaderData> holder, const ColourSpace space) {
    if (data == nullptr || data->VariantFor(space) == nullptr) return ShaderId{};
    auto slot = std::make_pair(key, space);
    if (const auto found = loaded_.find(slot); found != loaded_.end()) {
        entries_[found->second - 1].asked = true;
        return ShaderId{found->second};
    }
    if (holder == nullptr) holder = std::make_shared<const ShaderData>(*data);
    entries_.push_back(Entry{std::string(), std::move(holder), space, true});
    const auto id = static_cast<std::uint32_t>(entries_.size());
    loaded_.emplace(std::move(slot), id);
    return ShaderId{id};
}

ShaderId RenderShaders::Loaded(std::shared_ptr<const ShaderData> data, const ColourSpace space) {
    const ShaderData* raw = data.get();
    return Loaded(ShaderKey{std::string(), 0, raw}, raw, std::move(data), space);
}

const std::string* RenderShaders::NameOf(const ShaderId id) const noexcept {
    if (id.value == 0 || id.value > entries_.size() || entries_[id.value - 1].name.empty()) return nullptr;
    return &entries_[id.value - 1].name;
}

const ShaderVariantData* RenderShaders::DataOf(const ShaderId id) const noexcept {
    if (id.value == 0 || id.value > entries_.size()) return nullptr;
    const Entry& entry = entries_[id.value - 1];
    return entry.data != nullptr ? entry.data->VariantFor(entry.space) : nullptr;
}

void RenderShaders::EndFrame() {
    released_.clear();
    for (auto it = loaded_.begin(); it != loaded_.end();) {
        Entry& entry = entries_[it->second - 1];
        if (entry.asked) {
            entry.asked = false;
            ++it;
            continue;
        }
        released_.push_back(ShaderId{it->second});
        entry.data.reset();
        it = loaded_.erase(it);
    }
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
