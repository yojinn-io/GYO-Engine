// The editor's window without a backend: its Product with no sdl_* unit. The mouse and the keys come as a backend sends
// them; what is drawn is read from the render World's commands.
#include "EditorWindow.hpp"

#include "TownMap.hpp"

#include "AssertTestSupport.hpp"
#include "editor/foundation/gui/Fields.hpp"
#include "editor/foundation/gui/Look.hpp"
#include "engine/camera/Camera.hpp"
#include "engine/input/Input.hpp"
#include "engine/input/InputModule.hpp"
#include "engine/orchestration/Orchestration.hpp"
#include "engine/orchestration/RegisteredUnits.hpp"
#include "engine/render/RenderCommands.hpp"
#include "engine/render/RenderTargets.hpp"
#include "engine/render_world/RenderWorldModule.hpp"
#include "plugins/world_imgui/WorldImguiPlugin.hpp"

#include <imgui_internal.h>

#include <algorithm>
#include <numbers>
#include <utility>
#include <variant>
#include <vector>

using namespace editor;
using namespace editor_tests;
namespace fs = std::filesystem;

namespace {

namespace C = GYO::Engine::Camera;
namespace Gui = editor::gui;
namespace I = GYO::Engine::Input;
namespace K = GYO::Kernel;
namespace Math = GYO::Engine::Math;
namespace O = GYO::Engine::Orchestration;
namespace R = GYO::Engine::Render;
namespace RW = GYO::Engine::RenderWorld;
namespace W = GYO::Engine::Window;
using I::ButtonState;
using I::KeyCode;
using I::MouseButton;

using Event = std::variant<I::CursorMoved, I::MouseButtonInput, I::MouseWheel, I::KeyboardInput, I::TextCommitted>;

std::vector<Event> eventsToSend;
std::size_t piecesDrawn = 0; // in the last frame, into the map's picture
std::string said;            // in the last frame, by the window's widgets
// A widget by the part of the window it is in, and its name after those it is under.
using Widget = std::vector<std::string>;
Widget toPress; // as the keyboard would
ImGuiContext* context = nullptr; // the window's; it is the current one while its frame is made

const ImGuiWindow& PartOf(const Widget& widget) {
    const auto& windows = context->Windows;
    const auto part = std::find_if(windows.begin(), windows.end(), [&](const ImGuiWindow* window) {
        const std::string_view name = window->Name;
        return window->WasActive && (name == widget.front() || name.find("/" + widget.front() + "_") != std::string_view::npos);
    });
    REQUIRE(part != windows.end());
    return **part;
}

ImGuiID IdOf(const Widget& widget) {
    ImGuiID id = PartOf(widget).ID;
    for (std::size_t i = 1; i < widget.size(); ++i) id = ImHashStr(widget[i].c_str(), 0, id);
    return id;
}

K::SystemResult SendEvents(K::MessageWriter<I::CursorMoved> moved, K::MessageWriter<I::MouseButtonInput> button,
                           K::MessageWriter<I::MouseWheel> wheel, K::MessageWriter<I::KeyboardInput> key,
                           K::MessageWriter<I::TextCommitted> text) {
    for (const Event& event : std::exchange(eventsToSend, {})) {
        if (const auto* a = std::get_if<I::CursorMoved>(&event)) moved.Send(*a);
        if (const auto* b = std::get_if<I::MouseButtonInput>(&event)) button.Send(*b);
        if (const auto* c = std::get_if<I::MouseWheel>(&event)) wheel.Send(*c);
        if (const auto* d = std::get_if<I::KeyboardInput>(&event)) key.Send(*d);
        if (const auto* e = std::get_if<I::TextCommitted>(&event)) text.Send(*e);
    }
    return {};
}

K::SystemResult BeforeWindow() {
    context = ImGui::GetCurrentContext();
    if (const auto press = std::exchange(toPress, {}); !press.empty()) ImGui::ActivateItemByID(IdOf(press));
    ImGui::LogToBuffer(0);
    return {};
}

K::SystemResult AfterWindow() {
    said = ImGui::GetCurrentContext()->LogBuffer.c_str();
    ImGui::LogFinish();
    return {};
}

std::vector<R::Instance3D> pieces;

K::SystemResult Record(K::Res<R::RenderCommands> commands) {
    piecesDrawn = 0;
    pieces.clear();
    for (const R::RenderPass& any : commands->passes) {
        if (const auto* pass = std::get_if<R::Pass3D>(&any); pass != nullptr && pass->target) {
            for (const R::Draw3D& draw : pass->draws) piecesDrawn += draw.instanceCount;
            pieces.insert(pieces.end(), pass->instances.begin(), pass->instances.end());
        }
    }
    return {};
}

std::vector<R::Mesh3d> meshes;

K::SystemResult RecordMeshes(K::Query<K::Read<R::Mesh3d>> all) {
    meshes.clear();
    all.ForEach([](K::EntityId, const R::Mesh3d& mesh) { meshes.push_back(mesh); });
    return {};
}

K::SystemOptions At(std::string name, const std::string_view stage, std::vector<K::OrderTarget> before = {},
                    std::vector<K::OrderTarget> after = {}) {
    K::SystemOptions options;
    options.name = std::move(name);
    K::Mount mount;
    mount.schedule = std::string(O::DefaultSchedules::frame);
    mount.stage = std::string(stage);
    mount.before = std::move(before);
    mount.after = std::move(after);
    options.mounts.push_back(std::move(mount));
    return options;
}

std::unique_ptr<O::Product> Build(const app::EditorPaths& paths) {
    O::ProductDescription description = app::DescribeEditor(paths, false);
    REQUIRE(description.worlds.size() == 2);
    // No imgui.ini from a test.
    GYO::Plugins::WorldImgui::WorldImguiOptions imgui;
    imgui.settingsDirectory.reset();
    imgui.settingsApplication.clear();
    description.worlds[0].options.Set(std::move(imgui));
    description.worlds[0].build = [build = description.worlds[0].build](O::WorldSetup& setup) {
        build(setup);
        setup.Registrar().AddSystem<&SendEvents>(At("TestSendEvents", O::DefaultSchedules::preUpdate, {I::InputSet{}}));
        setup.Registrar().AddSystem<&BeforeWindow>(At("TestBeforeWindow", O::DefaultSchedules::update, {level::gui::WindowSystem{}}));
        setup.Registrar().AddSystem<&RecordMeshes>(At("TestRecordMeshes", O::DefaultSchedules::preUpdate));
        setup.Registrar().AddSystem<&AfterWindow>(At("TestAfterWindow", O::DefaultSchedules::update, {}, {level::gui::WindowSystem{}}));
    };
    description.worlds[1].build = [](O::WorldSetup& setup) {
        setup.Registrar().AddSystem<&Record>(At("TestRecord", RW::kSubmitStage));
    };
    auto product = Need(O::Product::Build(std::move(description), O::MakeRegisteredUnits()));
    product->World("Document").GetWorld().ResourceMut<C::CameraTargetSizes>()->Set(C::kMainTarget, C::TargetSize{{1440, 900}, 1.0F});
    return product;
}

// An open window, and one who uses it.
class User final {
public:
    explicit User(const fs::path& root, const std::string& game = {}) : product_(Build({Utf8(root / "user"), game})) {}

