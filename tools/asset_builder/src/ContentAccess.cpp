#include "ContentAccess.hpp"

#include "FileAccess.hpp"

#include "asset_builder/Manifest.hpp"

#include "engine/asset/ContentPath.hpp"

#include <algorithm>
#include <utility>

namespace asset_builder::detail {
namespace {

namespace Asset = GYO::Engine::Asset;
namespace Base = GYO::Engine::Base;

} // namespace

Result<Asset::Content> ReadContentRoot(const std::string& root) {
    auto content = Asset::ReadContent(root);
    if (!content) {
        const ErrorCode code = content.error().code == Asset::CatalogFailureCode::Unreadable ? ErrorCode::ReadFailed
                                                                                             : ErrorCode::InvalidCatalog;
        return Base::Err(Error::Make(code, "the content root is not readable as asset content",
                                     Base::CauseDetail(content.error(), root)));
    }
    return std::move(content).value();
}

std::string_view AsText(const std::span<const std::byte> bytes) noexcept {
    return {reinterpret_cast<const char*>(bytes.data()), bytes.size()};
}

std::span<const std::byte> AsBytes(const std::string_view text) noexcept {
    return std::as_bytes(std::span(text.data(), text.size()));
}

Result<std::string> ReadCatalogText(const std::string& root, const Asset::Content& content, const std::size_t index) {
    const std::string path = Asset::JoinContentRoot(root, content.manifest.catalogs[index]);
    auto bytes = ReadFile(path);
    if (!bytes) return Base::Err(std::move(bytes).error());
    std::string text(AsText(*bytes));
    auto catalog = Asset::ParseCatalog(text);
    if (!catalog || *catalog != content.catalogs[index]) {
        return Base::Err(Error::Make(ErrorCode::InvalidCatalog, "the catalog changed while it was read", path));
    }
    return text;
}

Result<void> RefuseKeptFile(const std::string& root, const Asset::Content& content, const std::string& target,
                            const std::span<const std::string> ownIds, const ErrorCode code) {
    std::vector<std::string> kept{Asset::JoinContentRoot(root, Asset::kContentManifestName),
                                  Asset::JoinContentRoot(root, kManifestName)};
    for (const std::string& name : content.manifest.catalogs) kept.push_back(Asset::JoinContentRoot(root, name));
    for (const Asset::Catalog& catalog : content.catalogs) {
        for (const Asset::CatalogEntry& entry : catalog.assets) {
            if (std::find(ownIds.begin(), ownIds.end(), entry.id.Text()) == ownIds.end()) {
                kept.push_back(Asset::JoinContentRoot(root, entry.path));
            }
        }
    }
    auto resolvedTarget = Resolved(target);
    if (!resolvedTarget) return Base::Err(std::move(resolvedTarget).error());
    for (const std::string& path : kept) {
        auto resolved = Resolved(path);
        if (!resolved) return Base::Err(std::move(resolved).error());
        if (*resolved == *resolvedTarget) {
            return Base::Err(Error::Make(code, "would replace content.json, a catalog, the build manifest or another asset's file",
                                         target + " is " + path));
        }
    }
    return {};
}

CatalogPathIndex::CatalogPathIndex(const Asset::Content& content) {
    for (const Asset::Catalog& catalog : content.catalogs) {
        for (const Asset::CatalogEntry& entry : catalog.assets) ids_[entry.path].push_back(entry.id);
    }
}

std::span<const Asset::AssetId> CatalogPathIndex::IdsAt(const std::string_view path) const {
    const auto found = ids_.find(path);
    if (found == ids_.end()) return {};
    return found->second;
}

const Asset::CatalogEntry* FindEntry(const Asset::Content& content, const std::string_view id) noexcept {
    for (const Asset::Catalog& catalog : content.catalogs) {
        for (const Asset::CatalogEntry& entry : catalog.assets) {
            if (entry.id.Text() == id) return &entry;
        }
    }
    return nullptr;
}

} // namespace asset_builder::detail
