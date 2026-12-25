#include "voxel_map_editor/NavBake.hpp"

#include "JsonRules.hpp"
#include "NavTexts.hpp"
#include "voxel_map_editor/ChunkedMap.hpp"

#include "engine/base/Sha256.hpp"
#include "engine/voxel_map/VoxelMap.hpp"

#include <algorithm>
#include <cmath>
#include <optional>
#include <utility>

// What a bake is made from: the author's files and the map.
namespace voxel_map_editor {
namespace {

namespace VM = GYO::Engine::VoxelMap;
using namespace JsonRules;
using namespace NavParts;

constexpr std::int64_t kNavSettingsVersion = 1;

Check Metres(const Json::Value& value, const std::string& path, double& out) {
    constexpr double kLimit = 65536.0;
    const auto number = value.AsDouble();
    if (!number || !(std::abs(*number) <= kLimit)) return Broken("a number within +-65536 is expected", path);
    out = *number;
    return std::nullopt;
}

Check PositiveMetres(const Json::Value& value, const std::string& path, double& out) {
    if (Check broken = Metres(value, path, out)) return broken;
    if (!(out > 0.0)) return Broken("a number above 0 is expected", path);
    return std::nullopt;
}

Check Version(const Json::ObjectView& root) {
    std::int64_t version = 0;
    if (Check broken = Integer(Get(root, "version"), "version", version)) return broken;
    if (version != kNavSettingsVersion) return Broken("version 1 is expected", "version");
    return std::nullopt;
}

Check Corner(const Json::Value& value, const std::string& path, Math::Vec3d& out) {
    const auto array = value.AsArray();
    if (!array || array->Size() != 3) return Broken("three numbers are expected", path);
    double* const axes[] = {&out.x, &out.y, &out.z};
    std::size_t i = 0;
    for (const Json::Value item : *array) {
        if (Check broken = Metres(item, At(path, i), *axes[i])) return broken;
        ++i;
    }
    return std::nullopt;
}

Check ReadSettings(const Json::Value& value, NavSettings& out) {
    std::optional<Json::ObjectView> root;
    if (Check broken = ExactObject(value, {"version", "bodies", "voxel", "solids"}, "", "the settings", root)) return broken;
    if (Check broken = Version(*root)) return broken;
    const auto bodies = Get(*root, "bodies").AsArray();
    if (!bodies || bodies->Size() == 0) return Broken("the names of one body or more are expected", "bodies");
    for (const Json::Value item : *bodies) {
        const std::string path = At("bodies", out.bodies.size());
        std::string name;
        if (Check broken = Name(item, path, name)) return broken;
        if (std::find(out.bodies.begin(), out.bodies.end(), name) != out.bodies.end()) return Broken("named twice", path);
        out.bodies.push_back(std::move(name));
    }
    std::optional<Json::ObjectView> voxel;
    if (Check broken = ExactObject(Get(*root, "voxel"), {"size", "height"}, "voxel", "voxel", voxel)) return broken;
    if (Check broken = PositiveMetres(Get(*voxel, "size"), "voxel.size", out.voxel.size)) return broken;
    if (Check broken = PositiveMetres(Get(*voxel, "height"), "voxel.height", out.voxel.height)) return broken;
    const auto solids = Get(*root, "solids").AsArray();
    if (!solids) return Broken("solids is an array", "solids");
    for (const Json::Value item : *solids) {
        const std::string path = At("solids", out.solids.size());
        std::optional<Json::ObjectView> box;
        Math::Aabbd solid;
        if (Check broken = ExactObject(item, {"min", "max"}, path, "a solid", box)) return broken;
        if (Check broken = Corner(Get(*box, "min"), Field(path, "min"), solid.minimum)) return broken;
        if (Check broken = Corner(Get(*box, "max"), Field(path, "max"), solid.maximum)) return broken;
        if (!(solid.minimum.x < solid.maximum.x && solid.minimum.y < solid.maximum.y && solid.minimum.z < solid.maximum.z)) {
            return Broken("min is below max on every axis", path);
        }
        out.solids.push_back(solid);
    }
    return std::nullopt;
}

Check ReadBodies(const Json::Value& value, std::vector<Nav::NavBody>& out) {
    std::optional<Json::ObjectView> root;
    if (Check broken = ExactObject(value, {"version", "bodies"}, "", "the body table", root)) return broken;
    if (Check broken = Version(*root)) return broken;
    const auto bodies = Get(*root, "bodies").AsArray();
    if (!bodies) return Broken("bodies is an array", "bodies");
    for (const Json::Value item : *bodies) {
        const std::string path = At("bodies", out.size());
        std::optional<Json::ObjectView> object;
        if (Check broken = ExactObject(item, {"name", "radius", "height", "max_step"}, path, "a body", object)) return broken;
        Nav::NavBody body;
        double radius = 0.0;
        double height = 0.0;
        double step = 0.0;
        if (Check broken = Name(Get(*object, "name"), Field(path, "name"), body.name)) return broken;
        if (std::any_of(out.begin(), out.end(), [&](const Nav::NavBody& other) { return other.name == body.name; })) {
            return Broken("another body has this name", Field(path, "name"));
        }
        if (Check broken = PositiveMetres(Get(*object, "radius"), Field(path, "radius"), radius)) return broken;
        if (Check broken = PositiveMetres(Get(*object, "height"), Field(path, "height"), height)) return broken;
        if (Check broken = Metres(Get(*object, "max_step"), Field(path, "max_step"), step)) return broken;
        if (step < 0.0 || !(step < height)) return Broken("max_step is 0 or more and below height", Field(path, "max_step"));
        body.radius = static_cast<float>(radius);
        body.height = static_cast<float>(height);
        body.maxStep = static_cast<float>(step);
        out.push_back(std::move(body));
    }
    return std::nullopt;
}

template <class T, class Read>
Result<T> ParseWith(const std::string_view text, const Read& read) {
    T out;
    const auto document = Json::Parse(text);
    if (!document) return Base::Err(Error::Make(ErrorCode::InvalidNavSettings, "not JSON: " + document.error().message));
    if (Check broken = read(document->Root(), out)) {
        return Base::Err(Error::Make(ErrorCode::InvalidNavSettings, std::move(broken->message), std::move(broken->path)));
    }
    return out;
}

} // namespace

Result<NavSettings> ParseNavSettings(const std::string_view text) { return ParseWith<NavSettings>(text, ReadSettings); }

Result<std::vector<Nav::NavBody>> ParseNavBodies(const std::string_view text) {
    return ParseWith<std::vector<Nav::NavBody>>(text, ReadBodies);
}

Result<std::vector<NavSource>> ReadNavSources(const NavInputs& inputs) {
    auto settingsText = ReadText(inputs.settings, kMaxGridTextBytes);
    if (!settingsText) return Base::Err(std::move(settingsText).error());
    auto bodiesText = ReadText(inputs.bodies, kMaxGridTextBytes);
    if (!bodiesText) return Base::Err(std::move(bodiesText).error());
    const auto settings = ParseNavSettings(*settingsText);
    if (!settings) return Base::Err(settings.error());
    const auto bodies = ParseNavBodies(*bodiesText);
    if (!bodies) return Base::Err(bodies.error());
    std::vector<Nav::NavBody> chosen;
    for (const std::string& name : settings->bodies) {
        const auto body = std::find_if(bodies->begin(), bodies->end(), [&](const Nav::NavBody& candidate) { return candidate.name == name; });
        if (body == bodies->end()) {
            return Base::Err(Error::Make(ErrorCode::InvalidNavSettings, "the body table has no '" + name + "'", At("bodies", chosen.size())));
        }
        chosen.push_back(*body);
    }

    std::vector<VM::VoxelChunkDocument> chunks;
    const auto map = ReadMapFiles(inputs.mapDirectory, [&chunks](const VM::VoxelRegionDocument& region) {
        chunks.insert(chunks.end(), region.chunks.begin(), region.chunks.end());
    });
    if (!map) return Base::Err(map.error());
    NavSource source;
    source.solids = settings->solids;
    // The boxes a game collides with, by the Module's own arithmetic.
    constexpr auto kUnitsOfChunk = static_cast<std::int32_t>(VM::kChunkUnits);
    for (const VM::VoxelChunkDocument& chunk : chunks) {
        const Math::Vec3i corner{chunk.at.x * kUnitsOfChunk, chunk.at.y * kUnitsOfChunk, chunk.at.z * kUnitsOfChunk};
        for (const VM::VoxelBox& box : chunk.colliders) {
            source.solids.push_back(Math::ToAabbd({VM::MapUnitsToWorld(corner + box.minimum, map->index),
                                                   VM::MapUnitsToWorld(corner + box.maximum, map->index)}));
        }
    }
    source.voxel = settings->voxel;
    source.tiling.tiles.clear();
    for (const VM::VoxelMapRegion& region : map->index.regions) source.tiling.tiles.push_back({region.at.x, region.at.z});
    const double cell = map->index.cellSize;
    source.tiling.originX = map->index.origin.x * cell;
    source.tiling.originZ = map->index.origin.z * cell;
    source.tiling.side = static_cast<double>(VM::kRegionChunks * VM::kChunkCells) * cell;
    source.mapSha256 = map->index.textSha256;
    source.settingsSha256 =
        Base::Sha256(AsBytes(Base::Sha256(AsBytes(*settingsText)) + "\n" + Base::Sha256(AsBytes(*bodiesText)) + "\n"));
    std::vector<NavSource> sources;
    for (Nav::NavBody& body : chosen) {
        sources.push_back(source);
        sources.back().body = std::move(body);
    }
    return sources;
}

} // namespace voxel_map_editor