    void Frames(const int count) {
        const GYO::Test::ScopedAssertionHandler scope;
        for (int i = 0; i < count; ++i) {
            const auto ran = product_->RunFrame();
            REQUIRE_MESSAGE(ran.has_value(), (ran ? std::string() : GYO::Engine::Base::Describe(ran.error())));
        }
    }
    // Until what was asked is drawn.
    void Settle() { Frames(5); }

    K::World& World() { return product_->World("Document").GetWorld(); }
    app::EditorWindow& Window() { return *World().ResourceMut<app::EditorState>()->window; }
    level::gui::LevelWindow& Map() {
        REQUIRE(Window().Map() != nullptr);
        return *Window().Map();
    }

    // From the middle of the map's picture.
    void MoveTo(const float right, const float down) {
        const ImVec2 middle = Map().MiddleOfView();
        at_ = {middle.x + right, middle.y + down};
        Send(I::CursorMoved{at_});
    }
    void Press(const MouseButton button) { Send(I::MouseButtonInput{button, ButtonState::Pressed, at_}); }
    void Release(const MouseButton button) { Send(I::MouseButtonInput{button, ButtonState::Released, at_}); }
    void Click() {
        Press(MouseButton::Left);
        Release(MouseButton::Left);
        // The next click is one of its own, not the second of a double click.
        Frames(2);
    }
    void Drag(const MouseButton button, const float right, const float down) {
        MoveTo(0, 0);
        Press(button);
        MoveTo(right, down);
        Release(button);
    }
    void Wheel(const float lines) { Send(I::MouseWheel{{0, lines}}); }
    void Key(const KeyCode key, const ButtonState state) {
        I::KeyboardInput input;
        input.keyCode = key;
        input.state = state;
        if (key == KeyCode::ShiftLeft && state == ButtonState::Pressed) input.modifiers.Add(I::KeyModifier::Shift);
        if (key == KeyCode::AltLeft && state == ButtonState::Pressed) input.modifiers.Add(I::KeyModifier::Alt);
        Send(input);
    }
    void Tap(const KeyCode key) {
        Key(key, ButtonState::Pressed);
        Key(key, ButtonState::Released);
    }
    void Activate(Widget widget) {
        toPress = std::move(widget);
        Frames(3);
    }
    void Type(std::string text) { Send(I::TextCommitted{std::move(text)}); }

private:
    void Send(Event event) {
        eventsToSend.push_back(std::move(event));
        Frames(2);
    }

    std::unique_ptr<O::Product> product_;
    Math::Vec2 at_{};
};

// Where the window draws in this color.
std::vector<ImVec2> Drawn(const ImU32 color) {
    std::vector<ImVec2> all;
    for (const ImGuiWindow* window : context->Windows) {
        if (!window->WasActive) continue;
        for (const ImDrawVert& one : window->DrawList->VtxBuffer) {
            if (one.col == color) all.push_back(one.pos);
        }
    }
    return all;
}

bool Says(const std::string_view text) { return said.find(text) != std::string::npos; }

// How far off the middle of the view a point is, as the sine of the angle.
float OffMiddle(const Gui::FlyView& view, const Math::Vec3 point) {
    const Math::Vec3 ahead = Math::Rotate(TransformOf(view).rotation, {0, 0, 1});
    const Math::Vec3 way = point - view.eye;
    return Math::Length(Math::Cross(ahead, way)) / Math::Length(way);
}

constexpr Math::Vec3 kChest801{2, 1.3F, 3};
// The chunk of the ground, three things with their arrows, and a person of two blocks; the fourth thing's kind is unknown.
constexpr std::size_t kAll = 9;

} // namespace

