// world_imgui and imgui_render in a Product (docs/architecture/target/v2/tools-port-declaration.zh-Hant.md, section
// 7.1, T0-a to T0-e and T0-h to T0-l). The document World carries no backend: a test writer, ordered before input's
// and window's sets as a backend is, sends their Messages; a test System in Update is the tool's widget code. The
// render World extracts from the document World and the test reads its RenderCommands at the submit stage. Tags
// "[imgui-...]" are the mutants' expectations (plugins/imgui_render/tests/imgui_mutations.json).
#include <doctest/doctest.h>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include <imgui.h>

#include "AssertTestSupport.hpp"
#include "engine/camera/Camera.hpp"
#include "engine/camera/CameraModule.hpp"
#include "engine/camera_render/CameraRenderModule.hpp"
#include "engine/default_fonts/DefaultFonts.hpp"
#include "engine/entity_ids/EntityIdsModule.hpp"
#include "engine/input/Input.hpp"
#include "engine/input/InputModule.hpp"
#include "engine/kernel/Kernel.hpp"
#include "engine/orchestration/Orchestration.hpp"
#include "engine/os/Files.hpp"
#include "engine/render/RenderCommands.hpp"
#include "engine/render/RenderTargets.hpp"
#include "engine/render/RenderTextures.hpp"
#include "engine/render_world/RenderWorldModule.hpp"
#include "engine/transform/Transform.hpp"
#include "engine/transform/TransformModule.hpp"
#include "engine/window/Window.hpp"
#include "engine/window/WindowModule.hpp"
#include "engine/window_camera/WindowCameraModule.hpp"
#include "engine/world_render/WorldRenderModule.hpp"
#include "engine/world_time/TimeTypes.hpp"
#include "engine/world_time/WorldTimeModule.hpp"
#include "plugins/imgui/ImguiFrame.hpp"
#include "plugins/imgui_render/ImguiRenderPlugin.hpp"
#include "plugins/world_imgui/WorldImguiPlugin.hpp"

