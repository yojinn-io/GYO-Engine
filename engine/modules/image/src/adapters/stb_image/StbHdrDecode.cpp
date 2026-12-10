// The HDR adapter of stb_image (HdrDecode.hpp; Design Invariant IM-1): its own copy of the decoder, HDR alone, every
// function internal (STB_IMAGE_STATIC), so a tool linking both it and GYO::Image has one PNG decoder and one HDR
// decoder, each private to its unit.
#define STB_IMAGE_STATIC
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_HDR
#define STBI_NO_STDIO
#define STBI_NO_FAILURE_STRINGS
#define STBI_MAX_DIMENSIONS 16384
#include <stb_image.h>

#include <limits>

#include "engine/image/HdrDecode.hpp"

namespace GYO::Engine::Image {

Base::Result<HdrPixels, HdrDecodeFailure> DecodeHdr(const std::span<const std::byte> bytes) {
    if (bytes.size() > static_cast<std::size_t>(std::numeric_limits<int>::max())) {
        return Base::Err(HdrDecodeFailure::Make(HdrDecodeCode::BadSource, "the file is too large"));
    }
    const auto* data = reinterpret_cast<const stbi_uc*>(bytes.data());
    const int length = static_cast<int>(bytes.size());
    if (stbi_is_hdr_from_memory(data, length) == 0) {
        return Base::Err(HdrDecodeFailure::Make(HdrDecodeCode::BadSource, "not a Radiance HDR file"));
    }
    int width = 0;
    int height = 0;
    int channels = 0;
    float* decoded = stbi_loadf_from_memory(data, length, &width, &height, &channels, 3);
    if (decoded == nullptr || width <= 0 || height <= 0) {
        stbi_image_free(decoded);
        return Base::Err(HdrDecodeFailure::Make(HdrDecodeCode::BadSource, "the decoder refused the HDR file"));
    }
    HdrPixels out;
    out.width = static_cast<std::uint32_t>(width);
    out.height = static_cast<std::uint32_t>(height);
    out.rgb.assign(decoded, decoded + static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 3);
    stbi_image_free(decoded);
    return out;
}

} // namespace GYO::Engine::Image
