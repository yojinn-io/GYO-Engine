#include "object_fps_pvp/sim/Arena.hpp"

#include "data/AmbienceFields.hpp"
#include "data/FieldTable.hpp"
#include "data/JsonFields.hpp"
#include "sim/Records.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>

namespace object_fps_pvp::sim {

namespace Json = GYO::Engine::Json;
namespace Math = GYO::Engine::Math;

namespace {

float Finite(const Json::Value& value, const std::string_view what) {
    const auto number = static_cast<float>(data::Number(value, what));
    if (!std::isfinite(number)) throw std::runtime_error(std::string{what} + " is not finite");
    return number;
}

void ReadLimit(const Json::ObjectView& json, const std::string_view key, std::uint32_t& limit) {
    if (!data::HasMember(json, key)) return;
    limit = data::Unsigned32(data::Member(json, key), "nav." + std::string{key});
    if (limit == 0) throw std::runtime_error("nav." + std::string{key} + " is not 1 or more");
}

ArenaNav Nav(const Json::Value& value) {
    const auto json = data::AsObject(value, "nav");
    data::OnlyMembers(json, {"surfaces", "search_polygons", "step_polygons"}, "nav");
    ArenaNav nav;
    const auto surfaces = data::Member(json, "surfaces").AsArray();
    if (!surfaces || surfaces.value().Size() == 0) throw std::runtime_error("nav.surfaces is not a list of one or more");
    for (const auto item : surfaces.value()) {
        std::string surface = data::String(item, "a surface of nav.surfaces");
        if (surface.empty()) throw std::runtime_error("a surface of nav.surfaces is empty");
        if (std::ranges::find(nav.surfaces, surface) != nav.surfaces.end()) {
            throw std::runtime_error("nav.surfaces names '" + surface + "' twice");
        }
        nav.surfaces.push_back(std::move(surface));
    }
    ReadLimit(json, "search_polygons", nav.searchPolygons);
    ReadLimit(json, "step_polygons", nav.stepPolygons);
    return nav;
}

void CheckSpawn(const SpawnPoint& spawn, const ArenaContent& arena) {
    if ((arena.floor && spawn.position.y < *arena.floor) || !(spawn.position.y > arena.killHeight) || !SpawnInBounds(arena, spawn, 0.0F)) {
        throw std::runtime_error("a spawn is below the floor, not above the kill height or outside the arena");
    }
}

// What the level editor is told of; ParseArena reads the others.
const data::FieldTable<ArenaContent, data::NoTables>& ArenaTable() {
    static const auto spawn = data::FieldTable<SpawnPoint, data::NoTables>()
                                  .Position("position", &SpawnPoint::position, {"位置", "Position"})
                                  .Help({"足の位置。壁や物に重ならない所に置きます", "Where the feet are, clear of walls and things"})
                                  .Angle("yaw", &SpawnPoint::yaw, {"向き", "Direction"}, {.initial = 0.0})
                                  .Help({"出たときに向いている方向", "Which way one looks at first"})
                                  .Others(&data::AnyOther);
    static const auto table = data::FieldTable<ArenaContent, data::NoTables>()
                                  .Id("id", &ArenaContent::id, {"ID", "Id"}, kMaxContentIdBytes)
                                  .Number("width", &ArenaContent::width, {"幅（X）", "Width (X)"}, {.range = {.above = 0}, .unit = "m"})
                                  .Help({"歩ける範囲の、X 方向の広さ。出現位置もこの中に置きます", "How far one can walk along X. Spawn points are inside it too"})
                                  .Number("depth", &ArenaContent::depth, {"奥行き（Z）", "Depth (Z)"}, {.range = {.above = 0}, .unit = "m"})
                                  .Help({"歩ける範囲の、Z 方向の広さ。出現位置もこの中に置きます", "How far one can walk along Z. Spawn points are inside it too"})
                                  .Number("kill_height", &ArenaContent::killHeight, {"落ちると死ぬ高さ", "Height at which one dies"}, {.unit = "m"})
                                  .Help({"ここまで落ちると倒れます。どの出現位置よりも低くします", "Falling this low kills. It is below every spawn point"})
                                  .Group("ambience", &ArenaContent::ambience, {"環境音", "Ambience"}, data::AmbienceTable())
                                  .Help({"このマップにいる間、ずっと流れます。空なら環境音なし", "Plays all the while on this map. Empty: no ambience"})
                                  .List("spawns", &ArenaContent::spawns, {"出現位置", "Spawn points"}, data::GroupElement<SpawnPoint>({"出現位置", "Spawn point"}, spawn),
                                        {.min = kMinimumSpawns, .max = kMaximumSpawns, .refusal = "does not have 2 to 64 places"})
                                  .Help({"プレイヤーは、このどれかに出ます", "Players appear at one of these"})
                                  .Others(&data::AnyOther);
    return table;
}

} // namespace

data::ContentList ArenaFiles() { return {"maps", {"マップの設定", "Map settings"}, data::ListedFiles{"maps/arenas.json", "arenas"}}; }

data::RecordNote ArenaRecord() { return {.files = ArenaFiles(), .id = "id", .fields = ArenaTable().Notes()}; }

std::optional<ArenaContent> ParseArena(const std::string_view text, data::Refusal& refusal) {
    return data::ReadOrRefuse(refusal, [&] {
        const auto document = data::ParseDocument(text);
        const auto json = data::AsObject(document.Root(), "the arena");
        const auto read = [&](const std::string& name, const auto& reader) { data::RefusingAt(name, [&] { reader(data::Member(json, name)); }); };
        const auto readIfThere = [&](const std::string& name, const auto& reader) {
            if (data::HasMember(json, name)) read(name, reader);
        };
        read("version", [](const Json::Value& value) {
            if (data::Integer(value, "version") != 5) throw std::runtime_error("unsupported arena version");
        });
        ArenaContent arena = ArenaTable().Read(json, {}, "the arena");
        read("map", [&](const Json::Value& value) {
            arena.map = data::String(value, "map");
            if (arena.map.empty()) throw std::runtime_error("map is empty");
        });
        readIfThere("scene", [&](const Json::Value& value) { arena.scene = data::ContentPath(value, "scene"); });
        readIfThere("sky", [&](const Json::Value& value) {
            arena.sky = data::String(value, "sky");
            if (arena.sky->empty()) throw std::runtime_error("sky is empty");
        });
        readIfThere("nav", [&](const Json::Value& value) { arena.nav = Nav(value); });
        readIfThere("floor", [&](const Json::Value& value) { arena.floor = Finite(value, "floor"); });
        data::RefusingAt("kill_height", [&] {
            if (arena.floor && !(arena.killHeight < *arena.floor)) throw std::runtime_error("the kill height is not below the floor");
        });
        for (std::size_t i = 0; i < arena.spawns.size(); ++i) {
            data::RefusingAt("spawns[" + std::to_string(i) + "]", [&] { CheckSpawn(arena.spawns[i], arena); });
        }
        return arena;
    });
}

std::optional<ArenaContent> ParseArena(const std::string_view text, std::string& error) {
    data::Refusal refusal;
    auto arena = ParseArena(text, refusal);
    error = std::move(refusal.detail);
    return arena;
}

bool SpawnInBounds(const ArenaContent& arena, const SpawnPoint& spawn, const float radius) noexcept {
    const Math::Vec3& p = spawn.position;
    return p.x >= radius && p.x <= arena.width - radius && p.z >= radius && p.z <= arena.depth - radius;
}

std::optional<std::vector<std::string>> ParseArenaList(const std::string_view text, std::string& error) {
    error.clear();
    try {
        return data::ParseFileList(text, "arenas", "arena", "an arena file");
    } catch (const std::exception& exception) {
        error = exception.what();
        return std::nullopt;
    }
}

} // namespace object_fps_pvp::sim
