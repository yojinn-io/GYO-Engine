#include "TestSupport.hpp"

#include "voxel_map_editor/Editing.hpp"

#include "engine/camera/Camera.hpp"
#include "engine/math/linear/Quaternion.hpp"
#include "engine/transform/Transform.hpp"
#include "engine/voxel_map/VoxelMap.hpp"

#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <limits>
#include <map>
#include <string>
#include <vector>

// The editing model of the window: edits with undo, picking, the preview's chunks and saving. Master's
// tests/voxel_map_editor/VoxelMapEditingTests.cpp on gyo2's API (the classification is in
// docs/architecture/target/v2/tools-port-declaration.zh-Hant.md, section 7.6).

using namespace voxel_map_editor;
using voxel_map_editor::test::ReadText;
using voxel_map_editor::test::Work;
namespace C = GYO::Engine::Camera;
namespace Math = GYO::Engine::Math;
namespace T = GYO::Engine::Transform;
namespace VM = GYO::Engine::VoxelMap;

namespace {

constexpr Cell kCube{1, 0};

std::string Text(const GridDocument& document) { return WriteGrid(document); }

GridDocument TwoBlocks() {
    auto document = NewGrid();
    document.blocks.push_back({"red", 0, {200, 40, 40, 255}});
    return document;
}

void WriteText(const std::filesystem::path& path, const std::string& text) {
    std::ofstream file(path, std::ios::binary);
    file << text;
}

Math::Ray RayOf(const Math::Vec3 origin, const Math::Vec3 direction) { return {origin, Math::Normalize(direction)}; }

// A pick with the edit plane at y == planeY and both snaps on.
std::optional<PickHit> PickY(const GridDocument& document, const Math::Ray& ray, const std::int32_t planeY,
                             const std::int32_t maxCells = kMaxPickCells) {
    return Pick(document, ray, EditPlane{1, planeY}, PickOptions{}, maxCells);
}

// Whether an edit reported a change since the last call.
bool Changed(EditSession& session) {
    const DocumentChanges changes = session.TakeChanges();
    return changes.whole || !changes.cells.empty();
}

} // namespace

TEST_CASE("W1 edits: place, erase and paint change only their cell") {
    EditSession session(TwoBlocks());
    REQUIRE(session.SetCell({2, 0, 3}, {1, 5}));
    REQUIRE(session.SetCell({2, 1, 3}, kCube));
    CHECK(session.Document().At({2, 0, 3}) == Cell{1, 5});
    CHECK(session.Document().At({2, 1, 3}) == kCube);
    CHECK(session.Document().At({3, 0, 3}) == Cell{});

    REQUIRE(session.PaintCell({2, 0, 3}, 2));
    CHECK(session.Document().At({2, 0, 3}) == Cell{2, 5}); // the orientation stays
    REQUIRE(session.PaintCell({9, 0, 9}, 2));
    CHECK(session.Document().At({9, 0, 9}) == Cell{}); // paint fills no empty cell

    REQUIRE(session.SetCell({2, 1, 3}, {}));
    CHECK(session.Document().At({2, 1, 3}) == Cell{});
    CHECK(session.Document().At({2, 0, 3}) == Cell{2, 5});
}

TEST_CASE("W1 edits: refused values and cells leave the document as it was") {
    EditSession session(TwoBlocks());
    REQUIRE(session.SetCell({0, 0, 0}, kCube));
    const auto before = Text(session.Document());
    (void)session.TakeChanges();
    CHECK_FALSE(session.SetCell({kCellLimit, 0, 0}, kCube));
    CHECK_FALSE(session.SetCell({0, -kCellLimit - 1, 0}, kCube));
    CHECK_FALSE(session.SetCell({1, 0, 0}, {3, 0}));  // no block 3
    CHECK_FALSE(session.SetCell({1, 0, 0}, {1, 24})); // no orientation 24
    CHECK_FALSE(session.SetCell({1, 0, 0}, {0, 2}));  // empty with an orientation
    CHECK_FALSE(session.PaintCell({0, 0, 0}, 0));
    CHECK_FALSE(session.FillBox({0, 0, 0}, {3, 0, 3}, {7, 0}));
    CHECK_FALSE(session.FillBox({0, 0, 0}, {kCellLimit, 0, 0}, kCube));
    CHECK(Text(session.Document()) == before);
    CHECK_FALSE(Changed(session));
    // The last cell in range is accepted.
    CHECK(session.SetCell({kCellLimit - 1, 0, -kCellLimit}, kCube));
}

