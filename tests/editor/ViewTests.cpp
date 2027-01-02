// What the window stands on, without a window: the camera, the map cut at a height, which thing is under the mouse, and
// what this computer remembers.
#include "editor/foundation/Settings.hpp"
#include "editor/foundation/gui/FlyView.hpp"
#include "editor/foundation/gui/Handles.hpp"
#include "editor/level/MapShape.hpp"
#include "editor/level/Picking.hpp"

#include "TestSupport.hpp"

#include "engine/math/linear/Quaternion.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <numbers>

using namespace editor;
using namespace editor::level;
using namespace editor_tests;
namespace Gui = editor::gui;
namespace Math = GYO::Engine::Math;
namespace VoxelMap = GYO::Engine::VoxelMap;

namespace {

constexpr float kQuarter = std::numbers::pi_v<float> / 2;

bool Near(const Math::Vec3 a, const Math::Vec3 b) { return Math::Length(a - b) < 1e-3F; }

// Where the view sees a point: right, up, forward.
Math::Vec3 Seen(const Gui::FlyView& view, const Math::Vec3 point) {
    const auto rotation = TransformOf(view).rotation;
    const Math::Vec3 offset = point - view.eye;
    return {Math::Dot(offset, Math::Rotate(rotation, {1, 0, 0})), Math::Dot(offset, Math::Rotate(rotation, {0, 1, 0})),
            Math::Dot(offset, Math::Rotate(rotation, {0, 0, 1}))};
}

VoxelMap::VoxelQuad Quad(const VoxelMap::VoxelFace face, const std::int32_t y, const std::int32_t height) {
    VoxelMap::VoxelQuad quad;
    quad.face = face;
    quad.y = y;
    quad.width = 16;
    quad.height = height;
    return quad;
}

// Cells of half a metre, the chunk's foot at 7 m: its floor at 8 m, a wall from there to 11 m, a roof from 10.5 to 11 m.
struct House final {
    VoxelMap::VoxelMapDocument index;
    VoxelMap::VoxelChunkDocument chunk;
    House() {
        index.cellSize = 0.5F;
        index.origin = {0, -2, 0};
        chunk.at = {0, 1, 0};
        chunk.quads = {Quad(VoxelMap::VoxelFace::PositiveX, 32, 96), Quad(VoxelMap::VoxelFace::PositiveY, 32, 16),
                       Quad(VoxelMap::VoxelFace::NegativeY, 112, 16), Quad(VoxelMap::VoxelFace::PositiveY, 128, 16)};
        chunk.colliders = {{{0, 32, 0}, {16, 128, 16}}};
    }
    [[nodiscard]] std::vector<VoxelMap::VoxelQuad> At(const float height) const {
        const auto shown = CutChunk(chunk, CutIn(chunk, index, height));
        CHECK(shown.at == chunk.at);
        CHECK(shown.colliders.empty());
        return shown.quads;
    }
};

std::shared_ptr<const SceneObject> Extract(const int id, const std::string& at, const std::string& yaw = "0") {
    return Need(SceneObject::Read(R"({"id": )" + std::to_string(id) + R"(, "set": "extracts", "data": {"at": )" + at + R"(, "yaw": )" + yaw +
                                      R"(, "size": [4, 2, 1], "color": [0, 0, 0]}})", "test"));
}

} // namespace

TEST_CASE("the camera flies the way it looks, and turns about a point without losing it") {
    CHECK(Near(Seen({}, {1, 2, 5}), {1, 2, 5}));
    Gui::FlyView view{{1, 2, 3}, 0, 0};
    CHECK(Near(Seen(view, {1, 2, 8}), {0, 0, 5}));
    Gui::Turn(view, kQuarter, 0);
    Gui::Fly(view, {0, 0, 2});
    CHECK(Near(view.eye, {3, 2, 3})); // a quarter turn to the right looks along +X
    Gui::Fly(view, {1, 0, 0});
    CHECK(Near(view.eye, {3, 2, 2}));
    Gui::Turn(view, 0, 9);
    CHECK(view.pitch == Gui::kMaxPitch);
    Gui::FlyView lower{{0, 0, 0}, 0, 0.5F};
    Gui::Fly(lower, {0, 0, 2});
    CHECK(Near(lower.eye, {0, -2 * std::sin(0.5F), 2 * std::cos(0.5F)}));
    CHECK(Seen(view, view.eye + Math::Vec3{0, -1, 0}).z > 0.9F); // down

    view = {{1, 2, 3}, 0.4F, 0.3F};
    const Math::Vec3 point{4, 1, 9};
    const Math::Vec3 before = Seen(view, point);
    Gui::Orbit(view, point, 1.0F, 0.2F);
    CHECK(Near(Seen(view, point), before));
    CHECK_FALSE(Near(view.eye, {1, 2, 3}));

    Gui::Aim(view, point, 3, 2);
    CHECK(Near(Seen(view, point), {0, 0, 3 / std::sin(Gui::Projection().verticalFov / 2)}));
    CHECK(view.yaw == doctest::Approx(1.4F));
    Gui::Aim(view, point, 3, 0.5F); // the sides are nearer than the top
    CHECK(std::atan(0.5F * std::tan(Gui::Projection().verticalFov / 2)) == doctest::Approx(std::asin(3 / Seen(view, point).z)));
    Gui::Aim(view, point, 0.01F, 2);
    CHECK(Seen(view, point).z > 1);
}

