#include "asset_builder/Build.hpp"

#include "asset_builder/Manifest.hpp"
#include "asset_builder/OutputRecord.hpp"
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
#include <map>
#include <optional>
#include <set>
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
    std::vector<std::string> deregistrations; // ids of outputs no longer made, taken out of their catalog
    std::vector<std::string> deletions;       // content paths of outputs no longer made, whose files are removed
    std::vector<std::string> removed;         // content paths of outputs no longer made that the content still had
    detail::CatalogPlan catalogs;
    OutputRecord record;                       // as it must be after the build
    std::optional<std::string> recordText;     // the record file's text as read; none when there is none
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
};

// Every output of the build has its id and path written once per record exactly when the converter makes it so.
Result<void> CheckOutputs(const detail::Converter& converter, const BuildEntry& build) {
    for (const detail::OutputFormat& format : converter.outputs) {
        const BuildOutput* output = build.Output(format.role);
        if (output->PerRecord() == format.perRecord) continue;
        return Base::Err(Error::Make(ErrorCode::InvalidManifest,
                                     format.perRecord ? "the converter makes this output once per record: its id and path have " +
                                                            std::string(kRecordKey)
                                                      : "the converter makes this output once: its id and path have no " +
                                                            std::string(kRecordKey),
                                     build.source + ": outputs." + output->role));
    }
    return {};
}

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
    if (auto checked = CheckOutputs(**converter, build); !checked) return Base::Err(std::move(checked).error());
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

// The output record as read, and its text; an empty record when there is no file.
Result<std::pair<OutputRecord, std::optional<std::string>>> ReadRecord(const std::string& root) {
    auto bytes = Existing(Asset::JoinContentRoot(root, kOutputRecordName));
    if (!bytes) return Base::Err(std::move(bytes).error());
    if (!*bytes) return std::pair<OutputRecord, std::optional<std::string>>();
    std::string text(detail::AsText(**bytes));
    auto record = ParseOutputRecord(text);
    if (!record) return Base::Err(std::move(record).error());
    return std::pair(std::move(record).value(), std::optional<std::string>(std::move(text)));
}

// The ids and paths outputs hold: each names one output.
class Taken final {
public:
    // InvalidManifest naming where when the id or path is another output's or the path is a source.
    Result<void> Take(const std::string& id, const std::string& path, const std::string& where) {
        if (sources_.contains(path)) return Base::Err(Invalid("an output's path is a source", where + ": " + path));
        if (!paths_.insert(path).second) return Base::Err(Invalid("two outputs have this path", where + ": " + path));
        if (!ids_.insert(id).second) return Base::Err(Invalid("two outputs have this id", where + ": " + id));
        return {};
    }
    void Source(const std::string& path) { sources_.insert(path); }

private:
    static Error Invalid(std::string message, std::string detail) {
        return Error::Make(ErrorCode::InvalidManifest, std::move(message), std::move(detail));
    }
    std::set<std::string, std::less<>> sources_;
    std::set<std::string, std::less<>> paths_;
    std::set<std::string, std::less<>> ids_;
};

// The outputs a record holds that a build no longer makes: those of each source built now that it did not make again
// and, when every build is made, those of each source the manifest no longer has.
std::vector<RecordedOutput> NoLongerMade(const OutputRecord& record, const BuildManifest& manifest,
                                         const std::map<std::string, std::vector<RecordedOutput>, std::less<>>& made,
                                         const bool everyBuild) {
    std::vector<RecordedOutput> stale;
    for (const RecordedBuild& recorded : record.builds) {
        const auto now = made.find(recorded.source);
        if (now == made.end() && !(everyBuild && manifest.Find(recorded.source) == nullptr)) continue;
        for (const RecordedOutput& output : recorded.outputs) {
            if (now != made.end() && std::find(now->second.begin(), now->second.end(), output) != now->second.end()) continue;
            if (std::find(stale.begin(), stale.end(), output) == stale.end()) stale.push_back(output);
        }
    }
    return stale;
}

// The record after the build: the builds made now with what they made, the others as recorded, in the manifest's order;
// a source the manifest no longer has is dropped when every build is made, else kept after them.
OutputRecord NextRecord(const OutputRecord& record, const BuildManifest& manifest,
                        const std::map<std::string, std::vector<RecordedOutput>, std::less<>>& made, const bool everyBuild) {
    OutputRecord next;
    for (const BuildEntry& build : manifest.builds) {
        if (const auto now = made.find(build.source); now != made.end()) {
            next.builds.push_back({build.source, now->second});
        } else if (const RecordedBuild* recorded = record.Find(build.source)) {
            next.builds.push_back(*recorded);
        }
    }
    if (!everyBuild) {
        for (const RecordedBuild& recorded : record.builds) {
            if (manifest.Find(recorded.source) == nullptr) next.builds.push_back(recorded);
        }
    }
    return next;
}

