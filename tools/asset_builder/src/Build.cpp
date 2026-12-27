#include "asset_builder/Build.hpp"

#include "asset_builder/Manifest.hpp"
#include "asset_builder/OutputRecord.hpp"
#include "asset_builder/CatalogEdits.hpp"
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
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace asset_builder {
namespace {

namespace Asset = GYO::Engine::Asset;
namespace Base = GYO::Engine::Base;
namespace Json = GYO::Engine::Json;

struct PlannedOutput final {
    std::string path; // the output's content path (the manifest it came from does not outlive the plan's making)
    std::string text;
};

// An output the record says a build made and it no longer makes, and what taking it out does.
struct Removal final {
    std::string id;
    std::string path;
    bool deregister{}; // its entry is taken out of its catalog
    bool move{};       // its entry moves to the path the output holding its id has (Reconcile)
    bool remove{};     // its file is removed
};

struct Plan final {
    Asset::Content content;
    std::vector<PlannedOutput> outputs;
    std::vector<RegistrationRequest> registrations;
    std::vector<Removal> removals;
    CatalogPlan catalogs;
    std::optional<std::string> record; // the output record's text, when a build writes it anew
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

// The output against the catalogs, the entries a build takes out left out: nothing to do, a registration to make, an
// entry to move from the path the record says the id had (PlanRegistration moves it in place, keeping the rest of it),
// or a refusal.
Result<std::optional<RegistrationRequest>> Reconcile(const BuildOutput& output, const std::string_view type,
                                                     const Asset::Content& content, const detail::CatalogIndex& index,
                                                     const std::vector<Removal>& removals) {
    const auto leaves = [&](const std::string_view id) { // its entry is taken out or moves from where it is
        return std::any_of(removals.begin(), removals.end(), [&](const Removal& removal) {
            return (removal.deregister || removal.move) && removal.id == id;
        });
    };
    for (const Asset::CatalogEntry* entry : index.At(output.path)) {
        if (entry->id.Text() != output.id && !leaves(entry->id.Text())) {
            return Base::Err(Mismatch("the manifest and the catalog disagree: the path is registered under another id",
                                      "manifest: " + output.id + " at " + output.path + "; catalog: " + entry->id.Text() +
                                          " at " + output.path));
        }
    }
    const Asset::CatalogEntry* entry = detail::FindEntry(content, output.id); // a held id is never taken out
    if (entry == nullptr) {
        return std::optional<RegistrationRequest>(RegistrationRequest{output.id, std::string(type), output.path});
    }
    if (entry->type != type) {
        return Base::Err(Mismatch("the manifest and the catalog disagree: the id is registered as another type",
                                  "catalog: " + output.id + " is " + entry->type + ", the output is " + std::string(type)));
    }
    if (entry->path != output.path) {
        const bool moves = std::any_of(removals.begin(), removals.end(), [&](const Removal& removal) {
            return removal.move && removal.id == output.id && removal.path == entry->path;
        });
        if (!moves) {
            return Base::Err(Mismatch("the manifest and the catalog disagree: the id is registered at another path",
                                      "manifest: " + output.id + " at " + output.path + "; catalog: " + output.id + " at " +
                                          entry->path));
        }
        return std::optional<RegistrationRequest>(RegistrationRequest{output.id, std::string(type), output.path});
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

// Whether this run answers for what the record says a source made: every source when every build is made (one the
// manifest no longer has is then taken out), else only the one built.
bool InScope(const BuildRequest& request, const std::string_view source) {
    return !request.source || *request.source == source;
}

// The outputs, each holding its id and its path, and the sources, which no output may be.
class Taken final {
public:
    // InvalidManifest naming where when the id or path is another output's or the path is a source. Held: the output
    // is out of this run's scope, so it is left as it is.
    enum class By : std::uint8_t { ThisRun, Held };
    Result<void> Take(const std::string& id, const std::string& path, const std::string& where, const By by = By::ThisRun) {
        if (sources_.contains(path)) return Base::Err(Invalid("an output's path is a source", where + ": " + path));
        if (paths_.contains(path)) return Base::Err(Invalid("two outputs have this path", where + ": " + path));
        if (ids_.contains(id)) return Base::Err(Invalid("two outputs have this id", where + ": " + id));
        ids_.emplace(id, path);
        paths_.emplace(path, id);
        if (by == By::Held) held_.insert(id);
        return {};
    }
    void Source(const std::string& path) { sources_.insert(path); }

    // The path of the output holding the id, or null.
    [[nodiscard]] const std::string* PathOf(const std::string_view id) const { return Find(ids_, id); }
    // The id of the output holding the path, or null.
    [[nodiscard]] const std::string* IdAt(const std::string_view path) const { return Find(paths_, path); }
    // Whether the output holding the id is out of this run's scope.
    [[nodiscard]] bool Held(const std::string_view id) const { return held_.contains(id); }

private:
    using Map = std::map<std::string, std::string, std::less<>>;
    static const std::string* Find(const Map& map, const std::string_view key) {
        const auto found = map.find(key);
        return found == map.end() ? nullptr : &found->second;
    }
    static Error Invalid(std::string message, std::string detail) {
        return Error::Make(ErrorCode::InvalidManifest, std::move(message), std::move(detail));
    }
    std::set<std::string, std::less<>> sources_;
    std::set<std::string, std::less<>> held_;
    Map ids_;
    Map paths_;
};

// What this run leaves as it is: the outputs made once of the builds out of scope, as the manifest has them, and what
// the record says the sources out of scope made (their per-record outputs; one made once is the manifest's).
Result<Taken> HeldOutOfScope(const BuildRequest& request, const BuildManifest& manifest, const OutputRecord& record) {
    Taken taken;
    for (const BuildEntry& build : manifest.builds) taken.Source(build.source);
    for (const BuildEntry& build : manifest.builds) {
        if (InScope(request, build.source)) continue;
        for (const BuildOutput& output : build.outputs) {
            if (output.PerRecord()) continue;
            if (auto took = taken.Take(output.id, output.path, build.source + ": outputs." + output.role, Taken::By::Held);
                !took) {
                return Base::Err(std::move(took).error());
            }
        }
    }
    for (const RecordedBuild& recorded : record.builds) {
        if (InScope(request, recorded.source)) continue;
        const BuildEntry* build = manifest.Find(recorded.source);
        for (const RecordedOutput& output : recorded.outputs) {
            if (build != nullptr && std::any_of(build->outputs.begin(), build->outputs.end(), [&](const BuildOutput& each) {
                    return !each.PerRecord() && each.id == output.id;
                })) {
                continue;
            }
            if (auto took = taken.Take(output.id, output.path, std::string(kOutputRecordName) + ": " + recorded.source,
                                         Taken::By::Held);
                !took) {
                return Base::Err(std::move(took).error());
            }
        }
    }
    return taken;
}

struct MadeOutput final {
    BuildOutput output; // a per-record output's id and path expanded
    std::string_view type;
    bool perRecord{};
    std::string text;
};

// The build's outputs as its converter makes them, each held to the manifest's rules and taken.
Result<std::vector<MadeOutput>> MakeOutputs(const BuildEntry& build, const detail::CatalogIndex& index,
                                            detail::FileCache& files, Taken& taken) {
    auto converted = Convert(build, index, files);
    if (!converted) return Base::Err(std::move(converted).error());
    const std::span<const detail::OutputFormat> formats = converted->converter->outputs;
    for (const detail::OutputFormat& format : formats) {
        // A converter makes an output made once exactly once.
        GYO_ASSERT(format.perRecord || std::count_if(converted->outputs.begin(), converted->outputs.end(), [&](const auto& each) {
                                           return each.role == format.role;
                                       }) == 1);
    }
    std::vector<MadeOutput> made;
    for (detail::ConvertedOutput& convertedOutput : converted->outputs) {
        const auto format = std::find_if(formats.begin(), formats.end(),
                                         [&](const detail::OutputFormat& each) { return each.role == convertedOutput.role; });
        GYO_ASSERT(format != formats.end());
        GYO_ASSERT(format->perRecord != convertedOutput.key.empty());
        BuildOutput output = *build.Output(format->role);
        std::string where = build.source + ": outputs." + output.role;
        if (format->perRecord) {
            where += " of the record " + convertedOutput.key;
            output = output.Expanded(convertedOutput.key);
            if (auto checked = CheckExpanded(output, where); !checked) return Base::Err(std::move(checked).error());
        }
        if (auto took = taken.Take(output.id, output.path, where); !took) return Base::Err(std::move(took).error());
        made.push_back({std::move(output), format->type, format->perRecord, std::move(convertedOutput.text)});
    }
    return made;
}

using MadeBy = std::map<std::string, std::vector<RecordedOutput>, std::less<>>; // by source

// What the record says a source in scope made and this run did not make again.
std::vector<RecordedOutput> NoLongerMade(const BuildRequest& request, const OutputRecord& record, const MadeBy& made) {
    std::vector<RecordedOutput> stale;
    for (const RecordedBuild& recorded : record.builds) {
        if (!InScope(request, recorded.source)) continue;
        const auto now = made.find(recorded.source); // none: the manifest no longer has the source
        for (const RecordedOutput& output : recorded.outputs) {
            if (now != made.end() && std::find(now->second.begin(), now->second.end(), output) != now->second.end()) continue;
            stale.push_back(output);
        }
    }
    return stale;
}

// The record after the run: what each source built now made, and the sources out of scope as recorded, by source.
OutputRecord NextRecord(const BuildRequest& request, const OutputRecord& record, const MadeBy& made) {
    OutputRecord next;
    for (const RecordedBuild& recorded : record.builds) {
        if (!InScope(request, recorded.source)) next.builds.push_back(recorded);
    }
    for (const auto& [source, outputs] : made) next.builds.push_back({source, outputs});
    std::sort(next.builds.begin(), next.builds.end(),
              [](const RecordedBuild& a, const RecordedBuild& b) { return a.source < b.source; });
    return next;
}

// What taking out each output no longer made does. Its catalog entry, when the catalog has its id at its path, moves to
// where an output holds the id, or is taken out when none does; its file is removed when no output holds the path. An
// output holding both its id and its path is left. A catalog that has the id at another path while no output holds
// the id, or the path under another id while no output holds the path, refuses: the author changed it. The removal of
// a kept file refuses (ReplacesKeptFile); an id an output out of scope holds at another path refuses (InvalidManifest).
Result<std::vector<Removal>> PlanRemovals(const std::string& root, const std::vector<RecordedOutput>& stale,
                                          const Taken& taken, const Asset::Content& content,
                                          const detail::CatalogIndex& index, const detail::KeptFiles& kept) {
    std::vector<Removal> removals;
    for (const RecordedOutput& output : stale) {
        const std::string* heldAt = taken.PathOf(output.id);
        if (heldAt != nullptr && *heldAt == output.path) continue; // made again
        if (heldAt != nullptr && taken.Held(output.id)) {
            // Moved to a build out of scope: nothing this run makes registers it at its new path.
            return Base::Err(Error::Make(ErrorCode::InvalidManifest,
                                         "an output moves to a build that is not made now: make every build",
                                         std::string(kOutputRecordName) + ": " + output.id + " at " + output.path +
                                             "; the manifest: at " + *heldAt));
        }
        Removal removal{output.id, output.path};
        if (const Asset::CatalogEntry* entry = detail::FindEntry(content, output.id)) {
            if (entry->path == output.path) {
                // Held at another path, the entry moves there; held by none, it is taken out.
                (heldAt != nullptr ? removal.move : removal.deregister) = true;
            } else if (heldAt == nullptr) {
                return Base::Err(Mismatch("the record and the catalog disagree: the id is registered at another path",
                                          std::string(kOutputRecordName) + ": " + output.id + " at " + output.path +
                                              "; catalog: " + output.id + " at " + entry->path));
            }
        }
        if (taken.IdAt(output.path) == nullptr) {
            for (const Asset::CatalogEntry* other : index.At(output.path)) {
                if (other->id.Text() == output.id) continue;
                return Base::Err(Mismatch("the record and the catalog disagree: the path is registered under another id",
                                          std::string(kOutputRecordName) + ": " + output.id + " at " + output.path +
                                              "; catalog: " + other->id.Text() + " at " + output.path));
            }
            const std::string target = Asset::JoinContentRoot(root, output.path);
            const std::array<std::string, 1> own{output.id};
            if (auto refused = kept.Refuse(target, own); !refused) return Base::Err(std::move(refused).error());
            auto exists = detail::Exists(target);
            if (!exists) return Base::Err(std::move(exists).error());
            removal.remove = *exists;
        }
        if (removal.deregister || removal.move || removal.remove) removals.push_back(std::move(removal));
    }
    return removals;
}

// A build reads the files as the last run left them: one a build makes or takes out would be read before it is made.
Result<void> CheckReadsNotMade(const detail::FileCache& files, const Taken& taken, const std::vector<Removal>& removals) {
    for (const std::string& path : files.Paths()) {
        const std::string* id = taken.IdAt(path);
        const bool removed = std::any_of(removals.begin(), removals.end(),
                                         [&](const Removal& removal) { return removal.remove && removal.path == path; });
        if (id == nullptr && !removed) continue;
        return Base::Err(Error::Make(ErrorCode::InvalidManifest, "a build reads a file a build makes or takes out",
                                     path + (id != nullptr ? " is " + *id : " is taken out")));
    }
    return {};
}

// Each output against the catalogs (Reconcile) and the files it may replace (KeptFiles), then the catalog edits with
// the entries the removals take out left out (PlanCatalogEdits).
Result<void> PlanRegistrations(const BuildRequest& request, std::vector<MadeOutput>& outputs,
                               const detail::CatalogIndex& index, const detail::KeptFiles& kept, Plan& plan) {
    std::vector<std::string> deregistered;
    for (const Removal& removal : plan.removals) {
        if (removal.deregister) deregistered.push_back(removal.id);
    }
    for (MadeOutput& made : outputs) {
        auto registration = Reconcile(made.output, made.type, plan.content, index, plan.removals);
        if (!registration) return Base::Err(std::move(registration).error());
        if (*registration) plan.registrations.push_back(std::move(**registration));
        std::vector<std::string> own{made.output.id};
        for (const Removal& removal : plan.removals) {
            // The entry that leaves the path: its file is replaced.
            if ((removal.deregister || removal.move) && removal.path == made.output.path) own.push_back(removal.id);
        }
        if (auto refused = kept.Refuse(Asset::JoinContentRoot(request.contentRoot, made.output.path), own); !refused) {
            return Base::Err(std::move(refused).error());
        }
        plan.outputs.push_back({made.output.path, std::move(made.text)});
    }
    // The moves first: each frees the path it leaves for an output registered after it.
    std::stable_partition(plan.registrations.begin(), plan.registrations.end(), [&](const RegistrationRequest& request) {
        return std::any_of(plan.removals.begin(), plan.removals.end(),
                           [&](const Removal& removal) { return removal.move && removal.id == request.id; });
    });
    auto catalogs = PlanCatalogEdits(plan.content, plan.registrations, deregistered);
    if (!catalogs) return Base::Err(std::move(catalogs).error());
    plan.catalogs = std::move(catalogs).value();
    return {};
}

// Whose spelling a plan checks before converting, besides the outputs it writes: the files it reads (FileCache does),
// or also every registered file and every build's source and outputs, so that check names every file to rename at once.
enum class Spelling : std::uint8_t { FilesRead, EveryFile };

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
    if (request.source && manifest->Find(*request.source) == nullptr) {
        return Base::Err(Error::Make(ErrorCode::InvalidManifest, "no build has this source", *request.source));
    }
    auto record = ReadRecord(request.contentRoot);
    if (!record) return Base::Err(std::move(record).error());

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
        if (spelling == Spelling::FilesRead && !InScope(request, build.source)) continue;
        for (const BuildOutput& output : build.outputs) {
            if (!output.PerRecord()) paths.push_back(output.path); // a per-record output's, once made
        }
    }
    if (auto spelled = detail::CheckSpelling(request.contentRoot, paths); !spelled) {
        return Base::Err(std::move(spelled).error());
    }
    auto kept = detail::KeptFiles::Of(request.contentRoot, plan.content, sources);
    if (!kept) return Base::Err(std::move(kept).error());
    auto taken = HeldOutOfScope(request, *manifest, record->first);
    if (!taken) return Base::Err(std::move(taken).error());

    MadeBy made;
    std::vector<MadeOutput> outputs;
    detail::FileCache files(request.contentRoot);
    for (const BuildEntry& build : manifest->builds) {
        if (!InScope(request, build.source)) continue;
        auto madeNow = MakeOutputs(build, index, files, *taken);
        if (!madeNow) return Base::Err(std::move(madeNow).error());
        std::vector<RecordedOutput>& recorded = made[build.source];
        for (MadeOutput& output : *madeNow) {
            recorded.push_back({output.output.id, output.output.path});
            outputs.push_back(std::move(output));
        }
    }
    std::vector<std::string> recordPaths;
    for (const MadeOutput& output : outputs) {
        if (output.perRecord) recordPaths.push_back(output.output.path);
    }
    if (auto spelled = detail::CheckSpelling(request.contentRoot, recordPaths); !spelled) {
        return Base::Err(std::move(spelled).error());
    }

    auto removals = PlanRemovals(request.contentRoot, NoLongerMade(request, record->first, made), *taken, plan.content,
                                 index, *kept);
    if (!removals) return Base::Err(std::move(removals).error());
    plan.removals = std::move(removals).value();

    if (auto read = CheckReadsNotMade(files, *taken, plan.removals); !read) return Base::Err(std::move(read).error());
    if (auto planned = PlanRegistrations(request, outputs, index, *kept, plan); !planned) {
        return Base::Err(std::move(planned).error());
    }

    // The record is written when it changes; a run that makes and holds nothing writes none.
    const OutputRecord next = NextRecord(request, record->first, made);
    std::string recordText = OutputRecordText(next);
    if (record->second != recordText && (record->second || !next.builds.empty())) plan.record = std::move(recordText);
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
    for (const Removal& removal : plan->removals) {
        if (removal.remove) report.removed.push_back(removal.path);
        if (removal.deregister) report.deregistered.push_back(removal.id);
    }
    // The record last: a build that stops before it leaves the old one, and the next build takes out again what that
    // one says.
    std::optional<detail::FileWrite> record;
    if (plan->record) record = detail::FileWrite{std::string(kOutputRecordName), detail::AsBytes(*plan->record)};
    auto written = detail::WriteContent(request.contentRoot, plan->content, files, plan->catalogs.edits, report.removed,
                                        plan->catalogs.planned, record ? &*record : nullptr);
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
    for (const Removal& removal : plan->removals) {
        if (removal.remove) report.stale.push_back(removal.path);
        if (removal.deregister) report.staleEntries.push_back(removal.id);
    }
    report.recordOutdated = plan->record.has_value();
    return report;
}

} // namespace asset_builder
