#pragma once

// A Radiance HDR picture (.hdr, RGBE) decoded to linear light, for the tools that bake from one (render's
// environment-light processor, C declaration 4.3 point 6). Not in GYO::Image: the runtime reads no HDR (asset
// declaration 5.11; stb_image there is built without it). A tool links GYO::ImageHdr, whose stb_image is its own
// copy, built with HDR alone and its functions internal (Design Invariant IM-1: stb_image only under image's
// src/adapters/stb_image/).

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

#include "engine/base/Error.hpp"
#include "engine/base/Result.hpp"

namespace GYO::Engine::Image {

// width x height texels of red, green, blue (linear light), row 0 the top row.
struct HdrPixels final {
    std::uint32_t width = 0;
    std::uint32_t height = 0;
    std::vector<float> rgb;
};

enum class HdrDecodeCode : std::uint8_t {
    // The bytes are not a Radiance HDR file the decoder reads.
    BadSource = 1,
};

[[nodiscard]] constexpr std::string_view ToString(const HdrDecodeCode code) noexcept {
    switch (code) {
    case HdrDecodeCode::BadSource: return "BadSource";
    }
    return "Unknown";
}

using HdrDecodeFailure = Base::Error<HdrDecodeCode>;

// Keeps no state between calls and may run on many threads at once.
[[nodiscard]] Base::Result<HdrPixels, HdrDecodeFailure> DecodeHdr(std::span<const std::byte> bytes);

} // namespace GYO::Engine::Image