// Whose spelling a plan checks before converting, besides the outputs it writes: the files it reads (FileCache does),
// or also every registered file and every build's source and outputs, so that check names every file to rename at once.
enum class Spelling : std::uint8_t { FilesRead = 1, EveryFile };

Result<Plan> MakePlan(const BuildRequest& request, const Spelling spelling) {
    auto content = detail::ReadContentRoot(request.contentRoot);
    if (!content) return Base::Err(std::move(content).error());
    const std::array<std::string, 2> ownFiles{std::string(kManifestName), std::string(kOutputRecordName)};
    if (auto spelled = detail::CheckSpelling(request.contentRoot, ownFiles); !spelled) {
        return Base::Err(std::move(spelled).error());
    }
    auto manifestBytes = detail::ReadFile(Asset::JoinContentRoot(request.contentRoot, kManifestName));
    if (!manifestBytes) return Base::Err(std::move(manifestBytes).error());
    auto manifest = ParseManifest(detail::AsText(*manifestBytes));
    if (!manifest) return Base::Err(std::move(manifest).error());
    auto record = ReadRecord(request.contentRoot);
    if (!record) return Base::Err(std::move(record).error());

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
    const auto building = [&](const BuildEntry& build) { return std::find(builds.begin(), builds.end(), &build) != builds.end(); };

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
        if (spelling == Spelling::FilesRead && !building(build)) continue;
        for (const BuildOutput& output : build.outputs) {
            if (!output.PerRecord()) paths.push_back(output.path); // a per-record output's, once made
        }
    }
    if (auto spelled = detail::CheckSpelling(request.contentRoot, paths); !spelled) {
        return Base::Err(std::move(spelled).error());
    }
    auto kept = detail::KeptFiles::Of(request.contentRoot, plan.content, sources);
    if (!kept) return Base::Err(std::move(kept).error());

    // What the builds not made now hold: their outputs made once, and what the record says the others made.
    Taken taken;
    for (const std::string& source : sources) taken.Source(source);
    for (const BuildEntry& build : manifest->builds) {
        if (building(build)) continue;
        for (const BuildOutput& output : build.outputs) {
            if (output.PerRecord()) continue;
            if (auto took = taken.Take(output.id, output.path, build.source + ": outputs." + output.role); !took) {
                return Base::Err(std::move(took).error());
            }
        }
        if (const RecordedBuild* recorded = record->first.Find(build.source)) {
            for (const RecordedOutput& output : recorded->outputs) {
                // An output made once was taken above; a per-record one is the record's.
                if (std::any_of(build.outputs.begin(), build.outputs.end(),
                                [&](const BuildOutput& each) { return !each.PerRecord() && each.id == output.id; })) {
                    continue;
                }
                if (auto took = taken.Take(output.id, output.path, std::string(kOutputRecordName) + ": " + build.source); !took) {
                    return Base::Err(std::move(took).error());
                }
            }
        }
    }

    // With --source, a source the manifest no longer has keeps what the record says it made until every build is made.
    if (request.source) {
        for (const RecordedBuild& recorded : record->first.builds) {
            if (manifest->Find(recorded.source) != nullptr) continue;
            for (const RecordedOutput& output : recorded.outputs) {
                if (auto took = taken.Take(output.id, output.path, std::string(kOutputRecordName) + ": " + recorded.source); !took) {
                    return Base::Err(std::move(took).error());
                }
            }
        }
    }

    std::map<std::string, std::vector<RecordedOutput>, std::less<>> made;
    detail::FileCache files(request.contentRoot);
    for (const BuildEntry* build : builds) {
        auto converted = Convert(*build, index, files);
        if (!converted) return Base::Err(std::move(converted).error());
        std::vector<RecordedOutput>& madeNow = made[build->source];
        for (detail::ConvertedOutput& convertedOutput : converted->outputs) {
            const auto format = std::find_if(converted->converter->outputs.begin(), converted->converter->outputs.end(),
                                             [&](const detail::OutputFormat& each) { return each.role == convertedOutput.role; });
            GYO_ASSERT(format != converted->converter->outputs.end());
            GYO_ASSERT(format->perRecord != convertedOutput.key.empty());
            const BuildOutput& written = *build->Output(format->role);
            std::string where = build->source + ": outputs." + written.role;
            BuildOutput output = written;
            if (format->perRecord) {
                where += " of the record " + convertedOutput.key;
                output = written.Expanded(convertedOutput.key);
                if (auto checked = CheckExpanded(output, where); !checked) return Base::Err(std::move(checked).error());
            }
            if (auto took = taken.Take(output.id, output.path, where); !took) return Base::Err(std::move(took).error());
            if (format->perRecord) {
                const std::array<std::string, 1> path{output.path};
                if (auto spelled = detail::CheckSpelling(request.contentRoot, path); !spelled) {
                    return Base::Err(std::move(spelled).error());
                }
            }
            auto registration = Reconcile(output, format->type, plan.content, index);
            if (!registration) return Base::Err(std::move(registration).error());
            if (*registration) plan.registrations.push_back(std::move(**registration));
            const std::array<std::string, 1> own{output.id};
            if (auto refused = kept->Refuse(Asset::JoinContentRoot(request.contentRoot, output.path), own); !refused) {
                return Base::Err(std::move(refused).error());
            }
            madeNow.push_back({output.id, output.path});
            plan.outputs.push_back({output.path, std::move(convertedOutput.text)});
        }
    }

    // What a build no longer makes is taken out: its catalog entry, when the catalog still has it at that path, and its
    // file. An output the build still holds (made now, recorded for a build not made now, or made once by the
    // manifest) is left; a catalog that has its id at another path or its path under another id refuses the build.
    const bool everyBuild = !request.source.has_value();
    plan.record = NextRecord(record->first, *manifest, made, everyBuild);
    plan.recordText = std::move(record->second);
    std::set<std::string, std::less<>> heldIds;
    std::set<std::string, std::less<>> heldPaths;
    for (const RecordedBuild& build : plan.record.builds) {
        for (const RecordedOutput& output : build.outputs) {
            heldIds.insert(output.id);
            heldPaths.insert(output.path);
        }
    }
    for (const BuildEntry& build : manifest->builds) {
        for (const BuildOutput& output : build.outputs) {
            if (output.PerRecord()) continue;
            heldIds.insert(output.id);
            heldPaths.insert(output.path);
        }
    }
    for (const RecordedOutput& stale : NoLongerMade(record->first, *manifest, made, everyBuild)) {
        const bool keepId = heldIds.contains(stale.id);
        const bool keepPath = heldPaths.contains(stale.path);
        if (keepId && keepPath) continue;
        bool removing = false;
        const Asset::CatalogEntry* entry = detail::FindEntry(plan.content, stale.id);
        if (!keepId && entry != nullptr) {
            if (entry->path != stale.path) {
                return Base::Err(Mismatch("the record and the catalog disagree: the id is registered at another path",
                                          std::string(kOutputRecordName) + ": " + stale.id + " at " + stale.path +
                                              "; catalog: " + stale.id + " at " + entry->path));
            }
            plan.deregistrations.push_back(stale.id);
            removing = true;
        }
        if (!keepPath) {
            for (const Asset::CatalogEntry* other : index.At(stale.path)) {
                if (other->id.Text() == stale.id) continue;
                return Base::Err(Mismatch("the record and the catalog disagree: the path is registered under another id",
                                          std::string(kOutputRecordName) + ": " + stale.id + " at " + stale.path +
                                              "; catalog: " + other->id.Text() + " at " + stale.path));
            }
            const std::string target = Asset::JoinContentRoot(request.contentRoot, stale.path);
            const std::array<std::string, 1> own{stale.id};
            if (auto refused = kept->Refuse(target, own); !refused) return Base::Err(std::move(refused).error());
            auto exists = detail::Exists(target);
            if (!exists) return Base::Err(std::move(exists).error());
            if (*exists) {
                plan.deletions.push_back(stale.path);
                removing = true;
            }
        }
        if (removing) plan.removed.push_back(stale.path);
    }

    auto catalogs = detail::PlanCatalogEdits(plan.content, plan.registrations, plan.deregistrations);
    if (!catalogs) return Base::Err(std::move(catalogs).error());
    plan.catalogs = std::move(catalogs).value();
    return plan;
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
    auto written = detail::WriteContent(request.contentRoot, plan->content, files, plan->catalogs.edits, plan->deletions,
                                        plan->catalogs.planned);
    if (!written) return Base::Err(std::move(written).error());
    report.written = std::move(written).value();
    // The record last: a build that stops before it leaves the old one, and the next build takes out again what that
    // one says.
    const std::string recordText = OutputRecordText(plan->record);
    if (plan->recordText != recordText && (plan->recordText || !plan->record.builds.empty())) {
        if (auto done = detail::WriteFileReplacing(Asset::JoinContentRoot(request.contentRoot, kOutputRecordName),
                                                   detail::AsBytes(recordText));
            !done) {
            Error error = std::move(done).error();
            error.detail += "; written before it: everything else";
            return Base::Err(std::move(error));
        }
        report.written.emplace_back(kOutputRecordName);
    }
    for (const RegistrationRequest& registration : plan->registrations) report.registered.push_back(registration.id);
    report.removed = std::move(plan->removed);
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
    report.stale = std::move(plan->removed);
    const std::string recordText = OutputRecordText(plan->record);
    report.recordOutdated = plan->recordText != recordText && (plan->recordText || !plan->record.builds.empty());
    return report;
}

} // namespace asset_builder
