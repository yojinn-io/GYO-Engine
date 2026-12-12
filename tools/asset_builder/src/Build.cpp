#include "asset_builder/Build.hpp"

#include "asset_builder/Manifest.hpp"
#include "asset_builder/Registration.hpp"

#include "ContentAccess.hpp"
#include "Converter.hpp"
#include "FileAccess.hpp"

#include "engine/asset/Catalog.hpp"
#include "engine/asset/ContentPath.hpp"
#include "engine/asset/TextLoader.hpp"
#include "engine/json/Document.hpp"

#include <algorithm>
#include <array>
#include <optional>
#include <string_view>
#include <utility>

namespace asset_builder {
namespace {

namespace Asset = GYO::Engine::Asset;
namespace Base = GYO::Engine::Base;
namespace Json = GYO::Engine::Json;

// The type an output is registered as: the game reads these files as text.
constexpr std::string_view kOutputType = Asset::TextLoader::kTypeName;

struct PlannedOutput final {
    std::string path; // the output's content path (the manifest it came from does not outlive the plan's making)
    std::string text;
};

struct Plan final {
    Asset::Content content;
    std::vector<PlannedOutput> outputs;
    std::vector<RegistrationRequest> registrations;
    std::size_t catalog{};   // the catalog the registrations go to
    std::string catalogText; // its text, and the text after the registrations (when there are any)
    std::string editedCatalogText;
    Asset::Content planned;
};

Error Mismatch(std::string message, std::string detail) {
    return Error::Make(ErrorCode::CatalogMismatch, std::move(message), std::move(detail));
}

std::string Join(const std::vector<std::string>& paths) {
    std::string text;
    for (const std::string& path : paths) text += (text.empty() ? "" : ", ") + path;
    return text.empty() ? "nothing" : text;
}

std::string Describe(const BuildEntry& build) {
    std::string text;
    for (const BuildOutput& output : build.outputs) {
        text += (text.empty() ? "" : ", ") + output.role + " " + output.format + " v" + std::to_string(output.version);
    }
    return text.empty() ? "no outputs" : text;
}

// The converter for the source's schema and version and exactly the build's outputs.
Result<const detail::Converter*> ConverterFor(const std::string_view schema, const std::uint64_t version,
                                              const BuildEntry& build) {
    for (const detail::Converter* converter : detail::Converters()) {
        if (converter->schema != schema || converter->version != version) continue;
        if (converter->outputs.size() != build.outputs.size()) continue;
        const bool same = std::all_of(converter->outputs.begin(), converter->outputs.end(), [&](const detail::OutputFormat& format) {
            const BuildOutput* output = build.Output(format.role);
            return output != nullptr && output->format == format.format && output->version == format.version;
        });
        if (same) return converter;
    }
    return Base::Err(Error::Make(ErrorCode::NoConverter, "no converter makes these outputs from this source",
                                 build.source + ": " + std::string(schema) + " v" + std::to_string(version) + " to " +
                                     Describe(build)));
}

Result<void> CheckParameters(const detail::Converter& converter, const BuildEntry& build) {
    for (const BuildParameter& parameter : build.parameters) {
        if (std::find(converter.parameters.begin(), converter.parameters.end(), parameter.name) == converter.parameters.end()) {
            return Base::Err(Error::Make(ErrorCode::InvalidManifest, "a parameter the converter does not take",
                                         build.source + ": params." + parameter.name));
        }
    }
    for (const std::string_view name : converter.parameters) {
        if (build.Parameter(name) == nullptr) {
            return Base::Err(Error::Make(ErrorCode::InvalidManifest, "a parameter the converter needs is missing",
                                         build.source + ": params." + std::string(name)));
        }
    }
    return {};
}

// The source document, its converter run on it.
Result<std::vector<std::string>> Convert(const BuildEntry& build, const Asset::Content& content,
                                         const detail::CatalogPathIndex& paths, detail::FileCache& files,
                                         const detail::Converter*& chosen) {
    auto bytes = files.Read(build.source);
    if (!bytes) return Base::Err(std::move(bytes).error());
    auto document = Json::Parse(detail::AsText(*bytes));
    if (!document) {
        return Base::Err(Error::Make(ErrorCode::InvalidDocument, "not JSON", Base::CauseDetail(document.error(), build.source)));
    }
    std::optional<std::string_view> schema;
    std::optional<std::uint64_t> version;
    if (const auto root = document->Root().AsObject()) {
        if (const std::optional<Json::Value> value = root->Find("schema")) {
            if (const auto text = value->AsString()) schema = *text;
        }
        if (const std::optional<Json::Value> value = root->Find("version")) {
            if (const auto number = value->AsUint64()) version = *number;
        }
    }
    if (!schema || !version) {
        return Base::Err(Error::Make(ErrorCode::InvalidDocument, "a source names its schema and version", build.source));
    }
    auto converter = ConverterFor(*schema, *version, build);
    if (!converter) return Base::Err(std::move(converter).error());
    if (auto checked = CheckParameters(**converter, build); !checked) return Base::Err(std::move(checked).error());
    chosen = *converter;
    detail::ConvertInput input{content, paths, build, *document, files};
    auto texts = (*converter)->convert(input);
    if (!texts) {
        Error error = std::move(texts).error();
        error.detail = build.source + ": " + error.detail;
        return Base::Err(std::move(error));
    }
    return texts;
}

// The output against the catalogs: nothing to do, a registration to make, or a refusal.
Result<std::optional<RegistrationRequest>> Reconcile(const BuildOutput& output, const Asset::Content& content,
                                                     const detail::CatalogPathIndex& paths) {
    for (const Asset::AssetId& id : paths.IdsAt(output.path)) {
        if (id.Text() != output.id) {
            return Base::Err(Mismatch("the manifest and the catalog disagree: the path is registered under another id",
                                      "manifest: " + output.id + " at " + output.path + "; catalog: " + id.Text() +
                                          " at " + output.path));
        }
    }
    const Asset::CatalogEntry* entry = detail::FindEntry(content, output.id);
    if (entry == nullptr) {
        return std::optional<RegistrationRequest>(RegistrationRequest{output.id, std::string(kOutputType), output.path});
    }
    if (entry->path != output.path) {
        return Base::Err(Mismatch("the manifest and the catalog disagree: the id is registered at another path",
                                  "manifest: " + output.id + " at " + output.path + "; catalog: " + output.id + " at " +
                                      entry->path));
    }
    if (entry->type != kOutputType) {
        return Base::Err(Mismatch("the manifest and the catalog disagree: the id is registered as another type",
                                  "catalog: " + output.id + " is " + entry->type + ", an output is " + std::string(kOutputType)));
    }
    return std::optional<RegistrationRequest>();
}

Result<Plan> MakePlan(const BuildRequest& request) {
    auto content = detail::ReadContentRoot(request.contentRoot);
    if (!content) return Base::Err(std::move(content).error());
    auto manifestBytes = detail::ReadFile(Asset::JoinContentRoot(request.contentRoot, kManifestName));
    if (!manifestBytes) return Base::Err(std::move(manifestBytes).error());
    auto manifest = ParseManifest(detail::AsText(*manifestBytes));
    if (!manifest) return Base::Err(std::move(manifest).error());

    std::vector<const BuildEntry*> builds;
    if (request.source) {
        const BuildEntry* build = manifest->Find(*request.source);
        if (build == nullptr) {
            return Base::Err(Error::Make(ErrorCode::InvalidManifest, "no build has this source", *request.source));
        }
        builds.push_back(build);
    } else {
        for (const BuildEntry& build : manifest->builds) builds.push_back(&build);
    }

    Plan plan;
    plan.content = std::move(content).value();
    const detail::CatalogPathIndex paths(plan.content);
    detail::FileCache files(request.contentRoot);
    for (const BuildEntry* build : builds) {
        const detail::Converter* converter = nullptr;
        auto texts = Convert(*build, plan.content, paths, files, converter);
        if (!texts) return Base::Err(std::move(texts).error());
        for (std::size_t index = 0; index < converter->outputs.size(); ++index) {
            const BuildOutput* output = build->Output(converter->outputs[index].role);
            auto registration = Reconcile(*output, plan.content, paths);
            if (!registration) return Base::Err(std::move(registration).error());
            if (*registration) plan.registrations.push_back(std::move(**registration));
            const std::array<std::string, 1> own{output->id};
            if (auto kept = detail::RefuseKeptFile(request.contentRoot, plan.content,
                                                   Asset::JoinContentRoot(request.contentRoot, output->path), own,
                                                   ErrorCode::InvalidImport);
                !kept) {
                return Base::Err(std::move(kept).error());
            }
            plan.outputs.push_back({output->path, std::move((*texts)[index])});
        }
    }

    plan.planned = plan.content;
    if (!plan.registrations.empty()) {
        for (const RegistrationRequest& registration : plan.registrations) {
            auto planned = PlanRegistration(plan.content, registration);
            if (!planned) return Base::Err(std::move(planned).error());
            plan.catalog = planned->catalog;
        }
        auto text = detail::ReadCatalogText(request.contentRoot, plan.content, plan.catalog);
        if (!text) return Base::Err(std::move(text).error());
        plan.catalogText = std::move(text).value();
        auto edited = EditCatalogText(plan.catalogText, plan.registrations);
        if (!edited) return Base::Err(std::move(edited).error());
        plan.editedCatalogText = std::move(edited).value();
        plan.planned.catalogs[plan.catalog] = PlannedCatalog(plan.content.catalogs[plan.catalog], plan.registrations);
    }
    return plan;
}

// The bytes at a path, or none when no file is there.
Result<std::optional<std::vector<std::byte>>> Existing(const std::string& path) {
    auto exists = detail::Exists(path);
    if (!exists) return Base::Err(std::move(exists).error());
    if (!*exists) return std::optional<std::vector<std::byte>>();
    auto bytes = detail::ReadFile(path);
    if (!bytes) return Base::Err(std::move(bytes).error());
    return std::optional<std::vector<std::byte>>(std::move(bytes).value());
}

bool Same(const std::optional<std::vector<std::byte>>& bytes, const std::string_view text) {
    return bytes && detail::AsText(*bytes) == text;
}

} // namespace

Result<BuildReport> Build(const BuildRequest& request) {
    auto plan = MakePlan(request);
    if (!plan) return Base::Err(std::move(plan).error());

    BuildReport report;
    const auto failed = [&](Error error) {
        error.detail += "; written before it: " + Join(report.written);
        return Base::Err(std::move(error));
    };
    for (const PlannedOutput& planned : plan->outputs) {
        const std::string path = Asset::JoinContentRoot(request.contentRoot, planned.path);
        auto existing = Existing(path);
        if (!existing) return failed(std::move(existing).error());
        if (Same(*existing, planned.text)) {
            report.unchanged.push_back(planned.path);
            continue;
        }
        if (auto written = detail::WriteFileReplacing(path, detail::AsBytes(planned.text)); !written) {
            return failed(std::move(written).error());
        }
        report.written.push_back(planned.path);
    }
    if (!plan->registrations.empty()) {
        const std::string& name = plan->content.manifest.catalogs[plan->catalog];
        if (auto written = detail::WriteFileReplacing(Asset::JoinContentRoot(request.contentRoot, name),
                                                      detail::AsBytes(plan->editedCatalogText));
            !written) {
            return failed(std::move(written).error());
        }
        report.written.push_back(name);
        for (const RegistrationRequest& registration : plan->registrations) report.registered.push_back(registration.id);
    }

    // What was written must read back as planned.
    auto reread = detail::ReadContentRoot(request.contentRoot);
    if (!reread || *reread != plan->planned) {
        return Base::Err(Error::Make(ErrorCode::WriteFailed, "the content root does not read back as written",
                                     "written: " + Join(report.written)));
    }
    for (const PlannedOutput& planned : plan->outputs) {
        auto bytes = detail::ReadFile(Asset::JoinContentRoot(request.contentRoot, planned.path));
        if (!bytes || detail::AsText(*bytes) != planned.text) {
            return Base::Err(Error::Make(ErrorCode::WriteFailed, "an output does not read back as written", planned.path));
        }
    }
    return report;
}

Result<CheckReport> Check(const BuildRequest& request) {
    auto plan = MakePlan(request);
    if (!plan) return Base::Err(std::move(plan).error());
    CheckReport report;
    for (const PlannedOutput& planned : plan->outputs) {
        auto existing = Existing(Asset::JoinContentRoot(request.contentRoot, planned.path));
        if (!existing) return Base::Err(std::move(existing).error());
        if (!*existing) {
            report.missing.push_back(planned.path);
        } else if (!Same(*existing, planned.text)) {
            report.different.push_back(planned.path);
        }
    }
    for (const RegistrationRequest& registration : plan->registrations) report.unregistered.push_back(registration.id);
    return report;
}

} // namespace asset_builder