TEST_CASE("W1 edits: a box fills and clears every cell between two corners, in any order") {
    EditSession session(TwoBlocks());
    REQUIRE(session.FillBox({3, 1, -2}, {1, 0, 0}, {2, 4}));
    int filled = 0;
    for (int y = -1; y <= 2; ++y)
        for (int z = -3; z <= 1; ++z)
            for (int x = 0; x <= 4; ++x) {
                const bool inside = x >= 1 && x <= 3 && y >= 0 && y <= 1 && z >= -2 && z <= 0;
                CHECK(session.Document().At({x, y, z}) == (inside ? Cell{2, 4} : Cell{}));
                filled += inside ? 1 : 0;
            }
    CHECK(filled == 18);
    REQUIRE(session.FillBox({2, 0, -1}, {2, 1, -1}, {}));
    CHECK(session.Document().At({2, 0, -1}) == Cell{});
    CHECK(session.Document().At({2, 1, -1}) == Cell{});
    CHECK(session.Document().At({1, 0, -1}) == Cell{2, 4});
    // A box is one undo step.
    REQUIRE(session.Undo());
    CHECK(session.Document().At({2, 0, -1}) == Cell{2, 4});
}

TEST_CASE("W1 edits: a box changes at most 2^20 cells") {
    EditSession session(TwoBlocks());
    CHECK_FALSE(session.FillBox({0, 0, 0}, {1024, 0, 1024}, kCube));
    CHECK(session.Document().chunks.empty());
    CHECK_FALSE(session.CanUndo());
    REQUIRE(session.FillBox({0, 0, 0}, {255, 15, 255}, {})); // exactly 2^20: nothing to clear, no step
    CHECK_FALSE(session.CanUndo());
}

TEST_CASE("W2 undo: a drag is one step and every step comes back byte for byte") {
    EditSession session(TwoBlocks());
    std::vector<std::string> states{Text(session.Document())};
    session.BeginStroke();
    REQUIRE(session.SetCell({0, 0, 0}, kCube));
    REQUIRE(session.SetCell({1, 0, 0}, kCube));
    REQUIRE(session.SetCell({0, 0, 0}, {2, 3})); // the same cell twice in one drag
    session.EndStroke();
    states.push_back(Text(session.Document()));
    REQUIRE(session.SetCell({1, 0, 0}, {}));
    states.push_back(Text(session.Document()));
    REQUIRE(session.UpdateBlock(1, {"blue", 1, {20, 40, 200, 255}}));
    states.push_back(Text(session.Document()));

    for (std::size_t i = states.size() - 1; i > 0; --i) {
        REQUIRE(session.Undo());
        CHECK(Text(session.Document()) == states[i - 1]);
    }
    CHECK_FALSE(session.Undo());
    for (std::size_t i = 1; i < states.size(); ++i) {
        REQUIRE(session.Redo());
        CHECK(Text(session.Document()) == states[i]);
    }
    CHECK_FALSE(session.Redo());
}

TEST_CASE("W2 undo: a new edit clears redo; the saved state is tracked") {
    EditSession session(TwoBlocks());
    CHECK_FALSE(session.Modified());
    REQUIRE(session.SetCell({0, 0, 0}, kCube));
    CHECK(session.Modified());
    session.MarkSaved();
    CHECK_FALSE(session.Modified());
    REQUIRE(session.SetCell({1, 0, 0}, kCube));
    REQUIRE(session.Undo());
    CHECK_FALSE(session.Modified());
    CHECK(session.CanRedo());
    REQUIRE(session.Undo());
    CHECK(session.Modified());
    const auto beforeNew = Text(session.Document());
    REQUIRE(session.SetCell({5, 0, 0}, kCube)); // the saved state is no longer reachable
    CHECK_FALSE(session.CanRedo());
    CHECK_FALSE(session.Redo());
    CHECK(session.Modified());
    REQUIRE(session.Undo());
    CHECK(session.Modified());
    CHECK(Text(session.Document()) == beforeNew);
    // The step that was undone before the new edit is gone: one more undo is the first state.
    REQUIRE_FALSE(session.Undo());
    CHECK(Text(session.Document()) == Text(TwoBlocks()));
    // An edit that changes nothing is no change.
    (void)session.TakeChanges();
    REQUIRE(session.SetCell({9, 9, 9}, {}));
    CHECK_FALSE(Changed(session));
}

TEST_CASE("W2 undo: a cell set and set back in one drag leaves no step") {
    EditSession session(TwoBlocks());
    session.BeginStroke();
    REQUIRE(session.SetCell({0, 0, 0}, kCube));
    REQUIRE(session.SetCell({0, 0, 0}, {}));
    session.EndStroke();
    CHECK_FALSE(session.CanUndo());
    CHECK_FALSE(session.Modified());
}

TEST_CASE("W2 undo: saving during a drag saves the drag's cells as one step") {
    EditSession session(TwoBlocks());
    session.BeginStroke();
    REQUIRE(session.SetCell({0, 0, 0}, kCube));
    session.MarkSaved(); // the window saves while the button is still down
    CHECK_FALSE(session.InStroke());
    CHECK_FALSE(session.Modified());
    REQUIRE(session.Undo());
    CHECK(session.Modified()); // the cell on disk is no longer shown
    REQUIRE(session.Redo());
    CHECK_FALSE(session.Modified());
}

