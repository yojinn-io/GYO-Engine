#pragma once

#include "asset_builder/Error.hpp"
#include "asset_builder/Registration.hpp"

#include "engine/asset/Catalog.hpp"

#include <cstddef>
#include <span>
#include <string>
#include <vector>

// How import and build change a content root: the registrations planned over the catalogs as read, each catalog that
// changes written whole by asset (WriteCatalog, the Lines layout), then the files and the catalogs written, then
// everything read again.
namespace asset_builder::detail {

struct CatalogEdit final {
    std::size_t catalog{}; // index into content.manifest.catalogs
    std::string text;      // the catalog's whole text after the edit
};

struct CatalogPlan final {
    std::vector<RegistrationPlan> registrations; // one per request, in order
    std::vector<CatalogEdit> edits;              // the catalogs whose text changes, each once
    GYO::Engine::Asset::Content planned;         // the content as it must read after the edits
};

// Every request planned against content (PlanRegistration), then each catalog the requests change (PlannedCatalog)
// written whole in asset's Lines layout; a catalog they leave as it is has no edit, and its file is not rewritten.
// The requests may go to more than one catalog. PlanRegistration's errors; InvalidCatalog when asset does not write
// the planned catalog.
[[nodiscard]] Result<CatalogPlan> PlanCatalogEdits(const GYO::Engine::Asset::Content& content,
                                                   std::span<const RegistrationRequest> requests);

struct FileWrite final {
    std::string contentPath;
    std::span<const std::byte> bytes;
};

// The files, then the catalogs, each by atomic replace; then the content root read again, which must be planned, and
// each file read again, which must be its bytes. Returns what was written (content paths, catalog names). WriteFailed
// for a write that fails, its detail naming what was written before it, and for what does not read back as written.
[[nodiscard]] Result<std::vector<std::string>> WriteContent(const std::string& root,
                                                            const GYO::Engine::Asset::Content& content,
                                                            std::span<const FileWrite> files,
                                                            std::span<const CatalogEdit> edits,
                                                            const GYO::Engine::Asset::Content& planned);

} // namespace asset_builder::detail
