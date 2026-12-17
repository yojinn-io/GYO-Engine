#pragma once

#include "asset_builder/Error.hpp"

#include "engine/asset/Catalog.hpp"

#include <cstddef>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

// What import and build share about a content root: reading it as asset content, the files a write may not replace,
// and the index from paths to entries over what was read.
namespace asset_builder::detail {

// asset's ReadContent: ReadFailed when a file cannot be read, InvalidCatalog when asset refuses what it reads,
// CaseMismatch when content.json or a catalog it lists is stored under another spelling (CheckSpelling).
[[nodiscard]] Result<GYO::Engine::Asset::Content> ReadContentRoot(const std::string& root);

// The content path's part of a path as PathAsStored spells it: as many trailing components of stored as contentPath
// has. The root's own spelling is not the content's: the game names files by their content paths only.
[[nodiscard]] std::string_view StoredContentPath(std::string_view stored, std::string_view contentPath) noexcept;

// CaseMismatch naming every content path whose existing names are stored under another spelling than written
// (one per line, "<written> is stored as <stored>"); ReadFailed when the OS cannot say. A name that does not exist is
// not compared. Nothing is corrected.
[[nodiscard]] Result<void> CheckSpelling(const std::string& root, std::span<const std::string> contentPaths);

// The path from the folder owner is in to path (content paths both, the root's files' folder holding every path), or
// none when path is not under that folder. The part of a content path below a folder is a content path.
[[nodiscard]] std::optional<std::string> PathFromFolderOf(const std::string& owner, const std::string& path);

[[nodiscard]] std::string_view AsText(std::span<const std::byte> bytes) noexcept;
[[nodiscard]] std::span<const std::byte> AsBytes(std::string_view text) noexcept;

// The files a write may not replace, resolved once as the file system resolves paths: content.json, the build manifest,
// every catalog, every registered asset's file, and the content paths given (a build's sources).
class KeptFiles final {
public:
    // ReadFailed when a path cannot be resolved.
    [[nodiscard]] static Result<KeptFiles> Of(const std::string& root, const GYO::Engine::Asset::Content& content,
                                              std::span<const std::string> contentPaths);

    // ReplacesKeptFile when target resolves to one of the kept files, other than the file of an asset whose id is in
    // ownIds; ReadFailed when target cannot be resolved.
    [[nodiscard]] Result<void> Refuse(const std::string& target, std::span<const std::string> ownIds) const;

private:
    struct Kept final {
        std::string resolved;
        std::string path; // as given, for the error
        std::string id;   // the asset's whose file it is; empty for the others
    };
    std::vector<Kept> kept_;
};

// The catalog entries at each content path, over the catalogs read (two when two entries name one file).
class CatalogIndex final {
public:
    explicit CatalogIndex(const GYO::Engine::Asset::Content& content);
    [[nodiscard]] std::span<const GYO::Engine::Asset::CatalogEntry* const> At(std::string_view path) const;

private:
    std::map<std::string, std::vector<const GYO::Engine::Asset::CatalogEntry*>, std::less<>> entries_;
};

// The entry with that id in any catalog, or null.
[[nodiscard]] const GYO::Engine::Asset::CatalogEntry* FindEntry(const GYO::Engine::Asset::Content& content,
                                                                std::string_view id) noexcept;

} // namespace asset_builder::detail
