#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

#include "engine/asset/AssetLoader.hpp"
#include "engine/asset/LoadContext.hpp"
#include "engine/render/Drawables.hpp"

// The material file loader (render-pipeline declaration 18.3 point 7, Design Invariant RD-16): type "material", format
// "json" (version 1). A material file is a Material3d as data (Godot's material resource, Bevy's StandardMaterial asset):
//
//     {"version": 1,
//      "shader": "<a shader asset's id>" | {"builtin": {"encoded": "<name>", "linear": "<name>"}},
//      "parameters": {"<name>": [<number>, ...] | <number>, ...},
//      "textures": [{"image": "<an image asset's id>", "filter": "linear" | "nearest",
//                    "format": "rgba8_unorm" | "rgba8_unorm_srgb"}, ...],
//      "blend": "opaque" | "alpha" | "add", "depth_test": <bool>, "depth_write": <bool>, "cull": "none" | "back"}
//
// "version" and "shader" are required; the rest default as Material3d's do (no parameters, no textures, opaque, depth
// tested, depth written when opaque, no cull; a texture linear and Rgba8Unorm, as MaterialTexture's). The parameters are named (laid out by the game shader's reflection when
// the material is drawn); the textures go in the shader's sampler order. The shader and the images are references the
// store loads with the material (LoadContext::Reference). Members it does not know are refused. A product that draws
// with material files registers it with AssetLoaderRegistry::Register<MaterialLoader>().

namespace GYO::Engine::Render {

// The code of the first rule broken.
enum class MaterialLoaderCode : std::uint8_t {
    // The bytes are not JSON, or not an object.
    NotJson = 1,
    // A version this loader does not read (or none).
    UnknownVersion = 2,
    // A member of the wrong kind or value, a required one missing, or one this version does not know.
    BadMember = 3,
    // The entry has settings.
    BadSettings = 4,
};

[[nodiscard]] constexpr const char* ToString(const MaterialLoaderCode code) noexcept {
    switch (code) {
    case MaterialLoaderCode::NotJson: return "NotJson";
    case MaterialLoaderCode::UnknownVersion: return "UnknownVersion";
    case MaterialLoaderCode::BadMember: return "BadMember";
    case MaterialLoaderCode::BadSettings: return "BadSettings";
    }
    return "Unknown";
}

struct MaterialLoaderSettings final {
    [[nodiscard]] friend bool operator==(const MaterialLoaderSettings&, const MaterialLoaderSettings&) = default;
};

class MaterialLoader final {
public:
    using Output = Material3d;
    using Settings = MaterialLoaderSettings;
    using Code = MaterialLoaderCode;

    static constexpr std::string_view kTypeName = "material";
    static constexpr std::array<std::string_view, 1> kFormats{"json"};
    static constexpr std::size_t kDefaultMaxBytes = std::size_t{1} * 1024u * 1024u;
    static constexpr std::int64_t kVersion = 1;

    // None, or the empty object; anything else is BadSettings.
    [[nodiscard]] Base::Result<Settings, Asset::LoaderFailure<Code>> ParseSettings(std::optional<std::string_view> settingsJson) const;

    [[nodiscard]] Base::Result<Material3d, Asset::LoaderFailure<Code>> Load(std::span<const std::byte> bytes, const Settings& settings,
                                                                          Asset::LoadContext& context) const;
};

static_assert(Asset::AssetLoader<MaterialLoader>);

} // namespace GYO::Engine::Render