TEST_CASE("a game's first map is shown with all that is in it, after a frame that says it is read") {
    const auto root = MakeTown("window-open");
    // The same map with more ground beside it, and nothing on it.
    const auto maps = ContentFolder(root) / "maps";
    const std::string region = ReadFile(maps / "town/regions/r_0_0.json");
    const std::string wide = region.substr(0, region.rfind("]}")) + R"(, {"at": [1, 0, 0], "quads": [[0, 16, 0, 2, 256, 256, 0]], "colliders": []}]})";
    std::string index = ReadFile(maps / "town/map.json");
    index.replace(index.find(Digest(region)), Digest(region).size(), Digest(wide));
    const std::string bounds = R"("max": [0, 0, 0])";
    index.replace(index.find(bounds), bounds.size(), R"("max": [1, 0, 0])");
    WriteFile(maps / "wide/regions/r_0_0.json", wide);
    WriteFile(maps / "wide/map.json", index);
    WriteFile(ContentFolder(root) / "asset_catalog.json", R"({"version": 1, "assets": [
        {"id": "sample.map.town", "type": "voxel_map", "path": "maps/town/map.json"},
        {"id": "sample.map.wide", "type": "voxel_map", "path": "maps/wide/map.json"}]})");
    WriteFile(maps / "arenas.json", R"({"version": 1, "arenas": ["bare.json", "town.json", "wide.json"]})");
    WriteFile(maps / "bare.json", R"({"id": "bare", "map": "sample.map.town", "width": 16, "depth": 16})"); // nothing can be put in it
    WriteFile(maps / "wide.json", R"({"id": "wide", "map": "sample.map.wide", "scene": "scenes/wide.json", "width": 32, "depth": 16})");
    WriteFile(ContentFolder(root) / "scenes/wide.json", "{\"version\": 1, \"objects\": []}\n");
    User user(root, ProjectFolder(root));
    user.Frames(1);
    CHECK(user.Window().Map() == nullptr);
    user.Settle();
    CHECK(user.Map().Document().Map().id == "town");
    CHECK(piecesDrawn == kAll);

    user.Window().OpenMap("nowhere");
    user.Settle();
    CHECK(user.Window().Map() == nullptr);
    CHECK(piecesDrawn == 0);
    user.Window().OpenMap("wide");
    user.Settle();
    // Two chunks and the person.
    CHECK(piecesDrawn == 4);
    // Opening the list of the maps opens none of them.
    user.Activate({"list", "##map"});
    for (int frame = 0; frame < 5; ++frame) {
        user.Frames(1);
        CHECK(user.Map().Document().Map().id == "wide");
    }
    user.Activate({"##Combo_00", "town"});
    user.Settle();
    CHECK(user.Map().Document().Map().id == "town");
    CHECK(piecesDrawn == kAll);
    user.Window().OpenMap("wide");
    user.Settle();
    user.Window().OpenGame(ProjectFolder(root));
    user.Settle();
    CHECK(user.Map().Document().Map().id == "wide");
}

TEST_CASE("each thing is drawn where it is with an arrow from its front, and the person stands on the ground") {
    const auto root = MakeTown("window-pieces");
    User user(root, ProjectFolder(root));
    user.Settle();
    const auto parts = [](const R::Color8 color) {
        std::vector<Math::Matrix4> found;
        for (const R::Instance3D& piece : pieces) {
            if (piece.color.r == color.r && piece.color.g == color.g && piece.color.b == color.b) found.push_back(piece.world);
        }
        return found;
    };
    const auto isAt = [](const Math::Vec3 at) {
        return [at](const Math::Matrix4& world) { return Math::Length(Math::TransformPoint(world, {}) - at) < 1e-3F; };
    };
    const auto chests = parts({115, 82, 46, 255});
    CHECK(chests.size() == 2);
    CHECK(std::ranges::any_of(chests, isAt(kChest801)));
    CHECK(std::ranges::any_of(parts({250, 250, 250, 255}), isAt({2, 1.02F, 3.3F})));
    const auto body = parts({70, 105, 165, 255});
    const auto head = parts({225, 185, 155, 255});
    REQUIRE(body.size() == 1);
    REQUIRE(head.size() == 1);
    CHECK(Math::TransformPoint(body.front(), {0, -0.5F, 0}).y == doctest::Approx(1));
    CHECK(Math::TransformPoint(body.front(), {0, 0.5F, 0}).y == doctest::Approx(Math::TransformPoint(head.front(), {0, -0.5F, 0}).y));
    CHECK(Math::TransformPoint(head.front(), {0, 0.5F, 0}).y == doctest::Approx(2.8));
    // A thing is a box: six sides of 1 by 1 that look outward, those of one axis in one shade.
    const auto chest = std::ranges::find_if(meshes, [](const R::Mesh3d& one) { return one.color.r == 115 && one.color.g == 82; });
    REQUIRE(chest != meshes.end());
    const auto& mesh = std::get<std::shared_ptr<const GYO::Engine::Model::ModelData>>(chest->model)->meshes.front();
    float area = 0;
    for (std::size_t i = 0; i + 2 < mesh.indices.size(); i += 3) {
        const std::array corners{mesh.indices[i], mesh.indices[i + 1], mesh.indices[i + 2]};
        REQUIRE(std::ranges::all_of(corners, [&](const std::uint32_t corner) { return corner < mesh.positions.size(); }));
        const Math::Vec3 a = mesh.positions[corners[0]];
        const Math::Vec3 across = Math::Cross(mesh.positions[corners[1]] - a, mesh.positions[corners[2]] - a);
        const Math::Vec3 normal = mesh.normals[corners[0]];
        CHECK(Math::Length(across) == doctest::Approx(std::abs(Math::Dot(across, normal))));
        CHECK(Math::Dot(a, normal) == doctest::Approx(0.5));
        CHECK(mesh.uvs[corners[0]].x == doctest::Approx(normal.x != 0 ? 1.0 / 6 : normal.y != 0 ? 0.5 : 5.0 / 6));
        area += Math::Length(across) / 2;
    }
    CHECK(area == doctest::Approx(6));
}

