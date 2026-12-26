#include "NavTexts.hpp"

#include "engine/json/Writer.hpp"
#include "engine/navigation/NavMesh.hpp"

#include <regex>
#include <utility>
#include <vector>

namespace voxel_map_editor::NavParts {

namespace {

namespace Json = GYO::Engine::Json;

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

} // namespace

std::string TileFile(const Nav::NavTileDocument& tile) {
    return std::string(kNavTileDirectory) + "/t_" + std::to_string(tile.at.x) + "_" + std::to_string(tile.at.z) + "_" + tile.textSha256.substr(0, 16) + ".json";
}

bool IsTileFile(const std::string& name) {
    static const std::regex kTileFile(std::string(kNavTileDirectory) + "/t_-?[0-9]+_-?[0-9]+_[0-9a-f]{16}\\.json");
    return std::regex_match(name, kTileFile);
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
    writer.Key("seams");
    writer.BeginArray();
    for (const Nav::NavSeam& seam : tile.seams) {
        writer.BeginObject();
        writer.Key("tile");
        writer.BeginArray();
        writer.Int(seam.tile.x);
        writer.Int(seam.tile.z);
        writer.EndArray();
        writer.Key("pieces");
        writer.BeginArray();
        for (const Nav::NavSeamPiece& piece : seam.pieces) {
            writer.BeginArray();
            writer.Uint(piece.polygon);
            writer.Uint(piece.across);
            for (const Math::Vec2i& end : {piece.from, piece.to}) {
                writer.Int(end.x);
                writer.Int(end.y);
            }
            writer.EndArray();
        }
        writer.EndArray();
        writer.EndObject();
    }
    writer.EndArray();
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

Result<ReadNav> ReadBack(const std::string_view index, const std::span<const std::string_view> tiles) {
    auto mesh = Nav::ParseNavMesh(index);
    if (!mesh) return Base::Err(Refused("the navigation index", mesh.error()));
    ReadNav read{std::move(*mesh), {}};
    for (const std::string_view text : tiles) {
        auto tile = Nav::ParseNavTile(text);
        if (!tile) return Base::Err(Refused("a navigation tile", tile.error()));
        read.tiles.push_back(std::move(*tile));
    }
    std::vector<const Nav::NavTileDocument*> documents;
    for (const Nav::NavTileDocument& tile : read.tiles) documents.push_back(&tile);
    if (auto built = Nav::NavMesh::Build(read.index, documents); !built) return Base::Err(Refused("the navigation data", built.error()));
    return read;
}

Result<std::string> ReadText(const std::string& path, const std::size_t limit) {
    auto bytes = ReadFile(path, limit);
    if (!bytes) return Base::Err(std::move(bytes).error());
    return std::string(AsText(*bytes));
}

} // namespace voxel_map_editor::NavParts