namespace GYO::Plugins::ImguiRender {

namespace C = GYO::Engine::Camera;
namespace In = GYO::Engine::Input;
namespace K = GYO::Kernel;
namespace O = GYO::Engine::Orchestration;
namespace R = GYO::Engine::Render;
namespace RW = GYO::Engine::RenderWorld;
namespace T = GYO::Engine::Transform;
namespace W = GYO::Engine::Window;
namespace Img = GYO::Plugins::Imgui;
namespace IR = GYO::Plugins::ImguiRender;
namespace WI = GYO::Plugins::WorldImgui;
using TimePoint = GYO::Engine::Time::TimePoint;

namespace {

// ---- The test writer (a backend's place), the widget and the recorders.

struct Pending {
    std::vector<In::KeyboardInput> keys;
    std::vector<In::MouseButtonInput> buttons;
    std::vector<In::CursorMoved> moved;
    std::vector<In::MouseWheel> wheel;
    std::vector<In::TextComposition> composition;
    std::vector<In::TextCommitted> committed;
    std::vector<In::KeyboardFocusLost> focusLost;
    std::vector<W::WindowResized> resized;
    std::vector<W::ClipboardChanged> clipboard;
    std::vector<W::WindowFocused> focused;
};
Pending pending;
// The tool's widget code, run in Update between ImguiBegin and ImguiEnd.
std::function<void()> widget;
// Run in the document World's Last with the context the widget saw made current (Dear ImGui's draw data is still
// there until the next frame starts).
std::function<void()> afterEnd;
ImGuiContext* seenContext = nullptr;
// world_time's RealTime::delta in the frame the widget last ran.
std::int64_t realDelta = 0;
std::vector<std::string> copies;
// What the render World had at its submit stage, one per frame.
struct Drawn {
    R::RenderCommands commands;
    std::vector<R::TextureOp> asks;
    IR::ImguiTextures mapped;
    R::TargetTextures targets;
};
std::vector<Drawn> drawn;
int clock = 0;

TimePoint Next() {
    ++clock;
    return TimePoint{} + std::chrono::milliseconds(clock);
}

template <class M>
void SendAll(std::vector<M>& list, K::MessageWriter<M>& writer) {
    for (M& m : list) writer.Send(std::move(m));
    list.clear();
}

K::SystemResult WriteInput(K::MessageWriter<In::KeyboardInput> keys, K::MessageWriter<In::MouseButtonInput> buttons,
                           K::MessageWriter<In::CursorMoved> moved, K::MessageWriter<In::MouseWheel> wheel,
                           K::MessageWriter<In::TextComposition> composition, K::MessageWriter<In::TextCommitted> committed,
                           K::MessageWriter<In::KeyboardFocusLost> focusLost) {
    SendAll(pending.moved, moved);
    SendAll(pending.buttons, buttons);
    SendAll(pending.keys, keys);
    SendAll(pending.wheel, wheel);
    SendAll(pending.composition, composition);
    SendAll(pending.committed, committed);
    SendAll(pending.focusLost, focusLost);
    return {};
}

K::SystemResult WriteWindow(K::MessageWriter<W::WindowResized> resized, K::MessageWriter<W::ClipboardChanged> clipboard,
                            K::MessageWriter<W::WindowFocused> focused) {
    SendAll(pending.resized, resized);
    SendAll(pending.clipboard, clipboard);
    SendAll(pending.focused, focused);
    return {};
}

K::SystemResult RunWidget(K::Res<GYO::Engine::WorldTime::RealTime> time) {
    seenContext = ImGui::GetCurrentContext();
    realDelta = static_cast<std::int64_t>(time->delta);
    if (widget) widget();
    return {};
}

K::SystemResult AfterEnd(K::MessageReader<W::CopyToClipboard> read) {
    for (const W::CopyToClipboard* copy : read.Read()) copies.push_back(copy->text);
    if (afterEnd && seenContext != nullptr) {
        ImGuiContext* previous = ImGui::GetCurrentContext();
        ImGui::SetCurrentContext(seenContext);
        afterEnd();
        ImGui::SetCurrentContext(previous);
    }
    return {};
}

K::SystemResult RecordDrawn(K::Res<R::RenderCommands> commands, K::Res<R::RenderTextures> textures,
                            K::Res<IR::ImguiTextures> mapped, K::Res<R::TargetTextures> targets) {
    Drawn d;
    d.commands = *commands;
    d.asks.assign(textures->Pending().begin(), textures->Pending().end());
    d.mapped = *mapped;
    d.targets = *targets;
    drawn.push_back(std::move(d));
    return {};
}

void Key(const In::KeyCode code, const char32_t character = 0, const In::KeyModifiers modifiers = {},
         const In::ButtonState state = In::ButtonState::Pressed) {
    In::KeyboardInput key;
    key.keyCode = code;
    key.state = state;
    key.character = character;
    key.modifiers = modifiers;
    key.time = Next();
    pending.keys.push_back(key);
}

// ---- The Product.

O::RegisterRow Row(std::string name, const O::UnitKind kind, const bool library, std::vector<std::string> depends = {}) {
    O::RegisterRow row;
    row.name = std::move(name);
    row.kind = kind;
    row.libraryOnly = library;
    row.defaultOn = !library;
    row.depends = std::move(depends);
    return row;
}

template <class M>
void AddModule(O::RegisteredUnits& units, std::string name, std::vector<std::string> depends = {}) {
    units.rows.push_back(Row(name, O::UnitKind::Module, false, std::move(depends)));
    units.modules.push_back({std::move(name), std::make_unique<M>()});
}

template <class P>
void AddPlugin(O::RegisteredUnits& units, std::string name, std::vector<std::string> depends) {
    units.rows.push_back(Row(name, O::UnitKind::Plugin, false, std::move(depends)));
    units.plugins.push_back({std::move(name), std::make_unique<P>()});
}

O::RegisteredUnits Units() {
    O::RegisteredUnits units;
    units.rows.push_back(Row("render", O::UnitKind::Module, true));
    AddModule<GYO::Engine::EntityIds::EntityIdsModule>(units, "entity_ids");
    AddModule<GYO::Engine::WorldTime::WorldTimeModule>(units, "world_time");
    AddModule<T::TransformModule>(units, "transform");
    AddModule<C::CameraModule>(units, "camera", {"transform"});
    AddModule<In::InputModule>(units, "input");
    AddModule<W::WindowModule>(units, "window");
    AddModule<GYO::Engine::WindowCamera::WindowCameraModule>(units, "window_camera", {"window", "camera"});
    AddModule<GYO::Engine::WorldRender::WorldRenderModule>(units, "world_render", {"render"});
    AddModule<RW::RenderWorldModule>(units, "render_world", {"render"});
    AddModule<GYO::Engine::CameraRender::CameraRenderModule>(units, "camera_render", {"render", "render_world"});
    units.rows.push_back(Row("default_fonts", O::UnitKind::Module, true));
    units.rows.push_back(Row("imgui", O::UnitKind::Plugin, true, {"render", "camera"}));
    AddPlugin<WI::WorldImguiPlugin>(units, "world_imgui", {"imgui", "default_fonts", "input", "window", "world_time", "camera"});
    AddPlugin<IR::ImguiRenderPlugin>(units, "imgui_render", {"imgui", "render", "render_world", "camera_render"});
    return units;
}

K::SystemOptions At(std::string name, std::string_view stage, std::vector<K::OrderTarget> before = {}) {
    K::SystemOptions o;
    o.name = std::move(name);
    K::Mount m;
    m.schedule = std::string(O::DefaultSchedules::frame);
    m.stage = std::string(stage);
    m.before = std::move(before);
    o.mounts.push_back(std::move(m));
    return o;
}

void Reset() {
    pending = {};
    widget = nullptr;
    afterEnd = nullptr;
    seenContext = nullptr;
    realDelta = 0;
    copies.clear();
    drawn.clear();
}

std::unique_ptr<O::Product> Make(const WI::WorldImguiOptions* imgui = nullptr) {
    Reset();
    O::ProductDescription d;
    d.name = "tool";
    O::WorldDescription document;
    document.name = "Document";
    document.units = {"entity_ids", "world_time", "transform", "camera", "input", "window", "window_camera", "world_render", "world_imgui"};
    if (imgui != nullptr) document.options.Set(*imgui);
    document.build = [](O::WorldSetup& s) {
        s.Registrar().AddSystem<&WriteInput>(At("TestWriteInput", O::DefaultSchedules::preUpdate, {In::InputSet{}}));
        s.Registrar().AddSystem<&WriteWindow>(At("TestWriteWindow", O::DefaultSchedules::preUpdate, {W::WindowSet{}}));
        s.Registrar().AddSystem<&RunWidget>(At("TestWidget", O::DefaultSchedules::update));
        s.Registrar().AddSystem<&AfterEnd>(At("TestAfterEnd", O::DefaultSchedules::last));
    };
    d.worlds.push_back(std::move(document));
    O::WorldDescription render;
    render.name = "Render";
    render.units = {"entity_ids", "render_world", "camera_render", "imgui_render"};
    render.extractFrom = "Document";
    render.build = [](O::WorldSetup& s) { s.Registrar().AddSystem<&RecordDrawn>(At("TestRecord", RW::kSubmitStage)); };
    d.worlds.push_back(std::move(render));
    auto built = O::Product::Build(std::move(d), Units());
    REQUIRE_MESSAGE(static_cast<bool>(built), (built ? std::string() : built.error().detail));
    return std::move(*built);
}

K::World& DocumentOf(O::Product& p) { return p.World("Document").GetWorld(); }

// Runs frames; a Programmer Error inside (one of Dear ImGui's assertions included) fails the case with the tag. The tag
// also goes to standard error at once: the Product left mid-frame may abort when it is destroyed.
void Frames(O::Product& p, const int count = 1, const char* tag = "[imgui-no-assertion]") {
    for (int i = 0; i < count; ++i) {
        std::optional<std::string> asserted;
        {
            GYO::Test::ScopedAssertionHandler scope;
            try {
                auto ran = p.RunFrame();
                REQUIRE_MESSAGE(static_cast<bool>(ran), (ran ? std::string() : ran.error().message + "\n" + ran.error().detail));
            } catch (const GYO::Engine::Base::AssertionFailure& failure) {
                asserted = failure.expression;
            }
        }
        if (asserted) {
            std::fprintf(stderr, "%s a Programmer Error in the frame: %s\n", tag, asserted->c_str());
            std::fflush(stderr);
            FAIL((std::string(tag) + " a Programmer Error in the frame: " + *asserted));
        }
    }
}

// A 2D camera on the main target; viewport in physical pixels (nullopt: the whole target).
void CameraAt(K::World& world, const K::EntityId id, const std::int32_t order = 0, std::optional<C::Viewport> viewport = std::nullopt,
              const C::CameraTarget target = C::kMainTarget) {
    C::Camera camera;
    camera.order = order;
    camera.viewport = viewport;
    world.Insert(id, camera);
    world.Insert(id, C::Camera2d{});
    world.Insert(id, target);
    world.Insert(id, C::Projection{C::OrthographicProjection::Default2d()});
    world.Insert(id, C::ComputedCamera{});
    world.Insert(id, C::CameraView{});
    T::Transform t;
    world.Insert(id, t);
    world.Insert(id, T::GlobalTransform{T::ToMatrix(t)});
}

// The main target: width x height physical pixels at scale (as window_camera brings a backend's WindowResized).
void WindowOf(K::World& world, const int width, const int height, const float scale) {
    world.ResourceMut<C::CameraTargetSizes>()->Set(C::kMainTarget, C::TargetSize{{width, height}, scale});
}

// A window of Dear ImGui at a place and size, without decorations.
void Panel(const char* name, const ImVec2 position, const ImVec2 size, const std::function<void()>& body) {
    ImGui::SetNextWindowPos(position);
    ImGui::SetNextWindowSize(size);
    ImGui::Begin(name, nullptr,
                 ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize |
                     ImGuiWindowFlags_NoSavedSettings);
    body();
    ImGui::End();
}

// The passes of a frame that draw Dear ImGui's atlas (the UI's passes).
std::vector<std::size_t> ImguiPasses(const Drawn& frame, const std::optional<R::TextureId> extra = std::nullopt) {
    const std::optional<R::TextureId> atlas = frame.mapped.Find(1);
    std::vector<std::size_t> found;
    for (std::size_t i = 0; i < frame.commands.passes.size(); ++i) {
        const auto* pass = std::get_if<R::Pass2D>(&frame.commands.passes[i]);
        if (pass == nullptr) continue;
        const bool ui = std::any_of(pass->draws.begin(), pass->draws.end(), [&](const R::Draw2D& draw) {
            return (atlas && draw.texture == *atlas) || (extra && draw.texture == *extra);
        });
        if (ui) found.push_back(i);
    }
    return found;
}

const R::Pass2D& PassAt(const Drawn& frame, const std::size_t index) { return std::get<R::Pass2D>(frame.commands.passes[index]); }

bool SameRect(const GYO::Engine::Math::Rect& a, const GYO::Engine::Math::Rect& b) {
    return a.x == b.x && a.y == b.y && a.width == b.width && a.height == b.height;
}

// A document World with a 200 x 200 window at scale 2 (100 x 100 logical) and one camera over all of it.
std::unique_ptr<O::Product> WithCamera(const WI::WorldImguiOptions* imgui = nullptr) {
    auto p = Make(imgui);
    WindowOf(DocumentOf(*p), 200, 200, 2.0F);
    CameraAt(DocumentOf(*p), 1);
    return p;
}

// Focuses the text field drawn next for a few frames (Dear ImGui activates it on the frame after the request).
struct TextField {
    char buffer[64] = {};
    int focusFrames = 3;
    bool drawn = true;