TEST_CASE("W2 undo: a whole document (an import) replaces the map as one step; one that does not read back is refused") {
    EditSession session(TwoBlocks());
    REQUIRE(session.SetCell({0, 0, 0}, kCube));
    (void)session.TakeChanges();
    const auto before = Text(session.Document());
    auto imported = TwoBlocks();
    imported.Set({3, 1, 3}, kCube);
    imported.Set({20, 0, 0}, kCube);
    REQUIRE(session.Replace(imported));
    CHECK(Text(session.Document()) == Text(imported));
    CHECK(session.TakeChanges().whole);
    REQUIRE(session.Undo());
    CHECK(Text(session.Document()) == before);
    REQUIRE(session.Redo());
    CHECK(Text(session.Document()) == Text(imported));
    // A block that names a shape the document does not have does not read back.
    auto broken = imported;
    broken.blocks.push_back({"lost", 99, {1, 2, 3, 255}});
    const auto kept = Text(session.Document());
    CHECK_FALSE(session.Replace(broken));
    CHECK(Text(session.Document()) == kept);
}

TEST_CASE("W3 pick: along an axis, the first filled cell and the face it entered") {
    auto document = NewGrid();
    document.Set({3, 0, 0}, kCube);
    document.Set({5, 0, 0}, kCube);
    const auto hit = PickY(document, RayOf({0.5F, 0.5F, 0.5F}, {1, 0, 0}), 0);
    REQUIRE(hit);
    CHECK(*hit == PickHit{{3, 0, 0}, {-1, 0, 0}, false});
    CHECK(PlacementCell(*hit) == Vec3i{2, 0, 0});

    const auto back = PickY(document, RayOf({9.5F, 0.5F, 0.5F}, {-1, 0, 0}), 0);
    REQUIRE(back);
    CHECK(*back == PickHit{{5, 0, 0}, {1, 0, 0}, false});
    CHECK(PlacementCell(*back) == Vec3i{6, 0, 0});

    const auto down = PickY(document, RayOf({3.5F, 7.25F, 0.5F}, {0, -1, 0}), 0);
    REQUIRE(down);
    CHECK(*down == PickHit{{3, 0, 0}, {0, 1, 0}, false});
}

TEST_CASE("W3 pick: a diagonal ray, negative cells, an offset origin and cell size") {
    auto document = NewGrid();
    document.Set({-2, 0, -3}, kCube);
    // From (0.5, 0.5, 0.5) along (-2, 0, -3), in units of that vector: z = 0 at t = 1/6, x = 0 at 1/4, z = -1 at 1/2,
    // x = -1 at 3/4, z = -2 at 5/6. Cells: (0,0,0) (0,0,-1) (-1,0,-1) (-1,0,-2) (-2,0,-2) (-2,0,-3), the last entered
    // through its +z face.
    const auto hit = PickY(document, RayOf({0.5F, 0.5F, 0.5F}, {-2, 0, -3}), 0);
    REQUIRE(hit);
    CHECK(*hit == PickHit{{-2, 0, -3}, {0, 0, 1}, false});

    document.origin = {10, 0, -4};
    document.cellSize = 2.0F;
    // Cell (-2, 0, -3) is world [16, 18] x [0, 2] x [-14, -12].
    const auto scaled = PickY(document, RayOf({17.0F, 9.0F, -13.0F}, {0, -1, 0}), 0);
    REQUIRE(scaled);
    CHECK(*scaled == PickHit{{-2, 0, -3}, {0, 1, 0}, false});
}

TEST_CASE("W3 pick: from inside a cell, and onto the edit plane when nothing is hit") {
    auto document = NewGrid();
    document.Set({1, 1, 1}, kCube);
    const auto inside = PickY(document, RayOf({1.5F, 1.5F, 1.5F}, {0.3F, -1, 0.2F}), 0);
    REQUIRE(inside);
    CHECK(*inside == PickHit{{1, 1, 1}, {0, 0, 0}, false});

    // Down onto the plane y = 2: its top face is at y = 3.
    const auto plane = PickY(document, RayOf({4.5F, 5.0F, -0.5F}, {1, -2, 0}), 2);
    REQUIRE(plane);
    CHECK(*plane == PickHit{{5, 2, -1}, {0, 0, 0}, true});
    CHECK(PlacementCell(*plane) == Vec3i{5, 2, -1});
    // Up from below meets the plane's bottom (y = 2): x = 4.5 + 1.5.
    const auto up = PickY(document, RayOf({4.5F, -1.0F, 0.5F}, {1, 2, 0}), 2);
    REQUIRE(up);
    CHECK(*up == PickHit{{6, 2, 0}, {0, 0, 0}, true});
    // Away from the plane, or along it: nothing.
    CHECK_FALSE(PickY(document, RayOf({4.5F, 5.0F, 0.5F}, {0, 1, 0}), 2));
    CHECK_FALSE(PickY(document, RayOf({4.5F, 5.0F, 0.5F}, {1, 0, 0}), 2));
}

