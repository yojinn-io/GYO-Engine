// The voxel map editor's operations (tools/voxel_map_editor/include/voxel_map_editor/Operations.hpp;
// shell-declaration.zh-Hant.md section 7, T1 to T3 and T6): a call through the table edits as the core's own calls do,
// each edit is one undo step, a save stops on a changed file unless it overwrites, and every operation's arguments
// have a JSON Schema.
#include "TestSupport.hpp"

#include "voxel_map_editor/Document.hpp"
#include "voxel_map_editor/Editing.hpp"
#include "voxel_map_editor/Operations.hpp"
#include "voxel_map_editor/Tools.hpp"

#include "engine/base/Error.hpp"
#include "engine/json/Document.hpp"
#include "engine/json/Writer.hpp"
#include "engine/shell/Schema.hpp"

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>

using namespace voxel_map_editor;
using namespace voxel_map_editor::test;

namespace {

namespace Base = GYO::Engine::Base;
namespace Json = GYO::Engine::Json;
namespace Shell = GYO::Engine::Shell;

std::string Quoted(const std::string_view text) {
    std::string out;
    Json::Writer writer(out);
    writer.String(text);
    REQUIRE(writer.Finish().has_value());
    return out;
}

Shell::Reply Called(const OperationTable& table, VoxelDocument& document, const std::string_view name,
                    const std::string_view arguments) {
    auto called = table.CallText(document, name, arguments);
    REQUIRE_MESSAGE(called.has_value(), (called ? "" : Base::Describe(called.error())));
    REQUIRE_MESSAGE(called->has_value(), (*called ? "" : Base::Describe(called->error())));
    return std::move(*called).value();
}

Error HandlerError(const OperationTable& table, VoxelDocument& document, const std::string_view name,
                   const std::string_view arguments) {
    auto called = table.CallText(document, name, arguments);
    REQUIRE_MESSAGE(called.has_value(), (called ? "" : Base::Describe(called.error())));
    REQUIRE_FALSE(called->has_value());
    return called->error();
}

bool DataBool(const Shell::Reply& reply, const std::string_view key) {
    const auto document = Json::Parse(reply.data);
    REQUIRE(document.has_value());
    const auto value = document->Root().AsObject()->Find(key);
    REQUIRE(value.has_value());
    return *value->AsBool();
}

std::string OpenArguments(const std::filesystem::path& folder) {
    return "{\"grid\":" + Quoted((folder / "map.voxel_grid.json").string()) +
           ",\"map_dir\":" + Quoted((folder / "map").string()) + "}";
}

} // namespace

TEST_CASE("[voxel-ops-same] fill_shape, set_cells and brush_stroke edit as the core's own calls do") {
    const auto folder = Work("ops-same");
    const OperationTable table = MakeOperationTable();
    VoxelDocument document;
    Called(table, document, "voxel.open", OpenArguments(folder));
    EditSession direct(NewGrid());

    // A sphere in a box, added with block 1 turned 5.
    Called(table, document, "voxel.fill_shape",
           R"({"from":[0,0,0],"to":[6,4,6],"shape":"sphere","mode":"add","block":1,"orientation":5})");
    REQUIRE(ApplyCells(direct, ShapeCells({0, 0, 0}, {6, 4, 6}, BrushShape::Sphere), EditMode::Add, {1, 5}));
    CHECK(document.Session()->Document() == direct.Document());

    Called(table, document, "voxel.set_cells",
           R"({"cells":[[10,0,0],[11,0,0],[3,2,3]],"mode":"sub","block":0,"orientation":0})");
    const std::vector<Vec3i> cells{{10, 0, 0}, {11, 0, 0}, {3, 2, 3}};
    REQUIRE(ApplyCells(direct, cells, EditMode::Sub, {}));
    CHECK(document.Session()->Document() == direct.Document());

    Called(table, document, "voxel.brush_stroke",
           R"({"points":[[20,0,0],[26,0,3]],"size":2,"shape":"cube","mode":"add","block":1,"orientation":0})");
    direct.BeginStroke();
    REQUIRE(ApplyCells(direct, StrokeCells({20, 0, 0}, {20, 0, 0}, 2, BrushShape::Cube), EditMode::Add, {1, 0}));
    REQUIRE(ApplyCells(direct, StrokeCells({20, 0, 0}, {26, 0, 3}, 2, BrushShape::Cube), EditMode::Add, {1, 0}));
    direct.EndStroke();
    CHECK(document.Session()->Document() == direct.Document());
    // The changes reach the preview the save writes.
    CHECK(document.SyncPreview().has_value());
}

TEST_CASE("[voxel-ops-undo] each edit is one undo step, and voxel.undo takes back that step") {
    const auto folder = Work("ops-undo");
    const OperationTable table = MakeOperationTable();
    VoxelDocument document;
    Called(table, document, "voxel.open", OpenArguments(folder));
    const GridDocument empty = document.Session()->Document();

    Called(table, document, "voxel.fill_shape",
           R"({"from":[0,0,0],"to":[3,0,3],"shape":"cube","mode":"add","block":1,"orientation":0})");
    const GridDocument filled = document.Session()->Document();
    Called(table, document, "voxel.brush_stroke",
           R"({"points":[[8,0,0],[12,0,0],[12,0,4]],"size":1,"shape":"cube","mode":"add","block":1,"orientation":0})");
    CHECK_FALSE(document.Session()->Document() == filled);

    CHECK(DataBool(Called(table, document, "voxel.undo", "{}"), "done"));
    CHECK(document.Session()->Document() == filled);
    CHECK(DataBool(Called(table, document, "voxel.undo", "{}"), "done"));
    CHECK(document.Session()->Document() == empty);
    CHECK_FALSE(DataBool(Called(table, document, "voxel.undo", "{}"), "done"));
    CHECK(DataBool(Called(table, document, "voxel.redo", "{}"), "done"));
    CHECK(document.Session()->Document() == filled);

    // A value the grid cannot hold leaves the document and the steps as they were.
    const Error refused = HandlerError(table, document, "voxel.set_cells",
                                       R"({"cells":[[0,5,0],[1,5,0]],"mode":"add","block":9,"orientation":0})");
    CHECK(refused.code == ErrorCode::InvalidGrid);
    CHECK(document.Session()->Document() == filled);
    CHECK(DataBool(Called(table, document, "voxel.redo", "{}"), "done"));
}

