#include "asset_builder/CatalogEdits.hpp"

#include <algorithm>
#include <utility>

namespace asset_builder {
namespace {

namespace Asset = GYO::Engine::Asset;
namespace Base = GYO::Engine::Base;

// The content with the entries of the ids in removals taken out of their catalogs.
Asset::Content WithoutEntries(const Asset::Content& content, const std::span<const std::string> removals) {
    Asset::Content left = content;
    for (Asset::Catalog& catalog : left.catalogs) {
        std::erase_if(catalog.assets, [&](const Asset::CatalogEntry& entry) {
            return std::find(removals.begin(), removals.end(), entry.id.Text()) != removals.end();
        });
    }
    return left;
}

} // namespace

Result<CatalogPlan> PlanCatalogEdits(const Asset::Content& content, const std::span<const RegistrationRequest> requests,
                                     const std::span<const std::string> removals) {
    CatalogPlan plan;
    plan.planned = WithoutEntries(content, removals);
    for (const RegistrationRequest& request : requests) {
        // Against what the requests before it leave, so an entry one moves away no longer holds its old path.
        auto planned = PlanRegistration(plan.planned, request);
        if (!planned) return Base::Err(std::move(planned).error());
        Asset::Catalog& catalog = plan.planned.catalogs[planned->catalog];
        catalog = PlannedCatalog(catalog, request);
        plan.registrations.push_back(std::move(planned).value());
    }
    for (std::size_t catalog = 0; catalog < content.catalogs.size(); ++catalog) {
        const Asset::Catalog& planned = plan.planned.catalogs[catalog];
        if (planned == content.catalogs[catalog]) continue; // nothing to change: the file is left as it is
        auto text = Asset::WriteCatalog(planned, Asset::CatalogLayout::Lines);
        if (!text) {
            return Base::Err(Error::Make(ErrorCode::InvalidCatalog, "the catalog cannot be written",
                                         content.manifest.catalogs[catalog] + ": " + Base::Describe(text.error())));
        }
        plan.edits.push_back({content.manifest.catalogs[catalog], std::move(text).value()});
    }
    return plan;
}

} // namespace asset_builder
