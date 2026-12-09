#include "audio_editor/SoundExport.hpp"

#include "audio_editor/Conversion.hpp"
#include "audio_editor/Registration.hpp"
#include "audio_editor/Wav.hpp"

#include "FileAccess.hpp"

#include "engine/asset/Catalog.hpp"
#include "engine/asset/ContentPath.hpp"

#include <span>
#include <string_view>
#include <utility>
#include <vector>

namespace audio_editor {
namespace {

namespace Asset = GYO::Engine::Asset;
namespace Base = GYO::Engine::Base;

// The sound loader's one format: a path's extension is the format of an entry without one.
constexpr std::string_view kWavFormat = "wav";

Result<Asset::Content> ReadContentRoot(const std::string& root) {
    auto content = Asset::ReadContent(root);
    if (!content) {
        const ErrorCode code = content.error().code == Asset::CatalogFailureCode::Unreadable ? ErrorCode::ReadFailed
                                                                                             : ErrorCode::InvalidCatalog;
        return Base::Err(Error::Make(code, "the content root is not readable as asset content",
                                     Base::CauseDetail(content.error(), root)));
    }
    return std::move(content).value();
}

std::string_view AsText(const std::vector<std::byte>& bytes) {
    return {reinterpret_cast<const char*>(bytes.data()), bytes.size()};
}

} // namespace

Result<ExportReport> ExportSound(const ExportRequest& request) {
    if (Asset::PathExtension(request.path) != kWavFormat) {
        return Base::Err(Error::Make(ErrorCode::InvalidRegistration, "a sound's path ends in .wav", request.path));
    }
    auto content = ReadContentRoot(request.contentRoot);
    if (!content) return Base::Err(std::move(content).error());
    const RegistrationRequest registration{request.id, std::string(kSoundType), request.path, request.catalog};
    auto plan = PlanRegistration(*content, registration);
    if (!plan) return Base::Err(std::move(plan).error());

    const std::string& catalogName = content->manifest.catalogs[plan->catalog];
    const std::string catalogPath = Asset::JoinContentRoot(request.contentRoot, catalogName);
    auto catalogText = detail::ReadFile(catalogPath);
    if (!catalogText) return Base::Err(std::move(catalogText).error());
    auto edited = EditCatalogText(AsText(*catalogText), *plan, registration);
    if (!edited) return Base::Err(std::move(edited).error());
    Asset::Content planned = *content;
    planned.catalogs[plan->catalog] = PlannedCatalog(content->catalogs[plan->catalog], *plan, registration);
    if (auto valid = Asset::ValidateContent(planned); !valid) {
        return Base::Err(Error::Make(ErrorCode::InvalidRegistration, "the content would break the catalog's rules",
                                     Base::CauseDetail(valid.error(), request.id)));
    }

    ExportReport report;
    report.outputPath = Asset::JoinContentRoot(request.contentRoot, request.path);
    report.catalog = catalogName;
    auto output = detail::Resolved(report.outputPath);
    if (!output) return Base::Err(std::move(output).error());
    std::vector<std::string> kept{request.sourcePath,
                                  Asset::JoinContentRoot(request.contentRoot, Asset::kContentManifestName)};
    for (const std::string& name : content->manifest.catalogs) {
        kept.push_back(Asset::JoinContentRoot(request.contentRoot, name));
    }
    for (const std::string& path : kept) {
        auto resolved = detail::Resolved(path);
        if (!resolved) return Base::Err(std::move(resolved).error());
        if (*resolved == *output) {
            return Base::Err(Error::Make(ErrorCode::InvalidRegistration,
                                         "the clip would overwrite its source, content.json or a catalog",
                                         report.outputPath));
        }
    }

    auto sourceBytes = detail::ReadFile(request.sourcePath);
    if (!sourceBytes) return Base::Err(std::move(sourceBytes).error());
    auto decoded = DecodeWav(*sourceBytes);
    if (!decoded) {
        Error error = std::move(decoded).error();
        error.detail = request.sourcePath;
        return Base::Err(std::move(error));
    }
    auto rendered = RenderClip(*decoded, request.settings, DitherSeed(request.id));
    if (!rendered) return Base::Err(std::move(rendered).error());
    const ConvertedClip& clip = *rendered;

    const std::vector<std::byte> wav = EncodePcm16Wav(clip.channels, clip.sampleRate, clip.samples);
    if (auto written = detail::WriteFileReplacing(report.outputPath, wav); !written) {
        return Base::Err(std::move(written).error());
    }
    if (auto written = detail::WriteFileReplacing(catalogPath, std::as_bytes(std::span(edited->data(), edited->size())));
        !written) {
        return Base::Err(std::move(written).error());
    }
    auto reread = ReadContentRoot(request.contentRoot);
    if (!reread) return Base::Err(std::move(reread).error());
    if (*reread != planned) {
        return Base::Err(Error::Make(ErrorCode::InvalidCatalog, "the content read back is not what was written",
                                     catalogPath));
    }

    report.sourceRate = decoded->sampleRate;
    report.sourceFormatTag = decoded->formatTag;
    report.sourceBits = decoded->bits;
    report.channels = clip.channels;
    report.outputRate = clip.sampleRate;
    report.frames = clip.Frames();
    report.saturated = clip.saturated;
    report.added = !plan->entry.has_value();
    report.previousPath = std::move(plan->previousPath);
    return report;
}

} // namespace audio_editor
