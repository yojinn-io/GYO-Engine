#include "asset_builder/Manifest.hpp"

#include "engine/asset/AssetId.hpp"
#include "engine/asset/ContentPath.hpp"
#include "engine/json/Document.hpp"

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
    return Error::Make(ErrorCode::InvalidManifest, std::move(message), std::move(where));
}

std::string At(const std::string& where, const std::string_view member) {
    return where.empty() ? std::string(member) : where + "." + std::string(member);
}

std::string At(const std::string& where, const std::size_t index) { return where + "[" + std::to_string(index) + "]"; }

// The object with exactly these members.
Result<Json::ObjectView> ObjectWith(const Json::Value value, const std::string& where,
                                    const std::initializer_list<std::string_view> members) {
    const auto object = value.AsObject();
    if (!object) return Base::Err(Invalid("not an object", where.empty() ? "the manifest" : where));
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

Result<std::uint64_t> VersionAt(const Json::ObjectView object, const std::string& where) {
    const auto version = object.Find("version")->AsUint64();
    if (!version) return Base::Err(Invalid("not a non-negative integer", At(where, "version")));
    return *version;
}

// A path a manifest names for a file of the content root.
Result<std::string> PathAt(const Json::ObjectView object, const std::string_view name, const std::string& where) {
    auto path = StringAt(object, name, where);
    if (!path) return path;
    if (!Asset::IsRelativeContentPath(*path) || *path == Asset::kContentManifestName || *path == kManifestName) {
        return Base::Err(Invalid("not a relative content path of an asset", At(where, name) + ": " + *path));
    }
    return path;
}

Result<BuildOutput> ReadOutput(const std::string_view role, const Json::Value value, const std::string& where) {
    auto object = ObjectWith(value, where, {"id", "path", "format", "version"});
    if (!object) return Base::Err(std::move(object).error());
    BuildOutput output;
    output.role = std::string(role);
    auto id = StringAt(*object, "id", where);
    if (!id) return Base::Err(std::move(id).error());
    if (!Asset::IsValidAssetId(*id)) return Base::Err(Invalid("not an asset id", At(where, "id") + ": " + *id));
    output.id = std::move(id).value();
    auto path = PathAt(*object, "path", where);
    if (!path) return Base::Err(std::move(path).error());
    output.path = std::move(path).value();
    auto format = StringAt(*object, "format", where);
    if (!format) return Base::Err(std::move(format).error());
    output.format = std::move(format).value();
    auto version = VersionAt(*object, where);
    if (!version) return Base::Err(std::move(version).error());
    output.version = *version;
    return output;
}

Result<BuildEntry> ReadBuild(const Json::Value value, const std::string& where) {
    auto object = ObjectWith(value, where, {"source", "outputs", "params"});
    if (!object) return Base::Err(std::move(object).error());
    BuildEntry entry;
    auto source = PathAt(*object, "source", where);
    if (!source) return Base::Err(std::move(source).error());
    entry.source = std::move(source).value();

    const std::string outputsAt = At(where, "outputs");
    const auto outputs = object->Find("outputs")->AsObject();
    if (!outputs) return Base::Err(Invalid("not an object", outputsAt));
    for (const Json::Member member : *outputs) {
        auto output = ReadOutput(member.key, member.value, At(outputsAt, member.key));
        if (!output) return Base::Err(std::move(output).error());
        entry.outputs.push_back(std::move(output).value());
    }

    const std::string paramsAt = At(where, "params");
    const auto params = object->Find("params")->AsObject();
    if (!params) return Base::Err(Invalid("not an object", paramsAt));
    for (const Json::Member member : *params) {
        const auto text = member.value.AsString();
        if (!text) return Base::Err(Invalid("not a string", At(paramsAt, member.key)));
        entry.parameters.push_back({std::string(member.key), std::string(*text)});
    }
    return entry;
}

} // namespace

const BuildOutput* BuildEntry::Output(const std::string_view role) const noexcept {
    const auto found = std::find_if(outputs.begin(), outputs.end(), [&](const BuildOutput& each) { return each.role == role; });
    return found == outputs.end() ? nullptr : &*found;
}

const std::string* BuildEntry::Parameter(const std::string_view name) const noexcept {
    const auto found =
        std::find_if(parameters.begin(), parameters.end(), [&](const BuildParameter& each) { return each.name == name; });
    return found == parameters.end() ? nullptr : &found->value;
}

const BuildEntry* BuildManifest::Find(const std::string_view source) const noexcept {
    const auto found = std::find_if(builds.begin(), builds.end(), [&](const BuildEntry& each) { return each.source == source; });
    return found == builds.end() ? nullptr : &*found;
}

Result<BuildManifest> ParseManifest(const std::string_view text) {
    auto document = Json::Parse(text);
    if (!document) return Base::Err(Invalid("not JSON", Base::Describe(document.error())));
    auto root = ObjectWith(document->Root(), "", {"schema", "version", "builds"});
    if (!root) return Base::Err(std::move(root).error());
    auto schema = StringAt(*root, "schema", "");
    if (!schema) return Base::Err(std::move(schema).error());
    if (*schema != kManifestSchema) return Base::Err(Invalid("not " + std::string(kManifestSchema), "schema: " + *schema));
    auto version = VersionAt(*root, "");
    if (!version) return Base::Err(std::move(version).error());
    if (*version != kManifestVersion) {
        return Base::Err(Invalid("a version this tool does not read", "version: " + std::to_string(*version)));
    }
    const auto builds = root->Find("builds")->AsArray();
    if (!builds) return Base::Err(Invalid("not an array", "builds"));

    BuildManifest manifest;
    std::size_t index = 0;
    for (const Json::Value value : *builds) {
        auto entry = ReadBuild(value, At("builds", index++));
        if (!entry) return Base::Err(std::move(entry).error());
        manifest.builds.push_back(std::move(entry).value());
    }

    // Every source, output path and output id names one thing.
    std::set<std::string_view> sources;
    for (std::size_t b = 0; b < manifest.builds.size(); ++b) {
        if (!sources.insert(manifest.builds[b].source).second) {
            return Base::Err(Invalid("two builds have this source", At(At("builds", b), "source") + ": " + manifest.builds[b].source));
        }
    }
    std::set<std::string_view> paths;
    std::set<std::string_view> ids;
    for (std::size_t b = 0; b < manifest.builds.size(); ++b) {
        for (const BuildOutput& output : manifest.builds[b].outputs) {
            const std::string where = At(At(At("builds", b), "outputs"), output.role);
            if (sources.contains(output.path)) return Base::Err(Invalid("an output's path is a source", At(where, "path") + ": " + output.path));
            if (!paths.insert(output.path).second) return Base::Err(Invalid("two outputs have this path", At(where, "path") + ": " + output.path));
            if (!ids.insert(output.id).second) return Base::Err(Invalid("two outputs have this id", At(where, "id") + ": " + output.id));
        }
    }
    return manifest;
}

} // namespace asset_builder