TEST_CASE("W3 pick: a cell projected to a viewport point is picked back through that point") {
    // The preview's path from the pointer to a cell: the camera Module's ViewportToWorld, then Pick.
    C::Camera camera;
    C::Projection projection = C::PerspectiveProjection{0.9F, 0.1F, 200.0F};
    const C::TargetSize size{{1280, 720}, 1.0F};
    const C::ComputedCamera computed = C::Compute(camera, projection, &size);
    REQUIRE(computed.valid);
    T::Transform pose;
    pose.translation = {6.0F, 9.0F, -14.0F};
    pose.rotation = Math::Multiply(Math::MakeQuaternionFromAxisAngle({0.0F, 1.0F, 0.0F}, -0.35F),
                                   Math::MakeQuaternionFromAxisAngle({1.0F, 0.0F, 0.0F}, 0.55F));
    const T::GlobalTransform view{T::ToMatrix(pose)};
    int checked = 0;
    for (int x = -4; x <= 4; x += 2)
        for (int z = -4; z <= 4; z += 2)
            for (int y = 0; y <= 2; ++y) {
                auto document = NewGrid();
                document.Set({x, y, z}, kCube);
                const Math::Vec3 centre = CellCorner(document, {x, y, z}) + Math::Vec3{0.5F, 0.5F, 0.5F};
                const auto point = C::WorldToViewport(computed, view, centre);
                if (!point || point->x < 0.0F || point->y < 0.0F || point->x >= 1280.0F || point->y >= 720.0F) continue;
                const auto ray = C::ViewportToWorld(computed, view, *point);
                REQUIRE(ray);
                const Math::Ray unit{ray->origin, Math::Normalize(ray->direction)};
                CHECK(Math::Dot(Math::Normalize(centre - unit.origin), unit.direction) > 0.99999F);
                const auto hit = PickY(document, unit, -100);
                REQUIRE(hit);
                CHECK(hit->cell == Vec3i{x, y, z});
                ++checked;
            }
    CHECK(checked > 40);
}

TEST_CASE("W3 pick: the plane is met within maxCells, and broken rays pick nothing") {
    const auto document = NewGrid();
    // Nearly level: the plane's top (y = 1) is 1000 cells away along the ray.
    const auto far = RayOf({0.5F, 2.0F, 0.5F}, {1.0F, -0.001F, 0.0F});
    CHECK(PickY(document, far, 0, 2000));
    CHECK_FALSE(PickY(document, far, 0, 500));
    constexpr float nan = std::numeric_limits<float>::quiet_NaN();
    constexpr float inf = std::numeric_limits<float>::infinity();
    CHECK_FALSE(PickY(document, Math::Ray{{0.5F, 2.0F, 0.5F}, {0.0F, nan, 0.0F}}, 0));
    CHECK_FALSE(PickY(document, Math::Ray{{nan, 2.0F, 0.5F}, {0.0F, -1.0F, 0.0F}}, 0));
    CHECK_FALSE(PickY(document, Math::Ray{{inf, 2.0F, 0.5F}, {0.0F, -1.0F, 0.0F}}, 0));
    CHECK_FALSE(PickY(document, Math::Ray{{3e9F, 2.0F, 0.5F}, {0.0F, -1.0F, 0.0F}}, 0));
}

TEST_CASE("W7 palette: blocks in use stay, the rest renumber, limits hold") {
    EditSession session(TwoBlocks());
    REQUIRE(session.AddBlock({"green", 1, {40, 200, 40, 255}}));
    REQUIRE(session.SetCell({0, 0, 0}, {3, 2}));
    REQUIRE(session.SetCell({1, 0, 0}, kCube));
    const auto before = Text(session.Document());
    CHECK_FALSE(session.RemoveBlock(2));                                // green is in use
    CHECK_FALSE(session.RemoveBlock(0));                                // block is in use
    CHECK_FALSE(session.RemoveBlock(3));                                // no such block
    CHECK_FALSE(session.AddBlock({"red", 0, {1, 2, 3, 255}}));          // the name repeats
    CHECK_FALSE(session.AddBlock({"Bad Name", 0, {1, 2, 3, 255}}));     // not a name
    CHECK_FALSE(session.AddBlock({"far", 9, {1, 2, 3, 255}}));          // no shape 9
    CHECK_FALSE(session.UpdateBlock(1, {"block", 0, {1, 2, 3, 255}}));  // the name of another block
    CHECK(Text(session.Document()) == before);

    REQUIRE(session.RemoveBlock(1)); // red is unused; green moves down to 2
    CHECK(session.Document().blocks.size() == 2);
    CHECK(session.Document().At({0, 0, 0}) == Cell{2, 2});
    CHECK(session.Document().At({1, 0, 0}) == kCube);
    REQUIRE(session.Undo());
    CHECK(Text(session.Document()) == before);

    EditSession full(NewGrid());
    for (std::size_t i = 1; i < kMaxBlocks; ++i) REQUIRE(full.AddBlock({"b" + std::to_string(i), 0, {1, 1, 1, 255}}));
    CHECK_FALSE(full.AddBlock({"one_more", 0, {1, 1, 1, 255}}));
}

