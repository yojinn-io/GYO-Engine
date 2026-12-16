#include "ContentWrite.hpp"

#include "ContentAccess.hpp"
#include "FileAccess.hpp"

#include "engine/asset/ContentPath.hpp"

#include <algorithm>
#include <map>
#include <utility>

namespace asset_builder::detail {
namespace {

namespace Asset = GYO::Engine::Asset;
namespace Base = GYO::Engine::Base;

std::string Join(const std::vector<std::string>& paths) {
    std::string text;
    for (const std::string& path : paths) text += (text.empty() ? "" : ", ") + path;
    return text.empty() ? "nothing" : text;
}

} // namespace

Asset::Content WithoutEntries(const Asset::Content& content, const std::span<const std::string> removals) {
    Asset::Content left = content;
    for (Asset::Catalog& catalog : left.catalogs) {
        std::erase_if(catalog.assets, [&](const Asset::CatalogEntry& entry) {
            return std::find(removals.begin(), removals.end(), entry.id.Text()) != removals.end();
        });
    }
    return left;
}

Result<CatalogPlan> PlanCatalogEdits(const Asset::Content& content, const std::span<const RegistrationRequest> requests,
                                     const std::span<const std::string> removals) {
    CatalogPlan plan;
    plan.planned = WithoutEntries(content, removals); // each catalog is planned from it once, below
    std::map<std::size_t, std::vector<RegistrationRequest>> byCatalog;
    for (const RegistrationRequest& request : requests) {
        auto planned = PlanRegistration(plan.planned, request);
        if (!planned) return Base::Err(std::move(planned).error());
        byCatalog[planned->catalog].push_back(request);
        plan.registrations.push_back(std::move(planned).value());
    }
    for (std::size_t catalog = 0; catalog < content.catalogs.size(); ++catalog) {
        if (plan.planned.catalogs[catalog] != content.catalogs[catalog]) byCatalog.try_emplace(catalog); // only loses entries
    }
    for (const auto& [catalog, going] : byCatalog) {
        Asset::Catalog& planned = plan.planned.catalogs[catalog];
        planned = PlannedCatalog(planned, going);
        if (planned == content.catalogs[catalog]) continue; // nothing to change: the file is left as it is
        auto text = Asset::WriteCatalog(planned, Asset::CatalogLayout::Lines);
        if (!text) {
            return Base::Err(Error::Make(ErrorCode::InvalidCatalog, "the catalog cannot be written",
                                         content.manifest.catalogs[catalog] + ": " + Base::Describe(text.error())));
        }
        plan.edits.push_back({catalog, std::move(text).value()});
    }
    return plan;
}

Result<std::vector<std::string>> WriteContent(const std::string& root, const Asset::Content& content,
                                              const std::span<const FileWrite> files,
                                              const std::span<const CatalogEdit> edits,
                                              const std::span<const std::string> deletions, const Asset::Content& planned,
                                              const FileWrite* const last) {
    std::vector<std::string> written;
    const auto write = [&](const std::string& contentPath, const std::span<const std::byte> bytes) -> Result<void> {
        if (auto done = WriteFileReplacing(Asset::JoinContentRoot(root, contentPath), bytes); !done) {
            Error error = std::move(done).error();
            error.detail += "; written before it: " + Join(written);
            return Base::Err(std::move(error));
        }
        written.push_back(contentPath);
        return {};
    };
    for (const FileWrite& file : files) {
        if (auto done = write(file.contentPath, file.bytes); !done) return Base::Err(std::move(done).error());
    }
    for (const CatalogEdit& edit : edits) {
        if (auto done = write(content.manifest.catalogs[edit.catalog], AsBytes(edit.text)); !done) {
            return Base::Err(std::move(done).error());
        }
    }
    std::vector<std::string> removed;
    const auto before = [&] { return "; written before it: " + Join(written) + "; removed before it: " + Join(removed); };
    for (const std::string& contentPath : deletions) {
        if (auto done = RemoveIfPresent(Asset::JoinContentRoot(root, contentPath)); !done) {
            Error error = std::move(done).error();
            error.detail += before();
            return Base::Err(std::move(error));
        }
        removed.push_back(contentPath);
    }
    const auto readsBack = [&](const FileWrite& file) -> Result<void> {
        auto bytes = ReadFile(Asset::JoinContentRoot(root, file.contentPath));
        if (!bytes) return Base::Err(std::move(bytes).error());
        if (AsText(*bytes) != AsText(file.bytes)) {
            return Base::Err(Error::Make(ErrorCode::WriteFailed, "a file does not read back as written", file.contentPath));
        }
        return {};
    };

    auto reread = ReadContentRoot(root);
    if (!reread || *reread != planned) {
        return Base::Err(Error::Make(ErrorCode::WriteFailed, "the content root does not read back as written",
                                     "written: " + Join(written)));
    }
    for (const FileWrite& file : files) {
        if (auto done = readsBack(file); !done) return Base::Err(std::move(done).error());
    }
    for (const std::string& contentPath : deletions) {
        auto exists = Exists(Asset::JoinContentRoot(root, contentPath));
        if (!exists) return Base::Err(std::move(exists).error());
        if (*exists) return Base::Err(Error::Make(ErrorCode::WriteFailed, "a removed file is still there", contentPath));
    }
    if (last != nullptr) {
        if (auto done = WriteFileReplacing(Asset::JoinContentRoot(root, last->contentPath), last->bytes); !done) {
            Error error = std::move(done).error();
            error.detail += before();
            return Base::Err(std::move(error));
        }
        written.push_back(last->contentPath);
        if (auto done = readsBack(*last); !done) return Base::Err(std::move(done).error());
    }
    return written;
}

} // namespace asset_builder::detail
