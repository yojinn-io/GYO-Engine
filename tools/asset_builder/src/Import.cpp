#include "asset_builder/Import.hpp"

#include "asset_builder/Registration.hpp"

#include "ContentAccess.hpp"
#include "ContentWrite.hpp"
#include "FileAccess.hpp"
#include "Loaders.hpp"

#include "engine/asset/AssetId.hpp"
#include "engine/asset/Catalog.hpp"
#include "engine/asset/ContentPath.hpp"
#include "engine/io/path/PathUtils.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <deque>
#include <set>
#include <span>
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

// The id made from a reference's content path: the imported file's id, '.', the path from the imported file's folder
// with '/' as '.' and the last extension dropped. None when the path is outside that folder or the id is not one a
// catalog takes.
std::optional<std::string> MadeId(const std::string& ownerId, const std::string& ownerPath, const std::string& path) {
    const std::string folder = IoPath::Parent(ownerPath);
    if (!folder.empty() && !(path.size() > folder.size() && path.starts_with(folder) && path[folder.size()] == '/')) {
        return std::nullopt;
    }
    std::string relative = folder.empty() ? path : path.substr(folder.size() + 1);
    const std::size_t slash = relative.rfind('/');
    const std::size_t name = slash == std::string::npos ? 0 : slash + 1;
    const std::size_t dot = relative.rfind('.');
    if (dot != std::string::npos && dot > name) relative.erase(dot);
    std::replace(relative.begin(), relative.end(), '/', '.');
    std::string id = ownerId + "." + relative;
    if (!Asset::IsValidAssetId(id)) return std::nullopt;
    return id;
}

