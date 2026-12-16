#include "asset_builder/Import.hpp"

#include "asset_builder/Registration.hpp"

#include "ContentAccess.hpp"
#include "ContentWrite.hpp"
#include "FileAccess.hpp"
#include "Loaders.hpp"

#include "engine/asset/AssetId.hpp"
#include "engine/asset/Catalog.hpp"
#include "engine/asset/ContentPath.hpp"
#include "engine/asset/LoadContext.hpp"
#include "engine/io/path/PathUtils.hpp"

#include <algorithm>
#include <cstddef>
#include <deque>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace asset_builder {
namespace {

namespace Asset = GYO::Engine::Asset;
namespace Base = GYO::Engine::Base;
namespace IoPath = GYO::Engine::IO::Path;

// A file imported: the imported file itself or one its loaders name.
struct Incoming final {
    std::string id;
    std::string type;
    std::string path;   // its content path
    std::string source; // where it is read from, absolute, in '/' form
    std::vector<std::byte> bytes;
    bool added{};  // a new entry; false: one already had the path
    bool copied{}; // its bytes go to the path
};

// What following the references gives: the files they name, imported, and those that are not.
struct Followed final {
    std::vector<Incoming> references;
    std::vector<UnresolvedReference> unresolved;
};

// Whether a content path is under the folder of another (the folder of a path at the root holds every path).
bool InFolderOf(const std::string& ownerPath, const std::string& path) {
    const std::string folder = IoPath::Parent(ownerPath);
    return folder.empty() || (path.size() > folder.size() && path.starts_with(folder) && path[folder.size()] == '/');
}

// The id made for a file in the imported file's folder: the imported file's id, '.', the path from that folder with
// '/' as '.' and the last extension dropped. Not checked against the id rules.
std::string MadeId(const std::string& ownerId, const std::string& ownerPath, const std::string& path) {
    const std::string folder = IoPath::Parent(ownerPath);
    std::string relative = folder.empty() ? path : path.substr(folder.size() + 1);
    const std::size_t slash = relative.rfind('/');
    const std::size_t name = slash == std::string::npos ? 0 : slash + 1;
    const std::size_t dot = relative.rfind('.');
    if (dot != std::string::npos && dot > name) relative.erase(dot);
    std::replace(relative.begin(), relative.end(), '/', '.');
    return ownerId + "." + relative;
}

// The file a reference written in a file read from owner names: owner's folder joined with the written path.
std::string SourceOf(const std::string& owner, const std::string& written) {
    bool escaped = false;
    return IoPath::RemoveDotSegments(IoPath::Parent(owner) + "/" + written, escaped);
}

std::string UnresolvedReason(const Asset::ReferenceFailureCode failure) {
    switch (failure) {
    case Asset::ReferenceFailureCode::BadReference:
        return "not a path to a file of the content root";
    case Asset::ReferenceFailureCode::UnlistedReference:
        return "no catalog entry has the path";
    case Asset::ReferenceFailureCode::AmbiguousReference:
        return "two catalog entries have the path";
    }
    return "not resolved";
}

// Whether the file at a content path already has these bytes.
Result<bool> Holds(const std::string& root, const std::string& path, const std::vector<std::byte>& bytes) {
    const std::string file = Asset::JoinContentRoot(root, path);
    auto exists = detail::Exists(file);
    if (!exists) return Base::Err(std::move(exists).error());
    if (!*exists) return false;
    auto held = detail::ReadFile(file);
    if (!held) return Base::Err(std::move(held).error());
    return *held == bytes;
}

// The references the imported file's loader declared, followed breadth first (each content path once): the files
// they name, read and checked as their own loaders read them, or the reason one is not imported.
class ReferenceWalk final {
public:
    ReferenceWalk(const ImportRequest& request, const Asset::Content& content, const Incoming& root)
        : request_(request), content_(content), index_(content), root_(root) {}

    Result<Followed> Follow(std::vector<Asset::DeclaredReference> first) const {
        Followed followed;
        std::set<std::string, std::less<>> seen{root_.path};
        std::map<std::string, std::string, std::less<>> made; // id made → its path
        std::deque<std::pair<std::string, std::vector<Asset::DeclaredReference>>> pending; // owner's source
        pending.emplace_back(root_.source, std::move(first));
        while (!pending.empty()) {
            auto [owner, references] = std::move(pending.front());
            pending.pop_front();
            for (const Asset::DeclaredReference& reference : references) {
                if (reference.kind != Asset::ReferenceKind::Path) continue;
                if (reference.failure) {
                    followed.unresolved.push_back({reference.writtenPath, UnresolvedReason(*reference.failure)});
                    continue;
                }
                if (!seen.insert(reference.path).second) continue;
                auto next = Take(owner, reference, made, followed.unresolved);
                if (!next) return Base::Err(std::move(next).error());
                if (!*next) continue;
                pending.emplace_back((*next)->first.source, std::move((*next)->second));
                followed.references.push_back(std::move((*next)->first));
            }
        }
        return followed;
    }

private:
    using Taken = std::optional<std::pair<Incoming, std::vector<Asset::DeclaredReference>>>;

