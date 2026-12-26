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

namespace Audio = GYO::Engine::Audio;

// The path's extension is one the sound loader takes (WavLoader::kFormats), in any case.
bool IsSoundName(const std::string_view path) {
    const std::string extension = detail::Extension(path);
    return std::find(Audio::WavLoader::kFormats.begin(), Audio::WavLoader::kFormats.end(), extension) !=
           Audio::WavLoader::kFormats.end();
}

} // namespace

std::uint64_t SourceDitherSeed(const std::string_view sourcePath) noexcept { return DitherSeed(detail::FileName(sourcePath)); }

Result<ExportReport> ExportSound(const ExportRequest& request) {
    if (request.outputPath.empty()) return Base::Err(Error::Make(ErrorCode::InvalidOutput, "no output file is chosen"));
    if (!IsSoundName(request.outputPath)) {
        return Base::Err(Error::Make(ErrorCode::InvalidOutput, "the clip's file is not named as the sound loader reads it",
                                     request.outputPath));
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
    auto rendered = RenderClip(*decoded, request.settings, SourceDitherSeed(request.sourcePath));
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