TEST_CASE("a map without a ground of its own is drawn with its floor, at its height") {
    const auto root = MakeTown("window-floor");
    WriteFile(ContentFolder(root) / "maps/town.json",
              R"({"id": "town", "map": "sample.map.town", "scene": "scenes/town.json", "width": 16, "depth": 16, "floor": 2.5})");
    User user(root, ProjectFolder(root));
    user.Settle();
    CHECK(piecesDrawn == kAll + 1);
    CHECK(std::ranges::any_of(pieces, [](const R::Instance3D& piece) {
        const Math::Vec3 low = Math::TransformPoint(piece.world, {-0.5F, 0.5F, -0.5F});
        const Math::Vec3 high = Math::TransformPoint(piece.world, {0.5F, 0.5F, 0.5F});
        return std::abs(low.y - 2.5F) < 1e-4F && std::abs(high.x - low.x - 16) < 1e-3F && std::abs(high.z - low.z - 16) < 1e-3F;
    }));
}

// The game does not answer while it is there.
fs::path WaitOf(const fs::path& root) {
    return fs::path(Workspace(Utf8(root / "user"), "object_fps_pvp", Need(OpenProject(ProjectFolder(root))).folder).Folder()) / "given_wait";
}


TEST_CASE("a folder that is no game offers the one above it, and what was open stays open") {
    const auto root = MakeTown("window-above");
    const std::string inside = Utf8(root / "games/object_fps_pvp/editor");
    User user(root, inside);
    user.Settle();
    CHECK(user.Window().Game() == nullptr);
    REQUIRE(user.Window().Found().has_value());
    user.Window().OpenGame(std::string(user.Window().Found()->folder));
    user.Settle();
    CHECK(user.Map().Document().Map().id == "town");
    CHECK_FALSE(user.Window().Found().has_value());
    user.Window().OpenGame(Utf8(root / "user"));
    user.Settle();
    CHECK_FALSE(user.Window().Found().has_value());
    CHECK(user.Map().Document().Map().id == "town");
    CHECK(Says("前に開いたゲーム"));
    user.Activate({"start", "##" + user.Window().Game()->folder});
    user.Settle();
    CHECK_FALSE(Says("前に開いたゲーム"));
}

TEST_CASE("the game's menu opens another game when that is chosen, not when it is shown") {
    const auto root = MakeTown("window-menu");
    const auto other = MakeTown("window-menu-other");
    User user(root, ProjectFolder(root));
    user.Settle();
    const std::string first = user.Window().Game()->folder;
    user.Window().OpenGame(ProjectFolder(other));
    user.Settle();
    const std::string second = user.Window().Game()->folder;
    REQUIRE(first != second);
    user.Activate({"bar", "##game"});
    user.Settle();
    CHECK(Says(first));
    CHECK(user.Window().Game()->folder == second);
    user.Activate({"##Combo_00", first});
    user.Settle();
    CHECK(user.Window().Game()->folder == first);
}

TEST_CASE("a click takes the nearest thing under it, the next at the same point the one behind, and the last begins again") {
    const auto root = MakeTown("window-pick");
    User user(root, ProjectFolder(root));
    user.Settle();
    // One chest behind the other, seen from the south.
    LastView south;
    south.map = "town";
    south.eye = {2, 1.3, -2};
    user.Map().LookFrom(south);
    user.MoveTo(0, 0);
    user.Click();
    CHECK(user.Map().Chosen() == 801);
    user.Click();
    CHECK(user.Map().Chosen() == 803);
    user.Click();
    CHECK(user.Map().Chosen() == 801);
    user.MoveTo(20, 0);
    user.Click();
    CHECK(user.Map().Chosen() == 801);
    user.MoveTo(0, -200);
    user.Click();
    CHECK_FALSE(user.Map().Chosen().has_value());
    user.Map().Choose(12345); // there is none
    CHECK_FALSE(user.Map().Chosen().has_value());
}

TEST_CASE("the chosen thing has a frame of its edges where it is seen") {
    const auto root = MakeTown("window-frame");
    User user(root, ProjectFolder(root));
    user.Settle();
    const auto frameFrom = [&](const std::array<double, 3> eye) {
        LastView from;
        from.map = "town";
        from.eye = eye;
        user.Map().LookFrom(from);
        user.Settle();
        return Drawn(Gui::color::kChosen);
    };
    CHECK(frameFrom({0, 1.3, -2}).empty());
    user.Map().Choose(801);
    const auto whole = frameFrom({0, 1.3, -2}); // it is to the right
    CHECK(whole.size() % 12 == 0);
    CHECK(whole.size() >= 48);
    CHECK(std::ranges::all_of(whole, [&](const ImVec2 at) { return at.x > user.Map().MiddleOfView().x; }));
    // From inside it, the four edges of the side ahead.
    CHECK(frameFrom({2, 1.3, 3}).size() * 3 == whole.size());
}

