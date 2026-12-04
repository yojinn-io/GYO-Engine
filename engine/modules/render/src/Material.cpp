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
    if (holder == nullptr) {
        // One copy per key: the other variant's entry, when there is one, already holds it.
        for (const auto& [other, id] : loaded_) {
            if (other.first == key) {
                holder = entries_[id - 1].data;
                break;
            }
        }
        if (holder == nullptr) holder = std::make_shared<const ShaderData>(*data);
    }
    entries_.push_back(Entry{std::string(), std::move(holder), space, true});
    const auto id = static_cast<std::uint32_t>(entries_.size());
    loaded_.emplace(std::move(slot), id);
    return ShaderId{id};
}

ShaderId RenderShaders::Loaded(std::shared_ptr<const ShaderData> data, const ColourSpace space) {
    const ShaderData* raw = data.get();
    // Members set one by one: GCC's -Wmissing-field-initializers warns about a designated initializer that skips
    // the members before the one it names.
    ShaderKey key;
    key.held = raw;
    return Loaded(key, raw, std::move(data), space);
}

const std::string* RenderShaders::NameOf(const ShaderId id) const noexcept {
    if (id.value == 0 || id.value > entries_.size() || entries_[id.value - 1].name.empty()) return nullptr;
    return &entries_[id.value - 1].name;
}

std::optional<LoadedVariant> RenderShaders::DataOf(const ShaderId id) const noexcept {
    if (id.value == 0 || id.value > entries_.size()) return std::nullopt;
    const Entry& entry = entries_[id.value - 1];
    if (entry.data == nullptr || entry.data->VariantFor(entry.space) == nullptr) return std::nullopt;
    return LoadedVariant(*entry.data, entry.space);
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

Material3d UnlitMaterial(ImageRef image, const TextureFilter filter, const BlendMode blend, const bool depthTest,
                         const std::optional<bool> depthWrite, const CullMode cull) {
    Material3d material;
    material.shader = MaterialShader{std::string(ShaderAbi::ShaderName(ShaderAbi::kMesh3DFragmentSource)),
                                     std::string(ShaderAbi::ShaderName(ShaderAbi::kMesh3DLinearFragmentSource))};
    material.textures.push_back(MaterialTexture{std::move(image), filter});
    material.blend = blend;
    material.depthTest = depthTest;
    material.depthWrite = depthWrite;
    material.cull = cull;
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

std::optional<ShaderId> ShaderIdOf(const ShaderRef& shader, const WorldAsset::AssetView* view, RenderShaders& shaders, const ColourSpace space) {
    if (const auto* names = std::get_if<MaterialShader>(&shader)) return shaders.Named(space == ColourSpace::Linear ? names->linear : names->encoded);
    ResolvedShader resolved = ResolveShader(shader, view);
    if (resolved.data == nullptr) return std::nullopt;
    return shaders.Loaded(resolved.key, resolved.data, std::move(resolved.holder), space);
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
                                                 RenderTextures& textures, RenderShaders& shaders, MaterialReport& report) {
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
    const auto refuse = [&report](std::string why) -> std::optional<ExtractedMaterial> {
        ++report.materialsRefused;
        report.lastRefusal = std::move(why);
        return std::nullopt;
    };
    // A game shader: content, so its misfits with the material are the data's (the backend skips and counts them).
    const ResolvedShader game = ResolveShader(material.shader, view);
    if (!std::holds_alternative<MaterialShader>(material.shader)) {
        if (game.data == nullptr) return std::nullopt;
        if (game.data->use != ShaderUse::Material) return refuse("a material's shader is a full-screen shader");
        out.fromContent = true;
    }
    const std::optional<ShaderId> encoded = ShaderIdOf(material.shader, view, shaders, ColourSpace::Encoded);
    const std::optional<ShaderId> linear = ShaderIdOf(material.shader, view, shaders, ColourSpace::Linear);
    if (!encoded || !linear) return std::nullopt;
    out.encoded = *encoded;
    out.linear = *linear;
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