    // The file one reference names with the references its own loader declares; none when it is reported unresolved.
    Result<Taken> Take(const std::string& owner, const Asset::DeclaredReference& reference,
                       std::map<std::string, std::string, std::less<>>& made,
                       std::vector<UnresolvedReference>& unresolved) const {
        Incoming file;
        file.type = reference.typeName;
        file.path = reference.path;
        file.source = SourceOf(owner, reference.writtenPath);
        auto entry = EntryOf(reference, made, unresolved);
        if (!entry) return Base::Err(std::move(entry).error());
        if (!*entry) return Taken{};
        file.id = (*entry)->id.Text();
        file.added = !index_.At(reference.path).size();
        auto exists = detail::Exists(file.source);
        if (!exists) return Base::Err(std::move(exists).error());
        if (!*exists && !file.added) {
            // A file the content root already has: it is read where it is.
            file.source = Asset::JoinContentRoot(request_.contentRoot, file.path);
            exists = detail::Exists(file.source);
            if (!exists) return Base::Err(std::move(exists).error());
        }
        if (!*exists) {
            unresolved.push_back({reference.writtenPath, "no file at " + file.source});
            return Taken{};
        }
        auto bytes = detail::ReadFile(file.source);
        if (!bytes) return Base::Err(std::move(bytes).error());
        file.bytes = std::move(bytes).value();
        auto declared = detail::CheckAsLoaded(**entry, file.bytes, ErrorCode::InvalidImport);
        if (!declared) return Base::Err(std::move(declared).error());
        return Taken(std::pair(std::move(file), std::move(declared).value()));
    }

    // The entry a referenced file is read under: the one the content root has at its path (its settings included), or
    // a new one with a made id; none when no id can be made.
    Result<std::optional<Asset::CatalogEntry>> EntryOf(const Asset::DeclaredReference& reference,
                                                        std::map<std::string, std::string, std::less<>>& made,
                                                        std::vector<UnresolvedReference>& unresolved) const {
        const std::span<const Asset::CatalogEntry* const> entries = index_.At(reference.path);
        if (entries.size() > 1) {
            return Base::Err(Error::Make(ErrorCode::InvalidRegistration, "two catalog entries have a referenced file",
                                         reference.path));
        }
        if (entries.size() == 1) {
            if (entries.front()->type != reference.typeName) {
                return Base::Err(Error::Make(ErrorCode::InvalidRegistration,
                                             "a referenced file is registered as another type",
                                             reference.path + ": " + entries.front()->type + ", not " +
                                                 reference.typeName));
            }
            return std::optional(*entries.front());
        }
        if (!InFolderOf(request_.path, reference.path)) {
            unresolved.push_back({reference.writtenPath, "no id can be made for a file outside " + request_.path +
                                                             "'s folder: import it first"});
            return std::optional<Asset::CatalogEntry>{};
        }
        std::string id = MadeId(request_.id, request_.path, reference.path);
        if (!Asset::IsValidAssetId(id)) {
            unresolved.push_back({reference.writtenPath, "the id made for it, " + id +
                                                             ", is not an asset id: import it under one first"});
            return std::optional<Asset::CatalogEntry>{};
        }
        if (const Asset::CatalogEntry* taken = detail::FindEntry(content_, id)) {
            return Base::Err(Error::Make(ErrorCode::InvalidRegistration,
                                         "the id made for a referenced file is registered at another path",
                                         id + ": " + taken->path + ", not " + reference.path));
        }
        if (const auto [at, fresh] = made.emplace(id, reference.path); !fresh) {
            return Base::Err(Error::Make(ErrorCode::InvalidRegistration, "two referenced files make the same id",
                                         id + ": " + at->second + " and " + reference.path));
        }
        Asset::CatalogEntry entry;
        entry.id = Asset::AssetId(id);
        entry.type = reference.typeName;
        entry.path = reference.path;
        return std::optional(std::move(entry));
    }

    const ImportRequest& request_;
    const Asset::Content& content_;
    detail::CatalogIndex index_;
    const Incoming& root_;
};

// Whether a file's bytes go to its content path: not when the file is already there.
Result<bool> CopiedTo(const std::string& contentRoot, const Incoming& file) {
    auto from = detail::Resolved(file.source);
    if (!from) return Base::Err(std::move(from).error());
    auto to = detail::Resolved(Asset::JoinContentRoot(contentRoot, file.path));
    if (!to) return Base::Err(std::move(to).error());
    return *from != *to;
}

} // namespace