TEST_CASE("the keys and the mouse move the eye as the hints say") {
    const auto root = MakeTown("window-fly");
    User user(root, ProjectFolder(root));
    user.Settle();
    user.MoveTo(0, 0);
    const auto view = [&] { return user.Map().View(); };

    user.Map().Choose(801);
    CHECK(OffMiddle(view(), kChest801) > 0.1F);
    user.Tap(KeyCode::F);
    CHECK(OffMiddle(view(), kChest801) < 1e-3F);
    CHECK(Math::Length(view().eye - kChest801) > 2); // with what is around it

    auto before = view();
    user.Drag(MouseButton::Middle, 120, 30);
    CHECK(std::abs(view().yaw - before.yaw) > 0.1F);
    CHECK(OffMiddle(view(), kChest801) < 1e-3F);

    before = view();
    user.MoveTo(0, 0);
    user.Wheel(1);
    CHECK(Math::Length(view().eye - kChest801) < Math::Length(before.eye - kChest801) - 0.1F);

    before = view();
    user.Key(KeyCode::W, ButtonState::Pressed);
    CHECK(Math::Length(view().eye - before.eye) == 0);
    user.Press(MouseButton::Right);
    user.Frames(3);
    CHECK(Math::Dot(view().eye - before.eye, Math::Rotate(TransformOf(before).rotation, {0, 0, 1})) > 0);
    user.Key(KeyCode::W, ButtonState::Released);
    before = view();
    user.MoveTo(50, 0);
    CHECK(view().yaw > before.yaw);
    CHECK(Math::Length(view().eye - before.eye) == 0);
    user.Release(MouseButton::Right);

    user.Key(KeyCode::ShiftLeft, ButtonState::Pressed);
    before = view();
    user.Drag(MouseButton::Middle, 50, 0);
    CHECK(view().yaw == before.yaw);
    CHECK(Math::Dot(view().eye - before.eye, Math::Rotate(TransformOf(before).rotation, {1, 0, 0})) < 0);
    // What was under the mouse is still.
    LastView distant;
    distant.map = "town";
    distant.eye = {2, 1.3, -20};
    user.Map().LookFrom(distant);
    user.Drag(MouseButton::Middle, 200, 0);
    user.Key(KeyCode::ShiftLeft, ButtonState::Released);
    user.Click();
    CHECK(user.Map().Chosen() == 801);

    // Without a middle button.
    user.Key(KeyCode::AltLeft, ButtonState::Pressed);
    user.Map().AimAtChosen();
    before = view();
    user.Drag(MouseButton::Left, 80, 0);
    CHECK(std::abs(view().yaw - before.yaw) > 0.1F);
    CHECK(OffMiddle(view(), kChest801) < 1e-3F);
    CHECK(user.Map().Chosen() == 801);
    user.Key(KeyCode::AltLeft, ButtonState::Released);

    // A key while a menu is open is not the view's.
    user.Activate({"bar", "##game"});
    user.Tap(KeyCode::Escape);
    CHECK(user.Map().Chosen() == 801);
    user.MoveTo(0, 0);
    user.Click();
    user.Map().Choose(801);
    user.Tap(KeyCode::Escape);
    CHECK_FALSE(user.Map().Chosen().has_value());

    // Toward the sky, where nothing is.
    LastView sky;
    sky.map = "town";
    sky.eye = {2, 5, 2};
    sky.pitch = -1.2;
    user.Map().LookFrom(sky);
    user.MoveTo(0, 0);
    before = view();
    user.Wheel(1);
    CHECK(Math::Length(view().eye - before.eye) > 0.1F);
    CHECK(Math::Length(view().eye - before.eye) < 3);
}

TEST_CASE("the picture stays while the view's size changes") {
    const auto root = MakeTown("window-size");
    User user(root, ProjectFolder(root));
    user.Settle();
    const auto shown = [&] { return *user.World().ResourceMut<level::gui::Picture>()->Target(); };
    const auto first = shown();
    for (int more = 1; more < 5; ++more) {
        user.World().ResourceMut<C::CameraTargetSizes>()->Set(C::kMainTarget, C::TargetSize{{1440 + 20 * more, 900}, 1.0F});
        // What the frame's window shows is still there when it is drawn.
        const auto inWindow = shown();
        user.Frames(1);
        CHECK(user.World().ResourceMut<R::RenderTargets>()->Find(inWindow) != nullptr);
    }
    CHECK_FALSE(shown() == first);
    user.Settle();
    CHECK(user.World().ResourceMut<R::RenderTargets>()->Find(first) == nullptr);
    CHECK(piecesDrawn == kAll);
}

TEST_CASE("the list finds a thing in either language, and choosing in it is choosing") {
    const auto root = MakeTown("window-list");
    User user(root, ProjectFolder(root));
    user.Settle();
    user.Map().Choose(804);
    user.Map().CutAt(0); // no names in the view
    user.Settle();
    CHECK(Says("宝箱"));
    CHECK(Says("portals")); // only the scene has it
    CHECK(Says("804"));
    const auto eye = user.Map().View().eye;
    user.Activate({"list", "##filter"});
    user.Tap(KeyCode::F);
    user.Type("chest");
    user.Settle();
    CHECK(Math::Length(user.Map().View().eye - eye) == 0);
    CHECK(Says("宝箱 801"));
    CHECK(Says("宝箱 803"));
    CHECK_FALSE(Says("portals"));
    user.Activate({"list", "###chests", "###803"});
    CHECK(user.Map().Chosen() == 803);
}

