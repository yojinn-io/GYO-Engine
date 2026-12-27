#include "voxel_map_editor/Operations.hpp"

#include "voxel_map_editor/ChunkedMap.hpp"
#include "voxel_map_editor/GoxImport.hpp"
#include "voxel_map_editor/NavBake.hpp"
#include "voxel_map_editor/Synthetic.hpp"
#include "voxel_map_editor/Tools.hpp"

#include "engine/base/Assert.hpp"
#include "engine/base/Error.hpp"
#include "engine/base/Sha256.hpp"
#include "engine/json/Document.hpp"
#include "engine/json/Writer.hpp"
#include "engine/shell/ObjectText.hpp"

#include <array>
#include <chrono>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace voxel_map_editor {
namespace {

namespace Base = GYO::Engine::Base;
namespace Json = GYO::Engine::Json;
namespace Shell = GYO::Engine::Shell;
using Shell::Effect;
using Shell::ValueShape;
using Reply = Result<Shell::Reply>;

// ---- parameters

using Shell::Optional;
using Shell::Positional;
using Shell::Required;

ValueShape CellShape() {
    return ValueShape::ArrayOf(
        ValueShape::Integer(std::numeric_limits<std::int32_t>::min(), std::numeric_limits<std::int32_t>::max()), 3, 3);
}

// A Choice parameter's words and what each means: the shape and the reading come from the same list.
template <class T>
struct Named final {
    std::string_view name;
    T value;
};

constexpr std::array<Named<EditMode>, 3> kModes{{{"add", EditMode::Add}, {"sub", EditMode::Sub}, {"paint", EditMode::Paint}}};
constexpr std::array<Named<BrushShape>, 3> kBrushShapes{
    {{"cube", BrushShape::Cube}, {"sphere", BrushShape::Sphere}, {"cylinder", BrushShape::Cylinder}}};

template <class T, std::size_t N>
ValueShape ChoiceOf(const std::array<Named<T>, N>& names) {
    std::vector<std::string> choices;
    for (const Named<T>& named : names) choices.emplace_back(named.name);
    return ValueShape::Choice(std::move(choices));
}

// The value of a word the call checked against ChoiceOf(names).
template <class T, std::size_t N>
T ChosenOf(const std::array<Named<T>, N>& names, const std::string_view word) {
    for (const Named<T>& named : names)
        if (named.name == word) return named.value;
    GYO_ASSERT(false);
    return names.front().value;
}

// The colour of the cubes import-boxes makes.
constexpr std::array<std::uint8_t, 4> kImportedBoxColor{128, 128, 128, 255};

// The parameters every cell edit has: what it does and the block it sets.
std::vector<Shell::Parameter> WithEdit(std::vector<Shell::Parameter> parameters) {
    parameters.push_back(Required("mode", ChoiceOf(kModes), "add sets the block, sub empties, paint recolours filled cells"));
    parameters.push_back(Required("block", ValueShape::Integer(0, std::numeric_limits<std::uint16_t>::max()), "The block (1 and up; add and paint)"));
    parameters.push_back(Required("orientation", ValueShape::Integer(0, static_cast<std::int64_t>(kOrientationCount) - 1), "The block's orientation (add)"));
    return parameters;
}

Shell::Parameter BlockNumber() {
    return Required("block", ValueShape::Integer(1, std::numeric_limits<std::uint16_t>::max()),
                    "The block's number (1 and up)");
}

// The parameters of a block: what the block list holds.
std::vector<Shell::Parameter> BlockParameters(std::vector<Shell::Parameter> parameters) {
    parameters.push_back(Required("name", ValueShape::String(), "The block's name"));
    parameters.push_back(Required("shape", ValueShape::Integer(0, std::numeric_limits<std::uint32_t>::max()),
                                  "The index of the block's shape in the shape list"));
    parameters.push_back(Required("color", ValueShape::ArrayOf(ValueShape::Integer(0, 255), 4, 4),
                                  "The block's sRGB colour [r, g, b, a]"));
    return parameters;
}

std::vector<Shell::Parameter> GoxOptions(std::vector<Shell::Parameter> parameters) {
    parameters.push_back(Optional("exclude_layer", ValueShape::ArrayOf(ValueShape::String()),
                                  "Layer names to leave out ('*' any run, '?' one character)"));
    parameters.push_back(Optional("block", ValueShape::ArrayOf(ValueShape::String()),
                                  "<RRGGBB>=<shape>: the shape (cube, slab, stair) of a colour's block"));
    parameters.push_back(Optional("cell_size", ValueShape::Number(kMinCellSize, kMaxCellSize),
                                  "The cell's size in metres (0.5 by default)"));
    return parameters;
}

// ---- reading the arguments

Error InvalidOption(std::string message, std::string detail = {}) {
    return Error::Make(ErrorCode::InvalidOption, std::move(message), std::move(detail));
}

// A cell [x, y, z] the call checked: three Integers within int32.
Vec3i CellOf(const Json::ArrayView coordinates) {
    Vec3i cell{};
    std::size_t axis = 0;
    for (const Json::Value coordinate : coordinates) cell[axis++] = static_cast<std::int32_t>(Shell::IntegerOf(coordinate));
    return cell;
}

EditMode ModeArgument(const Shell::Arguments& arguments) { return ChosenOf(kModes, arguments.String("mode")); }

BrushShape ShapeArgument(const Shell::Arguments& arguments) {
    return ChosenOf(kBrushShapes, arguments.String("shape"));
}

Cell ValueArgument(const Shell::Arguments& arguments) {
    return {static_cast<std::uint16_t>(arguments.Integer("block")),
            static_cast<std::uint8_t>(arguments.Integer("orientation"))};
}

Result<GoxImportOptions> GoxOptionsArgument(const Shell::Arguments& arguments) {
    GoxImportOptions options;
    if (arguments.Has("exclude_layer")) {
        for (const Json::Value pattern : arguments.Array("exclude_layer")) {
            options.excludeLayers.emplace_back(*pattern.AsString());
        }
    }
    if (arguments.Has("block")) {
        for (const Json::Value item : arguments.Array("block")) {
            const std::string value(*item.AsString());
            const auto equals = value.find('=');
            const auto colour = ParseRgb(std::string_view(value).substr(0, equals));
            if (equals == std::string::npos || !colour) return Base::Err(InvalidOption("block takes <RRGGBB>=<shape>", value));
            if (!options.blockShapes.emplace(*colour, value.substr(equals + 1)).second) {
                return Base::Err(InvalidOption("block names a colour twice", value.substr(0, equals)));
            }
        }
    }
    if (arguments.Has("cell_size")) options.cellSize = static_cast<float>(arguments.Number("cell_size"));
    return options;
}

// ---- replies

template <class Write>
Reply Answer(std::string text, Write&& write) {
    auto data = Shell::ObjectText(std::forward<Write>(write));
    if (!data) {
        return Base::Err(Error::Make(ErrorCode::WriteFailed, "the reply's data could not be written",
                                     Base::Describe(data.error())));
    }
    return Shell::Reply{.text = std::move(text), .data = std::move(data).value()};
}

Reply TextOnly(std::string text) {
    return Answer(std::move(text), [](Json::Writer&) {});
}

double MillisecondsSince(const std::chrono::steady_clock::time_point start) {
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
}

std::size_t FilledCells(const GridDocument& grid) {
    std::size_t cells = 0;
    for (const auto& [at, chunk] : grid.chunks)
        for (const auto& cell : chunk) cells += cell.block != 0 ? 1 : 0;
    return cells;
}

} // namespace

