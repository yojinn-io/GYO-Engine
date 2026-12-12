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

Result<KeptFiles> KeptFiles::Of(const std::string& root, const Asset::Content& content,
                                const std::span<const std::string> contentPaths) {
    KeptFiles files;
    const auto keep = [&](const std::string_view contentPath, std::string id) -> Result<void> {
        std::string path = Asset::JoinContentRoot(root, contentPath);
        auto resolved = Resolved(path);
        if (!resolved) return Base::Err(std::move(resolved).error());
        files.kept_.push_back({std::move(resolved).value(), std::move(path), std::move(id)});
        return {};
    };
    std::vector<std::string_view> named{Asset::kContentManifestName, kManifestName};
    named.insert(named.end(), content.manifest.catalogs.begin(), content.manifest.catalogs.end());
    named.insert(named.end(), contentPaths.begin(), contentPaths.end());
    for (const std::string_view path : named) {
        if (auto kept = keep(path, {}); !kept) return Base::Err(std::move(kept).error());
    }
    for (const Asset::Catalog& catalog : content.catalogs) {
        for (const Asset::CatalogEntry& entry : catalog.assets) {
            if (auto kept = keep(entry.path, entry.id.Text()); !kept) return Base::Err(std::move(kept).error());
        }
    }
    return files;
}

Result<void> KeptFiles::Refuse(const std::string& target, const std::span<const std::string> ownIds) const {
    auto resolved = Resolved(target);
    if (!resolved) return Base::Err(std::move(resolved).error());
    for (const Kept& kept : kept_) {
        if (kept.resolved != *resolved) continue;
        if (!kept.id.empty() && std::find(ownIds.begin(), ownIds.end(), kept.id) != ownIds.end()) continue;
        return Base::Err(Error::Make(ErrorCode::ReplacesKeptFile,
                                     "would replace content.json, a catalog, the build manifest, a build's source or "
                                     "another asset's file",
                                     target + " is " + kept.path));
    }
    return {};
}

CatalogIndex::CatalogIndex(const Asset::Content& content) {
    for (const Asset::Catalog& catalog : content.catalogs) {
        for (const Asset::CatalogEntry& entry : catalog.assets) entries_[entry.path].push_back(&entry);
    }
}

std::span<const Asset::CatalogEntry* const> CatalogIndex::At(const std::string_view path) const {
    const auto found = entries_.find(path);
    if (found == entries_.end()) return {};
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