TEST_CASE("a thing chosen in the view is brought into the list once, and the list can be moved on") {
    const auto root = MakeTown("window-long-list");
    std::string scene = kScene;
    const std::string last = "{\"id\": 804,";
    for (int id = 1001; id < 1061; ++id) {
        scene.insert(scene.find(last), "{\"id\": " + std::to_string(id) + R"(, "set": "chests", "data": {"at": [2.0, 1.0, 5.0], "yaw": 0.0, "size": [1.0, 0.6, 0.6], "color": [0.45, 0.32, 0.18], "slots": 6, "table": "rare"}},
    )");
    }
    WriteFile(ContentFolder(root) / kPath, scene);
    User user(root, ProjectFolder(root));
    user.Settle();
    const auto scrolled = [] { return PartOf({"list"}).Scroll.y; };
    CHECK(scrolled() == 0);
    user.Map().Choose(1060);
    user.Settle();
    CHECK_FALSE(Says("    撤離地点 804")); // the other kinds stay shut
    const float there = scrolled();
    CHECK(there > 500);
    user.MoveTo(-600, 0);
    user.Wheel(3);
    user.Settle();
    CHECK(scrolled() < there);
}

TEST_CASE("the properties show what a thing has, what the description does not know, and what is wrong where it is") {
    const auto root = MakeTown("window-fields");
    std::string scene = kScene;
    scene.replace(scene.find("\"slots\": 12"), 11, "\"slots\": 99");
    const std::string last = "{\"id\": 804,";
    scene.insert(scene.find(last), R"({"id": 1, "set": "doors", "data": {"hinge": [12.0, 1.0, 9.0], "yaw": 0.0, "width": 1.0, "height": 2.1, "thickness": 0.1, "swing": 1.5, "open": false, "color": [0.4, 0.3, 0.2]}},
    )");
    scene.insert(scene.find(last), R"({"id": 201, "set": "pickups", "data": {"at": [9.0, 1.0, 9.0], "yaw": 0.0, "content": {}, "respawn": {"seconds": 0}}},
    )");
    scene.insert(scene.find(last), R"({"id": 202, "set": "pickups", "data": {"at": [10.0, 1.0, 9.0], "yaw": 0.0, "content": {}}},
    )");
    WriteFile(ContentFolder(root) / kPath, scene);
    User user(root, ProjectFolder(root));
    user.Settle();
    CHECK_FALSE(Says("24 以下にしてください"));
    CHECK(Says("問題 2"));
    CHECK(Says("保存済み"));
    CHECK_FALSE(Drawn(Gui::color::kError).empty());
    CHECK(Drawn(Gui::color::kWarning).empty());
    user.Map().Choose(801);
    user.Settle();
    CHECK(Says("1 × 0.6 × 0.6"));
    CHECK(Drawn(Gui::color::kWarning).empty());
    // What a field is for, under the mouse.
    const std::string_view help = "空なら、ルールの距離を使います";
    CHECK_FALSE(Says(help));
    context->Style.HoverStationaryDelay = context->Style.HoverDelayShort = 0;
    for (float down = -380; down < 380 && !Says(help); down += 16) user.MoveTo(420, down);
    CHECK(Says(help));
    user.MoveTo(0, 0);
    CHECK(Says("ドロップ表"));
    CHECK(Says("later"));
    CHECK(Says("24 以下にしてください"));
    user.Map().Choose(201);
    user.Settle();
    CHECK(Says("何秒後"));
    CHECK(Says("0 より大きくしてください"));
    user.Map().Choose(202);
    user.Settle();
    CHECK(Says("なし"));
    // A value is beside its label, and under one that is too long for that.
    user.Map().Choose(1);
    user.Settle();
    const auto apart = [&](const std::string_view label, const std::string_view value) {
        const std::size_t from = said.find(label);
        REQUIRE(from != std::string::npos);
        return std::string_view(said).substr(from, said.find(value, from) - from).find('\n') != std::string_view::npos;
    };
    CHECK_FALSE(apart("厚さ", "0.1"));
    CHECK(apart("最初から開いている", "いいえ"));
    user.Map().Choose(990);
    user.Settle();
    CHECK(Says("説明ファイルにない種類です"));
    CHECK(Says("null"));
    CHECK_FALSE(Says("寄る")); // it has no place to go to
}

TEST_CASE("why no map opens is said") {
    const auto root = MakeTown("window-catalog");
    WriteFile(ContentFolder(root) / "asset_catalog.json", "{");
    User user(root, ProjectFolder(root));
    user.Settle();
    CHECK(user.Window().Map() == nullptr);
    CHECK(Says("マップ「town」を開けません"));
    CHECK(Says("素材の一覧（カタログ）を読めません"));
    CHECK(Says("問題 "));
    // In the language of now.
    user.Window().Speak(Language::English);
    user.Settle();
    CHECK(Says("The map \"town\" cannot be opened"));
}

