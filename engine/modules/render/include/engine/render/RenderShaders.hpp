#pragma once

// The shaders the render World names (render-pipeline declarations 17 and 18, Design Invariants RD-16, RD-19): an id
// for each name a backend carries a shader under (an HLSL file's name without ".hlsl": the built-in ones) and for each
// variant of a game's shader the World draws with (ShaderData, an asset a backend's processor made at build time).
// render_world's Resource in the render World; the data side gives the ids (as RenderTextures does), a backend reads
// the table (SDL-5: it only reads). The ids start at 1 and are never given again; one name has one id, one variant of
// one shader value has one id. A loaded shader no one asked for in a frame is let go at the frame's end (EndFrame, as
// RenderImages lets go of the textures of images no drawable showed): its id then stands for nothing (DataOf), and a
// backend lets go of what it made for an id that stands for nothing. A new render World has a new table: a backend
// keeps its built-in shaders by name, and lets go of every loaded one when another World draws, so an id of an earlier
// World never names the wrong one.

#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "engine/kernel/Hash.hpp"
#include "engine/render/RenderCommands.hpp"
#include "engine/render/ShaderData.hpp"

namespace GYO::Engine::Render {

// Which game shader a loaded id stands for (as RenderImages' ImageKey): an asset by its id, life and revision (a
// Handle's and a material file's reference to one asset value key alike, AssetView::Life and AssetView::Revision; an
// asset requested again or reloaded is a new value: a new id, render-pipeline declaration 20, RD-19), or a shader the
// author holds by its address (asset empty).
struct ShaderKey final {
    std::string asset;
    std::uint64_t life = 0;
    std::uint64_t revision = 0;
    const ShaderData* held = nullptr;

    friend auto operator<=>(const ShaderKey&, const ShaderKey&) = default;
};

class RenderShaders;

// What a loaded id stands for: a shader and which of its variants (a key it has a variant of). Only RenderShaders
// makes one, so its variant is always there.
class LoadedVariant final {
public:
    [[nodiscard]] const ShaderData& Shader() const noexcept { return *shader_; }
    [[nodiscard]] ShaderVariantKey Key() const noexcept { return key_; }
    [[nodiscard]] const ShaderVariantData& Variant() const noexcept { return *shader_->VariantFor(key_); }
    [[nodiscard]] ShaderResourceCounts Resources() const noexcept { return ResourcesOf(shader_->layout, key_.stage, Variant()); }

private:
    friend class RenderShaders;
    LoadedVariant(const ShaderData& shader, const ShaderVariantKey key) noexcept : shader_(&shader), key_(key) {}

    const ShaderData* shader_;
    ShaderVariantKey key_;
};

class RenderShaders final {
public:
    // The id of this name, given the first time it is asked for. An empty name is no shader: ShaderId{}.
    ShaderId Named(std::string_view name);
    // The id of key's shader's variant of this key (variant), given the first time it is asked for since
    // it was last let go; until then the table holds the shader: holder, or one copy of data per key when there is no
    // holder (an asset's value, which the store owns). No data, or none of that variant: ShaderId{}. A material's
    // shader goes through ShaderIdsOf (Pipeline3d.hpp), which makes the key.
    ShaderId Loaded(const ShaderKey& key, const ShaderData* data, std::shared_ptr<const ShaderData> holder, ShaderVariantKey variant);
    // The same for a shader the author holds (its key is its address).
    ShaderId Loaded(std::shared_ptr<const ShaderData> data, ShaderVariantKey variant);
    // The name of an id Named gave; nullptr for any other id.
    [[nodiscard]] const std::string* NameOf(ShaderId id) const noexcept;
    // The shader variant an id Loaded gave stands for, until it is let go; nullopt for any other id.
    [[nodiscard]] std::optional<LoadedVariant> DataOf(ShaderId id) const noexcept;
    // At a frame's end, once every Loaded of the frame was asked: lets go of the loaded variants no one asked for
    // since the last EndFrame (their ids then stand for nothing).
    void EndFrame();
    // How many ids were given (the highest id).
    [[nodiscard]] std::size_t Count() const noexcept { return entries_.size(); }

private:
    struct Entry {
        // A Named id's name (empty for a loaded one).
        std::string name;
        // A Loaded id's shader (the holder, or the table's copy) until it is let go, and which of its variants.
        std::shared_ptr<const ShaderData> data;
        ShaderVariantKey variant;
        bool asked = false;
    };
    // entries_[i] is id i + 1.
    std::vector<Entry> entries_;
    std::map<std::string, std::uint32_t, std::less<>> named_;
    std::map<std::pair<ShaderKey, ShaderVariantKey>, std::uint32_t> loaded_;
};

inline void HashValue(Kernel::Hasher&, const RenderShaders&) {}

} // namespace GYO::Engine::Render
