#include "editor/level/TerrainImport.hpp"

#include "editor/foundation/Files.hpp"
#include "editor/foundation/JsonRead.hpp"
#include "editor/foundation/Values.hpp"
#include "editor/level/NewMap.hpp"
#include "editor/level/Spawns.hpp"
#include "editor/level/Terrain.hpp"

#include "BakeTerrain.hpp"

#include "engine/asset/Catalog.hpp"
#include "engine/base/Assert.hpp"
#include "engine/json/Writer.hpp"

#include "voxel_map_editor/GoxImport.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <optional>
#include <set>
#include <utility>

namespace editor::level {
namespace {

namespace Asset = GYO::Engine::Asset;
namespace Base = GYO::Engine::Base;
namespace Grids = voxel_map_editor;
namespace Json = GYO::Engine::Json;

constexpr std::string_view kImportSchema = "gyo.editor_terrain_import";

// Beside the grid. The last to be written: with it the map is one whose ground stays where it is.
std::string FolderOf(const Project& project, const std::string_view map) { return WithId(project.description.newMap->terrain.source, map); }
std::string GoxOf(const Project& project, const std::string_view map) { return FolderOf(project, map) + "/terrain.gox"; }
std::string ChoiceOf(const Project& project, const std::string_view map) { return FolderOf(project, map) + "/import.json"; }

std::string TextOf(const double number) {
    std::string text;
    Json::Writer writer(text);
    writer.Double(number);
    GYO_ASSERT(writer.Finish().has_value());
    return text;
}

struct Choice final {
    std::string name;
    bool isUsed = false;
};

// None when there is none or it cannot be read.
std::optional<std::vector<Choice>> ReadChoice(const Project& project, const std::string_view map) {
    const std::string path = ChoiceOf(project, map);
    const auto text = ReadTextIfPresent(project.PathOf(path));
    if (!text || !*text) return std::nullopt;
    const auto document = detail::ReadFormat(**text, kImportSchema, path);
    if (!document) return std::nullopt;
    const auto layers = detail::RequireArray(*document->Root().AsObject(), "layers", path);
    if (!layers) return std::nullopt;
    std::vector<Choice> choice;
    for (const Json::Value one : *layers) {
        const auto layer = one.AsObject();
        if (!layer) return std::nullopt;
        choice.push_back({detail::StringOr(*layer, "name")});
        if (!detail::Optional(*layer, "used", path, choice.back().isUsed)) return std::nullopt;
    }
    return choice;
}

Result<std::string> WriteChoice(const std::vector<Grids::GoxContent::Layer>& layers, const std::vector<std::size_t>& used) {
    std::string text;
    Json::Writer writer(text);
    writer.BeginObject();
    writer.Key("schema");
    writer.String(kImportSchema);
    writer.Key("version");
    writer.Int(1);
    writer.Key("layers");
    writer.BeginArray();
    for (std::size_t at = 0; at < layers.size(); ++at) {
        writer.BeginObject();
        writer.Key("name");
        writer.String(layers[at].name);
        writer.Key("used");
        writer.Bool(std::ranges::find(used, at) != used.end());
        writer.EndObject();
    }
    writer.EndArray();
    writer.EndObject();
    // A layer can be called by what is no text.
    if (auto finished = writer.Finish(); !finished) return Base::Err(detail::Invalid("the layers cannot be written", Base::CauseDetail(finished.error())));
    const auto document = Json::Parse(text);
    if (!document) return Base::Err(detail::Invalid("the layers cannot be written", Base::CauseDetail(document.error())));
    return detail::FileText(document->Root());
}

// Of the cells that are filled, in cells of the grid.
struct Extent final {
    Grids::Vec3i least{std::numeric_limits<std::int32_t>::max(), std::numeric_limits<std::int32_t>::max(), std::numeric_limits<std::int32_t>::max()};
    Grids::Vec3i most{std::numeric_limits<std::int32_t>::min(), std::numeric_limits<std::int32_t>::min(), std::numeric_limits<std::int32_t>::min()};
    std::int32_t lowestTop = std::numeric_limits<std::int32_t>::max(); // of what one can stand on
};

Extent ExtentOf(const Grids::GridDocument& grid) {
    Extent extent;
    for (const auto& [key, cells] : grid.chunks) {
        for (std::int32_t y = 0; y < Grids::kChunkSize; ++y) {
            for (std::int32_t z = 0; z < Grids::kChunkSize; ++z) {
                for (std::int32_t x = 0; x < Grids::kChunkSize; ++x) {
                    if (cells[Grids::CellIndex(x, y, z)].block == 0) continue;
                    const Grids::Vec3i at{key[0] * Grids::kChunkSize + x, key[1] * Grids::kChunkSize + y, key[2] * Grids::kChunkSize + z};
                    for (std::size_t axis = 0; axis < at.size(); ++axis) {
                        extent.least[axis] = std::min(extent.least[axis], at[axis]);
                        extent.most[axis] = std::max(extent.most[axis], at[axis]);
                    }
                    if (at[1] + 1 < extent.lowestTop && grid.At({at[0], at[1] + 1, at[2]}).block == 0) extent.lowestTop = at[1] + 1;
                }
            }
        }
    }
    return extent;
}

class Importer final {
public:
    Importer(const Project& project, const Workspace& workspace, const TerrainRequest& asked)
        : project_(project), workspace_(workspace), how_(project.description.newMap->terrain), asked_(asked) {}

