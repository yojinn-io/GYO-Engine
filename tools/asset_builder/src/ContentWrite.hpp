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

// The content with the entries of the ids in removals taken out of their catalogs.
[[nodiscard]] GYO::Engine::Asset::Content WithoutEntries(const GYO::Engine::Asset::Content& content,
                                                         std::span<const std::string> removals);

// The entries of the ids in removals taken out first (WithoutEntries: a request may then register an id or a path one
// of them had), each request in order planned against what is left and the requests before it made (PlanRegistration:
// a request that moves an entry frees its old path for the ones after it), then each catalog that changes written
// whole in asset's Lines layout; a catalog left as it is has no edit, and its file is not rewritten. The requests may
// go to more than one catalog. PlanRegistration's errors; InvalidCatalog when asset does not write the planned catalog.
[[nodiscard]] Result<CatalogPlan> PlanCatalogEdits(const GYO::Engine::Asset::Content& content,
                                                   std::span<const RegistrationRequest> requests,
                                                   std::span<const std::string> removals = {});

struct FileWrite final {
    std::string contentPath;
    std::span<const std::byte> bytes;
};

// The files, then the catalogs, each by atomic replace, then the files at the content paths in deletions removed; then
// the content root read again, which must be planned, each file read again, which must be its bytes, and each removed
// file gone; then last, when given, written and read again (a record of what came before it: a run that stops before
// it leaves the old one). Returns what was written (content paths, catalog names). WriteFailed for a write or a
// removal that fails, its detail naming what was written and removed before it, and for what does not read back as
// written; the errors of reading a file again.
[[nodiscard]] Result<std::vector<std::string>> WriteContent(const std::string& root,
                                                            const GYO::Engine::Asset::Content& content,
                                                            std::span<const FileWrite> files,
                                                            std::span<const CatalogEdit> edits,
                                                            std::span<const std::string> deletions,
                                                            const GYO::Engine::Asset::Content& planned,
                                                            const FileWrite* last = nullptr);

} // namespace asset_builder::detail