Result<ImportReport> ImportAsset(const ImportRequest& request) {
    auto content = detail::ReadContentRoot(request.contentRoot);
    if (!content) return Base::Err(std::move(content).error());
    RegistrationRequest registration{request.id, request.type, request.path, request.catalog, std::nullopt};
    if (request.settings) {
        auto settings = CompactSettings(*request.settings);
        if (!settings) return Base::Err(std::move(settings).error());
        registration.settings = std::move(settings).value();
    }
    // The file alone first: its entry as planned (settings included) is what its loader reads it under.
    auto alone = detail::PlanCatalogEdits(*content, std::span(&registration, 1));
    if (!alone) return Base::Err(std::move(alone).error());
    const std::string catalog = content->manifest.catalogs[alone->registrations.front().catalog];

    auto source = detail::Absolute(request.file);
    if (!source) return Base::Err(std::move(source).error());
    auto bytes = detail::ReadFile(request.file);
    if (!bytes) return Base::Err(std::move(bytes).error());
    const Asset::CatalogEntry* entry = detail::FindEntry(alone->planned, request.id);
    auto declared = detail::CheckAsLoaded(*entry, *bytes, ErrorCode::InvalidImport);
    if (!declared) return Base::Err(std::move(declared).error());

    Incoming root{request.id, request.type, request.path, std::move(source).value(), std::move(bytes).value()};
    auto followed = ReferenceWalk(request, *content, root).Follow(std::move(declared).value());
    if (!followed) return Base::Err(std::move(followed).error());
    std::vector<Incoming>& references = followed->references;

    std::vector<RegistrationRequest> registrations{registration};
    std::vector<std::string> paths{root.path};
    std::vector<std::string> own{root.id};
    for (const Incoming& file : references) {
        paths.push_back(file.path);
        if (!file.added) continue;
        own.push_back(file.id);
        registrations.push_back({file.id, file.type, file.path, catalog, std::nullopt});
    }
    if (auto spelled = detail::CheckSpelling(request.contentRoot, paths); !spelled) {
        return Base::Err(std::move(spelled).error());
    }
    auto plan = detail::PlanCatalogEdits(*content, registrations);
    if (!plan) return Base::Err(std::move(plan).error());

    auto kept = detail::KeptFiles::Of(request.contentRoot, *content, {});
    if (!kept) return Base::Err(std::move(kept).error());
    auto rootCopied = CopiedTo(request.contentRoot, root);
    if (!rootCopied) return Base::Err(std::move(rootCopied).error());
    root.copied = *rootCopied;
    // The imported file is refused even where it already is: registering it is what may not replace.
    if (auto refused = kept->Refuse(Asset::JoinContentRoot(request.contentRoot, root.path), own); !refused) {
        return Base::Err(std::move(refused).error());
    }
    for (Incoming& file : references) {
        auto copied = CopiedTo(request.contentRoot, file);
        if (!copied) return Base::Err(std::move(copied).error());
        file.copied = *copied;
        if (file.copied && !file.added) {
            // Another entry's file: left as it is when it already has these bytes, never replaced otherwise.
            auto holds = Holds(request.contentRoot, file.path, file.bytes);
            if (!holds) return Base::Err(std::move(holds).error());
            if (*holds) file.copied = false;
        }
        if (!file.copied) continue;
        if (auto refused = kept->Refuse(Asset::JoinContentRoot(request.contentRoot, file.path), own); !refused) {
            return Base::Err(std::move(refused).error());
        }
    }

    std::vector<detail::FileWrite> files;
    if (root.copied) files.push_back({root.path, root.bytes});
    for (const Incoming& file : references) {
        if (file.copied) files.push_back({file.path, file.bytes});
    }
    auto written = detail::WriteContent(request.contentRoot, *content, files, plan->edits, {}, plan->planned);
    if (!written) return Base::Err(std::move(written).error());

    RegistrationPlan& registered = plan->registrations.front();
    ImportReport report;
    report.outputPath = Asset::JoinContentRoot(request.contentRoot, request.path);
    report.catalog = content->manifest.catalogs[registered.catalog];
    report.copied = root.copied;
    report.added = !registered.update;
    report.previousPath = std::move(registered.previousPath);
    for (const Incoming& file : references) {
        report.references.push_back({file.id, file.type, file.path, file.copied, file.added});
    }
    report.unresolved = std::move(followed->unresolved);
    return report;
}

} // namespace asset_builder