    Result<MapPlan> Plan(const PendingSave::Ask& ask) {
        const auto entry = std::ranges::find(project_.maps, asked_.map, &MapEntry::id);
        if (entry == project_.maps.end() || !HasOwnTerrain(project_, asked_.map)) return No({"terrain.not_from_here", {{"map", asked_.map}}});
        std::vector<std::string> own{entry->file};
        if (entry->scene) own.push_back(*entry->scene);
        if (const auto drafts = DraftsOf(workspace_, own); !drafts.empty()) return MapPlan{{}, {SaveFirst(drafts)}};
        if (asked_.layers.empty()) return No({"terrain.no_layer", {}});

        const std::string source = SourceOf(how_, asked_.map);
        for (const std::string& path : {source, GoxOf(project_, asked_.map), ChoiceOf(project_, asked_.map), IndexPath()}) {
            if (auto seen = See(path); !seen) return Base::Err(std::move(seen).error());
        }
        const auto map = ReadText(project_.PathOf(entry->file));
        if (!map) return Base::Err(map.error());
        change_.there.insert_or_assign(entry->file, VersionOf(*map));

        auto bytes = ReadText(asked_.file);
        if (!bytes) return No({"terrain.not_read", {}}, Base::Describe(bytes.error()));
        const auto content = Grids::ReadGoxContent(Grids::AsBytes(*bytes));
        if (!content) return No({"terrain.not_read", {}}, Base::Describe(content.error()));
        if (asked_.version && *asked_.version != VersionOf(*bytes)) return No({"terrain.other_file", {}});
        std::size_t blocks = 0;
        for (const std::size_t at : asked_.layers) {
            if (at < content->layers.size() && content->layers[at].hasBlocks) blocks += content->layers[at].voxels;
        }
        if (blocks == 0) return No({"terrain.no_layer", {}});
        Grids::GoxImportOptions options;
        options.layers = asked_.layers;
        options.cellSize = static_cast<float>(how_.cell);
        auto made = Grids::ImportGox(Grids::AsBytes(*bytes), options);
        if (!made) {
            const auto colours = Grids::CountGoxColours(Grids::AsBytes(*bytes), options);
            if (!colours || *colours <= Grids::kMaxBlocks) return No({"terrain.not_read", {}}, Base::Describe(made.error()));
            return No({"terrain.colours", {{"count", std::to_string(*colours)}, {"most", std::to_string(Grids::kMaxBlocks)}}});
        }
        Grids::GridDocument& grid = made->grid;
        const Extent extent = ExtentOf(grid);
        const bool isFirst = !change_.there.at(ChoiceOf(project_, asked_.map));
        if (isFirst) {
            grid.origin = {-extent.least[0], 0, -extent.least[2]};
        } else {
            const auto text = ReadText(project_.PathOf(source));
            if (!text) return Base::Err(text.error());
            const auto before = Grids::ParseGrid(*text);
            if (!before) return Base::Err(detail::Invalid("not a grid", Base::CauseDetail(before.error(), source)));
            grid.origin = before->origin;
        }

        // Along x and z, in metres.
        std::array<double, 2> size{};
        std::array<double, 2> whole{};
        for (std::size_t side = 0; side < size.size(); ++side) {
            const std::size_t axis = side * 2;
            const double from = (std::int64_t{extent.least[axis]} + grid.origin[axis]) * how_.cell;
            size[side] = (std::int64_t{extent.most[axis]} + 1 + grid.origin[axis]) * how_.cell;
            whole[side] = std::max(size[side], 0.0) - std::min(from, 0.0);
            isOutside_ |= from < 0;
        }
        if (std::ranges::max(whole) > kMostSize) {
            return No({"terrain.too_large", {{"width", TextOf(whole[0])}, {"depth", TextOf(whole[1])}, {"most", std::to_string(kMostSize)}}});
        }
        auto terrain = BakeTerrain(how_, asked_.map, grid);
        if (!terrain) return Base::Err(std::move(terrain).error());

        // As they are in the text that was read, which may be a newer one than the project's.
        auto changed = Changed(*map, entry->file, isFirst, size, SolidOf(MapShape{terrain->shape.index, std::move(terrain->shape.chunks), FloorOf(*entry)}));
        if (!changed) return Base::Err(std::move(changed).error());
        if (!*changed) return No({"terrain.no_ground", {}});
        if ((std::int64_t{extent.lowestTop} + grid.origin[1]) * how_.cell <= killHeight_) change_.notes.push_back({"terrain.too_low", {{"height", TextOf(killHeight_)}}});
        if (isOutside_) change_.notes.push_back({"terrain.outside", {}});

        auto choice = WriteChoice(content->layers, asked_.layers);
        if (!choice) return Base::Err(std::move(choice).error());
        change_.lists.push_back({entry->file, std::move(**changed)});
        if (auto parts = Replace(*terrain); !parts) return Base::Err(std::move(parts).error());
        change_.last.push_back({GoxOf(project_, asked_.map), std::move(*bytes)});
        change_.last.push_back(std::move(terrain->source));
        change_.last.push_back({ChoiceOf(project_, asked_.map), std::move(*choice)});
        change_.done = {"terrain.done", {{"map", asked_.map}}};

        // Of the ground the game says nothing; it was read back already.
        MapChange about;
        about.lists.push_back(change_.lists.front());
        auto wrong = WrongWith(about, ask);
        if (!wrong) return Base::Err(std::move(wrong).error());
        if (!wrong->empty()) return MapPlan{{}, std::move(*wrong), true};
        return MapPlan{std::move(change_), {}};
    }

private:
    static MapPlan No(Phrase why, std::string detail = {}) { return {{}, {{.message = std::move(why), .detail = std::move(detail)}}}; }

