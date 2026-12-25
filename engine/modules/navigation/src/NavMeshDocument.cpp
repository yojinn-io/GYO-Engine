#include "engine/navigation/NavMeshDocument.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <initializer_list>
#include <optional>
#include <set>
#include <span>
#include <utility>

#include "engine/base/Sha256.hpp"
#include "engine/json/Document.hpp"

namespace GYO::Engine::Navigation {

namespace {

// The first broken rule: its message (starting with the rule's name) and the path of the offending value.
struct Problem final {
    std::string message;
    std::string path;
};
using Check = std::optional<Problem>;

Check Broken(std::string message, std::string path) { return Problem{std::move(message), std::move(path)}; }

std::string Index(const std::string& path, const std::size_t i) { return path + "[" + std::to_string(i) + "]"; }
std::string Field(const std::string& path, const std::string_view key) {
    return path.empty() ? std::string(key) : path + "." + std::string(key);
}

// --- The JSON layer: kinds, exact fields and ranges. --------------------------------------------------------------

// The object at path with exactly these keys (repeated keys are refused by Json::Parse).
Check ExactObject(const Json::Value& value, const std::initializer_list<std::string_view> keys, const std::string& path,
                  const std::string_view rule, std::optional<Json::ObjectView>& out) {
    const auto object = value.AsObject();
    if (!object) return Broken(std::string(rule) + ": not an object", path);
    for (const std::string_view key : keys) {
        if (!object->Find(key)) return Broken(std::string(rule) + ": the field " + std::string(key) + " is missing", path);
    }
    if (object->Size() != keys.size()) return Broken(std::string(rule) + ": a field the contract does not have", path);
    out = *object;
    return std::nullopt;
}

Json::Value Get(const Json::ObjectView& object, const std::string_view key) { return *object.Find(key); }

Check Integer(const Json::Value& value, const std::string& path, const std::string_view rule, const std::int64_t minimum,
              const std::int64_t maximum, std::int64_t& out) {
    const auto number = value.AsInt64();
    if (!number || *number < minimum || *number > maximum) {
        return Broken(std::string(rule) + ": not an integer from " + std::to_string(minimum) + " to " + std::to_string(maximum), path);
    }
    out = *number;
    return std::nullopt;
}

template <std::size_t N>
Check Coordinates(const Json::Value& value, const std::string& path, const std::string_view rule, std::array<std::int32_t, N>& out) {
    const auto array = value.AsArray();
    if (!array || array->Size() != N) return Broken(std::string(rule) + ": not " + std::to_string(N) + " integers", path);
    std::size_t i = 0;
    for (const Json::Value item : *array) {
        std::int64_t number = 0;
        if (Check broken = Integer(item, Index(path, i), rule, -kNavCoordinateLimit, kNavCoordinateLimit, number)) return broken;
        out[i++] = static_cast<std::int32_t>(number);
    }
    return std::nullopt;
}

Check Array(const Json::Value& value, const std::string& path, const std::string_view rule, std::optional<Json::ArrayView>& out) {
    const auto array = value.AsArray();
    if (!array) return Broken(std::string(rule) + ": not an array", path);
    out = *array;
    return std::nullopt;
}

// A number whose float is finite and within minimum and maximum.
Check Number(const Json::Value& value, const std::string& path, const std::string_view rule, const float minimum,
             const float maximum, float& out) {
    const auto number = value.AsDouble();
    const float read = number ? static_cast<float>(*number) : 0.0F;
    if (!number || !std::isfinite(read) || read < minimum || read > maximum) {
        return Broken(std::string(rule) + ": not a number in the range the contract gives", path);
    }
    out = read;
    return std::nullopt;
}

bool IsLowerHex64(const std::string_view text) {
    return text.size() == 64 && std::all_of(text.begin(), text.end(), [](const char c) {
               return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f');
           });
}

Check Hash(const Json::Value& value, const std::string& path, const std::string_view rule, std::string& out) {
    const auto text = value.AsString();
    if (!text || !IsLowerHex64(*text)) return Broken(std::string(rule) + ": not 64 lowercase hexadecimal digits", path);
    out = std::string(*text);
    return std::nullopt;
}

// 1 to 64 characters that accepts.
template <class Accepts>
Check Word(const Json::Value& value, const std::string& path, const std::string_view rule, Accepts&& accepts, std::string& out) {
    const auto text = value.AsString();
    if (!text || text->empty() || text->size() > 64 || !std::all_of(text->begin(), text->end(), accepts)) {
        return Broken(std::string(rule) + ": not 1 to 64 of the characters the contract allows", path);
    }
    out = std::string(*text);
    return std::nullopt;
}

bool IsPrintable(const char c) { return c >= 0x20 && c <= 0x7E; }

Check SchemaAndVersion(const Json::ObjectView& root, const std::string_view schema, const std::string_view rule) {
    const auto found = Get(root, "schema").AsString();
    if (!found || *found != schema) return Broken(std::string(rule) + ": schema is not " + std::string(schema), "schema");
    const auto version = Get(root, "version").AsInt64();
    if (!version) return Broken(std::string(rule) + ": version is not an integer", "version");
    if (*version != kNavMeshVersion) {
        return Broken(std::string(rule) + ": version " + std::to_string(*version) + " where this reads " +
                          std::to_string(kNavMeshVersion) + "; bake it again",
                      "version");
    }
    return std::nullopt;
}

// --- The index. ----------------------------------------------------------------------------------------------------

Check ReadBody(const Json::Value& value, NavBody& out) {
    constexpr float kLargest = 1024.0F;
    std::optional<Json::ObjectView> object;
    if (Check broken = ExactObject(value, {"name", "radius", "height", "max_step"}, "body", "N4", object)) return broken;
    const auto isNameCharacter = [](const char c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_'; };
    if (Check broken = Word(Get(*object, "name"), "body.name", "N4", isNameCharacter, out.name)) return broken;
    if (Check broken = Number(Get(*object, "radius"), "body.radius", "N4", 0.0F, kLargest, out.radius)) return broken;
    if (Check broken = Number(Get(*object, "height"), "body.height", "N4", 0.0F, kLargest, out.height)) return broken;
    if (Check broken = Number(Get(*object, "max_step"), "body.max_step", "N4", 0.0F, kLargest, out.maxStep)) return broken;
    if (!(out.radius > 0.0F)) return Broken("N4: a radius of 0", "body.radius");
    if (!(out.height > out.maxStep)) return Broken("N4: a height not above max_step", "body.height");
    return std::nullopt;
}

// A relative path of the characters a tool writes, without a segment that leaves the directory.
bool ValidTileFile(const std::string_view file) {
    if (file.empty() || file.size() > 128) return false;
    if (!std::all_of(file.begin(), file.end(), [](const char c) {
            return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '.' || c == '-' || c == '/';
        })) {
        return false;
    }
    std::size_t start = 0;
    while (start <= file.size()) {
        const std::size_t end = std::min(file.find('/', start), file.size());
        // An empty segment covers a leading '/', one ending in '.' covers "." and "..".
        if (end == start || file[end - 1] == '.') return false;
        start = end + 1;
    }
    return true;
}

Check ReadTiles(const Json::Value& value, std::vector<NavTileEntry>& out) {
    std::optional<Json::ArrayView> entries;
    if (Check broken = Array(value, "tiles", "N6", entries)) return broken;
    if (entries->Size() != 1) return Broken("N6: this version has exactly one tile", "tiles");
    const std::string path = Index("tiles", 0);
    std::optional<Json::ObjectView> object;
    if (Check broken = ExactObject(*entries->begin(), {"at", "file", "sha256", "method"}, path, "N6", object)) return broken;
    NavTileEntry entry;
    std::array<std::int32_t, 2> at{};
    if (Check broken = Coordinates(Get(*object, "at"), Field(path, "at"), "N6", at)) return broken;
    entry.at = {at[0], at[1]};
    const auto file = Get(*object, "file").AsString();
    if (!file || !ValidTileFile(*file)) return Broken("N6: a file name the contract does not allow", Field(path, "file"));
    entry.file = std::string(*file);
    if (Check broken = Hash(Get(*object, "sha256"), Field(path, "sha256"), "N6", entry.sha256)) return broken;
    if (Check broken = Word(Get(*object, "method"), Field(path, "method"), "N6", IsPrintable, entry.method)) return broken;
    out.push_back(std::move(entry));
    return std::nullopt;
}

Check ReadMesh(const std::string_view text, NavMeshDocument& mesh) {
    if (text.size() > kMaxNavMeshTextBytes) return Broken("N7: the text is larger than 1 MiB", "");
    auto parsed = Json::Parse(text);
    if (!parsed) return Broken("N1: " + parsed.error().message, "");
    // The version first: another version's fields differ, and its message is the one that helps.
    const auto any = parsed->Root().AsObject();
    if (!any || !any->Find("schema") || !any->Find("version")) return Broken("N1: not an object with schema and version", "");
    if (Check broken = SchemaAndVersion(*any, kNavMeshSchema, "N2")) return broken;
    std::optional<Json::ObjectView> root;
    if (Check broken = ExactObject(parsed->Root(),
                                   {"schema", "version", "map_sha256", "settings_sha256", "build_version", "body", "unit", "tiles"},
                                   "", "N1", root)) {
        return broken;
    }
    if (Check broken = Hash(Get(*root, "map_sha256"), "map_sha256", "N3", mesh.mapSha256)) return broken;
    if (Check broken = Hash(Get(*root, "settings_sha256"), "settings_sha256", "N3", mesh.settingsSha256)) return broken;
    if (Check broken = Word(Get(*root, "build_version"), "build_version", "N3", IsPrintable, mesh.buildVersion)) return broken;
    if (Check broken = ReadBody(Get(*root, "body"), mesh.body)) return broken;
    std::optional<Json::ObjectView> unit;
    if (Check broken = ExactObject(Get(*root, "unit"), {"horizontal", "vertical"}, "unit", "N5", unit)) return broken;
    constexpr float kSmallestUnit = 1.0F / 1024.0F;
    constexpr float kLargestUnit = 1024.0F;
    if (Check broken = Number(Get(*unit, "horizontal"), "unit.horizontal", "N5", kSmallestUnit, kLargestUnit, mesh.horizontalUnit)) {
        return broken;
    }
    if (Check broken = Number(Get(*unit, "vertical"), "unit.vertical", "N5", kSmallestUnit, kLargestUnit, mesh.verticalUnit)) {
        return broken;
    }
    return ReadTiles(Get(*root, "tiles"), mesh.tiles);
}

// --- A tile. -------------------------------------------------------------------------------------------------------

// Twice the signed area of (a, b, c) in (x, z), exact: coordinates are within +-2^20.
std::int64_t Turn(const Math::Vec3i a, const Math::Vec3i b, const Math::Vec3i c) {
    const std::int64_t bx = b.x - a.x, bz = b.z - a.z, cx = c.x - a.x, cz = c.z - a.z;
    return bx * cz - bz * cx;
}

// T5: every vertex on or to the left of every side, and not all on one line. Checking each side against every vertex
// also refuses a star, whose turns are all left.
bool IsConvex(const std::vector<Math::Vec3i>& vertices, const NavPolygon& polygon) {
    bool area = false;
    for (std::size_t i = 0; i < polygon.size(); ++i) {
        const Math::Vec3i a = vertices[polygon[i]];
        const Math::Vec3i b = vertices[polygon[(i + 1) % polygon.size()]];
        for (const std::uint32_t other : polygon) {
            const std::int64_t turn = Turn(a, b, vertices[other]);
            if (turn < 0) return false;
            area = area || turn > 0;
        }
    }
    return area;
}

// T4 and T5, which polygons and floors share.
Check ReadShapes(const Json::Value& value, const std::string& name, const std::vector<Math::Vec3i>& vertices, std::vector<NavPolygon>& out) {
    std::optional<Json::ArrayView> shapes;
    if (Check broken = Array(value, name, "T4", shapes)) return broken;
    if (shapes->Size() == 0) return Broken("T4: none", name);
    for (const Json::Value item : *shapes) {
        const std::string path = Index(name, out.size());
        std::optional<Json::ArrayView> indices;
        if (Check broken = Array(item, path, "T4", indices)) return broken;
        if (indices->Size() < 3 || indices->Size() > kMaxNavPolygonVertices) return Broken("T4: not 3 to 16 vertices", path);
        NavPolygon polygon;
        for (const Json::Value index : *indices) {
            std::int64_t vertex = 0;
            const auto last = static_cast<std::int64_t>(vertices.size()) - 1;
            if (Check broken = Integer(index, Index(path, polygon.size()), "T4", 0, last, vertex)) return broken;
            const auto read = static_cast<std::uint32_t>(vertex);
            if (std::find(polygon.begin(), polygon.end(), read) != polygon.end()) {
                return Broken("T4: a vertex twice", Index(path, polygon.size()));
            }
            polygon.push_back(read);
        }
        if (!IsConvex(vertices, polygon)) return Broken("T5: not convex with a positive area", path);
        out.push_back(std::move(polygon));
    }
    return std::nullopt;
}

Check SidesOnce(const std::vector<NavPolygon>& polygons) {
    std::set<std::pair<std::uint32_t, std::uint32_t>> edges;
    for (std::size_t p = 0; p < polygons.size(); ++p) {
        const NavPolygon& polygon = polygons[p];
        for (std::size_t i = 0; i < polygon.size(); ++i) {
            if (!edges.emplace(polygon[i], polygon[(i + 1) % polygon.size()]).second) {
                return Broken("T6: a side another polygon already has in this direction", Index(Index("polygons", p), i));
            }
        }
    }
    return std::nullopt;
}

Check ReadPolygonFloors(const Json::Value& value, NavTileDocument& tile) {
    const std::string name = "polygon_floors";
    std::optional<Json::ArrayView> lists;
    if (Check broken = Array(value, name, "T7", lists)) return broken;
    if (lists->Size() != tile.polygons.size()) return Broken("T7: not one list for each polygon", name);
    for (const Json::Value item : *lists) {
        const std::string path = Index(name, tile.polygonFloors.size());
        std::optional<Json::ArrayView> indices;
        if (Check broken = Array(item, path, "T7", indices)) return broken;
        if (indices->Size() == 0) return Broken("T7: a polygon without a floor", path);
        std::vector<std::uint32_t> floors;
        std::int64_t next = 0;
        for (const Json::Value index : *indices) {
            std::int64_t floor = 0;
            const auto last = static_cast<std::int64_t>(tile.floors.size()) - 1;
            // From the one after the last read: ascending, so each once.
            if (Check broken = Integer(index, Index(path, floors.size()), "T7", next, last, floor)) return broken;
            floors.push_back(static_cast<std::uint32_t>(floor));
            next = floor + 1;
        }
        tile.polygonFloors.push_back(std::move(floors));
    }
    return std::nullopt;
}

Check ReadTile(const std::string_view text, NavTileDocument& tile) {
    if (text.size() > kMaxNavTileTextBytes) return Broken("N7: the text is larger than 16 MiB", "");
    auto parsed = Json::Parse(text);
    if (!parsed) return Broken("T1: " + parsed.error().message, "");
    std::optional<Json::ObjectView> root;
    // The version first, as in ReadMesh.
    const auto any = parsed->Root().AsObject();
    if (!any || !any->Find("schema") || !any->Find("version")) return Broken("T1: not an object with schema and version", "");
    if (Check broken = SchemaAndVersion(*any, kNavTileSchema, "T2")) return broken;
    if (Check broken = ExactObject(parsed->Root(), {"schema", "version", "at", "vertices", "polygons", "floors", "polygon_floors"}, "",
                                   "T1", root)) {
        return broken;
    }
    std::array<std::int32_t, 2> at{};
    if (Check broken = Coordinates(Get(*root, "at"), "at", "T3", at)) return broken;
    tile.at = {at[0], at[1]};
    std::optional<Json::ArrayView> vertices;
    if (Check broken = Array(Get(*root, "vertices"), "vertices", "T3", vertices)) return broken;
    for (const Json::Value item : *vertices) {
        std::array<std::int32_t, 3> vertex{};
        if (Check broken = Coordinates(item, Index("vertices", tile.vertices.size()), "T3", vertex)) return broken;
        tile.vertices.push_back({vertex[0], vertex[1], vertex[2]});
    }
    if (Check broken = ReadShapes(Get(*root, "polygons"), "polygons", tile.vertices, tile.polygons)) return broken;
    if (Check broken = SidesOnce(tile.polygons)) return broken;
    if (Check broken = ReadShapes(Get(*root, "floors"), "floors", tile.vertices, tile.floors)) return broken;
    return ReadPolygonFloors(Get(*root, "polygon_floors"), tile);
}

} // namespace

NavigationResult<NavMeshDocument> ParseNavMesh(const std::string_view text) {
    NavMeshDocument mesh;
    if (Check broken = ReadMesh(text, mesh)) {
        return Base::Err(NavigationError::Make(NavigationErrorCode::InvalidNavMesh, std::move(broken->message), std::move(broken->path)));
    }
    return mesh;
}

NavigationResult<NavTileDocument> ParseNavTile(const std::string_view text) {
    NavTileDocument tile;
    if (Check broken = ReadTile(text, tile)) {
        return Base::Err(NavigationError::Make(NavigationErrorCode::InvalidNavTile, std::move(broken->message), std::move(broken->path)));
    }
    tile.textSha256 = Base::Sha256(std::as_bytes(std::span(text)));
    return tile;
}

} // namespace GYO::Engine::Navigation
