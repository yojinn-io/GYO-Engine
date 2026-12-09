#include "audio_editor/SoundExport.hpp"

#include "audio_editor/Conversion.hpp"
#include "audio_editor/Registration.hpp"
#include "audio_editor/Wav.hpp"

#include "FileAccess.hpp"

#include "engine/asset/Catalog.hpp"
#include "engine/asset/ContentPath.hpp"
#include "engine/audio/WavLoader.hpp"

#include <span>
#include <string_view>
#include <utility>
#include <vector>

namespace audio_editor {
namespace {

namespace Asset = GYO::Engine::Asset;
namespace Base = GYO::Engine::Base;
using GYO::Engine::Audio::WavLoader;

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

// The files a clip may not replace: the source, content.json, every catalog and every other registered asset's file.
std::vector<std::string> KeptFiles(const ExportRequest& request, const Asset::Content& content) {
    std::vector<std::string> kept{request.sourcePath,
                                  Asset::JoinContentRoot(request.contentRoot, Asset::kContentManifestName)};
    for (const std::string& name : content.manifest.catalogs) {
        kept.push_back(Asset::JoinContentRoot(request.contentRoot, name));
    }
    for (const Asset::Catalog& catalog : content.catalogs) {
        for (const Asset::CatalogEntry& entry : catalog.assets) {
            if (entry.id.Text() != request.id) kept.push_back(Asset::JoinContentRoot(request.contentRoot, entry.path));
        }
    }
    return kept;
}

} // namespace

Result<ExportReport> ExportSound(const ExportRequest& request) {
    if (Asset::PathExtension(request.path) != WavLoader::kFormats.front()) {
        return Base::Err(Error::Make(ErrorCode::InvalidRegistration,
                                     "a sound's path ends in ." + std::string(WavLoader::kFormats.front()), request.path));
    }
    auto content = ReadContentRoot(request.contentRoot);
    if (!content) return Base::Err(std::move(content).error());
    const RegistrationRequest registration{request.id, std::string(WavLoader::kTypeName), request.path,
                                           request.catalog};
    auto plan = PlanRegistration(*content, registration);
    if (!plan) return Base::Err(std::move(plan).error());

    const std::string& catalogName = content->manifest.catalogs[plan->catalog];
    const std::string catalogPath = Asset::JoinContentRoot(request.contentRoot, catalogName);
    auto catalogText = detail::ReadFile(catalogPath);
    if (!catalogText) return Base::Err(std::move(catalogText).error());
    // The plan was made from the first read; the text must still be that catalog.
    auto catalog = Asset::ParseCatalog(AsText(*catalogText));
    if (!catalog || *catalog != content->catalogs[plan->catalog]) {
        return Base::Err(Error::Make(ErrorCode::InvalidCatalog, "the catalog changed while it was read", catalogPath));
    }
    auto edited = EditCatalogText(AsText(*catalogText), registration);
    if (!edited) return Base::Err(std::move(edited).error());
    Asset::Content planned = *content;
    planned.catalogs[plan->catalog] = PlannedCatalog(*catalog, registration);

    ExportReport report;
    report.outputPath = Asset::JoinContentRoot(request.contentRoot, request.path);
    report.catalog = catalogName;
    auto output = detail::Resolved(report.outputPath);
    if (!output) return Base::Err(std::move(output).error());
    for (const std::string& path : KeptFiles(request, *content)) {
        auto resolved = detail::Resolved(path);
        if (!resolved) return Base::Err(std::move(resolved).error());
        if (*resolved == *output) {
            return Base::Err(Error::Make(ErrorCode::InvalidRegistration,
                                         "the clip would replace its source, content.json, a catalog or another asset",
                                         report.outputPath + " is " + path));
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
        Error error = std::move(written).error();
        error.detail += "; the clip was written: " + report.outputPath;
        return Base::Err(std::move(error));
    }
    auto reread = ReadContentRoot(request.contentRoot);
    if (!reread || *reread != planned) {
        return Base::Err(Error::Make(ErrorCode::WriteFailed, "the content root does not read back as written",
                                     "written: " + report.outputPath + ", " + catalogPath));
    }

    report.sourceRate = decoded->sampleRate;
    report.sourceFormat = decoded->format;
    report.sourceBits = decoded->bits;
    report.channels = clip.channels;
    report.outputRate = clip.sampleRate;
    report.frames = clip.Frames();
    report.saturated = clip.saturated;
    report.added = !plan->update;
    report.previousPath = std::move(plan->previousPath);
    return report;
}

} // namespace audio_editor
