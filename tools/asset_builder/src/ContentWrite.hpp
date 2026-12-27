#pragma once

#include "asset_builder/CatalogEdits.hpp"
#include "asset_builder/Error.hpp"

#include "engine/asset/Catalog.hpp"

#include <cstddef>
#include <span>
#include <string>
#include <vector>

// How import and build change a content root: the files, then the catalogs as planned (asset_builder/CatalogEdits.hpp),
// then everything read again.
namespace asset_builder::detail {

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
