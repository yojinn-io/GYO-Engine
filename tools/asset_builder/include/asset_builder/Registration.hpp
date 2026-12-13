#pragma once

#include "asset_builder/Error.hpp"

#include "engine/asset/Catalog.hpp"

#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <string_view>

// Registering assets in a content root. The catalog's format, its rules and how it is written are asset's
// (engine/asset/Catalog.hpp); where an entry goes and what is refused is the builder's policy. The builder changes a
// catalog as data (PlannedCatalog) and asset writes it whole.
namespace asset_builder {

struct RegistrationRequest final {
    std::string id;
    std::string type;
    std::string path; // a relative content path
    // The catalog a new id goes to, as content.json lists it; none: the first one listed. An id already registered
    // stays in its catalog, and naming another one is refused.
    std::optional<std::string> catalog{};
    // The entry's settings as compact JSON (CompactSettings): a new entry is written with them, an entry already
    // registered gets them in place of its own. None: a new entry has none, a registered one keeps its own.
    std::optional<std::string> settings{};
};

struct RegistrationPlan final {
    std::size_t catalog{};                     // index into content.manifest.catalogs
    bool update{};                             // the id is in that catalog; false: a new entry at its end
    std::optional<std::string> previousPath{}; // an updated entry's old path, when it changes
};

// A JSON object as the compact text a catalog keeps settings in (asset's ParseCatalog writes them so), numbers as
// written. InvalidRegistration when the text is not JSON or not an object.
[[nodiscard]] Result<std::string> CompactSettings(std::string_view json);

// Where the request goes in content. InvalidRegistration when the id is not one a catalog takes, the type is empty,
// the path is not a relative content path or is content.json, the settings are not a compact JSON object, the id is
// registered with another type, the path is registered under another id in any catalog, the named catalog is not
// listed or is not the one that has the id, or content.json lists no catalog.
[[nodiscard]] Result<RegistrationPlan> PlanRegistration(const GYO::Engine::Asset::Content& content,
                                                        const RegistrationRequest& request);

// The catalog after the requests, in order, as data: an entry with a request's id given its path (and its settings,
// when the request has them), or the entry appended when the catalog has no such id.
[[nodiscard]] GYO::Engine::Asset::Catalog PlannedCatalog(const GYO::Engine::Asset::Catalog& catalog,
                                                         std::span<const RegistrationRequest> requests);
[[nodiscard]] GYO::Engine::Asset::Catalog PlannedCatalog(const GYO::Engine::Asset::Catalog& catalog,
                                                         const RegistrationRequest& request);

} // namespace asset_builder