// The file a reference written in a file read from owner names: owner's folder joined with the written path.
std::string SourceOf(const std::string& owner, const std::string& written) {
    bool escaped = false;
    return IoPath::RemoveDotSegments(IoPath::Parent(owner) + "/" + written, escaped);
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

// The references the loader of `owner` declared, followed (each content path once, in order): imported into
// `incoming` or reported in `unresolved`.
class ReferenceWalk final {
public:
    ReferenceWalk(const ImportRequest& request, const Asset::Content& content)
        : request_(request), content_(content), index_(content) {}

    // incoming holds the imported file, whose loader declared first.
    Result<void> Follow(std::vector<Asset::DeclaredReference> first, std::vector<Incoming>& incoming,
                        std::vector<UnresolvedReference>& unresolved) const {
        std::set<std::string, std::less<>> seen{incoming.front().path};
        std::deque<std::pair<std::size_t, std::vector<Asset::DeclaredReference>>> pending;
        pending.emplace_back(0, std::move(first));
        while (!pending.empty()) {
            auto [owner, references] = std::move(pending.front());
            pending.pop_front();
            for (const Asset::DeclaredReference& reference : references) {
                if (reference.kind != Asset::ReferenceKind::Path) continue;
                if (reference.failure) {
                    unresolved.push_back({reference.writtenPath, "not a path to a file of the content root"});
                    continue;
                }
                if (!seen.insert(reference.path).second) continue;
                auto next = Take(incoming[owner], reference, unresolved);
                if (!next) return Base::Err(std::move(next).error());
                if (!*next) continue;
                incoming.push_back(std::move((*next)->first));
                pending.emplace_back(incoming.size() - 1, std::move((*next)->second));
            }
        }
        return {};
    }

private:
    using Taken = std::optional<std::pair<Incoming, std::vector<Asset::DeclaredReference>>>;

    // The file one reference names, read and checked, with the references its own loader declares; none when it is
    // reported unresolved.
    Result<Taken> Take(const Incoming& owner, const Asset::DeclaredReference& reference,
                       std::vector<UnresolvedReference>& unresolved) const {
        Incoming file;
        file.type = reference.typeName;
        file.path = reference.path;
        file.source = SourceOf(owner.source, reference.writtenPath);
        const std::span<const Asset::CatalogEntry* const> entries = index_.At(reference.path);
        if (entries.size() > 1) {
            return Base::Err(Error::Make(ErrorCode::InvalidRegistration, "two catalog entries have a referenced file",
                                         reference.path));
        }
        if (entries.size() == 1) {
            if (entries.front()->type != file.type) {
                return Base::Err(Error::Make(ErrorCode::InvalidRegistration,
                                             "a referenced file is registered as another type",
                                             reference.path + ": " + entries.front()->type + ", not " + file.type));
            }
            file.id = entries.front()->id.Text();
        } else {
            std::optional<std::string> id = MadeId(request_.id, request_.path, reference.path);
            if (!id) {
                unresolved.push_back({reference.writtenPath, "no id can be made for a file outside " + request_.path +
                                                                 "'s folder: import it first"});
                return Taken{};
            }
            if (const Asset::CatalogEntry* taken = detail::FindEntry(content_, *id)) {
                return Base::Err(Error::Make(ErrorCode::InvalidRegistration,
                                             "the id made for a referenced file is registered at another path",
                                             *id + ": " + taken->path + ", not " + reference.path));
            }
            file.id = std::move(*id);
            file.added = true;
        }
        auto exists = detail::Exists(file.source);
        if (!exists) return Base::Err(std::move(exists).error());
        if (!*exists) {
            unresolved.push_back({reference.writtenPath, "no file at " + file.source});
            return Taken{};
        }
        auto bytes = detail::ReadFile(file.source);
        if (!bytes) return Base::Err(std::move(bytes).error());
        file.bytes = std::move(bytes).value();
        Asset::CatalogEntry entry;
        entry.id = Asset::AssetId(file.id);
        entry.type = file.type;
        entry.path = file.path;
        auto declared = detail::CheckAsLoaded(entry, file.bytes, ErrorCode::InvalidImport);
        if (!declared) return Base::Err(std::move(declared).error());
        return Taken(std::pair(std::move(file), std::move(declared).value()));
    }

    const ImportRequest& request_;
    const Asset::Content& content_;
    detail::CatalogIndex index_;
};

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

    std::vector<Incoming> incoming;
    incoming.push_back({request.id, request.type, request.path, std::move(source).value(), std::move(bytes).value()});
    ImportReport report;
    const ReferenceWalk walk(request, *content);
    if (auto followed = walk.Follow(std::move(declared).value(), incoming, report.unresolved); !followed) {
        return Base::Err(std::move(followed).error());
    }

    std::vector<RegistrationRequest> registrations{registration};
    std::vector<std::string> paths;
    std::vector<std::string> own;
    for (const Incoming& file : incoming) {
        paths.push_back(file.path);
        if (&file == &incoming.front() || file.added) own.push_back(file.id);
        if (&file != &incoming.front() && file.added) {
            registrations.push_back({file.id, file.type, file.path, catalog, std::nullopt});
        }
    }
    if (auto spelled = detail::CheckSpelling(request.contentRoot, paths); !spelled) {
        return Base::Err(std::move(spelled).error());
    }
    auto plan = detail::PlanCatalogEdits(*content, registrations);
    if (!plan) return Base::Err(std::move(plan).error());

    auto kept = detail::KeptFiles::Of(request.contentRoot, *content, {});
    if (!kept) return Base::Err(std::move(kept).error());
    for (Incoming& file : incoming) {
        const std::string output = Asset::JoinContentRoot(request.contentRoot, file.path);
        auto from = detail::Resolved(file.source);
        if (!from) return Base::Err(std::move(from).error());
        auto to = detail::Resolved(output);
        if (!to) return Base::Err(std::move(to).error());
        file.copied = *from != *to;
        if (file.copied && &file != &incoming.front() && !file.added) {
            // Another entry's file: left as it is when it already has these bytes, never replaced otherwise.
            auto holds = Holds(request.contentRoot, file.path, file.bytes);
            if (!holds) return Base::Err(std::move(holds).error());
            if (*holds) file.copied = false;
        }
        // The imported file is refused even where it already is: registering it is what may not replace.
        if (!file.copied && &file != &incoming.front()) continue;
        if (auto refused = kept->Refuse(output, own); !refused) return Base::Err(std::move(refused).error());
    }

    std::vector<detail::FileWrite> files;
    for (const Incoming& file : incoming) {
        if (file.copied) files.push_back({file.path, file.bytes});
    }
    auto written = detail::WriteContent(request.contentRoot, *content, files, plan->edits, plan->planned);
    if (!written) return Base::Err(std::move(written).error());

    RegistrationPlan& registered = plan->registrations.front();
    report.outputPath = Asset::JoinContentRoot(request.contentRoot, request.path);
    report.catalog = content->manifest.catalogs[registered.catalog];
    report.copied = incoming.front().copied;
    report.added = !registered.update;
    report.previousPath = std::move(registered.previousPath);
    for (std::size_t i = 1; i < incoming.size(); ++i) {
        const Incoming& file = incoming[i];
        report.references.push_back({file.id, file.type, file.path, file.copied, file.added});
    }
    return report;
}

} // namespace asset_builder