    void Draw() {
        if (!drawn) return;
        if (focusFrames > 0) {
            ImGui::SetKeyboardFocusHere();
            --focusFrames;
        }
        ImGui::InputText("##field", buffer, sizeof(buffer));
    }
};

} // namespace

// ---- T0-a: input.

TEST_CASE("imgui_input: a letter key is the layout's letter (AZERTY's A key is ImGuiKey_A), other keys by place") {
    auto p = WithCamera();
    bool a = false;
    bool q = false;
    bool enter = false;
    float delta = 0.0F;
    widget = [&] {
        a = ImGui::IsKeyPressed(ImGuiKey_A, false);
        q = ImGui::IsKeyDown(ImGuiKey_Q);
        enter = ImGui::IsKeyPressed(ImGuiKey_Enter, false);
        delta = ImGui::GetIO().DeltaTime;
    };
    Frames(*p, 3);
    REQUIRE(realDelta > 0);
    CHECK_MESSAGE(delta == doctest::Approx(static_cast<double>(realDelta) * 1e-9).epsilon(1e-4),
                  "[imgui-time] the frame's real time: " << delta << " for " << realDelta << " ns");
    Key(In::KeyCode::Q, U'a');
    Frames(*p);
    CHECK_MESSAGE((a && !q), "[imgui-key-by-character] the key where QWERTY's Q is, typing a, is ImGuiKey_A: " << a << " " << q);
    Key(In::KeyCode::Enter);
    Frames(*p);
    CHECK_MESSAGE(enter, "[imgui-key-by-place] Enter by its place");
}

TEST_CASE("imgui_input: a keypad key is its place, not the digit it types") {
    auto p = WithCamera();
    bool keypad = false;
    bool digit = false;
    widget = [&] {
        keypad = ImGui::IsKeyDown(ImGuiKey_Keypad1);
        digit = ImGui::IsKeyDown(ImGuiKey_1);
    };
    Frames(*p, 2);
    Key(In::KeyCode::Numpad1, U'1');
    Frames(*p);
    CHECK_MESSAGE((keypad && !digit), "[imgui-keypad-by-place] keypad 1 is ImGuiKey_Keypad1: " << keypad << " " << digit);
}

TEST_CASE("imgui_input: the frame's input reaches Dear ImGui in the order it happened, across Message types") {
    auto p = WithCamera();
    ImVec2 mouse{};
    widget = [&] {
        // One event per frame would hide the order: every event is taken in the frame.
        ImGui::GetIO().ConfigInputTrickleEventQueue = false;
        mouse = ImGui::GetIO().MousePos;
    };
    Frames(*p, 2);
    // The move happened first, the press last; the test writer sends moves before presses, in other Message types.
    pending.moved.push_back(In::CursorMoved{{90.0F, 90.0F}, Next()});
    pending.buttons.push_back(In::MouseButtonInput{In::MouseButton::Left, In::ButtonState::Pressed, {50.0F, 50.0F}, Next()});
    Frames(*p);
    CHECK_MESSAGE((mouse.x == 50.0F && mouse.y == 50.0F), "[imgui-event-order] the press, the last event, sets the place: "
                                                              << mouse.x << ", " << mouse.y);
}

TEST_CASE("imgui_input: a key's modifiers reach Dear ImGui") {
    auto p = WithCamera();
    bool ctrl = false;
    bool shift = false;
    bool c = false;
    widget = [&] {
        // Dear ImGui's own macOS default swaps Ctrl and Cmd as the keys come in (imgui.cpp, AddKeyEvent); the author
        // may turn it off, as here, so the test reads the same keys on every platform.
        ImGui::GetIO().ConfigMacOSXBehaviors = false;
        ctrl = ImGui::GetIO().KeyCtrl;
        shift = ImGui::GetIO().KeyShift;
        c = ImGui::IsKeyDown(ImGuiKey_C);
    };
    Frames(*p, 2);
    In::KeyModifiers held;
    held.Add(In::KeyModifier::Control);
    held.Add(In::KeyModifier::Shift);
    Key(In::KeyCode::C, U'c', held);
    Frames(*p);
    CHECK(c);
    CHECK_MESSAGE((ctrl && shift), "[imgui-modifiers] Ctrl and Shift held with the key: " << ctrl << " " << shift);
}

TEST_CASE("imgui_input: the wheel's x is turned round (Dear ImGui's x is left positive), its y kept") {
    auto p = WithCamera();
    float wheel = 0.0F;
    float wheelH = 0.0F;
    widget = [&] {
        wheel = ImGui::GetIO().MouseWheel;
        wheelH = ImGui::GetIO().MouseWheelH;
    };
    Frames(*p, 2);
    pending.wheel.push_back(In::MouseWheel{{1.0F, 2.0F}, Next()});
    Frames(*p);
    CHECK_MESSAGE(wheel == 2.0F, "[imgui-wheel-y] up is up");
    CHECK_MESSAGE(wheelH == -1.0F, "[imgui-wheel-x] input's right is Dear ImGui's -1: " << wheelH);
}

TEST_CASE("imgui_input: committed text goes into the focused text field") {
    auto p = WithCamera();
    TextField field;
    widget = [&] { Panel("text", {0, 0}, {100, 100}, [&] { field.Draw(); }); };
    Frames(*p, 4);
    REQUIRE(ImGui::GetCurrentContext() == nullptr);
    pending.committed.push_back(In::TextCommitted{"日本語", Next()});
    Frames(*p, 2);
    CHECK_MESSAGE(std::string(field.buffer) == "日本語", "[imgui-text] the field got the text: " << field.buffer);
}

TEST_CASE("imgui_input: losing the keyboard focus lets go of the keys held") {
    auto p = WithCamera();
    bool aDown = false;
    widget = [&] { aDown = ImGui::IsKeyDown(ImGuiKey_A); };
    Frames(*p, 2);
    Key(In::KeyCode::A, U'a');
    Frames(*p);
    REQUIRE(aDown);
    Frames(*p);
    REQUIRE(aDown);
    pending.focusLost.push_back(In::KeyboardFocusLost{Next()});
    Frames(*p);
    CHECK_MESSAGE(!aDown, "[imgui-focus] a held key is let go when the focus is lost");
}

TEST_CASE("imgui_input: the window losing the focus lets go of the keys held") {
    auto p = WithCamera();
    bool aDown = false;
    widget = [&] { aDown = ImGui::IsKeyDown(ImGuiKey_A); };
    Frames(*p, 2);
    Key(In::KeyCode::A, U'a');
    Frames(*p);
    REQUIRE(aDown);
    pending.focused.push_back(W::WindowFocused{false, Next()});
    Frames(*p);
    CHECK_MESSAGE(!aDown, "[imgui-window-focus] window's WindowFocused false is Dear ImGui's focus loss");
}

TEST_CASE("imgui_input: a click in the window's logical pixels presses the button under it, in a viewport off the corner") {
    auto p = Make();
    K::World& document = DocumentOf(*p);
    WindowOf(document, 200, 200, 2.0F);
    // The camera's viewport starts at physical x 100: logical x 50 is Dear ImGui's 0.
    CameraAt(document, 1, 0, C::Viewport{{100, 0}, {100, 200}});
    bool pressed = false;
    ImVec2 center{};
    widget = [&] {
        Panel("buttons", {0, 0}, {50, 100}, [&] {
            if (ImGui::Button("ok", {40, 20})) pressed = true;
            const ImVec2 min = ImGui::GetItemRectMin();
            const ImVec2 max = ImGui::GetItemRectMax();
            center = {(min.x + max.x) * 0.5F, (min.y + max.y) * 0.5F};
        });
    };
    Frames(*p, 3);
    const GYO::Engine::Math::Vec2 at{50.0F + center.x, center.y};
    pending.moved.push_back(In::CursorMoved{at, Next()});
    pending.buttons.push_back(In::MouseButtonInput{In::MouseButton::Left, In::ButtonState::Pressed, at, Next()});
    Frames(*p);
    pending.buttons.push_back(In::MouseButtonInput{In::MouseButton::Left, In::ButtonState::Released, at, Next()});
    Frames(*p);
    CHECK_MESSAGE(pressed, "[imgui-click] the button under the click, the viewport's corner taken off");
}

// ---- T0-b: requests.

TEST_CASE("imgui_requests: a focused text field asks for text input at its place; it stops asking when it goes") {
    auto p = WithCamera();
    TextField field;
    widget = [&] { Panel("text", {0, 0}, {100, 100}, [&] { field.Draw(); }); };
    Frames(*p, 4);
    const In::TextInputRequest& asked = *DocumentOf(*p).Resource<In::TextInputRequest>();
    CHECK_MESSAGE(asked.enabled, "[imgui-ime-on] the focused field asks for text input");
    CHECK_MESSAGE((asked.areaPosition.x >= 0.0F && asked.areaPosition.x < 100.0F && asked.areaPosition.y >= 0.0F &&
                   asked.areaPosition.y < 100.0F && asked.areaSize.y > 0.0F),
                  "[imgui-ime-place] at the field, in logical pixels");
    // Another writer's request stays while Dear ImGui's wish does not change (IN-4).
    In::TextInputRequest other;
    other.enabled = true;
    other.areaPosition = {-7.0F, -7.0F};
    *DocumentOf(*p).ResourceMut<In::TextInputRequest>() = other;
    Frames(*p);
    CHECK_MESSAGE(*DocumentOf(*p).Resource<In::TextInputRequest>() == other,
                  "[imgui-ime-changed-only] written only when Dear ImGui's wish changes");
    field.drawn = false;
    Frames(*p, 2);
    CHECK_MESSAGE(!DocumentOf(*p).Resource<In::TextInputRequest>()->enabled, "[imgui-ime-off] no field, no text input");
}

TEST_CASE("imgui_requests: Dear ImGui's cursor shape becomes window's cursorIcon") {
    auto p = WithCamera();
    widget = [&] { ImGui::SetMouseCursor(ImGuiMouseCursor_Hand); };
    Frames(*p, 2);
    CHECK_MESSAGE(DocumentOf(*p).Resource<W::WindowRequest>()->cursorIcon == W::CursorIcon::Pointer, "[imgui-cursor] the hand is window's Pointer");
    widget = [&] { ImGui::SetMouseCursor(ImGuiMouseCursor_TextInput); };
    Frames(*p);
    CHECK_MESSAGE(DocumentOf(*p).Resource<W::WindowRequest>()->cursorIcon == W::CursorIcon::Text, "[imgui-cursor] the text cursor");
    // Another writer's cursor stays while Dear ImGui's does not change.
    DocumentOf(*p).ResourceMut<W::WindowRequest>()->cursorIcon = W::CursorIcon::Wait;
    Frames(*p);
    CHECK_MESSAGE(DocumentOf(*p).Resource<W::WindowRequest>()->cursorIcon == W::CursorIcon::Wait,
                  "[imgui-cursor-changed-only] written only when Dear ImGui's cursor changes");
    widget = [&] { ImGui::SetMouseCursor(ImGuiMouseCursor_None); };
    Frames(*p);
    CHECK_MESSAGE(!DocumentOf(*p).Resource<W::WindowRequest>()->cursorVisible, "[imgui-cursor-hidden] Dear ImGui's None hides the cursor");
    widget = [&] { ImGui::SetMouseCursor(ImGuiMouseCursor_Arrow); };
    Frames(*p);
    CHECK_MESSAGE((DocumentOf(*p).Resource<W::WindowRequest>()->cursorVisible &&
                   DocumentOf(*p).Resource<W::WindowRequest>()->cursorIcon == W::CursorIcon::Default),
                  "[imgui-cursor-hidden] shown again with its shape");
}

TEST_CASE("imgui_requests: a copy becomes CopyToClipboard; a paste reads window's Clipboard") {
    auto p = WithCamera();
    bool copyNow = false;
    std::string pasted;
    widget = [&] {
        if (copyNow) ImGui::SetClipboardText("コピー");
        copyNow = false;
        const char* text = ImGui::GetClipboardText();
        pasted = text != nullptr ? text : "";
    };
    pending.clipboard.push_back(W::ClipboardChanged{"貼る", false, Next()});
    Frames(*p, 2);
    CHECK_MESSAGE(pasted == "貼る", "[imgui-paste] window's Clipboard mirror");
    copyNow = true;
    Frames(*p);
    CHECK_MESSAGE((copies.size() == 1 && copies[0] == "コピー"), "[imgui-copy] one CopyToClipboard with the text");
}

// ---- T0-c: the composition.

TEST_CASE("imgui_composition: the input method's composition is drawn at the text cursor") {
    auto p = WithCamera();
    TextField field;
    widget = [&] {
        ImGui::GetIO().ConfigInputTextCursorBlink = false;
        Panel("text", {0, 0}, {100, 100}, [&] { field.Draw(); });
    };
    Frames(*p, 4);
    const std::size_t before = DocumentOf(*p).Resource<Img::ImguiFrame>()->vertices.size();
    pending.composition.push_back(In::TextComposition{"にほ", 6, 0, Next()});
    Frames(*p);
    const std::vector<R::Vertex2D>& vertices = DocumentOf(*p).Resource<Img::ImguiFrame>()->vertices;
    const std::size_t during = vertices.size();
    // Two glyphs (4 vertices each), the ground and the underline at least.
    REQUIRE_MESSAGE(during >= before + 12, "[imgui-preedit] the composition's vertices: " << before << " -> " << during);
    // The composition is drawn last (the foreground list): its corner is at Dear ImGui's text cursor, one pixel right
    // of where Dear ImGui reports it (the request's area is that place, the viewport's corner being 0).
    float left = vertices[before].position.x;
    float top = vertices[before].position.y;
    for (std::size_t i = before; i < during; ++i) {
        left = std::min(left, vertices[i].position.x);
        top = std::min(top, vertices[i].position.y);
    }
    const In::TextInputRequest& asked = *DocumentOf(*p).Resource<In::TextInputRequest>();
    CHECK_MESSAGE((std::abs(left - (asked.areaPosition.x + 1.0F)) <= 1.0F && std::abs(top - asked.areaPosition.y) <= 1.0F),
                  "[imgui-preedit-place] at the text cursor: " << left << ", " << top << " for " << asked.areaPosition.x
                                                                 << ", " << asked.areaPosition.y);
}

// ---- T0-d: drawing.

TEST_CASE("imgui_draw: one Pass2D over the camera, Dear ImGui's draw data as it is, in the viewport's logical size") {
    auto p = WithCamera();
    widget = [&] {
        Panel("one", {0, 0}, {60, 60}, [] { ImGui::TextUnformatted("abc"); });
        Panel("two", {40, 40}, {60, 60}, [] { ImGui::TextUnformatted("def"); });
    };
    struct Expected {
        GYO::Engine::Math::Rect clip;
        std::uint32_t indexOffset;
        std::uint32_t indexCount;
        std::uint32_t vertexOffset;
    };
    std::vector<Expected> expected;
    std::size_t vertices = 0;
    std::vector<std::uint32_t> indices;
    int listsWithVertices = 0;
    afterEnd = [&] {
        expected.clear();
        indices.clear();
        vertices = 0;
        listsWithVertices = 0;
        const ImDrawData* data = ImGui::GetDrawData();
        for (const ImDrawList* list : data->CmdLists) {
            const auto vertexBase = static_cast<std::uint32_t>(vertices);
            const auto indexBase = static_cast<std::uint32_t>(indices.size());
            listsWithVertices += list->VtxBuffer.Size > 0 ? 1 : 0;
            for (const ImDrawCmd& cmd : list->CmdBuffer) {
                if (cmd.ElemCount == 0 || cmd.UserCallback != nullptr) continue;
                const ImVec4& c = cmd.ClipRect;
                expected.push_back({{c.x - data->DisplayPos.x, c.y - data->DisplayPos.y, c.z - c.x, c.w - c.y},
                                    indexBase + cmd.IdxOffset, cmd.ElemCount, vertexBase + cmd.VtxOffset});
            }
            vertices += static_cast<std::size_t>(list->VtxBuffer.Size);
            indices.insert(indices.end(), list->IdxBuffer.Data, list->IdxBuffer.Data + list->IdxBuffer.Size);
        }
    };
    Frames(*p, 3);
    REQUIRE_MESSAGE(listsWithVertices >= 2, "two draw lists: the second's offsets are not its own");
    REQUIRE(!drawn.empty());
    const std::vector<std::size_t> ui = ImguiPasses(drawn.back());
    REQUIRE_MESSAGE(ui.size() == 1, "[imgui-one-pass] one pass for the UI: " << ui.size());
    const R::Pass2D& pass = PassAt(drawn.back(), ui[0]);
    REQUIRE(pass.viewport);
    CHECK_MESSAGE((*pass.viewport == R::PixelRect{0, 0, 200, 200}), "[imgui-viewport] the camera's viewport in physical pixels");
    REQUIRE(pass.view);
    CHECK_MESSAGE(SameRect(*pass.view, {0.0F, 0.0F, 100.0F, 100.0F}),
                  "[imgui-view-logical] Dear ImGui's coordinates: the viewport's logical size, not " << pass.view->width);
    CHECK_MESSAGE(!pass.clear.has_value(), "[imgui-no-clear] drawn over what the camera drew");
    CHECK_MESSAGE(pass.vertices.size() == vertices, "[imgui-vertices] every list's vertices");
    CHECK_MESSAGE(pass.indices == indices, "[imgui-indices] every list's 32-bit indices as they are");
    REQUIRE_MESSAGE(pass.draws.size() == expected.size(), "[imgui-draws] a Draw2D per command");
    for (std::size_t i = 0; i < expected.size(); ++i) {
        const R::Draw2D& draw = pass.draws[i];
        REQUIRE_MESSAGE(draw.clip.has_value(), "[imgui-clip] each draw is clipped to its command's rectangle");
        CHECK_MESSAGE(SameRect(*draw.clip, expected[i].clip), "[imgui-clip] draw " << i);
        CHECK_MESSAGE(draw.indexOffset == expected[i].indexOffset, "[imgui-index-offset] draw " << i);
        CHECK(draw.indexCount == expected[i].indexCount);
        CHECK_MESSAGE(draw.vertexOffset == expected[i].vertexOffset,
                      "[imgui-vertex-offset] draw " << i << ": " << draw.vertexOffset << " for " << expected[i].vertexOffset);
        CHECK(draw.blend == R::BlendMode::Alpha);
    }
    // Known geometry, not only Dear ImGui's own numbers: a window's background is clipped to the display (100 x 100
    // logical), its contents to the window inside its border (Dear ImGui's default WindowBorderSize, 1).
    const auto clippedTo = [&pass](const GYO::Engine::Math::Rect& rect) {
        return std::any_of(pass.draws.begin(), pass.draws.end(),
                           [&rect](const R::Draw2D& draw) { return draw.clip && SameRect(*draw.clip, rect); });
    };
    CHECK_MESSAGE(clippedTo({0.0F, 0.0F, 100.0F, 100.0F}), "[imgui-clip-known] a background clipped to the display");
    CHECK_MESSAGE(clippedTo({1.0F, 1.0F, 58.0F, 58.0F}), "[imgui-clip-known] window one at (0, 0), 60 x 60, inside its border");
    CHECK_MESSAGE(clippedTo({41.0F, 41.0F, 58.0F, 58.0F}), "[imgui-clip-known] window two at (40, 40), 60 x 60, inside its border");
}

// ---- T0-e: textures.

TEST_CASE("imgui_textures: the atlas is made, updated and let go through RenderTextures, under the id Dear ImGui draws with") {
    auto p = WithCamera();
    int phase = 0;
    widget = [&] {
        Panel("text", {0, 0}, {100, 100}, [&] {
            ImGui::TextUnformatted("abc");
            if (phase >= 1) {
                // A size not baked yet: its glyphs go into the atlas as an update.
                ImGui::PushFont(nullptr, 40.0F);
                ImGui::TextUnformatted("語");
                ImGui::PopFont();
            }
            if (phase == 2) {
                // Many large glyphs: the atlas grows into a new texture and the old one is let go.
                ImFontBaked* baked = ImGui::GetFont()->GetFontBaked(120.0F);
                const char32_t kanji[] = U"一二三四五六七八九十百千万円年月日時分秒上下左右前後東西南北春夏秋冬山川田畑森林";
                for (const char32_t c : kanji) {
                    if (c != 0) baked->FindGlyph(static_cast<ImWchar>(c));
                }
            }
        });
    };
    ImTextureID firstId = ImTextureID_Invalid;
    int atlasWidth = 0;
    int atlasHeight = 0;
    afterEnd = [&] {
        if (firstId != ImTextureID_Invalid) return;
        const ImTextureData* atlas = ImGui::GetIO().Fonts->TexData;
        firstId = atlas->GetTexID();
        atlasWidth = atlas->Width;
        atlasHeight = atlas->Height;
    };
    Frames(*p, 2, "[imgui-texid]");
    CHECK_MESSAGE(firstId == 1, "[imgui-texid] the atlas's id is the key world_imgui gave it: " << firstId);
    std::optional<R::TextureCreate> made;
    for (const Drawn& d : drawn) {
        for (const R::TextureOp& op : d.asks) {
            if (const auto* create = std::get_if<R::TextureCreate>(&op)) made = *create;
        }
    }
    REQUIRE_MESSAGE(made.has_value(), "[imgui-tex-create] the atlas is made");
    CHECK_MESSAGE((made->desc.width == static_cast<std::uint32_t>(atlasWidth) && made->desc.height == static_cast<std::uint32_t>(atlasHeight) &&
                   made->pixels.size() == made->desc.width * made->desc.height * 4U),
                  "[imgui-tex-create] at the atlas's size, its pixels");
    CHECK_MESSAGE(drawn.back().mapped.Find(1) == made->id, "[imgui-tex-key] key 1 is the texture made");
    CHECK(drawn.back().mapped.made.size() == 1);
    const std::vector<std::size_t> ui = ImguiPasses(drawn.back());
    REQUIRE(ui.size() == 1);
    for (const R::Draw2D& draw : PassAt(drawn.back(), ui[0]).draws) {
        CHECK_MESSAGE(draw.texture == made->id, "[imgui-tex-draw] the draws name the atlas's texture");
    }

    phase = 1;
    drawn.clear();
    Frames(*p, 2, "[imgui-tex-update]");
    std::size_t creates = 0;
    std::size_t updates = 0;
    for (const Drawn& d : drawn) {
        for (const R::TextureOp& op : d.asks) {
            creates += std::holds_alternative<R::TextureCreate>(op) ? 1 : 0;
            if (const auto* update = std::get_if<R::TextureUpdate>(&op); update != nullptr && update->id == made->id) ++updates;
        }
    }
    CHECK_MESSAGE((creates == 0 && updates >= 1), "[imgui-tex-update] new glyphs update the atlas's texture: " << creates << " " << updates);
    bool part = false;
    for (const Drawn& d : drawn) {
        for (const R::TextureOp& op : d.asks) {
            if (const auto* update = std::get_if<R::TextureUpdate>(&op)) {
                part = part || update->region.width < made->desc.width || update->region.height < made->desc.height;
            }
        }
    }
    CHECK_MESSAGE(part, "[imgui-tex-update-region] only the changed region is sent, not the whole atlas");

    drawn.clear();
    Frames(*p, 2, "[imgui-tex-idempotent]");
    const bool quiet = std::all_of(drawn.begin(), drawn.end(), [](const Drawn& d) { return d.asks.empty(); });
    CHECK_MESSAGE(quiet, "[imgui-tex-idempotent] no change in Dear ImGui's textures, nothing asked of RenderTextures");

    phase = 2;
    drawn.clear();
    Frames(*p, 5, "[imgui-tex-destroy]");
    bool released = false;
    bool remade = false;
    for (const Drawn& d : drawn) {
        for (const R::TextureOp& op : d.asks) {
            if (const auto* release = std::get_if<R::TextureRelease>(&op)) released = released || release->id == made->id;
            remade = remade || std::holds_alternative<R::TextureCreate>(op);
        }
    }
    CHECK_MESSAGE(remade, "[imgui-tex-grow] the grown atlas is a new texture");
    CHECK_MESSAGE(released, "[imgui-tex-destroy] the old atlas's texture is let go");
    CHECK_MESSAGE(!drawn.back().mapped.Find(1).has_value(), "[imgui-tex-destroy] key 1 names nothing any more");
}

TEST_CASE("imgui_textures: a render World made anew makes Dear ImGui's textures again, as they stand") {
    auto p = WithCamera();
    widget = [] { Panel("text", {0, 0}, {100, 100}, [] { ImGui::TextUnformatted("abc"); }); };
    Frames(*p, 3);
    REQUIRE(drawn.back().mapped.Find(1).has_value());
    auto replaced = p->ReplaceWorld("Render", {});
    REQUIRE_MESSAGE(static_cast<bool>(replaced), (replaced ? std::string() : replaced.error().message));
    drawn.clear();
    Frames(*p, 1, "[imgui-tex-anew]");
    REQUIRE(!drawn.empty());
    std::optional<R::TextureCreate> made;
    for (const R::TextureOp& op : drawn.back().asks) {
        if (const auto* create = std::get_if<R::TextureCreate>(&op)) made = *create;
    }
    REQUIRE_MESSAGE(made.has_value(), "[imgui-tex-anew] the new render World makes the atlas Dear ImGui already has");
    CHECK(drawn.back().mapped.Find(1) == made->id);
    CHECK_MESSAGE(ImguiPasses(drawn.back()).size() == 1, "[imgui-tex-anew] and the UI is drawn with it");
}

// ---- T0-h: the camera.

TEST_CASE("imgui_camera: drawn over the main target's camera of the largest order only, or the one named, or none") {
    auto p = Make();
    K::World& document = DocumentOf(*p);
    WindowOf(document, 200, 200, 2.0F);
    CameraAt(document, 1, 0);
    CameraAt(document, 2, 1, C::Viewport{{100, 0}, {100, 200}});
    widget = [] { Panel("p", {0, 0}, {40, 40}, [] { ImGui::TextUnformatted("x"); }); };
    Frames(*p, 3);
    std::vector<std::size_t> ui = ImguiPasses(drawn.back());
    REQUIRE_MESSAGE(ui.size() == 1, "[imgui-one-camera] one UI pass for two cameras: " << ui.size());
    const R::Pass2D& over = PassAt(drawn.back(), ui[0]);
    CHECK_MESSAGE((over.viewport && *over.viewport == R::PixelRect{100, 0, 100, 200}), "[imgui-largest-order] over the order-1 camera");
    CHECK((over.view && SameRect(*over.view, {0.0F, 0.0F, 50.0F, 100.0F})));

    document.ResourceMut<WI::ImguiCamera>()->camera = K::EntityId{1};
    Frames(*p, 2);
    ui = ImguiPasses(drawn.back());
    REQUIRE(ui.size() == 1);
    const R::Pass2D& named = PassAt(drawn.back(), ui[0]);
    CHECK_MESSAGE((named.viewport && *named.viewport == R::PixelRect{0, 0, 200, 200}), "[imgui-given-camera] over the camera named");

    document.ResourceMut<WI::ImguiCamera>()->camera.reset();
    for (const K::EntityId id : {K::EntityId{1}, K::EntityId{2}}) {
        C::Camera off = *document.Get<C::Camera>(id);
        off.active = false;
        document.Insert(id, off);
    }
    Frames(*p, 2);
    CHECK_MESSAGE(ImguiPasses(drawn.back()).empty(), "[imgui-no-camera] no camera, nothing drawn, no error");
    CHECK(!document.Resource<Img::ImguiFrame>()->camera.has_value());
}

TEST_CASE("imgui_camera: of two cameras of the same order, the larger entity (as world_ui and Bevy's DefaultUiCamera)") {
    auto p = Make();
    K::World& document = DocumentOf(*p);
    WindowOf(document, 200, 200, 2.0F);
    CameraAt(document, 2, 0, C::Viewport{{100, 0}, {100, 200}});
    CameraAt(document, 1, 0, C::Viewport{{0, 0}, {100, 200}});
    widget = [] { Panel("p", {0, 0}, {40, 40}, [] { ImGui::TextUnformatted("x"); }); };
    Frames(*p, 3);
    const std::vector<std::size_t> ui = ImguiPasses(drawn.back());
    REQUIRE(ui.size() == 1);
    const R::Pass2D& over = PassAt(drawn.back(), ui[0]);
    CHECK_MESSAGE((over.viewport && *over.viewport == R::PixelRect{100, 0, 100, 200}), "[imgui-tie-larger-entity] over entity 2");
}

// ---- T0-i: previews.

TEST_CASE("imgui_preview: ImGui::Image of a render target draws the render World's texture for it, after its camera") {
    auto p = Make();
    K::World& document = DocumentOf(*p);
    WindowOf(document, 200, 200, 2.0F);
    CameraAt(document, 1);
    const C::CameraTarget preview = document.ResourceMut<R::RenderTargets>()->Create(R::SourceTargetDesc{R::TargetSize{64, 32}});
    CameraAt(document, 2, -1, std::nullopt, preview);
    widget = [preview] {
        Panel("p", {0, 0}, {80, 60}, [preview] {
            ImGui::Image(ImTextureRef(static_cast<ImTextureID>(Img::ImguiTargetTexture(preview))), {32, 16});
        });
    };
    Frames(*p, 3);
    const R::TextureId* made = drawn.back().targets.Find(preview);
    REQUIRE_MESSAGE(made != nullptr, "the render World made a target for the preview");
    const R::TextureId target = *made;
    const std::vector<std::size_t> ui = ImguiPasses(drawn.back(), target);
    REQUIRE(ui.size() == 1);
    const R::Pass2D& pass = PassAt(drawn.back(), ui[0]);
    const bool shown = std::any_of(pass.draws.begin(), pass.draws.end(), [&](const R::Draw2D& d) { return d.texture == target; });
    CHECK_MESSAGE(shown, "[imgui-preview-draw] the image's draw samples the target made for the preview");
    std::optional<std::size_t> previewPass;
    for (std::size_t i = 0; i < drawn.back().commands.passes.size(); ++i) {
        const auto* p2 = std::get_if<R::Pass2D>(&drawn.back().commands.passes[i]);
        if (p2 != nullptr && p2->target == target && !previewPass) previewPass = i;
    }
    REQUIRE_MESSAGE(previewPass.has_value(), "the preview camera draws on its target");
    CHECK_MESSAGE(*previewPass < ui[0], "[imgui-preview-first] the preview is drawn before the UI that shows it");

    document.ResourceMut<R::RenderTargets>()->Release(preview);
    Frames(*p, 2);
    const std::vector<std::size_t> after = ImguiPasses(drawn.back(), target);
    REQUIRE(after.size() == 1);
    const R::Pass2D& later = PassAt(drawn.back(), after[0]);
    const bool still = std::any_of(later.draws.begin(), later.draws.end(), [&](const R::Draw2D& d) { return d.texture == target; });
    CHECK_MESSAGE(!still, "[imgui-preview-released] a target let go is an empty place, not an error");
}

TEST_CASE("imgui_preview: a preview whose camera draws after the UI's camera is an empty place, not a target sampled undrawn") {
    auto p = Make();
    K::World& document = DocumentOf(*p);
    WindowOf(document, 200, 200, 2.0F);
    CameraAt(document, 1);
    const C::CameraTarget preview = document.ResourceMut<R::RenderTargets>()->Create(R::SourceTargetDesc{R::TargetSize{64, 32}});
    CameraAt(document, 2, 1, std::nullopt, preview);
    widget = [preview] {
        Panel("p", {0, 0}, {80, 60}, [preview] {
            ImGui::Image(ImTextureRef(static_cast<ImTextureID>(Img::ImguiTargetTexture(preview))), {32, 16});
        });
    };
    Frames(*p, 3);
    const R::TextureId* target = drawn.back().targets.Find(preview);
    REQUIRE(target != nullptr);
    std::size_t samples = 0;
    for (const R::RenderPass& pass : drawn.back().commands.passes) {
        if (const auto* p2 = std::get_if<R::Pass2D>(&pass)) {
            samples += static_cast<std::size_t>(std::count_if(p2->draws.begin(), p2->draws.end(), [&](const R::Draw2D& d) { return d.texture == *target; }));
        }
    }
    CHECK_MESSAGE(samples == 0, "[imgui-preview-undrawn] no draw samples it");
}

// ---- T0-j: the context's scope.

namespace {
std::int64_t liveAllocations = 0;
void* CountedAlloc(const std::size_t size, void*) {
    ++liveAllocations;
    return std::malloc(size);
}
void CountedFree(void* pointer, void*) {
    if (pointer != nullptr) --liveAllocations;
    std::free(pointer);
}
} // namespace

TEST_CASE("imgui_context: two Products interleaved each use their own context, give the thread's back, and free it") {
    ImGuiMemAllocFunc previousAlloc = nullptr;
    ImGuiMemFreeFunc previousFree = nullptr;
    void* previousUser = nullptr;
    ImGui::GetAllocatorFunctions(&previousAlloc, &previousFree, &previousUser);
    REQUIRE(ImGui::GetCurrentContext() == nullptr);
    liveAllocations = 0;
    ImGui::SetAllocatorFunctions(&CountedAlloc, &CountedFree, nullptr);
    {
        auto a = WithCamera();
        auto b = std::unique_ptr<O::Product>();
        {
            // Make() resets the test's globals: build b by hand after a, with the same shape.
            O::ProductDescription d;
            d.name = "second";
            O::WorldDescription document;
            document.name = "Document";
            document.units = {"entity_ids", "world_time", "transform", "camera", "input", "window", "window_camera", "world_render", "world_imgui"};
            document.build = [](O::WorldSetup& s) { s.Registrar().AddSystem<&RunWidget>(At("TestWidget", O::DefaultSchedules::update)); };
            d.worlds.push_back(std::move(document));
            auto built = O::Product::Build(std::move(d), Units());
            REQUIRE(static_cast<bool>(built));
            b = std::move(*built);
        }
        widget = [] { Panel("p", {0, 0}, {40, 40}, [] { ImGui::TextUnformatted("x"); }); };
        Frames(*a, 1, "[imgui-context-set]");
        ImGuiContext* contextA = seenContext;
        CHECK_MESSAGE(ImGui::GetCurrentContext() == nullptr, "[imgui-context-given-back] none current after a's frame");
        Frames(*b, 1, "[imgui-context-set]");
        ImGuiContext* contextB = seenContext;
        CHECK_MESSAGE((contextA != nullptr && contextB != nullptr && contextA != contextB), "[imgui-context-own] each Product its own context");
        // Another context is current (the test's own): each frame uses the Product's and gives the test's back.
        ImGuiContext* foreign = ImGui::CreateContext();
        ImGui::SetCurrentContext(foreign);
        Frames(*a, 1, "[imgui-context-set]");
        CHECK_MESSAGE(seenContext == contextA, "[imgui-context-set] a's widget sees a's context");
        CHECK_MESSAGE(ImGui::GetCurrentContext() == foreign, "[imgui-context-given-back] the test's context is current again");
        Frames(*b, 1, "[imgui-context-set]");
        CHECK_MESSAGE(seenContext == contextB, "[imgui-context-set] b's widget sees b's context");
        CHECK(ImGui::GetCurrentContext() == foreign);
        ImGui::DestroyContext(foreign);
        CHECK(ImGui::GetCurrentContext() == nullptr);
        a.reset();
        Frames(*b, 1, "[imgui-context-set]");
        CHECK(seenContext == contextB);
        b.reset();
        CHECK_MESSAGE(ImGui::GetCurrentContext() == nullptr, "[imgui-context-none] none current after both are gone");
    }
    widget = nullptr;
    seenContext = nullptr;
    CHECK_MESSAGE(liveAllocations == 0, "[imgui-context-freed] every context's memory is freed with its World: " << liveAllocations);
    ImGui::SetAllocatorFunctions(previousAlloc, previousFree, previousUser);
}

// ---- T0-k: the font.

TEST_CASE("imgui_font: Japanese glyphs from the engine's font by default, no asset read") {
    // The default list's first font alone (BIZ UDPGothic has 日本語), nothing merged into it.
    WI::WorldImguiOptions options;
    options.fonts.resize(1);
    auto p = WithCamera(&options);
    bool found = false;
    widget = [&] {
        Panel("p", {0, 0}, {100, 100}, [] { ImGui::TextUnformatted("日本語"); });
        ImFontBaked* baked = ImGui::GetFontBaked();
        found = baked->FindGlyphNoFallback(static_cast<ImWchar>(U'日')) != nullptr &&
                baked->FindGlyphNoFallback(static_cast<ImWchar>(U'本')) != nullptr &&
                baked->FindGlyphNoFallback(static_cast<ImWchar>(U'語')) != nullptr;
    };
    Frames(*p, 2);
    CHECK_MESSAGE(found, "[imgui-font-cjk] 日本語 has glyphs of its own, not the fallback");
}

TEST_CASE("imgui_font: no font bytes, Dear ImGui's own font") {
    WI::WorldImguiOptions options;
    options.fonts.clear();
    auto p = WithCamera(&options);
    bool latin = false;
    bool kanji = true;
    widget = [&] {
        Panel("p", {0, 0}, {100, 100}, [] { ImGui::TextUnformatted("abc"); });
        ImFontBaked* baked = ImGui::GetFontBaked();
        latin = baked->FindGlyphNoFallback(static_cast<ImWchar>(U'a')) != nullptr;
        kanji = baked->FindGlyphNoFallback(static_cast<ImWchar>(U'日')) != nullptr;
    };
    Frames(*p, 2);
    CHECK_MESSAGE((latin && !kanji), "[imgui-font-own] Dear ImGui's font: Latin, no kanji");
}

TEST_CASE("imgui_font: by default the engine's fonts, BIZ UDPGothic and then Noto Sans CJK TC for what it lacks") {
    // BIZ UDPGothic (TrueType) has 確認ボタン and none of 說啟內戶她; Noto Sans CJK TC (CFF outlines, read by Dear
    // ImGui's stb_truetype) has them all.
    const std::u32string characters = U"確認ボタン說啟內戶她";
    constexpr std::size_t kFirstNotInBiz = 5;
    auto p = WithCamera();
    // Per character, the font source its glyph was loaded from (ImFontGlyph::SourceIdx, the order added); -1 none.
    std::vector<int> sources;
    widget = [&] {
        Panel("p", {0, 0}, {100, 100}, [] { ImGui::TextUnformatted("確認ボタン說啟內戶她"); });
        ImFontBaked* baked = ImGui::GetFont()->GetFontBaked(ImGui::GetFontSize());
        sources.clear();
        for (const char32_t character : characters) {
            const ImFontGlyph* glyph = baked->FindGlyphNoFallback(static_cast<ImWchar>(character));
            sources.push_back(glyph != nullptr ? static_cast<int>(glyph->SourceIdx) : -1);
        }
    };
    Frames(*p, 2);
    widget = nullptr;
    std::string seen;
    for (const int source : sources) seen += std::to_string(source) + " ";
    REQUIRE(sources.size() == characters.size());
    CHECK_MESSAGE(std::find(sources.begin(), sources.end(), -1) == sources.end(),
                  "[imgui-font-default] every character of 確認ボタン說啟內戶她 has a glyph: sources " << seen);
    // Source 0 is the font (BIZ UDPGothic), 1 the first fallback (Noto Sans CJK TC).
    CHECK_MESSAGE((sources[0] == 0 && sources[kFirstNotInBiz] == 1),
                  "[imgui-font-default-source] 確 from BIZ UDPGothic, 說 from Noto Sans CJK TC: sources " << seen);
    MESSAGE("imgui_font default sources (確認ボタン說啟內戶她): " << seen);
}

// A test font's bytes (tests/common/text/fonts), read once and kept for the life of the program: Dear ImGui reads them
// in place.
std::span<const std::byte> TestFontBytes(const char* path) {
    static std::map<std::string, std::vector<std::byte>> files;
    const auto [file, added] = files.try_emplace(path);
    if (added) {
        auto reader = GYO::Engine::OS::Files::FileReader::Open(path);
        REQUIRE_MESSAGE(static_cast<bool>(reader), path);
        const auto size = reader.value().Size();
        REQUIRE(static_cast<bool>(size));
        file->second.resize(static_cast<std::size_t>(size.value()));
        std::size_t at = 0;
        while (at < file->second.size()) {
            const auto read = reader.value().Read(std::span<std::byte>(file->second).subspan(at));
            REQUIRE(static_cast<bool>(read));
            REQUIRE(read.value() > 0);
            at += read.value();
        }
    }
    return file->second;
}

TEST_CASE("imgui_font: the fonts after the first are merged into it, in order, for the characters it lacks") {
    // GyoTextTestLatin has A and no kana; GyoTextTestKana and the engine's first font both have の; only the engine's
    // has 語.
    constexpr ImWchar kLatin = static_cast<ImWchar>(U'A');
    constexpr ImWchar kKana = static_cast<ImWchar>(U'の');
    constexpr ImWchar kLibraryOnly = static_cast<ImWchar>(U'語');
    struct Found {
        bool latin = false;
        bool kana = false;
        // The font source the kana glyph was loaded from (ImFontGlyph::SourceIdx, the order added); -1 when none.
        int kanaSource = -1;
        int libraryOnlySource = -1;
    };
    const auto glyphsOf = [&](const WI::WorldImguiOptions& options) {
        auto p = WithCamera(&options);
        Found found;
        widget = [&] {
            Panel("p", {0, 0}, {100, 100}, [] { ImGui::TextUnformatted("A\xE3\x81\xAE"); });
            // Loads the glyph at the size drawn if one of the font's sources has it; null if none does.
            ImFontBaked* baked = ImGui::GetFont()->GetFontBaked(ImGui::GetFontSize());
            const ImFontGlyph* latin = baked->FindGlyphNoFallback(kLatin);
            const ImFontGlyph* kana = baked->FindGlyphNoFallback(kKana);
            const ImFontGlyph* libraryOnly = baked->FindGlyphNoFallback(kLibraryOnly);
            found.latin = latin != nullptr;
            found.kana = kana != nullptr;
            found.kanaSource = kana != nullptr ? static_cast<int>(kana->SourceIdx) : -1;
            found.libraryOnlySource = libraryOnly != nullptr ? static_cast<int>(libraryOnly->SourceIdx) : -1;
        };
        Frames(*p, 2);
        widget = nullptr;
        return found;
    };

    WI::WorldImguiOptions alone;
    alone.fonts = {TestFontBytes(GYO_IMGUI_TEST_LATIN_FONT)};
    const Found without = glyphsOf(alone);
    CHECK_MESSAGE((without.latin && !without.kana), "[imgui-font-fallback] the Latin font alone: A, no の");

    WI::WorldImguiOptions merged;
    merged.fonts = {TestFontBytes(GYO_IMGUI_TEST_LATIN_FONT), TestFontBytes(GYO_IMGUI_TEST_KANA_FONT),
                    GYO::Engine::DefaultFonts::Fonts()[0].bytes};
    const Found with = glyphsOf(merged);
    CHECK_MESSAGE(with.latin, "[imgui-font-fallback] A from the font");
    CHECK_MESSAGE(with.kana, "[imgui-font-fallback] の is a glyph of the font, loaded from a fallback");
    // Sources in the order merged: 0 the Latin font, 1 the Kana font, 2 the engine's first font (語 tells which one that is).
    // Both fallbacks have の: the first merged gives it.
    CHECK_MESSAGE((with.libraryOnlySource == 2 && with.kanaSource == 1),
                  "[imgui-font-fallback-order] の from the Kana font, merged first: の " << with.kanaSource
                      << ", 語 " << with.libraryOnlySource);
}

// ---- T0-l: imgui.ini.

// The user's data directory (UserDataDirectory, made when missing) is core/os's and tested there: these cases never
// reach it, so nothing is left in the user's directory.
TEST_CASE("imgui_settings: imgui.ini in the directory given, or none when there is no place for it") {
    const std::string directory = std::string(GYO_IMGUI_TEST_DIR) + "/imgui_settings";
    const std::string ini = directory + "/imgui.ini";
    REQUIRE(static_cast<bool>(GYO::Engine::OS::Files::CreateDirectories(directory)));
    static_cast<void>(GYO::Engine::OS::Files::RemoveFile(ini));
    std::string file;
    const auto record = [&] {
        const char* name = ImGui::GetIO().IniFilename;
        file = name != nullptr ? name : "";
    };
    {
        WI::WorldImguiOptions options;
        options.settingsDirectory = directory;
        auto p = WithCamera(&options);
        widget = record;
        Frames(*p, 2);
        CHECK_MESSAGE(file == ini, "[imgui-ini-directory] " << file);
    }
    const auto written = GYO::Engine::OS::Files::Exists(ini);
    CHECK_MESSAGE((written && *written), "[imgui-ini-written] Dear ImGui keeps it when the World goes");
    {
        WI::WorldImguiOptions options;
        options.settingsApplication = "not/one/name";
        auto p = WithCamera(&options);
        widget = record;
        Frames(*p, 1);
        CHECK_MESSAGE(file.empty(), "[imgui-ini-none] no directory to be had: not kept, no error");
    }
    {
        auto p = WithCamera();
        widget = record;
        Frames(*p, 1);
        CHECK_MESSAGE(file.empty(), "[imgui-ini-none] nothing asked: not kept");
    }
}

} // namespace GYO::Plugins::ImguiRender