    [[nodiscard]] std::string IndexPath() const { return WithId(how_.folder, asked_.map) + "/map.json"; }
    static std::optional<float> FloorOf(const MapEntry& map) { return map.floor ? std::optional(static_cast<float>(*map.floor)) : std::nullopt; }

    Result<void> See(const std::string& path) {
        auto version = VersionOfFile(project_.PathOf(path));
        if (!version) return Base::Err(std::move(version).error());
        change_.there.insert_or_assign(path, *version);
        return {};
    }

    // The map's own file with its size, where one starts and no surfaces to walk on. None when nobody can stand anywhere.
    Result<std::optional<std::string>> Changed(std::string text, const std::string& path, const bool isFirst, const std::array<double, 2>& size, const Solid& walls) {
        const auto document = Json::Parse(text);
        const auto map = document ? document->Root().AsObject() : Json::JsonResult<Json::ObjectView>(Base::Err(document.error()));
        if (!map) return Base::Err(detail::Invalid("not a JSON object", Base::CauseDetail(map.error(), path)));
        std::optional<Error> failed;
        const auto put = [&](const std::string& member, const std::optional<std::string>& value) {
            if (failed) return;
            auto with = detail::WithMember(text, member, value ? std::optional<std::string_view>(*value) : std::nullopt);
            if (with) text = std::move(*with);
            else failed = std::move(with).error();
        };

        Grounds grounds{.walls = walls, .player = project_.player.value_or(PlayerSize{})};
        const std::array<std::pair<const char*, float*>, 2> sides{{{"width", &grounds.width}, {"depth", &grounds.depth}}};
        for (std::size_t side = 0; side < sides.size(); ++side) {
            const auto& [member, into] = sides[side];
            std::optional<double> before;
            if (auto read = detail::Optional(*map, member, path, before); !read) return Base::Err(std::move(read).error());
            const double now = isFirst || !before ? size[side] : std::max(size[side], *before);
            if (now != before) put(member, TextOf(now));
            *into = static_cast<float>(now);
        }
        std::optional<double> kill;
        if (auto read = detail::Optional(*map, "kill_height", path, kill); !read) return Base::Err(std::move(read).error());
        if (kill) {
            killHeight_ = *kill;
            grounds.killHeight = static_cast<float>(*kill);
        }

        const auto list = detail::RequireArray(*map, "spawns", path);
        if (!list) return Base::Err(list.error());
        std::vector<Three> before;
        for (const Json::Value one : *list) {
            const auto spawn = one.AsObject();
            const auto at = spawn ? spawn->Find("position") : std::nullopt;
            const auto place = at ? detail::ThreeNumbers(*at) : std::nullopt;
            if (!place || !std::ranges::all_of(*place, IsInReach)) return Base::Err(detail::Invalid("not a place to start at", detail::Join(path, detail::JoinPlace("spawns", before.size()))));
            before.push_back(*place);
        }
        const auto now = OnGround(grounds, before);
        if (!now) return std::optional<std::string>();
        std::size_t moved = 0;
        for (std::size_t at = 0; at < before.size(); ++at) {
            if ((*now)[at] == before[at]) continue;
            ++moved;
            put(detail::JoinPlace("spawns", at) + ".position", TextOfPlace((*now)[at]));
        }
        if (moved > 0) change_.notes.push_back({"terrain.spawns_moved", {{"count", std::to_string(moved)}}});
        if (map->Find("nav")) {
            put("nav", std::nullopt);
            change_.notes.push_back({"terrain.no_surfaces", {}});
        }
        if (failed) return Base::Err(std::move(*failed));
        const auto written = Json::Parse(text);
        if (!written) return Base::Err(detail::Invalid("not JSON", Base::CauseDetail(written.error(), path)));
        return std::optional(detail::FileText(written->Root()));
    }