TEST_CASE("the camera goes nearer to a point without losing it, and knows what it sees") {
    Gui::FlyView view{{1, 2, 3}, 0.4F, 0.3F};
    const Math::Vec3 point{4, 1, 9};
    const Math::Vec3 before = Seen(view, point);
    Gui::Zoom(view, point, 0.5F);
    CHECK(Near(Seen(view, point), before * 0.5F));
    Gui::Zoom(view, point, 2);
    CHECK(Near(view.eye, {1, 2, 3}));

    const float high = std::tan(Gui::Projection().verticalFov / 2);
    CHECK(Gui::Sees({}, {0, high * 9, 10}, 2));
    CHECK_FALSE(Gui::Sees({}, {0, high * 11, 10}, 2));
    CHECK(Gui::Sees({}, {high * 19, 0, 10}, 2));
    CHECK_FALSE(Gui::Sees({}, {high * 21, 0, 10}, 2));
    CHECK_FALSE(Gui::Sees({}, {0, 0, -10}, 2)); // behind
}

TEST_CASE("along an arrow the mouse is where its ray comes nearest, on the ring where it meets its plane") {
    const Math::Vec3 at{2, 1, 3};
    const auto from = [](const Math::Vec3 eye, const Math::Vec3 to) { return Math::Ray{eye, to - eye}; };
    const Math::Vec3 eye{5, 14, -3};
    CHECK(*Reach(Gui::Handle::X, at, from(eye, at + Math::Vec3{1.5F, 0, 0})) == doctest::Approx(1.5));
    CHECK(*Reach(Gui::Handle::Y, at, from(eye, at + Math::Vec3{0, -2, 0})) == doctest::Approx(-2));
    CHECK(*Reach(Gui::Handle::Z, at, from(eye, at + Math::Vec3{0, 0, 4})) == doctest::Approx(4));
    // Beside it, at the foot of the perpendicular both have.
    CHECK(*Reach(Gui::Handle::X, at, {{3, 5, 0}, {0, 0, 1}}) == doctest::Approx(1));
    CHECK_FALSE(Reach(Gui::Handle::X, at, {{0, 1, 3}, {1, 0, 0}}).has_value()); // along it
    CHECK_FALSE(Reach(Gui::Handle::X, at, from(eye, eye + (eye - at))).has_value()); // behind
    // 0 is +Z and a quarter turn +X, as a yaw is.
    CHECK(*Reach(Gui::Handle::Turn, at, from(eye, at + Math::Vec3{0, 0, 2})) == doctest::Approx(0));
    CHECK(*Reach(Gui::Handle::Turn, at, from(eye, at + Math::Vec3{3, 0, 0})) == doctest::Approx(kQuarter));
    CHECK_FALSE(Reach(Gui::Handle::Turn, at, {eye, {0, 0, 1}}).has_value());
    CHECK_FALSE(Reach(Gui::Handle::Turn, at, {eye, {0, 1, 0}}).has_value());
}

TEST_CASE("the mouse is over the handle that is nearest, up to a few pixels off its line") {
    using Gui::Handle;
    // From above: X to the right of (500, 300), Z up.
    const auto fromAbove = [](const Math::Vec3 at) { return std::optional(ImVec2{500 + at.x * 100, 300 - at.z * 100}); };
    const auto over = [&](const float x, const float y) { return Gui::Handles({}, 1, true, fromAbove).Under({x, y}); };
    CHECK(over(560, 307) == Handle::X);
    CHECK_FALSE(over(560, 309).has_value());
    CHECK(over(603, 300) == Handle::X); // past its end, the ring farther
    CHECK(over(519, 300) == Handle::X);
    CHECK_FALSE(over(500, 300).has_value()); // the middle is the thing's
    CHECK_FALSE(over(440, 300).has_value());
    CHECK(over(507, 240) == Handle::Z);
    CHECK_FALSE(over(500, 360).has_value());
    for (const ImVec2 at : {ImVec2{615, 300}, ImVec2{385, 300}, ImVec2{500, 415}, ImVec2{500, 185}, ImVec2{419, 381}}) CHECK(over(at.x, at.y) == Handle::Turn);
    CHECK_FALSE(Gui::Handles({}, 1, false, fromAbove).Under({500, 415}).has_value());
    // What of the ring is not seen is not there, and the rest is.
    const auto right = [&](const Math::Vec3 at) { return at.x >= 0 ? fromAbove(at) : std::nullopt; };
    const Gui::Handles half({}, 1, true, right);
    CHECK(half.Under({615, 300}) == Handle::Turn);
    CHECK_FALSE(half.Under({385, 300}).has_value());
    CHECK_FALSE(half.Under({0, 0}).has_value());
}