TEST_CASE("the answer to the folder's window opens a game, or is said wherever the editor is then") {
    const auto root = MakeTown("window-folder");
    User user(root);
    user.Settle();
    const auto ask = [&] { user.Activate({"start", "フォルダーを選ぶ…"}); };
    const auto answer = [&](const std::uint64_t tag, const W::FileDialogOutcome outcome, const std::string& path) {
        W::FileDialogResult result;
        result.tag = tag;
        result.outcome = outcome;
        result.path = path;
        user.Window().Answer(result);
        user.Settle();
    };
    ask();
    CHECK(Says("フォルダーを選ぶ窓が開いています"));
    answer(1, W::FileDialogOutcome::Cancelled, {});
    CHECK_FALSE(Says("フォルダーを選ぶ窓が開いています"));
    CHECK(user.Window().Game() == nullptr);
    ask();
    user.Window().OpenGame(ProjectFolder(root));
    user.Settle();
    CHECK(Says("フォルダーを選ぶ窓が開いています"));
    answer(2, W::FileDialogOutcome::Failed, {});
    CHECK(Says("フォルダーを選ぶ窓を開けません"));
    user.Window().OpenGame(ProjectFolder(root));
    user.Settle();
    CHECK_FALSE(Says("フォルダーを選ぶ窓を開けません"));
    // Another way of the system's may still answer.
    answer(2, W::FileDialogOutcome::Chosen, Utf8(root / "user"));
    CHECK(Says("ゲームの説明ファイルがありません"));
    CHECK_FALSE(Says("フォルダーを選ぶ窓を開けません"));
}

TEST_CASE("settings that cannot be read are said, and put aside before others are written") {
    const auto root = MakeTown("window-settings");
    const std::string newer = R"({"schema": "gyo.editor_settings", "version": 2})";
    WriteFile(root / "user/settings.json", newer);
    {
        User user(root, ProjectFolder(root));
        user.Window().Speak(Language::English);
        user.Settle();
        CHECK(Says("Trouble with this computer's settings"));
        user.Window().OpenGame(Utf8(root / "user"));
        user.Settle();
        CHECK(Says("settings.unread.json"));
    }
    CHECK(ReadFile(root / "user/settings.unread.json") == newer);
    CHECK(User(root).Window().Spoken() == Language::English);
    // Not put aside, they stay as they are.
    fs::remove(root / "user/settings.unread.json");
    fs::create_directories(root / "user/settings.unread.json/in the way");
    WriteFile(root / "user/settings.json", newer);
    User user(root, ProjectFolder(root));
    user.Settle();
    CHECK(Says("設定に問題があります"));
    CHECK(ReadFile(root / "user/settings.json") == newer);
}

TEST_CASE("a name is over what is near and not behind a wall, the nearer one's where two meet, and the chosen one's always") {
    const auto root = MakeTown("window-labels");
    User user(root, ProjectFolder(root));
    user.Settle();
    const auto lookFrom = [&](const std::array<double, 3> eye, const double yaw) {
        LastView from;
        from.map = "town";
        from.eye = eye;
        from.yaw = yaw;
        user.Map().LookFrom(from);
        user.Settle();
    };
    lookFrom({2, 1.3, -2}, 0);
    CHECK(Says("{ 宝箱 801 }"));
    CHECK_FALSE(Says("{ 宝箱 803 }"));
    user.Map().Choose(803);
    user.Settle();
    CHECK(Says("{ 宝箱 803 }"));
    CHECK_FALSE(Says("{ 宝箱 801 }"));
    // The wall is between.
    lookFrom({10, 2, 3}, -std::numbers::pi / 2);
    CHECK(Says("{ 宝箱 803 }"));
    CHECK_FALSE(Says("{ 宝箱 801 }"));
    lookFrom({2, 1.3, -70}, 0);
    CHECK(Says("{ 宝箱 803 }"));
    user.Map().Choose(std::nullopt);
    user.Settle();
    CHECK_FALSE(Says("{ 宝箱"));
}

TEST_CASE("the roof is cut for the picture and for the mouse at one height, on the map's cells") {
    const auto root = MakeTown("window-cut");
    User user(root, ProjectFolder(root));
    user.Settle();
    CHECK(Says("{ 身長 1.8 m の人 }"));
    CHECK(Says("全部見せる"));
    const ImRect roof = PartOf({"roof"}).Rect();
    CHECK(roof.Min.x > user.Map().MiddleOfView().x);
    CHECK(roof.Max.x < PartOf({"properties"}).Rect().Min.x);
    // The cells are of 1 m and the ground ends at 1 m.
    user.Map().CutAt(0.6F);
    user.Settle();
    CHECK(piecesDrawn == kAll);
    user.Map().CutAt(0.4F);
    user.Settle();
    CHECK(piecesDrawn == 0);
    CHECK_FALSE(Says("{ 撤離地点 804 }"));
    CHECK_FALSE(Says("{ 身長"));
    CHECK_FALSE(Says("全部見せる"));
    user.Map().CutAt(100);
    user.Settle();
    CHECK(piecesDrawn == kAll);
    LastView south;
    south.map = "town";
    south.eye = {2, 1.3, -2};
    user.Map().LookFrom(south);
    user.Map().CutAt(0);
    user.MoveTo(0, 0);
    user.Click();
    CHECK_FALSE(user.Map().Chosen().has_value());
    user.Map().CutAt(100);
    user.Click();
    CHECK(user.Map().Chosen() == 801);
}

