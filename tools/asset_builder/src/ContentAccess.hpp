#pragma once

#include "asset_builder/Error.hpp"

#include "engine/asset/Catalog.hpp"
#include "engine/asset/LoadContext.hpp"

#include <cstddef>
#include <map>
#include <span>
#include <string>
#include <string_view>
#include <vector>

// What import and build share about a content root: reading it as asset content, the catalog text it was read from,
// the files a write may not replace, and the index from paths to ids over what was read.
namespace asset_builder::detail {

// asset's ReadContent: ReadFailed when a file cannot be read, InvalidCatalog when asset refuses what it reads.
[[nodiscard]] Result<GYO::Engine::Asset::Content> ReadContentRoot(const std::string& root);

[[nodiscard]] std::string_view AsText(std::span<const std::byte> bytes) noexcept;
[[nodiscard]] std::span<const std::byte> AsBytes(std::string_view text) noexcept;

// The text of content.manifest.catalogs[index] as it is on disk. InvalidCatalog when it no longer reads as the
// catalog content holds (it changed since content was read).
[[nodiscard]] Result<std::string> ReadCatalogText(const std::string& root, const GYO::Engine::Asset::Content& content,
                                                  std::size_t index);

// The error with the code given when target is, as the file system resolves paths, content.json, a catalog, the build
// manifest, or the file of a registered asset whose id is not one of ownIds.
[[nodiscard]] Result<void> RefuseKeptFile(const std::string& root, const GYO::Engine::Asset::Content& content,
                                          const std::string& target, std::span<const std::string> ownIds,
                                          ErrorCode code);

// The ids at each content path, over the catalogs read.
class CatalogPathIndex final : public GYO::Engine::Asset::ContentPathIndex {
public:
    explicit CatalogPathIndex(const GYO::Engine::Asset::Content& content);
    [[nodiscard]] std::span<const GYO::Engine::Asset::AssetId> IdsAt(std::string_view path) const override;

private:
    std::map<std::string, std::vector<GYO::Engine::Asset::AssetId>, std::less<>> ids_;
};

// The entry with that id in any catalog, or null.
[[nodiscard]] const GYO::Engine::Asset::CatalogEntry* FindEntry(const GYO::Engine::Asset::Content& content,
                                                                std::string_view id) noexcept;

} // namespace asset_builder::detail
