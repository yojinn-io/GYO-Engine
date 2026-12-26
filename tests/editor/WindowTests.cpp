// The editor's window without a backend: its Product with no sdl_* unit. The mouse and the keys come as a backend sends
// them; what is drawn is read from the render World's commands.
#include "EditorWindow.hpp"

#include "TownMap.hpp"

#include "AssertTestSupport.hpp"
#include "editor/foundation/gui/Fields.hpp"
#include "engine/camera/Camera.hpp"
#include "engine/input/Input.hpp"
#include "engine/input/InputModule.hpp"
#include "engine/orchestration/Orchestration.hpp"
#include "engine/orchestration/RegisteredUnits.hpp"
#include "engine/render/RenderCommands.hpp"
#include "engine/render_world/RenderWorldModule.hpp"
#include "plugins/world_imgui/WorldImguiPlugin.hpp"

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
using I::ButtonState;
using I::KeyCode;
using I::MouseButton;

using Event = std::variant<I::CursorMoved, I::MouseButtonInput, I::MouseWheel, I::KeyboardInput>;

std::vector<Event> eventsToSend;
std::size_t piecesDrawn = 0; // in the last frame, into the map's picture

K::SystemResult SendEvents(K::MessageWriter<I::CursorMoved> moved, K::MessageWriter<I::MouseButtonInput> button,
                           K::MessageWriter<I::MouseWheel> wheel, K::MessageWriter<I::KeyboardInput> key) {
    for (const Event& event : std::exchange(eventsToSend, {})) {
        if (const auto* a = std::get_if<I::CursorMoved>(&event)) moved.Send(*a);
        if (const auto* b = std::get_if<I::MouseButtonInput>(&event)) button.Send(*b);
        if (const auto* c = std::get_if<I::MouseWheel>(&event)) wheel.Send(*c);
        if (const auto* d = std::get_if<I::KeyboardInput>(&event)) key.Send(*d);
    }
    return {};
}

K::SystemResult Record(K::Res<R::RenderCommands> commands) {
    piecesDrawn = 0;
    for (const R::RenderPass& any : commands->passes) {
        if (const auto* pass = std::get_if<R::Pass3D>(&any); pass != nullptr && pass->target) {
            for (const R::Draw3D& draw : pass->draws) piecesDrawn += draw.instanceCount;
        }
    }
    return {};
}

K::SystemOptions At(std::string name, const std::string_view stage, std::vector<K::OrderTarget> before = {}) {
    K::SystemOptions options;
    options.name = std::move(name);
    K::Mount mount;
    mount.schedule = std::string(O::DefaultSchedules::frame);
    mount.stage = std::string(stage);
    mount.before = std::move(before);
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

    app::EditorWindow& Window() { return *product_->World("Document").GetWorld().ResourceMut<app::EditorState>()->window; }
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
        Send(input);
    }
    void Tap(const KeyCode key) {
        Key(key, ButtonState::Pressed);
        Key(key, ButtonState::Released);
    }

private:
    void Send(Event event) {
        eventsToSend.push_back(std::move(event));
        Frames(2);
    }

    std::unique_ptr<O::Product> product_;
    Math::Vec2 at_{};
};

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
    WriteFile(maps / "arenas.json", R"({"version": 1, "arenas": ["town.json", "wide.json"]})");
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
    user.Window().OpenMap("town");
    user.Settle();
    CHECK(piecesDrawn == kAll);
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
    user.Key(KeyCode::ShiftLeft, ButtonState::Released);

    user.Tap(KeyCode::Escape);
    CHECK_FALSE(user.Map().Chosen().has_value());
}

TEST_CASE("the roof is cut for the picture and for the mouse at one height, on the map's cells") {
    const auto root = MakeTown("window-cut");
    User user(root, ProjectFolder(root));
    user.Settle();
    // The cells are of 1 m and the ground ends at 1 m.
    user.Map().CutAt(0.6F);
    user.Settle();
    CHECK(piecesDrawn == kAll);
    user.Map().CutAt(0.4F);
    user.Settle();
    CHECK(piecesDrawn == 0);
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
        const auto objects = user.Map().Document().Objects().objects;
        user.Window().Speak(Language::English);
        user.Settle();
        CHECK(user.Map().Document().Objects().objects == objects);
        CHECK_FALSE(user.Map().Document().CanUndo());
        CHECK(user.Map().Document().WhereKept() == level::KeptIn::File);
        CHECK(user.Map().Chosen() == 801);
        CHECK(ReadFile(ContentFolder(root) / kPath) == kScene);
    }
    CHECK(User(root).Window().Spoken() == Language::English);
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
    CHECK(text("{}", angle) == "None");
    Field position;
    position.type = FieldType::Position;
    position.unit = "m";
    CHECK(text(R"({"v": [180, 11.50, 148.65]})", position) == "X\u00a0180  height\u00a011.5  Z\u00a0148.65\u00a0m");
    CHECK(text(R"({"v": [180, 11.50, 148.65]})", position, Language::Japanese) == "X\u00a0180  高さ\u00a011.5  Z\u00a0148.65\u00a0m");
    Field choice;
    choice.type = FieldType::Choice;
    choice.choices = {{"always", {"いつも", "Always"}}};
    CHECK(text(R"({"v": "always"})", choice, Language::Japanese) == "いつも");
    CHECK(text(R"({"v": "never"})", choice) == "never");
}
