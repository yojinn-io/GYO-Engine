#include "asset_builder/OutputRecord.hpp"

#include "engine/asset/AssetId.hpp"
#include "engine/asset/ContentPath.hpp"
#include "engine/base/Assert.hpp"
#include "engine/json/Document.hpp"
#include "engine/json/Writer.hpp"

#include <algorithm>
#include <initializer_list>
#include <set>
#include <utility>

namespace asset_builder {
namespace {

namespace Asset = GYO::Engine::Asset;
namespace Base = GYO::Engine::Base;
namespace Json = GYO::Engine::Json;

Error Invalid(std::string message, std::string where) {
    return Error::Make(ErrorCode::InvalidManifest, std::move(message), std::string(kOutputRecordName) + ": " + std::move(where));
}

std::string At(const std::string& where, const std::string_view member) {
    return where.empty() ? std::string(member) : where + "." + std::string(member);
}

std::string At(const std::string& where, const std::size_t index) { return where + "[" + std::to_string(index) + "]"; }

// The object with exactly these members.
Result<Json::ObjectView> ObjectWith(const Json::Value value, const std::string& where,
                                    const std::initializer_list<std::string_view> members) {
    const auto object = value.AsObject();
    if (!object) return Base::Err(Invalid("not an object", where.empty() ? "the record" : where));
    for (const Json::Member member : *object) {
        if (std::find(members.begin(), members.end(), member.key) == members.end()) {
            return Base::Err(Invalid("a member this version does not have", At(where, member.key)));
        }
    }
    for (const std::string_view name : members) {
        if (!object->Find(name)) return Base::Err(Invalid("missing", At(where, name)));
    }
    return *object;
}

Result<std::string> StringAt(const Json::ObjectView object, const std::string_view name, const std::string& where) {
    const auto text = object.Find(name)->AsString();
    if (!text) return Base::Err(Invalid("not a string", At(where, name)));
    return std::string(*text);
}

Result<std::string> PathAt(const Json::ObjectView object, const std::string_view name, const std::string& where) {
    auto path = StringAt(object, name, where);
    if (path && !Asset::IsRelativeContentPath(*path)) {
        return Base::Err(Invalid("not a relative content path", At(where, name) + ": " + *path));
    }
    return path;
}

Result<Json::ArrayView> ArrayAt(const Json::ObjectView object, const std::string_view name, const std::string& where) {
    const auto array = object.Find(name)->AsArray();
    if (!array) return Base::Err(Invalid("not an array", At(where, name)));
    return *array;
}

Result<RecordedOutput> ReadOutput(const Json::Value value, const std::string& where) {
    auto object = ObjectWith(value, where, {"id", "path"});
    if (!object) return Base::Err(std::move(object).error());
    auto id = StringAt(*object, "id", where);
    if (!id) return Base::Err(std::move(id).error());
    if (!Asset::IsValidAssetId(*id)) return Base::Err(Invalid("not an asset id", At(where, "id") + ": " + *id));
    auto path = PathAt(*object, "path", where);
    if (!path) return Base::Err(std::move(path).error());
    return RecordedOutput{std::move(id).value(), std::move(path).value()};
}

Result<RecordedBuild> ReadBuild(const Json::Value value, const std::string& where) {
    auto object = ObjectWith(value, where, {"source", "outputs"});
    if (!object) return Base::Err(std::move(object).error());
    auto source = PathAt(*object, "source", where);
    if (!source) return Base::Err(std::move(source).error());
    auto outputs = ArrayAt(*object, "outputs", where);
    if (!outputs) return Base::Err(std::move(outputs).error());
    RecordedBuild build{std::move(source).value(), {}};
    std::size_t index = 0;
    for (const Json::Value output : *outputs) {
        auto read = ReadOutput(output, At(At(where, "outputs"), index++));
        if (!read) return Base::Err(std::move(read).error());
        build.outputs.push_back(std::move(read).value());
    }
    return build;
}

} // namespace

const RecordedBuild* OutputRecord::Find(const std::string_view source) const noexcept {
    const auto found = std::find_if(builds.begin(), builds.end(), [&](const RecordedBuild& each) { return each.source == source; });
    return found == builds.end() ? nullptr : &*found;
}

Result<OutputRecord> ParseOutputRecord(const std::string_view text) {
    auto document = Json::Parse(text);
    if (!document) return Base::Err(Invalid("not JSON", Base::Describe(document.error())));
    auto root = ObjectWith(document->Root(), "", {"schema", "version", "builds"});
    if (!root) return Base::Err(std::move(root).error());
    auto schema = StringAt(*root, "schema", "");
    if (!schema) return Base::Err(std::move(schema).error());
    if (*schema != kOutputRecordSchema) return Base::Err(Invalid("not " + std::string(kOutputRecordSchema), "schema: " + *schema));
    const auto version = root->Find("version")->AsUint64();
    if (!version || *version != kOutputRecordVersion) return Base::Err(Invalid("a version this tool does not read", "version"));
    auto builds = ArrayAt(*root, "builds", "");
    if (!builds) return Base::Err(std::move(builds).error());
    OutputRecord record;
    std::set<std::string, std::less<>> sources;
    std::size_t index = 0;
    for (const Json::Value value : *builds) {
        const std::string where = At("builds", index++);
        auto build = ReadBuild(value, where);
        if (!build) return Base::Err(std::move(build).error());
        if (!sources.insert(build->source).second) {
            return Base::Err(Invalid("two builds have this source", At(where, "source") + ": " + build->source));
        }
        record.builds.push_back(std::move(build).value());
    }
    return record;
}

std::string OutputRecordText(const OutputRecord& record) {
    std::string text;
    // An output, at nesting level 4, on a line of its own.
    Json::Writer writer(text, Json::Layout{.indent = 2, .lines = 4});
    writer.BeginObject();
    writer.Key("schema");
    writer.String(kOutputRecordSchema);
    writer.Key("version");
    writer.Uint(kOutputRecordVersion);
    writer.Key("builds");
    writer.BeginArray();
    for (const RecordedBuild& build : record.builds) {
        writer.BeginObject();
        writer.Key("source");
        writer.String(build.source);
        writer.Key("outputs");
        writer.BeginArray();
        for (const RecordedOutput& output : build.outputs) {
            writer.BeginObject();
            writer.Key("id");
            writer.String(output.id);
            writer.Key("path");
            writer.String(output.path);
            writer.EndObject();
        }
        writer.EndArray();
        writer.EndObject();
    }
    writer.EndArray();
    writer.EndObject();
    // Every string is a content path or an asset id (ASCII the record's reader takes): the writer has nothing to refuse.
    GYO_ASSERT(writer.Finish().has_value());
    return text + "\n";
}

} // namespace asset_builder