TEST_CASE("W7 shapes: boxes within [0, 16], shapes in use stay") {
    EditSession session(NewGrid());
    REQUIRE(session.AddShape({"post", {{{6, 0, 6}, {10, 16, 10}}}}));
    const auto before = Text(session.Document());
    CHECK_FALSE(session.UpdateShape(3, {"post", {{{6, 0, 6}, {10, 17, 10}}}})); // beyond 16
    CHECK_FALSE(session.UpdateShape(3, {"post", {{{6, 0, 6}, {6, 16, 10}}}}));  // min is not below max
    CHECK_FALSE(session.UpdateShape(3, {"post", {}}));                          // no boxes
    CHECK_FALSE(session.AddShape({"cube", {{{0, 0, 0}, {16, 16, 16}}}}));      // the name repeats
    CHECK_FALSE(session.RemoveShape(0));                                        // the block uses the cube
    CHECK(Text(session.Document()) == before);

    REQUIRE(session.AddBlock({"pillar", 3, {90, 90, 90, 255}}));
    CHECK_FALSE(session.RemoveShape(3));
    REQUIRE(session.RemoveShape(1)); // the slab: the post moves down to 2
    CHECK(session.Document().blocks[1].shape == 2);
    CHECK(session.Document().shapes[2].name == "post");
    REQUIRE(ParseGrid(Text(session.Document())));
}

// ---- saving the grid and its chunked map (W5)

namespace {

// Reads a saved map with the voxel_map Module only, as a game would; the chunks in key order.
std::vector<VM::VoxelChunkDocument> ReadMap(const std::filesystem::path& folder) {
    const auto index = VM::ParseVoxelMap(ReadText((folder / "map.json").string()));
    REQUIRE(index);
    std::vector<VM::VoxelChunkDocument> chunks;
    for (const auto& entry : index->regions) {
        const auto region = VM::ParseVoxelRegion(ReadText((folder / entry.file).string()), *index, entry.at);
        REQUIRE(region);
        chunks.insert(chunks.end(), region->chunks.begin(), region->chunks.end());
    }
    return chunks;
}

struct Opened final {
    OpenedEditor editor;
    EditSession session;
    MapPreview preview;
};

Opened OpenFor(const std::string& gridPath, const std::string& mapDirectory) {
    auto opened = OpenEditor(gridPath, mapDirectory);
    REQUIRE(opened);
    auto preview = MapPreview::Create(opened->document);
    REQUIRE(preview);
    EditSession session(opened->document);
    return {std::move(opened).value(), std::move(session), std::move(preview).value()};
}

void Sync(Opened& o) { REQUIRE(o.preview.Apply(o.session.Document(), o.session.TakeChanges())); }

std::string Grid(const std::filesystem::path& folder) { return (folder / "map.voxel_grid.json").string(); }

} // namespace

TEST_CASE("W5 save: the grid, then the map of the previewed chunks; verify-map's bytes; known bytes follow") {
    const auto folder = Work("editing-save");
    const auto mapDir = (folder / "sub" / "map").string();
    auto o = OpenFor(Grid(folder), mapDir);
    CHECK_FALSE(o.editor.files.grid.known);
    CHECK_FALSE(o.editor.files.mapIndex.known);
    REQUIRE(o.session.FillBox({0, 0, 0}, {20, 0, 2}, kCube));
    REQUIRE(o.session.SetCell({1, 1, 1}, {1, 7}));
    Sync(o);
    REQUIRE(SaveEditor(o.editor.files, o.session.Document(), o.preview));

    const auto gridText = ReadText(Grid(folder));
    CHECK(gridText == Text(o.session.Document()));
    // What verify-map does: the saved grid bakes to the saved files, byte for byte.
    const auto reread = ParseGrid(gridText);
    REQUIRE(reread);
    const auto baked = BakeMap(*reread);
    REQUIRE(baked);
    const auto text = WriteMap(*baked, AsBytes(gridText));
    REQUIRE(text);
    CHECK(ReadText(mapDir + "/map.json") == text->index);
    for (const auto& region : text->regions) CHECK(ReadText(mapDir + "/" + region.file) == region.text);
    CHECK(ReadMap(mapDir).size() == baked->chunks.size());

    // A second save after another edit works: the known bytes followed the save.
    REQUIRE(o.session.SetCell({3, 1, 2}, kCube));
    Sync(o);
    REQUIRE(SaveEditor(o.editor.files, o.session.Document(), o.preview));
    CHECK(ReadText(Grid(folder)) == Text(o.session.Document()));
}

