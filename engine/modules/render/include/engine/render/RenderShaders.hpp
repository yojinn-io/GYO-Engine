#pragma once

// The shaders the render World names (render-pipeline declarations 17 and 18, Design Invariants RD-16, RD-17): an id
// for each name a backend carries a shader under (an HLSL file's name without ".hlsl": the built-in ones) and for each
// variant of a game's shader the World draws with (ShaderData, an asset a backend's processor made at build time).
// render_world's Resource in the render World; the data side gives the ids (as RenderTextures does), a backend reads
// the table (SDL-5: it only reads). The ids start at 1 and are never given again; one name has one id, one variant of
// one ShaderData has one id. A loaded shader no one asked for in a frame is let go at the frame's end (EndFrame, as
// RenderImages lets go of the textures of images no drawable showed): its id goes on the next frame's released list,
// for the backend to let go of what it made. A new render World has a new table: a backend keeps its built-in shaders
// by name, and lets go of every loaded one when another World draws, so an id of an earlier World never names the
// wrong one.

#include <cstdint>
#include <map>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "engine/kernel/Hash.hpp"
#include "engine/render/RenderCommands.hpp"
#include "engine/render/ShaderData.hpp"

namespace GYO::Engine::Render {

// Which game shader a loaded id stands for: an asset by its id and the address of its value in the store (a Handle's
// and a material file's reference to one asset are one shader; a reloaded asset is a new value: a new id), or a shader
// the author holds by its address (asset empty).
struct ShaderKey final {
    std::string asset;
    const ShaderData* address = nullptr;

    friend auto operator<=>(const ShaderKey&, const ShaderKey&) = default;
};

class RenderShaders final {
public:
    // The id of this name, given the first time it is asked for. An empty name is no shader: ShaderId{}.
    ShaderId Named(std::string_view name);
    // The id of key's shader's variant for a target of this colour space, given the first time it is asked for since
    // it was last let go; until then the table holds the shader: holder, or a copy of data when there is no holder (an
    // asset's value). No data, or none of that variant: ShaderId{}.
    ShaderId Loaded(const ShaderKey& key, const ShaderData* data, std::shared_ptr<const ShaderData> holder, ColourSpace space);
    // The same for a shader the author holds (its key is its address).
    ShaderId Loaded(std::shared_ptr<const ShaderData> data, ColourSpace space);
    // The name of an id Named gave; nullptr for any other id.
    [[nodiscard]] const std::string* NameOf(ShaderId id) const noexcept;
    // The variant an id Loaded gave stands for, until it is let go; nullptr for any other id.
    [[nodiscard]] const ShaderVariantData* DataOf(ShaderId id) const noexcept;
    // At a frame's end, once every Loaded of the frame was asked: lets go of the loaded variants no one asked for
    // since the last EndFrame; their ids become the released list (the previous one is dropped).
    void EndFrame();
    // The ids the last EndFrame let go of: a backend lets go of what it made for them.
    [[nodiscard]] std::span<const ShaderId> Released() const noexcept { return released_; }
    // How many ids were given (the highest id).
    [[nodiscard]] std::size_t Count() const noexcept { return entries_.size(); }

private:
    struct Entry {
        // A Named id's name (empty for a loaded one).
        std::string name;
        // A Loaded id's shader (the holder, or the table's copy) until it is let go (its variant: space).
        std::shared_ptr<const ShaderData> data;
        ColourSpace space = ColourSpace::Encoded;
        bool asked = false;
    };
    // entries_[i] is id i + 1.
    std::vector<Entry> entries_;
    std::map<std::string, std::uint32_t, std::less<>> named_;
    std::map<std::pair<ShaderKey, ColourSpace>, std::uint32_t> loaded_;
    std::vector<ShaderId> released_;
};

inline void HashValue(Kernel::Hasher&, const RenderShaders&) {}

} // namespace GYO::Engine::Render
