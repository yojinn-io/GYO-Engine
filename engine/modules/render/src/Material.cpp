// Materials (render-pipeline declaration 17, Design Invariant RD-16): the shaders' ids (RenderShaders.hpp), the
// built-in unlit material (Drawables.hpp) and a material as a frame draws it (Pipeline3d.hpp).
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "engine/math/linear/Vec2.hpp"
#include "engine/render/Drawables.hpp"
#include "engine/render/Pipeline2d.hpp"
#include "engine/render/Pipeline3d.hpp"
#include "engine/render/RenderShaders.hpp"
#include "engine/render/ShaderAbi.hpp"
#include "engine/world_asset/AssetView.hpp"

namespace GYO::Engine::Render {

ShaderId RenderShaders::Named(const std::string_view name) {
    if (name.empty()) return ShaderId{};
    if (const auto found = named_.find(name); found != named_.end()) return ShaderId{found->second};
    entries_.push_back(Entry{std::string(name), nullptr, ShaderVariantKey{}, false});
    const auto id = static_cast<std::uint32_t>(entries_.size());
    named_.emplace(std::string(name), id);
    return ShaderId{id};
}

ShaderId RenderShaders::Loaded(const ShaderKey& key, const ShaderData* data, std::shared_ptr<const ShaderData> holder,
                               const ShaderVariantKey variant) {
    if (data == nullptr || data->VariantFor(variant) == nullptr) return ShaderId{};
    auto slot = std::make_pair(key, variant);
    if (const auto found = loaded_.find(slot); found != loaded_.end()) {
        entries_[found->second - 1].asked = true;
        return ShaderId{found->second};
    }
    if (holder == nullptr) {
        // One copy per key: another variant's entry, when there is one, already holds it.
        for (const auto& [other, id] : loaded_) {
            if (other.first == key) {
                holder = entries_[id - 1].data;
                break;
            }
        }
        if (holder == nullptr) holder = std::make_shared<const ShaderData>(*data);
    }
    entries_.push_back(Entry{std::string(), std::move(holder), variant, true});
    const auto id = static_cast<std::uint32_t>(entries_.size());
    loaded_.emplace(std::move(slot), id);
    return ShaderId{id};
}

ShaderId RenderShaders::Loaded(std::shared_ptr<const ShaderData> data, const ShaderVariantKey variant) {
    const ShaderData* raw = data.get();
    // Members set one by one: GCC's -Wmissing-field-initializers warns about a designated initializer that skips
    // the members before the one it names.
    ShaderKey key;
    key.held = raw;
    return Loaded(key, raw, std::move(data), variant);
}

const std::string* RenderShaders::NameOf(const ShaderId id) const noexcept {
    if (id.value == 0 || id.value > entries_.size() || entries_[id.value - 1].name.empty()) return nullptr;
    return &entries_[id.value - 1].name;
}

std::optional<LoadedVariant> RenderShaders::DataOf(const ShaderId id) const noexcept {
    if (id.value == 0 || id.value > entries_.size()) return std::nullopt;
    const Entry& entry = entries_[id.value - 1];
    if (entry.data == nullptr || entry.data->VariantFor(entry.variant) == nullptr) return std::nullopt;
    return LoadedVariant(*entry.data, entry.variant);
}

void RenderShaders::EndFrame() {
    for (auto it = loaded_.begin(); it != loaded_.end();) {
        Entry& entry = entries_[it->second - 1];
        if (entry.asked) {
            entry.asked = false;
            ++it;
            continue;
        }
        entry.data.reset();
        it = loaded_.erase(it);
    }
}

MaterialShader MaterialShaderOf(const std::string_view encoded, const std::string_view linear) {
    MaterialShader shader;
    const auto add = [&shader](const ShaderVariantKey key, const std::string_view name) {
        if (!name.empty()) shader.variants.push_back(NamedShaderVariant{key, std::string(name)});
    };
    add(FragmentKey(ColourSpace::Encoded), encoded);
    add(FragmentKey(ColourSpace::Encoded, true), ShaderAbi::DitheredFragmentOf(encoded));
    add(FragmentKey(ColourSpace::Linear), linear);
    add(FragmentKey(ColourSpace::Linear, true), ShaderAbi::DitheredFragmentOf(linear));
    return shader;
}

Material3d UnlitMaterial(ImageRef image, const TextureFilter filter, const BlendMode blend, const bool depthTest,
                         const std::optional<bool> depthWrite, const CullMode cull) {
    Material3d material;
    material.shader = MaterialShaderOf(ShaderAbi::ShaderName(ShaderAbi::kMesh3DFragmentSource), ShaderAbi::ShaderName(ShaderAbi::kMesh3DLinearFragmentSource));
    material.textures.push_back(MaterialTexture{std::move(image), filter});
    material.blend = blend;
    material.depthTest = depthTest;
    material.depthWrite = depthWrite;
    material.cull = cull;
    return material;
}

Material3d ScreenTextureMaterial(ImageRef image) {
    Material3d material;
    material.shader = MaterialShaderOf(ShaderAbi::ShaderName(ShaderAbi::kScreenTextureFragmentSource),
                                       ShaderAbi::ShaderName(ShaderAbi::kScreenTextureLinearFragmentSource));
    material.textures.push_back(MaterialTexture{std::move(image)});
    return material;
}

std::optional<Material3d> MaterialOf(const Mesh3d& mesh, const MeshMaterial3d* given, const WorldAsset::AssetView* view, bool& fromContent) {
    fromContent = false;
    if (given != nullptr && !given->file.Id().Empty()) {
        const Material3d* loaded = view != nullptr ? view->Get(given->file) : nullptr;
        if (loaded == nullptr) return std::nullopt;
        fromContent = true;
        return *loaded;
    }
    if (given != nullptr && given->material != nullptr) return *given->material;
    return UnlitMaterial(mesh.image, mesh.filter, mesh.blend, mesh.depthTest, mesh.depthWrite, mesh.cull);
}

namespace {

// A game shader as this frame sees it: its key, its value (null: not loaded yet in view, or none) and its holder when
// the author holds it.
struct ResolvedShader {
    ShaderKey key;
    const ShaderData* data = nullptr;
    std::shared_ptr<const ShaderData> holder;
};

ResolvedShader ResolveShader(const ShaderRef& shader, const WorldAsset::AssetView* view) {
    ResolvedShader out;
    if (const auto* handle = std::get_if<Asset::Handle<ShaderData>>(&shader)) {
        out.key.asset = handle->Id().Text();
        out.key.life = Asset::Detail::HandleAccess::Life(*handle);
        if (view != nullptr) {
            out.data = view->Get(*handle);
            out.key.revision = view->Revision(*handle);
        }
    } else if (const auto* reference = std::get_if<Asset::AssetRef<ShaderData>>(&shader)) {
        out.key.asset = reference->Id().Text();
        if (view != nullptr) {
            out.key.life = view->Life(*reference);
            out.key.revision = view->Revision(*reference);
            out.data = view->Get(*reference);
        }
    } else if (const auto* held = std::get_if<std::shared_ptr<const ShaderData>>(&shader); held != nullptr && *held != nullptr) {
        out.key.held = held->get();
        out.data = held->get();
        out.holder = *held;
    }
    return out;
}

} // namespace

std::optional<std::vector<ExtractedShaderVariant>> ShaderIdsOf(const ShaderRef& shader, const WorldAsset::AssetView* view, RenderShaders& shaders) {
    std::vector<ExtractedShaderVariant> ids;
    if (const auto* names = std::get_if<MaterialShader>(&shader)) {
        for (const NamedShaderVariant& variant : names->variants) ids.push_back(ExtractedShaderVariant{variant.key, shaders.Named(variant.name)});
    } else {
        ResolvedShader resolved = ResolveShader(shader, view);
        if (resolved.data == nullptr) return std::nullopt;
        for (const ShaderVariantEntry& variant : resolved.data->variants) {
            ids.push_back(ExtractedShaderVariant{variant.key, shaders.Loaded(resolved.key, resolved.data, resolved.holder, variant.key)});
        }
    }
    // A table the author made may list its variants in any order: ExtractedMaterial's is in key order.
    std::erase_if(ids, [](const ExtractedShaderVariant& v) { return v.id == ShaderId{}; });
    std::sort(ids.begin(), ids.end(), [](const ExtractedShaderVariant& a, const ExtractedShaderVariant& b) { return a.key < b.key; });
    return ids;
}

std::optional<ShaderId> ShaderIdOf(const ShaderRef& shader, const WorldAsset::AssetView* view, RenderShaders& shaders, const ShaderVariantKey key) {
    const std::optional<std::vector<ExtractedShaderVariant>> ids = ShaderIdsOf(shader, view, shaders);
    if (!ids) return std::nullopt;
    const auto found = std::find_if(ids->begin(), ids->end(), [key](const ExtractedShaderVariant& v) { return v.key == key; });
    return found != ids->end() ? found->id : ShaderId{};
}

namespace {

// A named parameter's value as its type's 32-bit element; nullopt when it does not fit (an integer type's value not a
// whole number in its range).
std::optional<std::uint32_t> ElementBits(const double value, const ShaderParameterType type) {
    if (IsFloat(type)) {
        const auto single = static_cast<float>(value);
        std::uint32_t bits = 0;
        std::memcpy(&bits, &single, sizeof bits);
        return bits;
    }
    const bool unsignedType = type >= ShaderParameterType::Uint;
    const double low = unsignedType ? 0.0 : static_cast<double>(std::numeric_limits<std::int32_t>::min());
    const double high = unsignedType ? static_cast<double>(std::numeric_limits<std::uint32_t>::max())
                                     : static_cast<double>(std::numeric_limits<std::int32_t>::max());
    if (std::trunc(value) != value || value < low || value > high) return std::nullopt;
    return unsignedType ? static_cast<std::uint32_t>(value) : static_cast<std::uint32_t>(static_cast<std::int32_t>(value));
}

} // namespace

std::vector<std::uint8_t> PackParameters(const std::vector<NamedParameter>& parameters, const ShaderLayout& layout, MaterialReport& report) {
    std::vector<std::uint8_t> bytes(ShaderAbi::ParameterLanes(layout.parameterBytes), 0);
    const auto notUsed = [&report](const std::string& name) {
        ++report.parametersNotUsed;
        report.lastParameterNotUsed = name;
    };
    for (const NamedParameter& given : parameters) {
        const auto member = std::find_if(layout.parameters.begin(), layout.parameters.end(),
                                         [&given](const ShaderParameter& p) { return p.name == given.name; });
        // A member past the buffer: a ShaderData the author made, not one the loader checked.
        if (member == layout.parameters.end() || given.values.size() != ElementsOf(member->type) ||
            std::size_t{member->offset} + 4u * given.values.size() > bytes.size()) {
            notUsed(given.name);
            continue;
        }
        std::vector<std::uint32_t> elements;
        for (const double value : given.values) {
            const std::optional<std::uint32_t> bits = ElementBits(value, member->type);
            if (!bits) break;
            elements.push_back(*bits);
        }
        if (elements.size() != given.values.size()) {
            notUsed(given.name);
            continue;
        }
        std::memcpy(bytes.data() + member->offset, elements.data(), elements.size() * sizeof(std::uint32_t));
    }
    return bytes;
}

std::optional<ExtractedMaterial> ExtractMaterial(const Material3d& material, const WorldAsset::AssetView* view, RenderImages& images,
                                                 RenderTextures& textures, const TargetTextures& targets, RenderShaders& shaders,
                                                 MaterialReport& report) {
    const auto refuse = [&report](std::string why) -> std::optional<ExtractedMaterial> {
        ++report.materialsRefused;
        report.lastRefusal = std::move(why);
        return std::nullopt;
    };
    ExtractedMaterial out;
    out.textures.reserve(material.textures.size());
    for (const MaterialTexture& texture : material.textures) {
        // A render target has one format and no sRGB view: its bytes would be taken for light.
        if (std::holds_alternative<Camera::CameraTarget>(texture.image) && SampledAsLinear(texture.format)) {
            return refuse("a material asks a camera's picture decoded to linear light; it is sampled as bytes");
        }
        Math::Vec2 size{};
        const std::optional<TextureId> id = TextureOf(texture.image, texture.filter, texture.format, view, images, textures, targets, size);
        if (!id) return std::nullopt;
        out.textures.push_back(*id);
    }
    // A game shader: content, so its misfits with the material are the data's (the backend skips and counts them).
    const ResolvedShader game = ResolveShader(material.shader, view);
    if (!std::holds_alternative<MaterialShader>(material.shader)) {
        if (game.data == nullptr) return std::nullopt;
        if (game.data->use != ShaderUse::Material) return refuse("a material's shader is a full-screen shader");
        out.fromContent = true;
    }
    std::optional<std::vector<ExtractedShaderVariant>> ids = ShaderIdsOf(material.shader, view, shaders);
    if (!ids) return std::nullopt;
    out.shaders = std::move(*ids);
    if (material.vertexShader) {
        const ResolvedShader vertexGame = ResolveShader(*material.vertexShader, view);
        if (!std::holds_alternative<MaterialShader>(*material.vertexShader)) {
            if (vertexGame.data == nullptr) return std::nullopt;
            if (vertexGame.data->use != ShaderUse::Material) return refuse("a material's vertex shader is a full-screen shader");
            // Both stages read the material's one set of parameter bytes, laid out by its shader's reflection (the shader
            // tool's rule for one file's stages): a vertex shader that declares parameters lays them out the same way.
            const ShaderLayout& vertexLayout = vertexGame.data->layout;
            if (vertexLayout.parameterBytes != 0 &&
                (game.data == nullptr || vertexLayout.parameterBytes != game.data->layout.parameterBytes ||
                 vertexLayout.parameters != game.data->layout.parameters)) {
                return refuse("a material's vertex shader lays out its parameters otherwise than its shader");
            }
            out.fromContent = true;
        }
        const std::optional<std::vector<ExtractedShaderVariant>> vertexIds = ShaderIdsOf(*material.vertexShader, view, shaders);
        if (!vertexIds) return std::nullopt;
        const auto isVertex = [](const ExtractedShaderVariant& v) { return v.key.stage == ShaderStage::Vertex; };
        if (std::none_of(vertexIds->begin(), vertexIds->end(), isVertex)) return refuse("a material's vertex shader has no vertex variant");
        // The vertex shader's vertex variants stand for the shader's own (RD-16).
        std::erase_if(out.shaders, isVertex);
        for (const ExtractedShaderVariant& variant : *vertexIds) {
            if (isVertex(variant)) SetShader(out, variant.key, variant.id);
        }
    }
    if (const auto* bytes = std::get_if<std::vector<std::uint8_t>>(&material.parameters)) {
        out.parameters = *bytes;
    } else if (std::holds_alternative<MaterialShader>(material.shader)) {
        return refuse("named parameters for a shader without a reflection to lay them out by (a built-in one)");
    } else {
        out.parameters = PackParameters(std::get<std::vector<NamedParameter>>(material.parameters), game.data->layout, report);
    }
    return out;
}

std::uint32_t AddMaterial(std::vector<ExtractedMaterial>& materials, ExtractedMaterial material) {
    const auto found = std::find(materials.begin(), materials.end(), material);
    if (found != materials.end()) {
        found->fromContent = found->fromContent || material.fromContent;
        return static_cast<std::uint32_t>(found - materials.begin());
    }
    materials.push_back(std::move(material));
    return static_cast<std::uint32_t>(materials.size() - 1);
}

} // namespace GYO::Engine::Render
