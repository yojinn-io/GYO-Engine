#include "ContentWrite.hpp"

#include "ContentAccess.hpp"
#include "FileAccess.hpp"

#include "engine/asset/ContentPath.hpp"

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

Result<CatalogPlan> PlanCatalogEdits(const Asset::Content& content, const std::span<const RegistrationRequest> requests) {
    CatalogPlan plan;
    plan.planned = content;
    std::map<std::size_t, std::vector<RegistrationRequest>> byCatalog;
    for (const RegistrationRequest& request : requests) {
        auto planned = PlanRegistration(content, request);
        if (!planned) return Base::Err(std::move(planned).error());
        byCatalog[planned->catalog].push_back(request);
        plan.registrations.push_back(std::move(planned).value());
    }
    for (const auto& [catalog, going] : byCatalog) {
        Asset::Catalog planned = PlannedCatalog(content.catalogs[catalog], going);
        if (planned == content.catalogs[catalog]) continue; // nothing to register: the file is left as it is
        auto text = Asset::WriteCatalog(planned, Asset::CatalogLayout::Lines);
        if (!text) {
            return Base::Err(Error::Make(ErrorCode::InvalidCatalog, "the catalog cannot be written",
                                         content.manifest.catalogs[catalog] + ": " + Base::Describe(text.error())));
        }
        plan.edits.push_back({catalog, std::move(text).value()});
        plan.planned.catalogs[catalog] = std::move(planned);
    }
    return plan;
}

Result<std::vector<std::string>> WriteContent(const std::string& root, const Asset::Content& content,
                                              const std::span<const FileWrite> files,
                                              const std::span<const CatalogEdit> edits, const Asset::Content& planned) {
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

    auto reread = ReadContentRoot(root);
    if (!reread || *reread != planned) {
        return Base::Err(Error::Make(ErrorCode::WriteFailed, "the content root does not read back as written",
                                     "written: " + Join(written)));
    }
    for (const FileWrite& file : files) {
        auto bytes = ReadFile(Asset::JoinContentRoot(root, file.contentPath));
        if (!bytes || AsText(*bytes) != AsText(file.bytes)) {
            return Base::Err(Error::Make(ErrorCode::WriteFailed, "a file does not read back as written", file.contentPath));
        }
    }
    return written;
}

} // namespace asset_builder::detail
