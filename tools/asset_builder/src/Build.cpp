#include "asset_builder/Build.hpp"

#include "asset_builder/Manifest.hpp"
#include "asset_builder/Registration.hpp"

#include "ContentAccess.hpp"
#include "Converter.hpp"
#include "ContentWrite.hpp"
#include "FileAccess.hpp"

#include "engine/asset/Catalog.hpp"
#include "engine/asset/ContentPath.hpp"
#include "engine/base/Assert.hpp"
#include "engine/json/Document.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>

namespace asset_builder {
namespace {

namespace Asset = GYO::Engine::Asset;
namespace Base = GYO::Engine::Base;
namespace Json = GYO::Engine::Json;

struct PlannedOutput final {
    std::string path; // the output's content path (the manifest it came from does not outlive the plan's making)
    std::string text;
};

struct Plan final {
    Asset::Content content;
    std::vector<PlannedOutput> outputs;
    std::vector<RegistrationRequest> registrations;
    detail::CatalogPlan catalogs;
};

Error Mismatch(std::string message, std::string detail) {
    return Error::Make(ErrorCode::CatalogMismatch, std::move(message), std::move(detail));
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

struct Converted final {
    const detail::Converter* converter{};
    std::vector<detail::ConvertedOutput> outputs;

    // The text of the output of that role: a converter makes each of its outputs once.
    [[nodiscard]] std::string Take(const std::string_view role) {
        const auto found = std::find_if(outputs.begin(), outputs.end(),
                                        [&](const detail::ConvertedOutput& output) { return output.role == role; });
        GYO_ASSERT(found != outputs.end());
        return std::move(found->text);
    }
};

// The source document, its converter run on it.
Result<Converted> Convert(const BuildEntry& build, const detail::CatalogIndex& index, detail::FileCache& files) {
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
    detail::ConvertInput input{index, build, *document, files};
    auto outputs = (*converter)->convert(input);
    if (!outputs) {
        Error error = std::move(outputs).error();
        error.detail = build.source + ": " + error.detail;
        return Base::Err(std::move(error));
    }
    return Converted{*converter, std::move(outputs).value()};
}

// The output against the catalogs: nothing to do, a registration to make, or a refusal.
Result<std::optional<RegistrationRequest>> Reconcile(const BuildOutput& output, const std::string_view type,
                                                     const Asset::Content& content, const detail::CatalogIndex& index) {
    for (const Asset::CatalogEntry* entry : index.At(output.path)) {
        if (entry->id.Text() != output.id) {
            return Base::Err(Mismatch("the manifest and the catalog disagree: the path is registered under another id",
                                      "manifest: " + output.id + " at " + output.path + "; catalog: " + entry->id.Text() +
                                          " at " + output.path));
        }
    }
    const Asset::CatalogEntry* entry = detail::FindEntry(content, output.id);
    if (entry == nullptr) {
        return std::optional<RegistrationRequest>(RegistrationRequest{output.id, std::string(type), output.path});
    }
    if (entry->path != output.path) {
        return Base::Err(Mismatch("the manifest and the catalog disagree: the id is registered at another path",
                                  "manifest: " + output.id + " at " + output.path + "; catalog: " + output.id + " at " +
                                      entry->path));
    }
    if (entry->type != type) {
        return Base::Err(Mismatch("the manifest and the catalog disagree: the id is registered as another type",
                                  "catalog: " + output.id + " is " + entry->type + ", the output is " + std::string(type)));
    }
    return std::optional<RegistrationRequest>();
}

// Whose spelling a plan checks before converting, besides the outputs it writes: the files it reads (FileCache does),
// or also every registered file and every build's source and outputs, so that check names every file to rename at once.
enum class Spelling : std::uint8_t { FilesRead = 1, EveryFile };

Result<Plan> MakePlan(const BuildRequest& request, const Spelling spelling) {
    auto content = detail::ReadContentRoot(request.contentRoot);
    if (!content) return Base::Err(std::move(content).error());
    const std::array<std::string, 1> manifestPath{std::string(kManifestName)};
    if (auto spelled = detail::CheckSpelling(request.contentRoot, manifestPath); !spelled) {
        return Base::Err(std::move(spelled).error());
    }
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
    const detail::CatalogIndex index(plan.content);
    // Every build's source is kept, the ones not built this time too.
    std::vector<std::string> sources;
    for (const BuildEntry& build : manifest->builds) sources.push_back(build.source);
    std::vector<std::string> paths;
    if (spelling == Spelling::EveryFile) {
        paths = sources;
        for (const Asset::Catalog& catalog : plan.content.catalogs) {
            for (const Asset::CatalogEntry& entry : catalog.assets) paths.push_back(entry.path);
        }
    }
    for (const BuildEntry& build : manifest->builds) {
        if (spelling == Spelling::FilesRead && std::find(builds.begin(), builds.end(), &build) == builds.end()) continue;
        for (const BuildOutput& output : build.outputs) paths.push_back(output.path);
    }
    if (auto spelled = detail::CheckSpelling(request.contentRoot, paths); !spelled) {
        return Base::Err(std::move(spelled).error());
    }
    auto kept = detail::KeptFiles::Of(request.contentRoot, plan.content, sources);
    if (!kept) return Base::Err(std::move(kept).error());
    detail::FileCache files(request.contentRoot);
    for (const BuildEntry* build : builds) {
        auto converted = Convert(*build, index, files);
        if (!converted) return Base::Err(std::move(converted).error());
        for (const detail::OutputFormat& format : converted->converter->outputs) {
            const BuildOutput* output = build->Output(format.role);
            auto registration = Reconcile(*output, format.type, plan.content, index);
            if (!registration) return Base::Err(std::move(registration).error());
            if (*registration) plan.registrations.push_back(std::move(**registration));
            const std::array<std::string, 1> own{output->id};
            if (auto refused = kept->Refuse(Asset::JoinContentRoot(request.contentRoot, output->path), own); !refused) {
                return Base::Err(std::move(refused).error());
            }
            plan.outputs.push_back({output->path, converted->Take(format.role)});
        }
    }

    auto catalogs = detail::PlanCatalogEdits(plan.content, plan.registrations);
    if (!catalogs) return Base::Err(std::move(catalogs).error());
    plan.catalogs = std::move(catalogs).value();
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
    auto plan = MakePlan(request, Spelling::FilesRead);
    if (!plan) return Base::Err(std::move(plan).error());

    BuildReport report;
    std::vector<detail::FileWrite> files;
    for (const PlannedOutput& planned : plan->outputs) {
        auto existing = Existing(Asset::JoinContentRoot(request.contentRoot, planned.path));
        if (!existing) return Base::Err(std::move(existing).error());
        if (Same(*existing, planned.text)) {
            report.unchanged.push_back(planned.path);
        } else {
            files.push_back({planned.path, detail::AsBytes(planned.text)});
        }
    }
    auto written = detail::WriteContent(request.contentRoot, plan->content, files, plan->catalogs.edits,
                                        plan->catalogs.planned);
    if (!written) return Base::Err(std::move(written).error());
    report.written = std::move(written).value();
    for (const RegistrationRequest& registration : plan->registrations) report.registered.push_back(registration.id);
    return report;
}

Result<CheckReport> Check(const BuildRequest& request) {
    auto plan = MakePlan(request, Spelling::EveryFile);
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
