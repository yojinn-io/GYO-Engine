#include "asset_builder/Import.hpp"

#include "asset_builder/Registration.hpp"

#include "ContentAccess.hpp"
#include "FileAccess.hpp"
#include "Loaders.hpp"

#include "engine/asset/Catalog.hpp"
#include "engine/asset/ContentPath.hpp"

#include <array>
#include <utility>
#include <vector>

namespace asset_builder {
namespace {

namespace Asset = GYO::Engine::Asset;
namespace Base = GYO::Engine::Base;

} // namespace

Result<ImportReport> ImportAsset(const ImportRequest& request) {
    auto content = detail::ReadContentRoot(request.contentRoot);
    if (!content) return Base::Err(std::move(content).error());
    RegistrationRequest registration{request.id, request.type, request.path, request.catalog, std::nullopt};
    if (request.settings) {
        auto settings = CompactSettings(*request.settings);
        if (!settings) return Base::Err(std::move(settings).error());
        registration.settings = std::move(settings).value();
    }
    auto plan = PlanRegistration(*content, registration);
    if (!plan) return Base::Err(std::move(plan).error());

    const std::string& catalogName = content->manifest.catalogs[plan->catalog];
    const std::string catalogPath = Asset::JoinContentRoot(request.contentRoot, catalogName);
    auto catalogText = detail::ReadCatalogText(request.contentRoot, *content, plan->catalog);
    if (!catalogText) return Base::Err(std::move(catalogText).error());
    auto edited = EditCatalogText(*catalogText, registration);
    if (!edited) return Base::Err(std::move(edited).error());
    Asset::Content planned = *content;
    planned.catalogs[plan->catalog] = PlannedCatalog(content->catalogs[plan->catalog], registration);
    const Asset::CatalogEntry* entry = detail::FindEntry(planned, request.id);

    ImportReport report;
    report.outputPath = Asset::JoinContentRoot(request.contentRoot, request.path);
    report.catalog = catalogName;
    const std::array<std::string, 1> own{request.id};
    if (auto kept = detail::RefuseKeptFile(request.contentRoot, *content, report.outputPath, own, ErrorCode::InvalidImport);
        !kept) {
        return Base::Err(std::move(kept).error());
    }
    auto source = detail::Resolved(request.file);
    if (!source) return Base::Err(std::move(source).error());
    auto output = detail::Resolved(report.outputPath);
    if (!output) return Base::Err(std::move(output).error());
    report.copied = *source != *output;

    auto bytes = detail::ReadFile(request.file);
    if (!bytes) return Base::Err(std::move(bytes).error());
    if (auto checked = detail::CheckAsLoaded(*entry, *bytes, ErrorCode::InvalidImport); !checked) return Base::Err(std::move(checked).error());

    if (report.copied) {
        if (auto written = detail::WriteFileReplacing(report.outputPath, *bytes); !written) {
            return Base::Err(std::move(written).error());
        }
    }
    if (*edited != *catalogText) {
        if (auto written = detail::WriteFileReplacing(catalogPath, detail::AsBytes(*edited)); !written) {
            Error error = std::move(written).error();
            if (report.copied) error.detail += "; the file was written: " + report.outputPath;
            return Base::Err(std::move(error));
        }
    }
    auto reread = detail::ReadContentRoot(request.contentRoot);
    if (!reread || *reread != planned) {
        return Base::Err(Error::Make(ErrorCode::WriteFailed, "the content root does not read back as written",
                                     "written: " + report.outputPath + ", " + catalogPath));
    }
    report.added = !plan->update;
    report.previousPath = std::move(plan->previousPath);
    return report;
}

} // namespace asset_builder
