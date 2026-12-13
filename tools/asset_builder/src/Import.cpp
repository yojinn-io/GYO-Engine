#include "asset_builder/Import.hpp"

#include "asset_builder/Registration.hpp"

#include "ContentAccess.hpp"
#include "ContentWrite.hpp"
#include "FileAccess.hpp"
#include "Loaders.hpp"

#include "engine/asset/Catalog.hpp"
#include "engine/asset/ContentPath.hpp"

#include <array>
#include <span>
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
    auto plan = detail::PlanCatalogEdits(*content, std::span(&registration, 1));
    if (!plan) return Base::Err(std::move(plan).error());
    RegistrationPlan& registered = plan->registrations.front();

    ImportReport report;
    report.outputPath = Asset::JoinContentRoot(request.contentRoot, request.path);
    report.catalog = content->manifest.catalogs[registered.catalog];
    const std::array<std::string, 1> target{request.path};
    if (auto spelled = detail::CheckSpelling(request.contentRoot, target); !spelled) {
        return Base::Err(std::move(spelled).error());
    }
    auto kept = detail::KeptFiles::Of(request.contentRoot, *content, {});
    if (!kept) return Base::Err(std::move(kept).error());
    const std::array<std::string, 1> own{request.id};
    if (auto refused = kept->Refuse(report.outputPath, own); !refused) return Base::Err(std::move(refused).error());
    auto source = detail::Resolved(request.file);
    if (!source) return Base::Err(std::move(source).error());
    auto output = detail::Resolved(report.outputPath);
    if (!output) return Base::Err(std::move(output).error());
    report.copied = *source != *output;

    auto bytes = detail::ReadFile(request.file);
    if (!bytes) return Base::Err(std::move(bytes).error());
    const Asset::CatalogEntry* entry = detail::FindEntry(plan->planned, request.id);
    if (auto checked = detail::CheckAsLoaded(*entry, *bytes, ErrorCode::InvalidImport); !checked) return Base::Err(std::move(checked).error());

    std::vector<detail::FileWrite> files;
    if (report.copied) files.push_back({request.path, *bytes});
    auto written = detail::WriteContent(request.contentRoot, *content, files, plan->edits, plan->planned);
    if (!written) return Base::Err(std::move(written).error());
    report.added = !registered.update;
    report.previousPath = std::move(registered.previousPath);
    return report;
}

} // namespace asset_builder
