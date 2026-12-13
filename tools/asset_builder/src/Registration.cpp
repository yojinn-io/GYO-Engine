#include "asset_builder/Registration.hpp"

#include "engine/asset/AssetId.hpp"
#include "engine/asset/ContentPath.hpp"
#include "engine/json/Document.hpp"
#include "engine/json/Writer.hpp"

#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace asset_builder {
namespace {

namespace Asset = GYO::Engine::Asset;
namespace Base = GYO::Engine::Base;
namespace Json = GYO::Engine::Json;

Error Refused(std::string message, std::string detail = {}) {
    return Error::Make(ErrorCode::InvalidRegistration, std::move(message), std::move(detail));
}

// The entry of a catalog with that id.
std::optional<std::size_t> EntryOf(const Asset::Catalog& catalog, const std::string_view id) {
    for (std::size_t index = 0; index < catalog.assets.size(); ++index) {
        if (catalog.assets[index].id.Text() == id) return index;
    }
    return std::nullopt;
}

bool IsAssetPath(const std::string_view path) noexcept {
    return Asset::IsRelativeContentPath(path) && path != Asset::kContentManifestName;
}

} // namespace

Result<RegistrationPlan> PlanRegistration(const Asset::Content& content, const RegistrationRequest& request) {
    if (!Asset::IsValidAssetId(request.id)) {
        return Base::Err(Refused("an asset id is ASCII [a-z0-9._-], 1 to " + std::to_string(Asset::kMaxAssetIdLength) +
                                     " characters",
                                 request.id));
    }
    if (request.type.empty()) return Base::Err(Refused("the asset type is empty", request.id));
    if (!IsAssetPath(request.path)) return Base::Err(Refused("not a relative content path", request.path));
    if (request.settings) {
        auto compact = CompactSettings(*request.settings);
        if (!compact) return Base::Err(std::move(compact).error());
        if (*compact != *request.settings) return Base::Err(Refused("the settings are not compact JSON", *request.settings));
    }
    const std::vector<std::string>& names = content.manifest.catalogs;
    if (names.empty()) return Base::Err(Refused("content.json lists no catalog"));

    std::optional<std::size_t> named;
    if (request.catalog) {
        for (std::size_t index = 0; index < names.size(); ++index) {
            if (names[index] == *request.catalog) named = index;
        }
        if (!named) return Base::Err(Refused("content.json lists no such catalog", *request.catalog));
    }

    RegistrationPlan plan{named.value_or(0), false, std::nullopt};
    for (std::size_t catalog = 0; catalog < content.catalogs.size(); ++catalog) {
        const std::vector<Asset::CatalogEntry>& entries = content.catalogs[catalog].assets;
        for (std::size_t index = 0; index < entries.size(); ++index) {
            const Asset::CatalogEntry& existing = entries[index];
            if (existing.id.Text() == request.id) {
                if (existing.type != request.type) {
                    return Base::Err(Refused("the id is registered with another type",
                                             request.id + " is " + existing.type + " in " + names[catalog]));
                }
                if (named && *named != catalog) {
                    return Base::Err(Refused("the id is registered in another catalog",
                                             request.id + " is in " + names[catalog]));
                }
                plan.catalog = catalog;
                plan.update = true;
                if (existing.path != request.path) plan.previousPath = existing.path;
            } else if (existing.path == request.path) {
                return Base::Err(Refused("the path is registered under another id",
                                         request.path + " is " + existing.id.Text() + " in " + names[catalog]));
            }
        }
    }
    return plan;
}

Result<std::string> CompactSettings(const std::string_view json) {
    auto document = Json::Parse(json);
    if (!document || document->Root().GetKind() != Json::Kind::Object) {
        return Base::Err(Refused("the settings are not a JSON object", std::string(json)));
    }
    std::string out;
    Json::Writer writer(out);
    Json::WriteValue(writer, document->Root());
    if (auto done = writer.Finish(); !done) {
        return Base::Err(Refused("the settings cannot be written as JSON", Base::CauseDetail(done.error(), json)));
    }
    return out;
}

Asset::Catalog PlannedCatalog(const Asset::Catalog& catalog, const std::span<const RegistrationRequest> requests) {
    Asset::Catalog planned = catalog;
    for (const RegistrationRequest& request : requests) {
        if (const std::optional<std::size_t> entry = EntryOf(planned, request.id)) {
            planned.assets[*entry].path = request.path;
            if (request.settings) planned.assets[*entry].settings = request.settings;
        } else {
            planned.assets.push_back(
                Asset::CatalogEntry{Asset::AssetId(request.id), request.type, request.path, {}, request.settings, {}});
        }
    }
    return planned;
}

Asset::Catalog PlannedCatalog(const Asset::Catalog& catalog, const RegistrationRequest& request) {
    return PlannedCatalog(catalog, std::span(&request, 1));
}

} // namespace asset_builder
