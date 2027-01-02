#include "editor/assets/Checks.hpp"

#include "AssetWordsText.hpp"

#include "audio_editor/Edit.hpp"

#include "engine/asset/LoadContext.hpp"
#include "engine/audio/AudioFormat.hpp"
#include "engine/audio/WavLoader.hpp"
#include "engine/base/Assert.hpp"
#include "engine/base/Error.hpp"
#include "engine/image/PngLoader.hpp"
#include "engine/model/FbxLoader.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <span>
#include <utility>
#include <vector>

namespace editor::assets {
namespace {

namespace Asset = GYO::Engine::Asset;
namespace Audio = GYO::Engine::Audio;
namespace Base = GYO::Engine::Base;
namespace Image = GYO::Engine::Image;

std::span<const std::byte> BytesIn(const std::string_view text) {
    return std::as_bytes(std::span(text.data(), text.size()));
}

// As the game reads it.
template <class Loader>
auto Load(const std::string_view bytes) {
    Asset::LoadContext context(Asset::AssetId("incoming"), "incoming", Loader::kDefaultMaxBytes);
    return Loader().Load(BytesIn(bytes), typename Loader::Settings{}, context);
}

Checked Wrong(Phrase message, std::string detail = {}) {
    return {.problems = {{.message = std::move(message), .detail = std::move(detail)}}};
}

// The samples of a source that is a clip already; none when it has to be converted.
std::optional<std::vector<std::int16_t>> SamplesAsTheyAre(const audio_editor::DecodedWav& wav) {
    if (wav.sampleRate != Audio::kSampleRate || wav.format != audio_editor::SampleFormat::Integer || wav.bits != 16) return std::nullopt;
    std::vector<std::int16_t> samples;
    samples.reserve(wav.Frames() * wav.planes.size());
    for (std::size_t frame = 0; frame < wav.Frames(); ++frame) {
        for (const std::vector<double>& plane : wav.planes) samples.push_back(static_cast<std::int16_t>(plane[frame] * 32768.0));
    }
    return samples;
}

// The chunks that say what the picture is, those of its colours with them.
constexpr std::array<std::string_view, 10> kPictureChunks{"IHDR", "PLTE", "tRNS", "IDAT", "IEND", "sRGB", "gAMA", "cHRM", "iCCP", "sBIT"};
constexpr std::size_t kMegabyte = std::size_t{1024} * 1024U;
constexpr std::size_t kSignatureBytes = 8;
constexpr std::size_t kChunkBytes = 12; // its length, its name and its checksum

std::size_t NumberAt(const std::string_view png, const std::size_t at) {
    std::size_t number = 0;
    for (std::size_t index = 0; index < 4; ++index) number = number << 8U | static_cast<unsigned char>(png[at + index]);
    return number;
}

// None when its chunks do not go through to the end.
std::optional<std::string> PictureAlone(const std::string_view png) {
    std::string alone(png.substr(0, kSignatureBytes));
    for (std::size_t at = kSignatureBytes; at + kChunkBytes <= png.size();) {
        const std::size_t length = NumberAt(png, at);
        if (length > png.size() - at - kChunkBytes) return std::nullopt;
        const std::string_view name = png.substr(at + 4, 4);
        if (std::ranges::find(kPictureChunks, name) != kPictureChunks.end()) alone += png.substr(at, length + kChunkBytes);
        if (name == "IEND") return alone;
        at += length + kChunkBytes;
    }
    return std::nullopt;
}

} // namespace

const Words& OwnWords() {
    static const Words words = [] {
        auto own = Words::Parse(detail::AssetWordsText());
        GYO_ASSERT(own.has_value()); // part of the program
        return std::move(*own);
    }();
    return words;
}

const Words& AllWords() {
    static const Words words = [] {
        auto both = Words::Foundation().With(OwnWords());
        GYO_ASSERT(both.has_value());
        return std::move(*both);
    }();
    return words;
}

std::size_t MostBytesOf(const AssetHolds holds, const bool isPicture) {
    if (isPicture) return Image::PngLoader::kDefaultMaxBytes;
    return holds == AssetHolds::Sound ? Audio::WavLoader::kDefaultMaxBytes : GYO::Engine::Model::FbxLoader::kDefaultMaxBytes;
}

Problems CheckSize(const std::uint64_t bytes, const std::size_t most) {
    if (bytes < kLargeBytes) return {};
    const std::string size = std::to_string(bytes / kMegabyte);
    if (bytes < most + std::uint64_t{1}) return {{.severity = Severity::Warning, .message = Phrase{"asset.big", {{"size", size}}}}};
    return Wrong({"asset.too_big", {{"size", size}, {"most", std::to_string((most + kMegabyte / 2) / kMegabyte)}}}).problems;
}

Checked CheckSound(const std::string_view wav, const std::string_view name) {
    const auto refuse = [](const auto& error) { return Wrong({"asset.not_wav", {}}, Base::Describe(error)); };
    const auto source = audio_editor::DecodeWav(BytesIn(wav));
    if (!source) return refuse(source.error());
    for (const std::vector<double>& plane : source->planes) {
        if (!std::ranges::all_of(plane, [](const double sample) { return std::isfinite(sample); })) {
            return Wrong({"asset.not_wav", {}}, "a sample is not a number");
        }
    }
    // Before it is made: a source can say that a few samples are hours.
    const double bytesToBe = static_cast<double>(source->Frames()) * Audio::kSampleRate / source->sampleRate * static_cast<double>(source->planes.size() * 2);
    Problems problems = CheckSize(static_cast<std::uint64_t>(bytesToBe), MostBytesOf(AssetHolds::Sound, false));
    if (HasErrorIn(problems, {})) return {.problems = std::move(problems)};
    if (audio_editor::Peak(*source) > 1.0) problems.push_back({.severity = Severity::Warning, .message = Phrase{"asset.too_loud", {}}});
    auto samples = SamplesAsTheyAre(*source);
    if (!samples) {
        auto clip = audio_editor::RenderClip(*source, {}, audio_editor::DitherSeed(name));
        if (!clip) return refuse(clip.error());
        samples = std::move(clip->samples);
    }
    const auto channels = static_cast<std::uint16_t>(source->planes.size());
    const std::vector<std::byte> bytes = audio_editor::EncodePcm16Wav(channels, Audio::kSampleRate, *samples);
    Checked checked{.bytes = std::string(reinterpret_cast<const char*>(bytes.data()), bytes.size()), .problems = std::move(problems)};
    if (const auto clip = Load<Audio::WavLoader>(checked.bytes); !clip) return refuse(clip.error());
    checked.sound = {static_cast<double>(samples->size() / channels) / Audio::kSampleRate, channels, Load<Audio::WavLoader>(wav).has_value()};
    return checked;
}

Checked CheckPicture(const std::string_view png) {
    if (png.starts_with("\xFF\xD8\xFF")) return Wrong({"asset.is_jpeg", {}});
    const auto before = Load<Image::PngLoader>(png);
    if (!before) {
        if (before.error().code != Image::PngLoaderCode::TooLarge) return Wrong({"asset.not_png", {}}, Base::Describe(before.error()));
        // They are the first two of the header, which has been read by then.
        return Wrong({"asset.too_wide", {{"size", std::to_string(NumberAt(png, 16)) + " × " + std::to_string(NumberAt(png, 20))},
                                         {"most", std::to_string(Image::PngLoader::kMaxDimension)}}});
    }
    auto alone = PictureAlone(png);
    if (!alone) return Wrong({"asset.not_png", {}}, "it is cut off");
    if (const auto after = Load<Image::PngLoader>(*alone); !after || *after != *before) {
        return Wrong({"asset.not_png", {}}, "it is another picture without its other chunks");
    }
    Problems problems = CheckSize(alone->size(), MostBytesOf(AssetHolds::Model, true));
    if (HasErrorIn(problems, {})) return {.problems = std::move(problems)};
    return {.bytes = std::move(*alone), .problems = std::move(problems), .picture = PictureFacts{before->Width(), before->Height()}};
}

std::string LowerCase(const std::string_view text) {
    std::string lower(text);
    std::ranges::transform(lower, lower.begin(), [](const char one) { return one >= 'A' && one <= 'Z' ? static_cast<char>(one - 'A' + 'a') : one; });
    return lower;
}

std::optional<std::string> AssetName(const std::string_view written) {
    std::string name(written);
    std::ranges::replace(name, ' ', '_');
    const auto isTaken = [](const char one) {
        return (one >= 'a' && one <= 'z') || (one >= 'A' && one <= 'Z') || (one >= '0' && one <= '9') || one == '_' || one == '-' || one == '.';
    };
    if (name.empty() || !std::ranges::all_of(name, isTaken) || name.find_first_not_of("._-") == std::string::npos) return std::nullopt;
    // A device to Windows whatever comes after the '.', so that no checkout there would have the file.
    const std::string device = LowerCase(std::string_view(name).substr(0, name.find('.')));
    if (device == "con" || device == "prn" || device == "aux" || device == "nul") return std::nullopt;
    if (device.size() == 4 && (device.starts_with("com") || device.starts_with("lpt")) && device[3] >= '1' && device[3] <= '9') return std::nullopt;
    return name;
}

std::optional<std::string> SetName(const std::string_view written) {
    auto name = AssetName(written);
    if (!name) return std::nullopt;
    std::ranges::replace_if(*name, [](const char one) { return one == '-' || one == '.'; }, '_');
    return LowerCase(*name);
}

} // namespace editor::assets