// The handlers, named apart from the core's functions of the same name.
namespace handlers {
namespace {

// ---- the open document

Result<EditSession*> OpenSession(VoxelDocument& document) {
    if (EditSession* session = document.Session()) return session;
    return Base::Err(Error::Make(ErrorCode::NotOpen, "no grid is open"));
}

Reply Open(VoxelDocument& document, const Shell::Arguments& arguments) {
    const std::string grid(arguments.String("grid"));
    const std::string map(arguments.String("map_dir"));
    const bool fresh = arguments.Has("fresh") && arguments.Boolean("fresh");
    if (auto opened = document.Open(grid, map, fresh); !opened) return Base::Err(std::move(opened).error());
    return TextOnly(document.Files().grid.known && !fresh ? "opened " + grid : "new grid: " + grid);
}

Reply Inspect(VoxelDocument& document, const Shell::Arguments&) {
    const EditSession* session = document.Session();
    if (session == nullptr) {
        return Answer("nothing open", [](Json::Writer& writer) {
            writer.Key("open");
            writer.Bool(false);
        });
    }
    const GridDocument& grid = session->Document();
    const std::size_t cells = FilledCells(grid);
    std::string text = document.Files().grid.path + ": " + std::to_string(grid.shapes.size()) + " shapes, " +
                       std::to_string(grid.blocks.size()) + " blocks, " + std::to_string(grid.chunks.size()) +
                       " chunks, " + std::to_string(cells) + " cells" + (session->Modified() ? ", unsaved" : "");
    return Answer(std::move(text), [&](Json::Writer& writer) {
        writer.Key("open");
        writer.Bool(true);
        writer.Key("grid");
        writer.String(document.Files().grid.path);
        writer.Key("map_dir");
        writer.String(document.Files().mapDirectory);
        writer.Key("shapes");
        writer.Uint(grid.shapes.size());
        writer.Key("blocks");
        writer.Uint(grid.blocks.size());
        writer.Key("chunks");
        writer.Uint(grid.chunks.size());
        writer.Key("cells");
        writer.Uint(cells);
        writer.Key("modified");
        writer.Bool(session->Modified());
        writer.Key("can_undo");
        writer.Bool(session->CanUndo());
        writer.Key("can_redo");
        writer.Bool(session->CanRedo());
    });
}

// Applies cells as one step: on an error the document is as it was.
Reply ApplyAsOneStep(EditSession& session, const std::vector<std::vector<Vec3i>>& sets, const EditMode mode,
                     const Cell value) {
    session.BeginStroke();
    std::size_t count = 0;
    for (const auto& cells : sets) {
        if (auto applied = ApplyCells(session, cells, mode, value); !applied) {
            session.CancelStroke();
            return Base::Err(std::move(applied).error());
        }
        count += cells.size();
    }
    session.EndStroke();
    return Answer(std::to_string(count) + " cells", [&](Json::Writer& writer) {
        writer.Key("cells");
        writer.Uint(count);
    });
}

Reply SetCells(VoxelDocument& document, const Shell::Arguments& arguments) {
    auto session = OpenSession(document);
    if (!session) return Base::Err(std::move(session).error());
    std::vector<Vec3i> cells;
    for (const Json::Value cell : arguments.Array("cells")) cells.push_back(CellOf(*cell.AsArray()));
    return ApplyAsOneStep(**session, {cells}, ModeArgument(arguments), ValueArgument(arguments));
}

Reply FillShape(VoxelDocument& document, const Shell::Arguments& arguments) {
    auto session = OpenSession(document);
    if (!session) return Base::Err(std::move(session).error());
    auto cells = ShapeCells(CellOf(arguments.Array("from")), CellOf(arguments.Array("to")), ShapeArgument(arguments));
    if (cells.empty()) {
        return Base::Err(InvalidOption("the box has more cells than one edit may change",
                                       std::to_string(kMaxBoxCells) + " at most"));
    }
    return ApplyAsOneStep(**session, {std::move(cells)}, ModeArgument(arguments), ValueArgument(arguments));
}

Reply BrushStroke(VoxelDocument& document, const Shell::Arguments& arguments) {
    auto session = OpenSession(document);
    if (!session) return Base::Err(std::move(session).error());
    std::vector<Vec3i> points;
    for (const Json::Value point : arguments.Array("points")) points.push_back(CellOf(*point.AsArray()));
    const int size = static_cast<int>(arguments.Integer("size"));
    const BrushShape shape = ShapeArgument(arguments);
    // The first stamp, then each stamp from the one before (the window's drag).
    std::vector<std::vector<Vec3i>> sets;
    sets.push_back(StrokeCells(points.front(), points.front(), size, shape));
    for (std::size_t i = 1; i < points.size(); ++i) sets.push_back(StrokeCells(points[i - 1], points[i], size, shape));
    return ApplyAsOneStep(**session, sets, ModeArgument(arguments), ValueArgument(arguments));
}

Reply Step(VoxelDocument& document, const bool undo) {
    auto session = OpenSession(document);
    if (!session) return Base::Err(std::move(session).error());
    const bool done = undo ? (*session)->Undo() : (*session)->Redo();
    return Answer(std::string(done ? "" : "nothing to ") + (undo ? "undo" : "redo"), [&](Json::Writer& writer) {
        writer.Key("done");
        writer.Bool(done);
    });
}

Reply Undo(VoxelDocument& document, const Shell::Arguments&) { return Step(document, true); }

Reply Redo(VoxelDocument& document, const Shell::Arguments&) { return Step(document, false); }

Reply Save(VoxelDocument& document, const Shell::Arguments& arguments) {
    const bool overwrite = arguments.Has("overwrite") && arguments.Boolean("overwrite");
    if (auto saved = document.Save(overwrite ? SaveMode::Overwrite : SaveMode::Checked); !saved) {
        return Base::Err(std::move(saved).error());
    }
    return TextOnly("saved " + document.Files().grid.path + " and " + document.Files().mapDirectory);
}

Reply ImportGoxIntoDocument(VoxelDocument& document, const Shell::Arguments& arguments) {
    auto options = GoxOptionsArgument(arguments);
    if (!options) return Base::Err(std::move(options).error());
    const std::string file(arguments.String("file"));
    auto cells = document.ImportGoxFile(file, *options);
    if (!cells) return Base::Err(std::move(cells).error());
    return Answer("imported " + std::to_string(*cells) + " cells from " + file + " (Ctrl+Z puts the map back)",
                  [&](Json::Writer& writer) {
                      writer.Key("cells");
                      writer.Uint(*cells);
                  });
}

// The block a call names: its number in set_cells' block, 1 and up.
std::size_t BlockIndex(const Shell::Arguments& arguments) { return static_cast<std::size_t>(arguments.Integer("block")) - 1; }

Block BlockArgument(const Shell::Arguments& arguments) {
    Block block{.name = std::string(arguments.String("name")),
                .shape = static_cast<std::uint32_t>(arguments.Integer("shape")),
                .color = {}};
    std::size_t channel = 0;
    for (const Json::Value value : arguments.Array("color")) {
        block.color[channel++] = static_cast<std::uint8_t>(Shell::IntegerOf(value));
    }
    return block;
}

Reply BlockCount(const EditSession& session) {
    const std::size_t blocks = session.Document().blocks.size();
    return Answer(std::to_string(blocks) + " blocks", [&](Json::Writer& writer) {
        writer.Key("blocks");
        writer.Uint(blocks);
    });
}

Reply AddBlock(VoxelDocument& document, const Shell::Arguments& arguments) {
    auto session = OpenSession(document);
    if (!session) return Base::Err(std::move(session).error());
    if (auto added = (*session)->AddBlock(BlockArgument(arguments)); !added) return Base::Err(std::move(added).error());
    return BlockCount(**session);
}

Reply UpdateBlock(VoxelDocument& document, const Shell::Arguments& arguments) {
    auto session = OpenSession(document);
    if (!session) return Base::Err(std::move(session).error());
    if (auto updated = (*session)->UpdateBlock(BlockIndex(arguments), BlockArgument(arguments)); !updated) {
        return Base::Err(std::move(updated).error());
    }
    return BlockCount(**session);
}

Reply RemoveBlock(VoxelDocument& document, const Shell::Arguments& arguments) {
    auto session = OpenSession(document);
    if (!session) return Base::Err(std::move(session).error());
    if (auto removed = (*session)->RemoveBlock(BlockIndex(arguments)); !removed) {
        return Base::Err(std::move(removed).error());
    }
    return BlockCount(**session);
}

// ---- files only

struct BakedFiles final {
    std::size_t chunks{};
    std::size_t quads{};
    std::size_t colliders{};
    std::size_t bytes{};
    MapText text;
};

Result<BakedFiles> Bake(const GridDocument& grid, const std::span<const std::byte> sourceBytes) {
    auto map = BakeMap(grid);
    if (!map) return Base::Err(std::move(map).error());
    auto text = WriteMap(*map, sourceBytes);
    if (!text) return Base::Err(std::move(text).error());
    BakedFiles files{map->chunks.size(), 0, 0, text->index.size(), std::move(text).value()};
    for (const auto& [at, chunk] : map->chunks) {
        files.quads += chunk.quads.size();
        files.colliders += chunk.colliders.size();
    }
    for (const auto& region : files.text.regions) files.bytes += region.text.size();
    return files;
}

Result<BakedFiles> BakeFrom(const std::string& gridPath) {
    auto bytes = ReadFile(gridPath, kMaxFileBytes);
    if (!bytes) return Base::Err(std::move(bytes).error());
    auto grid = ParseGrid(AsText(*bytes));
    if (!grid) return Base::Err(std::move(grid).error());
    return Bake(*grid, *bytes);
}

std::string BakedLine(const std::string& directory, const BakedFiles& baked) {
    return "built " + directory + ": " + std::to_string(baked.text.regions.size()) + " regions, " +
           std::to_string(baked.chunks) + " chunks, " + std::to_string(baked.quads) + " quads, " +
           std::to_string(baked.colliders) + " colliders, " + std::to_string(baked.bytes) + " bytes\n";
}

void WriteBaked(Json::Writer& writer, const BakedFiles& baked) {
    writer.Key("regions");
    writer.Uint(baked.text.regions.size());
    writer.Key("chunks");
    writer.Uint(baked.chunks);
    writer.Key("quads");
    writer.Uint(baked.quads);
    writer.Key("colliders");
    writer.Uint(baked.colliders);
    writer.Key("bytes");
    writer.Uint(baked.bytes);
}

Reply BuildMapFiles(VoxelDocument&, const Shell::Arguments& arguments) {
    const std::string grid(arguments.String("grid"));
    const std::string directory(arguments.String("map_dir"));
    auto baked = BakeFrom(grid);
    if (!baked) return Base::Err(std::move(baked).error());
    if (auto saved = SaveMap(directory, baked->text); !saved) return Base::Err(std::move(saved).error());
    return Answer(BakedLine(directory, *baked), [&](Json::Writer& writer) { WriteBaked(writer, *baked); });
}

// A different map is an answer, not an error: data says same false.
Reply VerifyMapFiles(VoxelDocument&, const Shell::Arguments& arguments) {
    const std::string grid(arguments.String("grid"));
    const std::string directory(arguments.String("map_dir"));
    auto baked = BakeFrom(grid);
    if (!baked) return Base::Err(std::move(baked).error());
    const auto same = [](const std::string& path, const std::string& expected) -> Result<bool> {
        auto bytes = ReadFile(path, kMaxFileBytes);
        if (!bytes) return Base::Err(std::move(bytes).error());
        return AsText(*bytes) == expected;
    };
    auto index = same(directory + "/" + std::string(kMapIndexFile), baked->text.index);
    if (!index) return Base::Err(std::move(index).error());
    bool all = *index;
    for (const auto& region : baked->text.regions) {
        if (!all) break;
        auto file = same(directory + "/" + region.file, region.text);
        if (!file) return Base::Err(std::move(file).error());
        all = *file;
    }
    std::string text = all ? "same: " + directory + "\n" : "different: " + directory + " is not what " + grid + " builds\n";
    return Answer(std::move(text), [&](Json::Writer& writer) {
        writer.Key("same");
        writer.Bool(all);
    });
}

NavInputs NavInputsOf(const Shell::Arguments& arguments) {
    return {std::string(arguments.String("map_dir")), std::string(arguments.String("settings")),
            std::string(arguments.String("bodies"))};
}

std::string NoteLines(const std::vector<std::string>& notes) {
    std::string text;
    for (const std::string& note : notes) text += "note: " + note + "\n";
    return text;
}

void WriteNotes(Json::Writer& writer, const std::vector<std::string>& notes) {
    writer.Key("notes");
    writer.BeginArray();
    for (const std::string& note : notes) writer.String(note);
    writer.EndArray();
}

// Which of several bodies it is about.
Error ForBody(const NavSource& source, const Error& error) {
    return Error::Make(error.code, "body '" + source.body.name + "': " + error.message, error.detail);
}

Reply BakeNavFiles(VoxelDocument&, const Shell::Arguments& arguments) {
    const auto sources = ReadNavSources(NavInputsOf(arguments));
    if (!sources) return Base::Err(sources.error());
    // All are baked before one is saved: where one is refused, the previous data of all stays.
    struct Bake final {
        std::string name;
        BakedNav nav;
        std::size_t bytes = 0;
        long long milliseconds = 0;
    };
    std::vector<Bake> bakes;
    for (const NavSource& source : *sources) {
        const auto start = std::chrono::steady_clock::now();
        auto baked = BakeNav(source);
        if (!baked) return Base::Err(ForBody(source, baked.error()));
        std::size_t bytes = baked->index.size();
        for (const BakedTile& tile : baked->tiles) bytes += tile.text.size();
        bakes.push_back({source.body.name, std::move(*baked), bytes, static_cast<long long>(MillisecondsSince(start))});
    }
    std::string text;
    for (const Bake& bake : bakes) {
        const std::string directory = NavBodyDirectory(arguments.String("nav_dir"), bake.name);
        const auto removed = SaveNav(directory, bake.nav);
        if (!removed) return Base::Err(Error::Make(removed.error().code, "body '" + bake.name + "': " + removed.error().message, removed.error().detail));
        text += "baked " + directory + ": " + std::to_string(bake.nav.tiles.size()) + " tiles, " + std::to_string(bake.nav.polygons) + " polygons, " +
                std::to_string(bake.nav.floors) + " floors, " + std::to_string(bake.nav.vertices) + " vertices, " + std::to_string(bake.bytes) +
                " bytes, " + std::to_string(bake.milliseconds) + " ms\n" + NoteLines(bake.nav.notes);
        for (const std::string& tile : *removed) text += "removed " + directory + "/" + tile + "\n";
    }
    return Answer(text, [&](Json::Writer& writer) {
        writer.Key("bodies");
        writer.BeginArray();
        for (const Bake& bake : bakes) {
            writer.BeginObject();
            writer.Key("name");
            writer.String(bake.name);
            writer.Key("tiles");
            writer.Uint(bake.nav.tiles.size());
            writer.Key("polygons");
            writer.Uint(bake.nav.polygons);
            writer.Key("floors");
            writer.Uint(bake.nav.floors);
            writer.Key("vertices");
            writer.Uint(bake.nav.vertices);
            writer.Key("bytes");
            writer.Uint(bake.bytes);
            WriteNotes(writer, bake.nav.notes);
            writer.EndObject();
        }
        writer.EndArray();
    });
}

// Out of date is an answer, not an error: data says same false, as verify_map's.
Reply VerifyNavFiles(VoxelDocument&, const Shell::Arguments& arguments) {
    const auto sources = ReadNavSources(NavInputsOf(arguments));
    if (!sources) return Base::Err(sources.error());
    std::string text;
    std::vector<std::string> notes;
    bool same = true;
    for (const NavSource& source : *sources) {
        const std::string directory = NavBodyDirectory(arguments.String("nav_dir"), source.body.name);
        const auto state = CheckNav(directory, source);
        if (!state) return Base::Err(ForBody(source, state.error()));
        same = same && state->stale.empty();
        text += (state->stale.empty() ? "up to date: " : "out of date: ") + directory + "\n";
        for (const std::string& reason : state->stale) text += "  " + reason + "\n";
        text += NoteLines(state->notes);
        for (const std::string& note : state->notes) notes.push_back("body '" + source.body.name + "': " + note);
    }
    return Answer(std::move(text), [&](Json::Writer& writer) {
        writer.Key("same");
        writer.Bool(same);
        WriteNotes(writer, notes);
    });
}

Reply InspectGrid(VoxelDocument&, const Shell::Arguments& arguments) {
    const std::string path(arguments.String("grid"));
    auto bytes = ReadFile(path, kMaxFileBytes);
    if (!bytes) return Base::Err(std::move(bytes).error());
    auto grid = ParseGrid(AsText(*bytes));
    if (!grid) return Base::Err(std::move(grid).error());
    const std::size_t cells = FilledCells(*grid);
    const std::string sha256 = Base::Sha256(*bytes);
    std::string text = "gyo.voxel_grid: " + std::to_string(grid->shapes.size()) + " shapes, " +
                       std::to_string(grid->blocks.size()) + " blocks, " + std::to_string(grid->chunks.size()) +
                       " chunks, " + std::to_string(cells) + " cells\nsha256: " + sha256 + "\n";
    return Answer(std::move(text), [&](Json::Writer& writer) {
        writer.Key("shapes");
        writer.Uint(grid->shapes.size());
        writer.Key("blocks");
        writer.Uint(grid->blocks.size());
        writer.Key("chunks");
        writer.Uint(grid->chunks.size());
        writer.Key("cells");
        writer.Uint(cells);
        writer.Key("sha256");
        writer.String(sha256);
    });
}

Reply InspectMap(VoxelDocument&, const Shell::Arguments& arguments) {
    auto summary = ReadMapSummary(std::string(arguments.String("map_dir")));
    if (!summary) return Base::Err(std::move(summary).error());
    std::string text = "gyo.voxel_map: " + std::to_string(summary->index.palette.size()) + " palette entries, " +
                       std::to_string(summary->index.regions.size()) + " regions, " + std::to_string(summary->chunks) +
                       " chunks, " + std::to_string(summary->quads) + " quads, " + std::to_string(summary->colliders) +
                       " colliders, " + std::to_string(summary->bytes) + " bytes\nsource_sha256: " +
                       summary->index.sourceSha256 + "\nbuild_version: " + summary->index.buildVersion + "\n";
    return Answer(std::move(text), [&](Json::Writer& writer) {
        writer.Key("palette");
        writer.Uint(summary->index.palette.size());
        writer.Key("regions");
        writer.Uint(summary->index.regions.size());
        writer.Key("chunks");
        writer.Uint(summary->chunks);
        writer.Key("quads");
        writer.Uint(summary->quads);
        writer.Key("colliders");
        writer.Uint(summary->colliders);
        writer.Key("bytes");
        writer.Uint(summary->bytes);
        writer.Key("source_sha256");
        writer.String(summary->index.sourceSha256);
        writer.Key("build_version");
        writer.String(summary->index.buildVersion);
    });
}

Reply ImportBoxesFile(VoxelDocument&, const Shell::Arguments& arguments) {
    const std::string grid(arguments.String("grid"));
    auto bytes = ReadFile(std::string(arguments.String("json")), kMaxFileBytes);
    if (!bytes) return Base::Err(std::move(bytes).error());
    auto imported = ImportBoxes(AsText(*bytes), arguments.String("pointer"), kImportedBoxColor);
    if (!imported) return Base::Err(std::move(imported).error());
    if (auto written = WriteFileReplacing(grid, WriteGrid(*imported)); !written) {
        return Base::Err(std::move(written).error());
    }
    return TextOnly("imported " + grid + "\n");
}

Reply ImportGoxFileToGrid(VoxelDocument&, const Shell::Arguments& arguments) {
    auto options = GoxOptionsArgument(arguments);
    if (!options) return Base::Err(std::move(options).error());
    const std::string grid(arguments.String("grid"));
    const auto start = std::chrono::steady_clock::now();
    auto bytes = ReadFile(std::string(arguments.String("file")), kMaxFileBytes);
    if (!bytes) return Base::Err(std::move(bytes).error());
    auto imported = ImportGox(*bytes, *options);
    if (!imported) return Base::Err(std::move(imported).error());
    const auto written = WriteGrid(imported->grid);
    if (auto replaced = WriteFileReplacing(grid, written); !replaced) return Base::Err(std::move(replaced).error());
    std::string text;
    for (const auto& layer : imported->layers) {
        text += "layer \"" + layer.name + "\": " + ToString(layer.use) + ", " + std::to_string(layer.voxels) + " voxels\n";
    }
    for (const auto& colour : imported->unusedShapeColours) {
        text += "note: no geometry voxel has the colour of --block " + ColourBlockName(colour).substr(2) + "\n";
    }
    text += "imported " + grid + ": " + std::to_string(imported->grid.blocks.size()) + " blocks, " +
            std::to_string(imported->grid.chunks.size()) + " chunks, " + std::to_string(imported->cells) + " cells, " +
            std::to_string(written.size()) + " bytes, " +
            std::to_string(static_cast<long long>(MillisecondsSince(start))) + " ms\n";
    return Answer(std::move(text), [&](Json::Writer& writer) {
        writer.Key("blocks");
        writer.Uint(imported->grid.blocks.size());
        writer.Key("chunks");
        writer.Uint(imported->grid.chunks.size());
        writer.Key("cells");
        writer.Uint(imported->cells);
    });
}

Reply Synthesize(VoxelDocument&, const Shell::Arguments& arguments) {
    const std::string directory(arguments.String("map_dir"));
    // Within int32: the parameter's bounds.
    const auto size = static_cast<std::int32_t>(arguments.Has("size") ? arguments.Integer("size") : kKm2Cells);
    const auto start = std::chrono::steady_clock::now();
    std::optional<GridDocument> grid = SyntheticByName(arguments.String("kind"), size);
    if (!grid) {
        return Base::Err(InvalidOption("synthesize takes a --size of whole chunks from 16 to " +
                                       std::to_string(kMaxSyntheticCells) + " cells"));
    }
    const auto made = MillisecondsSince(start);
    const auto text = WriteGrid(*grid);
    if (arguments.Has("grid")) {
        if (auto written = WriteFileReplacing(std::string(arguments.String("grid")), text); !written) {
            return Base::Err(std::move(written).error());
        }
    }
    const auto bakeStart = std::chrono::steady_clock::now();
    auto baked = Bake(*grid, AsBytes(text));
    if (!baked) return Base::Err(std::move(baked).error());
    const auto bake = MillisecondsSince(bakeStart);
    if (auto saved = SaveMap(directory, baked->text); !saved) return Base::Err(std::move(saved).error());
    std::string reply = BakedLine(directory, *baked) + "grid text: " + std::to_string(text.size()) +
                        " bytes; made in " + std::to_string(static_cast<long long>(made)) +
                        " ms, baked and read back in " + std::to_string(static_cast<long long>(bake)) + " ms\n";
    return Answer(std::move(reply), [&](Json::Writer& writer) { WriteBaked(writer, *baked); });
}

} // namespace
} // namespace handlers