TEST_CASE("a map cut at a height shows what is below it, its walls shortened") {
    const House house;
    CHECK(house.At(kNoCut) == house.chunk.quads);
    CHECK(house.At(11.0F) == house.chunk.quads);
    const auto open = house.At(9.0F);
    REQUIRE(open.size() == 2);
    CHECK(open[0].height == 32);
    CHECK(open[1] == house.chunk.quads[1]);
    CHECK(house.At(8.0F) == std::vector{house.chunk.quads[1]}); // the floor alone
    CHECK(house.At(10.5F).size() == 2);                         // what begins there is not there
    const auto under = house.At(10.75F);
    REQUIRE(under.size() == 3);
    CHECK(under[2] == house.chunk.quads[2]);
    House ceiling;
    ceiling.chunk.quads = {house.chunk.quads[2]};
    CHECK(ceiling.At(kNoCut).size() == 1);
    CHECK(house.At(7.5F).empty());
    CHECK(house.At(-50.0F).empty());
    // Only a height that goes through the chunk is another cut.
    const auto cut = [&](const float height) { return CutIn(house.chunk, house.index, height); };
    CHECK(cut(11.0F) == cut(kNoCut));
    CHECK(cut(2.0F) == cut(7.5F));
    CHECK(cut(9.0F) != cut(9.5F));
}

TEST_CASE("above the cut no wall is in the way, and a wall that was cut is no ground") {
    // A floor to 1 m, a wall to 4 m, a roof from 4 to 5 m.
    const Solid walls({{{0, 0, 0}, {10, 1, 10}}, {{4, 1, 0}, {5, 4, 10}}, {{0, 4, 0}, {10, 5, 10}}}, std::nullopt);
    const auto down = [&](const float x, const float cut) { return walls.GroundAt({{x, 9, 5}, {0, -1, 0}}, cut); };
    REQUIRE(down(2, kNoCut).has_value());
    CHECK(down(2, kNoCut)->y == doctest::Approx(5));
    REQUIRE(down(2, 3).has_value());
    CHECK(down(2, 3)->y == doctest::Approx(1));
    REQUIRE(down(2, 4).has_value()); // cut at its underside the roof is not there
    CHECK(down(2, 4)->y == doctest::Approx(1));
    CHECK_FALSE(down(4.5F, 3).has_value());
    CHECK(walls.SolidAt({{0, 2, 5}, {1, 0, 0}}, 3) == doctest::Approx(4));
    CHECK_FALSE(walls.SolidAt({{-1, 3.5F, 5}, {1, 0, 0}}, 3).has_value());
    // Cut at a floor, that floor is still ground, and what stands on it is shown.
    REQUIRE(down(2, 1).has_value());
    CHECK(Shown({{2, 2, 5}, {1, 1, 1}, 0}, 1));
    CHECK_FALSE(Shown({{2, 2.1F, 5}, {1, 1, 1}, 0}, 1));
    // From inside the wall one sees out of it.
    CHECK(walls.SolidAt({{4.5F, 2, 5}, {0, -1, 0}}, kNoCut) == doctest::Approx(1));
    // A map's own floor is ground, and hides what is under it; not when it is above the cut.
    const Solid bare({}, 1.0F);
    CHECK(bare.SolidAt({{0, 3, 0}, {0, -1, 0}}, kNoCut) == doctest::Approx(2));
    CHECK_FALSE(bare.SolidAt({{0, 3, 0}, {0, -1, 0}}, 0).has_value());
}

