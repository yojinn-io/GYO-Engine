#include "voxel_map_editor/NavBake.hpp"

#include "JsonRules.hpp"
#include "NavFloors.hpp"
#include "SurfaceRefusal.hpp"
#include "voxel_map_editor/ChunkedMap.hpp"

#include "engine/base/Sha256.hpp"
#include "engine/navigation/NavMesh.hpp"
#include "engine/voxel_map/VoxelMap.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <optional>
#include <regex>
#include <utility>

namespace voxel_map_editor {
namespace {

namespace Base = GYO::Engine::Base;
namespace Math = GYO::Engine::Math;
namespace Nav = GYO::Engine::Navigation;
namespace Recast = GYO::Plugins::Recast;
namespace VM = GYO::Engine::VoxelMap;
using namespace JsonRules;

// ---- the author's files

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
    if (!bodies || bodies->Size() != 1) return Broken("the name of one body is expected (this version bakes one)", "bodies");
    for (const Json::Value item : *bodies) {
        const std::string path = At("bodies", out.bodies.size());
        if (Check broken = Name(item, path, out.bodies.emplace_back())) return broken;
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

// ---- metres into cells

// How far from a whole number still is that one, so that 0.3 / 0.1 is 3: a millionth of a cell, and what a float is off
// by where that is more, since a map's boxes and the body are floats. The body is rounded to be no smaller and to take no
// higher a step.
double Slack(const double cells) { return std::max(1.0e-6, std::abs(cells) * 0x1p-22); }
double Down(const double cells) { return std::floor(cells + Slack(cells)); }
double Up(const double cells) { return std::ceil(cells - Slack(cells)); }

struct CellSolids final {
    std::vector<Recast::CellBox> boxes;
    Recast::CellBox volume;
};

std::string PointText(const Math::Vec3d& point) {
    std::array<char, 96> text{};
    std::snprintf(text.data(), text.size(), "(%.7g, %.7g, %.7g)", point.x, point.y, point.z);
    return text.data();
}

std::string TileName(const Nav::NavTileKey at) { return "tile (" + std::to_string(at.x) + ", " + std::to_string(at.z) + ")"; }

// " from (x, y, z) to (x, y, z)" in metres.
std::string RangeText(const Recast::CellBox& cells, const NavVoxel& voxel) {
    const auto metres = [&voxel](const Math::Vec3i at) { return PointText({at.x * voxel.size, at.y * voxel.height, at.z * voxel.size}); };
    return " from " + metres(cells.minimum) + " to " + metres(cells.maximum);
}

Error BakeRefused(std::string message, std::string detail = {}) {
    return Error::Make(ErrorCode::BuildRefused, std::move(message), std::move(detail));
}

// The solids in whole cells. One between cells is refused, not rounded: rounded out, its top would be a floor the body
// does not stand on, higher than the real one or over a cell the solid covers in part, and what is measured from there
// (a step, a wall beside it) would be wrong by up to a cell.
Result<CellSolids> ToCells(const std::span<const Math::Aabbd> solids, const NavVoxel& voxel) {
    CellSolids out;
    bool inRange = true;
    bool whole = true;
    const auto cells = [&](const double metres, const double unit) {
        const double at = std::round(metres / unit);
        if (!(std::abs(at) <= Nav::kNavCoordinateLimit)) {
            inRange = false;
            return 0;
        }
        whole = whole && std::abs(metres / unit - at) <= Slack(at);
        return static_cast<std::int32_t>(at);
    };
    const auto corner = [&](const Math::Vec3d& at) {
        return Math::Vec3i{cells(at.x, voxel.size), cells(at.y, voxel.height), cells(at.z, voxel.size)};
    };
    for (const Math::Aabbd& solid : solids) {
        const Recast::CellBox box{corner(solid.minimum), corner(solid.maximum)};
        const std::string where = PointText(solid.minimum) + " to " + PointText(solid.maximum);
        if (!inRange) return Base::Err(BakeRefused("a solid is more than 2^20 cells from the origin", where));
        if (!whole) {
            return Base::Err(BakeRefused("a solid is not on whole voxels: move its sides onto them, or choose a voxel size and "
                                         "height that divide them",
                                         where));
        }
        if (out.boxes.empty()) out.volume = box;
        out.volume.minimum = {std::min(out.volume.minimum.x, box.minimum.x), std::min(out.volume.minimum.y, box.minimum.y),
                              std::min(out.volume.minimum.z, box.minimum.z)};
        out.volume.maximum = {std::max(out.volume.maximum.x, box.maximum.x), std::max(out.volume.maximum.y, box.maximum.y),
                              std::max(out.volume.maximum.z, box.maximum.z)};
        out.boxes.push_back(box);
    }
    return out;
}

// ---- the check behind the bake's promise

// Whether a body can stand anywhere in a cell and, lifted by one step, touch no solid. Keeping Recast's radius is not
// enough: it counts in steps between cells, so it stays too near to an outer corner, and where two steps meet
// diagonally it does not see the higher one at all (every cell is within a step of the one beside it).
class Clearance final {
public:
    // The volume must be one the Plugin takes: a column is kept for each of its cells.
    Clearance(const CellSolids& solids, const Nav::NavBody& body, const NavVoxel& voxel, const Recast::WalkableBody& cells)
        : volume_(solids.volume), width_(volume_.maximum.x - volume_.minimum.x), depth_(volume_.maximum.z - volume_.minimum.z),
          lift_(cells.maxStep), height_(cells.height),
          columns_(static_cast<std::size_t>(width_) * static_cast<std::size_t>(depth_)) {
        for (const Recast::CellBox& box : solids.boxes) {
            for (std::int32_t z = box.minimum.z; z < box.maximum.z; ++z) {
                for (std::int32_t x = box.minimum.x; x < box.maximum.x; ++x) {
                    columns_[Column(x - volume_.minimum.x, z - volume_.minimum.z)].push_back({box.minimum.y, box.maximum.y});
                }
            }
        }
        // The columns some point of a cell is nearer to than the radius.
        const auto reach = static_cast<std::int32_t>(std::ceil(static_cast<double>(body.radius) / voxel.size)) + 1;
        const auto gap = [&voxel](const std::int32_t cellsAway) { return std::max(0, std::abs(cellsAway) - 1) * voxel.size; };
        for (std::int32_t z = -reach; z <= reach; ++z) {
            for (std::int32_t x = -reach; x <= reach; ++x) {
                const double nearest = std::sqrt(gap(x) * gap(x) + gap(z) * gap(z));
                if (nearest < body.radius - Slack(body.radius / voxel.size) * voxel.size) near_.push_back({x, z});
            }
        }
    }

    [[nodiscard]] bool Holds(const Math::Vec3i cell) const {
        const std::int32_t from = cell.y + lift_;
        const std::int32_t to = cell.y + height_;
        for (const Math::Vec2i offset : near_) {
            const std::int32_t x = cell.x - volume_.minimum.x + offset.x;
            const std::int32_t z = cell.z - volume_.minimum.z + offset.y;
            if (x < 0 || x >= width_ || z < 0 || z >= depth_) continue;
            for (const Span& solid : columns_[Column(x, z)]) {
                if (solid.low < to && solid.high > from) return false;
            }
        }
        return true;
    }

private:
    struct Span final {
        std::int32_t low = 0;
        std::int32_t high = 0;
    };
    [[nodiscard]] std::size_t Column(const std::int32_t x, const std::int32_t z) const {
        return static_cast<std::size_t>(z) * static_cast<std::size_t>(width_) + static_cast<std::size_t>(x);
    }

    Recast::CellBox volume_;
    std::int32_t width_;
    std::int32_t depth_;
    std::int32_t lift_;
    std::int32_t height_;
    std::vector<std::vector<Span>> columns_;
    std::vector<Math::Vec2i> near_;
};

// ---- the texts

// One value a line down to a vertex or a polygon, so a change shows as the lines it touches.
constexpr Json::Layout kNavLayout{.indent = 1, .lines = 2};

// Lists of whole numbers, one a line.
template <class T>
void WriteLists(Json::Writer& writer, const std::string_view key, const std::vector<std::vector<T>>& lists) {
    writer.Key(key);
    writer.BeginArray();
    for (const std::vector<T>& list : lists) {
        writer.BeginArray();
        for (const T value : list) writer.Uint(value);
        writer.EndArray();
    }
    writer.EndArray();
}

std::string TileText(const Nav::NavTileDocument& tile) {
    std::string text;
    Json::Writer writer(text, kNavLayout);
    writer.BeginObject();
    writer.Key("schema");
    writer.String(Nav::kNavTileSchema);
    writer.Key("version");
    writer.Int(Nav::kNavMeshVersion);
    writer.Key("at");
    writer.BeginArray();
    writer.Int(tile.at.x);
    writer.Int(tile.at.z);
    writer.EndArray();
    writer.Key("vertices");
    writer.BeginArray();
    for (const Math::Vec3i& vertex : tile.vertices) {
        writer.BeginArray();
        writer.Int(vertex.x);
        writer.Int(vertex.y);
        writer.Int(vertex.z);
        writer.EndArray();
    }
    writer.EndArray();
    WriteLists(writer, "polygons", tile.polygons);
    WriteLists(writer, "floors", tile.floors);
    WriteLists(writer, "polygon_floors", tile.polygonFloors);
    writer.EndObject();
    // Integers and names only: always written.
    (void)writer.Finish();
    return text + "\n";
}

std::string IndexText(const Nav::NavMeshDocument& mesh) {
    std::string text;
    Json::Writer writer(text, kNavLayout);
    writer.BeginObject();
    writer.Key("schema");
    writer.String(Nav::kNavMeshSchema);
    writer.Key("version");
    writer.Int(Nav::kNavMeshVersion);
    writer.Key("map_sha256");
    writer.String(mesh.mapSha256);
    writer.Key("settings_sha256");
    writer.String(mesh.settingsSha256);
    writer.Key("build_version");
    writer.String(mesh.buildVersion);
    writer.Key("body");
    writer.BeginObject();
    writer.Key("name");
    writer.String(mesh.body.name);
    writer.Key("radius");
    writer.Double(mesh.body.radius);
    writer.Key("height");
    writer.Double(mesh.body.height);
    writer.Key("max_step");
    writer.Double(mesh.body.maxStep);
    writer.EndObject();
    writer.Key("unit");
    writer.BeginObject();
    writer.Key("horizontal");
    writer.Double(mesh.horizontalUnit);
    writer.Key("vertical");
    writer.Double(mesh.verticalUnit);
    writer.EndObject();
    writer.Key("tiles");
    writer.BeginArray();
    for (const Nav::NavTileEntry& tile : mesh.tiles) {
        writer.BeginObject();
        writer.Key("at");
        writer.BeginArray();
        writer.Int(tile.at.x);
        writer.Int(tile.at.z);
        writer.EndArray();
        writer.Key("file");
        writer.String(tile.file);
        writer.Key("sha256");
        writer.String(tile.sha256);
        writer.Key("method");
        writer.String(tile.method);
        writer.EndObject();
    }
    writer.EndArray();
    writer.EndObject();
    (void)writer.Finish();
    return text + "\n";
}

template <class E>
Error Refused(const std::string_view what, const E& cause) {
    return Error::Make(ErrorCode::BuildRefused, std::string(what) + ": " + cause.message, Base::CauseDetail(cause));
}

struct ReadNav final {
    Nav::NavMeshDocument index;
    Nav::NavTileDocument tile;
};

// The two texts as a game reads them.
Result<ReadNav> ReadBack(const std::string_view index, const std::string_view tile) {
    auto mesh = Nav::ParseNavMesh(index);
    if (!mesh) return Base::Err(Refused("the navigation index", mesh.error()));
    auto document = Nav::ParseNavTile(tile);
    if (!document) return Base::Err(Refused("a navigation tile", document.error()));
    const Nav::NavTileDocument* const tiles[] = {&*document};
    if (auto built = Nav::NavMesh::Build(*mesh, tiles); !built) return Base::Err(Refused("the navigation data", built.error()));
    return ReadNav{std::move(*mesh), std::move(*document)};
}

Result<std::string> ReadText(const std::string& path, const std::size_t limit) {
    auto bytes = ReadFile(path, limit);
    if (!bytes) return Base::Err(std::move(bytes).error());
    return std::string(AsText(*bytes));
}

// The tiles an index lists under a name BakeNav gives, also an index of an older format this version no longer reads.
std::vector<std::string> ListedTiles(const std::string_view indexText) {
    static const std::regex kTileFile(std::string(kNavTileDirectory) + "/t_-?[0-9]+_-?[0-9]+_[0-9a-f]{16}\\.json");
    std::vector<std::string> files;
    const auto document = Json::Parse(indexText);
    if (!document) return files;
    const auto root = document->Root().AsObject();
    if (!root) return files;
    const auto tiles = Get(*root, "tiles").AsArray();
    if (!tiles) return files;
    for (const Json::Value tile : *tiles) {
        const auto entry = tile.AsObject();
        if (!entry) continue;
        const auto file = Get(*entry, "file").AsString();
        if (file && std::regex_match(std::string(*file), kTileFile)) files.emplace_back(*file);
    }
    return files;
}

} // namespace

Error SurfaceRefusal(const Recast::RecastError& cause, const NavSource& source) {
    if (!cause.where) return Refused("Recast", cause);
    return BakeRefused("Recast could not cut the floor" + RangeText(*cause.where, source.voxel) +
                           " into polygons: move a solid there by a voxel, or choose another voxel size",
                       TileName(source.tile) + "; " + cause.message);
}

std::string FallbackNote(const Recast::RecastError& cause, const NavSource& source) {
    return TileName(source.tile) + " was cut the second way (" + std::string(kNavFallbackMethod) + "), so paths over it may be longer: the usual one (" +
           std::string(kNavUsualMethod) + ") failed" + (cause.where ? RangeText(*cause.where, source.voxel) : std::string()) + ", " +
           cause.message + ". To avoid it, " + (cause.where ? "move a solid there by a voxel, or " : "") + "choose another voxel size";
}

Result<NavSettings> ParseNavSettings(const std::string_view text) { return ParseWith<NavSettings>(text, ReadSettings); }

Result<std::vector<Nav::NavBody>> ParseNavBodies(const std::string_view text) {
    return ParseWith<std::vector<Nav::NavBody>>(text, ReadBodies);
}

Result<BakedNav> BakeNav(const NavSource& source) {
    const auto cells = ToCells(source.solids, source.voxel);
    if (!cells) return Base::Err(cells.error());
    const CellSolids& solids = *cells;
    if (solids.boxes.empty()) return Base::Err(BakeRefused("there is nothing solid to stand on"));
    const Math::Vec3i size = solids.volume.maximum - solids.volume.minimum;
    if (size.x > Recast::kMaxSurfaceSide || size.z > Recast::kMaxSurfaceSide || size.y > Recast::kMaxSurfaceHeight) {
        return Base::Err(BakeRefused("the solids span more cells than a tile holds (4096 sideways, 8190 up): larger voxels are needed"));
    }
    const auto across = [](const double metres, const double unit) { return static_cast<std::int32_t>(Up(metres / unit)); };
    const Recast::WalkableBody body{across(source.body.radius, source.voxel.size), across(source.body.height, source.voxel.height),
                                    static_cast<std::int32_t>(Down(source.body.maxStep / source.voxel.height))};
    const Clearance clearance(solids, source.body, source.voxel, body);
    auto surface = Recast::BuildWalkableSurface(
        {solids.volume, solids.boxes, body, [&clearance](const Math::Vec3i cell) { return clearance.Holds(cell); }});
    if (!surface) return Base::Err(SurfaceRefusal(surface.error(), source));
    if (surface->polygons.empty()) return Base::Err(BakeRefused("the body '" + source.body.name + "' can stand nowhere"));
    auto tile = TileOf(source.tile, *surface);
    if (!tile) return Base::Err(std::move(tile).error());

    BakedNav baked;
    baked.vertices = tile->vertices.size();
    baked.polygons = tile->polygons.size();
    baked.floors = tile->floors.size();
    if (surface->watershedRefused) baked.notes.push_back(FallbackNote(*surface->watershedRefused, source));
    baked.tile = TileText(*tile);
    const std::string sha256 = Base::Sha256(AsBytes(baked.tile));
    tile->textSha256 = sha256;
    baked.tileFile = std::string(kNavTileDirectory) + "/t_" + std::to_string(source.tile.x) + "_" + std::to_string(source.tile.z) +
                     "_" + sha256.substr(0, 16) + ".json";
    const Nav::NavMeshDocument mesh{source.mapSha256,
                                    source.settingsSha256,
                                    std::string(kNavBuildVersion),
                                    source.body,
                                    static_cast<float>(source.voxel.size),
                                    static_cast<float>(source.voxel.height),
                                    {{source.tile, baked.tileFile, sha256, std::string(surface->watershedRefused ? kNavFallbackMethod : kNavUsualMethod)}}};
    baked.index = IndexText(mesh);
    const auto read = ReadBack(baked.index, baked.tile);
    if (!read) return Base::Err(read.error());
    if (read->index != mesh || read->tile != *tile) {
        return Base::Err(BakeRefused("the navigation data reads back different"));
    }
    return baked;
}

Result<NavSource> ReadNavSource(const NavInputs& inputs) {
    auto settingsText = ReadText(inputs.settings, kMaxGridTextBytes);
    if (!settingsText) return Base::Err(std::move(settingsText).error());
    auto bodiesText = ReadText(inputs.bodies, kMaxGridTextBytes);
    if (!bodiesText) return Base::Err(std::move(bodiesText).error());
    const auto settings = ParseNavSettings(*settingsText);
    if (!settings) return Base::Err(settings.error());
    const auto bodies = ParseNavBodies(*bodiesText);
    if (!bodies) return Base::Err(bodies.error());
    const std::string& name = settings->bodies.front();
    const auto body = std::find_if(bodies->begin(), bodies->end(), [&](const Nav::NavBody& candidate) { return candidate.name == name; });
    if (body == bodies->end()) {
        return Base::Err(Error::Make(ErrorCode::InvalidNavSettings, "the body table has no '" + name + "'", "bodies[0]"));
    }

    std::vector<VM::VoxelChunkDocument> chunks;
    const auto map = ReadMapFiles(inputs.mapDirectory, [&chunks](const VM::VoxelRegionDocument& region) {
        chunks.insert(chunks.end(), region.chunks.begin(), region.chunks.end());
    });
    if (!map) return Base::Err(map.error());
    if (map->index.regions.size() != 1) {
        return Base::Err(Error::Make(ErrorCode::BuildRefused, "the map has " + std::to_string(map->index.regions.size()) +
                                                                  " regions; this version bakes a map of one"));
    }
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
    source.body = *body;
    source.tile = {map->index.regions.front().at.x, map->index.regions.front().at.z};
    source.mapSha256 = map->indexSha256;
    source.settingsSha256 =
        Base::Sha256(AsBytes(Base::Sha256(AsBytes(*settingsText)) + "\n" + Base::Sha256(AsBytes(*bodiesText)) + "\n"));
    return source;
}

std::string NavBodyDirectory(const std::string_view navDirectory, const std::string_view body) {
    return std::string(navDirectory) + "/" + std::string(body);
}

Result<std::vector<std::string>> SaveNav(const std::string& directory, const BakedNav& baked) {
    const std::string index = directory + "/" + std::string(kNavIndexFile);
    std::vector<std::string> previous;
    if (const auto text = ReadText(index, Nav::kMaxNavMeshTextBytes); text) previous = ListedTiles(*text);
    std::erase(previous, baked.tileFile);
    if (auto written = WriteFileReplacing(directory + "/" + baked.tileFile, baked.tile); !written) return Base::Err(std::move(written).error());
    if (auto written = WriteFileReplacing(index, baked.index); !written) return Base::Err(std::move(written).error());
    for (const std::string& tile : previous) {
        if (auto removed = RemoveFileIfPresent(directory + "/" + tile); !removed) return Base::Err(std::move(removed).error());
    }
    return previous;
}

Result<NavState> CheckNav(const std::string& directory, const NavSource& source) {
    const auto index = ReadText(directory + "/" + std::string(kNavIndexFile), Nav::kMaxNavMeshTextBytes);
    if (!index) return Base::Err(index.error());
    const auto mesh = Nav::ParseNavMesh(*index);
    if (!mesh) return Base::Err(Refused("the navigation index", mesh.error()));
    NavState state;
    if (mesh->mapSha256 != source.mapSha256) state.stale.push_back("the map changed");
    if (mesh->settingsSha256 != source.settingsSha256 || mesh->body != source.body) {
        state.stale.push_back("the settings or the body table changed");
    }
    if (mesh->buildVersion != kNavBuildVersion) {
        state.stale.push_back("it was baked by '" + mesh->buildVersion + "', this is '" + std::string(kNavBuildVersion) + "'");
    }
    const auto tile = ReadText(directory + "/" + mesh->tiles.front().file, Nav::kMaxNavTileTextBytes);
    if (!tile) return Base::Err(tile.error());
    if (const auto read = ReadBack(*index, *tile); !read) return Base::Err(read.error());
    for (const Nav::NavTileEntry& entry : mesh->tiles) {
        if (entry.method == kNavUsualMethod) continue;
        state.notes.push_back(TileName(entry.at) + " was cut the second way (" + entry.method +
                              "), so paths over it may be longer; bake-nav says why and what to do");
    }
    return state;
}

} // namespace voxel_map_editor