TEST_CASE("W5 save: a changed grid or map.json stops a checked save; overwrite replaces them") {
    const auto folder = Work("editing-changed");
    const auto mapDir = folder / "map";
    auto o = OpenFor(Grid(folder), mapDir.string());
    REQUIRE(o.session.SetCell({0, 0, 0}, kCube));
    Sync(o);
    REQUIRE(SaveEditor(o.editor.files, o.session.Document(), o.preview));
    const auto savedGrid = ReadText(Grid(folder));
    const auto savedIndex = ReadText((mapDir / "map.json").string());

    // Someone else rewrites map.json: nothing is written.
    WriteText(mapDir / "map.json", savedIndex + " ");
    REQUIRE(o.session.SetCell({1, 0, 0}, kCube));
    Sync(o);
    const auto refused = SaveEditor(o.editor.files, o.session.Document(), o.preview);
    REQUIRE_FALSE(refused);
    CHECK(refused.error().code == ErrorCode::FileChanged);
    CHECK(ReadText(Grid(folder)) == savedGrid);
    CHECK(ReadText((mapDir / "map.json").string()) == savedIndex + " ");

    // The user chooses to overwrite: both are replaced, and the next checked save works.
    REQUIRE(SaveEditor(o.editor.files, o.session.Document(), o.preview, SaveMode::Overwrite));
    CHECK(ReadText(Grid(folder)) == Text(o.session.Document()));
    CHECK(ReadMap(mapDir).size() == 1);
    REQUIRE(o.session.SetCell({2, 0, 0}, kCube));
    Sync(o);
    CHECK(SaveEditor(o.editor.files, o.session.Document(), o.preview));

    // A grid file that appears after opening a new one is not overwritten either.
    const auto other = (folder / "other.voxel_grid.json").string();
    auto fresh = OpenFor(other, (folder / "other").string());
    WriteText(other, "someone else's");
    const auto stopped = SaveEditor(fresh.editor.files, o.session.Document(), o.preview);
    REQUIRE_FALSE(stopped);
    CHECK(stopped.error().code == ErrorCode::FileChanged);
    CHECK(ReadText(other) == "someone else's");
    CHECK_FALSE(std::filesystem::exists(folder / "other"));
}

TEST_CASE("W5 save: when the grid cannot be written, the map is not written either") {
    const auto folder = Work("editing-unwritable");
    WriteText(folder / "blocker", "a file, not a folder");
    auto o = OpenFor((folder / "blocker" / "map.voxel_grid.json").string(), (folder / "map").string());
    REQUIRE(o.session.SetCell({0, 0, 0}, kCube));
    Sync(o);
    const auto refused = SaveEditor(o.editor.files, o.session.Document(), o.preview);
    REQUIRE_FALSE(refused);
    CHECK(refused.error().code == ErrorCode::WriteFailed);
    CHECK_FALSE(std::filesystem::exists(folder / "map"));
}

TEST_CASE("W5 save: when the grid is written but the map is not, the next save does not see a change") {
    const auto folder = Work("editing-mapfails");
    WriteText(folder / "blocker", "a file, not a folder");
    auto o = OpenFor(Grid(folder), (folder / "blocker" / "map").string());
    REQUIRE(o.session.SetCell({0, 0, 0}, kCube));
    Sync(o);
    const auto failed = SaveEditor(o.editor.files, o.session.Document(), o.preview);
    REQUIRE_FALSE(failed);
    CHECK(failed.error().code == ErrorCode::WriteFailed);
    CHECK(ReadText(Grid(folder)) == Text(o.session.Document()));
    REQUIRE(o.editor.files.grid.known);
    std::filesystem::remove(folder / "blocker");
    REQUIRE(SaveEditor(o.editor.files, o.session.Document(), o.preview));
    CHECK(std::filesystem::exists(folder / "blocker" / "map" / "map.json"));
}

TEST_CASE("W5 save: a grid without filled cells is not saved, and nothing is written") {
    const auto folder = Work("editing-empty");
    auto o = OpenFor(Grid(folder), (folder / "map").string());
    CHECK_FALSE(o.preview.Map());
    const auto refused = SaveEditor(o.editor.files, o.session.Document(), o.preview);
    REQUIRE_FALSE(refused);
    CHECK(refused.error().code == ErrorCode::EmptyMap);
    CHECK_FALSE(std::filesystem::exists(Grid(folder)));
    CHECK_FALSE(std::filesystem::exists(folder / "map"));
    // Emptying a saved map: the save is refused and the old grid and map stay as they were, in step.
    REQUIRE(o.session.SetCell({0, 0, 0}, kCube));
    Sync(o);
    REQUIRE(SaveEditor(o.editor.files, o.session.Document(), o.preview));
    const auto grid = ReadText(Grid(folder));
    REQUIRE(o.session.SetCell({0, 0, 0}, {}));
    Sync(o);
    const auto emptied = SaveEditor(o.editor.files, o.session.Document(), o.preview);
    REQUIRE_FALSE(emptied);
    CHECK(emptied.error().code == ErrorCode::EmptyMap);
    CHECK(ReadText(Grid(folder)) == grid);
    CHECK(ReadMap(folder / "map").size() == 1);
}