TEST_CASE("under the mouse is what is seen there, the nearest first") {
    const Description description = Need(ParseDescription(ReadFile(kContract / "description.json")));
    // 4 m wide and 1 m deep; the second one turned a quarter, the third on a floor above, the fourth behind the wall.
    Scene scene;
    scene.objects = {Extract(1, "[0, 0, 8]"), Extract(2, "[1.5, 0, 4]", "1.5707963"), Extract(3, "[0, 5, 6]"), Extract(4, "[0, 0, 14]")};
    const Solid walls({{{-9, 0, 11}, {9, 9, 12}}}, std::nullopt);
    const auto at = [&](const Math::Vec3 from, const Math::Vec3 to, const float cut = kNoCut) {
        const auto boxOf = [&](const SceneObject& thing) { return BoxOf(*description.FindKind(thing.Kind()), thing.Data()); };
        return ThingsAt(scene.objects, boxOf, walls, {from, to - from}, cut);
    };
    using Ids = std::vector<std::uint64_t>;
    CHECK(at({0, 1, 0}, {0, 1, 1}) == Ids{1}); // past the side of the turned one, and not through the wall
    CHECK(at({1.5F, 1, 0}, {1.5F, 1, 1}) == Ids{2, 1});
    CHECK(at({1.5F, 1.9F, 0}, {1.5F, 1.9F, 1}) == Ids{2, 1}); // near their tops
    CHECK(at({0, 6, 0}, {0, 6, 1}) == Ids{3});
    CHECK(at({0, 6, 0}, {0, 6, 1}, 5) == Ids{3}); // on the floor at the cut
    CHECK(at({0, 6, 0}, {0, 6, 1}, 4.9F).empty());
    CHECK(at({1.5F, 1, 4}, {1.5F, 1, 5}) == Ids{1}); // from inside the turned one
}

TEST_CASE("the language, the games opened and where one was looked at are remembered") {
    const std::string user = Utf8(WorkFolder("remembered"));
    CHECK(Need(ReadSettings(user)).language == Language::Japanese);
    Settings settings;
    settings.language = Language::English;
    for (int folder = 0; folder < 12; ++folder) settings.Opened("/games/" + std::to_string(folder));
    settings.Opened("/games/5");
    settings.author = "Mika";
    REQUIRE(WriteSettings(user, settings).has_value());
    const Settings read = Need(ReadSettings(user));
    CHECK(read.language == Language::English);
    CHECK(read.author == "Mika");
    REQUIRE(read.recent.size() == Settings::kMostRecent);
    CHECK(read.recent[0] == OneSpelling("/games/5"));
    CHECK(read.recent[1] == OneSpelling("/games/11"));
    CHECK(std::ranges::count(read.recent, read.recent[0]) == 1);
    // One folder, spelled in two ways.
    Settings one;
    one.Opened(user);
    one.Opened(user + "/../" + Utf8(std::filesystem::path(user).filename()));
    CHECK(one.recent.size() == 1);
    WriteFile(user + "/settings.json", "{}");
    CHECK(ReadSettings(user).error().code == ErrorCode::InvalidFormat);

    const Workspace workspace(user, "sample", "/games/5", "/assets/5");
    CHECK_FALSE(ReadLastView(workspace).has_value());
    REQUIRE(WriteLastView(workspace, {"town", {1.25, -2, 3}, 0.5, -0.25, "/builds/one"}).has_value());
    const auto view = ReadLastView(workspace);
    REQUIRE(view.has_value());
    CHECK(view->map == "town");
    CHECK(view->eye == std::array{1.25, -2.0, 3.0});
    CHECK(view->yaw == 0.5);
    CHECK(view->pitch == -0.25);
    CHECK(view->build == "/builds/one");
    CHECK(Near(Gui::ViewOf(*view).eye, {1.25F, -2, 3}));
    LastView drawn = *view;
    drawn.terrains = {{"inn", "/made/宿.gox"}, {"town", "/made/town.gox"}};
    REQUIRE(WriteLastView(workspace, drawn).has_value());
    const auto redrawn = ReadLastView(workspace);
    REQUIRE(redrawn.has_value());
    CHECK(redrawn->terrains == drawn.terrains);
    REQUIRE(WriteLastView(workspace, {"town", {1e300, 0, 0}, 7, 9, {}}).has_value());
    const auto wild = ReadLastView(workspace);
    REQUIRE(wild.has_value());
    CHECK_FALSE(wild->build.has_value());
    const Gui::FlyView recalled = Gui::ViewOf(*wild); // what a hand may have written is still a camera
    CHECK(std::isfinite(recalled.eye.x));
    CHECK(std::abs(recalled.pitch) <= Gui::kMaxPitch);
    CHECK(recalled.yaw == doctest::Approx(7 - 2 * std::numbers::pi));
    CHECK_FALSE(ReadLastView(Workspace(user, "sample", "/elsewhere/5", "/assets/5")).has_value());
    const std::string file = workspace.Folder() + "/view.json";
    for (const std::string text : {R"("map": "town")", R"("eye": [1, 2, 3])"}) { // one without the other
        WriteFile(file, R"({"schema": "gyo.editor_view", "version": 1, "yaw": 0, "pitch": 0, )" + text + "}");
        CHECK_FALSE(ReadLastView(workspace).has_value());
    }
    WriteFile(file, "not json");
    CHECK_FALSE(ReadLastView(workspace).has_value());
    std::filesystem::remove(file);
    std::filesystem::create_directory(file); // it cannot be read
    CHECK_FALSE(ReadLastView(workspace).has_value());
}
