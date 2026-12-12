#include "audio_editor/SoundExport.hpp"

#include "audio_editor/Conversion.hpp"
#include "audio_editor/Wav.hpp"

#include "FileAccess.hpp"

#include <span>
#include <utility>
#include <vector>

namespace audio_editor {
namespace {

namespace Base = GYO::Engine::Base;

} // namespace

std::uint64_t OutputDitherSeed(const std::string_view outputPath) noexcept {
    const std::size_t slash = outputPath.find_last_of("/\\");
    return DitherSeed(slash == std::string_view::npos ? outputPath : outputPath.substr(slash + 1));
}

Result<ExportReport> ExportSound(const ExportRequest& request) {
    if (request.outputPath.empty()) return Base::Err(Error::Make(ErrorCode::InvalidOutput, "no output file is chosen"));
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