TEST_CASE("W5 save: map.json's known bytes follow it even when an old region file cannot be removed") {
    const auto folder = Work("editing-staleremove");
    auto o = OpenFor(Grid(folder), (folder / "map").string());
    REQUIRE(o.session.SetCell({0, 0, 0}, kCube));
    Sync(o);
    REQUIRE(SaveEditor(o.editor.files, o.session.Document(), o.preview));
    // The old region file becomes a folder, which engine/io does not remove.
    const auto index = VM::ParseVoxelMap(ReadText((folder / "map" / "map.json").string()));
    REQUIRE(index);
    const auto old = folder / "map" / index->regions.front().file;
    std::filesystem::remove(old);
    std::filesystem::create_directories(old / "inside");
    REQUIRE(o.session.SetCell({1, 0, 0}, kCube));
    Sync(o);
    const auto failed = SaveEditor(o.editor.files, o.session.Document(), o.preview);
    REQUIRE_FALSE(failed);
    CHECK(failed.error().code == ErrorCode::WriteFailed);
    CHECK(ReadMap(folder / "map").size() == 1); // the new map is saved and reads
    // The next save sees no change of its own writes.
    std::filesystem::remove_all(old);
    REQUIRE(o.session.SetCell({2, 0, 0}, kCube));
    Sync(o);
    CHECK(SaveEditor(o.editor.files, o.session.Document(), o.preview));
}

TEST_CASE("W5 open: an existing grid is read, a broken one refused") {
    const auto folder = Work("editing-open");
    auto document = TwoBlocks();
    document.Set({4, 2, 1}, {2, 9});
    WriteText(Grid(folder), Text(document));
    auto opened = OpenEditor(Grid(folder), (folder / "map").string());
    REQUIRE(opened);
    CHECK(Text(opened->document) == Text(document));
    CHECK(opened->files.grid.known);
    CHECK_FALSE(opened->files.mapIndex.known);
    WriteText(Grid(folder), "{}");
    const auto broken = OpenEditor(Grid(folder), (folder / "map").string());
    REQUIRE_FALSE(broken);
    CHECK(broken.error().code == ErrorCode::InvalidGrid);
}

// ---- W6 and W7: what is drawn

namespace {

template <class T>
bool SameBits(const std::vector<T>& a, const std::vector<T>& b) {
    return a.size() == b.size() && (a.empty() || std::memcmp(a.data(), b.data(), a.size() * sizeof(T)) == 0);
}

void CheckSameGeometry(const VM::VoxelGeometry& drawn, const VM::VoxelGeometry& expected) {
    CHECK(SameBits(drawn.positions, expected.positions));
    CHECK(SameBits(drawn.normals, expected.normals));
    CHECK(SameBits(drawn.uvs, expected.uvs));
    CHECK(drawn.indices == expected.indices);
}

// The chunks a preview has given so far, kept as a window keeps its meshes.
using Drawn = std::map<Vec3i, VM::VoxelGeometry>;

void Take(MapPreview& preview, Drawn& drawn, std::vector<std::uint8_t>& palette) {
    auto changes = preview.TakeChanges();
    for (auto& [at, geometry] : changes.chunks) {
        if (geometry) {
            drawn.insert_or_assign(at, std::move(*geometry));
        } else {
            drawn.erase(at);
        }
    }
    if (changes.palette) palette = changes.palette->pixels;
}

} // namespace

TEST_CASE("W6 preview: what is drawn is the voxel_map Module's expansion of the saved text, chunk by chunk") {
    auto document = TwoBlocks();
    document.Set({0, 0, 0}, kCube);
    document.Set({1, 0, 0}, {2, 0});
    document.Set({0, 1, 0}, {1, 6});
    document.Set({17, 0, -3}, kCube);
    document.blocks[1].shape = 2; // a stair
    auto preview = MapPreview::Create(document);
    REQUIRE(preview);
    Drawn drawn;
    std::vector<std::uint8_t> palette;
    Take(*preview, drawn, palette);

    // The text saving writes, read back by the Module as the game reads it.
    const std::string gridText = Text(document);
    const auto text = WriteMap(*preview->Map(), AsBytes(gridText));
    REQUIRE(text);
    const auto index = VM::ParseVoxelMap(text->index);
    REQUIRE(index);
    std::size_t chunks = 0;
    for (std::size_t r = 0; r < text->regions.size(); ++r) {
        const auto region = VM::ParseVoxelRegion(text->regions[r].text, *index, index->regions[r].at);
        REQUIRE(region);
        for (const auto& chunk : region->chunks) {
            const Vec3i at{chunk.at.x, chunk.at.y, chunk.at.z};
            REQUIRE(drawn.contains(at));
            CheckSameGeometry(drawn.at(at), VM::ExpandVoxelChunk(chunk, *index));
            ++chunks;
        }
    }
    CHECK(chunks == drawn.size());
    CHECK(palette == VM::ExpandVoxelPalette(*index).pixels);
    // No cells: nothing to draw.
    auto empty = MapPreview::Create(NewGrid());
    REQUIRE(empty);
    CHECK_FALSE(empty->Map());
    CHECK(empty->TakeChanges().chunks.empty());
}

