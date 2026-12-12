#include "audio_editor/SoundExport.hpp"

#include "audio_editor/Conversion.hpp"
#include "audio_editor/Wav.hpp"

#include "FileAccess.hpp"

#include "engine/audio/WavLoader.hpp"

#include <algorithm>
#include <cctype>
#include <span>
#include <utility>
#include <vector>

namespace audio_editor {
namespace {

namespace Base = GYO::Engine::Base;

// The last name of a path, either separator.
std::string_view FileName(const std::string_view path) noexcept {
    const std::size_t slash = path.find_last_of("/\\");
    return slash == std::string_view::npos ? path : path.substr(slash + 1);
}

// The name ends in ".wav", in any case: what the sound loader takes (WavLoader::kFormats).
bool IsWavName(const std::string_view name) {
    const std::size_t dot = name.rfind('.');
    if (dot == std::string_view::npos) return false;
    std::string extension(name.substr(dot + 1));
    std::transform(extension.begin(), extension.end(), extension.begin(),
                   [](const unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return extension == GYO::Engine::Audio::WavLoader::kFormats.front();
}

} // namespace

std::uint64_t OutputDitherSeed(const std::string_view outputPath) noexcept { return DitherSeed(FileName(outputPath)); }

Result<ExportReport> ExportSound(const ExportRequest& request) {
    if (request.outputPath.empty()) return Base::Err(Error::Make(ErrorCode::InvalidOutput, "no output file is chosen"));
    if (!IsWavName(FileName(request.outputPath))) {
        return Base::Err(Error::Make(ErrorCode::InvalidOutput, "the clip's file does not end in .wav", request.outputPath));
    }
    auto output = detail::Resolved(request.outputPath);
    if (!output) return Base::Err(std::move(output).error());
    auto source = detail::Resolved(request.sourcePath);
    if (!source) return Base::Err(std::move(source).error());
    if (*source == *output) {
        return Base::Err(Error::Make(ErrorCode::InvalidOutput, "the clip would replace its source", request.outputPath));
    }

    auto sourceBytes = detail::ReadFile(request.sourcePath);
    if (!sourceBytes) return Base::Err(std::move(sourceBytes).error());
    auto decoded = DecodeWav(*sourceBytes);
    if (!decoded) {
        Error error = std::move(decoded).error();
        error.detail = request.sourcePath;
        return Base::Err(std::move(error));
    }
    auto rendered = RenderClip(*decoded, request.settings, OutputDitherSeed(request.outputPath));
    if (!rendered) return Base::Err(std::move(rendered).error());
    const ConvertedClip& clip = *rendered;

    const std::vector<std::byte> wav = EncodePcm16Wav(clip.channels, clip.sampleRate, clip.samples);
    if (auto written = detail::WriteFileReplacing(request.outputPath, wav); !written) {
        return Base::Err(std::move(written).error());
    }

    ExportReport report;
    report.outputPath = request.outputPath;
    report.sourceRate = decoded->sampleRate;
    report.sourceFormat = decoded->format;
    report.sourceBits = decoded->bits;
    report.channels = clip.channels;
    report.outputRate = clip.sampleRate;
    report.frames = clip.Frames();
    report.saturated = clip.saturated;
    return report;
}

} // namespace audio_editor