TEST_CASE("the language changes the window's text and nothing of the game's, and is kept") {
    const auto root = MakeTown("window-language");
    {
        User user(root, ProjectFolder(root));
        user.Settle();
        user.Map().Choose(801);
        CHECK(user.Window().Spoken() == Language::Japanese);
        user.Settle();
        CHECK(Says("宝箱 801"));
        CHECK(Says("問題なし"));
        CHECK(Says("左クリック"));
        const auto objects = user.Map().Document().Objects().objects;
        user.Window().Speak(Language::English);
        user.Settle();
        CHECK(Says("Chest 801"));
        CHECK(Says("No problems"));
        CHECK(Says("Left click"));
        CHECK_FALSE(Says("宝箱"));
        CHECK(user.Map().Document().Objects().objects == objects);
        CHECK_FALSE(user.Map().Document().CanUndo());
        CHECK(user.Map().Document().WhereKept() == level::KeptIn::File);
        CHECK(user.Map().Chosen() == 801);
        CHECK(ReadFile(ContentFolder(root) / kPath) == kScene);
    }
    CHECK(User(root).Window().Spoken() == Language::English);
}

TEST_CASE("a map that was read but not seen is seen whole the next time") {
    const auto root = MakeTown("window-unseen");
    {
        User user(root, ProjectFolder(root));
        user.Frames(1);
        user.Window().OpenGame(Utf8(root / "user"));
        user.Settle();
        CHECK(user.Map().Document().Map().id == "town");
    }
    User user(root);
    user.Settle();
    CHECK(user.Map().View().eye.y > 4);
}

TEST_CASE("the next time the last game opens, its map seen from where it was") {
    const auto root = MakeTown("window-again");
    Gui::FlyView left;
    {
        User user(root, ProjectFolder(root));
        user.Settle();
        user.Drag(MouseButton::Right, 80, 40);
        left = user.Map().View();
    }
    User user(root);
    user.Settle();
    const Gui::FlyView& view = user.Map().View();
    CHECK(Math::Length(view.eye - left.eye) < 1e-3F);
    CHECK(view.yaw == doctest::Approx(left.yaw));
    CHECK(view.pitch == doctest::Approx(left.pitch));
    // Opened again while it is open, it stays as well.
    user.Drag(MouseButton::Right, -60, 0);
    left = user.Map().View();
    user.Window().OpenMap("town");
    user.Settle();
    CHECK(user.Map().View().yaw == doctest::Approx(left.yaw));
}

TEST_CASE("two names cover each other where both are, not where one ends") {
    ImGuiContext* before = ImGui::GetCurrentContext();
    ImGuiContext* own = ImGui::CreateContext();
    ImGui::SetCurrentContext(own);
    ImGui::GetIO().IniFilename = nullptr;
    ImGui::GetIO().DisplaySize = {900, 600};
    ImGui::GetIO().BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
    ImGui::NewFrame();
    const Gui::Plate plate({300, 200}, "name");
    const float width = plate.high.x - plate.low.x;
    CHECK(width > ImGui::CalcTextSize("name").x);
    CHECK((plate.low.x + plate.high.x) / 2 == doctest::Approx(300));
    CHECK(plate.Covers(Gui::Plate({300 + width - 1, 200}, "name")));
    CHECK(plate.Covers(Gui::Plate({300 - width + 1, 200}, "name")));
    CHECK_FALSE(plate.Covers(Gui::Plate({300 + width + 1, 200}, "name")));
    CHECK_FALSE(plate.Covers(Gui::Plate({300 - width - 1, 200}, "name")));
    CHECK_FALSE(plate.Covers(Gui::Plate({300, 260}, "name")));
    ImGui::EndFrame();
    ImGui::DestroyContext(own);
    ImGui::SetCurrentContext(before);
}

TEST_CASE("a value is shown in people's words and units, and one the description does not fit as it is written") {
    const auto text = [](const std::string& data, Field field, const Language language = Language::English) {
        field.name = "v";
        const auto document = GYO::Engine::Json::Parse(data);
        REQUIRE(document.has_value());
        return Gui::TextOfValue({Words::Foundation(), language}, field, document->Root().AsObject()->Find("v"));
    };
    Field angle;
    angle.type = FieldType::Angle;
    CHECK(text(R"({"v": 1.5707963})", angle) == "90°");
    CHECK(text(R"({"v": "east"})", angle) == "\"east\"");
    Field length;
    length.type = FieldType::Number;
    length.unit = "m";
    CHECK(text(R"({"v": 2.5})", length) == "2.5\u00a0m");
    CHECK(text(R"({"v": "far"})", length) == "\"far\"");
    CHECK(text("{}", angle) == "None");
    Field position;
    position.type = FieldType::Position;
    position.unit = "m";
    CHECK(text(R"({"v": [180, 11.50, 148.65]})", position) == "X\u00a0180  height\u00a011.5  Z\u00a0148.65\u00a0m");
    CHECK(text(R"({"v": [180, 11.50, 148.65]})", position, Language::Japanese) == "X\u00a0180  高さ\u00a011.5  Z\u00a0148.65\u00a0m");
    CHECK(text(R"({"v": [-0.00001, 1, 2]})", position) == "X\u00a00  height\u00a01  Z\u00a02\u00a0m");
    Field choice;
    choice.type = FieldType::Choice;
    choice.choices = {{"always", {"いつも", "Always"}}};
    CHECK(text(R"({"v": "always"})", choice, Language::Japanese) == "いつも");
    CHECK(text(R"({"v": "never"})", choice) == "never");
}