    // The baked map in the place of the one before. What is there without being of it goes, whatever left it: the parts of
    // the one before or of one that was stopped, and the surfaces to walk on.
    Result<void> Replace(Terrain& terrain) {
        std::set<std::string, std::less<>> now;
        for (const SavePlan::Write& write : terrain.baked) now.insert(write.path);
        const std::string folder = WithId(how_.folder, asked_.map);
        change_.lists.push_back(std::move(terrain.baked.back())); // the index
        terrain.baked.pop_back();
        for (SavePlan::Write& part : terrain.baked) {
            const auto there = VersionOfFile(project_.PathOf(part.path));
            if (!there) return Base::Err(there.error());
            if (*there != VersionOf(*part.text)) change_.files.push_back(std::move(part)); // most stay as they are
        }
        change_.registrations = std::move(terrain.registrations);
        const auto catalogs = Asset::ReadContent(project_.content);
        if (!catalogs) return Base::Err(detail::Invalid("the asset catalog cannot be read", Base::Describe(catalogs.error())));
        for (const Asset::Catalog& catalog : catalogs->catalogs) {
            for (const Asset::CatalogEntry& entry : catalog.assets) {
                if (entry.path.starts_with(folder + "/") && !now.contains(entry.path)) change_.outdated.push_back(entry.id.Text());
            }
        }
        for (const std::string& file : FilesUnder(project_.PathOf(folder))) {
            const std::string path = folder + "/" + file;
            if (!now.contains(path)) change_.last.push_back({path, {}});
        }
        return {};
    }

    const Project& project_;
    const Workspace& workspace_;
    const NewMap::Terrain& how_;
    const TerrainRequest& asked_;
    double killHeight_ = -std::numeric_limits<double>::infinity();
    bool isOutside_ = false;
    MapChange change_;
};

} // namespace

bool HasOwnTerrain(const Project& project, const std::string_view map) {
    if (!project.description.newMap || map.empty()) return false;
    const auto source = VersionOfFile(project.PathOf(SourceOf(project.description.newMap->terrain, map)));
    return source && *source;
}

std::string ImportedFile(const Project& project, const std::string_view map) { return project.PathOf(GoxOf(project, map)); }

bool IsImported(const Project& project, const std::string_view map) {
    const auto choice = VersionOfFile(project.PathOf(ChoiceOf(project, map)));
    return !choice || *choice;
}

std::vector<std::size_t> TerrainLayers::Used() const {
    std::vector<std::size_t> used;
    for (std::size_t at = 0; at < all.size(); ++at) {
        if (all[at].isUsed) used.push_back(at);
    }
    return used;
}

Result<TerrainLayers> ReadLayers(const Project& project, const std::string_view map, const std::string& file) {
    const auto bytes = ReadText(file);
    if (!bytes) return Base::Err(bytes.error());
    auto content = Grids::ReadGoxContent(Grids::AsBytes(*bytes));
    if (!content) return Base::Err(Error::Make(ErrorCode::InvalidFormat, "not a file of Goxel's that can be read", Base::CauseDetail(content.error(), file)));
    const auto choice = ReadChoice(project, map);
    TerrainLayers layers;
    layers.unread = std::move(content->unread);
    layers.version = VersionOf(*bytes);
    layers.isOther = IsImported(project, map) && !(choice && std::ranges::equal(*choice, content->layers, {}, &Choice::name, &Grids::GoxContent::Layer::name));
    for (std::size_t at = 0; at < content->layers.size(); ++at) {
        Grids::GoxContent::Layer& one = content->layers[at];
        const bool isUsed = one.hasBlocks && (choice && !layers.isOther ? (*choice)[at].isUsed : one.isVisible);
        layers.all.push_back({std::move(one.name), one.voxels, one.isVisible, one.hasBlocks, isUsed, std::move(one.unread)});
    }
    return layers;
}

Result<MapPlan> PlanTerrain(const Project& project, const Workspace& workspace, const TerrainRequest& asked, const PendingSave::Ask& ask) {
    return Importer(project, workspace, asked).Plan(ask);
}

} // namespace editor::level
