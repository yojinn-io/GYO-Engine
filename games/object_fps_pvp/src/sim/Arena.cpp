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

Math::Vec3 Position(const Json::Value& value) {
    const auto array = value.AsArray();
    if (!array || array.value().Size() != 3) throw std::runtime_error("a position is three numbers");
    float v[3]{};
    std::size_t i = 0;
    for (const auto item : array.value()) {
        v[i] = static_cast<float>(data::Number(item, "a position component"));
        if (!std::isfinite(v[i])) throw std::runtime_error("a position component is not finite");
        ++i;
    }
    return {v[0], v[1], v[2]};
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

SpawnPoint Spawn(const Json::Value& value, const ArenaContent& arena) {
    const auto spawn = data::AsObject(value, "a spawn");
    const SpawnPoint point{Position(data::Member(spawn, "position")), static_cast<float>(data::Number(data::Member(spawn, "yaw"), "yaw"))};
    if (!std::isfinite(point.yaw)) throw std::runtime_error("a spawn's yaw is not finite");
    if ((arena.floor && point.position.y < *arena.floor) || !(point.position.y > arena.killHeight) || !SpawnInBounds(arena, point, 0.0F)) {
        throw std::runtime_error("a spawn is below the floor, not above the kill height or outside the arena");
    }
    return point;
}

// What the level editor is told of; ParseArena reads the others.
const data::FieldTable<ArenaContent, data::NoTables>& ArenaTable() {
    static const auto table = data::FieldTable<ArenaContent, data::NoTables>()
                                  .Id("id", &ArenaContent::id, {"ID", "Id"}, kMaxContentIdBytes)
                                  .Group("ambience", &ArenaContent::ambience, {"環境音", "Ambience"}, data::AmbienceTable<data::NoTables>())
                                  .Help({"このマップにいる間、ずっと流れます。空なら環境音なし", "Plays all the while on this map. Empty: no ambience"})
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
        read("width", [&](const Json::Value& value) { arena.width = data::Positive(value, "width"); });
        read("depth", [&](const Json::Value& value) { arena.depth = data::Positive(value, "depth"); });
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
        read("kill_height", [&](const Json::Value& value) {
            arena.killHeight = Finite(value, "kill_height");
            if (arena.floor && !(arena.killHeight < *arena.floor)) throw std::runtime_error("the kill height is not below the floor");
        });
        read("spawns", [&](const Json::Value& value) {
            const auto spawns = value.AsArray();
            if (!spawns) throw std::runtime_error("spawns is not an array");
            for (const auto item : spawns.value()) {
                data::RefusingAt("spawns[" + std::to_string(arena.spawns.size()) + "]", [&] { arena.spawns.push_back(Spawn(item, arena)); });
            }
            if (arena.spawns.size() < kMinimumSpawns || arena.spawns.size() > kMaximumSpawns) {
                throw std::runtime_error("an arena has 2 to 64 spawns");
            }
        });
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
