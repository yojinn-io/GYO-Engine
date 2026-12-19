#include "TextureProcess.hpp"

#include <string>
#include <utility>
#include <vector>

#include "adapters/cvtt/CvttEncode.hpp"
#include "engine/asset/LoadContext.hpp"
#include "engine/image/PngLoader.hpp"

namespace GYO::Plugins::Cvtt {
namespace {

namespace Image = Engine::Image;
namespace Base = Engine::Base;

Base::Err<TextureProcessFailure> Fail(const TextureProcessCode code, std::string message, const std::string_view source,
                                      std::string detail) {
    return Base::Err(TextureProcessFailure::Make(code, std::move(message), std::string(source) + ": " + detail));
}

} // namespace

Base::Result<TextureResult, TextureProcessFailure> ProcessTexture(const std::span<const std::byte> png,
                                                                 const std::optional<std::string_view> settingsJson,
                                                                 const std::string_view source) {
    const Image::PngLoader loader;
    const auto settings = loader.ParseSettings(settingsJson);
    if (!settings) {
        return Fail(TextureProcessCode::BadSettings, "the settings are not image's png settings", source,
                    Base::Describe(settings.error()));
    }
    if (!settings->compress && !settings->mipmaps) return TextureResult{Kept{}};
    Engine::Asset::LoadContext context(Engine::Asset::AssetId("cvtt.texture"), std::string(source),
                                       Image::PngLoader::kDefaultMaxBytes);
    auto image = loader.Load(png, *settings, context);
    if (!image) {
        return Fail(TextureProcessCode::BadSource, "the source is not a PNG image's PngLoader reads", source, Base::Describe(image.error()));
    }
    if (!settings->compress) return TextureResult{std::move(*image)};
    const std::uint32_t width = image->Width();
    const std::uint32_t height = image->Height();
    if (width % 4 != 0 || height % 4 != 0) {
        return Fail(TextureProcessCode::NotWholeBlocks,
                    "a compressed image's width and height are multiples of 4 (4 by 4 blocks)", source,
                    std::to_string(width) + "x" + std::to_string(height));
    }
    const Image::ImageFormat format = settings->normalMap ? Image::ImageFormat::Bc5 : Image::ImageFormat::Bc7;
    std::vector<std::uint8_t> blocks;
    for (std::uint32_t level = 0; level < image->LevelCount(); ++level) {
        const std::uint32_t w = Image::LevelExtent(width, level);
        const std::uint32_t h = Image::LevelExtent(height, level);
        const std::vector<std::uint8_t> encoded = format == Image::ImageFormat::Bc5 ? Detail::EncodeBc5(image->Level(level), w, h)
                                                                                    : Detail::EncodeBc7(image->Level(level), w, h);
        blocks.insert(blocks.end(), encoded.begin(), encoded.end());
    }
    return TextureResult{Image::ImageData(width, height, image->GetColorSpace(), format, image->LevelCount(), std::move(blocks))};
}

} // namespace GYO::Plugins::Cvtt
