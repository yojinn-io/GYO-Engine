#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <variant>

#include "engine/base/Error.hpp"
#include "engine/base/Result.hpp"
#include "engine/image/ImageData.hpp"

// What cvtt.texture makes of one "image"/"png" catalog entry
// (docs/architecture/target/v2/cvtt.zh-Hant.md section 2): the settings are
// image's png settings (PngLoader::ParseSettings), the same ones the runtime
// loader reads when the source is deployed as it is.
//
//   - neither "compress" nor "mipmaps": Kept (the source is deployed as it is,
//     asset processing's --keep);
//   - "mipmaps": the image's full chain (GenerateMips, as PngLoader makes it);
//   - "compress": every level as Bc5 for a normal map, otherwise Bc7 of the
//     image's colour space; level 0's width and height are multiples of 4.
//
// The tool writes a processed image as KTX 2.0 (image's WriteKtx2).

namespace GYO::Plugins::Cvtt {

enum class TextureProcessCode : std::uint8_t {
    // The entry's settings are not image's png settings.
    BadSettings = 1,
    // The source is not a PNG image's PngLoader reads.
    BadSource = 2,
    // "compress" with a level 0 whose width or height is not a multiple of 4 (a block-compressed level 0 is whole
    // 4 by 4 blocks: Direct3D requires it).
    NotWholeBlocks = 3,
};

[[nodiscard]] constexpr const char* ToString(const TextureProcessCode code) noexcept {
    switch (code) {
    case TextureProcessCode::BadSettings: return "BadSettings";
    case TextureProcessCode::BadSource: return "BadSource";
    case TextureProcessCode::NotWholeBlocks: return "NotWholeBlocks";
    }
    return "Unknown";
}

using TextureProcessFailure = Engine::Base::Error<TextureProcessCode>;

// The source is deployed as it is.
struct Kept final {
    [[nodiscard]] friend bool operator==(const Kept&, const Kept&) = default;
};

using TextureResult = std::variant<Kept, Engine::Image::ImageData>;

// source names the file in messages. The same bytes and settings give the same result.
[[nodiscard]] Engine::Base::Result<TextureResult, TextureProcessFailure> ProcessTexture(
    std::span<const std::byte> png, std::optional<std::string_view> settingsJson, std::string_view source);

} // namespace GYO::Plugins::Cvtt