TEST_CASE("W7 preview: after every edit, undo and redo, the drawn chunks are those of a whole bake (200 sequences)") {
    voxel_map_editor::test::Random random{0x853C49E6748FEA9BULL};
    for (int round = 0; round < 200; ++round) {
        auto document = TwoBlocks();
        document.blocks.push_back({"half", 1, {10, 20, 30, 255}});
        document.blocks.push_back({"steps", 2, {1, 2, 3, 255}});
        EditSession session(document);
        auto preview = MapPreview::Create(document);
        REQUIRE(preview);
        Drawn drawn;
        std::vector<std::uint8_t> palette;
        Take(*preview, drawn, palette);
        for (int step = 0; step < 6; ++step) {
            const int action = random.Next(10);
            if (action < 6) {
                session.BeginStroke();
                const int count = 1 + random.Next(6);
                for (int i = 0; i < count; ++i) {
                    const Vec3i cell{-17 + random.Next(34), random.Next(18), -17 + random.Next(34)};
                    const Cell value = random.Next(3) == 0 ? Cell{}
                                                           : Cell{static_cast<std::uint16_t>(1 + random.Next(4)),
                                                                  static_cast<std::uint8_t>(random.Next(24))};
                    REQUIRE(session.SetCell(cell, value));
                }
                session.EndStroke();
            } else if (action < 8) {
                (void)session.Undo();
            } else if (action < 9) {
                (void)session.Redo();
            } else {
                auto block = session.Document().blocks[0];
                block.color[0] = static_cast<std::uint8_t>(random.Next(256));
                REQUIRE(session.UpdateBlock(0, block));
            }
            REQUIRE(preview->Apply(session.Document(), session.TakeChanges()));
            Take(*preview, drawn, palette);
            // Expected: a whole bake of the document now.
            auto whole = MapPreview::Create(session.Document());
            REQUIRE(whole);
            Drawn expected;
            std::vector<std::uint8_t> expectedPalette;
            Take(*whole, expected, expectedPalette);
            REQUIRE_MESSAGE(drawn.size() == expected.size(), "round " << round << " step " << step);
            for (const auto& [at, geometry] : expected) {
                REQUIRE(drawn.contains(at));
                CheckSameGeometry(drawn.at(at), geometry);
            }
            // Without a map nothing is drawn, so the palette a window still holds does not matter.
            if (whole->Map()) CHECK(palette == expectedPalette);
            CHECK(static_cast<bool>(preview->Map()) == static_cast<bool>(whole->Map()));
        }
    }
}

TEST_CASE("W7 preview: a cell on a chunk's side redraws the chunk across it") {
    // A cube at x = 16 (chunk 1); filling and emptying x = 15 (chunk 0) hides and shows its -X face.
    auto document = TwoBlocks();
    document.Set({16, 3, 3}, kCube);
    EditSession session(document);
    auto preview = MapPreview::Create(document);
    REQUIRE(preview);
    Drawn drawn;
    std::vector<std::uint8_t> palette;
    Take(*preview, drawn, palette);
    const auto across = drawn.at({1, 0, 0}).indices.size();
    for (const Cell value : {kCube, Cell{}}) {
        REQUIRE(session.SetCell({15, 3, 3}, value));
        REQUIRE(preview->Apply(session.Document(), session.TakeChanges()));
        const auto changes = preview->TakeChanges();
        REQUIRE(changes.chunks.contains({1, 0, 0}));
        REQUIRE(changes.chunks.at({1, 0, 0}));
        // Hidden: one face fewer (6 indices); shown again: as before.
        CHECK(changes.chunks.at({1, 0, 0})->indices.size() == (value.block != 0 ? across - 6 : across));
    }
}

TEST_CASE("W7 preview: a cell edit redraws only the chunks it touches, and not the palette") {
    auto document = TwoBlocks();
    document.Set({5, 5, 5}, kCube);
    document.Set({53, 2, 53}, kCube); // chunk (3, 0, 3)
    EditSession session(document);
    auto preview = MapPreview::Create(document);
    REQUIRE(preview);
    REQUIRE(preview->TakeChanges().chunks.size() == 2);
    REQUIRE(session.SetCell({6, 5, 5}, kCube)); // inside chunk (0, 0, 0), away from its sides
    REQUIRE(preview->Apply(session.Document(), session.TakeChanges()));
    const auto changes = preview->TakeChanges();
    std::vector<Vec3i> redrawn;
    for (const auto& [at, geometry] : changes.chunks) redrawn.push_back(at);
    CHECK(redrawn == std::vector<Vec3i>{{0, 0, 0}});
    CHECK_FALSE(changes.palette);
}