TEST_CASE("[voxel-ops-save] voxel.save stops on a changed file; overwrite writes it") {
    const auto folder = Work("ops-save");
    const OperationTable table = MakeOperationTable();
    VoxelDocument document;
    Called(table, document, "voxel.open", OpenArguments(folder));
    Called(table, document, "voxel.set_cells", R"({"cells":[[0,0,0]],"mode":"add","block":1,"orientation":0})");
    const Shell::Reply saved = Called(table, document, "voxel.save", "{}");
    CHECK(saved.text.rfind("saved ", 0) == 0);
    CHECK_FALSE(document.Modified());
    const std::string grid = (folder / "map.voxel_grid.json").string();
    const std::string written = ReadText(grid);

    // Someone else rewrites the grid: a checked save writes nothing.
    {
        std::ofstream file(grid, std::ios::binary);
        file << written << ' ';
    }
    Called(table, document, "voxel.set_cells", R"({"cells":[[1,0,0]],"mode":"add","block":1,"orientation":0})");
    CHECK(HandlerError(table, document, "voxel.save", "{}").code == ErrorCode::FileChanged);
    CHECK(ReadText(grid) == written + " ");
    CHECK(HandlerError(table, document, "voxel.save", R"({"overwrite":false})").code == ErrorCode::FileChanged);
    Called(table, document, "voxel.save", R"({"overwrite":true})");
    CHECK(ReadText(grid) == WriteGrid(document.Session()->Document()));
    CHECK_FALSE(document.Modified());
}

TEST_CASE("[voxel-ops-closed] the document's operations need an open grid; voxel.inspect says none is") {
    const OperationTable table = MakeOperationTable();
    VoxelDocument document;
    CHECK_FALSE(DataBool(Called(table, document, "voxel.inspect", "{}"), "open"));
    CHECK(HandlerError(table, document, "voxel.undo", "{}").code == ErrorCode::NotOpen);
    CHECK(HandlerError(table, document, "voxel.save", "{}").code == ErrorCode::NotOpen);
    CHECK(HandlerError(table, document, "voxel.set_cells", R"({"cells":[],"mode":"sub","block":0,"orientation":0})")
              .code == ErrorCode::NotOpen);
    CHECK(HandlerError(table, document, "voxel.import_gox", R"({"file":"a.gox"})").code == ErrorCode::NotOpen);
}

TEST_CASE("[voxel-ops-options] a box too large and a --block that is not <RRGGBB>=<shape> are InvalidOption") {
    const auto folder = Work("ops-options");
    const OperationTable table = MakeOperationTable();
    VoxelDocument document;
    Called(table, document, "voxel.open", OpenArguments(folder));
    CHECK(HandlerError(table, document, "voxel.fill_shape",
                       R"({"from":[0,0,0],"to":[1024,1024,0],"shape":"cube","mode":"add","block":1,"orientation":0})")
              .code == ErrorCode::InvalidOption);
    const std::string gox = Quoted(std::string(GYO_VOXEL_MAP_FIXTURES) + "/Kiriyu_Town_Graybox.gox");
    CHECK(HandlerError(table, document, "voxel.import_gox", "{\"file\":" + gox + ",\"block\":[\"51544a\"]}").code ==
          ErrorCode::InvalidOption);
    CHECK(HandlerError(table, document, "voxel.import_gox",
                       "{\"file\":" + gox + ",\"block\":[\"51544a=cube\",\"51544A=slab\"]}")
              .code == ErrorCode::InvalidOption);
    CHECK(HandlerError(table, document, "voxel.catalog", R"({"map_dir":"m","id":"a/b","path":"p"})").code ==
          ErrorCode::InvalidOption);
}

TEST_CASE("[voxel-ops-schema] every operation's arguments have a JSON Schema that reads back; the commands' names") {
    const OperationTable table = MakeOperationTable();
    REQUIRE(table.Infos().size() == 17);
    for (const Shell::OperationInfo& info : table.Infos()) {
        CAPTURE(info.name);
        CHECK(info.name.rfind("voxel.", 0) == 0);
        const auto schema = Shell::InputSchema(info);
        REQUIRE(schema.has_value());
        CHECK(Json::Parse(*schema).has_value());
    }
    for (const std::string_view command :
         {"build-map", "verify-map", "inspect", "inspect-map", "catalog", "import-boxes", "import-gox", "synthesize"}) {
        CAPTURE(command);
        REQUIRE(table.Find(OperationForCommand(command)) != nullptr);
    }
    CHECK(OperationForCommand("inspect") == "voxel.inspect_grid");
    CHECK(OperationForCommand("edit").empty());
    CHECK(OperationForCommand("build").empty());
}
