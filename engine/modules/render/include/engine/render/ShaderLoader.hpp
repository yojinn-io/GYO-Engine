#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

#include "engine/asset/AssetLoader.hpp"
#include "engine/asset/LoadContext.hpp"
#include "engine/render/ShaderData.hpp"

// The shader loader (render-pipeline declaration 18.3 point 3, Design Invariant RD-19): type "shader", format "shader"
// (version 1) — render's shader file (its layout is in ShaderData.hpp), which a backend's processor writes from a
// catalog entry's HLSL at build time (sdl_gpu's shader tool). It reads the file and checks each variant against the
// ABI of its use (ShaderAbi.hpp's MaterialMisfit, FullscreenMisfit): a variant that declares what its use does not take
// is not loaded, nor are two variants that lay out their parameters or textures differently. No settings (the processing settings stay with the source entry). A product that draws with game shaders
// registers it with AssetLoaderRegistry::Register<ShaderLoader>().

namespace GYO::Engine::Render {

// The code of the first rule broken, in the order the file is read.
enum class ShaderLoaderCode : std::uint8_t {
    // Fewer than 8 bytes, or not the file's magic.
    NotShader = 1,
    // A version this loader does not read.
    UnknownVersion = 2,
    // The file ends inside a part.
    Truncated = 3,
    // A value out of its range (the use, the variants, a parameter's type, a code's format, a parameter past the
    // parameters' size), two variants that lay out their parameters or textures differently, or bytes after the last
    // part.
    BadValue = 4,
    // A variant declares what its use's ABI does not take (ShaderAbi.hpp).
    AbiMismatch = 5,
    // The entry has settings.
    BadSettings = 6,
};

[[nodiscard]] constexpr const char* ToString(const ShaderLoaderCode code) noexcept {
    switch (code) {
    case ShaderLoaderCode::NotShader: return "NotShader";
    case ShaderLoaderCode::UnknownVersion: return "UnknownVersion";
    case ShaderLoaderCode::Truncated: return "Truncated";
    case ShaderLoaderCode::BadValue: return "BadValue";
    case ShaderLoaderCode::AbiMismatch: return "AbiMismatch";
    case ShaderLoaderCode::BadSettings: return "BadSettings";
    }
    return "Unknown";
}

struct ShaderLoaderSettings final {
    [[nodiscard]] friend bool operator==(const ShaderLoaderSettings&, const ShaderLoaderSettings&) = default;
};

class ShaderLoader final {
public:
    using Output = ShaderData;
    using Settings = ShaderLoaderSettings;
    using Code = ShaderLoaderCode;

    static constexpr std::string_view kTypeName = "shader";
    static constexpr std::array<std::string_view, 1> kFormats{"shader"};
    // The file's size; a product may override it.
    static constexpr std::size_t kDefaultMaxBytes = std::size_t{64} * 1024u * 1024u;
    static constexpr std::uint32_t kVersion = 1;

    // None, or the empty object; anything else is BadSettings.
    [[nodiscard]] Base::Result<Settings, Asset::LoaderFailure<Code>> ParseSettings(std::optional<std::string_view> settingsJson) const;

    [[nodiscard]] Base::Result<ShaderData, Asset::LoaderFailure<Code>> Load(std::span<const std::byte> bytes, const Settings& settings,
                                                                          Asset::LoadContext& context) const;
};

static_assert(Asset::AssetLoader<ShaderLoader>);

} // namespace GYO::Engine::Render
