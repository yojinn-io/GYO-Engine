#include "ContentAccess.hpp"

#include "FileAccess.hpp"

#include "asset_builder/Manifest.hpp"
#include "asset_builder/OutputRecord.hpp"

#include "engine/asset/ContentPath.hpp"
#include "engine/io/path/PathUtils.hpp"

#include <algorithm>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace asset_builder::detail {
namespace {

namespace Asset = GYO::Engine::Asset;
namespace Base = GYO::Engine::Base;
namespace IoPath = GYO::Engine::IO::Path;

} // namespace

std::optional<std::string> PathFromFolderOf(const std::string& owner, const std::string& path) {
    const std::string folder = IoPath::Parent(owner);
    if (folder.empty()) return path;
    if (path.size() <= folder.size() + 1 || !path.starts_with(folder) || path[folder.size()] != '/') return std::nullopt;
    return path.substr(folder.size() + 1);
}

Result<Asset::Content> ReadContentRoot(const std::string& root) {
    auto content = Asset::ReadContent(root);
    if (!content) {
        const ErrorCode code = content.error().code == Asset::CatalogFailureCode::Unreadable ? ErrorCode::ReadFailed
                                                                                             : ErrorCode::InvalidCatalog;
        return Base::Err(Error::Make(code, "the content root is not readable as asset content",
                                     Base::CauseDetail(content.error(), root)));
    }
    std::vector<std::string> files{std::string(Asset::kContentManifestName)};
    files.insert(files.end(), content->manifest.catalogs.begin(), content->manifest.catalogs.end());
    if (auto spelled = CheckSpelling(root, files); !spelled) return Base::Err(std::move(spelled).error());
    return std::move(content).value();
}

std::string_view StoredContentPath(const std::string_view stored, const std::string_view contentPath) noexcept {
    // The separator before each of the content path's components, from the last.
    const auto components = static_cast<std::size_t>(std::count(contentPath.begin(), contentPath.end(), '/')) + 1;
    std::size_t separator = stored.size();
    for (std::size_t i = 0; i < components; ++i) {
        separator = separator == 0 ? std::string_view::npos : stored.rfind('/', separator - 1);
        if (separator == std::string_view::npos) return stored;
    }
    return stored.substr(separator + 1);
}

Result<void> CheckSpelling(const std::string& root, const std::span<const std::string> contentPaths) {
    std::string mismatches;
    std::set<std::string_view, std::less<>> seen;
    for (const std::string& contentPath : contentPaths) {
        if (!seen.insert(contentPath).second) continue;
        auto stored = PathAsStored(Asset::JoinContentRoot(root, contentPath));
        if (!stored) return Base::Err(std::move(stored).error());
        const std::string_view spelled = StoredContentPath(*stored, contentPath);
        if (spelled == contentPath) continue;
        mismatches += (mismatches.empty() ? "" : "\n") + contentPath + " is stored as " + std::string(spelled);
    }
    if (mismatches.empty()) return {};
    return Base::Err(Error::Make(ErrorCode::CaseMismatch,
                                 "a file is stored under another spelling than its content path; a platform whose "
                                 "names compare byte for byte will not find it",
                                 std::move(mismatches)));
}

std::string_view AsText(const std::span<const std::byte> bytes) noexcept {
    return {reinterpret_cast<const char*>(bytes.data()), bytes.size()};
}

std::span<const std::byte> AsBytes(const std::string_view text) noexcept {
    return std::as_bytes(std::span(text.data(), text.size()));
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
    std::vector<std::string_view> named{Asset::kContentManifestName, kManifestName, kOutputRecordName};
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