void AddOperations(OperationTable& table) {
    // ---- the open document
    table.Add({.name = "voxel.open",
               .description = "Open a grid and its map folder (a new grid when the file does not exist).",
               .parameters = {Required("grid", ValueShape::String(), "The gyo.voxel_grid file"),
                              Required("map_dir", ValueShape::String(), "The map folder saving writes"),
                              Optional("fresh", ValueShape::Boolean(), "Start from an empty grid whatever the file holds")},
               .effect = Effect::ChangesState},
              &handlers::Open);
    table.Add({.name = "voxel.inspect",
               .description = "The open grid: its shapes, blocks, chunks and filled cells, and whether it is saved.",
               .parameters = {},
               .effect = Effect::ReadOnly},
              &handlers::Inspect);
    table.Add({.name = "voxel.set_cells",
               .description = "Edit cells, one undo step. Cells outside the grid's range are skipped.",
               .parameters = WithEdit({Required("cells", ValueShape::ArrayOf(CellShape()), "The cells [x, y, z]")}),
               .effect = Effect::ChangesState},
              &handlers::SetCells);
    table.Add({.name = "voxel.fill_shape",
               .description = "Edit the cells of a box, or the sphere or cylinder inscribed in it, one undo step.",
               .parameters = WithEdit({Required("from", CellShape(), "One corner cell [x, y, z]"),
                                       Required("to", CellShape(), "The other corner cell [x, y, z]"),
                                       Required("shape", ChoiceOf(kBrushShapes), "The shape in the box")}),
               .effect = Effect::ChangesState},
              &handlers::FillShape);
    table.Add({.name = "voxel.brush_stroke",
               .description = "Stamp the brush from point to point, leaving no gap, one undo step.",
               .parameters = WithEdit({Required("points", ValueShape::ArrayOf(CellShape(), 1), "The stamps' centres"),
                                       Required("size", ValueShape::Integer(1, kMaxBrushSize), "The brush size in cells"),
                                       Required("shape", ChoiceOf(kBrushShapes), "The brush's shape")}),
               .effect = Effect::ChangesState},
              &handlers::BrushStroke);
    table.Add({.name = "voxel.undo", .description = "Take back the last step.", .parameters = {}, .effect = Effect::ChangesState},
              &handlers::Undo);
    table.Add({.name = "voxel.redo", .description = "Do again the step last taken back.", .parameters = {}, .effect = Effect::ChangesState},
              &handlers::Redo);
    table.Add({.name = "voxel.save",
               .description = "Write the grid and its map (FileChanged when a file changed on disk since it was read).",
               .parameters = {Optional("overwrite", ValueShape::Boolean(), "Replace what is on disk even so")},
               .effect = Effect::WritesOutside},
              &handlers::Save);
    table.Add({.name = "voxel.import_gox",
               .description = "Replace the open grid with a Goxel file's layers, one undo step.",
               .parameters = GoxOptions({Required("file", ValueShape::String(), "The .gox file")}),
               .effect = Effect::ChangesState},
              &handlers::ImportGoxIntoDocument);
    table.Add({.name = "voxel.add_block",
               .description = "Add a block at the end of the block list, one undo step.",
               .parameters = BlockParameters({}),
               .effect = Effect::ChangesState},
              &handlers::AddBlock);
    table.Add({.name = "voxel.update_block",
               .description = "Replace a block's name, shape and colour, one undo step.",
               .parameters = BlockParameters({BlockNumber()}),
               .effect = Effect::ChangesState},
              &handlers::UpdateBlock);
    table.Add({.name = "voxel.remove_block",
               .description = "Remove a block no cell uses, one undo step.",
               .parameters = {BlockNumber()},
               .effect = Effect::ChangesState},
              &handlers::RemoveBlock);

    // ---- files only
    table.Add({.name = "voxel.build_map",
               .description = "Bake a grid into the chunked map: map.json and its region files.",
               .parameters = {Positional("grid", "The gyo.voxel_grid file"), Positional("map_dir", "The map folder")},
               .effect = Effect::WritesOutside},
              &handlers::BuildMapFiles);
    table.Add({.name = "voxel.verify_map",
               .description = "Bake a grid again and compare it with a map folder.",
               .parameters = {Positional("grid", "The gyo.voxel_grid file"), Positional("map_dir", "The map folder")},
               .effect = Effect::ReadOnly},
              &handlers::VerifyMapFiles);
    const std::vector<Shell::Parameter> nav{Positional("map_dir", "The map folder"),
                                            Positional("settings", "The map's navigation settings"),
                                            Positional("bodies", "The game's body table"),
                                            Positional("nav_dir", "The navigation folder, one folder a body")};
    table.Add({.name = "voxel.bake_nav",
               .description = "Bake where a body can walk on a map into navigation data.",
               .parameters = nav,
               .effect = Effect::WritesOutside},
              &handlers::BakeNavFiles);
    table.Add({.name = "voxel.verify_nav",
               .description = "Check that navigation data is of this map, these settings and this version of the tool.",
               .parameters = nav,
               .effect = Effect::ReadOnly},
              &handlers::VerifyNavFiles);
    table.Add({.name = "voxel.inspect_grid",
               .description = "Summarize a grid file.",
               .parameters = {Positional("grid", "The gyo.voxel_grid file")},
               .effect = Effect::ReadOnly},
              &handlers::InspectGrid);
    table.Add({.name = "voxel.inspect_map",
               .description = "Read a map with the voxel_map Module only and summarize it.",
               .parameters = {Positional("map_dir", "The map folder")},
               .effect = Effect::ReadOnly},
              &handlers::InspectMap);
    table.Add({.name = "voxel.import_boxes",
               .description = "Make a grid of cubes from the boxes at a JSON pointer.",
               .parameters = {Positional("json", "The JSON file"), Positional("pointer", "The JSON pointer of the boxes"),
                              Positional("grid", "The grid file to write")},
               .effect = Effect::WritesOutside},
              &handlers::ImportBoxesFile);
    table.Add({.name = "voxel.import_gox_file",
               .description = "Make a grid file of a Goxel file's visible layers.",
               .parameters = GoxOptions({Positional("file", "The .gox file"), Positional("grid", "The grid file to write")}),
               .effect = Effect::WritesOutside},
              &handlers::ImportGoxFileToGrid);
    table.Add({.name = "voxel.synthesize",
               .description = "Make a synthetic grid in memory and bake it into a map folder.",
               .parameters = {Positional("kind", "What to make", ValueShape::Choice({"building", "km2-ground", "km2-building"})),
                              Positional("map_dir", "The map folder"),
                              Optional("size", ValueShape::Integer(16, kMaxSyntheticCells), "Cells on a side for km2, whole chunks (2000 by default)"),
                              Optional("grid", ValueShape::String(), "Also write the grid to this file")},
               .effect = Effect::WritesOutside},
              &handlers::Synthesize);
}

OperationTable MakeOperationTable() {
    OperationTable table;
    AddOperations(table);
    return table;
}

std::string_view OperationForCommand(const std::string_view command) {
    if (command == "build-map") return "voxel.build_map";
    if (command == "verify-map") return "voxel.verify_map";
    if (command == "inspect") return "voxel.inspect_grid";
    if (command == "inspect-map") return "voxel.inspect_map";
    if (command == "import-boxes") return "voxel.import_boxes";
    if (command == "import-gox") return "voxel.import_gox_file";
    if (command == "bake-nav") return "voxel.bake_nav";
    if (command == "verify-nav") return "voxel.verify_nav";
    if (command == "synthesize") return "voxel.synthesize";
    return {};
}

} // namespace voxel_map_editor
