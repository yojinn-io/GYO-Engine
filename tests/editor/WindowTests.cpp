// The editor's window without a backend: its Product with no sdl_* unit. The mouse and the keys come as a backend sends
// them; what is drawn is read from the render World's commands.
#include "EditorWindow.hpp"

#include "AssetsExample.hpp"
#include "GoxExample.hpp"
#include "NewMapExample.hpp"
#include "RoutesExample.hpp"
#include "SoundsExample.hpp"

#include "AssertTestSupport.hpp"
#include "audio_preview/PreviewPlayer.hpp"
#include "editor/foundation/gui/Handles.hpp"
#include "editor/foundation/gui/Icons.hpp"
#include "editor/foundation/gui/Look.hpp"
#include "engine/audio/AudioFormat.hpp"
#include "engine/audio/Mixer.hpp"
#include "engine/camera/Camera.hpp"
#include "engine/input/Input.hpp"
#include "engine/input/InputModule.hpp"
#include "engine/orchestration/Orchestration.hpp"
#include "engine/orchestration/RegisteredUnits.hpp"
#include "engine/render/RenderCommands.hpp"
#include "engine/render/RenderTargets.hpp"
#include "engine/render_world/RenderWorldModule.hpp"
#include "engine/time/MonotonicClock.hpp"
#include "plugins/imgui/ImguiFrame.hpp"
#include "plugins/world_imgui/WorldImguiPlugin.hpp"

#include <imgui_internal.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <functional>
#include <map>
#include <numbers>
#include <thread>
#include <utility>
#include <variant>
#include <vector>

using namespace editor;
using namespace editor_tests;
namespace fs = std::filesystem;

namespace {

namespace Audio = GYO::Engine::Audio;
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

using Event = std::variant<I::CursorMoved, I::MouseButtonInput, I::MouseWheel, I::KeyboardInput, I::TextCommitted, W::WindowCloseRequested>;

std::vector<Event> eventsToSend;
std::size_t piecesDrawn = 0; // in the last frame, into the map's picture
bool showsPicture = false;   // in the last frame, the window the map's picture
bool isDrawable = true;      // the last frame, by a GPU: nothing is shown that was not drawn before
std::string said;            // in the last frame, by the window's widgets
using Ids = std::vector<std::uint64_t>;
// A widget by the part of the window it is in, and its name after those it is under.
using Widget = std::vector<std::string>;
Widget toPress; // as the keyboard would
std::function<void()> alsoDraw; // once, before the window
ImGuiContext* context = nullptr; // the window's; it is the current one while its frame is made

const ImGuiWindow* FindPart(const std::string& wanted) {
    const auto& windows = context->Windows;
    const auto part = std::find_if(windows.begin(), windows.end(), [&](const ImGuiWindow* window) {
        const std::string_view name = window->Name;
        return window->WasActive && (name == wanted || name.find("/" + wanted + "_") != std::string_view::npos);
    });
    return part != windows.end() ? *part : nullptr;
}

const ImGuiWindow& PartOf(const Widget& widget) {
    const ImGuiWindow* part = FindPart(widget.front());
    REQUIRE(part != nullptr);
    return *part;
}

ImGuiID IdOf(const Widget& widget) {
    ImGuiID id = PartOf(widget).ID;
    for (std::size_t i = 1; i < widget.size(); ++i) id = ImHashStr(widget[i].c_str(), 0, id);
    return id;
}

K::SystemResult SendEvents(K::MessageWriter<I::CursorMoved> moved, K::MessageWriter<I::MouseButtonInput> button,
                           K::MessageWriter<I::MouseWheel> wheel, K::MessageWriter<I::KeyboardInput> key,
                           K::MessageWriter<I::TextCommitted> text, K::MessageWriter<W::WindowCloseRequested> close) {
    for (const Event& event : std::exchange(eventsToSend, {})) {
        if (const auto* a = std::get_if<I::CursorMoved>(&event)) moved.Send(*a);
        if (const auto* b = std::get_if<I::MouseButtonInput>(&event)) button.Send(*b);
        if (const auto* c = std::get_if<I::MouseWheel>(&event)) wheel.Send(*c);
        if (const auto* d = std::get_if<I::KeyboardInput>(&event)) key.Send(*d);
        if (const auto* e = std::get_if<I::TextCommitted>(&event)) text.Send(*e);
        if (const auto* f = std::get_if<W::WindowCloseRequested>(&event)) close.Send(*f);
    }
    return {};
}

K::SystemResult BeforeWindow() {
    context = ImGui::GetCurrentContext();
    if (const auto press = std::exchange(toPress, {}); !press.empty()) ImGui::ActivateItemByID(IdOf(press));
    if (const auto draw = std::exchange(alsoDraw, nullptr)) draw();
    ImGui::LogToBuffer(0);
    return {};
}

K::SystemResult AfterWindow() {
    said = ImGui::GetCurrentContext()->LogBuffer.c_str();
    std::erase(said, '\r'); // on Windows ImGui ends a line of its log with both
    ImGui::LogFinish();
    return {};
}

std::vector<R::Instance3D> pieces;

K::SystemResult Record(K::Res<R::RenderCommands> commands, K::Res<R::RenderTextures> textures) {
    isDrawable = !R::FirstUnwrittenRead(*commands, *textures);
    showsPicture = false;
    piecesDrawn = 0;
    pieces.clear();
    for (const R::RenderPass& any : commands->passes) {
        if (const auto* pass = std::get_if<R::Pass3D>(&any); pass != nullptr && pass->target) {
            for (const R::Draw3D& draw : pass->draws) piecesDrawn += draw.instanceCount;
            pieces.insert(pieces.end(), pass->instances.begin(), pass->instances.end());
        }
        if (const auto* pass = std::get_if<R::Pass2D>(&any)) {
            showsPicture |= std::ranges::any_of(pass->draws, [&](const R::Draw2D& draw) { return textures->FindTarget(draw.texture) != nullptr; });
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

// hasMixer: one to play on, which nothing takes the sound from but the test.
std::unique_ptr<O::Product> Build(const app::EditorPaths& paths, const bool hasMixer) {
    O::ProductDescription description = app::DescribeEditor(paths, false);
    if (hasMixer) {
        description.configure = [configure = description.configure](O::ProductSetup& setup) {
            setup.Buffer().Create<Audio::Mixer>(Need(Audio::Mixer::Create(audio_preview::PreviewMixerConfig())));
            configure(setup);
        };
    }
    REQUIRE(description.worlds.size() == 2);
    // imgui.ini beside the rest of what a test keeps, and not the user's own.
    GYO::Plugins::WorldImgui::WorldImguiOptions imgui;
    imgui.settingsDirectory = paths.userFolder;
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
    explicit User(const fs::path& root, const std::string& game = {}, const bool hasMixer = false) : product_(Build({Utf8(root / "user"), game}, hasMixer)) {}

    void Frames(const int count) {
        const GYO::Test::ScopedAssertionHandler scope;
        for (int i = 0; i < count; ++i) {
            const auto ran = product_->RunFrame();
            REQUIRE_MESSAGE(ran.has_value(), (ran ? std::string() : GYO::Engine::Base::Describe(ran.error())));
            REQUIRE(isDrawable);
            std::this_thread::sleep_for(rest);
        }
    }
    std::chrono::milliseconds rest{0}; // after each frame: what goes on beside is done by the next one
    // Until what was asked is drawn.
    void Settle() { Frames(5); }
    // The game answers in its own time.
    void Until(const std::function<bool()>& come) {
        const auto end = std::chrono::steady_clock::now() + std::chrono::seconds(20);
        while (!come()) {
            REQUIRE(std::chrono::steady_clock::now() < end);
            Frames(1);
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
    }

    // The loudest of the next 0.1 s that would come out of the device.
    int Hear() {
        std::vector<std::int16_t> out(std::size_t{4800} * Audio::kChannels);
        product_->Buffer().Find<Audio::Mixer>()->Render(GYO::Engine::Base::Span<std::int16_t>(out.data(), out.size()), GYO::Engine::Time::Now());
        return *std::ranges::max_element(out);
    }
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
    // Where the picture shows a point.
    void MoveTo(const Math::Vec3 point) {
        const auto& eye = World().ResourceMut<level::gui::Picture>()->eye;
        REQUIRE(eye.has_value());
        const auto camera = C::Compute(C::Camera{}, C::Projection{Gui::Projection()}, &eye->size);
        const auto pixel = C::WorldToViewport(camera, GYO::Engine::Transform::GlobalTransform{ToMatrix(eye->at)}, point);
        REQUIRE(pixel.has_value());
        MoveTo(pixel->x - static_cast<float>(eye->size.physicalSize.x) / 2, pixel->y - static_cast<float>(eye->size.physicalSize.y) / 2);
    }
    void MoveOver(const Widget& widget) {
        const ImRect place = PartOf(widget).Rect();
        const auto isAt = [&](const float x, const float down) {
            at_ = {place.Min.x + x, place.Min.y + down};
            Send(I::CursorMoved{at_});
            return context->HoveredId == IdOf(widget);
        };
        if (const auto was = foundAt_.find(widget); was != foundAt_.end() && isAt(was->second.x, was->second.y)) return;
        const ImRect around = Around(widget);
        std::vector<float> across{0.25F, 0.75F, 0.5F, 0.9F};
        for (float x = place.GetWidth(); x > 0; x -= 24) across.push_back(x / place.GetWidth()); // a small one
        for (const float x : across) {
            for (float down = 4; down < place.GetHeight(); down += 8) {
                if (!around.Contains(ImVec2{place.Min.x + place.GetWidth() * x, place.Min.y + down})) continue;
                if (!isAt(place.GetWidth() * x, down)) continue;
                foundAt_[widget] = {place.GetWidth() * x, down};
                return;
            }
        }
        if (isAt(around.GetCenter().x - place.Min.x, around.GetCenter().y - place.Min.y)) return; // one between two of them
        FAIL("there is no " << widget.back());
    }
    // Whether it is the second of a double click is said here: how long ago the last one was is up to how fast this machine is.
    void Press(const MouseButton button, const bool isSecond = false) {
        context->IO.MouseDoubleClickTime = isSecond ? 3600.0F : 0.0F;
        Send(I::MouseButtonInput{button, ButtonState::Pressed, at_});
    }
    void Release(const MouseButton button) { Send(I::MouseButtonInput{button, ButtonState::Released, at_}); }
    void Click() {
        Press(MouseButton::Left);
        Release(MouseButton::Left);
    }
    void Drag(const MouseButton button, const float right, const float down) {
        MoveTo(0, 0);
        Press(button);
        MoveTo(right, down);
        Release(button);
    }
    void MoveBy(const float right, const float down = 0) {
        at_.x += right;
        at_.y += down;
        Send(I::CursorMoved{at_});
    }
    ImVec2 Mouse() const { return {at_.x, at_.y}; }
    // From the mouse, which is on it, to its left end: how far it can be pressed.
    int WidthOf(const ImGuiID widget) {
        int width = 0;
        for (; context->HoveredId == widget; ++width) MoveBy(-1);
        return width;
    }
    void Wheel(const float lines) { Send(I::MouseWheel{{0, lines}}); }
    void Key(const KeyCode key, const ButtonState state) {
        I::KeyboardInput input;
        input.keyCode = key;
        input.state = state;
        const auto modifier = [&](const KeyCode one, const I::KeyModifier is) {
            if (key == one) held_[is] = state == ButtonState::Pressed;
            if (held_[is]) input.modifiers.Add(is);
        };
        modifier(KeyCode::ShiftLeft, I::KeyModifier::Shift);
        modifier(KeyCode::AltLeft, I::KeyModifier::Alt);
        modifier(KeyCode::ControlLeft, I::KeyModifier::Control);
        modifier(KeyCode::SuperLeft, I::KeyModifier::Super);
        Send(input);
    }
    void Tap(const KeyCode key) {
        Key(key, ButtonState::Pressed);
        Key(key, ButtonState::Released);
    }
    void Command(const KeyCode key) {
        // A Mac's text fields know no other key than its own.
        const KeyCode held = context->IO.ConfigMacOSXBehaviors ? KeyCode::SuperLeft : KeyCode::ControlLeft;
        Key(held, ButtonState::Pressed);
        Tap(key);
        Key(held, ButtonState::Released);
    }
    // Over a number, and types another.
    void Enter(const Widget& widget, const std::string& text) {
        MoveOver(widget);
        Press(MouseButton::Left);
        Release(MouseButton::Left);
        Press(MouseButton::Left, true);
        Release(MouseButton::Left);
        if (std::ranges::any_of(text, [](const char one) { return static_cast<unsigned char>(one) >= 0x80; })) return Type(text);
        for (const char one : text) Type(std::string(1, one)); // a value after each
    }
    void Activate(Widget widget) {
        toPress = std::move(widget);
        Frames(3);
    }
    void Type(std::string text) { Send(I::TextCommitted{std::move(text)}); }
    void CloseWindow() { Send(W::WindowCloseRequested{W::CloseSource::Window, {}}); }
    // As one who closes the console the editor was started from.
    void EndProcess() { Send(W::WindowCloseRequested{W::CloseSource::Shutdown, {}}); }

private:
    // A little more than the widget, as ImGui frames one that is asked for; all of its part where it frames none.
    // To try the mouse in all of a part takes thousands of frames when the widget is small.
    ImRect Around(const Widget& widget) {
        alsoDraw = [&widget] { ImGui::DebugLocateItem(IdOf(widget)); };
        Frames(1);
        const ImGuiViewportP& viewport = *context->Viewports[0];
        ImRect around(FLT_MAX, FLT_MAX, -FLT_MAX, -FLT_MAX);
        if (viewport.BgFgDrawListsLastFrame[1] == context->FrameCount) {
            const ImVector<ImDrawVert>& corners = viewport.BgFgDrawLists[1]->VtxBuffer;
            for (int i = 0; i + 4 < corners.Size; ++i) around.Add(corners[i].pos); // the last four are a line to the mouse
        }
        return around.Min.x <= around.Max.x ? around : PartOf(widget).Rect();
    }
    void Send(Event event) {
        eventsToSend.push_back(std::move(event));
        Frames(2);
    }

    std::unique_ptr<O::Product> product_;
    Math::Vec2 at_{};
    std::map<Widget, ImVec2> foundAt_; // in its part of the window, to be tried first the next time
    std::map<I::KeyModifier, bool> held_;
};

// The corners of what the window draws, without what is cut away whole.
std::vector<ImVec2> Drawn(const std::function<bool(const ImDrawCmd&, const ImDrawVert&)>& isWanted) {
    std::vector<ImVec2> all;
    for (const ImGuiWindow* window : context->Windows) {
        if (!window->WasActive) continue;
        const ImDrawList& list = *window->DrawList;
        for (const ImDrawCmd& command : list.CmdBuffer) {
            if (command.ClipRect.x >= command.ClipRect.z || command.ClipRect.y >= command.ClipRect.w) continue;
            std::vector<unsigned> corners(list.IdxBuffer.Data + command.IdxOffset, list.IdxBuffer.Data + command.IdxOffset + command.ElemCount);
            std::ranges::sort(corners);
            const auto rest = std::ranges::unique(corners);
            corners.erase(rest.begin(), rest.end());
            for (const unsigned corner : corners) {
                const ImDrawVert& one = list.VtxBuffer[static_cast<int>(command.VtxOffset + corner)];
                if (isWanted(command, one)) all.push_back(one.pos);
            }
        }
    }
    return all;
}

std::vector<ImVec2> Drawn(const ImU32 color) {
    return Drawn([color](const ImDrawCmd&, const ImDrawVert& one) { return one.col == color; });
}

bool Has(const ImU32 color) { return !Drawn(color).empty(); }

// Where each letter of a part of the window is: a picture with four corners, which a plain area is not.
std::vector<ImRect> LettersIn(const ImGuiWindow& part) {
    const ImDrawList& list = *part.DrawList;
    std::vector<ImRect> letters;
    for (const ImDrawCmd& command : list.CmdBuffer) {
        for (unsigned i = 0; i + 6 <= command.ElemCount; i += 3) {
            const ImDrawIdx* const corners = list.IdxBuffer.Data + command.IdxOffset + i;
            const ImDrawVert& first = list.VtxBuffer[static_cast<int>(command.VtxOffset + corners[0])];
            const ImDrawVert& across = list.VtxBuffer[static_cast<int>(command.VtxOffset + corners[2])];
            if (corners[3] != corners[0] || corners[4] != corners[2] || first.uv.x == across.uv.x || first.uv.y == across.uv.y) continue;
            letters.emplace_back(first.pos, across.pos);
        }
    }
    return letters;
}

// There is no bold font: a letter is drawn again a pixel beside.
bool IsAnyBold() {
    return std::ranges::any_of(context->Windows, [](const ImGuiWindow* const part) {
        if (!part->WasActive) return false;
        const std::vector<ImRect> letters = LettersIn(*part);
        return std::ranges::any_of(letters, [&](const ImRect& one) {
            return std::ranges::any_of(letters, [&](const ImRect& other) {
                return other.Min.y == one.Min.y && std::abs(other.Min.x - one.Min.x - 1) < 0.1F && std::abs(other.GetWidth() - one.GetWidth()) < 0.01F;
            });
        });
    });
}

// No word is over another. The pictures of letters beside each other may meet at their edges.
bool IsTextApart(const ImGuiWindow& part) {
    const std::vector<ImRect> letters = LettersIn(part);
    REQUIRE_FALSE(letters.empty());
    for (std::size_t i = 0; i < letters.size(); ++i) {
        for (std::size_t other = i + 1; other < letters.size(); ++other) {
            ImRect both = letters[i];
            both.ClipWith(letters[other]);
            if (both.GetWidth() > 0 && both.GetHeight() > 0 && both.GetArea() > 0.3F * std::min(letters[i].GetArea(), letters[other].GetArea())) return false;
        }
    }
    return true;
}

// From the south and above, so that both sides of the wall are seen.
void LookDown(User& user, const std::string& map = "town") {
    LastView above;
    above.map = map;
    above.eye = {5, 14, -3};
    above.pitch = 1.0;
    user.Map().LookFrom(above);
    user.Settle();
}

Placement PlaceOf(User& user, const std::uint64_t id) {
    const auto& level = user.Map().Document();
    const auto object = level.Objects().Find(id);
    REQUIRE(object != nullptr);
    return *level::PlaceOf(*level.Game().description.FindKind(object->Kind()), object->Data());
}

std::string Data(User& user, const std::uint64_t id) {
    const auto object = user.Map().Document().Objects().Find(id);
    REQUIRE(object != nullptr);
    return object->Text();
}

// Where the game's stand-in finds what it is to do (InspectProbe.cpp).
fs::path GivenOf(const fs::path& root) {
    return Workspace(Utf8(root / "user"), "object_fps_pvp", Need(OpenProject(ProjectFolder(root))).folder, Utf8(ContentFolder(root))).Folder();
}

// The game's program answers every question with these problems.
void BuildGame(const fs::path& root, const std::string& problems = "[]", const std::string& warnings = "[]") {
    WriteFile(root / "build/target/_build/core/content/object_fps_pvp/bake.json",
              std::string(R"({"version": 1, "programs": {"inspect": ")") + GYO_EDITOR_INSPECT_PROBE + R"(", "main": ")" + GYO_EDITOR_INSPECT_PROBE +
                  R"("}, "command": [")" + GYO_EDITOR_INSPECT_PROBE + R"(", "update", ")" + Utf8(GivenOf(root)) + "\"]}");
    WriteFile(GivenOf(root) / "given_play_answer.json", ReadFile(kContract / "play_answer.json"));
    WriteFile(GivenOf(root) / "given_answer.json",
              R"({"schema": "gyo.check_answer", "version": 1, "checked": ["scenes/town.json"], "problems": )" + problems + R"(, "warnings": )" + warnings + "}");
    WriteFile(GivenOf(root) / "given_description.json", ReadFile(DescriptionPath(ProjectFolder(root))));
}

bool Says(const std::string_view text) { return said.find(text) != std::string::npos; }
// What is said from the one to the next other after it.
std::string_view SaidFrom(const std::string_view from, const std::string_view to) {
    const std::size_t at = said.find(from);
    REQUIRE(at != std::string::npos);
    return std::string_view(said).substr(at, said.find(to, at) - at);
}
int HowOften(const std::string_view text) {
    int count = 0;
    for (std::size_t at = said.find(text); at != std::string::npos; at = said.find(text, at + text.size())) ++count;
    return count;
}

// Of a button that is only an icon, but for a part of a pixel.
int SquareSide() { return static_cast<int>(context->FontSize + context->Style.FramePadding.y * 2) - 1; }

constexpr ImU32 kXColor = IM_COL32(214, 62, 62, 255); // of the arrow along it
constexpr ImU32 kRingColor = IM_COL32(150, 84, 190, 255);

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
        CHECK(piecesDrawn == 4);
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
    // How deep it is nobody knows.
    WriteFile(ContentFolder(root) / "maps/town.json",
              R"({"id": "town", "map": "sample.map.town", "scene": "scenes/town.json", "width": 16, "floor": 2.5})");
    User other(root, ProjectFolder(root));
    other.Settle();
    CHECK(piecesDrawn == kAll);
}

// The game does not answer while it is there.
fs::path WaitOf(const fs::path& root) {
    return GivenOf(root) / "given_wait";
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
    CHECK(Says("最近開いたゲーム"));
    user.Activate({"start", "##" + user.Window().Game()->folder});
    user.Settle();
    CHECK_FALSE(Says("最近開いたゲーム"));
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
    for (int frame = 0; frame < 5; ++frame) {
        user.Frames(1);
        CHECK(Says(first));
        CHECK(user.Window().Game()->folder == second);
    }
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
    CHECK(user.Map().Chosen() == Ids{801});
    user.Click();
    CHECK(user.Map().Chosen() == Ids{803});
    user.Click();
    CHECK(user.Map().Chosen() == Ids{801});
    user.MoveTo(20, 0);
    user.Click();
    CHECK(user.Map().Chosen() == Ids{801});
    user.MoveTo(0, -200);
    user.Click();
    CHECK(user.Map().Chosen().empty());
    // A click that adds is not the first of two that go behind.
    user.MoveTo(0, 0);
    user.Key(KeyCode::ShiftLeft, ButtonState::Pressed);
    user.Click();
    user.Key(KeyCode::ShiftLeft, ButtonState::Released);
    CHECK(user.Map().Chosen() == Ids{801});
    user.Click();
    CHECK(user.Map().Chosen() == Ids{801});
    user.Map().Choose({12345}); // there is none
    CHECK(user.Map().Chosen().empty());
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
    user.Map().Choose({801});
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

    user.Map().Choose({801});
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
    CHECK(user.Map().Chosen() == Ids{801});

    // Without a middle button.
    user.Key(KeyCode::AltLeft, ButtonState::Pressed);
    user.Map().AimAtChosen();
    before = view();
    user.Drag(MouseButton::Left, 80, 0);
    CHECK(std::abs(view().yaw - before.yaw) > 0.1F);
    CHECK(OffMiddle(view(), kChest801) < 1e-3F);
    CHECK(user.Map().Chosen() == Ids{801});
    // What was looked at stays in the middle, chosen or not.
    user.Map().AimAtChosen();
    user.Map().Choose({});
    user.Drag(MouseButton::Left, -80, 0);
    CHECK(OffMiddle(view(), kChest801) < 1e-3F);
    user.Map().Choose({801});
    user.Key(KeyCode::AltLeft, ButtonState::Released);

    // A key while a menu is open is not the view's.
    user.Activate({"bar", "##game"});
    user.Tap(KeyCode::Escape);
    CHECK(user.Map().Chosen() == Ids{801});
    user.MoveTo(0, 0);
    user.Click();
    user.Map().Choose({801});
    user.Tap(KeyCode::Escape);
    CHECK(user.Map().Chosen().empty());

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

TEST_CASE("the wheel goes nearer to a point and back to where it began, from two cells to all of the map") {
    const auto root = MakeTown("window-wheel"); // cells of 1 m
    User user(root, ProjectFolder(root));
    user.Settle();
    user.MoveTo(0, 0);
    const auto view = [&] { return user.Map().View(); };
    const auto look = [&](const std::array<double, 3> eye, const double yaw, const double pitch) {
        LastView from;
        from.map = "town";
        from.eye = eye;
        from.yaw = yaw;
        from.pitch = pitch;
        user.Map().LookFrom(from);
        user.Frames(1);
    };
    const auto toSolid = [&] {
        return user.Map().Document().Walls().SolidAt({view().eye, Math::Rotate(TransformOf(view()).rotation, {0, 0, 1})}).value_or(-1);
    };
    const auto seesAll = [&] {
        const ImVec2 size = PartOf({"view"}).Size;
        return std::ranges::all_of(std::array{Math::Vec3{0, 1, 0}, Math::Vec3{16, 1, 0}, Math::Vec3{0, 1, 16}, Math::Vec3{16, 1, 16}},
                                   [&](const Math::Vec3 corner) { return Gui::Sees(view(), corner, size.x / size.y); });
    };
    CHECK(seesAll());
    const auto first = view();
    const float away = toSolid();
    user.Wheel(5);
    CHECK(toSolid() == doctest::Approx(away * std::pow(0.9F, 5.0F)).epsilon(1e-3));
    user.Wheel(-5);
    CHECK(Math::Length(view().eye - first.eye) < 1e-2F);
    user.Wheel(200);
    CHECK(toSolid() == doctest::Approx(2).epsilon(1e-3));
    user.Wheel(-200);
    CHECK(seesAll());
    const auto farthest = view();
    user.Wheel(-5);
    CHECK(Math::Length(view().eye - farthest.eye) < 1e-3F);

    // The chosen thing stays where it is in the view, and the eye outside of it.
    look({4, 5, -4}, 0, 0.4);
    user.Map().Choose({801});
    const float aside = OffMiddle(view(), kChest801);
    CHECK(aside > 0.1F);
    user.Wheel(3);
    CHECK(OffMiddle(view(), kChest801) == doctest::Approx(aside).epsilon(1e-3));
    user.Wheel(200);
    CHECK(Math::Length(view().eye - kChest801) == doctest::Approx(2 + Math::Length(Math::Vec3{0.5F, 0.3F, 0.3F})).epsilon(1e-3));
    // With it behind, straight ahead.
    look({4, 5, -4}, std::numbers::pi, 0.4);
    const auto behind = view();
    user.Wheel(1);
    CHECK(OffMiddle(behind, view().eye) < 1e-3F);
    // One that comes into the view on the way out does not take the way back.
    look({8.5, 5, -4}, 0, 0.4);
    const auto beside = view();
    const auto seesIt = [&] { return Gui::Sees(view(), kChest801, PartOf({"view"}).Size.x / PartOf({"view"}).Size.y); };
    CHECK_FALSE(seesIt());
    user.Wheel(-7);
    CHECK(seesIt());
    user.Wheel(7);
    CHECK(Math::Length(view().eye - beside.eye) < 1e-2F);
    // An eye that is nearer already is not thrown back.
    look({2, 1.8, 2}, 0, 0.4);
    const auto close = view();
    user.Wheel(1);
    CHECK(Math::Length(view().eye - close.eye) < 1e-3F);
    user.Map().Choose({});
    // Down to what is left of the wall once it is cut.
    look({6.5, 10, 8}, 0, 1.5);
    user.Wheel(1);
    user.Wheel(-1);
    user.Map().CutAt(2);
    user.Wheel(200);
    CHECK(view().eye.y == doctest::Approx(4).epsilon(0.02));
    user.Map().CutAt(1000);

    // As far from the point when the view is moved aside; what is in the middle once the head has turned.
    look({4, 5, -4}, 0, 0.4);
    user.Wheel(2);
    user.Key(KeyCode::ShiftLeft, ButtonState::Pressed);
    user.Drag(MouseButton::Middle, 80, 0);
    user.Key(KeyCode::ShiftLeft, ButtonState::Released);
    const auto moved = view();
    user.Wheel(6);
    user.Wheel(-6);
    CHECK(Math::Length(view().eye - moved.eye) < 1e-2F);
    look({2, 1.5, 8}, 0, 0);
    user.Wheel(1);
    user.Wheel(-1);
    user.Drag(MouseButton::Right, 314, 0); // to the wall, at x = 6
    user.MoveTo(0, 0);
    user.Wheel(200);
    CHECK(view().eye.x == doctest::Approx(4).epsilon(1e-2));

    // All of the map again, with the person where it was put.
    const auto person = [] {
        const auto body = std::ranges::find_if(pieces, [](const R::Instance3D& one) { return one.color.r == 70 && one.color.g == 105; });
        REQUIRE(body != pieces.end());
        return Math::TransformPoint(body->world, {});
    };
    look({4, 5, -4}, 0, 0.4);
    user.Settle();
    const Math::Vec3 stood = person();
    user.Tap(KeyCode::Digit0);
    user.Settle();
    CHECK(Math::Length(view().eye - first.eye) < 1e-3F);
    CHECK(view().yaw == first.yaw);
    CHECK(view().pitch == first.pitch);
    CHECK(Math::Length(person() - stood) < 1e-3F);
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
        CHECK(showsPicture);
    }
    CHECK_FALSE(shown() == first);
    user.Settle();
    // All of the view is the picture.
    const auto corners = Drawn([picture = GYO::Plugins::Imgui::ImguiTargetTexture(shown())](const ImDrawCmd& command, const ImDrawVert&) {
        return command.GetTexID() == static_cast<ImTextureID>(picture);
    });
    const ImRect view = PartOf({"view"}).Rect();
    CHECK(corners.size() == 4);
    CHECK(std::ranges::any_of(corners, [&](const ImVec2 at) { return at.x == view.Min.x && at.y == view.Min.y; }));
    CHECK(std::ranges::any_of(corners, [&](const ImVec2 at) { return at.x == view.Max.x && at.y == view.Max.y; }));
    CHECK(user.World().ResourceMut<R::RenderTargets>()->Find(first) == nullptr);
    CHECK(piecesDrawn == kAll);
    // The problems take a part of its height, and give it back.
    for (int turn = 0; turn < 2; ++turn) {
        const auto before = shown();
        toPress = {"bar", "###problems"};
        for (int frame = 0; frame < 4; ++frame) {
            user.Frames(1);
            CHECK(showsPicture);
        }
        CHECK_FALSE(shown() == before);
    }
}

TEST_CASE("the list finds a thing in either language, and choosing in it is choosing") {
    const auto root = MakeTown("window-list");
    User user(root, ProjectFolder(root));
    user.Settle();
    user.Map().Choose({804});
    user.Map().CutAt(0); // no names in the view
    user.Settle();
    CHECK(Says("宝箱"));
    CHECK(Says("<unknown>\n> portals")); // only the scene has it
    CHECK(Says("<chest>\n> 宝箱"));
    CHECK(Says("<chest>[ 宝箱 ]"));
    CHECK(Says("<unknown>[ 拾える ][ アイテム ]")); // the game names none; no letter is alone in a line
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
    CHECK(user.Map().Chosen() == Ids{803});
}

TEST_CASE("the list opens for each that is chosen, whatever it is") {
    const auto root = MakeTown("window-list-kinds");
    User user(root, ProjectFolder(root));
    user.Settle();
    user.Map().CutAt(0); // no names in the view
    user.Settle();
    CHECK_FALSE(Says("宝箱 803"));
    user.Map().Choose({801, 804});
    user.Settle();
    CHECK(Says("宝箱 803"));
    CHECK(Says("撤離地点 804"));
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
    user.Map().Choose({1060});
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
    const std::string tooLong = "最初から開いているかどうかを決める";
    std::string description = ReadFile(kContract / "description.json");
    const std::string open = "最初から開いている";
    description.replace(description.find(open), open.size(), tooLong);
    WriteFile(DescriptionPath(ProjectFolder(root)), description);
    User user(root, ProjectFolder(root));
    user.Settle();
    CHECK_FALSE(Says("24 以下にしてください"));
    CHECK(Says("左クリック"));
    CHECK(Says("問題 2"));
    CHECK(Says("保存済み"));
    CHECK_FALSE(Drawn(Gui::color::kError).empty());
    CHECK(Drawn(Gui::color::kWarning).empty());
    user.Map().Choose({801});
    user.Settle();
    CHECK(Drawn(Gui::color::kWarning).empty());
    CHECK(Says("{ 幅\u00a01 } { 高さ\u00a00.6 } { 奥行\u00a00.6 }"));
    CHECK_FALSE(Says("0.45")); // a color is shown, not written
    CHECK_FALSE(Says("<reset>")); // nothing was changed
    CHECK_FALSE(Says("左クリック"));
    // What a field is for, under the mouse.
    const std::string_view help = "未入力なら、ルールの距離を使います";
    CHECK_FALSE(Says(help));
    context->Style.HoverStationaryDelay = context->Style.HoverDelayShort = 0;
    for (float down = -380; down < 380 && !Says(help); down += 16) user.MoveTo(420, down);
    CHECK(Says(help));
    user.MoveTo(0, 0);
    CHECK(Says("ドロップ表"));
    CHECK(Says("later"));
    CHECK(Says("24 以下にしてください"));
    user.Map().Choose({201});
    user.Settle();
    CHECK(Says("再出現までの時間"));
    CHECK(Says("0 より大きくしてください"));
    user.Map().Choose({202});
    user.Settle();
    CHECK(Says("なし"));
    // A value is beside its label, and under one that is too long for that.
    user.Map().Choose({1});
    user.Settle();
    const auto apart = [&](const std::string_view label, const std::string_view value) {
        const std::size_t from = said.find(label);
        REQUIRE(from != std::string::npos);
        return std::string_view(said).substr(from, said.find(value, from) - from).find('\n') != std::string_view::npos;
    };
    CHECK_FALSE(apart("厚さ", "0.1"));
    CHECK(apart("蝶番の位置", "X"));
    CHECK(apart(tooLong, "いいえ"));
    user.Map().Choose({990});
    user.Settle();
    CHECK(Says("説明ファイルにない種類です"));
    CHECK(Says("null"));
    CHECK_FALSE(Says("選択した物を表示")); // it has no place to go to
    CHECK_FALSE(Has(kXColor));
}

TEST_CASE("why no map opens is said") {
    const auto root = MakeTown("window-catalog");
    WriteFile(ContentFolder(root) / "asset_catalog.json", "{");
    User user(root, ProjectFolder(root));
    user.Settle();
    CHECK(user.Window().Map() == nullptr);
    CHECK(Says("マップ「town」を開けません"));
    CHECK(PartOf({"view"}).Size.y > 700); // of 900
    CHECK(Says("素材の一覧（カタログ）を読み込めません"));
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
    const auto ask = [&] { user.Activate({"start", "フォルダーを選択…"}); };
    const auto answer = [&](const std::uint64_t tag, const W::FileDialogOutcome outcome, const std::string& path) {
        W::FileDialogResult result;
        result.tag = tag;
        result.outcome = outcome;
        result.path = path;
        user.Window().Answer(result);
        user.Settle();
    };
    ask();
    CHECK(Says("フォルダーの選択画面を開いています"));
    answer(1, W::FileDialogOutcome::Cancelled, {});
    CHECK_FALSE(Says("フォルダーの選択画面を開いています"));
    CHECK(user.Window().Game() == nullptr);
    ask();
    user.Window().OpenGame(ProjectFolder(root));
    user.Settle();
    CHECK(Says("フォルダーの選択画面を開いています"));
    answer(2, W::FileDialogOutcome::Failed, {});
    CHECK(Says("フォルダーの選択画面を開けません"));
    user.Window().OpenGame(ProjectFolder(root));
    user.Settle();
    CHECK_FALSE(Says("フォルダーの選択画面を開けません"));
    // Another way of the system's may still answer.
    answer(2, W::FileDialogOutcome::Chosen, Utf8(root / "user"));
    CHECK(Says("ゲームの説明ファイルがありません"));
    CHECK_FALSE(Says("フォルダーの選択画面を開けません"));
}

TEST_CASE("settings that cannot be read are said, and put aside before others are written") {
    const auto root = MakeTown("window-settings");
    const std::string newer = R"({"schema": "gyo.editor_settings", "version": 2})";
    WriteFile(root / "user/settings.json", newer);
    {
        User user(root, ProjectFolder(root));
        user.Window().Speak(Language::English);
        user.Settle();
        CHECK(Says("Settings problem"));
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
    CHECK(IsTextApart(PartOf({"bar"})));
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
    user.Map().Choose({803});
    user.Settle();
    CHECK(Says("{ 宝箱 803 }"));
    CHECK_FALSE(Says("{ 宝箱 801 }"));
    // The wall is between.
    lookFrom({10, 2, 3}, -std::numbers::pi / 2);
    CHECK(Says("{ 宝箱 803 }"));
    CHECK_FALSE(Says("{ 宝箱 801 }"));
    lookFrom({2, 1.3, -70}, 0);
    CHECK(Says("{ 宝箱 803 }"));
    user.Map().Choose({});
    user.Settle();
    CHECK_FALSE(Says("{ 宝箱"));
}

TEST_CASE("the roof is cut for the picture and for the mouse at one height, on the map's cells") {
    const auto root = MakeTown("window-cut");
    User user(root, ProjectFolder(root));
    user.Settle();
    CHECK(Says("{ 身長 1.8 m の人 }"));
    CHECK(Says("すべて表示"));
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
    CHECK_FALSE(Says("すべて表示"));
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
    CHECK(user.Map().Chosen().empty());
    user.Map().CutAt(100);
    user.Click();
    CHECK(user.Map().Chosen() == Ids{801});
}

TEST_CASE("the language changes the window's text and nothing of the game's, and is kept") {
    const auto root = MakeTown("window-language");
    {
        User user(root, ProjectFolder(root));
        user.Settle();
        user.Map().Choose({801});
        CHECK(user.Window().Spoken() == Language::Japanese);
        user.Settle();
        CHECK(Says("宝箱 801"));
        CHECK(Says("問題なし"));
        CHECK(Says("<check>"));
        CHECK(Says("右ドラッグ"));
        const auto objects = user.Map().Document().Objects().objects;
        user.Window().Speak(Language::English);
        user.Settle();
        CHECK(Says("Chest 801"));
        CHECK(Says("No problems"));
        CHECK(Says("Right drag"));
        CHECK_FALSE(Says("宝箱"));
        CHECK(user.Map().Document().Objects().objects == objects);
        CHECK_FALSE(user.Map().Document().CanUndo());
        CHECK(user.Map().Document().WhereKept() == level::KeptIn::File);
        CHECK(user.Map().Chosen() == Ids{801});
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

TEST_CASE("every icon is a character of its own in its square; a name there is none of is the unknown one") {
    User user(MakeTown("window-icons"));
    user.Settle();
    alsoDraw = [] {
        const auto drawn = [](const std::string_view name, const float size) {
            const ImVector<ImDrawVert>& all = ImGui::GetWindowDrawList()->VtxBuffer;
            const int first = all.Size;
            Gui::DrawIcon(name, {0, 0}, size, IM_COL32_BLACK);
            return std::vector<ImDrawVert>(all.begin() + first, all.end());
        };
        const auto pictureOf = [](const std::vector<ImDrawVert>& corners) { return std::pair(corners.front().uv.x, corners.front().uv.y); };
        std::vector<std::pair<float, float>> pictures;
        for (const Gui::NamedIcon& icon : Gui::kIcons) {
            CAPTURE(icon.name);
            CHECK(icon.codepoint < 0xF900); // from there on they are also Chinese ones
            for (const float size : {16.0F, 22.0F}) {
                const auto corners = drawn(icon.name, size);
                REQUIRE(corners.size() == 4);
                CHECK(std::ranges::all_of(corners, [&](const ImDrawVert& at) {
                    return at.col == IM_COL32_BLACK && at.pos.x >= -1 && at.pos.y >= -1 && at.pos.x <= size + 1 && at.pos.y <= size + 1;
                }));
                CHECK(std::max(corners[2].pos.x - corners[0].pos.x, corners[2].pos.y - corners[0].pos.y) > size * 0.75F);
            }
            const auto picture = pictureOf(drawn(icon.name, 22));
            CHECK(std::ranges::find(pictures, picture) == pictures.end());
            CHECK((pictureOf(drawn("no such icon", 22)) == picture) == (icon.name == "unknown"));
            pictures.push_back(picture);
        }
        CHECK(ImGui::GetIO().Fonts->Fonts.Size == 2); // the text's, and the icons' only once
    };
    user.Frames(1);
    CHECK(alsoDraw == nullptr);
    // As fine as the text on a screen of two pixels for one.
    user.World().ResourceMut<C::CameraTargetSizes>()->Set(C::kMainTarget, C::TargetSize{{2560, 1800}, 2.0F});
    user.Settle();
    alsoDraw = [] {
        const auto& fonts = ImGui::GetIO().Fonts->Fonts;
        Gui::DrawIcon("unknown", {0, 0}, 16, IM_COL32_BLACK); // there is none in the window without a game
        CHECK(fonts[0]->CurrentRasterizerDensity == 2);
        CHECK(fonts[1]->CurrentRasterizerDensity == 2);
    };
    user.Frames(1);
    CHECK(alsoDraw == nullptr);
}

TEST_CASE("an icon is in the middle of its button, or before the button's text") {
    User user(MakeTown("window-icon-places"));
    user.Settle();
    alsoDraw = [] {
        ImGui::SetNextWindowSize({300, 300});
        ImGui::Begin("buttons");
        ImDrawList& list = *ImGui::GetWindowDrawList();
        const auto inked = [&](const int first, const int last) {
            ImRect all(FLT_MAX, FLT_MAX, -FLT_MAX, -FLT_MAX);
            for (int i = first; i < last; ++i) {
                if (list.VtxBuffer[i].col == ImGui::GetColorU32(ImGuiCol_Text)) all.Add(list.VtxBuffer[i].pos);
            }
            return all;
        };
        const auto place = [] { return ImRect(ImGui::GetItemRectMin(), ImGui::GetItemRectMax()); };
        int first = list.VtxBuffer.Size;
        Gui::Icon("close", 40);
        const int ofIcon = list.VtxBuffer.Size - first;
        const auto isInMiddle = [&] {
            const ImVec2 ink = inked(first, list.VtxBuffer.Size).GetCenter();
            const ImVec2 middle = place().GetCenter();
            return std::abs(ink.x - middle.x) < 1 && std::abs(ink.y - middle.y) < 1;
        };
        CHECK(isInMiddle());
        first = list.VtxBuffer.Size;
        CHECK_FALSE(Gui::IconButton("close", "", "##button"));
        CHECK(isInMiddle());
        first = list.VtxBuffer.Size;
        CHECK_FALSE(Gui::IconTextButton("close", "Text###a longer name of its own"));
        const ImRect icon = inked(list.VtxBuffer.Size - ofIcon, list.VtxBuffer.Size);
        const ImRect text = inked(first, list.VtxBuffer.Size - ofIcon);
        CHECK(place().Contains(icon));
        CHECK(place().Contains(text));
        CHECK(icon.Max.x < text.Min.x);
        CHECK(text.Min.x - icon.Max.x < 16);
        ImGui::End();
    };
    user.Frames(1);
    CHECK(alsoDraw == nullptr);
}

TEST_CASE("a hint there is no room for beside the last begins a line, whole") {
    User user(MakeTown("window-hints"));
    user.Settle();
    alsoDraw = [] {
        std::vector<std::size_t> lines;
        for (int width = 320; width <= 1000; width += 10) { // the narrowest has room for one
            ImGui::SetNextWindowSize({static_cast<float>(width), 200});
            ImGui::Begin(("hints" + std::to_string(width)).c_str());
            const float room = ImGui::GetContentRegionAvail().x;
            const ImVec2 from = ImGui::GetCursorScreenPos();
            for (std::size_t count = 1; count <= 3; ++count) {
                const std::vector<Gui::Hint> hints(count, {"Right mouse button", "look"});
                ImGui::SetCursorScreenPos(from);
                Gui::DrawHints(hints);
                CHECK(ImGui::GetItemRectMax().x <= from.x + room);
                const auto line = static_cast<std::size_t>(std::lround((ImGui::GetItemRectMin().y - from.y) / ImGui::GetTextLineHeightWithSpacing()));
                CHECK(line + 1 == Gui::HintLines(hints, room));
                if (count == 3) lines.push_back(line + 1);
            }
            ImGui::End();
        }
        CHECK(lines.front() == 3);
        CHECK(lines.back() == 1);
        // As far from each other as from the edge.
        ImGui::SetNextWindowSize({1000, 200});
        ImGui::Begin("hints apart");
        const float edge = ImGui::GetCursorScreenPos().x;
        Gui::DrawHints({{"M", "M"}, {"M", "M"}});
        const std::vector<ImRect> letters = LettersIn(*ImGui::GetCurrentWindow());
        const std::size_t first = letters.size() - 4; // after the window's title
        CHECK(letters[first + 2].Min.x - letters[first + 1].Max.x == doctest::Approx(letters[first].Min.x - edge).epsilon(0.15));
        ImGui::End();
    };
    user.Frames(1);
    CHECK(alsoDraw == nullptr);
}

TEST_CASE("a button goes beside the one before it where there is room for all of it, and else below") {
    User user(MakeTown("window-beside"));
    user.Settle();
    alsoDraw = [] {
        std::array<int, 2> times{};
        for (int width = 200; width <= 400; ++width) {
            ImGui::SetNextWindowSize({static_cast<float>(width), 200});
            ImGui::Begin(("beside" + std::to_string(width)).c_str());
            const float right = ImGui::GetCursorScreenPos().x + ImGui::GetContentRegionAvail().x;
            ImGui::Button("The first one");
            const ImRect first(ImGui::GetItemRectMin(), ImGui::GetItemRectMax());
            Gui::BesideIfRoom("The second one");
            ImGui::Button("The second one");
            const bool isBeside = ImGui::GetItemRectMin().y == first.Min.y;
            ++times[isBeside ? 1 : 0];
            CHECK(isBeside == (first.Max.x + ImGui::GetStyle().ItemSpacing.x + ImGui::GetItemRectSize().x <= right));
            ImGui::End();
        }
        CHECK(times[0] > 0);
        CHECK(times[1] > 0);
    };
    user.Frames(1);
    CHECK(alsoDraw == nullptr);
}

TEST_CASE("the icon of playing is a full one") {
    User user(MakeTown("window-play-icon"));
    user.Settle();
    alsoDraw = [] {
        ImDrawList& list = *ImGui::GetWindowDrawList();
        const int first = list.VtxBuffer.Size;
        Gui::DrawIcon("play", {0, 0}, 22, IM_COL32_BLACK);
        REQUIRE(list.VtxBuffer.Size == first + 4);
        const ImDrawVert& low = list.VtxBuffer[first];
        const ImDrawVert& high = list.VtxBuffer[first + 2];
        const ImTextureData& picture = *ImGui::GetIO().Fonts->TexData;
        const auto along = [](const float from, const float to, const int size) { return static_cast<int>((from + to) / 2 * static_cast<float>(size)); };
        const auto* const pixel = static_cast<const std::uint8_t*>(
            ImGui::GetIO().Fonts->TexData->GetPixelsAt(along(low.uv.x, high.uv.x, picture.Width), along(low.uv.y, high.uv.y, picture.Height)));
        CHECK(pixel[picture.BytesPerPixel - 1] == 255); // the middle, of which an outline has nothing
    };
    user.Frames(1);
    CHECK(alsoDraw == nullptr);
}

TEST_CASE("in both languages the words have their room in a narrow window as in a wide one") {
    const auto root = MakeTown("window-room");
    std::string scene = kScene;
    const std::string last = "{\"id\": 804,";
    scene.insert(scene.find(last), R"({"id": 1, "set": "doors", "data": {"hinge": [12.0, 1.0, 9.0], "yaw": 0.0, "width": 1.0, "height": 2.1, "thickness": 0.1, "swing": 1.5, "open": false, "color": [0.4, 0.3, 0.2]}},
    {"id": 201, "set": "pickups", "data": {"at": [10.0, 1.0, 9.0], "yaw": 0.0, "content": {}, "respawn": {"seconds": 30}}},
    )");
    WriteFile(ContentFolder(root) / kPath, scene);
    const Workspace workspace(Utf8(root / "user"), "object_fps_pvp", ProjectFolder(root), Utf8(ContentFolder(root)));
    REQUIRE(workspace.Keep(KeptKind::Backup, Workspace::OneMoreOf(kPath), {scene + "\n", VersionOf(scene)}).has_value()); // it is asked about
    User user(root, ProjectFolder(root));
    user.Settle();
    const auto widthOf = [&](const Widget& widget) {
        user.MoveOver(widget);
        while (context->HoveredId == IdOf(widget)) user.MoveBy(1);
        user.MoveBy(-1);
        return user.WidthOf(IdOf(widget));
    };
    for (const Language language : {Language::Japanese, Language::English}) {
        user.Window().Speak(language);
        int whole = 0;
        for (const std::int32_t width : {1920, 1440, 1280, 1100}) {
            CAPTURE(width);
            user.World().ResourceMut<C::CameraTargetSizes>()->Set(C::kMainTarget, C::TargetSize{{width, 900}, 1.0F});
            float high = 0;
            for (const Ids& chosen : {Ids{}, Ids{1}, Ids{1, 801}}) {
                user.Map().Choose(chosen);
                user.Settle();
                std::size_t letters = 0;
                for (const Gui::Hint& hint : user.Map().Hints({level::AllWords(), language})) {
                    CAPTURE(hint.does);
                    CHECK(Says(hint.key));
                    CHECK(Says(hint.does));
                    letters += static_cast<std::size_t>(std::ranges::count_if(hint.key + hint.does, [](const char c) { return c != ' ' && (c & 0xC0) != 0x80; }));
                }
                CHECK(LettersIn(PartOf({"editor"})).size() == letters); // nothing of them is cut away
                CHECK(IsTextApart(PartOf({"editor"})));
                CHECK(IsTextApart(PartOf({"bar"})));
                // Nothing goes out of its part, and choosing does not change the size of the view.
                for (const std::string part : {"editor", "bar", "roof", "notice"}) {
                    CAPTURE(part);
                    CHECK(PartOf({part}).ScrollMax.x == 0);
                    CHECK(PartOf({part}).ScrollMax.y == 0);
                }
                if (high == 0) high = PartOf({"view"}).Size.y;
                CHECK(PartOf({"view"}).Size.y == high);
            }
            const int person = widthOf({"view", "###person"});
            if (whole == 0) whole = person;
            CHECK(person == whole);
            const float row = user.Mouse().y;
            user.MoveOver({"view", "##snap"});
            CHECK((user.Mouse().y == row || width < 1920)); // beside it where there is room
            const int slider = widthOf({"roof", "##roof"});
            CHECK(user.Mouse().x + static_cast<float>(slider) / 2 == doctest::Approx(PartOf({"roof"}).Rect().GetCenter().x).epsilon(0.002));
        }
    }
    // Beside its label, as long as that is.
    user.Window().Speak(Language::Japanese);
    user.Map().Choose({1});
    user.Settle();
    const std::size_t label = said.find("最初から開いている");
    REQUIRE(label != std::string::npos);
    CHECK(said.substr(label, said.find("いいえ", label) - label).find('\n') == std::string::npos);
    // In a group as well.
    user.Map().Choose({201});
    user.Settle();
    const std::size_t inGroup = said.find("再出現までの時間");
    REQUIRE(inGroup != std::string::npos);
    CHECK(said.substr(inGroup, said.find("30", inGroup) - inGroup).find('\n') == std::string::npos);
}

TEST_CASE("in a narrow window the name of the game is shortened, and whole under the mouse") {
    const auto root = MakeTown("window-title");
    User user(root, ProjectFolder(root));
    user.Settle();
    context->Style.HoverStationaryDelay = context->Style.HoverDelayShort = 0;
    const std::string title = "Object_FPS_PVP";
    for (const Language language : {Language::Japanese, Language::English}) {
        CAPTURE(static_cast<int>(language));
        user.Window().Speak(language);
        for (const std::int32_t width : {1600, 880}) {
            CAPTURE(width);
            user.World().ResourceMut<C::CameraTargetSizes>()->Set(C::kMainTarget, C::TargetSize{{width, 900}, 1.0F});
            user.MoveTo(0, 0);
            user.Settle();
            const bool isShort = !Says(title);
            if (width == 1600) CHECK_FALSE(isShort);
            else if (language == Language::English) CHECK(isShort); // its words are the longer ones
            CHECK(PartOf({"bar"}).ScrollMax.x == 0);
            if (!isShort) continue;
            CHECK(Says("…"));
            user.MoveOver({"bar", "##game"});
            user.Until([&] { return Says(title); });
        }
    }
}

TEST_CASE("the label of a place, which is over its numbers, does not push the other values aside") {
    const auto valueOf = [](const std::string& name, const std::string& label) {
        const auto root = MakeTown(name);
        std::string text = ReadFile(DescriptionPath(ProjectFolder(root)));
        const std::string place = "\"en\": \"Position\"";
        REQUIRE(text.find(place) != std::string::npos);
        for (std::size_t at = 0; (at = text.find(place, at)) != std::string::npos; at += label.size()) text.replace(at, place.size(), "\"en\": \"" + label + "\"");
        WriteFile(DescriptionPath(ProjectFolder(root)), text);
        User user(root, ProjectFolder(root));
        user.Settle();
        user.Window().Speak(Language::English);
        user.Map().Choose({801});
        user.Settle();
        user.MoveOver({"properties", "801", "yaw", "##value"});
        return user.Mouse().x - static_cast<float>(user.WidthOf(IdOf({"properties", "801", "yaw", "##value"})));
    };
    CHECK(valueOf("window-place-short", "Position") == doctest::Approx(valueOf("window-place-long", "Where it stands in the map")).epsilon(0.001));
}

TEST_CASE("the names under the tray's icons are whole, in both languages; the longer they are the fewer are in a line") {
    User user(MakeTown("window-tiles"));
    user.Settle(); // in the window's own look
    alsoDraw = [] {
        // As the list is, with a scroll bar.
        ImGui::SetNextWindowSize({310 - ImGui::GetStyle().ScrollbarSize, 600});
        ImGui::Begin("tray");
        const auto tiles = [](const std::vector<std::string>& names) {
            const Gui::Tiles all(names);
            ImGui::PushFont(nullptr, Gui::kSmallSize);
            for (std::size_t i = 0; i < names.size(); ++i) {
                std::string whole;
                for (const std::string& line : all.LinesOf(i)) {
                    CHECK(ImGui::CalcTextSize(line.c_str()).x < all.Size().x);
                    whole += line;
                }
                std::string name = names[i];
                std::erase(name, ' ');
                std::erase(whole, ' ');
                CHECK(whole == name);
            }
            ImGui::PopFont();
            // Each with what is on it in a place of its own, and none that is taken for one that can be placed.
            Gui::Tiles drawn(names);
            const ImVector<ImDrawVert>& corners = ImGui::GetWindowDrawList()->VtxBuffer;
            std::vector<ImRect> places;
            for (std::size_t i = 0; i < names.size(); ++i) {
                const int first = corners.Size;
                ImGui::BeginDisabled(i == 1);
                drawn.Draw("chest", "##" + std::to_string(i));
                ImGui::EndDisabled();
                const ImRect place(ImGui::GetItemRectMin(), ImGui::GetItemRectMax());
                CHECK(std::ranges::none_of(places, [&](const ImRect& other) { return other.Overlaps(place); }));
                CHECK(place.Max.x <= ImGui::GetWindowPos().x + ImGui::GetWindowWidth() - ImGui::GetStyle().WindowPadding.x + 1);
                CHECK((i > 0 && places.back().Min.y == place.Min.y) == (i % all.Columns() != 0));
                places.push_back(place);
                int inFull = 0;
                bool isWithin = true;
                for (int corner = first; corner < corners.Size; ++corner) {
                    isWithin &= place.ContainsWithPad(corners[corner].pos, {2, 2}); // its edge fades
                    inFull += corners[corner].col == ImGui::GetColorU32(ImGuiCol_Text) ? 1 : 0;
                }
                CHECK(isWithin);
                CHECK((inFull == 0) == (i == 1));
            }
            return all.Columns();
        };
        const Description description = Need(ParseDescription(ReadFile(kContract / "description.json")));
        for (const Language language : {Language::Japanese, Language::English}) {
            std::vector<std::string> names;
            for (const Kind& kind : description.kinds) names.push_back(kind.label.In(language));
            CHECK(tiles(names) == 3);
        }
        for (float width = 40; width < 300; width += 10) { // as narrow as a hand may make it
            ImGui::SetNextWindowSize({width, 600});
            ImGui::Begin(("narrow" + std::to_string(width)).c_str());
            const Gui::Tiles narrow({"倉庫", "拾えるアイテム"});
            CHECK(narrow.LinesOf(0).front().starts_with("倉"));
            ImGui::End();
        }
        CHECK(tiles({"Chest", "とても長い名前の宝箱"}) == 3);
        CHECK(tiles({"Chest", "Storage,Storage"}) == 3); // a line may end after a sign
        CHECK(tiles({"Chest", "Straightforward"}) == 2);
        CHECK(tiles({"Chest", "A name that goes on for more than two lines of a third"}) < 3);
        CHECK(tiles({"Chest", "A name that goes on and on, so that not even two beside each other have the room for it in two lines"}) == 1);
        ImGui::End();
    };
    user.Frames(1);
    CHECK(alsoDraw == nullptr);
}

TEST_CASE("what a button of an icon does is said under the mouse") {
    const auto root = MakeTown("window-icon-buttons");
    User user(root, ProjectFolder(root));
    user.Window().Speak(Language::English);
    user.Settle();
    user.Map().Choose({801});
    user.Settle();
    user.Activate({"properties", "801", "reach", "###field.fill"});
    user.Enter({"properties", "801", "slots", "##value"}, "9");
    user.Tap(KeyCode::Enter);
    CHECK(Says("<reset>"));
    CHECK(Says("<close>"));
    CHECK_FALSE(Says("Revert"));
    user.MoveOver({"properties", "801", "slots", "###field.back"});
    user.Until([] { return Says("Revert"); });
    CHECK_FALSE(Says("Clear"));
    user.MoveOver({"properties", "801", "reach", "###field.take_out"});
    user.Until([] { return Says("Clear"); });
}

TEST_CASE("the roof is cut where its slider is pulled to") {
    const auto root = MakeTown("window-roof-slider");
    User user(root, ProjectFolder(root));
    user.Settle();
    CHECK(Says("すべて表示"));
    user.MoveOver({"roof", "##roof"});
    user.Press(MouseButton::Left);
    user.MoveBy(0, 500);
    user.Release(MouseButton::Left);
    user.Settle();
    CHECK_FALSE(Says("すべて表示"));
    CHECK(piecesDrawn < kAll);
    user.MoveOver({"roof", "##roof"});
    user.Press(MouseButton::Left);
    user.MoveBy(0, -500);
    user.Release(MouseButton::Left);
    user.Settle();
    CHECK(Says("すべて表示"));
    CHECK(piecesDrawn == kAll);
}

TEST_CASE("a handle that points at the eye, and a ring seen from the side, are not there to take hold of") {
    const auto under = [](const Gui::Handles::OnScreen& seen, const ImVec2 at) { return Gui::Handles({}, 1, true, seen).Under(at); };
    const auto fromAbove = [](const Math::Vec3 at) { return std::optional(ImVec2{at.x * 100, -at.z * 100}); };
    CHECK_FALSE(under(fromAbove, {0, 0}).has_value());
    CHECK(under(fromAbove, {60, 0}) == Gui::Handle::X);
    CHECK(under(fromAbove, {0, -60}) == Gui::Handle::Z);
    CHECK(under(fromAbove, {-115, 0}) == Gui::Handle::Turn);
    const auto fromTheSide = [](const Math::Vec3 at) { return std::optional(ImVec2{at.x * 100, -at.y * 100}); };
    CHECK(under(fromTheSide, {0, -60}) == Gui::Handle::Y);
    CHECK_FALSE(under(fromTheSide, {-115, 0}).has_value());
}

TEST_CASE("an arrow has its tip at its end; the one under the mouse is in another color and thicker") {
    User user(MakeTown("window-handles-drawn"));
    user.Settle();
    alsoDraw = [] {
        ImGui::SetNextWindowPos({0, 0});
        ImGui::SetNextWindowSize({900, 600});
        ImGui::Begin("handles");
        // From above, X to the right of (500, 300); what is left of that is not seen.
        const auto seen = [](const Math::Vec3 at) { return at.x > -0.01F ? std::optional(ImVec2{500 + at.x * 100, 300 - at.z * 100}) : std::nullopt; };
        const Gui::Handles handles({}, 1, true, seen);
        const ImVector<ImDrawVert>& all = ImGui::GetWindowDrawList()->VtxBuffer;
        // Around what is of that color from there on.
        const auto drawn = [&](const std::optional<Gui::Handle> lit, const ImU32 color, const float from) {
            const int first = all.Size;
            handles.Draw(lit);
            ImRect around(FLT_MAX, FLT_MAX, -FLT_MAX, -FLT_MAX);
            for (int i = first; i < all.Size; ++i) {
                if (all[i].col == color && all[i].pos.x >= from) around.Add(all[i].pos);
            }
            return around;
        };
        const ImRect arrow = drawn(std::nullopt, kXColor, 0);
        CHECK(arrow.Min.x > 520);
        CHECK(arrow.Max.x > 605);
        CHECK(arrow.Max.x < 612);
        CHECK(arrow.GetHeight() > 8);
        CHECK(arrow.GetHeight() < 16);
        CHECK(arrow.GetCenter().y == doctest::Approx(300).epsilon(0.002));
        CHECK(drawn(std::nullopt, IM_COL32(56, 108, 214, 255), 0).GetCenter().x == doctest::Approx(500).epsilon(0.002)); // Z, straight up
        const auto thick = [&](const std::optional<Gui::Handle> lit, const ImU32 color) {
            const ImRect ring = drawn(lit, color, 0);
            CHECK(ring.Min.x > 490); // nor a line to what is not seen
            return ring.GetHeight();
        };
        CHECK(thick(Gui::Handle::Turn, Gui::color::kChosen) > thick(std::nullopt, kRingColor) + 1);
        ImGui::End();
    };
    user.Frames(1);
    CHECK(alsoDraw == nullptr);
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

TEST_CASE("a thing dragged from the tray is put where it is let go, on the grid and with its back to a wall, and not in one") {
    const auto root = MakeTown("window-tray");
    User user(root, ProjectFolder(root));
    user.Settle();
    LookDown(user);
    const auto take = [&](const std::string& kind) {
        user.MoveOver({"list", "###new " + kind});
        user.Press(MouseButton::Left);
    };
    const auto count = [&] { return user.Map().Document().Objects().objects.size(); };
    take("chests");
    user.MoveTo(Math::Vec3{3.2F, 1, 8.1F});
    CHECK(piecesDrawn == kAll + 2);
    CHECK(Says("ここに置く"));
    CHECK_FALSE(user.Map().Document().CanUndo()); // not before it is let go
    user.Release(MouseButton::Left);
    CHECK(user.Map().Chosen() == Ids{805});
    CHECK(PlaceOf(user, 805).at == Three{3, 1, 8});
    user.Command(KeyCode::Z);
    CHECK(count() == 4);
    CHECK_FALSE(user.Map().Document().CanUndo());

    take("chests");
    user.MoveTo(Math::Vec3{5.8F, 1, 8.1F});
    user.Release(MouseButton::Left);
    CHECK(PlaceOf(user, 805).at == Three{5.7, 1, 8});
    CHECK(*PlaceOf(user, 805).yaw == doctest::Approx(-std::numbers::pi / 2));

    take("extracts");
    user.MoveTo(Math::Vec3{5.8F, 1, 11});
    CHECK(Says("{ 一部が壁にめり込んでいます }"));
    CHECK_FALSE(Says("ここに置く"));
    user.Release(MouseButton::Left);
    CHECK(Says("壁か地面の中には置けません"));
    CHECK(count() == 5);
    // On another grid.
    user.Activate({"view", "##snap"});
    user.Activate({"##Combo_00", "1 m 単位でそろえる"});
    take("extracts");
    user.MoveTo(Math::Vec3{3.45F, 1, 10.6F});
    user.Release(MouseButton::Left);
    CHECK(PlaceOf(user, 806).at == Three{3, 1, 11});
    user.Command(KeyCode::Z);
    // Nor when it is let go outside of the view, or after Escape.
    take("extracts");
    user.MoveTo(Math::Vec3{3, 1, 11});
    CHECK(piecesDrawn == kAll + 4);
    user.MoveTo(3000, 0);
    user.Release(MouseButton::Left);
    CHECK(count() == 5);
    LastView right;
    right.map = "town";
    right.eye = {14, 8, 8};
    right.pitch = 1.5;
    user.Map().LookFrom(right);
    take("extracts");
    user.MoveTo(Math::Vec3{14, 1, 9});
    CHECK(piecesDrawn == kAll + 4);
    user.MoveTo(PartOf({"list"}).Rect().Max.x - 4 - user.Map().MiddleOfView().x, 0);
    CHECK(piecesDrawn == kAll + 2);
    user.Release(MouseButton::Left);
    CHECK(count() == 5);
    LookDown(user);
    take("extracts");
    user.MoveTo(Math::Vec3{3, 1, 11});
    user.Tap(KeyCode::Escape);
    user.Release(MouseButton::Left);
    // Of this kind there is nothing to begin one with.
    take("pickups");
    user.MoveTo(Math::Vec3{3, 1, 11});
    user.Release(MouseButton::Left);
    CHECK(count() == 5);
}

TEST_CASE("how far it is to the corner is said of a thing that stands against a wall") {
    const auto root = MakeTown("window-corner");
    const auto map = ContentFolder(root) / "maps/town";
    const std::string region = ReadFile(map / "regions/r_0_0.json");
    // Another wall, from z = 10 to 11.
    std::string walls = region;
    walls.insert(walls.find(R"({"min": [96,)"), R"({"min": [0, 16, 160], "max": [96, 64, 176]}, )");
    std::string index = ReadFile(map / "map.json");
    index.replace(index.find(Digest(region)), Digest(region).size(), Digest(walls));
    WriteFile(map / "regions/r_0_0.json", walls);
    WriteFile(map / "map.json", index);
    User user(root, ProjectFolder(root));
    user.Settle();
    LookDown(user);
    user.MoveOver({"list", "###new chests"});
    user.Press(MouseButton::Left);
    user.MoveTo(Math::Vec3{3.2F, 1, 7.1F});
    CHECK_FALSE(Says("壁の角まで"));
    user.MoveTo(Math::Vec3{5.8F, 1, 8.1F});
    CHECK(Says("{ 壁の角まで 1.5 m }"));
}

TEST_CASE("a thing is dragged along the ground in one step, with Shift a copy of it; without the grid when asked") {
    const auto root = MakeTown("window-drag");
    User user(root, ProjectFolder(root));
    user.Settle();
    LookDown(user);
    const std::string before = Data(user, 804);
    const Math::Vec3 held{2.55F, 2.2F, 8.4F}; // where no handle is
    bool copies = false;
    const auto drag = [&](const Math::Vec3 by, const bool freely = false) {
        user.MoveTo(held);
        user.Press(MouseButton::Left);
        if (freely) user.Key(KeyCode::ControlLeft, ButtonState::Pressed);
        user.MoveTo(held + by * 0.5F);
        CHECK(Data(user, 804) == before);
        CHECK(piecesDrawn == (copies ? kAll + 2 : kAll));
        CHECK(Drawn(Gui::color::kChosen).size() <= 48); // of one box
        user.MoveTo(held + by);
        user.Release(MouseButton::Left);
        user.Key(KeyCode::ControlLeft, ButtonState::Released);
    };
    // The point of it that was taken hold of keeps to the mouse.
    drag({1.1F, 0, 2.9F});
    CHECK(user.Map().Chosen() == Ids{804});
    CHECK(PlaceOf(user, 804).at == Three{4, 1, 12});
    CHECK(PlaceOf(user, 804).yaw == 0.0);
    user.Command(KeyCode::Z);
    user.Map().Choose({803}); // it is not under the mouse
    CHECK(Data(user, 804) == before);
    CHECK_FALSE(user.Map().Document().CanUndo());
    user.Command(KeyCode::Y);
    CHECK(PlaceOf(user, 804).at == Three{4, 1, 12});
    user.Command(KeyCode::Z);

    drag({1.1F, 0, 2.9F}, true);
    CHECK(PlaceOf(user, 804).at[0] == doctest::Approx(4.1).epsilon(0.01));
    user.Command(KeyCode::Z);

    drag({2.8F, 0, 3});
    CHECK(Data(user, 804) == before); // in the wall
    CHECK(Says("壁か地面の中には置けません"));
    // Over the side of the wall there is no ground: it is put where it is still shown.
    drag({3.1F, 0, 3});
    CHECK(PlaceOf(user, 804).at == Three{4.5, 1, 10.5});
    user.Command(KeyCode::Z);

    user.Key(KeyCode::ShiftLeft, ButtonState::Pressed);
    copies = true;
    drag({1.1F, 0, 2.9F});
    user.Key(KeyCode::ShiftLeft, ButtonState::Released);
    CHECK(Data(user, 804) == before);
    CHECK(user.Map().Chosen() == Ids{805});
    CHECK(PlaceOf(user, 805).at == Three{4, 1, 12});
    user.Command(KeyCode::Z);
    // Brought back to where it was taken, it would be hidden in the first.
    user.Key(KeyCode::ShiftLeft, ButtonState::Pressed);
    user.MoveTo(held);
    user.Press(MouseButton::Left);
    user.MoveTo(held + Math::Vec3{1.1F, 0, 0});
    user.MoveTo(held);
    user.Release(MouseButton::Left);
    user.Key(KeyCode::ShiftLeft, ButtonState::Released);
    CHECK_FALSE(user.Map().Document().CanUndo());
}

TEST_CASE("an arrow moves what is chosen along itself, in steps from where it stood; the ring turns it") {
    const auto root = MakeTown("window-handles");
    std::string scene = kScene;
    scene.replace(scene.find("[2.0, 1, 3.0]"), 13, "[2.05, 1, 3.0]");
    WriteFile(ContentFolder(root) / kPath, scene);
    User user(root, ProjectFolder(root));
    user.Settle();
    LookDown(user);
    const std::string before = Data(user, 801);
    // From a point of the handle, in parts of an arrow's length, by metres.
    const auto drag = [&](const Math::Vec3 part, const Math::Vec3 by, const bool freely = false) {
        const Math::Vec3 at = level::ToVec3(PlaceOf(user, 801).at);
        const Math::Vec3 from = at + part * (0.13F * Math::Length(at - user.Map().View().eye));
        user.MoveTo(from);
        user.Press(MouseButton::Left);
        if (freely) user.Key(KeyCode::ControlLeft, ButtonState::Pressed);
        user.MoveTo(from + by * 0.5F);
        CHECK_FALSE(Says("壁の角まで")); // it was put to no wall
        user.MoveTo(from + by);
        user.Release(MouseButton::Left);
        user.Key(KeyCode::ControlLeft, ButtonState::Released);
    };
    constexpr Math::Vec3 kX{0.8F, 0, 0};
    user.Map().Choose({801});
    user.Settle();
    drag(kX, {1.1F, 0, 0});
    CHECK(PlaceOf(user, 801).at == Three{3.05, 1, 3});
    drag({0, 0, 0.8F}, {0, 0, -0.9F});
    CHECK(PlaceOf(user, 801).at == Three{3.05, 1, 2});
    drag({0, 0.8F, 0}, {0, 1.4F, 0});
    CHECK(PlaceOf(user, 801).at == Three{3.05, 2.5, 2});
    for (int i = 0; i < 3; ++i) user.Command(KeyCode::Z);
    CHECK(Data(user, 801) == before);
    CHECK_FALSE(user.Map().Document().CanUndo());
    drag(kX, {1.1F, 0, 0}, true);
    CHECK(PlaceOf(user, 801).at[0] == doctest::Approx(3.15).epsilon(0.01));
    user.Command(KeyCode::Z);
    user.Key(KeyCode::ShiftLeft, ButtonState::Pressed);
    drag(kX, {2, 0, 0});
    user.Key(KeyCode::ShiftLeft, ButtonState::Released);
    CHECK(Data(user, 801) == before);
    CHECK(user.Map().Chosen() == Ids{805});
    CHECK(PlaceOf(user, 805).at == Three{4.05, 1, 3});
    user.Command(KeyCode::Z);
    // In the ground.
    user.Map().Choose({801});
    drag({0, 0.8F, 0}, {0, -1, 0});
    CHECK(Data(user, 801) == before);
    CHECK(Says("壁か地面の中には置けません"));
    // A click on one is no choice of what is behind it.
    drag(kX, {});
    CHECK(user.Map().Chosen() == Ids{801});
    // At the same point again it is.
    drag(kX, {});
    CHECK(user.Map().Chosen().empty());
    user.Map().Choose({801});
    user.Settle();

    // From +Z to +X, to the nearest 15 degrees, and back.
    const Math::Vec3 at = level::ToVec3(PlaceOf(user, 801).at);
    const float ring = 1.15F * 0.13F * Math::Length(at - user.Map().View().eye);
    const auto turn = [&](const float from, const float to) {
        const auto point = [&](const float angle) { return at + Math::Vec3{std::sin(angle), 0, std::cos(angle)} * ring; };
        user.MoveTo(point(from));
        user.Press(MouseButton::Left);
        user.MoveTo(point((from + to) / 2));
        user.MoveTo(point(to));
        user.Release(MouseButton::Left);
    };
    user.MoveTo(at + Math::Vec3{std::sin(3.0F), 0, std::cos(3.0F)} * ring);
    user.Press(MouseButton::Left);
    user.MoveBy(20, 20);
    CHECK(Says("15° 単位でそろえない"));
    user.Tap(KeyCode::Escape);
    user.Release(MouseButton::Left);
    CHECK(Data(user, 801) == before);
    turn(3, 4.5F); // through where the angle begins again
    CHECK(*PlaceOf(user, 801).yaw == doctest::Approx(std::numbers::pi / 2).epsilon(1e-6));
    CHECK(PlaceOf(user, 801).at == Three{2.05, 1, 3});
    turn(4.5F, 3);
    CHECK(Data(user, 801) == before);
}

TEST_CASE("several are chosen with Shift, in the list or by a frame, and are moved, copied and taken out as one") {
    const auto root = MakeTown("window-several");
    std::string scene = kScene;
    scene.replace(scene.find("[2.0, 1.0, 5.0]"), 15, "[1.8, 1.0, 5.0]"); // off the grid
    WriteFile(ContentFolder(root) / kPath, scene);
    User user(root, ProjectFolder(root));
    user.Settle();
    LookDown(user);
    const auto click = [&](const Math::Vec3 at) {
        user.MoveTo(at);
        user.Click();
    };
    const Math::Vec3 on801{2.3F, 1.6F, 3.2F};
    const Math::Vec3 on803{2, 1.6F, 5.2F};
    click(on801);
    user.Key(KeyCode::ShiftLeft, ButtonState::Pressed);
    click(on803);
    CHECK(user.Map().Chosen() == Ids{801, 803});
    CHECK(Says("2 個を選択中"));
    click(on801);
    CHECK(user.Map().Chosen() == Ids{803});
    click({4, 1, 12}); // nothing
    CHECK(user.Map().Chosen() == Ids{803});
    user.Activate({"list", "###extracts"});
    user.Activate({"list", "###extracts", "###804"});
    CHECK(user.Map().Chosen() == Ids{803, 804});
    CHECK(Says("種類の違う物は、まとめて編集できません"));
    user.Key(KeyCode::ShiftLeft, ButtonState::Released);

    // From where there is nothing, either way round.
    const auto frame = [&](const Math::Vec3 from, const Math::Vec3 to) {
        user.MoveTo(from);
        user.Press(MouseButton::Left);
        user.MoveTo(from + (to - from) * 0.5F);
        CHECK(Has(level::gui::kFrameColor));
        user.MoveTo(to);
        user.Release(MouseButton::Left);
        CHECK_FALSE(Has(level::gui::kFrameColor));
    };
    frame({4, 1, 6.5F}, {0.2F, 1, 1.5F});
    CHECK(user.Map().Chosen() == Ids{801, 803});
    user.Key(KeyCode::ShiftLeft, ButtonState::Pressed);
    frame({1, 1, 7.5F}, {5.2F, 1, 11.5F});
    user.Key(KeyCode::ShiftLeft, ButtonState::Released);
    CHECK(user.Map().Chosen() == Ids{801, 803, 804});
    frame({4, 1, 13}, {5, 1, 14});
    CHECK(user.Map().Chosen().empty());
    // What the roof's slider hides is not in it, and has no handles.
    user.Map().Choose({801});
    user.Settle();
    CHECK(Has(kRingColor));
    CHECK(Has(kXColor));
    user.Map().CutAt(0);
    user.Settle();
    CHECK_FALSE(Has(kRingColor));
    frame({4, 1, 6.5F}, {0.2F, 1, 1.5F});
    CHECK(user.Map().Chosen().empty());
    user.Map().CutAt(100);
    user.Settle();
    // Escape gives the frame up, and what was chosen stays.
    user.Map().Choose({801});
    user.MoveTo(Math::Vec3{4, 1, 6.5F});
    user.Press(MouseButton::Left);
    user.MoveTo(Math::Vec3{0.2F, 1, 1.5F});
    CHECK(Has(level::gui::kFrameColor));
    user.Tap(KeyCode::Escape);
    CHECK_FALSE(Has(level::gui::kFrameColor));
    user.Release(MouseButton::Left);
    CHECK(user.Map().Chosen() == Ids{801});

    // The one the mouse is on keeps to the grid, the other to it.
    user.Map().Choose({803, 801});
    const std::string before = Need(user.Map().Document().Written()).text;
    const auto drag = [&](const Math::Vec3 from, const Math::Vec3 by) {
        user.MoveTo(from);
        user.Press(MouseButton::Left);
        user.MoveTo(from + by * 0.5F);
        user.MoveTo(from + by);
        user.Release(MouseButton::Left);
    };
    drag(on801, {1.1F, 0, 2.9F});
    CHECK(PlaceOf(user, 801).at == Three{3, 1, 6});
    CHECK(PlaceOf(user, 803).at == Three{2.8, 1, 8});
    CHECK(user.Map().Chosen() == Ids{801, 803});
    user.Command(KeyCode::Z);
    CHECK(Need(user.Map().Document().Written()).text == before);
    CHECK_FALSE(user.Map().Document().CanUndo());
    // A wall turns none of several, nor draws it to itself.
    drag(on801, {3.5F, 0, 0});
    CHECK(PlaceOf(user, 801).at == Three{5.5, 1, 3});
    CHECK(PlaceOf(user, 801).yaw == 0.0);
    user.Command(KeyCode::Z);
    // Given up on the way.
    user.MoveTo(on801);
    user.Press(MouseButton::Left);
    user.MoveTo(on801 + Math::Vec3{1, 0, 0});
    user.Tap(KeyCode::Escape);
    user.MoveTo(on801 + Math::Vec3{2, 0, 0});
    user.Release(MouseButton::Left);
    CHECK_FALSE(user.Map().Document().CanUndo());
    CHECK(user.Map().Chosen() == Ids{801, 803});
    user.Map().Choose({801, 804});
    drag({1.6F, 1.6F, 2.8F}, {3.1F, 0, 0}); // 804 comes into the wall
    CHECK(Need(user.Map().Document().Written()).text == before);
    CHECK(Says("壁か地面の中には置けません"));
    user.Map().Choose({801, 803});
    user.Key(KeyCode::ShiftLeft, ButtonState::Pressed);
    user.MoveTo(on801);
    user.Press(MouseButton::Left);
    user.MoveTo(on801 + Math::Vec3{1, 0, 0});
    for (const char* const id : {"805 }", "806 }"}) CHECK(Says(id)); // each copy by a number of its own
    user.MoveTo(on801 + Math::Vec3{2, 0, 0});
    user.Release(MouseButton::Left);
    user.Key(KeyCode::ShiftLeft, ButtonState::Released);
    CHECK(user.Map().Chosen() == Ids{805, 806});
    CHECK(PlaceOf(user, 806).at == Three{3.8, 1, 5});
    user.Tap(KeyCode::Delete);
    CHECK(Need(user.Map().Document().Written()).text == before);
    user.Command(KeyCode::Z);
    CHECK(user.Map().Document().Objects().objects.size() == 6);
    user.Command(KeyCode::Z);
    CHECK_FALSE(user.Map().Document().CanUndo());

    // A quarter turn about the middle between them.
    user.Map().Choose({801, 803});
    user.Settle();
    const Math::Vec3 middle{1.9F, 1, 4};
    // They are looked at as one, from as far however they are turned together.
    const auto lookedAtFrom = [&] {
        user.Tap(KeyCode::F);
        const Math::Vec3 center = middle + Math::Vec3{0, 0.3F, 0};
        CHECK(OffMiddle(user.Map().View(), center) < 1e-3F);
        const float away = Math::Length(user.Map().View().eye - center);
        LookDown(user);
        return away;
    };
    const float distance = lookedAtFrom();
    const float ring = 1.15F * 0.13F * Math::Length(middle - user.Map().View().eye);
    user.MoveTo(middle + Math::Vec3{0, 0, ring});
    user.Press(MouseButton::Left);
    user.MoveTo(middle + Math::Vec3{ring * 0.7F, 0, ring * 0.7F});
    user.MoveTo(middle + Math::Vec3{ring, 0, 0});
    user.Release(MouseButton::Left);
    CHECK(PlaceOf(user, 801).at == Three{0.9, 1, 3.9});
    CHECK(PlaceOf(user, 803).at == Three{2.9, 1, 4.1});
    CHECK(*PlaceOf(user, 803).yaw == doctest::Approx(std::numbers::pi / 2).epsilon(1e-6));
    CHECK(lookedAtFrom() == doctest::Approx(distance));
}

namespace {

// Doors on the ground before the wall, seen from above with a chest and a target; each with what is written of it here.
fs::path MakeDoors(const std::string& name, const std::map<int, std::string>& links = {}) {
    const auto root = MakeTown(name);
    std::string objects;
    const auto add = [&](const int id, const std::string& kind, const std::string& data) {
        const auto more = links.find(id);
        objects += (objects.empty() ? "" : ",\n") + (R"({"id": )" + std::to_string(id)) + R"(, "set": ")" + kind + R"(", "data": {)" + data + "}" +
                   (more != links.end() ? ", " + more->second : "") + "}";
    };
    const auto door = [&](const int id, const std::string& at) {
        add(id, "doors", R"("hinge": )" + at + R"(, "yaw": 0.0, "width": 1.0, "height": 2.1, "thickness": 0.1, "swing": 1.5, "open": false, "color": [0.4, 0.3, 0.2])");
    };
    door(1, "[1.0, 1.0, 3.0]");
    door(2, "[4.0, 1.0, 3.0]");
    door(3, "[1.0, 1.0, 9.0]");
    door(4, "[4.0, 1.0, 9.0]");
    add(101, "targets", R"("at": [0.5, 1, 6], "yaw": 0, "size": [0.6, 1.8, 0.3], "health": 150, "reset_seconds": 3, "overhead": "always", "color": [0.8, 0.2, 0.2])");
    add(803, "chests", R"("at": [3.0, 1, 6], "yaw": 0, "size": [1, 0.6, 0.6], "color": [0.45, 0.32, 0.18], "slots": 6, "table": "rare")");
    WriteFile(ContentFolder(root) / kPath, R"({"version": 1, "id": "town", "objects": [)" + objects + "]}");
    return root;
}

constexpr Math::Vec3 kOnDoor1{1.5F, 1.8F, 2.95F};
constexpr Math::Vec3 kOnDoor2{4.5F, 1.8F, 2.95F};
constexpr Math::Vec3 kOnDoor3{1.5F, 1.8F, 8.95F};
constexpr Math::Vec3 kOnDoor4{4.5F, 1.8F, 8.95F};
constexpr Math::Vec3 kOnTarget{0.5F, 2, 5.85F};
constexpr Math::Vec3 kOnChest{3, 1.6F, 5.9F};

// Not in what is around the map's picture, where the same colors are.
std::vector<ImVec2> InPicture(const ImU32 color) {
    auto all = Drawn(color);
    const ImRect view = PartOf({"view"}).Rect();
    std::erase_if(all, [&](const ImVec2 one) { return !view.Contains(one); });
    return all;
}

// It is all of that color there: while the chosen thing is in no state of another's, or has no route.
ImVec2 DotOf(const ImU32 color = Gui::color::kBlue) {
    const auto corners = InPicture(color);
    REQUIRE_FALSE(corners.empty());
    ImRect around(corners.front(), corners.front());
    for (const ImVec2 corner : corners) around.Add(corner);
    return around.GetCenter();
}

void MoveAt(User& user, const ImVec2 point) { user.MoveBy(point.x - user.Mouse().x, point.y - user.Mouse().y); }

void PullFrom(User& user, const ImVec2 dot, const Math::Vec3 to) {
    MoveAt(user, dot);
    user.Press(MouseButton::Left);
    user.MoveBy(20, 10);
    user.MoveTo(to);
}

void Pull(User& user, const ImVec2 dot, const Math::Vec3 to) {
    PullFrom(user, dot, to);
    user.Release(MouseButton::Left);
    user.Frames(2);
}

void PressAsked(User& user, const std::string& what) {
    REQUIRE(context->OpenPopupStack.Size == 1);
    user.Activate({context->OpenPopupStack[0].Window->Name, what});
}

std::string SceneText(User& user) { return Need(user.Map().Document().Written()).text; }

std::vector<std::string> LinksIn(User& user) {
    std::vector<std::string> all;
    for (const level::Link& link : level::LinksOf(user.Map().Document().Objects())) {
        all.push_back(std::to_string(link.from) + " " + link.At() + ">" + std::to_string(link.to) + (link.act ? " " + link.act->action : ""));
    }
    return all;
}
using Links = std::vector<std::string>;

// On the line, away from what is in its middle and at its ends.
ImVec2 OnLine(const ImU32 color, const Math::Vec3 beside, User& user) {
    user.MoveTo(beside);
    const ImVec2 at = user.Mouse();
    const auto line = InPicture(color);
    REQUIRE_FALSE(line.empty());
    return *std::ranges::min_element(line, {}, [&](const ImVec2 one) { return std::hypot(one.x - at.x, one.y - at.y); });
}

} // namespace

TEST_CASE("a link is pulled from the dot of what is chosen to one that is lit, and is what the command line makes") {
    const auto root = MakeDoors("window-link");
    User user(root, ProjectFolder(root));
    user.Settle();
    LookDown(user);
    const std::string before = SceneText(user);
    CHECK(InPicture(Gui::color::kBlue).empty());
    user.Map().Choose({1, 2});
    user.Settle();
    CHECK(InPicture(Gui::color::kBlue).empty());
    user.Map().Choose({101}); // nothing happens to a target
    user.Settle();
    CHECK(InPicture(Gui::color::kBlue).empty());
    user.Map().Choose({1});
    user.Settle();
    const ImVec2 dot = DotOf();

    // What it can be connected to is lit, and nothing else: whose is each blue corner?
    std::vector<ImVec2> middles;
    for (const Math::Vec3 at : {kOnDoor1, kOnDoor2, kOnDoor3, kOnDoor4, kOnChest, kOnTarget}) {
        user.MoveTo(at);
        middles.push_back(user.Mouse());
    }
    std::vector<int> lit(middles.size());
    PullFrom(user, dot, {3, 1, 3});
    for (const ImVec2 corner : InPicture(Gui::color::kBlue)) {
        const auto nearest = std::ranges::min_element(middles, {}, [&](const ImVec2 one) { return std::hypot(one.x - corner.x, one.y - corner.y); });
        ++lit[static_cast<std::size_t>(nearest - middles.begin())];
    }
    for (std::size_t i = 1; i < lit.size(); ++i) {
        CAPTURE(i);
        CHECK((lit[i] > 0) == (i != 5));
    }
    user.Release(MouseButton::Left);

    PullFrom(user, dot, kOnDoor2);
    CHECK(Says("扉 2　離すとつなぎます"));
    CHECK(Says("光っている物につなぐ"));
    // Escape, and where there is nothing: nothing is asked.
    user.Tap(KeyCode::Escape);
    CHECK_FALSE(Says("離すとつなぎます"));
    user.Release(MouseButton::Left);
    CHECK(context->OpenPopupStack.Size == 0);
    Pull(user, dot, {3, 1, 12});
    CHECK(context->OpenPopupStack.Size == 0);
    // On one that can do nothing, why.
    PullFrom(user, dot, kOnTarget);
    CHECK_FALSE(Says("離すとつなぎます"));
    user.Release(MouseButton::Left);
    CHECK(context->OpenPopupStack.Size == 0);
    CHECK(Says("的 101 にできる動作はありません"));
    // Asked and given up.
    for (const bool isKey : {true, false}) {
        Pull(user, dot, kOnDoor2);
        CHECK(Says("扉 1 と 扉 2"));
        if (isKey) user.Tap(KeyCode::Escape);
        else PressAsked(user, "###cancel");
        CHECK(context->OpenPopupStack.Size == 0);
    }
    CHECK(SceneText(user) == before);
    CHECK_FALSE(user.Map().CanUndo());
    CHECK(user.Map().Chosen() == Ids{1});

    Pull(user, dot, kOnDoor2);
    PressAsked(user, "###connect");
    CHECK(LinksIn(user) == Links{"1 state>2"});
    const Workspace other(Utf8(root / "other"), "object_fps_pvp", ProjectFolder(root), Utf8(ContentFolder(root)));
    auto level = Need(level::Level::Open(user.Map().Document().Shared(), other, "town", user.Map().Document().Walls()));
    static_cast<void>(Need(level.Connect(1, 2, {})));
    CHECK(SceneText(user) == Need(level.Written()).text);
    CHECK(user.Map().Chosen() == Ids{1});
    user.Command(KeyCode::Z);
    CHECK(SceneText(user) == before);

    // As an act, the event and the action chosen.
    Pull(user, dot, kOnDoor2);
    PressAsked(user, "###act");
    PressAsked(user, "##event");
    REQUIRE(context->OpenPopupStack.Size == 2);
    user.Activate({context->OpenPopupStack[1].Window->Name, "###opened"});
    PressAsked(user, "##action");
    REQUIRE(context->OpenPopupStack.Size == 2);
    user.Activate({context->OpenPopupStack[1].Window->Name, "###close"});
    PressAsked(user, "###connect");
    CHECK(LinksIn(user) == Links{"1 on.opened[0]>2 close"});
    CHECK(Says("開いた → 閉める"));
    // Nothing is undone under a held one, by whatever asks for it: the keys do not while the button is down.
    PullFrom(user, DotOf(), {3, 1, 12});
    user.Map().Undo();
    CHECK(LinksIn(user) == Links{"1 on.opened[0]>2 close"});
    user.Tap(KeyCode::Escape);
    user.Release(MouseButton::Left);
    // Where it is cut away there is no dot.
    static_cast<void>(DotOf());
    user.Map().CutAt(0.4F);
    user.Settle();
    CHECK(InPicture(Gui::color::kBlue).empty());
}

TEST_CASE("an arrow is taken where a line goes over it") {
    const auto root = MakeDoors("window-link-under-arrow", {{803, R"("on": {"used": [{"target": 1, "action": "open"}]})"}});
    User user(root, ProjectFolder(root));
    user.Settle();
    LookDown(user);
    user.Map().Choose({803});
    user.Settle();
    MoveAt(user, OnLine(Gui::color::kGreen, {3, 2.6F, 6}, user)); // it begins over a low thing's name, where the arrow up is
    user.Press(MouseButton::Left);
    user.MoveBy(0, -60);
    user.Release(MouseButton::Left);
    CHECK(PlaceOf(user, 803).at[1] > 1);
    CHECK(user.Map().Chosen() == Ids{803});
}

TEST_CASE("before it is made one is told what else a link does: whom it joins, what it takes away") {
    const auto root = MakeDoors("window-link-asks", {{2, R"("state": {"of": 4})"}, {3, R"("state": {"of": 4}, "on": {"opened": [{"target": 1, "action": "open"}]})"}});
    User user(root, ProjectFolder(root));
    user.Settle();
    LookDown(user);
    user.Map().Choose({1});
    user.Settle();
    const ImVec2 dot = DotOf();
    Pull(user, dot, kOnDoor2);
    CHECK(Says("扉 4 の組に加わります"));
    CHECK(Says("いらなくなるつなぎ 1 本を外します"));
    PressAsked(user, "###act");
    CHECK_FALSE(Says("の組に加わります"));
    PressAsked(user, "###same");
    CHECK(Says("扉 4 の組に加わります"));
    PressAsked(user, "###connect");
    CHECK(LinksIn(user) == Links{"1 state>4", "2 state>4", "3 state>4"});
    user.Map().Choose({803});
    user.Settle();
    Pull(user, DotOf(), kOnDoor1);
    CHECK_FALSE(Says("ずっと同じ状態にする"));
    PressAsked(user, "###connect");
    CHECK(LinksIn(user) == Links{"1 state>4", "2 state>4", "3 state>4", "803 on.used[0]>803 search", "803 on.used[1]>1 toggle"});
}

TEST_CASE("a click on a link chooses it: it is changed, its end goes to another, and Delete takes it alone") {
    const auto root = MakeDoors("window-link-edit", {{1, R"("on": {"opened": [{"target": 2, "action": "close"}]})"}});
    User user(root, ProjectFolder(root));
    user.Settle();
    LookDown(user);
    CHECK_FALSE(Says("{ 開いた → 閉める }")); // of what is chosen alone
    const auto chooseIt = [&] {
        user.Map().Choose({2}); // seen from either end
        user.Settle();
        CHECK(Says("{ 開いた → 閉める }"));
        MoveAt(user, OnLine(Gui::color::kGreen, kOnDoor1, user));
        user.Click();
        user.Settle();
    };
    chooseIt();
    REQUIRE(user.Map().ChosenLink().has_value());
    CHECK(user.Map().ChosenLink()->to == 2);
    CHECK(user.Map().Chosen().empty());
    CHECK(Says("扉 1 → 扉 2"));
    user.Activate({"properties", "##action"});
    REQUIRE(context->OpenPopupStack.Size == 1);
    user.Activate({context->OpenPopupStack[0].Window->Name, "###open"});
    CHECK(LinksIn(user) == Links{"1 on.opened[0]>2 open"});
    CHECK(user.Map().ChosenLink().has_value());
    user.Activate({"properties", "###same"});
    CHECK(LinksIn(user) == Links{"1 state>2"});
    CHECK(user.Map().ChosenLink()->At() == "state");
    user.Command(KeyCode::Z);
    user.Command(KeyCode::Z);
    CHECK(LinksIn(user) == Links{"1 on.opened[0]>2 close"});

    // The white ends of a chosen one: the one it goes to is at the right.
    const auto takeEnd = [&](const bool atRight, const Math::Vec3 to) {
        const auto ends = InPicture(Gui::color::kChosen);
        REQUIRE_FALSE(ends.empty());
        const auto [left, right] = std::ranges::minmax_element(ends, {}, [](const ImVec2 one) { return one.x; });
        MoveAt(user, atRight ? ImVec2{right->x - 6, right->y} : ImVec2{left->x + 6, left->y});
        user.Press(MouseButton::Left);
        user.MoveBy(20, 10);
        user.MoveTo(to);
    };
    chooseIt();
    takeEnd(true, kOnDoor4);
    CHECK(Says("扉 4　離すとつなぎます"));
    user.Release(MouseButton::Left);
    user.Settle();
    CHECK(LinksIn(user) == Links{"1 on.opened[0]>4 close"}); // the same way: nothing is asked
    CHECK(user.Map().ChosenLink()->to == 4);
    // Not undone under the hand, and given up it is where it was.
    takeEnd(true, kOnDoor2);
    user.Command(KeyCode::Z);
    CHECK(Says("離すとつなぎます"));
    user.Tap(KeyCode::Escape);
    user.Release(MouseButton::Left);
    CHECK(LinksIn(user) == Links{"1 on.opened[0]>4 close"});
    // The other end.
    takeEnd(false, kOnDoor3);
    user.Release(MouseButton::Left);
    user.Settle();
    CHECK(LinksIn(user) == Links{"3 on.opened[0]>4 close"});
    CHECK(user.Map().ChosenLink()->from == 3);
    user.Command(KeyCode::Z);
    REQUIRE(LinksIn(user) == Links{"1 on.opened[0]>4 close"});
    user.Map().ChooseLink(level::LinksOf(user.Map().Document().Objects()).front());
    user.Tap(KeyCode::Delete);
    CHECK(LinksIn(user).empty());
    CHECK(user.Map().Document().Objects().objects.size() == 6);
    user.Command(KeyCode::Z);
    CHECK(LinksIn(user) == Links{"1 on.opened[0]>4 close"});
}

TEST_CASE("a link that is changed is asked about when others change with it, and is still the chosen one") {
    const auto root = MakeDoors("window-link-changes", {{1, R"("state": {"of": 4})"}, {2, R"("on": {"opened": [{"target": 3, "action": "open"}]})"},
                                                        {3, R"("on": {"closed": [{"target": 2, "action": "close"}]})"}, {4, R"("on": {"opened": [{"target": 2, "action": "open"}]})"}});
    User user(root, ProjectFolder(root));
    user.Settle();
    const auto choose = [&](const std::uint64_t from, const std::string& at) {
        const auto links = level::LinksOf(user.Map().Document().Objects());
        const auto link = std::ranges::find_if(links, [&](const level::Link& one) { return one.from == from && one.At() == at; });
        REQUIRE(link != links.end());
        user.Map().ChooseLink(*link);
        user.Settle();
    };
    const Links were = LinksIn(user);
    choose(2, "on.opened[0]");
    user.Activate({"properties", "###same"});
    user.Frames(2);
    CHECK(Says("いらなくなるつなぎ 1 本を外します"));
    PressAsked(user, "###cancel");
    CHECK(LinksIn(user) == were);
    user.Activate({"properties", "###same"});
    user.Frames(2);
    PressAsked(user, "###connect");
    CHECK(LinksIn(user) == Links{"1 state>4", "2 state>3", "4 on.opened[0]>2 open"});
    CHECK(user.Map().ChosenLink()->from == 2);
    user.Command(KeyCode::Z);
    REQUIRE(LinksIn(user) == were);
    // Not that of another in the group it joins.
    choose(4, "on.opened[0]");
    user.Activate({"properties", "###same"});
    CHECK(context->OpenPopupStack.Size == 0);
    CHECK(LinksIn(user) == Links{"1 state>4", "2 state>4", "2 on.opened[0]>3 open", "3 on.closed[0]>2 close"});
    CHECK(user.Map().ChosenLink()->from == 2);
}

TEST_CASE("a file changed outside while the mouse is down on a link leaves nothing of that link in the hand") {
    const auto root = MakeDoors("window-link-outside", {{1, R"("on": {"opened": [{"target": 2, "action": "close"}]})"}});
    User user(root, ProjectFolder(root));
    user.Settle();
    LookDown(user);
    user.Map().Choose({1});
    user.Settle();
    MoveAt(user, OnLine(Gui::color::kGreen, kOnDoor1, user));
    user.Press(MouseButton::Left);
    WriteFile(ContentFolder(root) / kPath, ReadFile(ContentFolder(MakeDoors("window-link-outside-new")) / kPath));
    user.Until([&] { return LinksIn(user).empty(); });
    user.Release(MouseButton::Left);
    user.Settle();
    CHECK_FALSE(user.Map().ChosenLink().has_value());
}

TEST_CASE("the links of what is chosen are shown, of a group all; each of several between two can be clicked") {
    const std::string both = R"("on": {"opened": [{"target": 4, "action": "open"}], "closed": [{"target": 4, "action": "close"}]})";
    const auto root = MakeDoors("window-links-shown", {{1, R"("state": {"of": 2})"}, {3, R"("state": {"of": 2}, )" + both}});
    User user(root, ProjectFolder(root));
    user.Settle();
    LookDown(user);
    const auto lines = [&](const Ids& chosen) {
        user.Map().Choose(chosen);
        user.Settle();
        return InPicture(Gui::color::kBlue).size();
    };
    CHECK(lines({}) == 0);
    CHECK(lines({803, 101}) == 0);
    const std::size_t whole = lines({2});
    CHECK(lines({1}) == whole); // from one that is not in the middle too
    CHECK_FALSE(Says("{ 開いた → 開ける }"));
    lines({4});
    CHECK(Says("{ 開いた → 開ける }"));
    CHECK(Says("{ 閉まった → 閉める }"));
    // Each has its height; from the middle of the upper one down there is the other.
    std::vector<std::string> found;
    user.MoveTo((kOnDoor3 + kOnDoor4) * 0.5F);
    const ImVec2 foot = user.Mouse();
    for (float up = 0; up < 260; up += 4) {
        lines({4});
        MoveAt(user, {foot.x + 30, foot.y - up});
        user.Click();
        if (const auto& link = user.Map().ChosenLink(); link && std::ranges::find(found, link->At()) == found.end()) found.push_back(link->At());
    }
    CHECK(found == std::vector<std::string>{"on.opened[0]", "on.closed[0]"});
}

TEST_CASE("the properties list the links of a thing, lead to the other one and take a link out") {
    const auto root = MakeDoors("window-links-listed", {{1, R"("state": {"of": 2}, "on": {"opened": [{"target": 1, "action": "close"}, {"target": 803, "action": "search"}], "used": []})"},
                                                        {3, R"("state": {"of": 2})"}, {4, R"("on": {"closed": [{"target": 1, "action": "open"}, {"target": 99, "action": "open"}]})"}});
    User user(root, ProjectFolder(root));
    user.Settle();
    user.Map().Choose({1});
    user.Settle();
    for (const char* const line : {"開いた → 自分を閉める", "開いた → 宝箱 803：調べる", "使われた → なし", "扉 4：閉まった → 開ける"}) {
        CAPTURE(line);
        CHECK(Says(line));
    }
    CHECK_FALSE(Says("扉 1：開いた → 閉める")); // its own is not among those to it
    CHECK(SaidFrom("同じ状態の物", "この物から").find("なし") == std::string_view::npos);
    user.Activate({"properties", "###show 3state"});
    CHECK(user.Map().Chosen() == Ids{3});
    // The one that all follow leaves nobody: the chosen one leaves it.
    user.Settle();
    user.Activate({"properties", "###remove 3state"});
    CHECK(LinksIn(user).size() == 5);
    user.Map().Choose({1});
    user.Settle();
    user.Activate({"properties", "###remove 1on.opened[0]"});
    CHECK(LinksIn(user) == Links{"1 state>2", "1 on.opened[0]>803 search", "4 on.closed[0]>1 open", "4 on.closed[1]>99 open"});
    user.Map().Choose({4});
    user.Settle();
    CHECK(Says("相手がありません（番号 99）"));
    CHECK(Says("{ ? }"));
    user.Activate({"properties", "###remove 4on.closed[1]"});
    CHECK_FALSE(Says("{ ? }"));
}

TEST_CASE("a link that is written where the game takes none is shown all the same, and can be taken out") {
    const auto root = MakeDoors("window-links-odd", {{1, R"("state": {"of": 2})"}, {2, R"("state": {"of": 803}, "on": {"opened": [{"target": 101, "action": "open"}]})"}, {4, R"("on": 5)"}, {101, R"("state": {"of": 1}, "on": {"hit": [{"target": 1, "action": "open"}]})"}});
    User user(root, ProjectFolder(root));
    user.Settle();
    const auto choose = [&](const Ids& ids) {
        user.Map().Choose(ids);
        user.Settle();
    };
    choose({2});
    CHECK(Says("このつなぎは働きません（相手：宝箱 803）"));
    // The other follows it, though its own is broken: it is the other that leaves.
    choose({1});
    user.Activate({"properties", "###remove 1state"});
    CHECK(LinksIn(user) == Links{"2 state>803", "2 on.opened[0]>101 open", "101 state>1", "101 on.hit[0]>1 open"});
    choose({4});
    CHECK(Says("つなぎの書き方が読めないので、つなげません"));
    choose({803});
    CHECK(Says("扉 2：ずっと同じ状態にする"));
    CHECK_FALSE(Says("同じ状態の物"));
    choose({101});
    CHECK(Says("扉 2：開いた → "));
    CHECK_FALSE(Says("＋ 追加")); // nothing happens to it
    CHECK(Says("このつなぎは働きません（相手：扉 1）"));
    CHECK(Says("hit → 扉 1：開ける"));
    user.Activate({"properties", "###remove 101on.hit[0]"});
    user.Settle();
    user.Activate({"properties", "###remove 101state"});
    CHECK(LinksIn(user) == Links{"2 state>803", "2 on.opened[0]>101 open"});
}

TEST_CASE("a problem of a link leads to the link, one of an event to the links of the thing") {
    const auto root = MakeDoors("window-links-wrong", {{1, R"("state": {"of": 2}, "on": {"opened": [{"target": 803, "action": "search"}]})"}, {4, R"("on": {"closed": [{"target": 99, "action": "open"}]})"}});
    const auto problem = [](const std::string& id, const std::string& member) {
        return R"({"path": "scenes/town.json", "object": )" + id + R"(, "member": ")" + member + R"(", "detail": "x", "message": {"ja": "wrong )" + member + R"(", "en": "e"}})";
    };
    BuildGame(root, "[" + problem("1", "on.opened[0].action") + ", " + problem("1", "state.of") + ", " + problem("4", "on.closed[0].target") + ", " + problem("1", "on.used") + "]");
    User user(root, ProjectFolder(root));
    user.Settle();
    user.Until([&] { return !user.Map().Wrong().empty(); });
    REQUIRE(user.Map().Wrong().size() == 4);
    user.Activate({"bar", "###problems"});
    CHECK(Says("つなぎ：開いた → 宝箱 803"));
    CHECK(Says("つなぎ：扉 2"));
    for (std::size_t i = 0; i < 4; ++i) {
        const std::string member = user.Map().Wrong()[i].member;
        CAPTURE(member);
        user.Map().Choose({});
        user.Activate({"problems", "###" + std::to_string(i)});
        user.Settle();
        CHECK(HowOften("wrong " + member) == 2); // in the list and with the link
        if (member == "on.used") {
            CHECK(user.Map().Chosen() == Ids{1});
            CHECK_FALSE(user.Map().ChosenLink().has_value());
        } else {
            REQUIRE(user.Map().ChosenLink().has_value());
            CHECK(member.starts_with(user.Map().ChosenLink()->At() + "."));
        }
        if (member == "on.closed[0].target") CHECK(HowOften("相手がありません（番号 99）") == 3); // in the list, and twice where it is shown
    }
}

TEST_CASE("things copied together are connected as the originals are, in the step that copies them") {
    const auto root = MakeDoors("window-links-copied", {{1, R"("state": {"of": 2}, "on": {"opened": [{"target": 1, "action": "close"}, {"target": 803, "action": "search"}]})"}, {3, R"("state": {"of": 2})"}});
    User user(root, ProjectFolder(root));
    user.Settle();
    LookDown(user);
    const std::string before = SceneText(user);
    const Links were = LinksIn(user);
    user.Map().Choose({1, 2});
    user.Key(KeyCode::ShiftLeft, ButtonState::Pressed);
    user.MoveTo(kOnDoor1);
    user.Press(MouseButton::Left);
    user.MoveTo(kOnDoor1 + Math::Vec3{0, 0, 2});
    user.MoveTo(kOnDoor1 + Math::Vec3{0, 0, 3.5F});
    user.Release(MouseButton::Left);
    user.Key(KeyCode::ShiftLeft, ButtonState::Released);
    const Ids made = user.Map().Chosen();
    REQUIRE(made.size() == 2);
    REQUIRE(made != Ids{1, 2});
    const std::string one = std::to_string(made[0]);
    Links now = were;
    now.push_back(one + " state>" + std::to_string(made[1]));
    now.push_back(one + " on.opened[0]>" + one + " close");
    CHECK(LinksIn(user) == now);
    user.Command(KeyCode::Z);
    CHECK(SceneText(user) == before);
}

TEST_CASE("what is taken out says how many links went with it, each once") {
    const auto root = MakeDoors("window-links-went", {{1, R"("state": {"of": 2}, "on": {"opened": [{"target": 1, "action": "close"}, {"target": 4, "action": "open"}]})"}, {3, R"("state": {"of": 2})"},
                                                      {803, R"("on": {"used": [{"target": 2, "action": "open"}]})"}});
    User user(root, ProjectFolder(root));
    user.Settle();
    const std::string before = SceneText(user);
    user.Map().Choose({2});
    user.Tap(KeyCode::Delete);
    CHECK(Says("扉 2 と、つなぎ 3 本を削除しました"));
    CHECK(Says("宝箱 803：使うと、もとの動作（調べる）に戻ります"));
    CHECK(LinksIn(user) == Links{"1 on.opened[0]>1 close", "1 on.opened[1]>4 open"});
    user.Command(KeyCode::Z);
    CHECK_FALSE(Says("削除しました"));
    CHECK(SceneText(user) == before);
    // Both ends of two of them; what is gone itself does nothing again.
    user.Map().Choose({1, 2, 803});
    user.Tap(KeyCode::Delete);
    CHECK(Says("3 個と、つなぎ 4 本を削除しました"));
    CHECK_FALSE(Says("もとの動作"));
    user.Command(KeyCode::Z);
    CHECK(SceneText(user) == before);
    user.Map().Choose({101});
    user.Tap(KeyCode::Delete);
    CHECK_FALSE(Says("削除しました")); // it had none
    CHECK(FindPart("notice") == nullptr);
}

TEST_CASE("a link is added from the button by the links as well: the next click is where it is let go") {
    const auto root = MakeDoors("window-link-add");
    User user(root, ProjectFolder(root));
    user.Settle();
    LookDown(user);
    const std::string before = SceneText(user);
    user.Map().Choose({1});
    user.Settle();
    Pull(user, DotOf(), kOnDoor2);
    PressAsked(user, "###connect");
    const std::string pulled = SceneText(user);
    REQUIRE(pulled != before);
    user.Command(KeyCode::Z);
    const auto add = [&] { user.Activate({"properties", "###add"}); };
    const auto clickAt = [&](const Math::Vec3 at) {
        user.MoveTo(at);
        user.Click();
        user.Frames(2);
    };

    add();
    user.MoveTo(kOnDoor2);
    CHECK(Says("扉 2　クリックでつなぎます"));
    CHECK_FALSE(Says("離すとつなぎます"));
    CHECK(Says("光っている物につなぐ"));
    // One can look around first.
    const auto was = user.Map().View();
    user.Drag(MouseButton::Right, 20, 0);
    CHECK(user.Map().View().yaw != was.yaw);
    user.Wheel(-1);
    CHECK(Math::Length(user.Map().View().eye - was.eye) > 0.1F);
    clickAt(kOnDoor2);
    CHECK(SceneText(user) == before);
    PressAsked(user, "###connect");
    CHECK(SceneText(user) == pulled);
    CHECK(user.Map().Chosen() == Ids{1});
    user.Command(KeyCode::Z);
    CHECK(SceneText(user) == before);

    // Where there is nothing, and to what cannot be connected: it ends as one that was pulled does.
    LookDown(user);
    for (const bool isNothing : {true, false}) {
        add();
        clickAt(isNothing ? Math::Vec3{3, 1, 12} : kOnTarget);
        CHECK(Says("的 101 にできる動作はありません") == !isNothing);
        CHECK(user.Map().Chosen() == Ids{1});
        clickAt(kOnDoor2);
        CHECK(context->OpenPopupStack.Size == 0);
        CHECK(user.Map().Chosen() == Ids{2}); // a click as any other
        user.Map().Choose({1});
        user.Settle();
    }
    // Escape lets it go and nothing else; so does choosing something.
    add();
    user.Tap(KeyCode::Escape);
    CHECK(user.Map().Chosen() == Ids{1});
    clickAt(kOnDoor2);
    CHECK(user.Map().Chosen() == Ids{2});
    add();
    user.Map().Choose({4});
    clickAt(kOnDoor1); // the third is under the ring of the fourth
    CHECK(context->OpenPopupStack.Size == 0);
    CHECK(user.Map().Chosen() == Ids{1});
    CHECK(SceneText(user) == before);
    // One can undo at once.
    user.Map().Redo();
    CHECK(SceneText(user) == pulled);
    add();
    user.Map().Undo();
    CHECK(SceneText(user) == before);
    CHECK_FALSE(user.Map().IsBusy());

    CHECK(Says("＋ 追加"));
    user.Map().Choose({101}); // nothing happens to a target
    user.Settle();
    CHECK_FALSE(Says("＋ 追加"));
    user.Map().Choose({1, 2});
    user.Settle();
    CHECK_FALSE(Says("＋ 追加"));
}

TEST_CASE("how a thing starts is said where it follows another, and is written only where it is asked for") {
    const auto root = MakeDoors("window-link-start", {{1, R"("state": {"of": 2})"}});
    const auto change = [](const fs::path& file, const std::string& from, const std::string& to) {
        std::string text = ReadFile(file);
        REQUIRE(text.find(from) != std::string::npos);
        for (std::size_t at = 0; (at = text.find(from, at)) != std::string::npos; at += to.size()) text.replace(at, from.size(), to);
        WriteFile(file, text);
    };
    change(ContentFolder(root) / kPath, R"("open": false, )", "");
    change(root / "games/object_fps_pvp/editor/description.json", R"("en": "Starts open"}, )", R"("en": "Starts open"}, "optional": true, )");
    User user(root, ProjectFolder(root));
    user.Settle();
    const std::string before = SceneText(user);
    const auto choose = [&](const Ids& ids) {
        user.Map().Choose(ids);
        user.Settle();
    };
    choose({3});
    CHECK(Says("最初の状態"));
    CHECK_FALSE(Says("合わせます"));
    const int alone = HowOften("設定する"); // among them of how it starts
    CHECK(SaidFrom("最初の状態", "設定する").find("なし") != std::string_view::npos);
    choose({2});
    CHECK(Says("いいえ（つないだ物もこれに合わせます）"));
    CHECK(HowOften("設定する") == alone);
    choose({1});
    CHECK(Says("いいえ（扉 2 に合わせます）"));
    CHECK(HowOften("設定する") == alone - 1);
    CHECK(HowOften("最初から開いている") == 1);
    choose({1, 2}); // several are as they were
    CHECK_FALSE(Says("最初の状態"));
    CHECK(HowOften("最初から開いている") == 1);
    CHECK(SceneText(user) == before);

    choose({2});
    user.Activate({"properties", "2", "open", "###field.fill"});
    CHECK_FALSE(Says("これに合わせます"));
    const std::string given = SceneText(user);
    user.Activate({"properties", "2", "open", "###value"});
    const std::string opened = SceneText(user);
    choose({1});
    CHECK(Says("はい（扉 2 に合わせます）"));
    CHECK(SceneText(user) == opened);
    user.Command(KeyCode::Z);
    CHECK(SceneText(user) == given);
    user.Command(KeyCode::Z);
    CHECK(SceneText(user) == before);
}

TEST_CASE("one that says how it starts shows that, also where it follows another") {
    const auto root = MakeDoors("window-link-start-own", {{1, R"("state": {"of": 2})"}});
    User user(root, ProjectFolder(root));
    user.Settle();
    user.Map().Choose({1});
    user.Settle();
    CHECK(Says("最初の状態"));
    CHECK_FALSE(Says("に合わせます"));
    user.Activate({"properties", "1", "open", "###value"});
    CHECK(SceneText(user).find(R"("open": true)") != std::string::npos);
}

TEST_CASE("what is wrong with how a thing starts is said once, where that is") {
    const std::string wrong = "この項目には使えない値です";
    const auto root = MakeDoors("window-link-start-wrong");
    std::string scene = ReadFile(ContentFolder(root) / kPath);
    scene.replace(scene.find(R"("open": false)"), 13, R"("open": "no", "later": 7)");
    WriteFile(ContentFolder(root) / kPath, scene);
    User user(root, ProjectFolder(root));
    user.Settle();
    user.Map().Choose({1});
    user.Settle();
    CHECK(HowOften(wrong) == 1); // the list of what is wrong is not open
    CHECK(said.find(wrong) > said.find("最初の状態"));
    CHECK(HowOften("later") == 1); // what the game does not know is with the rest
}

TEST_CASE("in both languages what is said of links has its room") {
    const auto root = MakeDoors("window-links-room", {{1, R"("state": {"of": 2}, "on": {"opened": [{"target": 1, "action": "close"}, {"target": 803, "action": "search"}]})"}, {4, R"("on": {"closed": [{"target": 1, "action": "toggle"}]})"}});
    std::string scene = ReadFile(ContentFolder(root) / kPath);
    const std::string first = "\"objects\": [";
    // Low enough in the picture that the dot by its name is not under the tools at the top.
    scene.insert(scene.find(first) + first.size(), R"({"id": 601, "set": "extracts", "data": {"at": [3, 1, 9], "yaw": 0, "size": [1.2, 2.4, 1.2], "color": [0.2, 0.8, 0.9]}}, )");
    WriteFile(ContentFolder(root) / kPath, scene);
    User user(root, ProjectFolder(root));
    user.Settle();
    LookDown(user);
    const auto fits = [&](const std::string& part) {
        CAPTURE(part);
        CHECK(PartOf({part}).ScrollMax.x == 0);
        CHECK(IsTextApart(PartOf({part})));
    };
    for (const Language language : {Language::Japanese, Language::English}) {
        user.Window().Speak(language);
        user.Map().Choose({1});
        user.Settle();
        fits("properties");
        user.Map().ChooseLink(level::LinksOf(user.Map().Document().Objects()).front());
        user.Settle();
        fits("properties");
        for (const std::uint64_t from : {std::uint64_t{3}, std::uint64_t{601}}) { // the second has a long name
            for (const Math::Vec3 to : {kOnDoor1, kOnDoor4}) {
                user.Map().Choose({from});
                user.Settle();
                Pull(user, DotOf(), to);
                user.Settle();
                REQUIRE(context->OpenPopupStack.Size == 1);
                const ImGuiWindow& asked = *context->OpenPopupStack[0].Window;
                fits(asked.Name);
                CHECK(ImRect({0, 0}, context->IO.DisplaySize).Contains(asked.Rect()));
                user.Tap(KeyCode::Escape);
            }
        }
    }
}

namespace {

constexpr ImU32 kRouteColor = IM_COL32(124, 58, 190, 255);
constexpr ImU32 kRouteFaint = IM_COL32(124, 58, 190, 95);
constexpr Math::Vec3 kOnFerry{1, 2, 3};

std::string Trip(const std::vector<std::string>& stops, const std::string& more = R"("turns":"back")") {
    std::string all;
    for (const std::string& stop : stops) all += (all.empty() ? "" : ",") + (R"({"where":)" + stop + "}");
    return R"("trip":{"stops":[)" + all + "]," + more + "}";
}
std::string TripOf(User& user, const std::uint64_t id = 701) { return MoreOf(Data(user, id)); }

ImVec2 OnScreen(User& user, const Math::Vec3 point) {
    user.MoveTo(point);
    return user.Mouse();
}
// The dot the next point begins at.
ImVec2 BesideStop(User& user, const Math::Vec3 stop) {
    const ImVec2 at = OnScreen(user, stop);
    return {at.x + 26, at.y};
}
bool IsNear(const ImU32 color, const ImVec2 at, const float most = 9) {
    return std::ranges::any_of(InPicture(color), [&](const ImVec2 one) { return std::hypot(one.x - at.x, one.y - at.y) <= most; });
}
void ClickAt(User& user, const ImVec2 at) {
    MoveAt(user, at);
    user.Click();
    user.Settle();
}
void ChooseOne(User& user, const std::uint64_t id) {
    user.Map().Choose({id});
    user.Settle();
}

} // namespace

TEST_CASE("a route is drawn on the map, each part of it one step") {
    const auto root = MakeHarbor("window-route", {Ferry(701, "[1, 1, 3]", R"("sails": false)"), Ferry(702, "[1, 1, 9]")});
    User user(root, ProjectFolder(root));
    user.Settle();
    LookDown(user);
    const std::string other = Data(user, 702);
    // What the last step was, and that it was one.
    auto isStep = [&, was = SceneText(user)](const std::string& trip) mutable {
        user.Settle();
        CHECK(TripOf(user) == trip);
        const std::string now = SceneText(user);
        user.Command(KeyCode::Z);
        CHECK(SceneText(user) == was);
        user.Map().Redo();
        user.Settle();
        CHECK(SceneText(user) == now);
        CHECK(Data(user, 702) == other);
        CHECK(user.Map().Chosen() == Ids{701});
        was = now;
    };
    const auto pull = [&](const ImVec2 from, const Math::Vec3 to) { Pull(user, from, to); };
    const std::string on = R"("sails":true,)";
    CHECK(InPicture(kRouteColor).empty());
    ChooseOne(user, 701);
    // Let go where there is no ground, or given up, it is none.
    PullFrom(user, DotOf(kRouteColor), {-2, 1, 8});
    user.Release(MouseButton::Left);
    PullFrom(user, DotOf(kRouteColor), {4, 1, 3});
    user.Tap(KeyCode::Escape);
    user.Release(MouseButton::Left);
    CHECK_FALSE(user.Map().CanUndo());
    CHECK(user.Map().Chosen() == Ids{701});

    pull(DotOf(kRouteColor), {4, 1, 3});
    isStep(on + Trip({"[4,1,3]"}));
    pull(BesideStop(user, {4, 1, 3}), {4, 1, 6});
    isStep(on + Trip({"[4,1,3]", "[4,1,6]"}));
    pull(OnScreen(user, {4, 1, 4.5F}), {2.5F, 1, 5});
    isStep(on + Trip({"[4,1,3]", "[2.5,1,5]", "[4,1,6]"}));
    const ImVec2 was = OnScreen(user, {2.5F, 1, 5});
    PullFrom(user, was, {3, 1, 8});
    CHECK_FALSE(IsNear(kRouteColor, was)); // it is the same one that is held
    user.Release(MouseButton::Left);
    isStep(on + Trip({"[4,1,3]", "[3,1,8]", "[4,1,6]"}));
    ClickAt(user, OnScreen(user, {3, 1, 8}));
    user.Tap(KeyCode::Delete);
    isStep(on + Trip({"[4,1,3]", "[4,1,6]"}));
    PullFrom(user, OnScreen(user, {4, 1, 4.5F}), kOnFerry); // only the end of it goes back to the start
    CHECK_FALSE(Says("離すとぐるっと回ります"));
    user.Tap(KeyCode::Escape);
    user.Release(MouseButton::Left);
    PullFrom(user, BesideStop(user, {4, 1, 6}), kOnFerry);
    CHECK(Says("離すとぐるっと回ります"));
    user.Release(MouseButton::Left);
    isStep(on + Trip({"[4,1,3]", "[4,1,6]"}, R"("turns":"round")"));
    // On the way from the last to the start a new one is the last.
    pull(OnScreen(user, {3.4F, 1, 5.4F}), {3, 1, 7});
    isStep(on + Trip({"[4,1,3]", "[4,1,6]", "[3,1,7]"}, R"("turns":"round")"));
    ClickAt(user, OnScreen(user, {4, 1, 4.5F}));
    user.Tap(KeyCode::Delete);
    isStep(R"("sails":true)");
    CHECK(InPicture(kRouteColor).size() < 100); // its dot
}

TEST_CASE("another's route is taken over from its thing, shown before; where that has none the point is put on the ground") {
    const std::string theirs = R"("trip": {"stops": [{"where": [4, 1, 9]}, {"where": [4, 1, 11]}], "turns": "round", "waits": 3})";
    const auto root = MakeHarbor("window-route-like", {Ferry(701, "[1, 1, 3]", R"("sails": false)"), Ferry(702, "[2, 1, 7]", theirs), Ferry(703, "[4, 1, 5]")});
    User user(root, ProjectFolder(root));
    user.Settle();
    LookDown(user);
    ChooseOne(user, 701);
    const std::string before = SceneText(user);
    const ImVec2 last = OnScreen(user, {4, 1, 11});
    CHECK_FALSE(IsNear(kRouteColor, last, 14));
    PullFrom(user, DotOf(kRouteColor), {2, 2, 7});
    CHECK(Says("離すと同じ経路を写します"));
    CHECK(IsNear(kRouteColor, last, 14));
    user.Release(MouseButton::Left);
    user.Settle();
    CHECK(TripOf(user) == R"("sails":true,)" + Trip({"[4,1,9]", "[4,1,11]"}, R"("turns":"round","waits":3)"));
    CHECK(TripOf(user, 702) == TripOf(user).substr(TripOf(user).find("\"trip\"")));
    user.Command(KeyCode::Z);
    CHECK(SceneText(user) == before);
    PullFrom(user, DotOf(kRouteColor), {4, 1.9F, 5});
    CHECK_FALSE(Says("離すと同じ経路を写します"));
    user.Release(MouseButton::Left);
    user.Settle();
    CHECK(level::RouteOf(user.Map().Document().Game(), *user.Map().Document().Objects().Find(701))->points.size() == 1);
}

TEST_CASE("a chosen point is what is taken out, while its thing stays chosen; Escape leads back to the thing first") {
    const auto root = MakeHarbor("window-route-choose", {Ferry(701, "[1, 1, 3]", R"("trip": {"stops": [{"where": [4, 1, 3]}, {"where": [4, 1, 6]}], "turns": "back"})")});
    User user(root, ProjectFolder(root));
    user.Settle();
    LookDown(user);
    const std::string before = SceneText(user);
    ChooseOne(user, 701);
    CHECK_FALSE(InPicture(kXColor).empty());
    const ImVec2 end = OnScreen(user, {4, 1, 6});
    CHECK_FALSE(IsNear(Gui::color::kChosen, end, 14));
    for (const Math::Vec3 what : {Math::Vec3{4, 1, 3}, Math::Vec3{4, 1, 4.5F}}) { // a point, and all of it
        ClickAt(user, OnScreen(user, what));
        CHECK(user.Map().Routes().Chosen().has_value());
        CHECK(user.Map().Routes().IsPointChosen() == (what.z == 3));
        CHECK(IsNear(Gui::color::kChosen, end, 14) == (what.z != 3));
        CHECK(user.Map().Chosen() == Ids{701});
        CHECK(InPicture(kXColor).empty());
        user.Tap(KeyCode::Escape);
        user.Settle();
        CHECK_FALSE(user.Map().Routes().Chosen().has_value());
        CHECK(user.Map().Chosen() == Ids{701});
        CHECK_FALSE(InPicture(kXColor).empty());
    }
    user.Tap(KeyCode::Escape);
    CHECK(user.Map().Chosen().empty());
    CHECK(SceneText(user) == before);
    // Not with Shift, which chooses things.
    ChooseOne(user, 701);
    user.Key(KeyCode::ShiftLeft, ButtonState::Pressed);
    ClickAt(user, OnScreen(user, {4, 1, 3}));
    user.Key(KeyCode::ShiftLeft, ButtonState::Released);
    CHECK_FALSE(user.Map().Routes().Chosen().has_value());
    // Without the chosen last one its index would be all of the route's.
    Pull(user, BesideStop(user, {4, 1, 6}), {4, 1, 8});
    user.Settle();
    ClickAt(user, OnScreen(user, {4, 1, 8}));
    CHECK(user.Map().Routes().IsPointChosen());
    user.Command(KeyCode::Z);
    user.Settle();
    CHECK_FALSE(user.Map().Routes().Chosen().has_value());
    // The last one takes the route along.
    ChooseOne(user, 701);
    for (const Math::Vec3 stop : {Math::Vec3{4, 1, 6}, Math::Vec3{4, 1, 3}}) {
        ClickAt(user, OnScreen(user, stop));
        user.Tap(KeyCode::Delete);
        user.Settle();
    }
    CHECK(TripOf(user).empty());
    CHECK(user.Map().Document().Objects().Find(701) != nullptr);
}

TEST_CASE("the ring is taken where a line goes over it, and a point of a route before the ring") {
    const auto onRing = [](User& user, const Math::Vec3 at, const Math::Vec3 to) {
        return at + Math::Normalize(to - at) * (1.15F * 0.13F * Math::Length(at - user.Map().View().eye));
    };
    {
        const auto root = MakeDoors("window-link-over-ring", {{803, R"("on": {"used": [{"target": 1, "action": "open"}]})"}});
        User user(root, ProjectFolder(root));
        user.Settle();
        LookDown(user);
        user.Map().Choose({803});
        user.Settle();
        ClickAt(user, OnLine(Gui::color::kGreen, onRing(user, {3, 1, 6}, {1.5F, 1, 3}), user));
        CHECK_FALSE(user.Map().ChosenLink().has_value());
    }
    const auto root = MakeHarbor("window-route-over-ring", {Ferry(701, "[1, 1, 3]", R"("trip": {"stops": [{"where": [4, 1, 3]}, {"where": [4, 1, 6]}], "turns": "back"})")});
    User user(root, ProjectFolder(root));
    user.Settle();
    LookDown(user);
    ChooseOne(user, 701);
    const Math::Vec3 ring = onRing(user, {1, 1, 3}, {4, 1, 3});
    ClickAt(user, OnScreen(user, ring));
    CHECK_FALSE(user.Map().Routes().Chosen().has_value());
    user.Enter({"properties", "701", "trip", "stops", "0", "where", "##0"}, std::to_string(ring.x));
    user.Tap(KeyCode::Enter);
    user.Settle();
    ClickAt(user, OnScreen(user, ring));
    CHECK(user.Map().Routes().IsPointChosen());
}

TEST_CASE("the points beside the picture: added with a click each, as many as there can be, and taken out one by one or all") {
    const auto root = MakeHarbor("window-route-list", {Ferry(701, "[1, 1, 3]")});
    User user(root, ProjectFolder(root));
    user.Settle();
    LookDown(user);
    ChooseOne(user, 701);
    CHECK(Says("経路がないので、近くを歩き回ります"));
    const auto points = [&] { return level::RouteOf(user.Map().Document().Game(), *user.Map().Document().Objects().Find(701))->points.size(); };
    const auto press = [&](const std::vector<std::string>& what) {
        Widget widget{"properties", "701"};
        widget.insert(widget.end(), what.begin(), what.end());
        user.Activate(widget);
        user.Settle();
    };
    press({"###route.add"});
    CHECK(user.Map().Routes().Pulled().has_value());
    for (const float z : {3.0F, 5.0F}) ClickAt(user, OnScreen(user, {4, 1, z}));
    CHECK(points() == 2);
    user.Command(KeyCode::Z); // a step each, and one goes on
    CHECK(points() == 1);
    ClickAt(user, OnScreen(user, {4, 1, 5}));
    user.Tap(KeyCode::Escape);
    CHECK_FALSE(user.Map().Routes().Pulled().has_value());
    CHECK(user.Map().Chosen() == Ids{701});
    ClickAt(user, OnScreen(user, {3, 1, 11})); // on nothing
    CHECK(points() == 2);
    ChooseOne(user, 701);
    CHECK_FALSE(Says("経路がないので、近くを歩き回ります"));

    // Until there is no room.
    press({"trip", "stops", "###field.add"});
    for (const float z : {7.0F, 9.0F, 11.0F}) ClickAt(user, OnScreen(user, {4, 1, z}));
    CHECK(points() == 4);
    CHECK_FALSE(user.Map().Routes().Pulled().has_value());
    ChooseOne(user, 701);
    const std::string full = Data(user, 701);
    CHECK_FALSE(IsNear(kRouteColor, BesideStop(user, {4, 1, 9})));
    press({"trip", "stops", "###field.add"});
    CHECK_FALSE(user.Map().Routes().Pulled().has_value());
    Pull(user, OnScreen(user, {4, 1, 4}), {2.5F, 1, 5});
    CHECK(Data(user, 701) == full);
    CHECK_FALSE(user.Map().Routes().Chosen().has_value()); // a pull is no click

    // Its values are changed as any other's.
    ChooseOne(user, 701);
    user.Enter({"properties", "701", "trip", "stops", "1", "where", "##0"}, "3");
    user.Tap(KeyCode::Enter);
    CHECK(TripOf(user) == Trip({"[4,1,3]", "[3,1,5]", "[4,1,7]", "[4,1,9]"}));
    press({"trip", "stops", "1", "###field.remove"});
    CHECK(TripOf(user) == Trip({"[4,1,3]", "[4,1,7]", "[4,1,9]"}));
    CHECK(IsNear(kRouteColor, BesideStop(user, {4, 1, 9})));
    for (int left = 3; left > 0; --left) press({"trip", "stops", "0", "###field.remove"});
    CHECK(TripOf(user).empty());
    user.Command(KeyCode::Z);
    user.Settle();
    CHECK(TripOf(user) == Trip({"[4,1,9]"}));
    press({"###route.remove"});
    CHECK(TripOf(user).empty());
}

TEST_CASE("a route goes with its thing: with a number that is typed, dragged and turned with another") {
    const auto root = MakeHarbor("window-route-moved", {Ferry(701, "[1, 1, 3]", R"("trip": {"stops": [{"where": [3, 1, 3]}, {"where": [3, 1, 6]}], "turns": "back"})"), Ferry(702, "[3, 1, 5]")});
    User user(root, ProjectFolder(root));
    user.Settle();
    LookDown(user);
    const std::string before = SceneText(user);
    ChooseOne(user, 701);
    user.Enter({"properties", "701", "at", "##0"}, "2");
    user.Tap(KeyCode::Enter);
    CHECK(TripOf(user) == Trip({"[4,1,3]", "[4,1,6]"}));
    user.Command(KeyCode::Z);
    CHECK(SceneText(user) == before);
    // Dragged, the route is where it would be.
    user.Map().Choose({}); // the arrows are not over it
    user.Settle();
    const ImVec2 last = OnScreen(user, {3, 1, 8});
    user.MoveTo(kOnFerry);
    user.Press(MouseButton::Left);
    user.MoveTo(kOnFerry + Math::Vec3{0, 0, 1});
    user.MoveTo(kOnFerry + Math::Vec3{0, 0, 2});
    user.Settle();
    CHECK(IsNear(kRouteColor, last, 14));
    user.Release(MouseButton::Left);
    user.Settle();
    CHECK(TripOf(user) == Trip({"[3,1,5]", "[3,1,8]"}));
    user.Command(KeyCode::Z);
    CHECK(SceneText(user) == before);

    user.Map().Choose({701, 702});
    user.Settle();
    CHECK(IsNear(kRouteColor, OnScreen(user, {3, 1, 6}), 14));
    CHECK_FALSE(IsNear(kRouteColor, BesideStop(user, {3, 1, 6}))); // of two it is only seen
    const Math::Vec3 middle{2, 1, 4};
    const float ring = 1.15F * 0.13F * Math::Length(middle - user.Map().View().eye);
    user.MoveTo(middle + Math::Vec3{0, 0, ring});
    user.Press(MouseButton::Left);
    user.MoveTo(middle + Math::Vec3{ring * 0.7F, 0, ring * 0.7F});
    user.MoveTo(middle + Math::Vec3{ring, 0, 0});
    user.Release(MouseButton::Left);
    user.Settle();
    CHECK(PlaceOf(user, 701).at == Three{1, 1, 5});
    CHECK(TripOf(user) == Trip({"[1,1,3]", "[4,1,3]"}));
}

TEST_CASE("how far one goes about that has no route is a ring on the ground, only while it goes at all") {
    const auto root = MakeHarbor("window-route-ring", {Ferry(701, "[3, 1, 5]"), Ferry(702, "[3, 1, 8]", R"("sails": false)"), Ferry(703, "[3, 1, 11]", {}, "raft"),
                                                       Ferry(704, "[1, 1, 8]", R"("trip": {"stops": [{"where": [4, 1, 8]}], "turns": "back"})")});
    User user(root, ProjectFolder(root));
    user.Settle();
    LookDown(user);
    ChooseOne(user, 701);
    for (const Math::Vec3 way : {Math::Vec3{1.5F, 0, 0}, Math::Vec3{0, 0, -1.5F}}) { // the boat's reach
        CHECK(IsNear(kRouteFaint, OnScreen(user, Math::Vec3{3, 1, 5} + way), 12));
        CHECK_FALSE(IsNear(kRouteFaint, OnScreen(user, Math::Vec3{3, 1, 5} + way * 0.6F), 12));
    }
    for (const std::uint64_t id : {702, 703, 704}) {
        CAPTURE(id);
        ChooseOne(user, id);
        CHECK(InPicture(kRouteFaint).empty());
    }
    ChooseOne(user, 703); // its boat goes nowhere
    CHECK(InPicture(kRouteColor).empty());
    CHECK_FALSE(Says("航路"));
}

TEST_CASE("a way the game cannot go is dashed in yellow, the last one round too, and not after a change") {
    const auto root = MakeHarbor("window-route-warned", {Ferry(701, "[1, 1, 3]", R"("trip": {"stops": [{"where": [4, 1, 3]}, {"where": [4, 1, 7]}], "turns": "round"})")});
    BuildGame(root, "[]", R"([{"path": "scenes/town.json", "object": 701, "member": "trip.stops[1].where", "message": {"ja": "地点 1 から 2 へは歩いて行けません", "en": "From 1 to 2 it cannot walk"}, "detail": "a"},
        {"path": "scenes/town.json", "object": 701, "member": "trip.turns", "message": {"ja": "2 から出現地点へは歩いて行けません", "en": "From 2 to the start it cannot walk"}, "detail": "b"}])");
    User user(root, ProjectFolder(root));
    user.Settle();
    LookDown(user);
    user.Until([&] { return user.Map().Wrong().size() == 2; });
    ChooseOne(user, 701);
    const auto isBroken = [&](const Math::Vec3 middle) { return IsNear(Gui::color::kWarning, OnScreen(user, middle), 12); };
    CHECK_FALSE(isBroken({2.5F, 1, 3}));
    CHECK(isBroken({4, 1, 5}));
    CHECK(isBroken({2.5F, 1, 5}));
    CHECK(Says("地点 1 から 2 へは歩いて行けません"));
    WriteFile(WaitOf(root), "");
    Pull(user, OnScreen(user, {4, 1, 7}), {4, 1, 8});
    user.Settle();
    CHECK(TripOf(user) == Trip({"[4,1,3]", "[4,1,8]"}, R"("turns":"round")"));
    CHECK(InPicture(Gui::color::kWarning).empty());
    fs::remove(WaitOf(root));
    // A point in a wall is the editor's to say.
    user.Enter({"properties", "701", "trip", "stops", "0", "where", "##0"}, "6.5");
    user.Tap(KeyCode::Enter);
    user.Settle();
    CHECK(IsNear(Gui::color::kWarning, OnScreen(user, {6.5F, 1, 3}), 14));
}

TEST_CASE("in both languages what is said of a route has its room") {
    const auto root = MakeHarbor("window-route-room", {Ferry(701, "[1, 1, 3]"), Ferry(702, "[1, 1, 9]", R"("trip": {"stops": [{"where": [4, 1, 9]}, {"where": [4, 1, 11]}], "turns": "back", "waits": 3})")});
    User user(root, ProjectFolder(root));
    user.Settle();
    LookDown(user);
    for (const Language language : {Language::Japanese, Language::English}) {
        user.Window().Speak(language);
        for (const std::uint64_t id : {701, 702}) {
            CAPTURE(id);
            ChooseOne(user, id);
            CHECK(PartOf({"properties"}).ScrollMax.x == 0);
            CHECK(IsTextApart(PartOf({"properties"})));
        }
    }
}

TEST_CASE("while the mouse has hold of a thing, the keys do not take it away") {
    const auto root = MakeTown("window-hold-keys");
    User user(root, ProjectFolder(root));
    user.Settle();
    LookDown(user);
    user.Map().Choose({803});
    user.Tap(KeyCode::Delete);
    const Math::Vec3 top{3, 3.4F, 9};
    user.MoveTo(top);
    user.Press(MouseButton::Left);
    user.Map().Choose({804});
    user.Tap(KeyCode::Delete);
    user.Command(KeyCode::Z);
    CHECK(user.Map().Document().Objects().Find(804) != nullptr);
    CHECK(user.Map().Document().Objects().Find(803) == nullptr);
    user.MoveTo(top + Math::Vec3{1.1F, 0, 2.9F});
    user.Release(MouseButton::Left);
    CHECK(PlaceOf(user, 804).at == Three{4, 1, 12});
}

TEST_CASE("Delete takes the chosen thing out, and not while a text is typed") {
    const auto root = MakeTown("window-delete");
    User user(root, ProjectFolder(root));
    user.Settle();
    const auto isThere = [&] { return user.Map().Document().Objects().Find(804) != nullptr; };
    user.Map().Choose({804});
    user.Activate({"list", "##filter"});
    user.Tap(KeyCode::Backspace);
    CHECK(isThere());
    user.Tap(KeyCode::Enter);
    user.Tap(KeyCode::Delete);
    CHECK_FALSE(isThere());
    CHECK(user.Map().Chosen().empty());
    user.Command(KeyCode::Z);
    CHECK(isThere());
}

TEST_CASE("the keys of a text that is typed are the text's") {
    const auto root = MakeTown("window-text-keys");
    User user(root, ProjectFolder(root));
    user.Settle();
    user.Map().Choose({804});
    user.Tap(KeyCode::Delete);
    user.Enter({"list", "##filter"}, "8");
    user.Command(KeyCode::Z);
    CHECK(user.Map().Document().Objects().Find(804) == nullptr);
    user.Map().Choose({801});
    user.Settle();
    user.Enter({"properties", "801", "slots", "##value"}, "9");
    user.Command(KeyCode::Z);
    user.Command(KeyCode::Z);
    CHECK(user.Map().Document().Objects().Find(804) == nullptr);
    user.Tap(KeyCode::Enter);
    for (int step = 0; step < 5 && user.Map().Document().CanUndo(); ++step) user.Command(KeyCode::Z);
    CHECK(user.Map().Document().Objects().Find(804) != nullptr);
}

TEST_CASE("the button takes back what is being typed; the keys do nothing to a map that is not seen") {
    const auto root = MakeTown("window-undo-button");
    User user(root, ProjectFolder(root));
    user.Settle();
    user.Map().Choose({801});
    user.Settle();
    const std::string before = Data(user, 801);
    user.Enter({"properties", "801", "slots", "##value"}, "9");
    REQUIRE(Data(user, 801) != before);
    user.MoveOver({"bar", "###window.undo"});
    user.Press(MouseButton::Left);
    user.Release(MouseButton::Left);
    CHECK(Data(user, 801) == before);
    user.Command(KeyCode::Y);
    REQUIRE(Data(user, 801) != before);
    fs::create_directories(root / "nothing");
    user.Window().OpenGame(Utf8(root / "nothing"));
    user.Settle();
    user.Command(KeyCode::Z);
    CHECK(Data(user, 801) != before);
}

TEST_CASE("what is one of several is not started again, and what is wrong in it is said at it") {
    const auto root = MakeTown("window-only-shown");
    const std::string raw = R"({"name": "content", "type": "raw", "label": {"ja": "中身", "en": "Contents"}})";
    std::string description = ReadFile(kContract / "description.json");
    REQUIRE(description.find(raw) != std::string::npos);
    description.replace(description.find(raw), raw.size(),
                        R"({"name": "content", "type": "one_of", "label": {"ja": "中身", "en": "Contents"}, "fields": [], "cases": [
          {"by": "table", "label": {"ja": "表", "en": "A table"}, "fields": [{"name": "table", "type": "reference", "label": {"ja": "表", "en": "Table"}, "list": "loot_tables"}]}]})");
    WriteFile(root / "games/object_fps_pvp/editor/description.json", description);
    std::string scene = kScene;
    scene.insert(scene.find("{\"id\": 804,"), R"({"id": 201, "set": "pickups", "data": {"at": [12.0, 1.0, 9.0], "yaw": 0.0, "content": {"table": "gone"}, "respawn": {"seconds": 0}}},
    {"id": 202, "set": "pickups", "data": {"at": [12.0, 1.0, 12.0], "yaw": 0.0, "respawn": {"seconds": 5}}},
    )");
    WriteFile(ContentFolder(root) / kPath, scene);
    User user(root, ProjectFolder(root));
    user.Settle();
    const auto choose = [&](const Ids& ids) {
        user.Map().Choose(ids);
        user.Settle();
    };
    choose({201});
    CHECK(Says("「gone」が見つかりません"));
    const std::string above = "0 より大きく"; // of another field: said there and not here too
    CHECK(Says(above));
    CHECK(said.find(above) == said.rfind(above));
    CHECK_FALSE(Says("設定する"));
    user.Activate({"properties", "201", "content", "table", "##value"});
    user.Activate({"##Combo_00", "###rare"});
    CHECK(Data(user, 201).find(R"("content":{"table":"rare"})") != std::string::npos);
    choose({201, 202}); // the one that has nothing starts, and the other keeps what it has
    CHECK(Says("設定する"));
    user.Activate({"properties", "201", "content", "###field.fill"});
    CHECK(Data(user, 202).find(R"("content":{"table":"crate"})") != std::string::npos);
    CHECK(Data(user, 201).find(R"("content":{"table":"rare"})") != std::string::npos);
}

TEST_CASE("lists that differ are only said to, and start nothing; the same ones are changed together") {
    const auto root = MakeTown("window-lists");
    const std::string raw = R"({"name": "content", "type": "raw", "label": {"ja": "中身", "en": "Contents"}})";
    std::string description = ReadFile(kContract / "description.json");
    REQUIRE(description.find(raw) != std::string::npos);
    description.replace(description.find(raw), raw.size(), R"({"name": "marks", "type": "list", "label": {"ja": "印の一覧", "en": "Marks"}, "min": 1,
          "of": {"type": "text", "label": {"ja": "印", "en": "Mark"}, "initial": "new"}})");
    WriteFile(root / "games/object_fps_pvp/editor/description.json", description);
    std::string scene = kScene;
    scene.insert(scene.find("{\"id\": 804,"), R"({"id": 201, "set": "pickups", "data": {"at": [12.0, 1.0, 9.0], "yaw": 0.0, "marks": ["a"], "respawn": {"seconds": 5}}},
    {"id": 202, "set": "pickups", "data": {"at": [12.0, 1.0, 12.0], "yaw": 0.0, "marks": ["b"], "respawn": {"seconds": 5}}},
    {"id": 203, "set": "pickups", "data": {"at": [12.0, 1.0, 14.0], "yaw": 0.0, "marks": ["b"], "respawn": {"seconds": 5}}},
    )");
    WriteFile(ContentFolder(root) / kPath, scene);
    User user(root, ProjectFolder(root));
    user.Settle();
    user.Map().Choose({201, 202});
    user.Settle();
    CHECK(Says("印の一覧"));
    CHECK_FALSE(Says("印 1"));
    CHECK_FALSE(Says("設定する"));
    user.Map().Choose({202, 203});
    user.Settle();
    user.Activate({"properties", "202", "marks", "###field.add"});
    for (const std::uint64_t id : {202, 203}) CHECK(Data(user, id).find(R"("marks":["b","new"])") != std::string::npos);
    user.Activate({"properties", "202", "marks", "0", "###field.remove"});
    for (const std::uint64_t id : {202, 203}) CHECK(Data(user, id).find(R"("marks":["new"])") != std::string::npos);
    CHECK(Data(user, 201).find(R"("marks":["a"])") != std::string::npos);
}

TEST_CASE("a problem of another map's thing is not this map's; one of this map's is shown at its field") {
    const auto root = MakeTown("window-problem-place");
    BuildGame(root, R"([{"path": "scenes/other.json", "object": 803, "member": "table", "detail": "a"},
        {"path": "scenes/town.json", "object": 803, "member": "table", "detail": "b"},
        {"path": "scenes/town.json", "object": 803, "member": "at", "detail": "c"},
        {"path": "scenes/town.json", "object": 803, "member": "table", "detail": "d", "message": {"ja": "also d", "en": "also d"}}])");
    User user(root, ProjectFolder(root));
    user.World().ResourceMut<C::CameraTargetSizes>()->Set(C::kMainTarget, C::TargetSize{{1440, 560}, 1.0F});
    user.Settle();
    user.Until([&] { return !user.Map().Wrong().empty(); });
    // Under the places the hints have their line, with the problems shown as without.
    const float low = PartOf({"view"}).Rect().Max.y;
    CHECK(low <= 520);
    user.Activate({"bar", "###problems"});
    CHECK(PartOf({"problems"}).Rect().Max.y == doctest::Approx(low));
    CHECK(Says("scenes/other.json 803"));
    user.Activate({"view", "##properties"}); // put away until there is something to see in it
    user.Activate({"problems", "###0"});
    user.Settle();
    CHECK(user.Map().Chosen().empty());
    CHECK(FindPart("properties") == nullptr);
    user.Activate({"problems", "###1"});
    CHECK(user.Map().Chosen() == Ids{803});
    user.Settle();
    CHECK(FindPart("properties") != nullptr);
    const float there = PartOf({"properties"}).Scroll.y;
    CHECK(there > 0);
    CHECK(said.find("also d") != said.rfind("also d")); // in the list and at the field, where another is
    user.Activate({"problems", "###2"});
    user.Settle();
    CHECK(PartOf({"properties"}).Scroll.y < there);
}

TEST_CASE("a value that is typed or dragged is one step, any is taken, and the file's comes back") {
    const auto root = MakeTown("window-edit");
    BuildGame(root);
    User user(root, ProjectFolder(root));
    user.Settle();
    user.Map().Choose({801});
    user.Settle();
    const std::string before = Data(user, 801);
    const auto has = [&](const std::string& text) { return Data(user, 801).find(text) != std::string::npos; };
    user.Enter({"properties", "801", "slots", "##value"}, "99");
    CHECK(has("\"slots\":99"));
    CHECK(Says("<reset>"));
    CHECK(Says("24 以下にしてください"));
    // Saved while it is typed: the draft has it.
    user.Command(KeyCode::S);
    user.Until([&] { return !user.Map().Saving(); });
    user.Settle();
    CHECK(Says("下書きとして保存しました。赤い項目を直すと、ゲームに反映されます"));
    CHECK(ReadFile(ContentFolder(root) / kPath) == kScene);
    CHECK(ReadFile(user.Map().Document().DraftPath()).find("99") != std::string::npos);
    user.Tap(KeyCode::Enter);
    user.Activate({"properties", "801", "slots", "###field.back"});
    CHECK(Data(user, 801) == before);
    user.Command(KeyCode::Z);
    CHECK(has("\"slots\":99"));
    user.Command(KeyCode::Z);
    CHECK(Data(user, 801) == before);
    CHECK_FALSE(user.Map().Document().CanUndo());

    user.MoveOver({"properties", "801", "at", "##0"});
    user.Press(MouseButton::Left);
    for (int i = 0; i < 4; ++i) user.MoveBy(5);
    user.Release(MouseButton::Left);
    CHECK(PlaceOf(user, 801).at[0] > 2.5);
    CHECK(has("\"yaw\":0.0")); // as it is written
    CHECK(has(",1,3.0]"));
    user.Activate({"properties", "801", "at", "###field.back"});
    CHECK(Data(user, 801) == before);
    user.Command(KeyCode::Z);
    user.Command(KeyCode::Z);
    CHECK(Data(user, 801) == before);
    // Given up while it is dragged: what it was, and it does not begin again.
    user.MoveOver({"properties", "801", "at", "##0"});
    user.MoveBy(20); // not a second click at the same point, nor is the next
    user.Press(MouseButton::Left);
    for (int i = 0; i < 4; ++i) user.MoveBy(5);
    REQUIRE(Data(user, 801) != before);
    user.Tap(KeyCode::Escape);
    for (int i = 0; i < 4; ++i) user.MoveBy(5);
    user.Release(MouseButton::Left);
    CHECK(Data(user, 801) == before);
    CHECK_FALSE(user.Map().Document().CanUndo());
    CHECK(user.Map().Chosen() == Ids{801});
    // A place may be on either side of 0, a side has some length.
    const auto dragDown = [&](const Widget& number, const int pixels) {
        user.MoveOver(number);
        user.MoveBy(8); // not a second click at the same point
        user.Press(MouseButton::Left);
        for (int i = 0; i < pixels; ++i) user.MoveBy(-1); // each, but the first two, a little more than 0.05 m
        user.Release(MouseButton::Left);
    };
    dragDown({"properties", "801", "at", "##0"}, 42);
    CHECK(has("\"at\":[0,1,3.0]")); // not -0
    user.Command(KeyCode::Z);
    dragDown({"properties", "801", "size", "##1"}, 60);
    CHECK(has("\"size\":[1.0,0.01,0.6]"));
    user.Command(KeyCode::Z);
    dragDown({"properties", "801", "at", "##0"}, 60);
    CHECK(PlaceOf(user, 801).at[0] < 0);
    user.Command(KeyCode::Z);

    // Escape gives up what was typed, to the last digit of what was there.
    user.Enter({"properties", "801", "at", "##2"}, "7");
    REQUIRE(PlaceOf(user, 801).at[2] == 7);
    user.Tap(KeyCode::Escape);
    CHECK(Data(user, 801) == before);
    CHECK_FALSE(user.Map().Document().CanUndo());
    CHECK(user.Map().Chosen() == Ids{801});
    // The one before it, which one went on from, is a step of its own.
    user.Enter({"properties", "801", "at", "##0"}, "7");
    user.Tap(KeyCode::Tab);
    user.Type("8");
    REQUIRE(PlaceOf(user, 801).at == Three{7, 8, 3});
    user.Tap(KeyCode::Escape);
    CHECK(PlaceOf(user, 801).at == Three{7, 1, 3});
    user.Command(KeyCode::Z);
    CHECK(Data(user, 801) == before);
    CHECK_FALSE(user.Map().Document().CanUndo());

    user.Enter({"properties", "801", "yaw", "##value"}, "90");
    user.Tap(KeyCode::Enter);
    CHECK(has("\"yaw\":1.5707963,"));
    user.Activate({"properties", "801", "reach", "###field.fill"});
    CHECK(has("\"reach\":1"));
    user.Activate({"properties", "801", "reach", "###field.take_out"});
    CHECK_FALSE(has("reach"));
    user.Activate({"properties", "801", "table", "##value"});
    for (int frame = 0; frame < 3; ++frame) {
        user.Frames(1);
        CHECK(has("\"table\":\"crate\"")); // until one is chosen
    }
    user.Activate({"##Combo_00", "###rare"});
    CHECK(has("\"table\":\"rare\""));
    user.MoveOver({"properties", "801", "table", "###field.back"}); // nothing is over it
    user.Click();
    CHECK(has("\"table\":\"crate\""));
}

// A chest's direction goes by 15 degrees, and how far it is used from by 0.1 m to 0.3 m.
void StepChests(const fs::path& root) {
    std::string description = ReadFile(kContract / "description.json");
    const std::size_t chest = description.find(R"("kind": "chests")");
    for (const auto& [name, step] : {std::pair{"yaw", R"("step": 0.2617994, )"}, std::pair{"reach", R"("step": 0.1, "max": 0.3, )"}}) {
        description.insert(description.find("\"label\"", description.find("\"name\": \"" + std::string(name), chest)), step);
    }
    WriteFile(root / "games/object_fps_pvp/editor/description.json", description);
}

TEST_CASE("an angle with a step is turned by two buttons: to the next multiple, round, as long as one is held, in one step") {
    const auto root = MakeTown("window-steps");
    StepChests(root);
    std::string scene = kScene;
    const std::size_t other = scene.find("\"yaw\": 0.0", scene.find("\"id\": 803"));
    scene.replace(other, 10, "\"yaw\": 0.6457718"); // 37 degrees
    WriteFile(ContentFolder(root) / kPath, scene);
    User user(root, ProjectFolder(root));
    user.Settle();
    const Widget less{"properties", "801", "yaw", "###less"};
    const Widget more{"properties", "801", "yaw", "###more"};
    const auto choose = [&](const Ids& ids) {
        user.Map().Choose(ids);
        user.Settle();
    };
    const auto has = [&](const std::uint64_t id, const std::string& yaw) { return Data(user, id).find("\"yaw\":" + yaw + ",") != std::string::npos; };
    const auto click = [&](const Widget& button) {
        user.MoveOver(button);
        user.Click();
        user.Settle();
    };
    // Shown as it is, from 0 to 360, and not written for that.
    choose({803});
    CHECK(Says("37°"));
    CHECK_FALSE(user.Map().Document().CanUndo());
    choose({801});
    const std::string before = Data(user, 801);
    CHECK(Says("0°"));
    click(less);
    CHECK(has(801, "-0.2617994"));
    CHECK(Says("345°"));
    click(more);
    CHECK(has(801, "0"));
    user.Click(); // the button is where it was
    user.Settle();
    CHECK(has(801, "0.2617994"));
    CHECK(Says("15°"));
    click(less); // from one as a file writes it
    CHECK(has(801, "0"));
    for (int i = 0; i < 4; ++i) user.Command(KeyCode::Z);
    CHECK(Data(user, 801) == before);
    CHECK_FALSE(user.Map().Document().CanUndo());

    // Held it goes on, past half a turn and round, and is one step.
    user.MoveOver(more);
    user.Press(MouseButton::Left);
    user.Until([&] { return has(801, "3.1415927"); });
    user.Until([&] { return has(801, "-2.8797933"); });
    user.Until([] { return Says("195°"); });
    user.Until([&] { return has(801, "0.2617994"); });
    CHECK_FALSE(user.Map().Document().CanUndo());
    user.Release(MouseButton::Left);
    user.Settle();
    user.Command(KeyCode::Z);
    CHECK(Data(user, 801) == before);
    CHECK_FALSE(user.Map().Document().CanUndo());

    user.MoveOver(less);
    user.Press(MouseButton::Left);
    user.Until([&] { return has(801, "-2.8797933"); });
    user.Until([&] { return has(801, "3.1415927"); }); // half a turn is one number, from either side
    user.Release(MouseButton::Left);
    user.Settle();
    user.Command(KeyCode::Z);
    // Given up while it is held: what it was, and it does not begin again.
    user.MoveOver(more);
    user.Press(MouseButton::Left);
    user.Until([&] { return has(801, "0.5235988"); });
    user.Tap(KeyCode::Escape);
    const auto later = std::chrono::steady_clock::now() + std::chrono::milliseconds(400);
    user.Until([&] { return std::chrono::steady_clock::now() > later; });
    user.Release(MouseButton::Left);
    user.Settle();
    CHECK(Data(user, 801) == before);
    CHECK_FALSE(user.Map().Document().CanUndo());

    // From between two, to the one on that side.
    choose({803});
    const Widget otherLess{"properties", "803", "yaw", "###less"};
    const Widget otherMore{"properties", "803", "yaw", "###more"};
    click(otherLess);
    CHECK(has(803, "0.5235988"));
    user.Command(KeyCode::Z);
    click(otherMore);
    CHECK(has(803, "0.7853982"));
    user.Command(KeyCode::Z);
    CHECK_FALSE(user.Map().Document().CanUndo());

    // Of several every one gets what is next to the first's, in one step.
    choose({801, 803});
    CHECK(Says("複数の値"));
    click(more);
    CHECK(has(801, "0.2617994"));
    CHECK(has(803, "0.2617994"));
    user.Command(KeyCode::Z);
    CHECK(has(801, "0.0"));
    CHECK(has(803, "0.6457718"));
    CHECK_FALSE(user.Map().Document().CanUndo());
}

TEST_CASE("a number with a step goes as far as its bounds, and comes back from beyond them") {
    const auto root = MakeTown("window-steps-bounds");
    StepChests(root);
    std::string scene = kScene;
    for (const auto& [id, reach] : {std::pair{"801", "0.1"}, std::pair{"803", "5"}}) {
        scene.insert(scene.find("\"slots\"", scene.find("\"id\": " + std::string(id))), "\"reach\": " + std::string(reach) + ", ");
    }
    WriteFile(ContentFolder(root) / kPath, scene);
    User user(root, ProjectFolder(root));
    user.Settle();
    const auto has = [&](const std::uint64_t id, const std::string& reach) { return Data(user, id).find("\"reach\":" + reach + ",") != std::string::npos; };
    const auto click = [&](const std::string& id, const char* button) {
        user.Activate({"properties", id, "reach", button});
        user.Settle();
    };
    user.Map().Choose({801});
    user.Settle();
    click("801", "###less"); // it is more than 0
    CHECK(has(801, "0.1"));
    CHECK_FALSE(user.Map().Document().CanUndo());
    // It can be taken out as well: once it is changed two icons are beside the button, which is where it was, and as high
    // as the row.
    user.MoveOver({"properties", "801", "reach", "###more"});
    user.MoveBy(0, 6);
    user.Click();
    user.Settle();
    CHECK(has(801, "0.2"));
    user.Click();
    user.Settle();
    CHECK(has(801, "0.3"));
    user.Command(KeyCode::Z);
    user.Command(KeyCode::Z);
    CHECK(has(801, "0.1"));
    CHECK_FALSE(user.Map().Document().CanUndo());
    // Held beside the button too.
    user.MoveOver({"properties", "801", "reach", "###more"});
    user.Press(MouseButton::Left);
    user.MoveBy(0, 200);
    user.Until([&] { return has(801, "0.3"); });
    const auto later = std::chrono::steady_clock::now() + std::chrono::milliseconds(200);
    user.Until([&] { return std::chrono::steady_clock::now() > later; });
    user.Release(MouseButton::Left);
    user.Settle();
    CHECK(has(801, "0.3"));
    click("801", "###less");
    CHECK(has(801, "0.2"));
    user.Command(KeyCode::Z);
    user.Command(KeyCode::Z);
    CHECK_FALSE(user.Map().Document().CanUndo());

    user.Map().Choose({803});
    user.Settle();
    click("803", "###more");
    CHECK(has(803, "5"));
    click("803", "###less");
    CHECK(has(803, "4.9"));
}

TEST_CASE("what a turn has against a wall is said where it does not move the buttons that turn") {
    const auto root = MakeTown("window-steps-wall");
    StepChests(root);
    std::string scene = kScene;
    scene.replace(scene.find("[2.0, 1, 3.0]"), 13, "[5.45, 1, 8.0]"); // 0.05 m from the wall, and in it once turned
    WriteFile(ContentFolder(root) / kPath, scene);
    User user(root, ProjectFolder(root));
    user.Settle();
    user.Map().Choose({801});
    user.Settle();
    const auto cornerOf = [&](const std::string& button) {
        const Widget widget{"properties", "801", "yaw", button};
        user.MoveOver(widget);
        user.WidthOf(IdOf(widget));
        user.MoveBy(1);
        while (context->HoveredId == IdOf(widget)) user.MoveBy(0, -1);
        return std::pair(user.Mouse().x, user.Mouse().y);
    };
    const std::string wall = "一部が壁にめり込んでいます";
    const auto less = cornerOf("###less");
    const auto more = cornerOf("###more");
    REQUIRE_FALSE(Says(wall));
    user.MoveOver({"properties", "801", "yaw", "###more"});
    user.Click();
    user.Settle();
    REQUIRE(Says(wall));
    CHECK(said.find("向き") < said.find(wall));
    CHECK(said.find(wall) < said.find("大きさ"));
    CHECK(cornerOf("###less") == less);
    CHECK(cornerOf("###more") == more);
}

TEST_CASE("where several differ that is said, and a value that is given is every one's, in one step") {
    const auto root = MakeTown("window-mixed");
    std::string scene = kScene;
    scene.replace(scene.find("\"slots\": 6"), 10, "\"reach\": 2, \"slots\": 6");
    WriteFile(ContentFolder(root) / kPath, scene);
    User user(root, ProjectFolder(root));
    user.Settle();
    user.Map().Choose({801, 803});
    user.Settle();
    const std::string one = Data(user, 801);
    const std::string other = Data(user, 803);
    const auto have = [&](const std::string& text) {
        return Data(user, 801).find(text) != std::string::npos && Data(user, 803).find(text) != std::string::npos;
    };
    const auto back = [&] {
        user.Command(KeyCode::Z);
        CHECK(Data(user, 801) == one);
        CHECK(Data(user, 803) == other);
        CHECK_FALSE(user.Map().Document().CanUndo());
    };
    const auto row = [&](const std::string_view label) {
        const std::size_t from = said.rfind(label);
        REQUIRE(from != std::string::npos);
        return said.substr(from, 60);
    };
    CHECK(row("枠").find("複数の値") != std::string::npos);
    CHECK(row("ドロップ表").find("複数の値") != std::string::npos);
    CHECK(row("later").find("複数の値") != std::string::npos);
    CHECK(row("大きさ").find("複数の値") == std::string::npos);
    // Also what the first of them has already, one digit after the other.
    user.Enter({"properties", "801", "slots", "##value"}, "1");
    user.Type("2");
    user.Tap(KeyCode::Enter);
    CHECK(have("\"slots\":12"));
    back();
    // Given up, each has its own again.
    user.Enter({"properties", "801", "slots", "##value"}, "12");
    REQUIRE(have("\"slots\":12"));
    user.Tap(KeyCode::Escape);
    CHECK(Data(user, 803) == other);
    CHECK_FALSE(user.Map().Document().CanUndo());
    user.Enter({"properties", "801", "slots", "##value"}, "8");
    REQUIRE(have("\"slots\":8"));
    user.Tap(KeyCode::Backspace);
    CHECK(Data(user, 803) == other);
    user.Tap(KeyCode::Enter);
    CHECK_FALSE(user.Map().Document().CanUndo());
    // One axis: the others stay each its own.
    user.Enter({"properties", "801", "at", "##0"}, "3");
    user.Tap(KeyCode::Enter);
    CHECK(PlaceOf(user, 801).at == Three{3, 1, 3});
    CHECK(PlaceOf(user, 803).at == Three{3, 1, 5});
    CHECK(have("\"at\":[3,1"));
    back();
    // Dragged there is nothing to begin at.
    user.MoveOver({"properties", "801", "at", "##2"});
    user.Press(MouseButton::Left);
    for (int i = 0; i < 4; ++i) user.MoveBy(5);
    user.Release(MouseButton::Left);
    CHECK_FALSE(user.Map().Document().CanUndo());
    user.Activate({"properties", "801", "table", "##value"});
    user.Activate({"##Combo_00", "###crate"});
    CHECK(have("\"table\":\"crate\""));
    // Back to the file's, each its own.
    user.Activate({"properties", "801", "table", "###field.back"});
    CHECK(Data(user, 803) == other);
    user.Command(KeyCode::Z);
    back();
    // One of them has none: it is given what is typed.
    CHECK(row("操作できる距離").find("複数の値") != std::string::npos);
    user.Enter({"properties", "801", "reach", "##value"}, "3");
    user.Tap(KeyCode::Enter);
    CHECK(have("\"reach\":3"));
    user.Activate({"properties", "801", "reach", "###field.take_out"});
    CHECK(Data(user, 801).find("reach") == std::string::npos);
    CHECK(Data(user, 803).find("reach") == std::string::npos);
    user.Activate({"properties", "801", "reach", "###field.fill"});
    CHECK(have("\"reach\":1"));
    // What is wrong is said once.
    user.Enter({"properties", "801", "slots", "##value"}, "99");
    user.Tap(KeyCode::Enter);
    const std::string wrong = "24 以下にしてください";
    REQUIRE(Says(wrong));
    CHECK(said.find(wrong) == said.rfind(wrong));
}

TEST_CASE("of several, one that has not what the others have keeps what it has, until that is what is given") {
    const auto root = MakeTown("window-some-have");
    std::string scene = kScene;
    scene.replace(scene.find("[2.0, 1.0, 5.0]"), 15, "[2.0, 1.0]");
    scene.insert(scene.find("{\"id\": 804,"), R"({"id": 1, "set": "pickups", "data": {"at": [12.0, 1.0, 9.0], "respawn": {"seconds": 5}}},
    {"id": 2, "set": "pickups", "data": {"at": [12.0, 1.0, 12.0]}},
    {"id": 101, "set": "targets", "data": {"at": [12.0, 1.0, 3.0], "name": "one"}},
    {"id": 102, "set": "targets", "data": {"at": [12.0, 1.0, 5.0]}},
    )");
    WriteFile(ContentFolder(root) / kPath, scene);
    User user(root, ProjectFolder(root));
    user.Settle();
    user.Map().Choose({803, 801});
    user.Settle();
    const std::size_t later = said.rfind("later"); // which only the second has
    REQUIRE(later != std::string::npos);
    CHECK(said.substr(later, 60).find("複数の値") != std::string::npos);
    const std::string before = Data(user, 803);
    user.Enter({"properties", "803", "at", "##0"}, "3");
    user.Tap(KeyCode::Enter);
    CHECK(PlaceOf(user, 801).at == Three{3, 1, 3});
    CHECK(Data(user, 803) == before);
    user.Map().Choose({1, 2});
    user.Settle();
    // There is a button to fill it in and, once the first is changed, two to take that back: none lies on another.
    user.Map().Choose({1});
    user.Settle();
    user.Enter({"properties", "1", "respawn", "seconds", "##value"}, "6");
    user.Tap(KeyCode::Enter);
    user.Map().Choose({1, 2});
    user.MoveOver({"properties", "1", "respawn", "###field.take_out"});
    const ImVec2 takeOut = user.Mouse(); // however wide the part is: its right edge stays
    const auto isBesideAt = [&](const int width) {
        CAPTURE(width);
        // Its left edge is dragged.
        const float now = PartOf({"properties"}).Size.x;
        user.MoveBy(PartOf({"properties"}).Pos.x - user.Mouse().x);
        for (int left = 0; left < 20 && context->HoveredId == 0; ++left) user.MoveBy(-1);
        user.Press(MouseButton::Left);
        user.MoveBy(now - static_cast<float>(width));
        user.Release(MouseButton::Left);
        user.Settle();
        REQUIRE(PartOf({"properties"}).Size.x == static_cast<float>(width));
        user.MoveBy(takeOut.x - user.Mouse().x, takeOut.y - user.Mouse().y);
        const ImGuiID back = IdOf({"properties", "1", "respawn", "###field.back"});
        for (int left = 0; left < 60 && context->HoveredId != back; ++left) user.MoveBy(-1);
        CHECK(user.WidthOf(back) >= SquareSide());
        const float icons = user.Mouse().x;
        // Nor does one touch another.
        for (int apart = 0; apart < 3; ++apart) {
            CHECK(context->HoveredId == 0);
            user.MoveBy(-1);
        }
        // The button is in their row, or in the next under the value, not under its label.
        const ImGuiID fill = IdOf({"properties", "1", "respawn", "###field.fill"});
        const ImRect all = PartOf({"properties"}).Rect();
        const auto isInRow = [&] {
            while (context->HoveredId != fill && user.Mouse().x > all.Min.x) user.MoveBy(-4);
            return context->HoveredId == fill;
        };
        if (isInRow()) return true;
        user.MoveBy(icons - user.Mouse().x, static_cast<float>(SquareSide()) + context->Style.ItemSpacing.y);
        REQUIRE(isInRow());
        CHECK(user.Mouse().x - static_cast<float>(user.WidthOf(fill)) > all.Min.x + all.GetWidth() / 3);
        return false;
    };
    int wide = 500;
    int narrow = 350;
    REQUIRE(isBesideAt(wide));
    REQUIRE_FALSE(isBesideAt(narrow));
    // About the least width it is beside them at is where it would be the first to touch them.
    while (wide - narrow > 4) {
        const int middle = (wide + narrow) / 2;
        (isBesideAt(middle) ? wide : narrow) = middle;
    }
    user.Command(KeyCode::Z);
    user.Activate({"properties", "1", "respawn", "###field.fill"});
    CHECK(Data(user, 1).find("\"seconds\":5}") != std::string::npos);
    CHECK(Data(user, 2).find("\"respawn\":{\"seconds\":30}") != std::string::npos);
    // A text: every one's while it is typed, each its own when it is emptied.
    user.Map().Choose({101, 102});
    user.Settle();
    const std::string named = Data(user, 101);
    const std::string nameless = Data(user, 102);
    user.Enter({"properties", "101", "name", "##value"}, "a");
    user.Type("b");
    for (const std::uint64_t id : {101, 102}) CHECK(Data(user, id).find("\"name\":\"ab\"") != std::string::npos);
    for (int i = 0; i < 2; ++i) user.Tap(KeyCode::Backspace);
    user.Tap(KeyCode::Enter);
    CHECK(Data(user, 101) == named);
    CHECK(Data(user, 102) == nameless);
    // What is typed on after it was emptied is one step too.
    user.Enter({"properties", "101", "name", "##value"}, "a");
    user.Tap(KeyCode::Backspace);
    user.Type("c");
    user.Type("d");
    user.Tap(KeyCode::Enter);
    CHECK(Data(user, 102).find("\"name\":\"cd\"") != std::string::npos);
    user.Command(KeyCode::Z);
    CHECK(Data(user, 101) == named);
    CHECK(Data(user, 102) == nameless);
}

TEST_CASE("every type of field can be given a value the description allows") {
    const auto root = MakeTown("window-types");
    std::string scene = kScene;
    const std::string last = "{\"id\": 804,";
    scene.insert(scene.find(last), R"({"id": 1, "set": "doors", "data": {"hinge": [12.0, 1.0, 9.0], "yaw": 0.0, "width": "wide", "height": 2.1, "thickness": 0.1, "swing": 1.5, "open": false, "color": [0.4, 0.3, 0.2]}},
    )");
    scene.insert(scene.find(last), R"({"id": 101, "set": "targets", "data": {"at": [12.0, 1.0, 3.0], "yaw": 0.0, "size": [0.6, 1.8, 0.3], "health": 150, "reset_seconds": 3, "overhead": "engaged", "color": [0.8, 0.2, 0.2]}},
    )");
    WriteFile(ContentFolder(root) / kPath, scene);
    User user(root, ProjectFolder(root));
    user.Settle();
    const auto choose = [&](const std::uint64_t id) {
        user.Map().Choose({id});
        user.Settle();
    };
    const auto has = [&](const std::uint64_t id, const std::string& text) { return Data(user, id).find(text) != std::string::npos; };
    choose(1);
    CHECK(Says("\"wide\"")); // no width, and shown as it is
    user.Activate({"properties", "1", "width", "###field.fill"});
    CHECK(has(1, "\"width\":1,"));
    user.Activate({"properties", "1", "open", "###value"});
    CHECK(has(1, "\"open\":true"));
    choose(101);
    CHECK(Says("撃たれたとき"));
    CHECK(Says("3\u00a0s"));
    user.Activate({"properties", "101", "overhead", "##value"});
    user.Activate({"##Combo_00", "###always"});
    CHECK(has(101, "\"overhead\":\"always\""));
    user.Activate({"properties", "101", "name", "###field.fill"});
    user.Activate({"properties", "101", "name", "##value"});
    user.Type("a \"b\" 的");
    user.Tap(KeyCode::Enter);
    CHECK(has(101, R"("name":"a \"b\" 的")"));
    user.Enter({"properties", "101", "size", "##1"}, "2.35");
    user.Tap(KeyCode::Enter);
    CHECK(has(101, "\"size\":[0.6,2.35,0.3]"));
    CHECK(user.Map().Document().Check().empty());
}

TEST_CASE("what a field cannot hold is shown as written, and one whose list cannot be read has nothing to choose from") {
    const auto root = MakeTown("window-unheld");
    std::string scene = kScene;
    scene.replace(scene.find("\"slots\": 6"), 10, "\"reach\": 2, \"slots\": 99999999999999999999");
    std::string description = ReadFile(kContract / "description.json");
    scene.replace(scene.find("[1.2, 2.4, 1.2]"), 15, "[1.2]");
    const std::string reach = "\"name\": \"reach\", \"type\": \"number\"";
    description.replace(description.rfind(reach), reach.size(), "\"name\": \"reach\", \"type\": \"distance\"");
    WriteFile(root / "games/object_fps_pvp/editor/description.json", description);
    scene.insert(scene.find("{\"id\": 804,"), R"({"id": 201, "set": "pickups", "data": {"at": [10.0, 1.0, 9.0], "yaw": 0.0, "content": {}, "respawn": 5}},
    )");
    WriteFile(ContentFolder(root) / kPath, scene);
    WriteFile(ContentFolder(root) / "loot/loot.json", "{");
    User user(root, ProjectFolder(root));
    user.Settle();
    user.Map().Choose({803});
    user.Settle();
    CHECK(Says("99999999999999999999"));
    CHECK(Says("操作できる距離")); // of a type the editor does not know: it is not taken out either
    CHECK_FALSE(Says("<close>"));
    CHECK(Says("rare")); // in no list that was read
    user.Activate({"properties", "803", "table", "##value"});
    CHECK_FALSE(Says("crate"));
    CHECK_FALSE(user.Map().Document().CanUndo());
    user.Map().Choose({201});
    user.Settle();
    user.Activate({"properties", "201", "respawn", "###field.fill"});
    user.Settle();
    CHECK(Data(user, 201).find("\"respawn\":{\"seconds\":30}") != std::string::npos);
    CHECK(Says("再出現までの時間"));
    user.Map().Choose({804}); // a place and no size: it is nowhere to be seen, so nothing to take hold of is either
    user.Settle();
    CHECK_FALSE(Has(kXColor));
}

TEST_CASE("the game is asked once nothing changed for a while, and a click on what it says goes there") {
    const auto root = MakeTown("window-game");
    BuildGame(root, R"([{"path": "scenes/town.json", "object": 803, "member": "table", "message": {"ja": "この表は使えません", "en": "This table cannot be used"}, "detail": "why"},
        {"path": "scenes/town.json", "object": 803, "member": "slots", "detail": "too many"}])");
    User user(root, ProjectFolder(root));
    user.Settle();
    CHECK(user.Map().Wrong().empty());
    user.Until([&] { return !user.Map().Wrong().empty(); });
    user.Settle();
    CHECK(Says("問題 2"));
    for (const std::uint64_t id : {803, 801}) {
        user.Map().Choose({id});
        user.Settle();
        CHECK(Says("この表は使えません") == (id == 803)); // at the thing it is about
    }
    user.Activate({"bar", "###problems"});
    CHECK(Says("宝箱 803  ドロップ表  この表は使えません"));
    CHECK_FALSE(Says("ゲームはこのマップを検査していません"));
    CHECK_FALSE(Says("why"));
    context->Style.HoverStationaryDelay = context->Style.HoverDelayShort = 0;
    user.MoveOver({"problems", "###0"});
    user.Settle();
    CHECK(Says("why"));
    user.Activate({"problems", "###0"});
    CHECK(user.Map().Chosen() == Ids{803});
    CHECK(OffMiddle(user.Map().View(), {2, 1.3F, 5}) < 1e-3F);
    // What the editor finds itself is not said again as the game's.
    user.Enter({"properties", "803", "slots", "##value"}, "77");
    user.Tap(KeyCode::Enter);
    CHECK(user.Map().Wrong().size() == 2);
    BuildGame(root);
    user.Until([&] { return user.Map().Wrong().size() == 1; });
    user.Enter({"properties", "803", "slots", "##value"}, "7");
    user.Tap(KeyCode::Enter);
    user.Command(KeyCode::S);
    user.Until([&] { return !user.Map().Saving(); });
    user.Settle();
    CHECK(Says("保存済み"));
    CHECK(ReadFile(ContentFolder(root) / kPath).find("\"slots\": 7") != std::string::npos);
}

TEST_CASE("what the author should only know is not red") {
    for (const bool isError : {true, false}) {
        const auto root = MakeTown(isError ? "window-red" : "window-yellow");
        std::string scene = kScene;
        // More slots than there may be; or one in the air.
        const std::string was = isError ? "\"slots\": 6" : "[2.0, 1.0, 5.0]";
        scene.replace(scene.find(was), was.size(), isError ? "\"slots\": 66" : "[2.0, 3.0, 5.0]");
        WriteFile(ContentFolder(root) / kPath, scene);
        BuildGame(root);
        User user(root, ProjectFolder(root));
        user.Settle();
        user.Map().Choose({803});
        user.Activate({"bar", "###problems"});
        user.Settle();
        CHECK(Says("問題 1"));
        CHECK(Has(editor::gui::color::kError) == isError);
        CHECK(Has(editor::gui::color::kWarning) != isError);
    }
}

TEST_CASE("what the game only warns of is yellow, leads to its thing, holds no save back, and is not said of what was changed since") {
    const auto root = MakeTown("window-warned");
    BuildGame(root, "[]", R"([{"path": "scenes/town.json", "object": 803, "member": "table", "message": {"ja": "ここへは歩いて行けません", "en": "It cannot walk there"}, "detail": "why"},
        {"path": "scenes/other.json", "object": 5, "detail": "elsewhere"}])");
    User user(root, ProjectFolder(root));
    user.Settle();
    user.Until([&] { return !user.Map().Wrong().empty(); });
    user.Activate({"bar", "###problems"});
    user.Settle();
    CHECK(user.Map().Wrong().size() == 2);
    CHECK(Says("宝箱 803  ドロップ表  ここへは歩いて行けません"));
    CHECK(Says("読み込めますが"));
    CHECK(Has(editor::gui::color::kWarning));
    CHECK_FALSE(Has(editor::gui::color::kError));
    user.Activate({"problems", "###0"});
    user.Settle();
    CHECK(user.Map().Chosen() == Ids{803});
    CHECK(HowOften("ここへは歩いて行けません") == 2); // at the field as well

    // Another map's things are as they were.
    WriteFile(WaitOf(root), "");
    user.Enter({"properties", "803", "slots", "##value"}, "7");
    user.Tap(KeyCode::Enter);
    user.Settle();
    CHECK(user.Map().Wrong().size() == 1);
    CHECK_FALSE(Says("ここへは歩いて行けません"));
    user.Command(KeyCode::S);
    fs::remove(WaitOf(root));
    user.Until([&] { return !user.Map().Saving(); });
    user.Settle();
    CHECK(Says("保存済み"));
    CHECK(ReadFile(ContentFolder(root) / kPath).find("\"slots\": 7") != std::string::npos);
    CHECK(user.Map().Wrong().size() == 2);
}

TEST_CASE("a save with nothing to write leaves what the game said; one asked for while another goes on comes after it") {
    const auto root = MakeTown("window-save-again");
    BuildGame(root, R"([{"path": "scenes/town.json", "object": 803, "member": "table", "detail": "why"}])");
    User user(root, ProjectFolder(root));
    user.Settle();
    user.Until([&] { return !user.Map().Wrong().empty(); });
    user.Command(KeyCode::S);
    user.Until([&] { return !user.Map().Saving(); });
    user.Settle();
    CHECK(user.Map().Wrong().size() == 1);

    BuildGame(root);
    const auto remove = [&](const std::uint64_t id) {
        user.Map().Choose({id});
        user.Tap(KeyCode::Delete);
    };
    const auto has = [&](const std::string& id) { return ReadFile(ContentFolder(root) / kPath).find("\"id\": " + id) != std::string::npos; };
    using GYO::Plugins::ImguiToolWindow::CloseGuard;
    WriteFile(WaitOf(root), "");
    remove(803);
    user.Map().Save();
    user.Settle();
    REQUIRE(user.Map().Saving());
    CHECK(user.World().ResourceMut<CloseGuard>()->Unsaved()); // to close now would leave a draft
    remove(804);
    user.Map().Save();
    user.Map().Choose({801});
    user.Settle();
    user.Enter({"properties", "801", "slots", "##value"}, "9"); // and goes on typing
    REQUIRE(user.Map().Saving());
    fs::remove(WaitOf(root));
    user.Until([&] { return !user.Map().Saving(); });
    user.Settle();
    CHECK_FALSE(has("803"));
    CHECK_FALSE(has("804"));
    CHECK(ReadFile(ContentFolder(root) / kPath).find("\"slots\": 9") == std::string::npos);
    CHECK(user.Map().Document().WhereKept() == level::KeptIn::Nowhere);
    CHECK_FALSE(Says("保存済み"));
}

TEST_CASE("without a build a save is a draft and says why; the draft is there the next time") {
    const auto root = MakeTown("window-draft");
    {
        User user(root, ProjectFolder(root));
        user.Settle();
        user.Map().Choose({804});
        user.Tap(KeyCode::Delete);
        user.Command(KeyCode::S);
        user.Until([&] { return !user.Map().Saving(); });
        user.Settle();
        CHECK(Says("下書きとして保存しました。ゲームがまだビルドされていません"));
    }
    {
        User user(root);
        user.Settle();
        CHECK(user.Map().Document().Objects().Find(804) == nullptr);
        CHECK(Says("下書き（ゲームには未反映）"));
        CHECK(Says("下書きを開いています"));
        CHECK(ReadFile(ContentFolder(root) / kPath) == kScene);
    }
    // The file it was made from is another by now.
    WriteFile(ContentFolder(root) / kPath, std::string(kScene) + "\n");
    User user(root);
    user.Settle();
    CHECK(Says("このファイルは、エディターの外で変更されています"));
    CHECK(Says("自分の変更を残す"));
    // A save that does not get as far as the file does not answer it.
    user.Command(KeyCode::S);
    user.Until([&] { return !user.Map().Saving(); });
    user.Settle();
    CHECK(Says("自分の変更を残す"));
}

TEST_CASE("before changes are lost one is asked: to stay, to give them up, or to save first") {
    using GYO::Plugins::ImguiToolWindow::CloseAnswer;
    using GYO::Plugins::ImguiToolWindow::CloseGuard;
    const auto root = MakeTown("window-leave");
    WriteFile(ContentFolder(root) / "maps/bare.json", R"({"id": "bare", "map": "sample.map.town", "scene": "scenes/bare.json"})");
    WriteFile(ContentFolder(root) / "scenes/bare.json", "{\"version\": 1, \"objects\": []}\n");
    User user(root, ProjectFolder(root));
    user.Settle();
    const auto isOpen = [&](const std::string& map) { return user.Window().Map() != nullptr && user.Map().Document().Map().id == map; };
    const auto toOther = [&] {
        user.Activate({"list", "##map"});
        user.Activate({"##Combo_00", "bare"});
        user.Settle();
    };
    const auto answer = [&](const CloseAnswer how) {
        REQUIRE(user.World().ResourceMut<CloseGuard>()->AskingBeforeReplace());
        user.World().ResourceMut<CloseGuard>()->Answer(how);
        user.Settle();
    };
    const auto remove = [&](const std::uint64_t id) {
        user.Map().Choose({id});
        user.Tap(KeyCode::Delete);
    };
    remove(804);
    toOther();
    CHECK(user.World().ResourceMut<CloseGuard>()->Text().save == "保存する");
    answer(CloseAnswer::KeepEditing);
    CHECK_FALSE(user.World().ResourceMut<CloseGuard>()->AskingBeforeReplace());
    CHECK(isOpen("town"));
    toOther();
    answer(CloseAnswer::Save);
    user.Until([&] { return isOpen("bare"); });
    user.Window().OpenMap("town");
    user.Settle();
    CHECK(user.Map().Document().WhereKept() == level::KeptIn::Draft);
    remove(803);
    toOther();
    answer(CloseAnswer::Discard);
    CHECK(isOpen("bare"));
    user.Window().OpenMap("town");
    user.Settle();
    CHECK(user.Map().Document().Objects().Find(803) != nullptr);
}

TEST_CASE("the window closes on what is in the game's file; a draft says why first, and closes when asked again") {
    using GYO::Plugins::ImguiToolWindow::CloseAnswer;
    using GYO::Plugins::ImguiToolWindow::CloseGuard;
    for (const bool answers : {false, true}) {
        const auto root = MakeTown(answers ? "window-close-save" : "window-close-saved");
        User user(root, ProjectFolder(root));
        user.Settle();
        const auto guard = [&]() -> CloseGuard& { return *user.World().ResourceMut<CloseGuard>(); };
        const auto closes = [&] { return user.World().ResourceMut<W::WindowRequest>()->close; };
        const auto remove = [&](const std::uint64_t id) {
            user.Map().Choose({id});
            user.Tap(KeyCode::Delete);
        };
        remove(804);
        REQUIRE_FALSE(guard().CloseRequested());
        guard().Answer(CloseAnswer::Save);
        user.Settle();
        user.Until([&] { return !user.Map().Saving(); });
        user.Settle();
        CHECK_FALSE(closes());
        CHECK_FALSE(guard().Asking());
        CHECK(Says("下書きとして保存しました"));
        CHECK_FALSE(guard().Unsaved());

        // Of changes made since, nothing; but what was saved is a draft, and that is said.
        BuildGame(root, R"([{"path": "scenes/town.json", "object": 801, "member": "table", "detail": "why"}])");
        WriteFile(WaitOf(root), "");
        remove(803);
        user.Map().Save();
        user.Settle();
        remove(801);
        REQUIRE(user.Map().Saving());
        fs::remove(WaitOf(root));
        user.Until([&] { return !user.Map().Saving(); });
        user.Settle();
        CHECK(user.Map().Document().WhereKept() == level::KeptIn::Nowhere);
        CHECK(Says("下書きとして保存しました"));

        // The game takes it while one is still asked, or after.
        BuildGame(root);
        WriteFile(WaitOf(root), "");
        user.Map().Save();
        user.Settle();
        REQUIRE_FALSE(guard().CloseRequested());
        if (answers) guard().Answer(CloseAnswer::Save);
        user.Settle();
        REQUIRE(user.Map().Saving());
        CHECK_FALSE(closes());
        fs::remove(WaitOf(root));
        user.Until(closes);
        CHECK(user.Map().Document().WhereKept() == level::KeptIn::File);
    }
}

TEST_CASE("after a crash one is asked about the backup; a window that is closed leaves none") {
    const auto root = MakeTown("window-backup");
    WriteFile(ContentFolder(root) / "maps/bare.json", R"({"id": "bare", "map": "sample.map.town", "scene": "scenes/bare.json"})");
    WriteFile(ContentFolder(root) / "scenes/bare.json", "{\"version\": 1, \"objects\": []}\n");
    const Workspace workspace(Utf8(root / "user"), "object_fps_pvp", Need(OpenProject(ProjectFolder(root))).folder, Utf8(ContentFolder(root)));
    std::string left = kScene;
    left.replace(left.find("\"slots\": 6"), 10, "\"slots\": 7");
    const auto isThere = [&] { return !workspace.AllOf(KeptKind::Backup, kPath).empty(); };
    const auto leave = [&] { REQUIRE(workspace.Keep(KeptKind::Backup, Workspace::OneMoreOf(kPath), {left, VersionOf(kScene)}).has_value()); };
    const std::string question = "保存していない変更のバックアップがあります";
    const std::string aside = "使わなかったほうは";
    leave();
    WriteFile(workspace.WorkFolder() + "/1-0-candidate.json", "old");
    WriteFile(workspace.WorkFolder() + "/2-0-candidate.json", "of another editor");
    fs::last_write_time(workspace.WorkFolder() + "/1-0-candidate.json", fs::file_time_type::clock::now() - std::chrono::hours(2));
    {
        User user(root, ProjectFolder(root));
        user.Settle();
        CHECK_FALSE(fs::exists(workspace.WorkFolder() + "/1-0-candidate.json"));
        CHECK(fs::exists(workspace.WorkFolder() + "/2-0-candidate.json"));
        CHECK(Says(question));
        user.Map().Choose({804});
        user.Tap(KeyCode::Delete);
        user.Activate({"notice", "###save.take_up"});
        CHECK_FALSE(Says(question));
        CHECK(Says(aside)); // what was changed before the answer
        CHECK(user.Map().Document().Objects().Find(804) != nullptr);
        CHECK(Data(user, 803).find("\"slots\":7") != std::string::npos);
        CHECK(Says("未保存"));
        // Gone without a word: as a crash.
    }
    CHECK(isThere());
    {
        User user(root, ProjectFolder(root));
        user.Settle();
        user.Window().Closed(); // not answered: asked again
        CHECK(isThere());
        user.Activate({"notice", "###save.take_up"});
        CHECK_FALSE(Says(aside)); // nothing was
        user.Window().OpenMap("bare");
        user.Settle();
        CHECK_FALSE(isThere());
    }
    leave();
    WriteFile(workspace.PathOf(KeptKind::Backup, kPath + ".0.json"), "<<<<<<<");
    User user(root, ProjectFolder(root));
    user.Window().OpenMap("town");
    user.Settle();
    CHECK(Says("読み込めないバックアップがあります"));
    fs::remove(workspace.PathOf(KeptKind::Backup, kPath + ".0.json"));
    user.Activate({"notice", "###save.leave_left"});
    CHECK(Says(aside));
    CHECK_FALSE(isThere());
    CHECK_FALSE(user.Map().Document().CanUndo());
    // Every two minutes, and it is said when it cannot be written.
    const auto minutesLater = [&](const int minutes) {
        alsoDraw = [&user, minutes] { user.Map().Update(level::Session::Clock::now() + std::chrono::minutes(minutes)); };
        user.Settle();
    };
    user.Map().Choose({804});
    user.Tap(KeyCode::Delete);
    minutesLater(3);
    CHECK(isThere());
    const fs::path folder = fs::path(workspace.PathOf(KeptKind::Backup, kPath)).parent_path();
    fs::remove_all(folder);
    WriteFile(folder, "no folder");
    user.Map().Choose({801});
    user.Tap(KeyCode::Delete);
    CHECK_FALSE(Says("バックアップを保存できませんでした"));
    minutesLater(6);
    CHECK(Says("バックアップを保存できませんでした"));
}

TEST_CASE("what the game says about a version that was given up is not said about the other") {
    const auto root = MakeTown("window-late-answer");
    BuildGame(root, R"([{"path": "scenes/town.json", "object": 803, "member": "table", "detail": "why"}])");
    const Workspace workspace(Utf8(root / "user"), "object_fps_pvp", Need(OpenProject(ProjectFolder(root))).folder, Utf8(ContentFolder(root)));
    std::string left = kScene;
    left.replace(left.find("\"slots\": 6"), 10, "\"slots\": 7");
    REQUIRE(workspace.Keep(KeptKind::Backup, Workspace::OneMoreOf(kPath), {left, VersionOf(kScene)}).has_value());
    WriteFile(WaitOf(root), "");
    User user(root, ProjectFolder(root));
    user.Settle();
    // It is asked about what is open, and has not answered.
    user.Until([&] { return !AskedAbout(workspace.Folder()).empty(); });
    user.Activate({"notice", "###save.take_up"});
    fs::remove(WaitOf(root));
    // The first answer that is heard is about what was taken up.
    user.Until([&] { return !user.Map().Wrong().empty(); });
    CHECK(ReadFile(AskedAbout(workspace.Folder()).back()).find("\"slots\": 7") != std::string::npos);
}

TEST_CASE("the sides are put away and brought back; the hints take more lines in a narrow window") {
    const auto root = MakeTown("window-sides");
    User user(root, ProjectFolder(root));
    user.Settle();
    user.Map().Choose({801});
    user.Settle();
    CHECK(Says("配置する物"));
    CHECK(Says("open")); // a member around the data
    CHECK(Says("回転"));
    CHECK(Says("Delete"));
    const float width = PartOf({"view"}).Size.x;
    for (const char* const side : {"##list", "##properties"}) {
        user.MoveOver({"view", side});
        const ImGuiID button = context->HoveredId;
        while (context->HoveredId == button) user.MoveBy(1);
        user.MoveBy(-1);
        CHECK(user.WidthOf(button) >= SquareSide());
        user.MoveBy(2);
        user.Click();
    }
    user.Settle();
    CHECK_FALSE(Says("配置する物"));
    CHECK_FALSE(Says("ドロップ表"));
    CHECK(PartOf({"view"}).Size.x > width + 400);
    user.Activate({"view", "##properties"});
    user.Settle();
    CHECK(Says("ドロップ表"));
    CHECK_FALSE(Says("配置する物"));
    const float low = PartOf({"view"}).Rect().Max.y;
    user.World().ResourceMut<C::CameraTargetSizes>()->Set(C::kMainTarget, C::TargetSize{{700, 900}, 1.0F});
    user.Settle();
    CHECK(Says("選択に追加・解除"));
    CHECK(Says("回転"));
    CHECK(PartOf({"view"}).Rect().Max.y < low - 10);
}

TEST_CASE("there is nothing to save in what is saved; why something cannot be saved is said in the middle") {
    const auto root = MakeTown("window-save-failed");
    User user(root, ProjectFolder(root));
    user.Settle();
    user.MoveOver({"bar", "###window.save"});
    user.Click();
    user.Settle();
    CHECK(FindPart("notice") == nullptr);
    fs::create_directories(fs::path(user.Map().Document().DraftPath()) / "in the way");
    user.Map().Choose({804});
    user.Tap(KeyCode::Delete);
    user.Command(KeyCode::S);
    user.Settle();
    CHECK(Says("できませんでした"));
    CHECK(Says("scenes/town.json"));
    CHECK(std::abs(PartOf({"notice"}).Rect().GetCenter().x - user.Map().MiddleOfView().x) <= 1);
}

TEST_CASE("a save that finds another's draft asks whose to keep") {
    for (const bool mine : {true, false}) {
        const auto root = MakeTown(mine ? "window-mine" : "window-theirs");
        BuildGame(root);
        User user(root, ProjectFolder(root));
        user.Settle();
        user.Map().Choose({804});
        user.Tap(KeyCode::Delete);
        std::string theirs = kScene;
        theirs.replace(theirs.find("\"slots\": 6"), 10, "\"slots\": 7");
        const Workspace workspace(Utf8(root / "user"), "object_fps_pvp", user.Window().Game()->folder, Utf8(ContentFolder(root)));
        REQUIRE(workspace.Keep(KeptKind::Draft, kPath, {theirs, VersionOf(kScene)}).has_value());
        user.Command(KeyCode::S);
        CHECK(Says("別の下書きが保存されています"));
        CHECK(user.Map().Document().WhereKept() == level::KeptIn::Nowhere);
        // It is asked until it is answered, whatever else is done and said.
        user.Map().Choose({801});
        user.Tap(KeyCode::Delete);
        user.Command(KeyCode::Z);
        CHECK(Says("別の下書きが保存されています"));
        user.Activate({"notice", mine ? "###save.keep_mine" : "###save.take_theirs"});
        user.Until([&] { return !user.Map().Saving(); });
        user.Settle();
        CHECK(Says("使わなかったほうは"));
        CHECK_FALSE(Says("別の下書きが保存されています"));
        CHECK((user.Map().Document().Objects().Find(804) == nullptr) == mine);
        CHECK(user.Map().Document().WhereKept() == (mine ? level::KeptIn::File : level::KeptIn::Draft));
        user.Command(KeyCode::Z);
        CHECK(Says("使わなかったほうは") == !mine); // until the next change; theirs has no step back
        CHECK((ReadFile(user.Map().Document().AsidePath()).find("\\\"slots\\\": 7") != std::string::npos) == mine);
    }
}

// The scene with other slots in 803.
std::string WithSlots(const std::string& slots) {
    std::string scene = kScene;
    scene.replace(scene.find("\"slots\": 6"), 10, "\"slots\": " + slots);
    return scene;
}

// Longer than the files are not looked at.
void LookAgain(User& user) {
    const auto end = std::chrono::steady_clock::now() + Watch::kEvery + std::chrono::milliseconds(100);
    user.Until([&] { return std::chrono::steady_clock::now() > end; });
    user.Settle();
}

TEST_CASE("a file that others change is shown as it is now when nothing here would be lost") {
    const auto root = MakeTown("window-outside");
    const auto file = ContentFolder(root) / kPath;
    BuildGame(root);
    User user(root, ProjectFolder(root));
    user.Settle();
    user.Map().Choose({803});
    user.Enter({"properties", "803", "slots", "##value"}, "7");
    user.Tap(KeyCode::Enter);
    user.Command(KeyCode::S);
    user.Until([&] { return !user.Map().Saving(); });
    LookAgain(user);
    CHECK(user.Map().Document().CanUndo()); // its own save is not another's
    CHECK_FALSE(Says("外で変更された"));

    WriteFile(file, "<<<<<<<");
    user.Until([&] { return Says("外で変更されましたが、読み込めません"); });
    CHECK(Says("not JSON")); // and why
    CHECK(Data(user, 803).find("\"slots\":7") != std::string::npos);
    fs::remove(file);
    user.Until([&] { return Says("ファイルがなくなりました"); });
    CHECK_FALSE(Says("読み込めません"));
    CHECK(user.Map().Document().CanUndo());
    WriteFile(file, WithSlots("8"));
    user.Until([&] { return Data(user, 803).find("\"slots\":8") != std::string::npos; });
    user.Settle();
    CHECK(Says("新しい内容を読み込みました"));
    CHECK_FALSE(Says("ファイルがなくなりました"));
    CHECK_FALSE(Says("違う所"));
    CHECK_FALSE(user.Map().Document().CanUndo());
    CHECK(user.Map().Chosen() == Ids{803});
    CHECK(Says("保存済み"));

    // As the command line leaves one.
    const Workspace workspace(Utf8(root / "user"), "object_fps_pvp", user.Window().Game()->folder, Utf8(ContentFolder(root)));
    REQUIRE(workspace.Keep(KeptKind::Draft, kPath, {WithSlots("99"), VersionOf(WithSlots("8"))}).has_value());
    user.Until([&] { return Says("下書きを開いています"); });
    CHECK(Data(user, 803).find("\"slots\":99") != std::string::npos);
}

TEST_CASE("when both changed, what differs is said and one is chosen; not under the hand") {
    const auto root = MakeTown("window-both");
    const auto file = ContentFolder(root) / kPath;
    User user(root, ProjectFolder(root));
    user.Settle();
    user.Map().Choose({804});
    user.Tap(KeyCode::Delete);
    user.Map().Choose({803});
    user.Settle();
    user.Enter({"properties", "803", "slots", "##value"}, "9"); // and goes on typing
    WriteFile(file, WithSlots("7"));
    LookAgain(user);
    CHECK_FALSE(Says("このファイルは、エディターの外で変更されています"));
    user.Tap(KeyCode::Enter);
    user.Until([&] { return Says("このファイルは、エディターの外で変更されています"); });
    CHECK(Says("宝箱 803：値が違う"));
    CHECK(Says("撤離地点 804：外の変更だけにある"));
    CHECK_FALSE(Says("801："));
    CHECK_FALSE(Says("ほか "));
    // Nothing differs from a file that is gone.
    fs::remove(file);
    user.Until([&] { return Says("ファイルがなくなりました"); });
    CHECK_FALSE(Says("違う所"));
    CHECK_FALSE(Says("物は同じです"));
    // It is asked no more once the file is as it was.
    WriteFile(file, kScene);
    user.Until([&] { return !Says("このファイルは、エディターの外で変更されています"); });

    std::string many = "{\"version\": 1, \"objects\": [";
    for (int id = 810; id < 817; ++id) many += (id > 810 ? ",\n" : "\n") + std::string(R"({"id": )") + std::to_string(id) + R"(, "set": "portals", "data": {}})";
    WriteFile(file, many + "]}");
    user.Until([&] { return Says("このファイルは、エディターの外で変更されています"); });
    CHECK(Says("宝箱 801：自分の変更だけにある"));
    CHECK(Says("ほか 2 個"));
    user.Activate({"notice", "###save.take_theirs"});
    user.Settle();
    CHECK(user.Map().Document().Objects().objects.size() == 7);
    CHECK_FALSE(Says("違う所"));

    // The same things in a file that says something else.
    user.Map().Choose({810});
    user.Tap(KeyCode::Delete);
    std::string other = many;
    other.erase(other.find("{\"id\": 810"), other.find("{\"id\": 811") - other.find("{\"id\": 810"));
    WriteFile(file, other + "], \"note\": 1}");
    user.Until([&] { return Says("物は同じです"); });
}

TEST_CASE("the game's lists and maps that others change are read again, and the changes here stay") {
    const auto root = MakeTown("window-sources");
    const auto content = ContentFolder(root);
    User user(root, ProjectFolder(root));
    user.Settle();
    user.Map().Choose({803});
    user.Tap(KeyCode::Delete);
    WriteFile(content / "loot/new.json", R"({"id": "newest"})");
    WriteFile(content / "loot/loot.json", R"({"tables": ["crate.json", "new.json"]})");
    const auto knows = [&](const std::string& id) {
        const auto& tables = user.Map().Document().Game().lists.at("loot_tables");
        return std::ranges::find(tables, id) != tables.end();
    };
    user.Until([&] { return knows("newest"); });
    CHECK_FALSE(knows("rare"));
    CHECK(user.Map().Document().CanUndo());
    CHECK(user.Map().Document().Objects().Find(803) == nullptr);
    user.Command(KeyCode::Z);
    user.Map().Choose({803});
    user.Settle();
    CHECK(Says("「rare」が見つかりません")); // checked by what the lists are now
    user.Command(KeyCode::Y);

    // How large the map is the one that is open takes as it is.
    std::string town = ReadFile(content / "maps/town.json");
    WriteFile(content / "maps/town.json", town.replace(town.find("\"width\": 16"), 11, "\"width\": 20"));
    user.Until([&] { return user.Map().Document().Map().width == 20; });
    CHECK_FALSE(Says("マップを読み直します"));
    CHECK(user.Map().Document().CanUndo());
    // The map itself: once nothing would be lost.
    WriteFile(content / "maps/town.json", town.replace(town.find("\"width\""), 0, "\"floor\": 0.5, "));
    user.Until([&] { return Says("保存すると、マップを読み直します"); });
    CHECK_FALSE(user.Map().Document().Map().floor.has_value());
    user.Command(KeyCode::S);
    user.Until([&] { return user.Window().Map() != nullptr && user.Map().Document().Map().floor == 0.5; });
    user.Settle();
    CHECK_FALSE(Says("マップを読み直します"));
    CHECK(user.Map().Document().Objects().Find(803) == nullptr);

    // Half written: what was read before stays.
    WriteFile(content / "maps/arenas.json", "{");
    user.Until([&] { return Says("問題 "); });
    user.Activate({"bar", "###problems"});
    CHECK(Says("このゲームは開けません"));
    CHECK(Says("arenas.json")); // and why
    WriteFile(content / "maps/arenas.json", R"({"version": 1, "arenas": ["town.json", "bare.json"]})");
    user.Until([&] { return !Says("このゲームは開けません"); });
}

TEST_CASE("a build of another description is said until it is built again") {
    const auto root = MakeTown("window-stale");
    BuildGame(root);
    const Workspace workspace(Utf8(root / "user"), "object_fps_pvp", Need(OpenProject(ProjectFolder(root))).folder, Utf8(ContentFolder(root)));
    const fs::path given = fs::path(workspace.Folder()) / "given_description.json";
    const auto bake = root / "build/target/_build/core/content/object_fps_pvp/bake.json";
    const std::string current = ReadFile(given);
    auto built = [&, age = 0]() mutable { fs::last_write_time(bake, fs::file_time_type::clock::now() + std::chrono::hours(++age)); };
    WriteFile(given, current + "\n");
    User user(root, ProjectFolder(root));
    user.Settle();
    user.Activate({"bar", "###problems"});
    user.Until([&] { return Says("ゲームのビルドと説明ファイルが合っていません"); });
    CHECK(Says("問題 "));
    fs::remove(given);
    built();
    user.Until([&] { return Says("比べられませんでした"); });
    CHECK_FALSE(Says("合っていません"));
    WriteFile(given, current);
    built();
    user.Until([&] { return !Says("比べられませんでした"); });
    CHECK_FALSE(Says("合っていません"));
    fs::remove(DescriptionPath(ProjectFolder(root)));
    built();
    user.Until([&] { return Says("比べられませんでした"); });
}

TEST_CASE("the build that is asked is chosen in the game's menu; one that is gone is not replaced by itself") {
    const auto root = MakeTown("window-build");
    BuildGame(root);
    const fs::path elsewhere = root / "elsewhere";
    const fs::path bake = "content/object_fps_pvp/bake.json";
    WriteFile(elsewhere / bake, ReadFile(root / "build/target/_build/core" / bake));
    User user(root, ProjectFolder(root));
    user.Settle();
    std::uint64_t tag = 0;
    const auto answer = [&](const fs::path& folder) {
        W::FileDialogResult result;
        result.tag = ++tag;
        result.outcome = W::FileDialogOutcome::Chosen;
        result.path = Utf8(folder);
        user.Window().Answer(result);
        user.Settle();
    };
    const auto choose = [&](const fs::path& folder) {
        user.Activate({"bar", "##game"});
        user.Activate({"##Combo_00", "###choose"});
        answer(folder);
    };
    const auto chosen = [&] {
        const auto view = ReadLastView(Workspace(Utf8(root / "user"), "object_fps_pvp", user.Window().Game()->folder, Utf8(ContentFolder(root))));
        return view ? view->build : std::nullopt;
    };
    user.Activate({"bar", "##game"});
    CHECK(Says("最新のビルド（自動）"));
    CHECK(Says("使用中："));
    CHECK(Says("_build/core"));
    user.Tap(KeyCode::Escape);
    choose(root / "user");
    CHECK(Says("このフォルダーには、このゲームのビルドがありません"));
    CHECK_FALSE(chosen().has_value());
    // Beside the buttons at the right, or below them.
    user.Window().Speak(Language::English);
    float high = 0;
    for (const std::int32_t width : {1600, 900, 1600}) {
        CAPTURE(width);
        user.World().ResourceMut<C::CameraTargetSizes>()->Set(C::kMainTarget, C::TargetSize{{width, 900}, 1.0F});
        user.Settle();
        CHECK(PartOf({"bar"}).ScrollMax.x == 0);
        CHECK(PartOf({"bar"}).ScrollMax.y == 0);
        if (high == 0) high = PartOf({"bar"}).Size.y;
        CHECK((PartOf({"bar"}).Size.y > high) == (width == 900));
    }
    for (std::int32_t width = 900; width < 1600; width += 10) {
        CAPTURE(width);
        user.World().ResourceMut<C::CameraTargetSizes>()->Set(C::kMainTarget, C::TargetSize{{width, 900}, 1.0F});
        user.Settle();
        CHECK(PartOf({"bar"}).ScrollMax.x == 0);
    }
    user.Window().Speak(Language::Japanese);
    choose(elsewhere);
    CHECK_FALSE(Says("このフォルダーには"));
    CHECK(chosen() == OneSpelling(Utf8(elsewhere)));
    CHECK(user.Window().Game() != nullptr);
    CHECK_FALSE(Says("選択したビルドが使えません"));

    fs::remove(elsewhere / bake);
    user.Until([&] { return Says("選択したビルドが使えません"); });
    user.Settle();
    CHECK(PartOf({"build"}).Size.x == PartOf({"bar"}).Size.x);
    CHECK(chosen().has_value());
    user.Map().Choose({804});
    user.Tap(KeyCode::Delete);
    user.Command(KeyCode::S);
    user.Until([&] { return !user.Map().Saving(); });
    user.Settle();
    CHECK(user.Map().Document().WhereKept() == level::KeptIn::Draft); // the other build was not asked
    // Another can be chosen there, or it comes back, or the newest is taken.
    user.Activate({"build", "###choose"});
    answer(root / "build/target/_build/core");
    CHECK_FALSE(Says("選択したビルドが使えません"));
    choose(elsewhere / "gone");
    fs::remove(root / "build/target/_build/core" / bake);
    user.Until([&] { return Says("選択したビルドが使えません"); });
    WriteFile(elsewhere / bake, "{}");
    BuildGame(root);
    user.Until([&] { return !Says("選択したビルドが使えません"); });
    fs::remove(root / "build/target/_build/core" / bake);
    user.Until([&] { return Says("選択したビルドが使えません"); });
    user.Activate({"build", "###newest"});
    user.Settle();
    CHECK_FALSE(Says("選択したビルドが使えません"));
    CHECK_FALSE(chosen().has_value());
    user.Activate({"bar", "##game"});
    CHECK(Says("ビルドが見つかりません"));
}

TEST_CASE("what is written between reading the map and watching it is not missed") {
    const auto root = MakeTown("window-gap");
    const auto file = ContentFolder(root) / kPath;
    User user(root, ProjectFolder(root));
    user.Until([&] { return user.Window().Map() != nullptr; });
    // The watch has seen the file as it is after this: of the same size and time.
    const auto time = fs::last_write_time(file);
    WriteFile(file, WithSlots("7"));
    fs::last_write_time(file, time);
    user.Settle();
    CHECK(Data(user, 803).find("\"slots\":7") != std::string::npos);
}

TEST_CASE("a map that cannot be read for now stays open, and is read again once it can") {
    const auto root = MakeTown("window-half");
    const auto content = ContentFolder(root);
    const std::string town = ReadFile(content / "maps/town.json");
    std::string higher = town;
    higher.insert(higher.find("\"width\""), "\"floor\": 0.5, ");
    User user(root, ProjectFolder(root));
    user.Settle();
    const auto stays = [] { return Says("前の内容を表示しています"); };
    const auto floor = [&] { return user.Map().Document().Map().floor; };
    WriteFile(content / "maps/town.json", town.substr(0, town.size() / 2));
    user.Until(stays);
    user.Settle();
    CHECK(user.Map().Document().Objects().Find(803) != nullptr);
    WriteFile(content / "maps/town.json", higher);
    user.Until([&] { return floor() == 0.5; });
    user.Settle();
    CHECK_FALSE(stays());

    // Nor is the only one there is thrown away when its file is gone.
    fs::remove(content / kPath);
    user.Until([&] { return Says("ファイルがなくなりました"); });
    WriteFile(content / "maps/town.json", town);
    user.Until([&] { return Says("外で変更されましたが、読み込めません"); });
    CHECK(user.Map().Document().Objects().Find(803) != nullptr);
    WriteFile(content / kPath, kScene);
    user.Until([&] { return !floor(); });
    user.Settle();
    CHECK_FALSE(stays());
}

TEST_CASE("a game whose content is elsewhere by now: what is here is saved where it is from") {
    const auto root = MakeTown("window-content");
    const auto next = root / "assets/next";
    fs::copy(ContentFolder(root), next, fs::copy_options::recursive);
    BuildGame(root);
    User user(root, ProjectFolder(root));
    user.Settle();
    user.Map().Choose({804});
    user.Tap(KeyCode::Delete);
    const fs::path description = DescriptionPath(ProjectFolder(root));
    std::string text = ReadFile(description);
    text.replace(text.find("assets/object_fps_pvp"), 21, "assets/next");
    WriteFile(description, text);
    user.Until([&] { return Says("保存すると、マップを読み直します"); });
    user.Command(KeyCode::S);
    user.Until([&] { return user.Window().Map() != nullptr && user.Map().Document().Game().content == Utf8(next); });
    CHECK(user.Map().Document().Objects().Find(804) != nullptr);
    CHECK(ReadFile(ContentFolder(root) / kPath).find("\"id\": 804") == std::string::npos);
    CHECK(ReadFile(next / kPath) == kScene);
}

TEST_CASE("a build made while the editor is open is asked") {
    const auto root = MakeTown("window-first-build");
    User user(root, ProjectFolder(root));
    user.Settle();
    user.Activate({"bar", "###problems"});
    user.Until([&] { return Says("まだビルドされていない"); });
    BuildGame(root, R"([{"path": "scenes/town.json", "object": 803, "member": "table", "detail": "why"}])");
    user.Until([&] { return !user.Map().Wrong().empty(); });
    user.Settle();
    CHECK_FALSE(Says("まだビルドされていない"));
}

// The questions the game was opened with, by when.
std::vector<std::string> Played(const fs::path& root) {
    std::vector<std::string> questions;
    std::error_code none;
    for (const auto& one : fs::directory_iterator(GivenOf(root) / "played", none)) questions.push_back(one.path().filename().string());
    std::ranges::sort(questions);
    for (std::string& one : questions) one = ReadFile(GivenOf(root) / "played" / one);
    return questions;
}
std::vector<double> PlaceIn(const std::string& question) {
    const auto document = Need(GYO::Engine::Json::Parse(question));
    std::vector<double> at;
    for (const auto number : *document.Root().AsObject()->Find("at")->AsArray()) at.push_back(Need(number.AsDouble()));
    REQUIRE(at.size() == 3);
    return at;
}
const Widget kPlay{"bar", "###play"};
const std::string kStarting = "ゲームを準備中";

// The ground at a place, from over it.
void LookAt(User& user, const float x, const float z, const float yaw = 0) {
    LastView above;
    above.map = "town";
    above.pitch = 1.0;
    above.yaw = yaw;
    above.eye = {x - std::sin(yaw) * 10 / std::tan(1.0F), 11, z - std::cos(yaw) * 10 / std::tan(1.0F)};
    user.Map().LookFrom(above);
    user.Settle();
}

TEST_CASE("the game is played from the middle of the view, the way one looks, with what was changed") {
    const auto root = MakeTown("window-play");
    BuildGame(root);
    WriteFile(GivenOf(root) / "given_play_wait", "");
    User user(root, ProjectFolder(root));
    user.Settle();
    user.Map().Choose({804});
    user.Tap(KeyCode::Delete);
    LookAt(user, 12, 12, 0.5F);
    user.Activate(kPlay);
    user.Until([&] { return Played(root).size() == 1; });
    CHECK(ReadFile(ContentFolder(root) / kPath).find("\"id\": 804,") == std::string::npos); // saved before
    CHECK(ReadFile(GivenOf(root) / "updated") == ".");
    const auto question = Need(GYO::Engine::Json::Parse(Played(root).front()));
    const auto asked = *question.Root().AsObject();
    CHECK(*asked.Find("map")->AsString() == "town");
    CHECK(Need(asked.Find("yaw")->AsDouble()) == doctest::Approx(0.5));
    const std::vector<double> at = PlaceIn(Played(root).front());
    CHECK(at[0] == doctest::Approx(12).epsilon(0.02));
    CHECK(at[1] == doctest::Approx(1));
    CHECK(at[2] == doctest::Approx(12).epsilon(0.02));
    user.Until([] { return !Says(kStarting); });
    CHECK_FALSE(Says("そこには立てない"));
    // Another beside it, with the key.
    WriteFile(GivenOf(root) / "given_update_wait", "");
    user.Command(KeyCode::P);
    CHECK(Says(kStarting));
    user.Command(KeyCode::P); // one at a time is started
    fs::remove(GivenOf(root) / "given_update_wait");
    user.Until([&] { return Played(root).size() == 2 && !Says(kStarting); });
    user.Settle();
    CHECK(Played(root).size() == 2);
    const auto plays = user.Window().TakePlays();
    CHECK(plays.size() == 2);
    fs::remove(GivenOf(root) / "given_play_wait");
}

TEST_CASE("the game is played near the end of its time limit with the button beside it, saved before as ever") {
    const auto root = MakeTown("window-play-near-end");
    BuildGame(root);
    User user(root, ProjectFolder(root));
    user.Settle();
    LookAt(user, 12, 12);
    const auto timeLeft = [&](const Widget& button) -> std::optional<double> {
        const std::size_t before = Played(root).size();
        user.Activate(button);
        user.Until([&] { return Played(root).size() > before && !Says(kStarting); });
        const auto question = Need(GYO::Engine::Json::Parse(Played(root).back()));
        const auto left = question.Root().AsObject()->Find("time_left");
        return left ? std::optional(Need(left->AsDouble())) : std::nullopt;
    };
    CHECK_FALSE(timeLeft(kPlay).has_value());
    user.Map().Choose({804});
    user.Tap(KeyCode::Delete);
    CHECK(timeLeft({"bar", "###play_near_end"}) == 20.0);
    CHECK(ReadFile(ContentFolder(root) / kPath).find("\"id\": 804,") == std::string::npos);
    CHECK_FALSE(timeLeft(kPlay).has_value()); // it is of the one game
}

TEST_CASE("what is said of playing is of the game that is open") {
    const auto root = MakeTown("window-play-other");
    BuildGame(root);
    WriteFile(GivenOf(root) / "given_play_wait", "");
    WriteFile(GivenOf(root) / "given_play_status", "7");
    User user(root, ProjectFolder(root));
    user.Settle();
    user.Command(KeyCode::P);
    user.Until([&] { return Played(root).size() == 1 && !Says(kStarting); });
    const auto other = MakeTown("window-play-other-one");
    user.Window().OpenGame(ProjectFolder(other));
    user.Settle();
    fs::remove(GivenOf(root) / "given_play_wait");
    user.Until([&] { return !fs::exists(GivenOf(root) / "work") || fs::is_empty(GivenOf(root) / "work"); }); // it is over
    user.Settle();
    CHECK_FALSE(Says("テストプレイが異常終了しました"));
}

TEST_CASE("the window that goes leaves the games that are played to who waits for them") {
    const auto root = MakeTown("window-play-goes");
    BuildGame(root);
    const fs::path open = GivenOf(root) / "given_play_wait";
    WriteFile(open, "");
    std::vector<std::unique_ptr<editor::Play>> plays;
    {
        User user(root, ProjectFolder(root));
        user.Settle();
        user.Command(KeyCode::P);
        user.Until([&] { return Played(root).size() == 1 && !Says(kStarting); });
        WriteFile(GivenOf(root) / "given_update_wait", ""); // a second one is on its way
        user.Command(KeyCode::P);
        user.Until([&] { return ReadFile(GivenOf(root) / "updated") == ".."; });
        plays = user.Window().TakePlays();
    }
    REQUIRE(plays.size() == 2);
    static_cast<void>(plays.front()->Hear(editor::Play::Clock::now()));
    CHECK_FALSE(plays.front()->IsOver());
    // The second does not come any more, while the first is there.
    fs::remove(GivenOf(root) / "given_update_wait");
    const auto end = editor::Play::Clock::now() + std::chrono::seconds(20);
    while (!plays.back()->IsOver()) {
        REQUIRE(editor::Play::Clock::now() < end);
        static_cast<void>(plays.back()->Hear(editor::Play::Clock::now()));
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    CHECK(Played(root).size() == 1);
    fs::remove(open);
    plays.clear();
    CHECK(fs::is_empty(GivenOf(root) / "work")); // it was waited for: its files are gone
}

TEST_CASE("under a roof that is cut away one plays below it, not on it") {
    const auto root = MakeTown("window-play-roof");
    BuildGame(root);
    User user(root, ProjectFolder(root));
    user.Settle();
    const auto height = [&] {
        LookAt(user, 6.5F, 12);
        const std::size_t before = Played(root).size();
        user.Command(KeyCode::P);
        user.Until([&] { return Played(root).size() > before && !Says(kStarting); });
        return PlaceIn(Played(root).back())[1];
    };
    CHECK(height() == doctest::Approx(4)); // the wall's top
    user.MoveOver({"roof", "##roof"});
    user.Press(MouseButton::Left);
    user.MoveBy(0, 100); // into the wall, not to the ground
    user.Release(MouseButton::Left);
    user.Settle();
    CHECK(height() == doctest::Approx(1));
}

TEST_CASE("what is changed while it is saved is not asked about: the game is of what was there") {
    const auto root = MakeTown("window-play-changed");
    BuildGame(root);
    User user(root, ProjectFolder(root));
    user.Settle();
    LookAt(user, 12, 12);
    user.Map().Choose({804});
    user.Tap(KeyCode::Delete);
    WriteFile(WaitOf(root), "");
    user.Command(KeyCode::P);
    REQUIRE(user.Map().Saving());
    user.Map().Choose({803});
    user.Tap(KeyCode::Delete);
    fs::remove(WaitOf(root));
    user.Until([&] { return Played(root).size() == 1 && !Says(kStarting); });
    CHECK_FALSE(Says("まだゲームに反映されていないファイルがあります"));
    CHECK(Says("未保存"));
    CHECK(ReadFile(ContentFolder(root) / kPath).find("\"id\": 804,") == std::string::npos);
    CHECK(ReadFile(ContentFolder(root) / kPath).find("\"id\": 803,") != std::string::npos);
}

TEST_CASE("where nobody can stand nothing is played; a game that began elsewhere says so") {
    const auto root = MakeTown("window-play-place");
    BuildGame(root);
    User user(root, ProjectFolder(root));
    user.Settle();
    LookAt(user, 40, 12);
    user.Command(KeyCode::P);
    user.Settle();
    CHECK(Says("ここには立てません"));
    CHECK_FALSE(Says(kStarting));
    WriteFile(GivenOf(root) / "given_play_answer.json", ReadFile(kContract / "play_answer_moved.json"));
    LookAt(user, 12, 12);
    user.Command(KeyCode::P);
    user.Settle();
    CHECK_FALSE(Says("ここには立てません"));
    user.Until([] { return Says("出現位置から始めました"); });
    CHECK(Played(root).size() == 1);
    user.Activate({"play", "###close"});
    user.Settle();
    CHECK_FALSE(Says("出現位置から始めました"));
}

TEST_CASE("what the game does not take is asked about before it is played without") {
    const auto root = MakeTown("window-play-drafts");
    BuildGame(root, R"([{"path": "scenes/town.json", "object": 803, "member": "table", "detail": "why"}])");
    User user(root, ProjectFolder(root));
    user.Settle();
    user.Map().Choose({804});
    user.Tap(KeyCode::Delete);
    LookAt(user, 12, 12);
    const std::string asked = "まだゲームに反映されていないファイルがあります：scenes/town.json";
    user.Command(KeyCode::P);
    user.Until([&] { return Says(asked); });
    CHECK(Played(root).empty());
    user.Activate({"play", "###fix"});
    user.Settle();
    CHECK_FALSE(Says(asked));
    CHECK(Says("ゲームがこの物を読み込めません")); // the problems are shown
    CHECK(Played(root).empty());
    user.Command(KeyCode::P);
    user.Until([&] { return Says(asked); });
    user.Activate({"play", "###without"});
    user.Until([&] { return Played(root).size() == 1; });
    CHECK_FALSE(Says(asked));
    CHECK(ReadFile(ContentFolder(root) / kPath).find("\"id\": 804,") != std::string::npos); // as it was
}

TEST_CASE("a game that does not come, and one with the content of before, are among the problems") {
    const auto root = MakeTown("window-play-fails");
    BuildGame(root);
    const fs::path given = GivenOf(root);
    User user(root, ProjectFolder(root));
    user.Settle();
    const auto play = [&] {
        user.Command(KeyCode::P);
        user.Until([] { return !Says(kStarting); });
        user.Settle();
    };
    WriteFile(given / "given_update_status", "3");
    play();
    CHECK(Says("前の内容で始めます"));
    CHECK(Says("exit status 3"));
    CHECK_FALSE(Says("問題なし"));
    CHECK(Says("said by the probe"));
    CHECK(Played(root).size() == 1);
    fs::remove(given / "given_update_status");
    fs::remove(given / "given_play_answer.json");
    WriteFile(given / "given_play_status", "1");
    play();
    CHECK_FALSE(Says("前の内容で始めます")); // of the one before
    CHECK(Says("テストプレイを始められませんでした"));
    CHECK(Says("exit status 1"));
    // It is closed before it began: nothing is wrong.
    WriteFile(given / "given_play_status", "0");
    play();
    CHECK_FALSE(Says("テストプレイを始められませんでした"));
    WriteFile(given / "given_play_answer.json", ReadFile(kContract / "play_answer.json"));
    WriteFile(given / "given_play_status", "7");
    play();
    user.Until([] { return Says("テストプレイが異常終了しました"); });
    fs::remove(root / "build/target/_build/core/content/object_fps_pvp/bake.json");
    play();
    CHECK(Says("テストプレイを始められません。ゲームがまだビルドされていません"));
}

TEST_CASE("which of the two is not asked any more once there is nothing of mine") {
    const auto root = MakeTown("window-given-back");
    User user(root, ProjectFolder(root));
    user.Settle();
    user.Map().Choose({804});
    user.Tap(KeyCode::Delete);
    WriteFile(ContentFolder(root) / kPath, WithSlots("7"));
    user.Until([&] { return Says("このファイルは、エディターの外で変更されています"); });
    user.Command(KeyCode::Z);
    user.Settle();
    CHECK_FALSE(Says("このファイルは、エディターの外で変更されています"));
    CHECK(Data(user, 803).find("\"slots\":7") != std::string::npos);
}

TEST_CASE("a build that is another by the time a save ends is asked too") {
    const auto root = MakeTown("window-build-in-save");
    BuildGame(root, R"([{"path": "scenes/town.json", "object": 803, "member": "table", "detail": "why"}])");
    const auto asked = [&] { return AskedAbout(WaitOf(root).parent_path()).size(); };
    User user(root, ProjectFolder(root));
    user.Until([&] { return user.Window().Map() != nullptr && !user.Map().Wrong().empty(); });
    std::size_t before = asked();
    WriteFile(WaitOf(root), "");
    user.Map().Choose({804});
    user.Tap(KeyCode::Delete);
    user.Command(KeyCode::S);
    user.Until([&] { return asked() > before; });
    fs::last_write_time(root / "build/target/_build/core/content/object_fps_pvp/bake.json", fs::file_time_type::clock::now() + std::chrono::hours(1));
    LookAgain(user);
    REQUIRE(user.Map().Saving());
    before = asked();
    fs::remove(WaitOf(root));
    user.Until([&] { return !user.Map().Saving(); });
    user.Until([&] { return asked() > before; });
}

TEST_CASE("what was said of one game's build is not said of another") {
    const auto root = MakeTown("window-stale-one");
    const auto other = MakeTown("window-stale-other");
    BuildGame(root);
    WriteFile(WaitOf(root).parent_path() / "given_description.json", "{}");
    User user(root, ProjectFolder(root));
    user.Settle();
    user.Activate({"bar", "###problems"});
    user.Until([&] { return Says("合っていません"); });
    user.Window().OpenGame(ProjectFolder(other));
    user.Settle();
    CHECK_FALSE(Says("合っていません"));
}

TEST_CASE("a program that hangs is not begun again for what changed, but once after it") {
    const auto root = MakeTown("window-describe-hangs");
    BuildGame(root);
    const fs::path described = WaitOf(root).parent_path() / "described";
    WriteFile(WaitOf(root), "");
    User user(root, ProjectFolder(root));
    user.Until([&] { return fs::exists(described); });
    for (const std::string id : {"second", "third"}) {
        WriteFile(ContentFolder(root) / "loot/crate.json", R"({"id": ")" + id + "\"}");
        user.Until([&] {
            const auto& tables = user.Window().Game()->lists.at("loot_tables");
            return std::ranges::find(tables, id) != tables.end();
        });
    }
    fs::remove(WaitOf(root));
    user.Until([&] { return ReadFile(described).size() > 1; });
    LookAgain(user);
    CHECK(ReadFile(described).size() == 2);
}

// ---- the data's workspace

namespace {

// The town, and the kinds of data of the contract's example with their records.
fs::path MakeTownWithData(const std::string& name) {
    const auto root = MakeTown(name);
    const auto content = ContentFolder(root);
    fs::copy(kContract / "data/content", content, fs::copy_options::recursive | fs::copy_options::overwrite_existing);
    const fs::path description = DescriptionPath(ProjectFolder(root));
    std::string text = ReadFile(description);
    const std::string kinds = ReadFile(kContract / "data/description.json");
    text.erase(text.rfind('}'));
    WriteFile(description, text + ", " + kinds.substr(kinds.find("\"records\"")));
    WriteFile(content / "asset_catalog.json", R"({"version": 1, "assets": [{"id": "sample.map.town", "type": "voxel_map", "path": "maps/town/map.json"}, )" +
                                                  AssetsOfExample() + "]}");
    std::string scene = kScene;
    scene.replace(scene.find("\"rare\""), 6, "\"kit\"");
    WriteFile(content / kPath, scene);
    WriteFile(content / "maps/bare.json", R"({"id": "bare", "map": "sample.map.town", "scene": "scenes/bare.json"})");
    scene.replace(scene.find("801"), 3, "807");
    WriteFile(content / "scenes/bare.json", scene);
    return root;
}

// The game reads every file it is asked about.
void BuildGameWithData(const fs::path& root, const std::string& problems = "[]") {
    BuildGame(root);
    WriteFile(WaitOf(root).parent_path() / "given_answer.json", R"({"schema": "gyo.check_answer", "version": 1, "checked": ["scenes/town.json", "scenes/bare.json",
        "loot/crate.json", "loot/kit.json", "loot/inn.json", "loot/barn.json", "loot/loot.json", "asset_catalog.json"], "problems": )" + problems + "}");
}

data::gui::DataWindow& DataOf(User& user) {
    REQUIRE(user.Window().Data() != nullptr);
    return *user.Window().Data();
}

void CopyCrate(User& user, const std::string& id) {
    REQUIRE(DataOf(user).GoTo("loot/crate.json"));
    user.Settle();
    user.Activate({"page", "###copy"});
    user.Settle();
    user.Command(KeyCode::A);
    user.Type(id);
    user.Tap(KeyCode::Enter);
    user.Settle();
}

} // namespace

TEST_CASE("a game without kinds of data has the maps alone; one with them has both, and opens where one was") {
    const auto bare = MakeTown("window-no-data");
    {
        User user(bare, ProjectFolder(bare));
        user.Settle();
        CHECK(user.Window().Data() == nullptr);
        user.Window().Show(editor::app::EditorWindow::Part::Data);
        CHECK_FALSE(user.Window().ShowsData());
    }
    const auto root = MakeTownWithData("window-data");
    {
        User user(root, ProjectFolder(root));
        user.Settle();
        CHECK_FALSE(user.Window().ShowsData());
        user.Activate({"bar", "###window.data"});
        user.Settle();
        CHECK(user.Window().ShowsData());
        CHECK_FALSE(showsPicture);
        for (const char* const kind : {"武器", "アイテム", "ドロップ表"}) CHECK(Says(kind));
        CHECK(DataOf(user).GoTo("loot/kit.json"));
        user.Settle();
        CHECK(Says("loot/kit.json"));
        CHECK_FALSE(DataOf(user).GoTo(kPath));
    }
    User user(root);
    user.Settle();
    CHECK(user.Window().ShowsData());
    CHECK(DataOf(user).Place() == "loot/kit.json");
    CHECK(user.Window().Map() != nullptr); // it is read all the same: there may be a draft of it
    user.Activate({"bar", "###window.map"});
    user.Settle();
    CHECK(user.Map().Document().Map().id == "town");
    CHECK(showsPicture);
}

TEST_CASE("a link that waits for a click goes when another workspace is shown, where nothing would end it") {
    const auto root = MakeTownWithData("window-data-link");
    User user(root, ProjectFolder(root));
    user.Settle();
    user.Map().Choose({801});
    user.Settle();
    user.Activate({"properties", "###add"});
    CHECK(user.Map().IsBusy());
    user.Activate({"bar", "###window.data"});
    CHECK(user.Window().ShowsData());
    CHECK_FALSE(user.Map().IsBusy());
}

TEST_CASE("one goes back to what was looked at and on again; a new way leaves the old one") {
    const auto root = MakeTownWithData("window-data-places");
    User user(root, ProjectFolder(root));
    user.Window().Show(editor::app::EditorWindow::Part::Data);
    user.Settle();
    data::gui::DataWindow& data = DataOf(user);
    const std::string first = data.Place();
    CHECK_FALSE(data.CanGoBack());
    CHECK(data.GoTo("loot/kit.json"));
    CHECK(data.GoTo("loot/kit.json")); // where one is already
    CHECK(data.GoTo("loot/crate.json"));
    user.Activate({"bar", "###window.back"});
    CHECK(data.Place() == "loot/kit.json");
    user.Activate({"bar", "###window.back"});
    CHECK(data.Place() == first);
    CHECK_FALSE(data.CanGoBack());
    user.Activate({"bar", "###window.on"});
    CHECK(data.Place() == "loot/kit.json");
    CHECK(data.GoTo("loot/kit.json"));
    CHECK(data.CanGoOn()); // that was no new way
    CHECK(data.GoTo("loot/loot.json"));
    CHECK_FALSE(data.CanGoOn());
}

namespace {

// The weapons are read, and have no page.
void PutWeaponsAway(const fs::path& root) {
    const fs::path description = DescriptionPath(ProjectFolder(root));
    std::string text = ReadFile(description);
    const std::string name = R"("name": "weapons",)";
    REQUIRE(text.find(name) != std::string::npos);
    WriteFile(description, text.insert(text.find(name) + name.size(), R"( "page": false,)"));
}

// Chests with a gun, one that says whether it rests and one that does not: only one with a magazine may.
fs::path MakeTownWithGuns(const std::string& name) {
    const auto root = MakeTownWithData(name);
    PutWeaponsAway(root);
    const fs::path description = DescriptionPath(ProjectFolder(root));
    std::string text = ReadFile(description);
    const std::string fields = "\"fields\": [";
    // A map refers to what a list has, by its id: these weapons have one.
    const auto put = [&](const std::string& after, const std::string& what, const std::size_t from) {
        const std::size_t at = text.find(after, from);
        REQUIRE(at != std::string::npos);
        text.insert(at + after.size(), what);
    };
    const std::size_t weapons = text.find(R"("name": "weapons",)");
    put(fields, R"({"name": "id", "type": "id", "label": {"ja": "ID", "en": "Id"}}, )", weapons);
    put(R"("member": "weapons"},)", R"( "id": "id",)", weapons);
    put("\"lists\": {", R"("weapons": {"label": {"ja": "武器", "en": "Weapons"}, "index": "weapons/weapons.json", "member": "weapons"}, )", 0);
    for (const std::string id : {"nailer", "hands"}) {
        const fs::path file = ContentFolder(root) / "weapons" / id / "weapon.json";
        std::string weapon = ReadFile(file);
        WriteFile(file, weapon.insert(weapon.find('{') + 1, "\"id\": \"" + id + "\", "));
    }
    text.insert(text.find(fields, text.find(R"("kind": "chests")")) + fields.size(), R"(
        {"name": "gun", "type": "reference", "label": {"ja": "銃", "en": "Gun"}, "list": "weapons", "optional": true},
        {"name": "rests", "type": "boolean", "label": {"ja": "音を聞きつける", "en": "Investigates sounds"}, "optional": true, "unwritten": true, "when": "gun.rules.magazine", "initial": true},
        {"name": "marked", "type": "boolean", "label": {"ja": "印あり", "en": "Marked"}, "optional": true},)");
    WriteFile(description, text);
    std::string scene = ReadFile(ContentFolder(root) / kPath);
    const auto give = [&](const std::string& table, const std::string& more) {
        const std::string written = "\"table\": \"" + table + "\"";
        REQUIRE(scene.find(written) != std::string::npos);
        scene.insert(scene.find(written) + written.size(), R"(, "gun": "nailer")" + more);
    };
    give("crate", "");
    give("kit", R"(, "rests": true)");
    WriteFile(ContentFolder(root) / kPath, scene);
    return root;
}

} // namespace

TEST_CASE("a yes or no that says what it is unwritten is a box all the same, written with a click and taken out again") {
    const auto root = MakeTownWithGuns("window-unwritten");
    User user(root, ProjectFolder(root));
    user.Settle();
    const auto choose = [&](const Ids& ids) {
        user.Map().Choose(ids);
        user.Settle();
    };
    const auto press = [&](const std::string& field, const std::string& what) {
        user.Activate({"properties", "801", field, what});
        user.Settle();
    };
    const auto holds = [&](const std::uint64_t id, const std::string& text) { return Data(user, id).find(text) != std::string::npos; };
    const auto rests = [] { return SaidFrom("音を聞きつける", "印あり"); };
    const std::string one = Data(user, 801);
    const std::string other = Data(user, 803);
    choose({801});
    CHECK(rests().find("はい") != std::string_view::npos);
    CHECK(rests().find("標準") != std::string_view::npos);
    press("rests", "###value"); // as it is a yes, the first click is a no
    CHECK(holds(801, "\"rests\":false"));
    CHECK(rests().find("いいえ") != std::string_view::npos);
    CHECK(rests().find("標準") == std::string_view::npos);
    press("rests", "###field.take_out");
    CHECK(Data(user, 801) == one);
    CHECK(rests().find("標準") != std::string_view::npos);

    // One that does not say it starts as any other.
    press("marked", "###value");
    CHECK(Data(user, 801) == one);
    press("marked", "###field.fill");
    CHECK(holds(801, "\"marked\":false"));
    press("marked", "###field.take_out");
    CHECK(Data(user, 801) == one);

    // One that has it written the same is no other.
    choose({801, 803});
    CHECK(rests().find("複数の値") == std::string_view::npos);
    CHECK(rests().find("標準") == std::string_view::npos);
    press("rests", "###value");
    for (const std::uint64_t id : {801, 803}) CHECK(holds(id, "\"rests\":false"));
    user.Command(KeyCode::Z);
    CHECK(Data(user, 801) == one);
    CHECK(Data(user, 803) == other);

    // Both the longest it is: not written, with the file's to go back to.
    choose({803});
    user.Activate({"properties", "803", "rests", "###field.take_out"});
    for (const Language language : {Language::Japanese, Language::English}) {
        user.Window().Speak(language);
        user.Settle();
        CHECK(Says(language == Language::Japanese ? "標準" : "Default"));
        CHECK(PartOf({"properties"}).ScrollMax.x == 0);
        CHECK(IsTextApart(PartOf({"properties"})));
    }
}

TEST_CASE("what depends on a record without a page comes and goes with the record that is named, in one step") {
    const auto root = MakeTownWithGuns("window-when-no-page");
    User user(root, ProjectFolder(root));
    user.Settle();
    const auto pick = [&](const std::string& gun) {
        user.Activate({"properties", "803", "gun", "##value"});
        user.Activate({"##Combo_00", "###" + gun});
        user.Settle();
    };
    user.Map().Choose({803});
    user.Settle();
    const std::string before = Data(user, 803);
    CHECK(Says("音を聞きつける"));
    pick("hands");
    CHECK_FALSE(Says("音を聞きつける"));
    CHECK(Data(user, 803).find("rests") == std::string::npos);
    user.Command(KeyCode::Z);
    user.Settle();
    CHECK(Data(user, 803) == before);
    CHECK(Says("音を聞きつける"));
    pick("hands");
    pick("nailer");
    CHECK(Says("音を聞きつける"));
}

TEST_CASE("a copy is looked at at once and can be named on the map; it is taken back where it is, and brought again from its kind") {
    const auto root = MakeTownWithData("window-data-copy");
    BuildGameWithData(root);
    User user(root, ProjectFolder(root));
    user.Settle();
    user.Window().Show(editor::app::EditorWindow::Part::Data);
    CopyCrate(user, "crate"); // which there is
    CHECK(Says("この ID では複製できません"));
    CHECK(DataOf(user).WhereKept() == KeptIn::File);
    user.Tap(KeyCode::Escape);
    CopyCrate(user, "inn");
    data::gui::DataWindow& data = DataOf(user);
    CHECK(data.Place() == "loot/inn.json");
    CHECK(data.WhereKept() == KeptIn::Nowhere);
    CHECK(HowOften("未保存") > 1); // not only of all, also of the record
    CHECK_FALSE(Says("下書き"));
    const auto isNamed = [&] {
        const auto& tables = user.Window().Game()->lists.at("loot_tables");
        return std::ranges::find(tables, "inn") != tables.end();
    };
    CHECK(isNamed());
    user.Command(KeyCode::Z);
    user.Settle();
    CHECK(data.Place() == "loot/loot.json");
    CHECK(data.WhereKept() == KeptIn::File);
    CHECK_FALSE(isNamed());
    CHECK_FALSE(data.CanUndo());
    user.Command(KeyCode::Y);
    user.Settle();
    CHECK(data.Place() == "loot/inn.json");
    CopyCrate(user, "barn");
    // Of another record the last step is not.
    REQUIRE(data.GoTo("loot/inn.json"));
    CHECK_FALSE(data.CanUndo());
    data.GoBack();
    data.Undo();
    user.Settle();
    CHECK(data.Place() == "loot/loot.json");
    data.GoBack(); // over the one that is not there any more, and the one it was made from
    CHECK(data.Place() == "loot/crate.json");
    data.GoBack();
    CHECK(data.Place() == "loot/inn.json");
}

TEST_CASE("one that is used says where and leads there; one that is not is removed, and brought back where its kind is looked at") {
    const auto root = MakeTownWithData("window-data-remove");
    User user(root, ProjectFolder(root));
    user.Settle();
    user.Window().Show(editor::app::EditorWindow::Part::Data);
    data::gui::DataWindow& data = DataOf(user);
    const auto press = [&](const Widget& widget) {
        user.Activate(widget);
        user.Settle();
    };
    const auto popup = [] {
        REQUIRE(context->OpenPopupStack.Size == 1);
        return std::string(context->OpenPopupStack[0].Window->Name);
    };
    REQUIRE(data.GoTo("loot/kit.json"));
    user.Settle();
    CHECK_FALSE(Says("はい")); // its id is only shown, as it is
    user.MoveOver({"view", "##list"});
    CHECK(PartOf({"page"}).Rect().Max.y <= user.Mouse().y); // it is on no row of the page
    user.MoveOver({"page", "###remove"});
    const float button = user.Mouse().y;
    press({"page", "###remove"});
    CHECK(PartOf({popup()}).Rect().Min.y > button + context->FontSize); // not over it
    CHECK(Says("使っている所があるので、削除できません"));
    CHECK_FALSE(Says("[ 削除する ]"));
    press({popup(), "###use0"});
    CHECK(data.Place() == "loot/crate.json");

    CopyCrate(user, "inn");
    CopyCrate(user, "barn");
    REQUIRE(data.GoTo("loot/inn.json"));
    user.Settle();
    press({"page", "###remove"});
    CHECK(Says("以前のセーブデータに inn があると"));
    CHECK_FALSE(Says("使っている所があるので"));
    CHECK_FALSE(Says("変更できませんでした")); // nothing was tried yet
    press({popup(), "###remove_now"});
    CHECK(data.Place() == "loot/loot.json");
    CHECK_FALSE(data.Has("loot/inn.json"));
    CHECK(context->OpenPopupStack.Size == 0);
    user.Command(KeyCode::Z);
    user.Settle();
    CHECK(data.Place() == "loot/inn.json");
    CHECK_FALSE(data.CanUndo()); // the last step there is the other one's
    REQUIRE(data.GoTo("loot/barn.json"));
    CHECK(data.CanUndo());
    user.Settle();
    CHECK(Says("削除する…"));
    // The game takes no new ones of this kind.
    REQUIRE(data.GoTo("weapons/nailer/weapon.json"));
    user.Settle();
    CHECK_FALSE(Says("削除する…"));
    CHECK_FALSE(Says("複製する…"));
}

TEST_CASE("one save takes the map and the data, wherever it is asked for, and says what stays out of the game") {
    const auto root = MakeTownWithData("window-data-save");
    User user(root, ProjectFolder(root));
    user.Settle();
    const auto text = [&](const std::string& path) { return ReadFile(ContentFolder(root) / path); };
    user.Map().Choose({804});
    user.Tap(KeyCode::Delete);
    user.Window().Show(editor::app::EditorWindow::Part::Data);
    CopyCrate(user, "inn");
    user.Command(KeyCode::S); // the game is not built
    user.Until([&] { return !user.Window().Saving(); });
    user.Settle();
    CHECK(Says("下書きとして保存しました。ゲームがまだビルドされていません"));
    CHECK(Says("下書き（ゲームには未反映）"));
    CHECK(DataOf(user).WhereKept() == KeptIn::Draft);
    CHECK(user.Map().Document().WhereKept() == KeptIn::Draft);
    BuildGameWithData(root);
    user.Window().Show(editor::app::EditorWindow::Part::Maps);
    user.Settle();
    user.Command(KeyCode::S);
    user.Until([&] { return !user.Window().Saving(); });
    user.Settle();
    CHECK(DataOf(user).WhereKept() == KeptIn::File);
    CHECK(user.Map().Document().WhereKept() == KeptIn::File);
    CHECK(text(kPath).find("\"id\": 804") == std::string::npos);
    CHECK(text("loot/loot.json").find("inn.json") != std::string::npos);
    // The data knows of its files' new versions: nothing changed outside.
    user.Window().Show(editor::app::EditorWindow::Part::Data);
    CopyCrate(user, "barn");
    user.Command(KeyCode::S);
    user.Until([&] { return !user.Window().Saving(); });
    user.Settle();
    CHECK(DataOf(user).WhereKept() == KeptIn::File);
    CHECK(HowOften("保存済み") == 2); // of all, and of this save
}

TEST_CASE("an answer on its way says nothing of data that was changed since") {
    const auto root = MakeTownWithData("window-data-late");
    BuildGameWithData(root);
    WriteFile(WaitOf(root), "");
    User user(root, ProjectFolder(root));
    data::gui::DataWindow& data = DataOf(user);
    user.Until([&] { return fs::exists(WaitOf(root).parent_path() / "asked_paths"); });
    user.Map().Choose({804});
    user.Tap(KeyCode::Delete);
    user.Map().Hear(CheckAnswer{.checked = {}, .problems = {{.path = kPath, .object = 801, .detail = "a"}}});
    user.Settle();
    CHECK(user.Map().Wrong().empty());
    user.Window().Show(editor::app::EditorWindow::Part::Data);
    data.Hear(CheckAnswer{.checked = {}, .problems = {{.path = "loot/kit.json", .detail = "a"}}});
    user.Settle();
    CHECK(data.Wrong().size() == 1);
    (void)data.Asked();
    CopyCrate(user, "inn");
    data.Hear(CheckAnswer{});
    user.Settle();
    CHECK(data.Wrong().size() == 1); // still the one before it
    fs::remove(WaitOf(root));
    user.Until([&] { return data.Wrong().empty(); });
    // Nor does one from before a save of data, and nothing else may have changed that asks again.
    const auto saved = [&](const std::string& path) { data.Saved({{path, SaveOutcome{SaveState::Saved, {"save.done", {}}, {}}}}); };
    saved(kPath);
    CHECK_FALSE(data.WantsCheck());
    saved("loot/kit.json");
    CHECK(data.WantsCheck());
}

TEST_CASE("changed data is asked about before the window closes or another game opens, not before another map does") {
    using GYO::Plugins::ImguiToolWindow::CloseAnswer;
    using GYO::Plugins::ImguiToolWindow::CloseGuard;
    const auto root = MakeTownWithData("window-data-leave");
    User user(root, ProjectFolder(root));
    user.Settle();
    const auto guard = [&] { return user.World().ResourceMut<CloseGuard>(); };
    user.Map().Choose({804});
    user.Tap(KeyCode::Delete);
    user.Settle();
    CHECK(guard()->Text().message == "このマップの変更はまだ保存していません。");
    user.Command(KeyCode::Z);
    user.Window().Show(editor::app::EditorWindow::Part::Data);
    CopyCrate(user, "inn");
    CHECK(guard()->Unsaved());
    CHECK(guard()->Text().message == "データの変更はまだ保存していません。");
    user.Window().Show(editor::app::EditorWindow::Part::Maps);
    user.Settle();
    user.Activate({"list", "##map"});
    user.Activate({"##Combo_00", "bare"});
    user.Settle();
    CHECK(user.Map().Document().Map().id == "bare");
    CHECK(DataOf(user).WhereKept() == KeptIn::Nowhere);
    CHECK(guard()->Unsaved());
    user.Map().Choose({804});
    user.Tap(KeyCode::Delete);
    user.Settle();
    CHECK(guard()->Text().message == "このマップの変更はまだ保存していません。\nデータの変更はまだ保存していません。");
    user.Activate({"list", "##map"});
    user.Activate({"##Combo_00", "town"});
    user.Settle();
    CHECK(guard()->Asking());
    CHECK(guard()->Text().message == "このマップの変更はまだ保存していません。");
}

TEST_CASE("a click on a problem goes to the record, or to the thing in its map, wherever one is") {
    const auto root = MakeTownWithData("window-data-problems");
    BuildGameWithData(root, R"([{"path": "loot/kit.json", "member": "pools[0].rolls", "detail": "a"}, {"path": "scenes/bare.json", "object": 807, "member": "table", "detail": "b"}])");
    User user(root, ProjectFolder(root));
    user.Settle();
    user.Until([&] { return !DataOf(user).Wrong().empty() && !user.Map().Wrong().empty(); });
    CHECK(DataOf(user).Wrong().size() == 1); // each is said once
    CHECK(user.Map().Wrong().size() == 1);
    user.Activate({"bar", "###problems"});
    CHECK(Says("問題 2"));
    user.Activate({"problems", "###data0"});
    user.Settle();
    CHECK(user.Window().ShowsData());
    CHECK(DataOf(user).Place() == "loot/kit.json");
    user.Activate({"problems", "###0"});
    user.Settle();
    CHECK_FALSE(user.Window().ShowsData());
    CHECK(user.Map().Document().Map().id == "bare");
    CHECK(user.Map().Chosen() == Ids{807});
}

TEST_CASE("the window closes once the map and the data are both in the game's files") {
    using GYO::Plugins::ImguiToolWindow::CloseAnswer;
    using GYO::Plugins::ImguiToolWindow::CloseGuard;
    const auto root = MakeTownWithData("window-data-close");
    User user(root, ProjectFolder(root));
    user.Settle();
    const auto guard = [&]() -> CloseGuard& { return *user.World().ResourceMut<CloseGuard>(); };
    const auto closes = [&] { return user.World().ResourceMut<W::WindowRequest>()->close; };
    for (const bool isBuilt : {false, true}) {
        if (isBuilt) BuildGameWithData(root);
        user.Window().Show(editor::app::EditorWindow::Part::Maps);
        user.Settle();
        user.Map().Choose({isBuilt ? 803U : 804U});
        user.Tap(KeyCode::Delete);
        user.Window().Show(editor::app::EditorWindow::Part::Data);
        CopyCrate(user, isBuilt ? "barn" : "inn");
        REQUIRE_FALSE(guard().CloseRequested());
        guard().Answer(CloseAnswer::Save);
        user.Settle();
        if (isBuilt) user.Until(closes);
        else user.Until([&] { return !user.Window().Saving(); });
        user.Settle();
        CHECK(closes() == isBuilt); // drafts are said first
        const KeptIn kept = isBuilt ? KeptIn::File : KeptIn::Draft;
        CHECK(user.Map().Document().WhereKept() == kept);
        CHECK(DataOf(user).WhereKept() == kept);
    }
}

TEST_CASE("when the process is to end, what is not saved is kept as drafts and the window closes without a question") {
    using GYO::Plugins::ImguiToolWindow::CloseGuard;
    const auto root = MakeTownWithData("window-shut-down");
    const auto closes = [](User& user) {
        return user.World().ResourceMut<W::WindowRequest>()->close && !user.World().ResourceMut<CloseGuard>()->Asking();
    };
    {
        User user(root, ProjectFolder(root));
        user.Settle();
        user.EndProcess();
        CHECK(closes(user));
        CHECK_FALSE(fs::exists(ContentFolder(root) / "_editor")); // nothing was changed
    }
    const std::string file = ReadFile(ContentFolder(root) / kPath);
    {
        User user(root, ProjectFolder(root));
        user.Settle();
        user.Map().Choose({804});
        user.Tap(KeyCode::Delete);
        user.Window().Show(app::EditorWindow::Part::Data);
        CopyCrate(user, "inn");
        // A save that goes on has only what there was when it began.
        BuildGameWithData(root);
        WriteFile(WaitOf(root), "");
        user.Command(KeyCode::S);
        user.Settle();
        REQUIRE(user.Window().Saving());
        user.Window().Show(app::EditorWindow::Part::Maps);
        user.Settle();
        user.Map().Choose({803});
        user.Tap(KeyCode::Delete);
        user.EndProcess();
        CHECK(closes(user));
        fs::remove(WaitOf(root));
    }
    CHECK(ReadFile(ContentFolder(root) / kPath) == file);
    User user(root, ProjectFolder(root));
    user.Settle();
    CHECK(user.Map().Document().WhereKept() == KeptIn::Draft);
    CHECK(user.Map().Document().Objects().Find(804) == nullptr);
    CHECK(user.Map().Document().Objects().Find(803) == nullptr);
    CHECK(DataOf(user).WhereKept() == KeptIn::Draft);
    CHECK(DataOf(user).GoTo("loot/inn.json"));
}

TEST_CASE("one who closes the window is asked about what is not saved, and nothing is written for them") {
    using GYO::Plugins::ImguiToolWindow::CloseGuard;
    const auto root = MakeTownWithData("window-close-asks");
    User user(root, ProjectFolder(root));
    user.Settle();
    user.Map().Choose({804});
    user.Tap(KeyCode::Delete);
    user.CloseWindow();
    CHECK(user.World().ResourceMut<CloseGuard>()->Asking());
    CHECK_FALSE(user.World().ResourceMut<W::WindowRequest>()->close);
    CHECK_FALSE(fs::exists(ContentFolder(root) / "_editor"));
}

TEST_CASE("when the process is to end and another's draft of the map is there, the map is backed up and the data is kept") {
    const auto root = MakeTownWithData("window-shut-down-draft");
    const Workspace workspace(Utf8(root / "user"), "object_fps_pvp", Need(OpenProject(ProjectFolder(root))).folder, Utf8(ContentFolder(root)));
    User user(root, ProjectFolder(root));
    user.Settle();
    user.Map().Choose({804});
    user.Tap(KeyCode::Delete);
    user.Window().Show(app::EditorWindow::Part::Data);
    CopyCrate(user, "inn");
    const Kept theirs{std::string(kScene) + "\n", {}};
    REQUIRE(workspace.Keep(KeptKind::Draft, kPath, theirs).has_value());
    user.EndProcess();
    user.Window().Closed();
    CHECK(Need(workspace.Read(KeptKind::Draft, kPath))->text == theirs.text);
    const auto backups = workspace.AllOf(KeptKind::Backup, kPath);
    REQUIRE(backups.size() == 1);
    CHECK(Need(workspace.Read(KeptKind::Backup, backups.front()))->text != kScene);
    CHECK(Need(workspace.Read(KeptKind::Draft, "loot/inn.json")).has_value());
}

TEST_CASE("when the process is to end and nothing was changed since the drafts, what others have kept meanwhile stays") {
    const auto root = MakeTownWithData("window-shut-down-kept");
    const Workspace workspace(Utf8(root / "user"), "object_fps_pvp", Need(OpenProject(ProjectFolder(root))).folder, Utf8(ContentFolder(root)));
    {
        User user(root, ProjectFolder(root));
        user.Settle();
        user.Map().Choose({804});
        user.Tap(KeyCode::Delete);
        user.Window().Show(app::EditorWindow::Part::Data);
        CopyCrate(user, "inn");
        user.EndProcess();
    }
    User user(root, ProjectFolder(root));
    user.Settle();
    REQUIRE(user.Map().Document().WhereKept() == KeptIn::Draft);
    REQUIRE(DataOf(user).WhereKept() == KeptIn::Draft);
    const Kept theirs{"{}\n", {}};
    REQUIRE(workspace.Keep(KeptKind::Draft, kPath, theirs).has_value());
    REQUIRE(workspace.Keep(KeptKind::Draft, "loot/inn.json", theirs).has_value());
    user.EndProcess();
    CHECK(Need(workspace.Read(KeptKind::Draft, kPath))->text == theirs.text);
    CHECK(Need(workspace.Read(KeptKind::Draft, "loot/inn.json"))->text == theirs.text);
}

TEST_CASE("when the process is to end and a map nobody changed here has just been changed by others, no draft is made of it") {
    const auto root = MakeTownWithData("window-shut-down-changed");
    User user(root, ProjectFolder(root));
    user.Settle();
    WriteFile(ContentFolder(root) / kPath, ReadFile(ContentFolder(root) / kPath) + "\n");
    user.EndProcess();
    CHECK_FALSE(fs::exists(ContentFolder(root) / "_editor")); // it would hide theirs the next time
}

TEST_CASE("when the process is to end and neither a draft nor a backup of the map can be written, the backup of before stays") {
    const auto root = MakeTownWithData("window-shut-down-nowhere");
    const Workspace workspace(Utf8(root / "user"), "object_fps_pvp", Need(OpenProject(ProjectFolder(root))).folder, Utf8(ContentFolder(root)));
    User user(root, ProjectFolder(root));
    user.Settle();
    user.Map().Choose({804});
    user.Tap(KeyCode::Delete);
    REQUIRE(user.Map().BackUpNow().has_value());
    const auto backups = workspace.AllOf(KeptKind::Backup, kPath);
    REQUIRE(backups.size() == 1);
    REQUIRE(workspace.Keep(KeptKind::Draft, kPath, {std::string(kScene) + "\n", {}}).has_value());
    // A folder in its place stands for a full disk: no file is written there.
    const fs::path backup = workspace.PathOf(KeptKind::Backup, backups.front());
    const fs::path before = root / "before";
    fs::rename(backup, before);
    fs::create_directories(backup / "in the way");
    user.EndProcess();
    fs::remove_all(backup);
    fs::rename(before, backup);
    user.Window().Closed();
    CHECK(Need(workspace.Read(KeptKind::Backup, backups.front())).has_value());
}

TEST_CASE("data is saved also when the map cannot be opened") {
    const auto root = MakeTownWithData("window-data-alone");
    WriteFile(ContentFolder(root) / kPath, "{");
    User user(root, ProjectFolder(root));
    user.Settle();
    CHECK(user.Window().Map() == nullptr);
    user.Window().Show(editor::app::EditorWindow::Part::Data);
    CopyCrate(user, "inn");
    BuildGameWithData(root);
    user.Command(KeyCode::S);
    user.Until([&] { return !user.Window().Saving(); });
    user.Settle();
    CHECK(DataOf(user).WhereKept() == KeptIn::File);
}

TEST_CASE("when the drafts cannot be written, both workspaces say so, and the next save takes both") {
    const auto root = MakeTownWithData("window-data-not-begun");
    User user(root, ProjectFolder(root));
    user.Settle();
    const Workspace workspace(Utf8(root / "user"), "object_fps_pvp", user.Window().Game()->folder, Utf8(ContentFolder(root)));
    const fs::path inTheWay = workspace.PathOf(KeptKind::Draft, "loot/inn.json");
    fs::create_directories(inTheWay / "in the way");
    user.Map().Choose({804});
    user.Tap(KeyCode::Delete);
    user.Window().Show(editor::app::EditorWindow::Part::Data);
    CopyCrate(user, "inn");
    user.Command(KeyCode::S);
    user.Settle();
    CHECK(Says("保存できませんでした"));
    CHECK(user.Window().ShowsData());
    CHECK(DataOf(user).WhereKept() == KeptIn::Nowhere);
    user.Window().Show(editor::app::EditorWindow::Part::Maps);
    user.Settle();
    CHECK(Says("保存できませんでした"));
    CHECK(user.Map().Document().WhereKept() == KeptIn::Nowhere);
    CHECK(Need(workspace.Read(KeptKind::Draft, "loot/loot.json")).has_value()); // the others are written nonetheless
    fs::remove_all(inTheWay);
    user.Command(KeyCode::S);
    user.Until([&] { return !user.Window().Saving(); });
    CHECK(DataOf(user).WhereKept() == KeptIn::Draft);
    CHECK(user.Map().Document().WhereKept() == KeptIn::Draft);
    // Which of two drafts of the map is to stay is asked at the map.
    REQUIRE(workspace.Keep(KeptKind::Draft, kPath, {std::string(kScene) + "\n", {}}).has_value());
    user.Window().Show(editor::app::EditorWindow::Part::Data);
    user.Command(KeyCode::S);
    user.Settle();
    CHECK_FALSE(user.Window().ShowsData());
    CHECK(Says("自分の変更を残す"));
}

TEST_CASE("a draft of data that is put aside is said among the problems, wherever one is; data nobody changed is read again in its place") {
    const auto root = MakeTownWithData("window-data-aside");
    const Workspace workspace(Utf8(root / "user"), "object_fps_pvp", Need(OpenProject(ProjectFolder(root))).folder, Utf8(ContentFolder(root)));
    REQUIRE(workspace.Keep(KeptKind::Draft, "loot/kit.json", {ReadFile(ContentFolder(root) / "loot/crate.json"), {}}).has_value());
    User user(root, ProjectFolder(root));
    user.Settle();
    CHECK_FALSE(user.Window().ShowsData());
    CHECK(Says("問題 1"));
    user.Activate({"bar", "###problems"});
    CHECK(Says("set_aside"));
    CHECK_FALSE(Says("問題なし")); // the map has none
    REQUIRE(DataOf(user).GoTo("loot/kit.json"));
    WriteFile(ContentFolder(root) / "loot/more.json", ReadFile(ContentFolder(root) / "loot/kit.json"));
    WriteFile(ContentFolder(root) / "loot/loot.json", R"({"version": 1, "tables": ["kit.json", "crate.json", "more.json"]})");
    WriteFile(ContentFolder(root) / "asset_catalog.json", ReadFile(ContentFolder(root) / "asset_catalog.json") + "\n");
    user.Window().Show(editor::app::EditorWindow::Part::Data);
    user.Until([&] { return DataOf(user).Has("loot/more.json"); });
    CHECK(DataOf(user).Place() == "loot/kit.json");
    CHECK(user.Window().ShowsData());
}

namespace {

// A window on that record.
struct OnRecord final {
    OnRecord(const fs::path& root, std::string at, const bool hasMixer = false) : user(root, ProjectFolder(root), hasMixer), path(std::move(at)) {
        user.Settle();
        user.Window().Show(editor::app::EditorWindow::Part::Data);
        Go(path);
    }
    void Go(const std::string& to) {
        path = to;
        REQUIRE(DataOf(user).GoTo(path));
        user.Settle();
    }
    [[nodiscard]] Widget At(const Widget& within) const {
        Widget widget{"page", path};
        widget.insert(widget.end(), within.begin(), within.end());
        return widget;
    }
    void Press(const Widget& within) {
        user.Activate(At(within));
        user.Settle();
    }
    void Pick(const Widget& within, const std::string& choice) {
        user.Activate(At(within));
        user.Activate({"##Combo_00", "###" + choice});
        user.Settle();
    }
    // Another thing for a row of a list one is picked from, or one more such row: from what opens under the button.
    void Give(const Widget& button, const std::string& what) {
        Press(button);
        REQUIRE(context->OpenPopupStack.Size == 1);
        user.Activate({context->OpenPopupStack[0].Window->Name, "###" + what});
        user.Settle();
        CHECK(context->OpenPopupStack.Size == 0);
    }
    [[nodiscard]] std::vector<double> Chances(const std::string& list = "pools[0].entries") { return DataOf(user).Document().ChancesOf(path, list).value(); }
    [[nodiscard]] std::string Text() {
        const data::Entry* const entry = user.Window().Data()->Document().All().EntryAt(path);
        REQUIRE(entry != nullptr);
        return entry->content->Text();
    }
    [[nodiscard]] bool Holds(const std::string& text) { return Text().find(text) != std::string::npos; }

    User user;
    std::string path;
};

} // namespace

TEST_CASE("a kind of data without a page is not listed, not opened, and nothing leads to it") {
    for (const bool hasPage : {true, false}) {
        CAPTURE(hasPage);
        const auto root = MakeTownWithData(hasPage ? "window-data-page" : "window-data-no-page");
        if (!hasPage) PutWeaponsAway(root);
        OnRecord on(root, "items/nailer/item.json");
        data::gui::DataWindow& data = DataOf(on.user);
        on.Press({"weapon", "###field.go"});
        CHECK(data.Place() == (hasPage ? "weapons/nailer/weapon.json" : "items/nailer/item.json"));
        CHECK(data.GoTo("weapons/hands/weapon.json") == hasPage);
        CHECK(data.GoTo("weapons/weapons.json") == hasPage);
        CHECK(data.Has("weapons/hands/weapon.json")); // what is wrong there is the data's
        on.Go("loot/crate.json");
        on.Press({"pools", "0", "entries", "0", "###field.go"});
        CHECK(data.Place().starts_with("items/"));
    }
    // It opens at the first there is to see.
    const auto root = MakeTownWithData("window-data-first");
    PutWeaponsAway(root);
    User user(root, ProjectFolder(root));
    user.Settle();
    CHECK(DataOf(user).Place() == "items/items.json");
}

TEST_CASE("a game whose data has no page anywhere shows none, and what refers to it is as it was") {
    const auto root = MakeTownWithGuns("window-data-unseen");
    const fs::path description = DescriptionPath(ProjectFolder(root));
    std::string text = ReadFile(description);
    const std::string away = R"( "page": false,)";
    text.erase(text.find(away), away.size()); // the guns' kind has it already
    const std::string files = "\"files\":";
    for (std::size_t at = text.find(files); at != std::string::npos; at = text.find(files, at + away.size() + files.size())) text.insert(at, away);
    WriteFile(description, text);
    User user(root, ProjectFolder(root));
    user.Settle();
    CHECK_FALSE(Says("データ"));
    user.Map().Choose({801});
    user.Settle();
    CHECK(Says("音を聞きつける")); // it leads through a gun
}

TEST_CASE("a record's rows change it: a range, a row more and one less, another case, and what goes with a reference") {
    const auto root = MakeTownWithData("window-record-rows");
    OnRecord on(root, "loot/crate.json");
    const std::string before = on.Text();
    CHECK_FALSE(Says("設定する")); // nothing is missing
    on.user.MoveOver(on.At({"pools", "0", "rolls", "##most"}));
    on.user.Enter(on.At({"pools", "0", "rolls", "##most"}), "12");
    on.user.Tap(KeyCode::Enter);
    CHECK(on.Holds(R"("rolls":[1,12])"));
    CHECK(DataOf(on.user).WhereKept() == KeptIn::Nowhere);
    on.user.Command(KeyCode::Z); // two digits, one step
    CHECK(on.Text() == before);
    CHECK_FALSE(DataOf(on.user).CanUndo());

    const Widget what{"pools", "0", "entries", "0", "###what"};
    on.Give(what, "itemnailer");
    CHECK(on.Holds(R"({"weight":60,"item":"nailer","rounds":[0,0]})"));
    CHECK_FALSE(on.Holds("[10,40]"));
    on.user.Command(KeyCode::Z); // it all went together
    CHECK(on.Text() == before);

    on.Press(what);
    CHECK_FALSE(Says("バックパック  pack")); // a row gives it already
    CHECK(HowOften("何も出ない") == 1);
    on.Give(what, "tablecrate");
    CHECK(on.Holds(R"({"weight":60,"table":"crate"})"));
    on.Press({"pools", "0", "entries", "###field.back"});
    CHECK(on.Text() == before);
    on.Give(what, "itemnailer");
    on.Give(what, "itemnails"); // it has the count again that it had
    CHECK(on.Text() == before);
    on.Press({"pools", "0", "entries", "3", "###field.remove"});
    on.Give(what, "nothingtrue");
    CHECK(on.Holds(R"("nothing":true})"));
    on.Press({"pools", "0", "entries", "###field.back"});
    CHECK(on.Text() == before);

    on.Give({"pools", "0", "entries", "###field.add"}, "itemnailer");
    REQUIRE(on.Chances().size() == 5);
    CHECK(on.Chances()[4] == doctest::Approx(0.1).epsilon(1e-2));
    CHECK(on.Holds(R"("item":"nailer","rounds":[0,0]})"));
    on.Press({"pools", "0", "entries", "4", "###field.remove"});
    CHECK(on.Chances()[0] == doctest::Approx(0.6));
    on.Press({"pools", "0", "entries", "3", "###field.remove"});
    CHECK(on.Chances()[0] == doctest::Approx(0.75));
}

TEST_CASE("a record's line has its text changed and keeps its id; a list that need not be there comes and goes; its id is only shown") {
    const auto root = MakeTownWithData("window-record-line");
    OnRecord on(root, "items/nails/item.json");
    on.user.Enter(on.At({"name", "##value"}), "鉄の釘");
    on.user.Tap(KeyCode::Enter);
    on.user.Settle();
    CHECK(on.Holds(R"("name":{"line":"item.nails.name","text":"鉄の釘"})"));
    CHECK(Says("鉄の釘"));
    CHECK(Says("nails"));
    on.Press({"container", "###field.fill"});
    CHECK(on.Holds(R"("container":[{"name":"slot_1","kind":"pack"}])"));
    on.Press({"container", "###field.add"});
    CHECK(on.Holds(R"({"name":"slot_1","kind":"pack"},{"name":"slot_2","kind":"pack"}])"));
    on.Press({"container", "###field.take_out"});
    CHECK_FALSE(on.Holds("container"));
    on.user.Activate(on.At({"id", "##value"}));
    on.user.Type("other");
    on.user.Tap(KeyCode::Enter);
    on.user.Settle();
    CHECK_FALSE(Says("変更できませんでした")); // it is no field to type into
    // One goes to what it names and back.
    on.Go("items/nailer/item.json");
    on.Press({"weapon", "###field.go"});
    CHECK(DataOf(on.user).Place() == "weapons/nailer/weapon.json");
    DataOf(on.user).GoBack();
    on.user.Settle();
    CHECK(DataOf(on.user).Place() == "items/nailer/item.json");
}

TEST_CASE("the one file of a kind is a page of its own, changed and taken back there; there is no other of it") {
    const auto root = MakeTownWithData("window-one-file");
    AddSounds(DescriptionPath(ProjectFolder(root)), ContentFolder(root));
    OnRecord on(root, kSounds);
    CHECK(DataOf(on.user).Place() == kSounds);
    const std::string before = on.Text();
    CHECK(Says("audio/played.json"));
    CHECK(Says("効果音"));
    CHECK_FALSE(Says("どこからも使われていません")); // nothing could
    CHECK(FindPart("page") != nullptr);
    on.user.Enter(on.At({"door", "volume", "##value"}), "3");
    on.user.Tap(KeyCode::Enter);
    CHECK(on.Holds("\"volume\":3"));
    on.user.Command(KeyCode::Z);
    CHECK(on.Text() == before);
    on.Press({"door", "###field.take_out"});
    CHECK_FALSE(on.Holds("door"));
    on.user.Settle();
    CHECK(Says("未保存"));
    on.Press({"door", "###field.fill"}); // it was only not played
    CHECK(on.Holds("\"door\""));
    // From the list, and back.
    on.Go("loot/crate.json");
    DataOf(on.user).GoBack();
    on.user.Settle();
    CHECK(DataOf(on.user).Place() == kSounds);
    on.Go(kSounds);
    // What is wrong is said by what the kind is called, once.
    on.user.Enter(on.At({"groups", "effects", "##value"}), "-1");
    on.user.Tap(KeyCode::Enter);
    on.user.Settle();
    on.user.Activate({"bar", "###problems"});
    CHECK(Says("効果音  音量の組"));
    CHECK_FALSE(Says("効果音 効果音"));
}

TEST_CASE("a sound is heard as the game plays it: the one chosen, as loud as its volume and its group are now, saved or not") {
    const auto root = MakeTownWithData("window-listen");
    AddSounds(DescriptionPath(ProjectFolder(root)), ContentFolder(root));
    OnRecord on(root, kSounds, true);
    const Widget listen{"door", "clip", "###field.listen"};
    const auto heard = [&] {
        on.Press(listen);
        return on.user.Hear();
    };
    CHECK(on.user.Hear() == 0);
    CHECK(heard() == kLoud); // twice as loud, of a group half as loud
    on.user.Enter(on.At({"door", "volume", "##value"}), "4");
    on.user.Tap(KeyCode::Enter);
    CHECK(heard() == 2 * kLoud);
    CHECK(ReadFile(ContentFolder(root) / kSounds).find("2.0") != std::string::npos); // not saved
    on.user.Enter(on.At({"door", "volume", "##value"}), "1");
    on.user.Tap(KeyCode::Enter);
    CHECK(heard() == kLoud / 2);
    on.user.Enter(on.At({"groups", "effects", "##value"}), "1");
    on.user.Tap(KeyCode::Enter);
    CHECK(heard() == kLoud);
    on.Pick({"door", "clip", "##value"}, "sample.step");
    CHECK(heard() == kLoud / 2);

    // What the game would not play is not to be heard, and why is said over the button.
    const auto silent = [&](const std::string& why) {
        CHECK(heard() == 0);
        on.user.MoveOver(on.At(listen)); // it says so once the mouse rests there
        on.user.Until([&] { return Says(why); });
    };
    on.user.Enter(on.At({"door", "volume", "##value"}), "9");
    on.user.Tap(KeyCode::Enter);
    silent("音量に問題がある");
    on.user.Command(KeyCode::Z);
    CHECK(heard() == kLoud / 2);
    on.Press({"groups", "###field.take_out"});
    silent("音量の組の大きさがない");
    on.user.Command(KeyCode::Z);
    on.user.Enter(on.At({"groups", "effects", "##value"}), "3");
    on.user.Tap(KeyCode::Enter);
    silent("音量の組の大きさがないか、正しくない");
    on.user.Command(KeyCode::Z);
    CHECK(heard() == kLoud / 2);

    // A file that is no sound is said on the page, until another is heard.
    WriteFile(ContentFolder(root) / "audio/step.wav", "no sound");
    CHECK(heard() == 0);
    CHECK(Says("この音を鳴らせませんでした"));
    CHECK(Says("audio/step.wav"));
    WriteFile(ContentFolder(root) / "audio/step.wav", WavOf(kLoud / 2));
    CHECK(heard() == kLoud / 2);
    CHECK_FALSE(Says("この音を鳴らせませんでした"));
}

TEST_CASE("without anything to play on a sound cannot be asked for, and the rest of the page is as it is") {
    const auto root = MakeTownWithData("window-listen-none");
    AddSounds(DescriptionPath(ProjectFolder(root)), ContentFolder(root));
    for (const bool hasMixer : {false, true}) {
        OnRecord on(root, kSounds, hasMixer);
        if (hasMixer) on.user.Window().HasNoSoundDevice(); // a mixer, and no device that takes it
        on.user.Settle();
        on.Press({"door", "clip", "###field.listen"});
        CHECK_FALSE(Says("この音を鳴らせませんでした"));
        if (hasMixer) CHECK(on.user.Hear() == 0);
        on.user.Enter(on.At({"door", "volume", "##value"}), "3");
        on.user.Tap(KeyCode::Enter);
        CHECK(on.Holds("\"volume\":3"));
        on.user.Command(KeyCode::Z);
    }
}

TEST_CASE("one of many records is found by a part of its name") {
    const auto root = MakeTownWithData("window-record-find");
    OnRecord on(root, "merchants/smith/merchant.json");
    const auto find = [&](const Widget& button, const std::string& part) {
        on.Press(button);
        on.user.Type(part);
        on.user.Settle();
        on.user.Tap(KeyCode::Enter);
        on.user.Settle();
    };
    on.Press({"offers", "0", "items", "1", "item", "##value"});
    CHECK(Says("ネイラー  nailer"));
    find({"offers", "1", "items", "0", "item", "##value"}, "ネイ");
    CHECK(on.Holds(R"("items":[{"item":"nailer","rounds":0}])"));
    on.Go("loot/kit.json");
    find({"pools", "0", "entries", "0", "###what"}, "パック");
    CHECK(on.Holds(R"({"weight":1,"item":"pack"})"));
    find({"pools", "0", "entries", "0", "###what"}, "crat"); // of another case, by its id
    CHECK(on.Holds(R"({"weight":1,"table":"crate"})"));
}

TEST_CASE("a record says who uses it, and a click goes there, to a map's thing too") {
    const auto root = MakeTownWithData("window-record-uses");
    OnRecord on(root, "loot/kit.json");
    CHECK(Says("使っている所：3"));
    CHECK(Says("ドロップ表  crate  くじ 1 / 出るもの 2 / ドロップ表"));
    CHECK(Says("マップ  town  "));
    const auto uses = DataOf(on.user).Document().All().UsesOf(*DataOf(on.user).Document().All().EntryAt("loot/kit.json"));
    REQUIRE(uses.size() == 3);
    const auto press = [&](const auto& is) {
        const auto use = std::ranges::find_if(uses, is);
        REQUIRE(use != uses.end());
        on.user.Activate({"page", "###use" + std::to_string(use - uses.begin())});
        on.user.Settle();
    };
    press([](const data::Use& use) { return use.path == "loot/crate.json"; });
    CHECK(DataOf(on.user).Place() == "loot/crate.json");
    on.Go("loot/kit.json");
    press([](const data::Use& use) { return use.path == "scenes/bare.json"; });
    CHECK_FALSE(on.user.Window().ShowsData());
    CHECK(on.user.Map().Document().Map().id == "bare");
    CHECK(on.user.Map().Chosen() == Ids{803});
    on.user.Window().Show(editor::app::EditorWindow::Part::Data);
    on.Go("items/pack/item.json");
    CHECK(Says("商人  鍛冶屋  品物 2 / アイテム 1 / アイテム")); // a row as the rows name it, not the list
    on.Go("weapons/nailer/weapon.json");
    CHECK(Says("使っている所：1"));
}

TEST_CASE("what is being typed is saved, and given up, with the rest of the record as it was") {
    const auto root = MakeTownWithData("window-record-typing");
    BuildGameWithData(root);
    OnRecord on(root, "loot/crate.json");
    const std::string before = on.Text();
    on.user.Enter(on.At({"pools", "0", "rolls", "##most"}), "7");
    CHECK(on.Holds(R"("rolls":[1,7])"));
    on.user.Tap(KeyCode::Escape);
    CHECK(on.Text() == before);
    CHECK(DataOf(on.user).WhereKept() == KeptIn::File);
    on.user.Enter(on.At({"pools", "0", "rolls", "##most"}), "8");
    on.user.Command(KeyCode::S);
    on.user.Until([&] { return !on.user.Window().Saving(); });
    on.user.Settle();
    CHECK(DataOf(on.user).WhereKept() == KeptIn::File);
    CHECK(ReadFile(ContentFolder(root) / "loot/crate.json").find("[1, 8]") != std::string::npos);
}

TEST_CASE("a problem goes to its row, says there what the game says, and names it as the rows do") {
    const auto root = MakeTownWithData("window-record-problem");
    BuildGameWithData(root, R"([{"path": "loot/crate.json", "member": "pools[0].entries[3].weight", "detail": "d", "message": {"ja": "軽すぎます", "en": "too light"}}, {"path": "loot/crate.json", "member": "pools[0].later", "detail": "of no row"}])");
    OnRecord on(root, "loot/kit.json");
    on.user.Until([&] { return DataOf(on.user).Wrong().size() == 2; });
    on.user.Activate({"bar", "###problems"});
    on.user.Settle();
    CHECK(Says("くじ 1 / 出るもの 4 / 重み"));
    on.user.World().ResourceMut<C::CameraTargetSizes>()->Set(C::kMainTarget, C::TargetSize{{1440, 600}, 1.0F});
    on.user.Activate({"problems", "###data0"});
    on.user.Settle();
    CHECK(DataOf(on.user).Place() == "loot/crate.json");
    CHECK(FindPart("page")->Scroll.y > 0);
    CHECK(HowOften("軽すぎます") == 2); // in the list, and under its row, which is not the weight's
    CHECK(HowOften("くじ 1 / later") == 2); // in the list and on the page
}

TEST_CASE("a reference goes back with what the file had beside it; Enter alone chooses nothing") {
    const auto root = MakeTownWithData("window-record-back");
    OnRecord on(root, "merchants/smith/merchant.json");
    const std::string before = on.Text();
    on.Pick({"offers", "0", "items", "0", "item", "##value"}, "nails");
    REQUIRE(on.Holds(R"([{"item":"nails","count":1},)"));
    on.Press({"offers", "0", "items", "0", "item", "###field.back"});
    CHECK(on.Text() == before);
    on.user.Activate(on.At({"offers", "1", "items", "0", "item", "##value"}));
    on.user.Settle();
    on.user.Tap(KeyCode::Enter);
    on.user.Settle();
    CHECK(on.Text() == before);
}

TEST_CASE("what may be left out comes back with what it depends on, and a row that was no row is changed like any") {
    const auto root = MakeTownWithData("window-record-mended");
    const fs::path file = DescriptionPath(ProjectFolder(root));
    std::string description = ReadFile(file);
    const std::string container = R"({"name": "container", "type": "list")";
    REQUIRE(description.find(container) != std::string::npos);
    description.insert(description.find(container), R"({"name": "ammo", "type": "group", "label": {"ja": "弾薬", "en": "Ammo"}, "optional": true, "when": "stack", "fields": [
          {"name": "caliber", "type": "text", "label": {"ja": "口径", "en": "Caliber"}}]}, )");
    WriteFile(file, description);
    WriteFile(ContentFolder(root) / "loot/kit.json", R"({"version": 1, "id": "kit", "pools": [{"rolls": [1, 1], "entries": [7]}]})");
    OnRecord on(root, "items/nails/item.json");
    const auto ammo = [&] { return on.Holds(R"("ammo":{"caliber":"nail"})"); };
    on.Press({"stack", "###field.take_out"});
    CHECK_FALSE(ammo());
    on.Press({"stack", "###field.back"});
    CHECK(on.Holds("\"stack\":50"));
    CHECK(ammo());
    on.Go("loot/kit.json");
    CHECK(Says("重みに問題があるので、確率を表示できません"));
    on.Press({"pools", "0", "entries", "0", "###field.fill"});
    CHECK(on.Holds(R"({"weight":1,"item":"nailer","rounds":[0,0]})"));
    CHECK_FALSE(Says("重みに問題がある"));
    on.Give({"pools", "0", "entries", "0", "###what"}, "itemnails");
    CHECK(on.Holds(R"({"weight":1,"item":"nails","count":[1,1]})"));
}

TEST_CASE("what a file has wrong is shown where it is and can be mended; what is only looked at stays as it was") {
    const auto root = MakeTownWithData("window-record-wrong");
    WriteFile(ContentFolder(root) / "loot/kit.json", R"({"version": 1, "id": "kit", "pools": [{"rolls": [1.5, 2], "entries": [
        {"weight": 1, "item": "gone"}, {"weight": 1, "item": "nails", "count": [1, 1], "table": "crate"}]}]})");
    const fs::path pack = ContentFolder(root) / "items/pack/item.json";
    std::string stacked = ReadFile(pack);
    stacked.insert(stacked.find("\"container\""), "\"stack\": 5, ");
    WriteFile(pack, stacked);
    const fs::path nails = ContentFolder(root) / "items/nails/item.json";
    std::string unsaid = ReadFile(nails);
    unsaid.replace(unsaid.find("\"釘\""), std::string("\"釘\"").size(), "5");
    WriteFile(nails, unsaid);
    BuildGameWithData(root, R"([{"path": "loot/kit.json", "member": "pools[0].rolls[0]", "detail": "no whole number"}])");
    OnRecord on(root, "loot/kit.json");
    on.user.Activate({"bar", "###problems"});
    on.user.Until([] { return Says("くじ 1 / 引く回数 1"); });
    on.user.Tap(KeyCode::Escape);
    on.user.Settle();

    // Only a reference to what is there can be followed.
    const auto goes = [&](Widget row) {
        Widget go = row;
        go.push_back("###field.go");
        row.push_back("##value");
        on.user.MoveOver(on.At(row));
        const float end = PartOf(on.At(row)).Rect().Max.x;
        while (on.user.Mouse().x < end) {
            if (context->HoveredId == IdOf(on.At(go))) return true;
            on.user.MoveBy(6);
        }
        return false;
    };
    CHECK_FALSE(goes({"pools", "0", "entries", "0", "item"}));
    CHECK_FALSE(goes({"pools", "0", "entries", "0", "weight"}));
    REQUIRE(DataOf(on.user).GoTo(on.path, "pools[0].entries[1].table"));
    on.user.Settle();
    CHECK(goes({"pools", "0", "entries", "1", "item"}));

    const std::string before = on.Text();
    on.Press({"pools", "0", "entries", "1", "##case"});
    CHECK(on.Text() == before);
    on.user.Tap(KeyCode::Escape);
    on.user.Settle();
    on.Press({"pools", "0", "entries", "1", "table", "###field.take_out"});
    CHECK(on.Holds(R"({"weight":1,"item":"nails","count":[1,1]})"));
    on.Press({"pools", "0", "rolls", "###field.fill"});
    CHECK(on.Holds(R"("rolls":[1,1])"));

    on.Go("items/nails/item.json");
    on.Press({"name", "###field.fill"});
    CHECK(on.Holds(R"("name":{"line":"item.nails.name","text":""})"));

    // What the file has beside one item is not another's.
    on.Go("merchants/smith/merchant.json");
    on.Pick({"offers", "0", "items", "1", "item", "##value"}, "nailer");
    on.Pick({"offers", "0", "items", "1", "item", "##value"}, "pack");
    CHECK(on.Holds(R"({"item":"pack","count":1})"));
}

TEST_CASE("a number that is typed and another that is dragged right after are two steps back") {
    const auto root = MakeTownWithData("window-record-two");
    OnRecord on(root, "loot/crate.json");
    on.user.Enter(on.At({"pools", "0", "rolls", "##most"}), "12");
    on.user.MoveOver(on.At({"pools", "0", "rolls", "##least"}));
    on.user.Press(MouseButton::Left);
    on.user.MoveBy(60);
    on.user.MoveBy(60);
    on.user.Release(MouseButton::Left);
    on.user.Settle();
    CHECK_FALSE(on.Holds(R"("rolls":[1,)"));
    on.user.Command(KeyCode::Z);
    CHECK(on.Holds(R"("rolls":[1,12])"));
}

TEST_CASE("a row that is in another's place is not brought back to what that one was; the list is") {
    const auto root = MakeTownWithData("window-record-place");
    OnRecord on(root, "merchants/smith/merchant.json");
    const std::string before = on.Text();
    on.Press({"offers", "0", "###field.remove"});
    on.Press({"offers", "###field.add"});
    const std::string moved = on.Text();
    REQUIRE(moved != before);
    on.Press({"offers", "0", "###field.back"});
    CHECK(on.Text() == moved);
    on.Press({"offers", "###field.back"});
    CHECK(on.Text() == before);
}

TEST_CASE("the rows of what has some are put away and brought back, and change nothing; what is wrong in them is not put away") {
    const auto root = MakeTownWithData("window-record-fold");
    BuildGameWithData(root, "[]");
    OnRecord on(root, "merchants/smith/merchant.json");
    const std::string before = on.Text();
    const Widget first{"offers", "0", "###field.fold"};
    REQUIRE(Says("ネイラー一式"));
    CHECK(Says("品物 2")); // which place of the list a row is, from 1
    on.Press(first);
    CHECK_FALSE(Says("ネイラー一式"));
    CHECK(Says("nailer_kit")); // which one it is
    CHECK(Says("バックパック")); // the next one's rows stay
    on.Press({"offers", "###field.fold"});
    CHECK_FALSE(Says("バックパック"));
    CHECK(Says("nailer_kit, pack"));
    CHECK_FALSE(Says(", nailer_kit"));
    on.Press({"offers", "###field.fold"});
    CHECK_FALSE(Says("ネイラー一式")); // each is as it was left
    CHECK(on.Text() == before);
    CHECK_FALSE(DataOf(on.user).CanUndo());
    on.Press({"offers", "0", "###field.remove"});
    CHECK(Says("バックパック")); // the one that is first now is as it was, too
    on.user.Command(KeyCode::Z);
    on.user.Settle();
    CHECK_FALSE(Says("ネイラー一式"));
    CHECK(on.Text() == before);
    // Another that is given its name, as on the way to a longer one, is not put away with it.
    on.user.Enter(on.At({"offers", "1", "id", "##value"}), "nailer_kit");
    on.user.Settle();
    REQUIRE(on.Text() != before);
    CHECK(Says("バックパック"));
    CHECK_FALSE(Says("ネイラー一式")); // nor is that one brought back
    on.user.Tap(KeyCode::Enter);
    on.Press({"offers", "1", "id", "###field.back"});
    CHECK_FALSE(Says("ネイラー一式"));
    CHECK(Says("バックパック"));
    // Nor one that is given the name of one that was put away and is gone.
    on.Press({"offers", "0", "###field.remove"});
    on.user.Enter(on.At({"offers", "0", "id", "##value"}), "nailer_kit");
    on.user.Settle();
    REQUIRE(on.Holds(R"("id":"nailer_kit")"));
    CHECK(Says("バックパック"));
    on.user.Tap(KeyCode::Enter);
    on.user.Settle();
    CHECK(Says("バックパック"));
    on.Press({"offers", "###field.back"});
    REQUIRE(on.Text() == before);

    // A number, where there is no name.
    on.Go("weapons/nailer/weapon.json");
    on.Press({"rules", "###field.fold"});
    CHECK_FALSE(Says("次に撃てるまで"));
    CHECK(Says("16.125, 0.25\xC2\xA0s"));

    // It opens for what is wrong in it, and stays open until that is mended.
    on.Go("merchants/smith/merchant.json");
    BuildGameWithData(root, R"([{"path": "merchants/smith/merchant.json", "member": "offers[0].name", "detail": "d", "message": {"ja": "この名前は使えません", "en": "no"}}])");
    on.user.Until([&] { return DataOf(on.user).Wrong().size() == 1; });
    on.user.Settle();
    CHECK(Says("ネイラー一式"));
    on.Press(first);
    CHECK(Says("ネイラー一式"));
    on.Press({"offers", "1", "###field.fold"});
    CHECK_FALSE(Says("バックパック"));
}

TEST_CASE("while a name is typed, what is put away stays so and what is not stays shown; four of a list are all said, of five that there are more") {
    const auto root = MakeTownWithData("window-record-fold-typing");
    BuildGameWithData(root, "[]");
    OnRecord on(root, "merchants/smith/merchant.json");
    on.Press({"offers", "1", "###field.fold"});
    REQUIRE((Says("ネイラー一式") && !Says("バックパック")));
    on.user.Enter(on.At({"offers", "0", "id", "##value"}), "another");
    on.user.Settle();
    REQUIRE(on.Holds(R"("id":"another")"));
    CHECK((Says("ネイラー一式") && !Says("バックパック")));
    on.user.Tap(KeyCode::Enter);
    on.user.Settle();
    CHECK((Says("ネイラー一式") && !Says("バックパック")));

    on.Press({"offers", "###field.add"});
    for (const bool isMore : {false, true}) {
        CAPTURE(isMore);
        on.Press({"offers", "###field.add"});
        on.Press({"offers", "###field.fold"});
        REQUIRE(Says("another, pack, "));
        const std::string_view line = SaidFrom("another, pack, ", "\n");
        CHECK((line.find("\xE2\x80\xA6") != std::string_view::npos) == isMore);
        on.Press({"offers", "###field.fold"});
    }
}

TEST_CASE("rows of one case are told apart by their names: each goes back to what it was itself") {
    const auto root = MakeTownWithData("window-record-named-cases");
    const std::string offer = R"("of": {"type": "group", "label": {"ja": "品物", "en": "Offer"}, "fields": [)";
    const fs::path described = DescriptionPath(ProjectFolder(root));
    std::string description = ReadFile(described);
    const std::size_t at = description.find(offer);
    REQUIRE(at != std::string::npos);
    description.replace(at, offer.size(), R"("of": {"type": "one_of", "label": {"ja": "品物", "en": "Offer"}, "cases": [
        {"by": "price", "label": {"ja": "売る", "en": "Sold"}, "fields": [{"name": "price", "type": "integer", "label": {"ja": "値段", "en": "Price"}, "initial": 1}]},
        {"by": "gift", "label": {"ja": "贈る", "en": "Given"}, "fields": [{"name": "gift", "type": "integer", "label": {"ja": "数", "en": "Count"}, "initial": 1}]}], "fields": [)");
    WriteFile(described, description);
    const fs::path smith = ContentFolder(root) / "merchants/smith/merchant.json";
    std::string merchant = ReadFile(smith);
    for (std::size_t place = 0; (place = merchant.find("{\"id\": ", place)) != std::string::npos; place += 2) merchant.insert(place + 1, "\"price\": 7, ");
    WriteFile(smith, merchant);
    OnRecord on(root, "merchants/smith/merchant.json");
    const std::string before = on.Text();
    on.Press({"offers", "0", "###field.fold"}); // the mouse reaches the second one's
    on.user.Enter(on.At({"offers", "1", "price", "##value"}), "9");
    on.user.Tap(KeyCode::Enter);
    on.user.Settle();
    REQUIRE(on.Text() != before);
    on.Press({"offers", "1", "price", "###field.back"});
    CHECK(on.Text() == before);
}

TEST_CASE("the second of two records of one id is changed itself, and not the first") {
    const auto root = MakeTownWithData("window-record-twice");
    const auto loot = ContentFolder(root) / "loot";
    WriteFile(loot / "crate2.json", ReadFile(loot / "crate.json"));
    WriteFile(loot / "loot.json", R"({"version": 1, "tables": ["kit.json", "crate.json", "crate2.json"]})");
    OnRecord on(root, "loot/crate2.json");
    on.user.Enter(on.At({"pools", "0", "rolls", "##most"}), "12");
    on.user.Tap(KeyCode::Enter);
    CHECK(on.Holds(R"("rolls":[1,12])"));
    CHECK(DataOf(on.user).Document().Unkept() == std::vector<std::string>{"loot/crate2.json"});
}

TEST_CASE("the button takes back what is being typed into a record, and Escape a number that is dragged") {
    const auto root = MakeTownWithData("window-record-undo");
    OnRecord on(root, "loot/crate.json");
    const std::string before = on.Text();
    const Widget most{"pools", "0", "rolls", "##most"};
    on.user.Enter(on.At(most), "9");
    REQUIRE(on.Text() != before);
    on.user.MoveOver({"bar", "###window.undo"});
    on.user.Press(MouseButton::Left);
    on.user.Release(MouseButton::Left);
    CHECK(on.Text() == before);
    on.user.MoveOver(on.At(most));
    on.user.Press(MouseButton::Left);
    on.user.MoveBy(60);
    on.user.MoveBy(60);
    CHECK(on.Text() != before);
    on.user.Tap(KeyCode::Escape);
    CHECK(on.Text() == before);
    on.user.MoveBy(60);
    on.user.Release(MouseButton::Left);
    CHECK(on.Text() == before);
    CHECK_FALSE(DataOf(on.user).CanUndo());
}

TEST_CASE("another record is shown from its top") {
    const auto root = MakeTownWithData("window-record-top");
    OnRecord on(root, "merchants/smith/merchant.json");
    on.user.World().ResourceMut<C::CameraTargetSizes>()->Set(C::kMainTarget, C::TargetSize{{1440, 420}, 1.0F});
    on.user.MoveOver(on.At({"name", "##value"}));
    for (int i = 0; i < 5; ++i) on.user.Wheel(-3);
    REQUIRE(FindPart("page")->Scroll.y > 0);
    on.Go("loot/crate.json");
    REQUIRE(FindPart("page")->ScrollMax.y > 0);
    CHECK(FindPart("page")->Scroll.y == 0);
}

TEST_CASE("what a map's things need is as the data has it now, and one of several without a field is given none") {
    const auto root = MakeTownWithData("window-record-map");
    const fs::path file = DescriptionPath(ProjectFolder(root));
    std::string description = ReadFile(file);
    const std::string raw = R"({"name": "content", "type": "raw", "label": {"ja": "中身", "en": "Contents"}})";
    const std::string example = ReadFile(kContract / "data/description.json");
    const std::size_t from = example.find(R"({"name": "content", "type": "one_of")");
    const std::string end = "\n        ]}";
    REQUIRE(description.find(raw) != std::string::npos);
    description.replace(description.find(raw), raw.size(), example.substr(from, example.find(end, from) + end.size() - from));
    WriteFile(file, description);
    std::string scene = ReadFile(ContentFolder(root) / kPath);
    scene.insert(scene.find("{\"id\": 804,"), R"({"id": 201, "set": "pickups", "data": {"at": [12.0, 1.0, 9.0], "yaw": 0.0, "content": {"item": "nailer", "rounds": 5}, "respawn": {"seconds": 5}}},
    {"id": 202, "set": "pickups", "data": {"at": [12.0, 1.0, 12.0], "yaw": 0.0, "content": {"item": "nails", "count": 60}, "respawn": {"seconds": 5}}},
    )");
    WriteFile(ContentFolder(root) / kPath, scene);
    OnRecord on(root, "items/nailer/item.json");
    on.user.Window().Show(editor::app::EditorWindow::Part::Maps);
    on.user.Map().Choose({201, 202});
    on.user.Settle();
    REQUIRE(on.user.Map().Wrong().empty());
    on.user.Enter({"properties", "201", "content", "rounds", "##value"}, "7");
    on.user.Tap(KeyCode::Enter);
    CHECK(Data(on.user, 201).find(R"({"item":"nailer","rounds":7})") != std::string::npos);
    CHECK(Data(on.user, 202).find(R"({"item":"nails","count":60})") != std::string::npos);
    on.user.Map().Choose({201});
    on.user.Settle();
    on.user.Activate({"properties", "201", "content", "item", "##value"});
    on.user.Activate({"##Combo_00", "###nails"});
    on.user.Settle();
    CHECK(Data(on.user, 201).find(R"({"item":"nails","count":1})") != std::string::npos);
    CHECK(on.user.Map().Wrong().empty());
    on.user.Command(KeyCode::Z);
    on.user.Settle();
    // Without its weapon it has no rounds.
    on.user.Window().Show(editor::app::EditorWindow::Part::Data);
    on.user.Settle();
    on.Press({"weapon", "###field.take_out"});
    REQUIRE(on.user.Map().Wrong().size() == 1);
    CHECK(on.user.Map().Wrong().front().member == "content.rounds");
}

TEST_CASE("a chance is typed and the others make room as they were to each other; that is said, and one alone can pay for it") {
    const auto root = MakeTownWithData("window-chance");
    OnRecord on(root, "loot/crate.json");
    const std::string before = on.Text();
    const Widget nails{"pools", "0", "entries", "0", "##chance"};
    CHECK(Says("{ 60% }"));
    CHECK_FALSE(Says("元 "));
    CHECK_FALSE(Says("黒い線は変える前"));
    on.user.Enter(on.At(nails), "80");
    on.user.Tap(KeyCode::Enter);
    on.user.Settle();
    CHECK(on.Holds(R"([{"weight":160,"item":"nails","count":[10,40]},{"weight":15,)"));
    CHECK(on.Chances()[3] == doctest::Approx(0.1));
    for (const char* const says : {"{ 80% }", "{ 7.5% }", "{ 2.5% }", "{ 10% }", "元 60%", "元 15%", "元 5%", "元 20%", "黒い線は変える前。合計はいつも 100%"}) CHECK(Says(says));
    CHECK(Says("ほかの 3 個が、元の比率のまま合計 20% 減りました"));
    // It has just as much as is needed, and none would be left.
    CHECK(Says("「何も出ない」は 20% しかなく、足りません"));
    on.user.Activate({"gave", "###payer"});
    CHECK(on.Chances()[0] == doctest::Approx(0.8));
    CHECK(on.Chances()[1] == doctest::Approx(0.075));

    on.user.Enter(on.At(nails), "70");
    on.user.Tap(KeyCode::Enter);
    on.user.Settle();
    // Of this change, not of all since the file.
    CHECK(Says("ほかの 3 個が、元の比率のまま合計 10% 増えました"));
    on.user.Command(KeyCode::Z);
    on.user.Settle();
    CHECK_FALSE(Says("元の比率のまま")); // it is said of the last change alone
    on.user.Command(KeyCode::Z);
    on.user.Settle();
    CHECK(on.Text() == before);
    CHECK_FALSE(Says("元の比率のまま"));

    on.user.Enter(on.At(nails), "70");
    on.user.Tap(KeyCode::Enter);
    on.user.Settle();
    CHECK_FALSE(Says("足りません"));
    on.user.Activate({"gave", "###payer"});
    on.user.Settle();
    CHECK(on.Chances() == std::vector<double>{0.7, 0.15, 0.05, 0.1});
    CHECK_FALSE(Says("元の比率のまま"));
    on.user.Command(KeyCode::Z); // in place of the change, not after it
    CHECK(on.Text() == before);

    on.user.Enter(on.At(nails), "50");
    on.user.Tap(KeyCode::Enter);
    on.user.Settle();
    CHECK(Says("「何も出ない」だけを増やす"));
    on.user.Activate({"gave", "###payer"});
    CHECK(on.Chances() == std::vector<double>{0.5, 0.15, 0.05, 0.3});
    // One that gives nothing cannot pay for itself.
    on.user.Enter(on.At({"pools", "0", "entries", "3", "##chance"}), "50");
    on.user.Tap(KeyCode::Enter);
    on.user.Settle();
    CHECK(Says("ほかの 3 個が"));
    CHECK_FALSE(Says("だけを減らす"));
}

TEST_CASE("a chance that cannot be is said under its row, and what was typed on the way to it is not kept") {
    const auto root = MakeTownWithData("window-chance-refused");
    WriteFile(ContentFolder(root) / "loot/kit.json", R"({"version": 1, "id": "kit", "pools": [
        {"rolls": [1, 1], "entries": [{"weight": 1000000, "item": "nailer", "rounds": [1, 1]}, {"weight": 999999, "nothing": true}]},
        {"rolls": [1, 1], "entries": [{"weight": 7, "nothing": true}]}]})");
    OnRecord on(root, "loot/crate.json");
    const std::string before = on.Text();
    const auto type = [&](const std::string& text) {
        on.user.Enter(on.At({"pools", "0", "entries", "0", "##chance"}), text);
        on.user.Tap(KeyCode::Enter);
        on.user.Settle();
    };
    type("0");
    CHECK(Says("0% にはできません。出ないようにするなら × で外してください"));
    CHECK_FALSE(DataOf(on.user).CanUndo());
    type("100"); // 1 and 10 come before it
    CHECK(Says("100% にはできません。ほかのものを × で外してください"));
    CHECK_FALSE(Says("0% にはできません。出ない"));
    CHECK_FALSE(Says("変更できませんでした"));
    CHECK(on.Text() == before);
    CHECK_FALSE(DataOf(on.user).CanUndo());
    type("61");
    CHECK_FALSE(Says("にはできません"));
    CHECK(Says("{ 61% }"));
    on.user.Enter(on.At({"pools", "0", "entries", "0", "##chance"}), "0");
    CHECK(Says("0% にはできません"));
    on.user.Tap(KeyCode::Escape);
    on.user.Settle();
    CHECK_FALSE(Says("にはできません"));
    CHECK(Says("{ 61% }"));
    type("1e-320");
    CHECK(Says("この確率にすると、重みが大きくなりすぎます"));
    type("0");
    on.Go("loot/kit.json");
    CHECK_FALSE(Says("にはできません"));
    type("99.5");
    CHECK(Says("この確率にすると、重みが大きくなりすぎます"));
    CHECK_FALSE(DataOf(on.user).CanUndo());
    // One alone has all of it, whatever its weight.
    CHECK(Says("{ 100% }"));
    on.user.MoveOver(on.At({"pools", "1", "entries", "0", "##chance"}));
    on.user.Press(MouseButton::Left);
    CHECK(context->ActiveId != IdOf(on.At({"pools", "1", "entries", "0", "##chance"})));
    on.user.Release(MouseButton::Left);
}

TEST_CASE("each row goes back to the chance it had in the file, wherever it is by now") {
    const auto root = MakeTownWithData("window-chance-back");
    OnRecord on(root, "loot/crate.json");
    on.Give({"pools", "0", "entries", "###field.add"}, "itemnailer");
    CHECK(Says("新規"));
    CHECK(Says("{ 54% }"));
    CHECK(Says("{ 10% }"));
    for (const char* const says : {"元 60%", "元 15%", "元 5%", "元 20%"}) CHECK(HowOften(says) == 1);
    // Their weights are others by now: it is the chance that comes back.
    on.Press({"pools", "0", "entries", "1", "###field.back"});
    CHECK(on.Chances()[1] == doctest::Approx(0.15).epsilon(2e-3));
    CHECK(on.Chances()[0] / on.Chances()[2] == doctest::Approx(12));
    CHECK_FALSE(Says("元 15%"));
    CHECK(Says("元 60%"));
    // The first goes, and the others are still themselves.
    on.Press({"pools", "0", "entries", "0", "###field.remove"});
    CHECK_FALSE(Says("元 60%"));
    CHECK(HowOften("元 ") == 3);
    CHECK(HowOften("新規") == 1);
    on.Press({"pools", "0", "entries", "2", "###field.back"});
    CHECK(on.Chances()[2] == doctest::Approx(0.2).epsilon(3e-3));
    // A new record has nothing it was.
    CopyCrate(on.user, "inn");
    on.Go("loot/inn.json");
    on.user.Enter(on.At({"pools", "0", "entries", "0", "##chance"}), "50");
    on.user.Tap(KeyCode::Enter);
    on.user.Settle();
    CHECK_FALSE(Says("元 "));
    CHECK_FALSE(Says("新規"));
    CHECK(Says("元の比率のまま"));
}

TEST_CASE("a chance is dragged in one step; near its ends a chance is said finer") {
    const auto root = MakeTownWithData("window-chance-drag");
    WriteFile(ContentFolder(root) / "loot/kit.json", R"({"version": 1, "id": "kit", "pools": [{"rolls": [1, 1], "entries": [
        {"weight": 4, "item": "nailer", "rounds": [1, 1]}, {"weight": 25, "item": "pack"}, {"weight": 9971, "nothing": true}]}]})");
    OnRecord on(root, "loot/crate.json");
    const std::string before = on.Text();
    on.user.MoveOver(on.At({"pools", "0", "entries", "1", "##chance"}));
    on.user.Press(MouseButton::Left);
    on.user.MoveBy(40);
    on.user.MoveBy(60);
    const double dragged = on.Chances()[1];
    CHECK(dragged > 0.2);
    CHECK(Says("元の比率のまま合計")); // while it is dragged too
    on.user.Release(MouseButton::Left);
    on.user.Settle();
    CHECK(on.Chances()[0] / on.Chances()[2] == doctest::Approx(12));
    on.user.Command(KeyCode::Z);
    CHECK(on.Text() == before);
    CHECK_FALSE(DataOf(on.user).CanUndo());
    on.Go("loot/kit.json");
    for (const char* const says : {"{ 0.04% }", "{ 0.25% }", "{ 99.71% }"}) CHECK(Says(says));
}

TEST_CASE("the weights are shown when they are asked for, and go back as weights") {
    const auto root = MakeTownWithData("window-weights");
    WriteFile(ContentFolder(root) / "loot/kit.json", R"({"version": 1, "id": "kit", "pools": [{"rolls": [1, 1], "entries": [
        {"weight": 2494, "item": "pack"}, {"weight": 7506, "nothing": true}]}]})");
    OnRecord on(root, "loot/crate.json");
    const std::string before = on.Text();
    CHECK(Says("1 回引くと出る確率"));
    on.Press({"pools", "0", "entries", "###weights"});
    CHECK_FALSE(Says("1 回引くと出る確率"));
    CHECK(Says("{ 60 }"));
    on.user.Enter(on.At({"pools", "0", "entries", "0", "##weight"}), "20");
    on.user.Tap(KeyCode::Enter);
    on.user.Settle();
    CHECK(on.Holds(R"([{"weight":20,"item":"nails")"));
    CHECK(HowOften("元 ") == 1); // the others' weights are what they were
    CHECK(Says("元 60"));
    CHECK_FALSE(Says("元の比率のまま")); // they gave nothing
    on.Press({"pools", "0", "entries", "0", "###field.back"});
    CHECK(on.Text() == before);
    // One that is none on the way to one that is, is typed on.
    on.user.Enter(on.At({"pools", "0", "entries", "0", "##weight"}), "05");
    on.user.Tap(KeyCode::Enter);
    on.user.Settle();
    CHECK(on.Holds(R"([{"weight":5,"item":"nails")"));
    on.user.Command(KeyCode::Z);
    CHECK(on.Text() == before);
    on.Press({"pools", "0", "entries", "###weights"});
    CHECK(Says("{ 60% }"));
    // A chance that whole weights cannot bring back nearer is the one it was, though it is said as another.
    on.Go("loot/kit.json");
    on.Press({"pools", "0", "entries", "###weights"});
    on.user.Enter(on.At({"pools", "0", "entries", "0", "##weight"}), "2496");
    on.user.Tap(KeyCode::Enter);
    on.user.Settle();
    CHECK(Says("元 2494"));
    on.Press({"pools", "0", "entries", "###weights"});
    CHECK(Says("{ 25% }"));
    CHECK_FALSE(Says("元 "));
}

TEST_CASE("what a row gives is in one line; what its file has wrong is under it, all of it") {
    const auto root = MakeTownWithData("window-rows");
    WriteFile(ContentFolder(root) / "loot/kit.json", R"({"version": 1, "id": "kit", "pools": [{"rolls": [1, 1], "entries": [
        {"weight": 1, "item": "nailer"}, {"weight": 1, "item": 51733}, {"weight": 1, "item": "pack", "cuont": 3}, {"weight": 1, "item": "nails", "count": 7}]}]})");
    OnRecord on(root, "loot/crate.json");
    const auto entry = [&](const std::string& row, const Widget& part) {
        Widget widget{"pools", "0", "entries", row};
        widget.insert(widget.end(), part.begin(), part.end());
        return on.At(widget);
    };
    const auto isInLine = [&](const std::string& row, const Widget& part) {
        on.user.MoveOver(entry(row, {"##chance"}));
        const float line = on.user.Mouse().y;
        on.user.MoveOver(entry(row, part));
        return std::abs(on.user.Mouse().y - line) < 14;
    };
    const auto goes = [&](const std::string& row) {
        on.user.MoveOver(entry(row, {"###what"}));
        on.user.MoveBy(0, 8); // from its upper edge, which is above the button's
        for (int i = 0; i < 100; ++i) {
            if (context->HoveredId == IdOf(entry(row, {"###field.go"}))) return true;
            on.user.MoveBy(4);
        }
        return false;
    };
    CHECK(HowOften("個数") == 1);
    CHECK(isInLine("0", {"count", "##least"}));
    CHECK(goes("0"));
    CHECK_FALSE(goes("3")); // nothing
    // Which one was changed is seen, and what cannot be is said once.
    on.user.Enter(entry("0", {"##chance"}), "50");
    on.user.Tap(KeyCode::Enter);
    on.user.Settle();
    CHECK(Has(IM_COL32(157, 184, 223, 255))); // the other bars
    on.user.Enter(entry("0", {"##chance"}), "0");
    CHECK(HowOften("0% にはできません") == 1);
    on.user.Tap(KeyCode::Escape);
    on.Press({"pools", "0", "entries", "1", "###field.go"});
    CHECK(DataOf(on.user).Place() == "loot/kit.json");

    on.path = "loot/kit.json";
    CHECK(Says("弾"));
    CHECK_FALSE(isInLine("0", {"rounds", "###field.fill"}));
    CHECK(Says("51733"));
    CHECK(Says("cuont"));
    on.user.Wheel(-30); // to the last
    on.user.Settle();
    CHECK_FALSE(isInLine("3", {"count", "###field.fill"}));
    on.Press({"pools", "0", "entries", "3", "count", "###field.fill"});
    CHECK(on.Holds(R"({"weight":1,"item":"nails","count":[1,1]})"));
    CHECK(isInLine("3", {"count", "##least"}));
}

TEST_CASE("a weight that is wrong is mended where it is, digit by digit") {
    const auto root = MakeTownWithData("window-weight-wrong");
    WriteFile(ContentFolder(root) / "loot/kit.json", R"({"version": 1, "id": "kit", "pools": [{"rolls": [1, 1], "entries": [
        {"weight": 0, "item": "nailer", "rounds": [1, 1]}, {"weight": 65, "nothing": true}]}]})");
    OnRecord on(root, "loot/kit.json");
    CHECK(Says("重みを直してください"));
    on.Press({"pools", "0", "entries", "###field.add"}); // there is no room to make among them
    CHECK(context->OpenPopupStack.Size == 0);
    on.user.Enter(on.At({"pools", "0", "entries", "0", "##weight"}), "35");
    on.user.Tap(KeyCode::Enter);
    on.user.Settle();
    CHECK(on.Chances() == std::vector<double>{0.35, 0.65});
    CHECK_FALSE(Says("重みを直してください"));
    on.Press({"pools", "0", "entries", "###weights"});
    CHECK(Says("{ 35% }"));
}

TEST_CASE("the records of a kind are side by side with all their numbers, changed there and taken back there") {
    const auto root = MakeTownWithData("window-table");
    const fs::path nailer = ContentFolder(root) / "weapons/nailer/weapon.json";
    std::string written = ReadFile(nailer);
    written.replace(written.find("0.25"), 4, "0.16666666666666666");
    WriteFile(nailer, written);
    BuildGameWithData(root);
    const fs::path answer = Workspace(Utf8(root / "user"), "object_fps_pvp", Need(OpenProject(ProjectFolder(root))).folder, Utf8(ContentFolder(root))).Folder() + "/given_answer.json";
    std::string answered = ReadFile(answer);
    answered.insert(answered.find("\"loot/crate.json\""), "\"weapons/nailer/weapon.json\", \"weapons/hands/weapon.json\", ");
    WriteFile(answer, answered);
    OnRecord on(root, "weapons/weapons.json");
    data::gui::DataWindow& data = DataOf(on.user);
    const std::string kNailer = "weapons/nailer/weapon.json";
    const std::string kHands = "weapons/hands/weapon.json";
    const auto cell = [](const std::string& path, const std::string& member, const std::string& what = "##value") { return Widget{"page", "weapons", "records", path, member, what}; };
    const auto text = [&](const std::string& path) { return data.Document().All().EntryAt(path)->content->Text(); };
    const std::string before = text(kNailer);
    for (const char* const says : {"名前", "ダメージ", "弾数", "ネイラー", "{ 16.125 }", "{ 0.167 }", "{ 10 }", "いいえ"}) CHECK(Says(says));
    CHECK(HowOften("\xE2\x80\x94") == 2); // the hands have no magazine, which is said
    CHECK_FALSE(Says("口径")); // no number
    CHECK_FALSE(data.CanUndo());

    // It is in full where it is typed, and left as it is written when nothing is.
    on.user.MoveOver(cell(kNailer, "rules.cooldown_seconds"));
    on.user.Click();
    on.user.Press(MouseButton::Left, true);
    on.user.Release(MouseButton::Left);
    CHECK(Says("0.1666666667"));
    on.user.Tap(KeyCode::Enter);
    CHECK_FALSE(data.CanUndo());

    on.user.Enter(cell(kNailer, "rules.shot_damage"), "24");
    on.user.Tap(KeyCode::Enter);
    on.user.Settle();
    CHECK(Says("{ 24 }"));
    CHECK(Says("元 16.125"));
    on.user.Activate(cell(kHands, "rules.automatic", "###value"));
    on.user.Settle();
    CHECK(text(kHands).find("\"automatic\":true") != std::string::npos);
    CHECK(Says("元 いいえ"));
    on.user.Command(KeyCode::Z); // the last first, whichever record's it is
    CHECK(text(kHands).find("\"automatic\":false") != std::string::npos);
    CHECK(text(kNailer) != before);
    on.user.Command(KeyCode::Z);
    CHECK(text(kNailer) == before);
    CHECK_FALSE(data.CanUndo());
    CHECK(data.Place() == "weapons/weapons.json");
    on.user.Command(KeyCode::Y);
    CHECK(text(kNailer).find("\"shot_damage\":24") != std::string::npos);
    CHECK(text(kHands).find("\"automatic\":false") != std::string::npos);
    on.user.Command(KeyCode::Y);
    CHECK_FALSE(data.CanRedo());
    on.user.Command(KeyCode::Z);

    // What was changed on its own page since is taken back there.
    on.Go(kNailer);
    on.user.Enter(on.At({"rules", "magazine", "capacity", "##value"}), "12");
    on.user.Tap(KeyCode::Enter);
    on.Go("weapons/weapons.json");
    CHECK_FALSE(data.CanUndo());
    on.Go(kNailer);
    on.user.Command(KeyCode::Z);
    on.Go("weapons/weapons.json");
    CHECK(data.CanUndo());

    on.user.Command(KeyCode::S);
    on.user.Until([&] { return !on.user.Window().Saving(); });
    on.user.Settle();
    CHECK(data.WhereKept() == KeptIn::File);
    const std::string saved = ReadFile(nailer);
    CHECK(saved.find("\"shot_damage\": 24") != std::string::npos);
    CHECK(saved.find("\"cooldown_seconds\": 0.16666666666666666") != std::string::npos);
    CHECK_FALSE(Says("元 "));

}

TEST_CASE("in the table one cell is left for another at once, and a new step ends what could be brought again") {
    const auto root = MakeTownWithData("window-table-steps");
    OnRecord on(root, "weapons/weapons.json");
    data::gui::DataWindow& data = DataOf(on.user);
    const auto damage = [](const std::string& path) { return Widget{"page", "weapons", "records", path, "rules.shot_damage", "##value"}; };
    const auto text = [&](const std::string& path) { return data.Document().All().EntryAt(path)->content->Text(); };
    const std::string kNailer = "weapons/nailer/weapon.json";
    const std::string kHands = "weapons/hands/weapon.json";
    const std::string nailer = text(kNailer);
    const std::string hands = text(kHands);
    CHECK(HowOften("nailer") == 1); // what tells it from another of its name
    CHECK_FALSE(IsAnyBold());
    on.user.Enter(damage(kNailer), "24");
    on.user.Enter(damage(kHands), "7");
    on.user.Tap(KeyCode::Escape);
    on.user.Settle();
    CHECK(text(kNailer).find("\"shot_damage\":24") != std::string::npos);
    CHECK(text(kHands) == hands);
    CHECK(HowOften("未保存") == 2); // of the data, and under its name
    CHECK(IsAnyBold());

    on.user.Command(KeyCode::Z);
    CHECK(text(kNailer) == nailer);
    CHECK(data.CanRedo());
    on.user.Enter(damage(kHands), "7");
    on.user.Tap(KeyCode::Enter);
    on.user.Settle();
    CHECK_FALSE(data.CanRedo()); // whichever record's it was
    on.user.Command(KeyCode::Z);
    CHECK(text(kHands) == hands);
    CHECK_FALSE(data.CanUndo());
}

TEST_CASE("a click on a column's name sorts by it, the largest first; a row that is changed stays until that ends") {
    const auto root = MakeTownWithData("window-table-sorted");
    OnRecord on(root, "weapons/weapons.json");
    const auto header = [](const std::string& member) { return Widget{"page", "weapons", "records", member, "###header"}; };
    const auto damage = [](const std::string& path) { return Widget{"page", "weapons", "records", path, "rules.shot_damage", "##value"}; };
    const auto order = [&] {
        const std::size_t nailer = said.rfind("ネイラー");
        const std::size_t hands = said.rfind("hands");
        REQUIRE((nailer != std::string::npos && hands != std::string::npos));
        return nailer < hands ? "nailer first" : "hands first";
    };
    const auto click = [&](const Widget& widget, const MouseButton button = MouseButton::Left) {
        on.user.MoveOver(widget);
        on.user.Press(button);
        on.user.Release(button);
        on.user.Settle();
    };
    CHECK(order() == std::string("nailer first")); // as the index has them
    click(header("rules.shot_damage"));
    CHECK(order() == std::string("nailer first"));
    click(header("rules.shot_damage"));
    CHECK(order() == std::string("hands first"));
    click(header("rules.shot_damage"));
    CHECK(order() == std::string("nailer first"));
    // One without the value is last either way.
    click(header("rules.magazine.capacity"));
    CHECK(order() == std::string("nailer first"));
    click(header("rules.magazine.capacity"));
    CHECK(order() == std::string("nailer first"));
    click(header("rules.shot_damage"));
    REQUIRE(order() == std::string("nailer first"));
    on.user.Enter(damage("weapons/hands/weapon.json"), "99");
    CHECK(DataOf(on.user).Document().All().EntryAt("weapons/hands/weapon.json")->content->Text().find("\"shot_damage\":99") != std::string::npos);
    CHECK(order() == std::string("nailer first"));
    on.user.Tap(KeyCode::Enter);
    on.user.Settle();
    CHECK(order() == std::string("hands first"));
    CHECK_FALSE(DataOf(on.user).Document().Changed().empty());
    CHECK(DataOf(on.user).Document().Changed().size() == 1); // the index is as it was

    CHECK(Says("連射"));
    click(header("rules.shot_damage"), MouseButton::Right);
    REQUIRE(context->OpenPopupStack.Size == 1);
    on.user.Activate({context->OpenPopupStack[0].Window->Name, "###rules.automatic"});
    on.user.Settle();
    on.user.MoveBy(-60); // beside what is chosen from
    on.user.Click();
    on.user.Settle();
    CHECK(context->OpenPopupStack.Size == 0);
    CHECK_FALSE(Says("連射"));
    CHECK(Says("ダメージ"));
}

TEST_CASE("how the table is sorted and which columns it shows is as it was when the editor is opened again") {
    const auto root = MakeTownWithData("window-table-kept");
    {
        OnRecord on(root, "weapons/weapons.json");
        CHECK(said.rfind("ネイラー") < said.rfind("hands"));
        CHECK_FALSE(Says("hands/weapon.json")); // no more than tells it from the others
        const Widget damage{"page", "weapons", "records", "rules.shot_damage", "###header"};
        for (int i = 0; i < 2; ++i) {
            on.user.MoveOver(damage);
            on.user.Click();
            on.user.Settle();
        }
        CHECK(said.rfind("hands") < said.rfind("ネイラー"));
        on.user.Press(MouseButton::Right);
        on.user.Release(MouseButton::Right);
        on.user.Settle();
        REQUIRE(context->OpenPopupStack.Size == 1);
        on.user.Activate({context->OpenPopupStack[0].Window->Name, "###rules.automatic"});
        on.user.Settle();
    }
    OnRecord on(root, "weapons/weapons.json");
    CHECK(said.rfind("hands") < said.rfind("ネイラー"));
    CHECK_FALSE(Says("連射"));
}

TEST_CASE("the table is the same for every kind that has a number; a kind without one lists its names") {
    const auto root = MakeTownWithData("window-table-kinds");
    WriteFile(ContentFolder(root) / "items/nails/item.json", [&] {
        std::string text = ReadFile(ContentFolder(root) / "items/nails/item.json");
        return text.replace(text.find("50"), 2, "0");
    }());
    OnRecord on(root, "items/items.json");
    CHECK(Says("重ね")); // goes on in the next line
    CHECK(Says("は、その一件にない項目です"));
    CHECK(Says("列の名前を右クリック"));
    on.user.MoveOver({"page", "items", "records", "items/nails/item.json", "stack", "##value"});
    CHECK(std::ranges::any_of(Drawn(Gui::color::kError), [&](const ImVec2 one) { return std::abs(one.y - on.user.Mouse().y) < 12; })); // none is too few
    on.user.Activate({"page", "items", "records", "items/pack/item.json", "###go"});
    on.user.Settle();
    CHECK(DataOf(on.user).Place() == "items/pack/item.json");
    CHECK_FALSE(Says("列の名前を右クリック"));
    on.Go("loot/loot.json");
    CHECK_FALSE(Says("列の名前を右クリック"));
    CHECK(Says("kit"));
    on.user.Activate({"page", "records", "###loot/kit.json"});
    on.user.Settle();
    CHECK(DataOf(on.user).Place() == "loot/kit.json");
    on.Go("loot/kit.json");
    CHECK(Says("確率をドラッグ・ダブルクリック"));
}

TEST_CASE("in the table a name and what is under it are whole, a column's name ends where its numbers do, and a file that cannot be read has no numbers") {
    const auto root = MakeTownWithData("window-table-drawn");
    WriteFile(ContentFolder(root) / "items/nailer/item.json", "{");
    OnRecord on(root, "items/nails/item.json");
    on.user.Activate({"page", "###copy"});
    on.user.Settle();
    on.user.Command(KeyCode::A);
    on.user.Type("nails_of_another_kind");
    on.user.Tap(KeyCode::Enter);
    on.user.Settle();
    on.Go("items/items.json");
    CHECK(HowOften("{ 50 }") == 2);
    CHECK_FALSE(Says("元 ")); // it was nothing before
    const ImGuiTable* table = nullptr;
    for (int i = 0; i < context->Tables.GetMapSize(); ++i) {
        const ImGuiTable* const one = context->Tables.TryGetMapData(i);
        if (one != nullptr && one->LastFrameActive >= context->FrameCount - 1 && (one->Flags & ImGuiTableFlags_Sortable) != 0) table = one;
    }
    REQUIRE(table != nullptr);
    const std::vector<ImRect> letters = LettersIn(*table->InnerWindow);
    const ImGuiTableColumn& name = table->Columns[0];
    for (const ImRect& one : letters) {
        if (one.Min.x < name.WorkMaxX) CHECK(one.Max.x <= name.WorkMaxX + 1);
    }
    const auto stack = std::ranges::find_if(table->Columns, [&](const ImGuiTableColumn& one) { return std::string_view(ImGui::TableGetColumnName(table, static_cast<int>(&one - table->Columns.Data))).starts_with("重ねられる数"); });
    REQUIRE(stack != table->Columns.DataEnd);
    const float under = table->InnerWindow->InnerRect.Min.y + context->FontSize * 2 + 6;
    ImRect head{FLT_MAX, FLT_MAX, -FLT_MAX, -FLT_MAX};
    ImRect numbers = head;
    for (const ImRect& one : letters) {
        if (one.Min.x < stack->WorkMinX - 1 || one.Max.x > stack->WorkMaxX + 1) continue;
        (one.Min.y < under ? head : numbers).Add(one);
    }
    CHECK(head.GetHeight() > context->FontSize); // two lines
    CHECK(std::abs(head.Max.x - numbers.Max.x) < 3);
}

// ---- the assets' workspace

namespace {

const std::string kHeldFolder = "weapons/bow/held";
const std::string kSheet = "weapons/bow/held/pictures/Sheet.png";
const std::string kSheetOfAxe = "weapons/axe/held/pictures/Sheet.png";

// The town and its data with two models, whose pictures are the same, and a sound that a record names.
fs::path MakeTownWithAssets(const std::string& name) {
    const auto root = MakeTownWithData(name);
    const auto content = ContentFolder(root);
    AddSounds(DescriptionPath(ProjectFolder(root)), content);
    WriteFile(content / kSounds, PlayedText(R"({"clip": "example.audio.click", "volume": 1.0, "group": "effects"})"));
    WriteFile(content / "audio/click.wav", WavOf(kLoud));
    for (const std::string owner : {"bow", "axe"}) {
        WriteFile(content / ("weapons/" + owner + "/held/models/Held.fbx"), Fbx("../pictures/Sheet.png"));
        WriteFile(content / ("weapons/" + owner + "/held/pictures/Sheet.png"), Png(4, 2, 'a'));
    }
    std::string catalog = ReadFile(content / "asset_catalog.json");
    const std::string first = "\"assets\": [";
    WriteFile(content / "asset_catalog.json", catalog.insert(catalog.find(first) + first.size(), R"(
        {"id": "example.audio.click", "type": "sound", "path": "audio/click.wav"},
        {"id": "example.played", "type": "text", "path": "audio/played.json"},
        {"id": "example.model.bow", "type": "model", "path": "weapons/bow/held/models/Held.fbx"},
        {"id": "example.model.axe", "type": "model", "path": "weapons/axe/held/models/Held.fbx"},
        {"id": "example.picture.bow.sheet", "type": "image", "path": "weapons/bow/held/pictures/Sheet.png"},
        {"id": "example.picture.axe.sheet", "type": "image", "path": "weapons/axe/held/pictures/Sheet.png"}, )"));
    return root;
}

// The bow has two clips of two seconds, one that the game fires with, and a sound a second after the other's start.
fs::path MakeTownWithClips(const std::string& name) {
    const auto root = MakeTownWithAssets(name);
    const auto content = ContentFolder(root);
    WriteFile(content / kHeldFolder / "clips/Load.fbx", FbxClip("Load", "Face", 2));
    WriteFile(content / kHeldFolder / "clips/Fire.fbx", FbxClip("Fire", "Face", 2));
    WriteFile(content / kHeldFolder / "bow_held.json", R"({"events": "example.events.bow", "event_sounds": "example.sounds.bow", "clips": {"Shoot": "example.clip.bow.fire"}})");
    WriteFile(content / kHeldFolder / "events.json", R"({"schema": "gyo.anim_events", "version": 2, "clips": [
        {"model_asset_id": "example.clip.bow.load", "clip": "Load", "events": [{"seconds": 1.0, "event": "load"}, {"seconds": 1.5, "event": "of_the_file"}]}]})");
    WriteFile(content / kHeldFolder / "sounds.json", R"({"schema": "gyo.event_sounds", "version": 2, "animation_events_asset_id": "example.events.bow", "events": {
        "load": {"sound_asset_id": "example.audio.click", "sync_seconds": 0.0, "gain": 0.5, "group": "effects"},
        "fire": {"sound_asset_id": "example.audio.click", "sync_seconds": 0.0, "gain": 1.0, "group": "effects"}}})");
    std::string catalog = ReadFile(content / "asset_catalog.json");
    const std::string first = "\"assets\": [";
    WriteFile(content / "asset_catalog.json", catalog.insert(catalog.find(first) + first.size(), R"(
        {"id": "example.clip.bow.load", "type": "model", "path": "weapons/bow/held/clips/Load.fbx"},
        {"id": "example.clip.bow.fire", "type": "model", "path": "weapons/bow/held/clips/Fire.fbx"},
        {"id": "example.held.bow", "type": "text", "path": "weapons/bow/held/bow_held.json"},
        {"id": "example.events.bow", "type": "text", "path": "weapons/bow/held/events.json"},
        {"id": "example.sounds.bow", "type": "text", "path": "weapons/bow/held/sounds.json"}, )"));
    return root;
}

// The game says that it does not read what it reads only when it plays.
void ReadsWhenItPlays(const fs::path& root) {
    const fs::path given = WaitOf(root).parent_path() / "given_answer.json";
    std::string answer = ReadFile(given);
    WriteFile(given, answer.insert(answer.find("\"checked\""), R"("unlisted": ["weapons/bow/held/bow_held.json", "weapons/bow/held/events.json", "weapons/bow/held/sounds.json"], )"));
}

// A window on that asset, and files outside of the game.
struct OnAsset final {
    OnAsset(const fs::path& root, const std::string& id, const bool hasMixer = false) : user(root, ProjectFolder(root), hasMixer), content(ContentFolder(root)), outside(root / "outside") {
        user.Settle();
        user.Window().Show(app::EditorWindow::Part::Assets);
        Go(id);
    }
    [[nodiscard]] assets::gui::AssetsWindow& Assets() {
        REQUIRE(user.Window().Assets() != nullptr);
        return *user.Window().Assets();
    }
    void Go(const std::string& id) {
        REQUIRE(Assets().GoTo(id));
        user.Settle();
    }
    void Press(const Widget& widget) {
        user.Activate(widget);
        user.Settle();
    }
    // What a system's window for files answers to the button before.
    void Choose(const std::string& name, const std::string& bytes) {
        WriteFile(outside / name, bytes);
        Answer(name);
    }
    void Answer(const std::string& name) {
        W::FileDialogResult result;
        result.tag = ++asked;
        result.outcome = W::FileDialogOutcome::Chosen;
        result.path = Utf8(outside / name);
        user.Window().Answer(result);
        user.Settle();
    }
    // One more in the game's catalog, for which the game is to be read again.
    std::string Register() {
        const std::string id = "example.note" + std::to_string(++notes);
        std::string catalog = At("asset_catalog.json");
        const std::size_t first = catalog.find('[', catalog.find("\"assets\"")) + 1;
        WriteFile(content / "asset_catalog.json", catalog.insert(first, R"({"id": ")" + id + R"(", "type": "text", "path": "notes/)" + id + "\"}, "));
        return id;
    }
    void ReadAgain() { Until(Register()); }
    void Until(const std::string& id) {
        user.Until([&] { return user.Window().Game()->PathOfId(id).has_value(); });
        user.Settle();
    }
    void Choose(const assets::gui::Strip& strip, const char* const by = "marker") {
        user.MoveOver({"timeline", strip.Id(), by});
        user.Click();
        user.Settle();
    }
    void Import(const std::string& name, const std::string& bytes) {
        Press({"list", "###import"});
        Press({"##Combo_00", "###noise"});
        Choose(name, bytes);
    }
    [[nodiscard]] std::string At(const std::string& path) const { return ReadFile(content / path); }
    [[nodiscard]] bool Has(const std::string& path) const { return fs::exists(content / path); }

    User user;
    fs::path content;
    fs::path outside;
    std::uint64_t asked = 0;
    std::uint64_t notes = 0;
};

// The pictures on the models that stand there, as the first byte of each.
std::vector<char> PicturesShown() {
    std::vector<char> shown;
    for (const R::Mesh3d& mesh : meshes) {
        const auto* const model = std::get_if<std::shared_ptr<const GYO::Engine::Model::ModelData>>(&mesh.model);
        const auto* const image = std::get_if<std::shared_ptr<const GYO::Engine::Image::ImageData>>(&mesh.image);
        if (model == nullptr || *model == nullptr || (*model)->meshes.front().positions.size() != 3 || image == nullptr || *image == nullptr) continue;
        shown.push_back(static_cast<char>((*image)->Pixels()[0]));
    }
    std::ranges::sort(shown);
    return shown;
}

} // namespace

TEST_CASE("a game with kinds of assets has their workspace: a model stands beside the player with what it is of, and one goes from it to its picture") {
    const auto root = MakeTownWithAssets("window-assets");
    {
        OnAsset on(root, "example.model.bow");
        CHECK(on.user.Window().ShowsAssets());
        CHECK(showsPicture);
        for (const char* const word : {"Held", "手に持つモデル", "高さ 2 m", "幅 1 m", "三角形 1", "画像 1", "プレイヤー 1.8 m", "使っている所はありません"}) CHECK(Says(word));
        CHECK(PicturesShown() == std::vector<char>{'a'});
        const std::size_t all = piecesDrawn;
        on.Press({"view", "###asset.player"});
        CHECK(piecesDrawn == all - 2);
        on.Press({"view", "###asset.lines"});
        CHECK(piecesDrawn == 2); // the model and its height
        // Another thing in the map's picture is not in this one, nor this one in the map's.
        on.user.Window().Show(app::EditorWindow::Part::Maps);
        on.user.Settle();
        CHECK(piecesDrawn == kAll);
        on.user.Window().Show(app::EditorWindow::Part::Assets);
        on.Press({"properties", kSheet, "###picture"});
        CHECK(on.Assets().Place() == "example.picture.bow.sheet");
        CHECK(Says("4 × 2"));
        CHECK(Says("使っている所 1"));
        on.Press({"properties", "###example.model.bow"});
        CHECK(on.Assets().Place() == "example.model.bow");
        on.Press({"list", "###asset.sounds"});
        on.Press({"names", "###group_音", "###example.audio.click"});
        CHECK(on.Assets().Place() == "example.audio.click");
        CHECK(Says("効果音"));
    }
    User user(root);
    user.Settle();
    CHECK(user.Window().ShowsAssets());
    CHECK(user.Window().Assets()->Place() == "example.audio.click");
}

TEST_CASE("a picture is exchanged after a look at the model with both, the same one of another model with it, and one step brings both back") {
    const auto root = MakeTownWithAssets("window-assets-picture");
    OnAsset on(root, "example.model.bow");
    on.Press({"properties", kSheet, "###replace"});
    on.Choose("new.png", Png(8, 4, 'b'));
    CHECK(PicturesShown() == std::vector<char>{'a', 'b'});
    for (const char* const word : {"「Sheet」を入れ替える", "大きさが変わります：4 × 2 → 8 × 4", "同じ中身のものがあります", "入れ替えた後"}) CHECK_MESSAGE(Says(word), word);
    CHECK(on.At(kSheet) == Png(4, 2, 'a')); // only looked at
    // Who made it is not said yet.
    on.Press({"replacing", "###replace_now"});
    CHECK(on.At(kSheet) == Png(4, 2, 'a'));
    on.user.Enter({"replacing", "###asset.maker_name"}, "Mika");
    on.Press({"replacing", "###replace_now"});
    CHECK(FindPart("replacing") == nullptr);
    CHECK(on.At(kSheet) == Png(8, 4, 'b'));
    CHECK(on.At(kSheetOfAxe) == Png(8, 4, 'b'));
    CHECK(PicturesShown() == std::vector<char>{'b'});
    CHECK(on.Assets().Place() == "example.model.bow");
    CHECK_FALSE(on.Assets().CanRedo());
    on.user.Command(KeyCode::Z);
    on.user.Settle();
    CHECK(on.At(kSheet) == Png(4, 2, 'a'));
    CHECK(on.At(kSheetOfAxe) == Png(4, 2, 'a'));
    CHECK(PicturesShown() == std::vector<char>{'a'});

    // The other one is left as it is. Whose it is is remembered.
    on.Press({"properties", kSheet, "###replace"});
    on.Choose("other.png", Png(4, 2, 'c'));
    on.Press({"replacing", "###also"});
    on.Press({"replacing", "###replace_now"});
    CHECK(on.At(kSheet) == Png(4, 2, 'c'));
    CHECK(on.At(kSheetOfAxe) == Png(4, 2, 'a'));
    // One that is no picture says so and does not go in; one stops there.
    on.Press({"properties", kSheet, "###replace"});
    on.Choose("bad.png", "GIF89a");
    CHECK(Says("PNG として読めません"));
    on.Press({"replacing", "###replace_now"});
    CHECK(on.At(kSheet) == Png(4, 2, 'c'));
    CHECK_FALSE(on.Assets().CanUndo()); // not what is behind the question
    on.Press({"replacing", "###stop"});
    CHECK(FindPart("replacing") == nullptr);
    CHECK(on.Assets().CanUndo());
    User again(root);
    again.Settle();
    CHECK(again.Window().Assets()->Author() == "Mika");
}

TEST_CASE("a sound is heard before and after it is exchanged, and whatever names it goes on naming it") {
    const auto root = MakeTownWithAssets("window-assets-sound");
    OnAsset on(root, "example.audio.click", true);
    const std::string played = on.At(kSounds);
    CHECK(on.user.Hear() == 0);
    on.Press({"view", "now", "###play"});
    CHECK(on.user.Hear() == kLoud);
    on.Press({"properties", "###replace"});
    on.Choose("louder.wav", WavOf(3 * kLoud));
    CHECK(on.user.Hear() == 0);
    on.Press({"view", "then", "###play"});
    CHECK(on.user.Hear() == 3 * kLoud);
    on.Press({"view", "now", "###play"});
    CHECK(on.user.Hear() == kLoud);
    on.user.Enter({"replacing", "###asset.maker_name"}, "Mika");
    // What was filled in stays, with the game read again, another file chosen, and the same one put right meanwhile.
    on.ReadAgain();
    on.Press({"replacing", "###another"});
    on.Choose("bad.wav", "no sound");
    CHECK(Says("WAV として読めません"));
    WriteFile(on.outside / "bad.wav", WavOf(3 * kLoud));
    on.Press({"replacing", "###check"});
    on.Press({"replacing", "###replace_now"});
    CHECK(on.At("audio/click.wav") == WavOf(3 * kLoud));
    CHECK(on.At(kSounds) == played);
    on.Press({"view", "now", "###play"});
    CHECK(on.user.Hear() == 3 * kLoud);
    // What is in use is not removed, and one is told where it is.
    CHECK(Says("使っている所があるので削除できません"));
    on.Press({"properties", "###remove"});
    CHECK(on.Has("audio/click.wav"));
    CHECK(context->OpenPopupStack.Size == 0);
}

TEST_CASE("sounds come in together, two of one name are said by both files, and one that nothing uses can be removed again") {
    const auto root = MakeTownWithAssets("window-assets-import");
    OnAsset on(root, "example.audio.click");
    on.Import("Growl.wav", WavOf(kLoud));
    CHECK(Says("取り込めます"));
    on.ReadAgain(); // which leaves what is to come in
    CHECK(Says("audio/Growl.wav"));
    on.Press({"list", "###more"});
    on.Choose("more/growl.wav", WavOf(2 * kLoud));
    CHECK(Says("「growl.wav」と「Growl.wav」が、同じ「growl」という名前になります"));
    CHECK(HowOften("このままでは取り込めません") == 2);
    on.user.Enter({"properties", "###asset.maker_name"}, "Mika");
    on.Press({"list", "###import_now"});
    CHECK_FALSE(on.Has("audio/Growl.wav"));
    // A good one goes in without them.
    on.Press({"list", "###more"});
    on.Choose("roar.wav", WavOf(kLoud));
    on.Press({"list", "###row0"});
    CHECK((Says("audio/Growl.wav") && !Says("作者を入力すると取り込めます")));
    on.Press({"list", "###import_now"});
    CHECK(on.Has("audio/roar.wav"));
    CHECK_FALSE(on.Has("audio/Growl.wav"));
    on.Press({"list", "###row1"});
    on.user.Enter({"properties", "###name"}, "growl_far");
    on.user.Tap(KeyCode::Enter);
    on.user.Settle();
    CHECK(Says("audio/growl_far.wav"));
    on.Press({"list", "###import_now"});
    CHECK(on.At("audio/Growl.wav") == WavOf(kLoud));
    CHECK(on.At("audio/growl_far.wav") == WavOf(2 * kLoud));
    CHECK(on.Assets().Place() == "example.audio.growl");
    CHECK(on.At("asset_catalog.json").find("example.audio.growl_far") != std::string::npos);
    CHECK(Says("Mika"));
    // The data knows it as well, once the game's files are read again.
    on.user.Until([&] { return on.user.Window().Game()->PathOfId("example.audio.growl_far").has_value(); });

    on.Press({"properties", "###remove"});
    REQUIRE(context->OpenPopupStack.Size == 1);
    CHECK(on.Has("audio/Growl.wav"));
    on.Press({context->OpenPopupStack[0].Window->Name, "###remove_now"});
    CHECK_FALSE(on.Has("audio/Growl.wav"));
    CHECK(on.Assets().Place().empty());
    on.user.Command(KeyCode::Z);
    on.user.Settle();
    CHECK(on.At("audio/Growl.wav") == WavOf(kLoud));
    // A copy goes out, over another file too: the system's window has asked.
    on.Go("example.audio.growl");
    on.Press({"properties", "###export"});
    on.Answer("copy.wav");
    CHECK(ReadFile(on.outside / "copy.wav") == WavOf(kLoud));
    on.Press({"properties", "###export"});
    on.Choose("there.wav", "mine");
    CHECK(ReadFile(on.outside / "there.wav") == WavOf(kLoud));
}

TEST_CASE("a sound that was brought in can be chosen for a record that is changed and not saved, and is in use there") {
    const auto root = MakeTownWithAssets("window-assets-to-data");
    OnAsset on(root, "example.audio.click", true);
    const auto change = [&](const std::string& member, const std::function<void(const Widget&)>& by) {
        on.user.Window().Show(app::EditorWindow::Part::Data);
        REQUIRE(DataOf(on.user).GoTo(kSounds));
        on.user.Settle();
        by({"page", kSounds, "door", member, "##value"});
        on.user.Settle();
    };
    change("volume", [&](const Widget& volume) {
        on.user.Enter(volume, "3");
        on.user.Tap(KeyCode::Enter);
    });
    on.user.Window().Show(app::EditorWindow::Part::Assets);
    on.user.Settle();
    on.Import("growl.wav", WavOf(kLoud));
    on.user.Enter({"properties", "###asset.maker_name"}, "Mika");
    on.Press({"list", "###import_now"});
    on.user.Until([&] { return on.user.Window().Game()->PathOfId("example.audio.growl").has_value(); });
    on.user.Settle();
    change("clip", [&](const Widget& clip) {
        on.user.Activate(clip);
        on.user.Activate({"##Combo_00", "###example.audio.growl"});
    });
    const std::string text = DataOf(on.user).Document().All().EntryAt(kSounds)->content->Text();
    CHECK(text.find("example.audio.growl") != std::string::npos);
    CHECK(text.find("\"volume\":3") != std::string::npos);
    CHECK(on.At(kSounds).find("growl") == std::string::npos);
    on.user.Window().Show(app::EditorWindow::Part::Assets);
    on.user.Settle();
    CHECK(Says("使っている所があるので削除できません"));

    // It is heard on while the game is read again, and not once one looks at something else.
    const Widget play{"view", "now", "###play"};
    on.Press(play);
    on.ReadAgain();
    CHECK(on.user.Hear() == kLoud);
    on.Press(play); // stops
    on.Press(play);
    on.user.Window().Show(app::EditorWindow::Part::Maps);
    on.user.Settle();
    CHECK(on.user.Hear() == 0);
    // A kind that is no more takes what was to be brought in with it.
    on.user.Window().Show(app::EditorWindow::Part::Assets);
    on.Import("late.wav", WavOf(kLoud));
    std::string description = ReadFile(DescriptionPath(ProjectFolder(root)));
    const std::string name = "\"name\": \"noise\"";
    REQUIRE(description.find(name) != std::string::npos);
    WriteFile(DescriptionPath(ProjectFolder(root)), description.replace(description.find(name), name.size(), "\"name\": \"din\""));
    on.user.Until([&] { return std::ranges::find(on.user.Window().Game()->description.assets, "din", &AssetKind::name) != on.user.Window().Game()->description.assets.end(); });
    on.user.Settle();
    CHECK_FALSE(Says("late.wav"));
}

TEST_CASE("a file that is there and not registered is a problem that leads to its registration") {
    const auto root = MakeTownWithAssets("window-assets-unregistered");
    WriteFile(ContentFolder(root) / "audio/left.wav", WavOf(kLoud));
    OnAsset on(root, "example.model.bow");
    on.Press({"bar", "###problems"});
    CHECK(Says("audio/left.wav  ファイルはありますが、登録されていません"));
    const std::size_t count = on.Assets().Wrong().size();
    const auto one = std::ranges::find(on.Assets().Wrong(), "audio/left.wav", &Problem::path);
    REQUIRE(one != on.Assets().Wrong().end());
    on.Press({"problems", "###asset" + std::to_string(one - on.Assets().Wrong().begin())});
    on.user.Enter({"properties", "###asset.maker_name"}, "Mika");
    on.Press({"list", "###import_now"});
    CHECK(on.Assets().Place() == "example.audio.left");
    CHECK(on.At("audio/left.wav") == WavOf(kLoud));
    CHECK(on.Assets().Wrong().size() == count - 1);
}

TEST_CASE("a clip plays on the model of its set with its markers and its sounds, the shot's with the clip that is fired with") {
    const auto root = MakeTownWithClips("window-clip");
    OnAsset on(root, "example.clip.bow.load", true);
    for (const char* const word : {"0.00 秒", "長さ 2.00 秒", "この動きの音 1 つ", "入る", "このゲームでは使っていません"}) CHECK_MESSAGE(Says(word), std::string(word));
    CHECK_FALSE(Says("撃った時"));
    CHECK(Says("click  1.00 秒"));
    CHECK(on.Assets().Time().Strips().back().moment.event == "of_the_file");
    CHECK(PicturesShown() == std::vector<char>{'a'});
    on.Press({"view", "###asset.bones_alone"});
    CHECK(PicturesShown().empty());
    on.Press({"view", "###asset.model_alone"});
    // A frame on is a sixtieth of a second.
    for (int time = 0; time < 3; ++time) on.user.Tap(KeyCode::Period);
    on.user.Settle();
    CHECK(Says("0.05 秒"));
    on.user.Tap(KeyCode::Comma);
    on.user.Settle();
    CHECK(Says("0.03 秒"));

    // Half as loud, in a group that is half as loud.
    const auto until = [&](const double seconds) { on.user.Until([&] { return on.Assets().Time().Seconds() > seconds; }); };
    on.user.Tap(KeyCode::Space);
    until(0.6);
    CHECK(on.user.Hear() == 0);
    until(1.1);
    CHECK(on.user.Hear() == kLoud / 4);
    on.user.Tap(KeyCode::Space);
    CHECK_FALSE(on.Assets().Time().IsPlaying());

    on.Go("example.clip.bow.fire");
    CHECK(Says("撃った時"));
    CHECK_FALSE(Says("入る"));
    CHECK_FALSE(Says("このゲームでは使っていません"));
    on.user.Tap(KeyCode::Space);
    until(0.1);
    CHECK(on.user.Hear() == kLoud / 2);
    // What is not looked at is not heard, nor goes on.
    on.user.Window().Show(app::EditorWindow::Part::Maps);
    on.user.Settle();
    CHECK_FALSE(on.Assets().Time().IsPlaying());
}

TEST_CASE("of a file's two clips the one that is chosen is seen, also once it is read again; another file is seen from its first") {
    const auto root = MakeTownWithClips("window-two-clips");
    const fs::path clips = ContentFolder(root) / kHeldFolder / "clips";
    WriteFile(clips / "Load.fbx", FbxOfTwoClips(FbxClip("Load", "Face", 2), FbxClip("Aim", "Face", 3)));
    WriteFile(clips / "Fire.fbx", FbxOfTwoClips(FbxClip("Fire", "Face", 2), FbxClip("Rest", "Face", 3)));
    OnAsset on(root, "example.clip.bow.load");
    CHECK(Says("長さ 2.00 秒"));
    on.Press({"properties", "###clip"});
    on.Press({"##Combo_00", "###clip1"});
    CHECK(Says("長さ 3.00 秒"));
    on.ReadAgain();
    CHECK(Says("長さ 3.00 秒"));
    on.Go("example.clip.bow.fire");
    CHECK(Says("長さ 2.00 秒"));
    // One that cannot be read has no time.
    WriteFile(clips / "Fire.fbx", "no clip");
    on.ReadAgain();
    CHECK(on.Assets().Place() == "example.clip.bow.fire");
    CHECK_FALSE(Says("長さ 2.00 秒"));
}

TEST_CASE("of a set's models that a clip fits the one the game has it on is seen") {
    const auto root = MakeTownWithClips("window-clip-on");
    const fs::path content = ContentFolder(root);
    std::string description = ReadFile(DescriptionPath(ProjectFolder(root)));
    const std::string one = R"("id": "example.model.{owner}")"; // one of a set
    REQUIRE(description.find(one) != std::string::npos);
    WriteFile(DescriptionPath(ProjectFolder(root)), description.replace(description.find(one), one.size(), R"("id": "example.model.{name}")"));
    WriteFile(content / kHeldFolder / "models/Other.fbx", Fbx("../pictures/Strap.png"));
    WriteFile(content / kHeldFolder / "pictures/Strap.png", Png(4, 2, 's'));
    std::string catalog = ReadFile(content / "asset_catalog.json");
    WriteFile(content / "asset_catalog.json", catalog.insert(catalog.find(R"({"id": "example.model.axe")"), R"({"id": "example.model.other", "type": "model", "path": "weapons/bow/held/models/Other.fbx"},
        {"id": "example.picture.bow.strap", "type": "image", "path": "weapons/bow/held/pictures/Strap.png"}, )"));
    const std::string held = ReadFile(content / kHeldFolder / "bow_held.json");
    OnAsset on(root, "example.clip.bow.load");
    for (const auto& [model, picture] : {std::pair{"example.model.bow", 'a'}, std::pair{"example.model.other", 's'}}) {
        WriteFile(content / kHeldFolder / "bow_held.json", "{\"model\": \"" + std::string(model) + "\", " + held.substr(1));
        on.ReadAgain();
        CHECK(PicturesShown() == std::vector<char>{picture});
    }
}

TEST_CASE("a sound is put where the time is, moved, made louder, put on the shot and taken out; a step each, and saved with the rest") {
    const auto root = MakeTownWithClips("window-sounding");
    BuildGameWithData(root);
    ReadsWhenItPlays(root);
    OnAsset on(root, "example.clip.bow.load", true);
    const std::string before = on.At(kHeldFolder + "/sounds.json");
    const auto strips = [&]() -> const std::vector<assets::gui::Strip>& { return on.Assets().Time().Strips(); };
    const auto save = [&] {
        on.user.Command(KeyCode::S);
        on.user.Until([&] { return !on.user.Window().Saving(); });
        on.user.Settle();
    };
    const auto choose = [&](const std::string& what) {
        PressAsked(on.user, what);
        on.user.Settle();
    };
    REQUIRE(strips().size() == 2);
    for (int time = 0; time < 30; ++time) on.user.Tap(KeyCode::Period);
    on.user.Tap(KeyCode::S);
    choose("###example.audio.click");
    REQUIRE(strips().size() == 3);
    CHECK(strips()[0].moment.seconds == doctest::Approx(0.5));
    CHECK(strips()[0].moment.known == nullptr);
    REQUIRE(on.Assets().Time().Chosen() == &strips()[0]);
    CHECK(on.Assets().Time().IsPlaying()); // it is tried at once
    on.user.Until([&] { return on.Assets().Time().Seconds() > 0.55; });
    CHECK(on.user.Hear() == kLoud / 2);
    on.user.Until([&] { return !on.Assets().Time().IsPlaying(); });
    CHECK(on.Assets().Time().Seconds() == doctest::Approx(0.5));
    CHECK(Says("0.50 秒に付けた音"));
    CHECK(Says("この動きの音 2 つ"));

    // Each pull is one step.
    on.user.MoveOver({"properties", "###volume"});
    on.user.Press(MouseButton::Left);
    for (int time = 0; time < 5; ++time) on.user.MoveBy(10);
    on.user.Release(MouseButton::Left);
    on.user.Settle();
    const double louder = strips()[0].moment.sound->gain;
    CHECK(louder > 1);
    on.user.MoveOver({"timeline", strips()[0].Id(), "sound"});
    on.user.Press(MouseButton::Left);
    for (int time = 0; time < 5; ++time) on.user.MoveBy(10);
    const double moved = on.Assets().Time().Now(strips()[0].moment).seconds;
    CHECK(moved > 0.5);
    on.user.Release(MouseButton::Left);
    on.user.Settle();
    CHECK(strips()[0].moment.seconds == doctest::Approx(moved).epsilon(0.001));
    CHECK(strips()[0].moment.seconds > 0.5);
    on.user.Command(KeyCode::Z);
    on.user.Settle();
    CHECK(strips()[0].moment.seconds == doctest::Approx(0.5));
    CHECK(strips()[0].moment.sound->gain == louder);
    on.Assets().Redo();
    CHECK(strips()[0].moment.seconds > 0.5);
    CHECK(strips()[1].moment.sound->gain == 0.5); // the other place of the same sound
    CHECK(on.At(kHeldFolder + "/sounds.json") == before);
    CHECK(on.Assets().WhereKept() == KeptIn::Nowhere);
    CHECK(on.user.World().ResourceMut<GYO::Plugins::ImguiToolWindow::CloseGuard>()->Unsaved());
    save();
    CHECK_FALSE(on.user.World().ResourceMut<GYO::Plugins::ImguiToolWindow::CloseGuard>()->Unsaved());
    CHECK(on.Assets().WhereKept() == KeptIn::File);
    CHECK(on.At(kHeldFolder + "/events.json").find("\"click\"") != std::string::npos);
    CHECK(on.At(kHeldFolder + "/sounds.json").find("\"click\"") != std::string::npos);

    // The shot's: it has no place on the clip to be moved to.
    on.Go("example.clip.bow.fire");
    REQUIRE(strips().size() == 1);
    on.user.MoveOver({"timeline", "fire", "sound"});
    on.user.Click();
    on.user.Settle();
    REQUIRE(on.Assets().Time().Chosen() != nullptr);
    on.user.Tap(KeyCode::Delete);
    on.user.Settle();
    CHECK_FALSE(strips()[0].moment.sound);
    CHECK(Says("「撃った時」に音を付ける"));
    on.Press({"timeline", "fire", "###sound"});
    choose("###example.audio.click");
    REQUIRE(strips()[0].moment.sound);
    CHECK(strips()[0].moment.event == "fire");

    // A marker: one that is there once only is not to be had again.
    on.Go("example.clip.bow.load");
    on.user.Tap(KeyCode::M);
    choose("###load");
    CHECK(strips().size() == 3);
    on.user.Tap(KeyCode::Escape);
    on.user.Settle();
    // Its marker takes its sound along, and is gone alone once the sound is.
    const auto load = [&] { return std::ranges::find(strips(), "load", [](const auto& strip) { return strip.moment.event; }); };
    const auto pull = [&](const char* const which, const float by = -10) {
        on.user.MoveOver({"timeline", load()->Id(), which});
        on.user.Press(MouseButton::Left);
        for (int time = 0; time < 5; ++time) on.user.MoveBy(by);
        on.user.Release(MouseButton::Left);
        on.user.Settle();
    };
    pull("marker");
    const double earlier = load()->moment.seconds;
    CHECK(earlier < 1);
    CHECK(load()->moment.sound->sync == 0);
    pull("sound");
    CHECK(load()->moment.seconds == earlier);
    CHECK(load()->moment.sound->sync > 0);
    pull("marker", -200); // past the other sound, and still held
    CHECK(load()->moment.seconds == 0);
    on.user.Command(KeyCode::Z);
    on.user.Settle();
    CHECK(load()->moment.seconds == earlier);
    for (const std::size_t left : {3U, 2U}) {
        on.user.MoveOver({"timeline", load()->Id(), "marker"});
        on.user.Click();
        on.user.Tap(KeyCode::Delete);
        on.user.Settle();
        CHECK(strips().size() == left);
    }
    // One is put before the one that is chosen, which stays so.
    on.user.MoveOver({"timeline", strips()[1].Id(), "marker"});
    on.user.Click();
    on.user.Tap(KeyCode::M);
    choose("###load");
    CHECK(strips().size() == 3);
    REQUIRE(on.Assets().Time().Chosen() != nullptr);
    CHECK(on.Assets().Time().Chosen()->moment.event == "of_the_file");
}

TEST_CASE("when the process is to end, what sounds at a clip and is not saved is kept as drafts, and is there the next time") {
    const auto root = MakeTownWithClips("window-sounding-shut-down");
    {
        OnAsset on(root, "example.clip.bow.load", true);
        const std::string before = on.At(kHeldFolder + "/sounds.json");
        on.user.Tap(KeyCode::S);
        PressAsked(on.user, "###example.audio.click");
        on.user.Settle();
        REQUIRE(on.Assets().WhereKept() == KeptIn::Nowhere);
        on.user.EndProcess();
        CHECK(on.user.World().ResourceMut<W::WindowRequest>()->close);
        CHECK(on.At(kHeldFolder + "/sounds.json") == before);
    }
    {
        OnAsset on(root, "example.clip.bow.load", true);
        CHECK(on.Assets().Time().Strips().size() == 3);
        CHECK(on.Assets().WhereKept() == KeptIn::Draft);
    }
    // The file was changed since: that is said beside what is wrong in it.
    const fs::path events = ContentFolder(root) / kHeldFolder / "events.json";
    std::string text = ReadFile(events);
    WriteFile(events, text.replace(text.find("1.5"), 3, "2.5"));
    OnAsset on(root, "example.clip.bow.load", true);
    std::vector<std::string> words;
    for (const Problem& one : on.Assets().Wrong()) {
        if (one.path == kHeldFolder + "/events.json") words.push_back(std::get<Phrase>(one.message).word);
    }
    CHECK(words == std::vector<std::string>{"sounding.beyond", "save.draft_set_aside"});
}

TEST_CASE("a sound from outside comes in and is put on the clip that is looked at") {
    const auto root = MakeTownWithClips("window-sounding-import");
    OnAsset on(root, "example.clip.bow.load", true);
    const auto ask = [&] {
        on.Press({"timeline", "###add_sound"});
        PressAsked(on.user, "###import");
        on.user.Settle();
    };
    // One that was not chosen after all: what is brought in next is not for the clip.
    ask();
    W::FileDialogResult none;
    none.tag = ++on.asked;
    none.outcome = W::FileDialogOutcome::Cancelled;
    on.user.Window().Answer(none);
    on.user.Settle();
    on.Import("growl.wav", WavOf(kLoud));
    on.user.Enter({"properties", "###asset.maker_name"}, "Mika");
    on.Press({"list", "###import_now"});
    CHECK(on.Assets().Place() == "example.audio.growl");
    on.Go("example.clip.bow.load");
    CHECK(on.Assets().Time().Strips().size() == 2);

    for (int time = 0; time < 30; ++time) on.user.Tap(KeyCode::Period);
    ask();
    std::string rack = WavOf(kLoud);
    rack[44 + 2 * 2400 + 1] = 0x7F; // loudest in the middle of its tenth of a second
    on.Choose("rack.wav", rack);
    on.user.Enter({"properties", "###asset.maker_name"}, "Mika");
    on.Press({"list", "###import_now"});
    CHECK(on.Assets().Place() == "example.clip.bow.load");
    REQUIRE(on.Assets().Time().Strips().size() == 3);
    CHECK(on.Assets().Time().Strips()[0].moment.sound->id == "example.audio.rack");
    CHECK(on.Assets().Time().Strips()[0].moment.sound->sync == doctest::Approx(0.05));
    CHECK(on.Assets().Time().Strips()[0].moment.seconds == doctest::Approx(0.5));
}

TEST_CASE("the sounds to be had at a moment are of the first kind of sound: music is a kind of its own") {
    const auto root = MakeTownWithClips("window-sounding-kinds");
    const fs::path path = DescriptionPath(ProjectFolder(root));
    std::string description = ReadFile(path);
    const std::size_t noise = description.find(R"({"name": "noise")");
    REQUIRE(noise != std::string::npos);
    WriteFile(path, description.insert(description.find('\n', noise), R"(, {"name": "music", "label": {"ja": "音楽", "en": "Music"}, "holds": "sound", "path": "audio/{file}", "id": "example.music.{name}"})"));
    const fs::path content = ContentFolder(root);
    WriteFile(content / "audio/march.wav", WavOf(kLoud));
    std::string catalog = ReadFile(content / "asset_catalog.json");
    WriteFile(content / "asset_catalog.json", catalog.insert(catalog.find(R"({"id": "example.audio.click")"), R"({"id": "example.music.march", "type": "sound", "path": "audio/march.wav"}, )"));
    OnAsset on(root, "example.music.march", true);
    CHECK(Says("march"));
    on.Go("example.clip.bow.load");
    on.user.Tap(KeyCode::S);
    on.user.Settle();
    CHECK(context->OpenPopupStack.Size == 1);
    CHECK_FALSE(Says("march"));
    PressAsked(on.user, "###example.audio.click");
    on.user.Settle();
    CHECK(on.Assets().Time().Strips().size() == 3);
}

TEST_CASE("the next sound goes where the time is, and one that is tried ends also beyond the clip's end") {
    const auto root = MakeTownWithClips("window-sounding-next");
    OnAsset on(root, "example.clip.bow.load", true);
    const auto& time = on.Assets().Time();
    const auto put = [&](const int frames) {
        for (int frame = 0; frame < frames; ++frame) on.user.Tap(KeyCode::Period);
        on.user.Tap(KeyCode::S);
        PressAsked(on.user, "###example.audio.click");
        on.user.Settle();
    };
    put(30);
    REQUIRE(time.IsPlaying());
    put(12); // from where the first was put, though that is still tried
    REQUIRE(time.Strips().size() == 4);
    CHECK(time.Strips()[0].moment.seconds == doctest::Approx(0.5));
    CHECK(time.Strips()[1].moment.seconds == doctest::Approx(0.7));
    CHECK(time.Chosen() == &time.Strips()[1]);
    on.user.Command(KeyCode::Z);
    on.user.Settle();
    CHECK(time.Strips().size() == 3);
    CHECK(time.Chosen() == nullptr); // not the one that is in its place now
    on.Assets().Redo();

    put(77); // a thirtieth of a second before the end, and the sound is a tenth long
    const double last = time.Strips().back().moment.seconds;
    CHECK(last == doctest::Approx(119.0 / 60).epsilon(0.001)); // it is written to the millisecond
    const auto tried = [&] {
        on.user.Until([&] { return !time.IsPlaying(); });
        CHECK(time.Seconds() == doctest::Approx(119.0 / 60));
    };
    tried();
    on.Press({"timeline", "###loop"});
    on.Press({"properties", "###realign"});
    CHECK(time.IsPlaying());
    tried();
}

TEST_CASE("with a button of the mouse held down the clip's keys do nothing") {
    const auto root = MakeTownWithClips("window-sounding-held");
    OnAsset on(root, "example.clip.bow.load", true);
    on.user.MoveOver({"timeline", on.Assets().Time().Strips()[0].Id(), "sound"});
    on.user.Press(MouseButton::Right); // S flies back
    on.user.Tap(KeyCode::S);
    on.user.Settle();
    CHECK(context->OpenPopupStack.Size == 0);
    on.user.Release(MouseButton::Right);
    on.user.Press(MouseButton::Left);
    for (int time = 0; time < 3; ++time) on.user.MoveBy(10);
    on.user.Tap(KeyCode::Delete);
    CHECK(on.Assets().Time().Strips().size() == 2);
    on.user.Release(MouseButton::Left);
    on.user.Settle();
    CHECK(on.Assets().Time().Strips()[0].moment.sound.has_value());
    on.user.Command(KeyCode::Z); // the pull is one step that is over
    on.user.Settle();
    CHECK(on.Assets().WhereKept() == KeptIn::File);
}

TEST_CASE("while a sound is held the file is as it was: a save has that, the game is read again once it is let go, and Esc gives it up") {
    const auto root = MakeTownWithClips("window-sounding-in-hand");
    BuildGameWithData(root);
    ReadsWhenItPlays(root);
    OnAsset on(root, "example.clip.bow.load", true);
    const auto& strips = on.Assets().Time().Strips();
    const auto pull = [&] {
        on.user.MoveOver({"timeline", strips[0].Id(), "marker"});
        on.user.Press(MouseButton::Left);
        for (int time = 0; time < 3; ++time) on.user.MoveBy(-10);
    };
    const auto letGo = [&] {
        on.user.Release(MouseButton::Left);
        on.user.Settle();
        return strips[0].moment.seconds;
    };
    const auto isUnsaved = [&] { return on.user.World().ResourceMut<GYO::Plugins::ImguiToolWindow::CloseGuard>()->Unsaved(); };
    pull();
    const double first = letGo();
    CHECK(first < 1);

    // It is held all through a save, and moved on after it.
    WriteFile(WaitOf(root), "");
    const float top = PartOf({"timeline"}).Pos.y;
    pull();
    CHECK(PartOf({"timeline"}).Pos.y == top); // though fewer hints are there
    const double held = on.Assets().Time().Now(strips[0].moment).seconds;
    CHECK(held < first);
    CHECK(strips[0].moment.seconds == first);
    on.user.Command(KeyCode::S);
    on.user.Settle();
    REQUIRE(on.user.Window().Saving());
    fs::remove(WaitOf(root));
    on.user.Until([&] { return !on.user.Window().Saving(); });
    on.user.MoveBy(-10);
    CHECK(strips[0].moment.seconds == first);
    const double second = letGo();
    CHECK(second < held);
    CHECK(isUnsaved());
    CHECK_FALSE(Says("保存済み"));
    on.user.Command(KeyCode::Z);
    on.user.Settle();
    CHECK(on.Assets().WhereKept() == KeptIn::File); // what was saved is what was there before
    on.Assets().Redo();

    pull();
    const std::string id = on.Register();
    LookAgain(on.user);
    CHECK_FALSE(on.user.Window().Game()->PathOfId(id).has_value());
    const double third = letGo();
    CHECK(third < second);
    on.Until(id);
    CHECK(strips[0].moment.seconds == third);

    pull();
    on.user.Command(KeyCode::Z);
    on.user.Tap(KeyCode::Escape);
    on.user.MoveBy(-10);
    CHECK(letGo() == third);
    on.user.Command(KeyCode::Z);
    on.user.Settle();
    CHECK(strips[0].moment.seconds == second);

    // What is let go while the clip plays does not take it back to be heard.
    on.Choose(strips[0], "sound");
    on.user.Until([&] { return !on.Assets().Time().IsPlaying(); });
    on.user.Tap(KeyCode::Space);
    on.user.Until([&] { return on.Assets().Time().Seconds() > 1.2; });
    on.user.MoveOver({"properties", "###volume"});
    on.user.Press(MouseButton::Left);
    for (int time = 0; time < 3; ++time) on.user.MoveBy(10);
    const double volume = strips[0].moment.sound->gain;
    on.user.Release(MouseButton::Left);
    on.user.Settle();
    CHECK(strips[0].moment.sound->gain != volume);
    CHECK(on.Assets().Time().Seconds() > 1.2);
}

TEST_CASE("a volume that is pulled stays in the hand through a save; one that is being typed is asked about, saved, and kept when the process is to end") {
    const auto root = MakeTownWithClips("window-sounding-typed");
    {
        OnAsset on(root, "example.clip.bow.load", true);
        const auto& strips = on.Assets().Time().Strips();
        on.Choose(strips[0], "sound");
        const auto type = [&](const std::string& text) {
            on.user.MoveOver({"properties", "###volume"});
            const KeyCode held = context->IO.ConfigMacOSXBehaviors ? KeyCode::SuperLeft : KeyCode::ControlLeft;
            on.user.Key(held, ButtonState::Pressed);
            on.user.Click();
            on.user.Key(held, ButtonState::Released);
            on.user.Type(text);
        };
        on.user.MoveOver({"properties", "###volume"});
        on.user.Press(MouseButton::Left);
        for (int step = 0; step < 3; ++step) on.user.MoveBy(10);
        on.user.Command(KeyCode::S);
        on.user.Until([&] { return !on.user.Window().Saving(); });
        CHECK(strips[0].moment.sound->gain == 0.5);
        const double held = on.Assets().Time().Now(strips[0].moment).sound->gain;
        on.user.MoveBy(10);
        on.user.Release(MouseButton::Left);
        on.user.Settle();
        CHECK(strips[0].moment.sound->gain > held);
        on.user.Command(KeyCode::Z);
        on.user.Settle();
        type("80");
        CHECK(strips[0].moment.sound->gain == 0.5);
        CHECK(on.user.World().ResourceMut<GYO::Plugins::ImguiToolWindow::CloseGuard>()->Unsaved());
        on.user.Command(KeyCode::S);
        on.user.Until([&] { return !on.user.Window().Saving(); });
        CHECK(strips[0].moment.sound->gain == doctest::Approx(0.8));
        CHECK(on.Assets().WhereKept() != KeptIn::Nowhere);
        type("30");
        on.user.EndProcess();
    }
    OnAsset on(root, "example.clip.bow.load", true);
    CHECK(on.Assets().Time().Strips()[0].moment.sound->gain == doctest::Approx(0.3));
}

TEST_CASE("a sound that is heard gets louder while its volume is pulled, and the file has it once it is let go") {
    const auto root = MakeTownWithClips("window-sounding-louder");
    WriteFile(ContentFolder(root) / "audio/click.wav", WavOf(kLoud, 480000)); // longer than all of this
    OnAsset on(root, "example.clip.bow.load", true);
    const auto& time = on.Assets().Time();
    const auto gain = [&] { return time.Strips()[0].moment.sound->gain; };
    on.Choose(time.Strips()[0], "sound");
    on.Press({"timeline", "###loop"});
    on.Press({"timeline", "###play"});
    on.user.Until([&] { return time.Seconds() > 1.05; });
    CHECK(on.user.Hear() == doctest::Approx(kLoud / 4).epsilon(0.01)); // of a group half as loud
    on.user.MoveOver({"properties", "###volume"});
    on.user.Press(MouseButton::Left);
    for (int step = 0; step < 3; ++step) on.user.MoveBy(10);
    const double held = time.Now(time.Strips()[0].moment).sound->gain;
    CHECK(held > 0.5);
    CHECK(gain() == 0.5);
    on.user.Hear(); // it takes a moment
    CHECK(on.user.Hear() == doctest::Approx(kLoud * held / 2).epsilon(0.01));
    on.user.Release(MouseButton::Left);
    on.user.Settle();
    CHECK(gain() == doctest::Approx(held));
    on.user.Command(KeyCode::Z);
    on.user.Settle();
    CHECK(gain() == 0.5);
}

TEST_CASE("the one that is chosen stays so as another marker, and none is when another of its name may be at its place") {
    const auto root = MakeTownWithClips("window-sounding-chosen");
    const fs::path path = DescriptionPath(ProjectFolder(root));
    std::string description = ReadFile(path);
    WriteFile(path, description.insert(description.find(R"({"event": "load", "once": true)"), R"({"event": "hit", "label": {"ja": "当たる", "en": "Hits"}}, )"));
    const fs::path file = ContentFolder(root) / kHeldFolder / "events.json";
    const std::string before = ReadFile(file);
    {
        OnAsset on(root, "example.clip.bow.load", true);
        on.Choose(on.Assets().Time().Strips()[0]);
        REQUIRE(on.Assets().Time().Chosen() != nullptr);
        std::string text = before;
        WriteFile(file, text.insert(text.find(R"({"seconds": 1.0)"), R"({"seconds": 0.25, "event": "load"}, )"));
        on.ReadAgain();
        CHECK(on.Assets().Time().Strips().size() == 3);
        CHECK(on.Assets().Time().Chosen() == nullptr);
    }
    WriteFile(file, before);
    OnAsset on(root, "example.clip.bow.load", true);
    const auto& time = on.Assets().Time();
    for (const int frames : {30, 15}) {
        for (int frame = 0; frame < frames; ++frame) on.user.Tap(KeyCode::Period);
        on.user.Tap(KeyCode::M);
        PressAsked(on.user, "###hit");
        on.user.Settle();
    }
    REQUIRE(time.Strips().size() == 4);
    on.Choose(time.Strips()[0]);
    on.user.Tap(KeyCode::Delete);
    on.user.Settle();
    REQUIRE(time.Strips().size() == 3);
    on.Choose(time.Strips()[0]);
    REQUIRE(time.Chosen() != nullptr);
    on.user.Command(KeyCode::Z);
    on.user.Settle();
    CHECK(time.Strips().size() == 4);
    CHECK(time.Chosen() == nullptr);

    on.Choose(time.Strips()[2]);
    on.Press({"properties", "###choose_marker"});
    PressAsked(on.user, "###hit");
    on.user.Settle();
    REQUIRE(time.Chosen() != nullptr);
    CHECK(time.Chosen()->moment.event == "hit");
    CHECK(time.Chosen()->moment.seconds == 1);
}

TEST_CASE("a volume that is pulled when a save is refused and the map is shown is let go of, and can be pulled again") {
    const auto root = MakeTownWithClips("window-sounding-refused");
    OnAsset on(root, "example.clip.bow.load", true);
    on.user.Window().Show(app::EditorWindow::Part::Maps);
    on.user.Settle();
    on.user.Map().Choose({804});
    on.user.Tap(KeyCode::Delete);
    const Workspace workspace(Utf8(root / "user"), "object_fps_pvp", on.user.Window().Game()->folder, Utf8(ContentFolder(root)));
    REQUIRE(workspace.Keep(KeptKind::Draft, kPath, {WithSlots("7"), VersionOf(kScene)}).has_value());
    on.user.Window().Show(app::EditorWindow::Part::Assets);
    on.user.Settle();
    const auto& strips = on.Assets().Time().Strips();
    on.user.MoveOver({"timeline", strips[0].Id(), "sound"});
    on.user.Click();
    on.user.Settle();
    const auto pull = [&](const float by) {
        on.user.MoveOver({"properties", "###volume"});
        on.user.Press(MouseButton::Left);
        for (int time = 0; time < 3; ++time) on.user.MoveBy(by);
    };
    pull(10);
    on.user.Command(KeyCode::S);
    on.user.Settle();
    CHECK(Says("別の下書きが保存されています"));
    on.user.Release(MouseButton::Left);
    on.user.Window().Show(app::EditorWindow::Part::Assets);
    on.user.Settle();
    const double first = strips[0].moment.sound->gain;
    CHECK(first > 0.5);
    pull(20);
    on.user.Release(MouseButton::Left);
    on.user.Settle();
    CHECK(strips[0].moment.sound->gain > first);
}

TEST_CASE("a marker that two clips have has one sound, which is said, and taking it from one leaves the other's") {
    const auto root = MakeTownWithClips("window-sounding-shared");
    OnAsset on(root, "example.clip.bow.fire", true);
    const char* const shared = "「入る」のマーカーがある所では、どこでもこの音が鳴ります";
    on.user.Tap(KeyCode::M);
    PressAsked(on.user, "###load");
    on.user.Settle();
    const auto& strips = on.Assets().Time().Strips();
    REQUIRE(strips.size() == 2);
    CHECK(strips[1].moment.sound.has_value());
    on.user.MoveOver({"timeline", strips[1].Id(), "marker"});
    on.user.Click();
    on.user.Settle();
    CHECK(Says(shared));
    on.user.Tap(KeyCode::Delete);
    on.user.Settle();
    CHECK(strips.size() == 1);
    on.Go("example.clip.bow.load");
    CHECK(strips[0].moment.event == "load");
    CHECK(strips[0].moment.sound.has_value());
    on.user.MoveOver({"timeline", strips[0].Id(), "marker"});
    on.user.Click();
    on.user.Settle();
    CHECK_FALSE(Says(shared));
}

TEST_CASE("what is wrong with what sounds at a clip is a problem from the start, and leads to the clip") {
    const auto root = MakeTownWithClips("window-sounding-problem");
    const fs::path content = ContentFolder(root);
    // Before it another set with the same, which has nothing wrong.
    const auto ofAxe = [](const std::string& text) { return std::regex_replace(text, std::regex("bow"), "axe"); };
    fs::copy(content / kHeldFolder / "clips", content / "weapons/axe/held/clips");
    for (const std::string name : {"bow_held.json", "events.json", "sounds.json"}) WriteFile(content / "weapons/axe/held" / ofAxe(name), ofAxe(ReadFile(content / kHeldFolder / name)));
    std::string catalog = ReadFile(content / "asset_catalog.json");
    const std::size_t first = catalog.find(R"({"id": "example.clip.bow.load")");
    WriteFile(content / "asset_catalog.json", catalog.insert(first, ofAxe(catalog.substr(first, catalog.find(R"({"id": "example.audio.click")") - first))));
    const fs::path file = content / kHeldFolder / "events.json";
    std::string text = ReadFile(file);
    WriteFile(file, text.replace(text.find("1.5"), 3, "2.5"));
    OnAsset on(root, "example.model.bow");
    const auto one = std::ranges::find(on.Assets().Wrong(), kHeldFolder + "/events.json", &Problem::path);
    REQUIRE(one != on.Assets().Wrong().end());
    CHECK(std::get<Phrase>(one->message).word == "sounding.beyond");
    REQUIRE(on.Assets().GoTo(one->path, one->member));
    CHECK(on.Assets().Place() == "example.clip.bow.load");
    REQUIRE(on.Assets().Time().Chosen() != nullptr);
    CHECK(on.Assets().Time().Chosen()->moment.event == "of_the_file");
    for (const auto& [member, clip] : {std::pair{"clips[0]", "load"}, std::pair{"events.load.gain", "load"}, std::pair{"events.fire.gain", "fire"}}) {
        REQUIRE(on.Assets().GoTo(one->path, member));
        CHECK(on.Assets().Place() == std::string("example.clip.bow.") + clip);
    }
}

namespace {

// The town's map as data too: its file has more than the description says of it.
void AddMapSettings(const fs::path& root, const std::string& ambience) {
    const fs::path file = DescriptionPath(ProjectFolder(root));
    std::string description = ReadFile(file);
    const std::string first = "\"records\": [";
    REQUIRE(description.find(first) != std::string::npos);
    WriteFile(file, description.insert(description.find(first) + first.size(), R"({"name": "map_settings", "label": {"ja": "マップの設定", "en": "Map settings"},
        "files": {"index": "maps/arenas.json", "member": "arenas"}, "id": "id", "fields": [
            {"name": "id", "type": "id", "label": {"ja": "ID", "en": "Id"}},
            {"name": "lit", "type": "boolean", "label": {"ja": "照明", "en": "Lit"}, "optional": true},
            {"name": "ambience", "type": "group", "label": {"ja": "環境音", "en": "Ambience"}, "optional": true, "fields": [
                {"name": "clip", "type": "reference", "label": {"ja": "流す音", "en": "Sound"}, "list": "sounds"},
                {"name": "volume", "type": "number", "label": {"ja": "音量", "en": "Volume"}, "unit": "m", "min": 0, "max": 4, "initial": 1}
            ]}
        ]}, )"));
    WriteFile(ContentFolder(root) / "maps/town.json", R"({"version": 5, "id": "town", "map": "sample.map.town", "scene": "scenes/town.json", "width": 16, "depth": 16, "lit": false,)" +
                                                          ambience + R"("nav": {"surfaces": ["a"]}, "spawns": [{"position": [1, 0, 2.50], "yaw": 0}]})");
}

} // namespace

TEST_CASE("beside a map stands what its data says, saved or not, and is changed there as on its page; the rest of its file stays") {
    const auto root = MakeTownWithAssets("window-map-settings");
    AddMapSettings(root, "");
    {
        User user(root, ProjectFolder(root));
        user.Settle();
        CHECK(Says("照明"));
        CHECK(Says("いいえ"));
        CHECK(Says("なし"));
        CHECK_FALSE(Says("流す音"));
        CHECK_FALSE(Says("どこからも使われていません")); // no data says who plays a map
    }
    WriteFile(ContentFolder(root) / "maps/town.json", ReadFile(ContentFolder(root) / "maps/town.json").replace(1, 0, R"("ambience": {"clip": "sample.step", "volume": 1.5}, )"));
    BuildGame(root);
    WriteFile(WaitOf(root).parent_path() / "given_answer.json", R"({"schema": "gyo.check_answer", "version": 1, "checked": ["maps/town.json"], "problems": []})");
    User user(root, ProjectFolder(root));
    user.Settle();
    user.Window().Show(app::EditorWindow::Part::Maps);
    user.Settle();
    CHECK(Says("流す音"));
    CHECK(Says("sample.step"));
    CHECK(Says("1.5\xC2\xA0m"));
    user.Enter({"properties", "maps/town.json", "ambience", "volume", "##value"}, "2.25");
    user.Tap(KeyCode::Enter);
    user.Settle();
    CHECK(Says("2.25\xC2\xA0m"));
    user.Map().Choose({801});
    user.Settle();
    CHECK_FALSE(Says("流す音")); // of the thing, not of the map

    user.Window().Show(app::EditorWindow::Part::Data);
    user.Settle();
    user.Command(KeyCode::S);
    user.Until([&] { return !user.Window().Saving(); });
    user.Settle();
    const std::string saved = ReadFile(ContentFolder(root) / "maps/town.json");
    CHECK(saved.find("\"volume\": 2.25") != std::string::npos);
    CHECK(saved.find(R"("nav": {"surfaces": ["a"]})") != std::string::npos);
    CHECK(saved.find(R"({"position": [1, 0, 2.50], "yaw": 0})") != std::string::npos);
}

namespace {

std::string OpenPopup() {
    REQUIRE(context->OpenPopupStack.Size == 1);
    return context->OpenPopupStack[0].Window->Name;
}

void AskNewMap(User& user, const std::string& id) {
    user.Activate({"list", "###new_map"});
    user.Settle();
    user.Enter({OpenPopup(), "##id"}, id);
    user.Enter({OpenPopup(), "##name"}, "宿");
    user.Activate({OpenPopup(), "###now"});
}

} // namespace

TEST_CASE("a new map opens once it is made, and is worked on as the others; what is not saved elsewhere stays as it was") {
    const auto root = MakeTownWithData("window-new-map");
    AddNewMap(root);
    BuildGame(root);
    AnswerInn(GivenOf(root), "");
    const std::string kNailer = "weapons/nailer/weapon.json";
    User user(root, ProjectFolder(root));
    user.Settle();
    CHECK(context->OpenPopupStack.Size == 0); // nobody asked for one yet
    user.Window().Show(app::EditorWindow::Part::Data);
    REQUIRE(DataOf(user).GoTo(kNailer));
    user.Settle();
    user.Enter({"page", kNailer, "rules", "magazine", "capacity", "##value"}, "12");
    user.Tap(KeyCode::Enter);
    user.Window().Show(app::EditorWindow::Part::Maps);
    user.Settle();

    AskNewMap(user, "inn");
    user.Until([&] { return user.Window().Map() != nullptr && user.Map().Document().Map().id == "inn"; });
    user.Settle();
    CHECK(context->OpenPopupStack.Size == 0);
    CHECK(Says("マップ「inn」を作りました"));
    CHECK(DataOf(user).Document().Changed().size() == 1);
    CHECK(ReadFile(ContentFolder(root) / kNailer).find("\"capacity\": 10") != std::string::npos);

    LookDown(user, "inn");
    user.MoveOver({"list", "###new chests"});
    user.Press(MouseButton::Left);
    user.MoveTo(Math::Vec3{5, 0, 6});
    user.Release(MouseButton::Left);
    CHECK(user.Map().Document().Objects().objects.size() == 1);
    user.Command(KeyCode::S);
    user.Until([&] { return !user.Window().Saving(); });
    user.Settle();
    CHECK(ReadFile(ContentFolder(root) / "scenes/inn.json").find("\"chests\"") != std::string::npos);
    CHECK(ReadFile(ContentFolder(root) / kNailer).find("\"capacity\": 12") != std::string::npos);

    user.Window().Show(app::EditorWindow::Part::Data);
    REQUIRE(DataOf(user).GoTo("loot/kit.json"));
    user.Settle();
    user.Activate({"page", "###remove"});
    user.Settle();
    CHECK(Says("使っている所があるので、削除できません"));
    CHECK(Says("マップ  inn"));
}

TEST_CASE("no map is made while a list it goes into has changes that are not saved: one is asked to save them first") {
    const auto root = MakeTownWithData("window-new-map-unsaved");
    AddNewMap(root);
    const fs::path file = DescriptionPath(ProjectFolder(root));
    std::string description = ReadFile(file);
    for (const auto& [from, to] : std::vector<std::pair<std::string, std::string>>{
             {R"("trips/trips.json", "member": "trips")", R"("loot/loot.json", "member": "tables")"}, {"trips/{id}.json", "loot/{id}.json"}}) {
        description.replace(description.find(from), from.size(), to);
    }
    WriteFile(file, description);
    BuildGame(root);
    User user(root, ProjectFolder(root));
    user.Settle();
    user.Window().Show(app::EditorWindow::Part::Data);
    CopyCrate(user, "barn");
    user.Window().Show(app::EditorWindow::Part::Maps);
    user.Settle();
    AskNewMap(user, "inn");
    user.Settle();
    CHECK(Says("先に保存してください"));
    CHECK(Says("loot/loot.json"));
    user.Activate({OpenPopup(), "##width", "+"});
    user.Settle();
    CHECK(Says("41"));
    CHECK_FALSE(fs::exists(ContentFolder(root) / "maps/inn.json"));
}

TEST_CASE("no map is made when the game says no, a list changed meanwhile or another map was opened; why is said where it was asked") {
    const auto root = MakeTown("window-new-map-not");
    AddNewMap(root);
    BuildGame(root);
    AnswerInn(GivenOf(root), R"({"path": "maps/inn.json", "detail": "too small"})");
    const fs::path trips = ContentFolder(root) / "trips/trips.json";
    User user(root, ProjectFolder(root));
    user.Settle();
    WriteFile(WaitOf(root), "");
    AskNewMap(user, "inn");
    user.MoveTo(0, 0); // beside it: it is no longer looked at when the answer comes
    user.Click();
    user.Settle();
    CHECK(context->OpenPopupStack.Size == 0);
    fs::remove(WaitOf(root));
    user.Until([] { return Says("too small"); });
    AnswerInn(GivenOf(root), "");

    // The game keeps what it is asked before it waits: by then the lists have been read.
    const auto timesAsked = [&] {
        std::error_code none;
        int times = 0;
        for (const auto& one : fs::directory_iterator(GivenOf(root) / "asked_paths", none)) times += ReadFile(one.path()).find("trips/trips.json") != std::string::npos ? 1 : 0;
        return times;
    };
    const auto meanwhile = [&](const char* const why, const auto& happens) {
        WriteFile(WaitOf(root), "");
        const int before = timesAsked();
        user.Activate({OpenPopup(), "###now"});
        user.Until([&] { return timesAsked() > before; });
        happens();
        user.Settle();
        fs::remove(WaitOf(root));
        user.Until([&] { return Says(why); });
        user.Settle();
    };
    meanwhile("確認している間に、ファイルが変更されました", [&] { WriteFile(trips, ReadFile(trips) + "\n"); });
    meanwhile("確認している間に別のマップを開いた", [&] { user.Window().OpenMap("town"); });
    CHECK(user.Map().Document().Map().id == "town");
    CHECK(FilesUnder(Utf8(ContentFolder(root) / "maps-src")).empty());
    CHECK_FALSE(fs::exists(ContentFolder(root) / "maps/inn.json"));

    user.Activate({OpenPopup(), "###now"}); // with what was typed before
    user.Until([&] { return user.Window().Map() != nullptr && user.Map().Document().Map().id == "inn"; });
    user.Settle();

    // Nor is one removed so.
    user.Activate({"list", "###remove_map"});
    user.Settle();
    CHECK(Says("マップ「inn」を削除しますか？"));
    meanwhile("確認している間に、ファイルが変更されました", [&] { WriteFile(trips, ReadFile(trips) + "\n"); });
    meanwhile("確認している間に別のマップを開いた", [&] { user.Window().OpenMap("town"); });
    CHECK(fs::exists(ContentFolder(root) / "maps/inn.json"));
    CHECK(Says("マップ「inn」を削除しますか？")); // whichever is open by now
    user.Activate({OpenPopup(), "###now"});
    user.Until([] { return Says("マップ「inn」を削除しました"); });
    CHECK_FALSE(fs::exists(ContentFolder(root) / "maps/inn.json"));
    CHECK(user.Map().Document().Map().id == "town");
}

TEST_CASE("the map that is open is removed with what is not saved; another opens, and the next one of its id is empty") {
    const auto root = MakeTown("window-remove-map");
    AddNewMap(root);
    BuildGame(root);
    AnswerInn(GivenOf(root), "");
    User user(root, ProjectFolder(root));
    user.Settle();
    const auto opens = [&](const std::string& id) {
        user.Until([&] { return user.Window().Map() != nullptr && user.Map().Document().Map().id == id; });
        user.Settle();
    };
    const auto asksToRemoveOneWithAChest = [&] {
        LookDown(user, "inn");
        user.MoveOver({"list", "###new chests"});
        user.Press(MouseButton::Left);
        user.MoveTo(Math::Vec3{5, 0, 6});
        user.Release(MouseButton::Left);
        REQUIRE(user.Map().Document().Objects().objects.size() == 1);
        user.Activate({"list", "###remove_map"});
        user.Settle();
        user.Activate({OpenPopup(), "###now"});
    };
    AskNewMap(user, "inn");
    opens("inn");
    WriteFile(ContentFolder(root) / "maps/arenas.json", R"({"version": 1, "arenas": ["inn.json", "town.json", "bare.json"]})"); // it is the first
    user.Until([&] { return user.Window().Game()->maps.front().id == "inn"; });
    user.Settle();
    asksToRemoveOneWithAChest();
    opens("town");
    CHECK(context->OpenPopupStack.Size == 0);
    CHECK(Says("マップ「inn」を削除しました"));
    CHECK_FALSE(Says("マップ「inn」を作りました"));
    CHECK_FALSE(fs::exists(ContentFolder(root) / "maps/inn.json"));
    CHECK(ReadFile(ContentFolder(root) / "_editor/removed_maps/inn/_editor/unsaved/scenes/inn.json").find("\"chests\"") != std::string::npos);

    AskNewMap(user, "inn");
    opens("inn");
    CHECK(user.Map().Document().Objects().objects.empty());
    CHECK(context->OpenPopupStack.Size == 0); // no backup to ask about
    CHECK_FALSE(user.Map().Document().HasLeft());

    // Stopped on the way it stays open; a new one of its id takes its place, and nothing of it.
    fs::create_directories(ContentFolder(root) / "_editor/removed_maps/inn-2/scenes/inn.json"); // no file can be moved there
    asksToRemoveOneWithAChest();
    user.Until([] { return Says("書き込みが途中で止まりました"); });
    CHECK(user.Map().Document().Objects().objects.size() == 1);
    user.Tap(KeyCode::Escape);
    user.Settle();
    AskNewMap(user, "inn");
    user.Until([] { return Says("マップ「inn」を作りました"); });
    opens("inn");
    CHECK(user.Map().Document().Objects().objects.empty());
    CHECK_FALSE(user.Map().Document().HasLeft());
}

namespace {

// tag: how many files were asked for by now.
void ChooseGox(User& user, const std::uint64_t tag, const fs::path& file, const char* const until) {
    user.Activate({OpenPopup(), "###file"});
    user.MoveTo(0, 0); // beside it meanwhile: it opens again with the answer
    user.Click();
    user.Settle();
    CHECK(context->OpenPopupStack.Size == 0);
    W::FileDialogResult result;
    result.tag = tag;
    result.outcome = W::FileDialogOutcome::Chosen;
    result.path = Utf8(file);
    user.Window().Answer(result);
    user.Until([&] { return Says(until); });
    user.Settle();
}

} // namespace

TEST_CASE("the ground of a map that was made here is one of Goxel's: a file, its layers and what is to be looked at after it; what is on the map stays") {
    const auto root = MakeTown("window-terrain");
    AddNewMap(root);
    BuildGame(root);
    AnswerInn(GivenOf(root), "");
    WriteFile(root / "yard.gox", Gox({{"Ground", {{{0, 0, 0}, {40, 2, 24}}}}, {"Tower", {{{0, 2, 0}, {4, 9, 4}, 0x203040}}, false}}));
    WriteFile(root / "none.gox", "no file of Goxel's");
    User user(root, ProjectFolder(root));
    user.Settle();
    CHECK(Says("「town」の地形は変えられません"));
    AskNewMap(user, "inn");
    user.Until([&] { return user.Window().Map() != nullptr && user.Map().Document().Map().id == "inn"; });
    user.Settle();
    CHECK_FALSE(Says("の地形は変えられません"));
    const auto press = [&](const std::string& name) {
        user.Activate({OpenPopup(), name});
        user.Settle();
    };

    // A thing that is not saved: its place is of the ground before.
    LookDown(user, "inn");
    user.MoveOver({"list", "###new chests"});
    user.Press(MouseButton::Left);
    user.MoveTo(Math::Vec3{5, 0, 6});
    user.Release(MouseButton::Left);
    REQUIRE(user.Map().Document().Objects().objects.size() == 1);
    user.Activate({"list", "###terrain"});
    user.Settle();
    press("###now");
    CHECK(Says("先にファイルを選んでください"));
    ChooseGox(user, 1, root / "none.gox", "このファイルは読み込めません");
    ChooseGox(user, 2, root / "yard.gox", "Tower");
    CHECK(Says("Goxel で非表示"));
    CHECK(said.find("Goxel で非表示") == said.rfind("Goxel で非表示")); // of the tower alone
    CHECK(Says("yard.gox"));
    CHECK_FALSE(Says("地形を Goxel から更新"));
    press("###now");
    CHECK(Says("先に保存してください"));
    user.Tap(KeyCode::Escape);
    user.Settle();
    user.Command(KeyCode::S);
    user.Until([&] { return !user.Window().Saving(); });
    user.Settle();

    user.Activate({"list", "###terrain"});
    user.Until([] { return Says("Tower"); }); // it is known from before
    user.Settle();
    user.Activate({"layers", "###layer1"});
    user.Settle();
    const fs::path map = ContentFolder(root) / "maps/inn.json";
    const std::string before = ReadFile(map);
    // The game keeps what it is asked before it waits: by then the files have been read.
    const auto meanwhile = [&](const char* const why, const auto& happens) {
        const auto timesAsked = [&] {
            std::error_code none;
            int times = 0;
            for (const auto& one : fs::directory_iterator(GivenOf(root) / "asked_paths", none)) times += ReadFile(one.path()).find("maps/inn.json") != std::string::npos ? 1 : 0;
            return times;
        };
        WriteFile(WaitOf(root), "");
        const int asked = timesAsked();
        user.Activate({OpenPopup(), "###now"});
        user.Until([&] { return timesAsked() > asked; });
        happens();
        user.Settle();
        fs::remove(WaitOf(root));
        user.Until([&] { return Says(why); });
        user.Settle();
        CHECK(ReadFile(map) == before + "\n");
        CHECK_FALSE(fs::exists(ContentFolder(root) / "maps-src/inn/terrain.gox"));
    };
    meanwhile("ファイルが変更されました", [&] { WriteFile(map, before + "\n"); });
    meanwhile("確認している間に別のマップを開いた", [&] { user.Window().OpenMap("town"); });
    user.Window().OpenMap("inn");
    user.Settle();
    // What was chosen is chosen still, but not of a file that was drawn on since.
    WriteFile(root / "yard.gox", ReadFile(root / "yard.gox") + std::string(12, '\0'));
    const auto notChosen = [] {
        std::size_t count = 0;
        for (std::size_t at = said.find("[ ]"); at != std::string::npos; at = said.find("[ ]", at + 1)) ++count;
        return count;
    };
    const std::size_t others = notChosen();
    user.rest = std::chrono::milliseconds(50); // it is refused before a frame has shown that it was asked
    user.Activate({OpenPopup(), "###now"});
    user.rest = {};
    user.Until([&] { return Says("ファイルが変更されています") && notChosen() > others; });
    user.Settle();
    user.Activate({"layers", "###layer1"});
    user.Settle();

    user.Activate({OpenPopup(), "###now"});
    user.Until([] { return Says("マップ「inn」の地形を読み込みました"); });
    user.Settle();
    CHECK(Says("近くの地面へ移しました"));
    CHECK(user.Map().Document().Map().width == 20.0);
    CHECK(user.Map().Document().Objects().objects.size() == 1);
    CHECK_FALSE(user.Map().Document().HasLeft());
    CHECK(ReadFile(ContentFolder(root) / "maps-src/inn/terrain.voxel_grid.json").find("c_203040") != std::string::npos); // the tower's
    CHECK(ReadFile(ContentFolder(root) / "maps-src/inn/import.json").find("Tower") != std::string::npos);
    user.Activate({"list", "###terrain"});
    user.Settle();
    CHECK(Says("地形を Goxel から更新"));

    // With another open by then, that one stays.
    user.Window().OpenMap("town");
    user.Settle();
    user.Activate({OpenPopup(), "###now"});
    user.Until([] { return Says("マップ「inn」の地形を読み込みました"); });
    user.Settle();
    CHECK(user.Map().Document().Map().id == "town");
}

TEST_CASE("what the data says of a map is saved before its ground is another, stays with it, and is changed and saved after it") {
    const auto root = MakeTownWithAssets("window-terrain-data");
    AddMapSettings(root, "");
    AddNewMap(root);
    std::string description = ReadFile(DescriptionPath(ProjectFolder(root)));
    WriteFile(DescriptionPath(ProjectFolder(root)), description.insert(description.find(R"("width": "{width}")"), R"("lit": false, )"));
    BuildGame(root);
    AnswerInn(GivenOf(root), "");
    WriteFile(root / "yard.gox", Gox({{"Ground", {{{0, 0, 0}, {40, 2, 24}}}}}));
    User user(root, ProjectFolder(root));
    user.Settle();
    AskNewMap(user, "inn");
    user.Until([&] { return user.Window().Map() != nullptr && user.Map().Document().Map().id == "inn"; });
    user.Settle();
    const fs::path map = ContentFolder(root) / "maps/inn.json";
    const auto turnLight = [&] {
        user.Window().Show(app::EditorWindow::Part::Data);
        REQUIRE(DataOf(user).GoTo("maps/inn.json"));
        user.Settle();
        user.Activate({"page", "maps/inn.json", "lit", "###value"});
        user.Settle();
        user.Window().Show(app::EditorWindow::Part::Maps);
        user.Settle();
    };
    const auto save = [&] {
        user.Command(KeyCode::S);
        user.Until([&] { return !user.Window().Saving(); });
        user.Settle();
    };
    turnLight();
    user.Activate({"list", "###terrain"});
    user.Settle();
    ChooseGox(user, 1, root / "yard.gox", "Ground");
    user.Activate({OpenPopup(), "###now"});
    user.Settle();
    CHECK(Says("先に保存してください"));
    CHECK_FALSE(fs::exists(ContentFolder(root) / "maps-src/inn/terrain.gox"));
    user.Tap(KeyCode::Escape);
    user.Settle();
    save();
    user.Activate({"list", "###terrain"});
    user.Until([] { return Says("Ground"); });
    user.Settle();
    user.Activate({OpenPopup(), "###now"});
    user.Until([] { return Says("マップ「inn」の地形を読み込みました"); });
    user.Settle();
    CHECK(ReadFile(map).find("\"lit\": true") != std::string::npos);
    turnLight();
    save();
    CHECK(ReadFile(map).find("\"lit\": false") != std::string::npos);
    CHECK(user.Map().Document().Map().width == 20.0);
}

namespace {

// What the data has of a map's size and of where players start.
void AddMapPlaces(const fs::path& root) {
    std::string description = ReadFile(DescriptionPath(ProjectFolder(root)));
    const std::string before = R"({"name": "lit", "type": "boolean")";
    REQUIRE(description.find(before) != std::string::npos);
    WriteFile(DescriptionPath(ProjectFolder(root)), description.insert(description.find(before), R"(
        {"name": "width", "type": "number", "label": {"ja": "幅", "en": "Width"}, "unit": "m", "above": 0},
        {"name": "depth", "type": "number", "label": {"ja": "奥行き", "en": "Depth"}, "unit": "m", "above": 0},
        {"name": "spawns", "type": "list", "label": {"ja": "出現位置", "en": "Spawn points"}, "min": 2, "max": 64, "of": {"type": "group", "label": {"ja": "出現位置", "en": "Spawn point"}, "fields": [
            {"name": "position", "type": "position", "label": {"ja": "位置", "en": "Position"}, "unit": "m"},
            {"name": "yaw", "type": "angle", "label": {"ja": "向き", "en": "Direction"}, "initial": 0}]}}, )"));
}

fs::path MakeTownWithStarts(const std::string& name) {
    const auto root = MakeTownWithAssets(name);
    AddMapSettings(root, "");
    AddMapPlaces(root);
    WriteFile(ContentFolder(root) / "maps/town.json", R"({"version": 5, "id": "town", "map": "sample.map.town", "scene": "scenes/town.json", "width": 16, "depth": 16,
  "floor": 0.5, "sky": {"sun": 1.50}, "nav": {"surfaces": ["a"]},
  "spawns": [{"position": [2, 1, 12.00], "yaw": 0, "by": "hand"}, {"position": [4, 1, 13.50], "yaw": 1.50}]})");
    return root;
}

constexpr std::uint64_t kFirstStart = kMaxObjectId + 1;

std::vector<Placement> Starts(User& user) { return user.Map().Document().Map().spawns; }

} // namespace

TEST_CASE("where players start is chosen, dragged, copied and taken out as a thing is, also with things, and each is one step in its order") {
    const auto root = MakeTownWithStarts("window-starts");
    User user(root, ProjectFolder(root));
    user.Settle();
    LookDown(user);
    const auto before = Starts(user);
    const std::string chest = Data(user, 801);
    const auto drag = [&](const Math::Vec3 from, const Math::Vec3 by) {
        user.MoveTo(from);
        user.Press(MouseButton::Left);
        user.MoveTo(from + by * 0.5F);
        CHECK(Starts(user) == before);
        user.MoveTo(from + by);
        user.Release(MouseButton::Left);
    };
    const Math::Vec3 held{2.3F, 2.8F, 12.2F}; // where no arrow of a chest is
    drag(held, {-1, 0, 1});
    CHECK(user.Map().Chosen() == Ids{kFirstStart});
    CHECK(Says("出現位置 1"));
    CHECK(Starts(user)[0].at == Three{1, 1, 13});
    CHECK(Starts(user)[1] == before[1]);
    user.Command(KeyCode::Z);
    CHECK(Starts(user) == before);
    CHECK_FALSE(user.Map().CanUndo());
    CHECK(user.Map().CanRedo());
    user.Command(KeyCode::Y);
    CHECK(Starts(user)[0].at == Three{1, 1, 13});
    user.Command(KeyCode::Z);

    user.Map().Choose({801});
    user.Key(KeyCode::ShiftLeft, ButtonState::Pressed);
    drag(held, {-1, 0, 1});
    user.Key(KeyCode::ShiftLeft, ButtonState::Released);
    REQUIRE(Starts(user).size() == 3);
    CHECK(Starts(user)[2].at == Three{1, 1, 13});
    CHECK(user.Map().Chosen() == Ids{kFirstStart + 2});
    CHECK(Says("出現位置 3\ntown")); // as its title; how many there are is said too
    user.Tap(KeyCode::Delete);
    CHECK(Starts(user) == before);
    CHECK(user.Map().Chosen().empty());

    // With a thing: one step.
    user.Map().Choose({801, kFirstStart});
    drag(held, {0, 0, 1});
    CHECK(Starts(user)[0].at == Three{2, 1, 13});
    CHECK(PlaceOf(user, 801).at == Three{2, 1, 4});
    user.Command(KeyCode::Z);
    CHECK(Starts(user) == before);
    CHECK(Data(user, 801) == chest);
    user.Command(KeyCode::Z); // that one was taken out
    CHECK(Starts(user).size() == 3);
    user.Command(KeyCode::Y);
    user.Command(KeyCode::Y);
    CHECK(Starts(user)[0].at == Three{2, 1, 13});
    CHECK(PlaceOf(user, 801).at == Three{2, 1, 4});
    user.Command(KeyCode::Z);

    // All that are chosen.
    user.Map().Choose({kFirstStart, kFirstStart + 1});
    drag(held, {0, 0, 1});
    CHECK(Starts(user)[0].at == Three{2, 1, 13});
    CHECK(Starts(user)[1].at == Three{4, 1, 14.5});
    user.Command(KeyCode::Z);
    user.Map().Choose({kFirstStart, kFirstStart + 1});
    user.Tap(KeyCode::Delete);
    CHECK(Starts(user).empty());
    user.Command(KeyCode::Z);
    user.MoveOver({"list", "###" + user.Map().Document().KindOfStarts().kind}); // they are listed

    // Into the wall it does not go.
    user.Map().Choose({804});
    drag(held, {3.9F, 0, 0});
    CHECK(Starts(user) == before);
    CHECK(Says("壁か地面の中には置けません"));
}

TEST_CASE("a map's size is changed beside it while it stays open: the same as on its page, in the order of the steps, also after a save") {
    const auto root = MakeTownWithStarts("window-map-size");
    BuildGame(root);
    WriteFile(GivenOf(root) / "given_answer.json", R"({"schema": "gyo.check_answer", "version": 1, "checked": ["scenes/town.json", "maps/town.json"], "problems": []})");
    User user(root, ProjectFolder(root));
    user.Settle();
    const auto* const open = &user.Map();
    const std::string chest = Data(user, 801);
    const auto widest = [] {
        float x = 0;
        for (const R::Instance3D& piece : pieces) x = std::max(x, (Math::TransformPoint(piece.world, {0.5F, 0, 0}) - Math::TransformPoint(piece.world, {-0.5F, 0, 0})).x);
        return x;
    };
    CHECK(widest() == doctest::Approx(16));
    user.Enter({"properties", "maps/town.json", "width", "##value"}, "24");
    user.Tap(KeyCode::Enter);
    user.Settle();
    CHECK(user.Map().Document().Map().width == 24.0);
    CHECK(widest() == doctest::Approx(24)); // the floor
    user.Map().Choose({801});
    user.Settle();
    user.Enter({"properties", "801", "slots", "##value"}, "9");
    user.Tap(KeyCode::Enter);
    user.Window().Show(app::EditorWindow::Part::Data);
    REQUIRE(DataOf(user).GoTo("maps/town.json"));
    user.Settle();
    user.Enter({"page", "maps/town.json", "depth", "##value"}, "20");
    user.Tap(KeyCode::Enter);
    user.Window().Show(app::EditorWindow::Part::Maps);
    user.Settle();
    CHECK(user.Map().Document().Map().depth == 20.0);

    user.Command(KeyCode::S);
    user.Until([&] { return !user.Window().Saving(); });
    user.Settle();
    const std::string saved = ReadFile(ContentFolder(root) / "maps/town.json");
    CHECK(saved.find("\"width\": 24") != std::string::npos);
    for (const char* const same : {R"("sky": {"sun": 1.50})", R"("nav": {"surfaces": ["a"]})", R"({"position": [2, 1, 12.00], "yaw": 0, "by": "hand"})"}) CHECK(saved.find(same) != std::string::npos);
    CHECK(ReadFile(ContentFolder(root) / kPath).find("\"slots\": 9") != std::string::npos);
    CHECK(&user.Map() == open);

    user.Command(KeyCode::Z);
    CHECK(user.Map().Document().Map().depth == 16.0);
    CHECK(Data(user, 801) != chest);
    user.Command(KeyCode::Z);
    CHECK(Data(user, 801) == chest);
    CHECK(user.Map().Document().Map().width == 24.0);
    user.Command(KeyCode::Z);
    CHECK(user.Map().Document().Map().width == 16.0);
    CHECK_FALSE(user.Map().CanUndo());
    user.Settle();
    CHECK(widest() == doctest::Approx(16));
    CHECK(&user.Map() == open);

    // Given up while it is typed.
    user.Map().Choose({});
    user.Settle();
    user.Enter({"properties", "maps/town.json", "width", "##value"}, "30");
    user.Tap(KeyCode::Escape);
    user.Settle();
    CHECK(user.Map().Document().Map().width == 16.0);
    CHECK_FALSE(user.Map().CanUndo());
}

TEST_CASE("a map's file that is changed elsewhere after it was saved here is followed, and where players start can still be taken hold of") {
    const auto root = MakeTownWithStarts("window-starts-outside");
    BuildGame(root);
    WriteFile(GivenOf(root) / "given_answer.json", R"({"schema": "gyo.check_answer", "version": 1, "checked": ["maps/town.json"], "problems": []})");
    const fs::path file = ContentFolder(root) / "maps/town.json";
    User user(root, ProjectFolder(root));
    user.Settle();
    user.Enter({"properties", "maps/town.json", "depth", "##value"}, "20");
    user.Tap(KeyCode::Enter);
    user.Command(KeyCode::S);
    user.Until([&] { return !user.Window().Saving(); });
    user.Settle();
    const auto write = [&](const std::string& was, const std::string& now) {
        std::string text = ReadFile(file);
        REQUIRE(text.find(was) != std::string::npos);
        WriteFile(file, text.replace(text.find(was), was.size(), now));
    };
    write("\"width\": 16", "\"width\": 24");
    user.Until([&] { return user.Map().Document().Map().width == 24.0; });
    CHECK(user.Map().Document().Map().depth == 20.0);
    write("\"floor\": 0.5", "\"floor\": 0.25");
    user.Until([&] { return user.Window().Map() != nullptr && user.Map().Document().Map().floor == 0.25; });
    user.Settle();
    CHECK(user.Map().Document().Starts().size() == 2);

    // Of no list any more, and there still: it stays open, without what its file says.
    user.Map().Choose({kFirstStart});
    WriteFile(ContentFolder(root) / "maps/arenas.json", R"({"version": 1, "arenas": ["bare.json"]})");
    user.Until([&] { return user.Map().Document().Starts().empty(); });
    CHECK(user.Map().Chosen().empty());
    CHECK(user.Map().Document().Objects().Find(801) != nullptr);
}

TEST_CASE("beside a map it is said that a sound of its could not be played, and when none of where players start can be read they are listed") {
    const auto root = MakeTownWithStarts("window-map-says");
    const fs::path file = DescriptionPath(ProjectFolder(root));
    std::string description = ReadFile(file);
    const std::string clip = R"("label": {"ja": "流す音", "en": "Sound"}, "list": "sounds"})";
    REQUIRE(description.find(clip) != std::string::npos);
    WriteFile(file, description.replace(description.find(clip) + clip.size() - 1, 1, R"(, "listen": {"volume": "volume", "group": "group"}},
                {"name": "group", "type": "choice", "label": {"ja": "組", "en": "Group"}, "choices": [{"value": "effects", "label": {"ja": "効果", "en": "Effects"}}], "initial": "effects"})"));
    std::string map = ReadFile(ContentFolder(root) / "maps/town.json");
    map.replace(map.find("1.50}]"), 6, "\"east\"}]").insert(1, R"("ambience": {"clip": "sample.step", "volume": 1, "group": "effects"}, )");
    WriteFile(ContentFolder(root) / "maps/town.json", map);
    WriteFile(ContentFolder(root) / "audio/step.wav", "no sound");
    User user(root, ProjectFolder(root), true);
    user.Settle();
    user.Activate({"properties", "maps/town.json", "ambience", "clip", "###field.listen"});
    user.Settle();
    CHECK(Says("この音を鳴らせませんでした"));
    CHECK(user.Map().Document().Starts().empty());
    CHECK(Says("出現位置"));
}

TEST_CASE("one save takes a map's file and its things; too few places to start at stay a draft, and where one is wrong is gone to on the map") {
    const auto root = MakeTownWithStarts("window-starts-save");
    BuildGame(root);
    WriteFile(GivenOf(root) / "given_answer.json", R"({"schema": "gyo.check_answer", "version": 1, "checked": ["scenes/town.json", "maps/town.json"], "problems": []})");
    const fs::path map = ContentFolder(root) / "maps/town.json";
    User user(root, ProjectFolder(root));
    user.Settle();
    const auto save = [&] {
        user.Command(KeyCode::S);
        user.Until([&] { return !user.Window().Saving(); });
        user.Settle();
    };
    user.Map().Choose({kFirstStart, 803});
    user.Settle();
    user.Tap(KeyCode::Delete);
    user.Settle();
    CHECK(Starts(user).size() == 1);
    const std::string before = ReadFile(map);
    save();
    CHECK(ReadFile(map) == before);
    CHECK(Says("2 個以上にしてください"));
    user.Command(KeyCode::Z);
    CHECK(Starts(user).size() == 2);
    CHECK(user.Map().Document().Objects().Find(803) != nullptr);

    user.Map().Choose({kFirstStart + 1});
    user.Settle();
    user.Enter({"properties", "maps/town.jsonspawns[1]", "yaw", "##value"}, "90");
    user.Tap(KeyCode::Enter);
    user.Map().Choose({801});
    user.Settle();
    user.Enter({"properties", "801", "slots", "##value"}, "9");
    user.Tap(KeyCode::Enter);
    save();
    CHECK(ReadFile(map).find("\"yaw\": 1.5707") != std::string::npos);
    CHECK(ReadFile(ContentFolder(root) / kPath).find("\"slots\": 9") != std::string::npos);
}

TEST_CASE("what is wrong with a place to start at is said, and is gone to on the map and not in the data") {
    const auto root = MakeTownWithStarts("window-starts-wrong");
    std::string map = ReadFile(ContentFolder(root) / "maps/town.json");
    WriteFile(ContentFolder(root) / "maps/town.json", map.replace(map.find("[4, 1, 13.50]"), 13, "[6.5, 1, 13.50]"));
    User user(root, ProjectFolder(root));
    user.Settle();
    user.Until([&] { return !user.Map().Wrong().empty(); });
    user.Activate({"bar", "###problems"});
    user.Settle();
    CHECK(Says("出現位置 2 が壁の中です"));
    user.Activate({"problems", "###0"});
    user.Settle();
    CHECK_FALSE(user.Window().ShowsData());
    CHECK(user.Map().Chosen() == Ids{kFirstStart + 1});
}

TEST_CASE("another ground takes the steps of the map's file with it, and what is changed then is saved") {
    const auto root = MakeTownWithAssets("window-terrain-starts");
    AddMapSettings(root, "");
    AddMapPlaces(root);
    AddNewMap(root);
    BuildGame(root);
    AnswerInn(GivenOf(root), "");
    WriteFile(root / "yard.gox", Gox({{"Ground", {{{0, 0, 0}, {40, 2, 24}}}}}));
    User user(root, ProjectFolder(root));
    user.Settle();
    AskNewMap(user, "inn");
    user.Until([&] { return user.Window().Map() != nullptr && user.Map().Document().Map().id == "inn"; });
    user.Settle();
    const auto turn = [&](const std::string& degrees) {
        user.Map().Choose({kFirstStart});
        user.Settle();
        user.Enter({"properties", "maps/inn.jsonspawns[0]", "yaw", "##value"}, degrees);
        user.Tap(KeyCode::Enter);
        user.Command(KeyCode::S);
        user.Until([&] { return !user.Window().Saving(); });
        user.Settle();
    };
    turn("90");
    CHECK(user.Map().CanUndo());
    user.Activate({"list", "###terrain"});
    user.Settle();
    ChooseGox(user, 1, root / "yard.gox", "Ground");
    user.Activate({OpenPopup(), "###now"});
    user.Until([] { return Says("マップ「inn」の地形を読み込みました"); });
    user.Settle();
    const auto after = Starts(user);
    CHECK_FALSE(user.Map().CanUndo());
    user.Command(KeyCode::Z);
    CHECK(Starts(user) == after);
    turn("45");
    CHECK_FALSE(Says("外で変"));
    CHECK(ReadFile(ContentFolder(root) / "maps/inn.json").find("\"yaw\": 0.7853") != std::string::npos);
}

TEST_CASE("steps of two histories go back in the order they were made in, and what was taken back elsewhere is passed over") {
    using level::gui::StepOrder;
    StepOrder order({1, 0}, {1, 0});
    order.See({2, 0}, {1, 0});
    order.See({2, 0}, {2, 0});
    order.See({3, 0}, {3, 0}); // of both at once
    const auto is = [](const StepOrder::Which which, const bool scene, const bool file) { return which.scene == scene && which.file == file; };
    CHECK(is(order.ToUndo({3, 0}, {3, 0}), true, true));
    CHECK(is(order.ToUndo({2, 3}, {2, 3}), false, true));
    CHECK(is(order.ToRedo({2, 3}, {2, 3}), true, true));
    CHECK(is(order.ToUndo({2, 3}, {1, 2}), true, false)); // the file's was taken back on its page
    CHECK(is(order.ToUndo({1, 2}, {1, 2}), true, false)); // from before what is known
    CHECK(is(order.ToRedo({1, 2}, {1, 2}), true, false));
    order.See({4, 0}, {1, 2}); // another way from there
    CHECK(is(order.ToUndo({4, 0}, {1, 2}), true, false));
    // The scene was read again: its numbers begin anew.
    order.See({0, 0}, {1, 2});
    CHECK(is(order.ToUndo({0, 0}, {1, 2}), false, false));
    order.See({2, 0}, {1, 2});
    CHECK(is(order.ToUndo({2, 0}, {1, 2}), true, false));
    StepOrder other;
    other.See({1, 0}, {1, 0});
    CHECK((is(other.ToUndo({1, 0}, {1, 0}), true, true) && is(other.ToRedo({1, 0}, {1, 0}), false, false)));
    other.See({0, 0}, {1, 0});
    other.See({1, 0}, {1, 0});
    CHECK(is(other.ToUndo({1, 0}, {1, 0}), true, false));
}

TEST_CASE("a sound that a map is given and not saved is in use there") {
    const auto root = MakeTownWithAssets("window-map-sound");
    AddMapSettings(root, R"("ambience": {"clip": "sample.step", "volume": 1}, )");
    WriteFile(ContentFolder(root) / kSounds, PlayedText(R"({"clip": "sample.door", "volume": 1.0, "group": "effects"})"));
    OnAsset on(root, "example.audio.click");
    CHECK_FALSE(Says("使っている所があるので削除できません"));
    on.user.Window().Show(app::EditorWindow::Part::Data);
    REQUIRE(DataOf(on.user).GoTo("maps/town.json"));
    on.user.Settle();
    on.Press({"page", "maps/town.json", "ambience", "clip", "##value"});
    on.Press({"##Combo_00", "###example.audio.click"});
    CHECK(on.At("maps/town.json").find("click") == std::string::npos);
    on.user.Window().Show(app::EditorWindow::Part::Assets);
    on.user.Settle();
    CHECK(Says("使っている所があるので削除できません"));
    CHECK(Says("マップの設定  town"));
}

TEST_CASE("a game with kinds of data and none of assets keeps the choice between its maps and its data") {
    const auto root = MakeTownWithData("window-assets-none");
    const fs::path path = DescriptionPath(ProjectFolder(root));
    const std::string description = ReadFile(path);
    WriteFile(path, description.substr(0, description.rfind(',', description.find("\"assets\": {"))) + "}");
    User user(root, ProjectFolder(root));
    user.Settle();
    CHECK(user.Window().Assets() == nullptr);
    user.Activate({"bar", "###window.data"});
    user.Settle();
    CHECK(user.Window().ShowsData());
}

TEST_CASE("while everything is saved, nothing is taken back or done again in the assets, nor in the map behind them") {
    const auto root = MakeTownWithAssets("window-assets-saving");
    BuildGameWithData(root);
    OnAsset on(root, "example.audio.click");
    for (const std::string name : {"growl", "roar"}) {
        on.Import(name + ".wav", WavOf(kLoud));
        on.user.Enter({"properties", "###asset.maker_name"}, "Mika");
        on.Press({"list", "###import_now"});
    }
    on.user.Command(KeyCode::Z);
    on.user.Settle();
    const auto click = [&](const char* const button) {
        on.user.MoveOver({"bar", button});
        on.user.Click();
        on.user.Settle();
    };
    const auto isAsBefore = [&] { return on.Has("audio/growl.wav") && !on.Has("audio/roar.wav"); };
    REQUIRE((isAsBefore() && on.Assets().CanUndo() && on.Assets().CanRedo()));
    on.user.Window().Show(app::EditorWindow::Part::Maps);
    on.user.Settle();
    on.user.Map().Choose({804});
    on.user.Tap(KeyCode::Delete);
    on.user.Window().Show(app::EditorWindow::Part::Assets);
    WriteFile(WaitOf(root), "");
    on.user.Command(KeyCode::S);
    on.user.Settle();
    REQUIRE(on.user.Window().Saving());
    on.user.Command(KeyCode::Z);
    CHECK(on.user.Map().Document().Objects().Find(804) == nullptr);
    for (const char* const button : {"###window.undo", "###window.redo"}) {
        click(button);
        CHECK(isAsBefore());
    }
    fs::remove(WaitOf(root));
    on.user.Until([&] { return !on.user.Window().Saving(); });
    on.user.Settle();
    click("###window.redo");
    CHECK(on.Has("audio/roar.wav"));
}

TEST_CASE("of assets only what can be done is offered: sounds come in, another's work with its license, and a model has the pictures it names") {
    const auto root = MakeTownWithAssets("window-assets-offered");
    const fs::path content = ContentFolder(root);
    WriteFile(content / "weapons/bow/held/models/Held.fbx", Fbx("../pictures/Gone.png"));
    WriteFile(content / "weapons/bow/held/pictures/left.png", Png(4, 2, 'a'));
    OnAsset on(root, "example.model.bow");
    CHECK(Says("Gone.png"));
    CHECK_FALSE(Says("click")); // a sound is not among the models
    on.Go("example.picture.bow.sheet");
    CHECK(Says("使っている所はありません"));
    CHECK_FALSE(on.Assets().GoTo("weapons/bow/held/pictures/left.png")); // it is a problem, and pictures do not come in yet
    on.Press({"properties", "###replace"});
    on.Choose("tall.png", Png(4, 2000, 'b')); // seen beside the other, which leaves half of its part empty
    CHECK(std::ranges::any_of(context->Windows, [](const ImGuiWindow* one) { return one->WasActive && std::string_view(one->Name).find("/picture_") != std::string_view::npos && one->ContentSize.y > one->Size.y * 0.75F; }));
    on.Go("example.audio.click");
    on.Press({"properties", "###replace"});
    on.Choose("louder.wav", WavOf(3 * kLoud));
    on.Press({"replacing", "###who"});
    on.Press({"##Combo_00", "###who2"});
    on.user.Enter({"replacing", "###asset.maker_author"}, "Kai");
    on.Press({"replacing", "###replace_now"});
    CHECK(on.At("audio/click.wav") == WavOf(kLoud));
    on.user.Enter({"replacing", "###asset.maker_license"}, "CC0");
    on.user.Enter({"replacing", "###asset.maker_from"}, "https://example.com");
    on.Press({"replacing", "###replace_now"});
    CHECK(on.At("audio/click.wav") == WavOf(3 * kLoud));
    on.Press({"list", "###import"});
    CHECK_FALSE(Says("手に持つ動き"));
}

TEST_CASE("of a model's two pictures only the one that is exchanged is seen as the new one") {
    const auto root = MakeTownWithAssets("window-assets-two-pictures");
    const fs::path content = ContentFolder(root);
    WriteFile(content / "weapons/bow/held/models/Held.fbx", FbxOfTwo("../pictures/Sheet.png", "../pictures/Strap.png"));
    WriteFile(content / "weapons/bow/held/pictures/Strap.png", Png(4, 2, 's'));
    std::string catalog = ReadFile(content / "asset_catalog.json");
    const std::string one = R"({"id": "example.picture.bow.sheet")";
    WriteFile(content / "asset_catalog.json", catalog.insert(catalog.find(one), R"({"id": "example.picture.bow.strap", "type": "image", "path": "weapons/bow/held/pictures/Strap.png"}, )"));
    OnAsset on(root, "example.model.bow");
    CHECK(PicturesShown() == std::vector<char>{'a', 's'});
    on.Press({"properties", kSheet, "###replace"});
    on.Choose("new.png", Png(4, 2, 'b'));
    CHECK(PicturesShown() == std::vector<char>{'a', 'b', 's', 's'});
}

TEST_CASE("the bar has room in a window of 1280 for all workspaces, the data's arrows and a draft") {
    const auto root = MakeTownWithAssets("window-bar-room");
    User user(root, ProjectFolder(root));
    user.Settle();
    user.Map().Choose({804});
    user.Tap(KeyCode::Delete);
    user.Command(KeyCode::S); // the game is not built
    user.Until([&] { return !user.Window().Saving(); });
    user.Window().Show(app::EditorWindow::Part::Data);
    user.World().ResourceMut<C::CameraTargetSizes>()->Set(C::kMainTarget, C::TargetSize{{1280, 900}, 1.0F});
    context->Style.HoverStationaryDelay = context->Style.HoverDelayShort = 0;
    bool isShortened = false;
    for (const Language language : {Language::Japanese, Language::English}) {
        CAPTURE(static_cast<int>(language));
        user.Window().Speak(language);
        user.Settle();
        REQUIRE(user.Map().Document().WhereKept() == KeptIn::Draft);
        CHECK(Says(language == Language::English ? "No problems" : "問題なし")); // wider than a count of them
        CHECK(Says(language == Language::English ? "Draft (" : "下書き（"));
        CHECK(PartOf({"bar"}).ScrollMax.x == 0);
        const std::string whole = language == Language::English ? "Draft (not in the game yet)" : "下書き（ゲームには未反映）";
        if (Says(whole)) continue;
        isShortened = true;
        // Left of the first button, in the middle of its height.
        user.MoveOver({"bar", "###window.undo"});
        static_cast<void>(user.WidthOf(IdOf({"bar", "###window.undo"})));
        user.MoveBy(-context->Style.ItemSpacing.x - 4, 10);
        user.Until([&] { return Says(whole); });
    }
    CHECK(isShortened);
}

TEST_CASE("in both languages what is said of assets has its room") {
    const auto root = MakeTownWithClips("window-assets-room");
    OnAsset on(root, "example.model.bow");
    // From the folder the test runs in: where a path is broken into lines is not to depend on where the tests were built.
    on.outside = fs::relative(on.outside);
    const auto fits = [&](const std::string& part) {
        CAPTURE(part);
        CHECK(PartOf({part}).ScrollMax.x == 0);
        // The picture of a model has four corners as a letter has, and what is written on it is over it.
        const bool isOnModel = part == "view" && on.Assets().Place() == "example.model.bow" && FindPart("replacing") == nullptr;
        if (!isOnModel) CHECK(IsTextApart(PartOf({part})));
    };
    for (const Language language : {Language::Japanese, Language::English}) {
        on.user.Window().Speak(language);
        for (const std::string id : {"example.model.bow", "example.clip.bow.load", "example.picture.bow.sheet", "example.audio.click"}) {
            CAPTURE(id);
            on.Go(id);
            CHECK(PartOf({"editor"}).ScrollMax.y == 0); // the hints are whole
            if (id == "example.clip.bow.load") {
                for (const std::string part : {"list", "timeline", "properties"}) fits(part);
                on.Press({"properties", "###strip0"});
                CHECK(FindPart("properties") != nullptr);
                for (const std::string part : {"timeline", "properties"}) fits(part);
                continue;
            }
            for (const std::string part : {"editor", "bar", "list", "names", "view", "properties"}) fits(part);
            if (id == "example.model.bow") continue;
            on.Press({"properties", "###replace"});
            on.Choose("a_file_with_quite_a_long_name.png", id == "example.audio.click" ? WavOf(kLoud) : Png(8, 4, 'b'));
            for (const std::string part : {"editor", "view", "properties", "replacing"}) fits(part);
            on.Press({"replacing", "###stop"});
        }
        on.Import("a_file_with_quite_a_long_name.wav", WavOf(kLoud));
        for (const std::string part : {"editor", "list", "view", "properties"}) fits(part);
        on.Press({"list", "###stop"});
    }
}
