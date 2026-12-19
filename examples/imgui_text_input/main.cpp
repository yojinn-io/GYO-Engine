// Dear ImGui's text fields on a real window, for pressing an input method once (tools-port declaration, section 6.1,
// T0's machine check): a one-line field focused at the start, a second one lower down and a multi-line one. Each
// change of the input method's composition, each committed text and each change of what Dear ImGui asks of the input
// method (input's TextInputRequest) is logged with its code points, so the log says what arrived even where the
// console shows other characters. Composed as a tool's Product (plugins/imgui's README): the document World with
// world_imgui and sdl_window, the render World (extractFrom the document World) with imgui_render and sdl_gpu.
//
//   gyo_example_imgui_text_input             type into the fields with the input method; Escape closes
//   gyo_example_imgui_text_input --frames N  closes after N frames (ctest, label gpu)
// Exit code 1 when no frame was shown or a frame or a window request failed.

#include "engine/base/Log.hpp"
#include "engine/camera/Camera.hpp"
#include "engine/input/Input.hpp"
#include "engine/kernel/Kernel.hpp"
#include "engine/orchestration/Orchestration.hpp"
#include "engine/transform/Transform.hpp"
#include "engine/window/Window.hpp"
#include "plugins/sdl_gpu/SDLGPUPlugin.hpp"
#include "plugins/sdl_window/SDLWindowPlugin.hpp"
#include "plugins/world_imgui/WorldImguiPlugin.hpp"

#include <array>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <string>
#include <string_view>
#include <utility>

#include <imgui.h>

namespace {

namespace C = GYO::Engine::Camera;
namespace G = GYO::Plugins::SDLGPU;
namespace I = GYO::Engine::Input;
namespace K = GYO::Kernel;
namespace O = GYO::Engine::Orchestration;
namespace T = GYO::Engine::Transform;
namespace W = GYO::Engine::Window;

constexpr K::EntityId kUiCamera = 1;

// The example's own state: frames left before it closes itself (-1: never), the frame count, the fields' text and the
// last TextInputRequest logged.
struct Probe {
    static constexpr bool kInSummary = false;
    std::int64_t framesLeft = -1;
    std::int64_t frame = 0;
    std::array<char, 256> first{};
    std::array<char, 256> second{};
    std::array<char, 1024> lines{};
    I::TextInputRequest logged{};
    bool requestLogged = false;
    float scaleLogged = 0.0F;
};

void Note(const std::string& text) { ::GYO::Engine::Base::Log(::GYO::Engine::Base::LogLevel::Info, "imgui_text_input", text); }

// The text in quotes, then each code point as U+XXXX (a console on another code page shows other characters).
std::string Shown(const std::string_view text) {
    std::string out = "\"" + std::string(text) + "\" [";
    std::size_t i = 0;
    bool first = true;
    while (i < text.size()) {
        const auto lead = static_cast<unsigned char>(text[i]);
        const std::size_t length = lead < 0x80 ? 1 : (lead >> 5) == 0x6 ? 2 : (lead >> 4) == 0xE ? 3 : (lead >> 3) == 0x1E ? 4 : 1;
        std::uint32_t point = length == 1 ? lead : lead & (0x7F >> length);
        for (std::size_t k = 1; k < length && i + k < text.size(); ++k) point = (point << 6) | (static_cast<unsigned char>(text[i + k]) & 0x3F);
        std::array<char, 16> code{};
        std::snprintf(code.data(), code.size(), "U+%04X", static_cast<unsigned>(point));
        out += (first ? "" : " ") + std::string(code.data());
        first = false;
        i += length;
    }
    return out + "]";
}

K::SystemResult Widgets(K::ResMut<Probe> probe, K::ResMut<W::WindowRequest> window, K::Res<I::ButtonInput<I::KeyCode>> keys) {
    Probe& p = probe.Get();
    ++p.frame;
    if (keys->JustPressed(I::KeyCode::Escape)) window->close = true;
    if (p.framesLeft > 0 && --p.framesLeft == 0) window->close = true;

    ImGui::SetNextWindowPos(ImVec2(24, 24), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(720, 520), ImGuiCond_FirstUseEver);
    ImGui::Begin("IME check / 入力メソッドの確認 / 輸入法確認");
    ImGui::TextWrapped("Turn the input method on (Microsoft IME Japanese, or Chinese), type a word, convert it, pick a "
                       "candidate and commit. Watch: the candidate window sits at the caret of the focused field, the "
                       "composition is drawn at the caret, the committed text lands in the field. Escape closes.");
    ImGui::Separator();
    // Focused at the start: the input method can be used without a click.
    if (p.frame == 2) ImGui::SetKeyboardFocusHere();
    ImGui::InputText("first", p.first.data(), p.first.size());
    ImGui::Dummy(ImVec2(0, 120));
    ImGui::InputText("second (lower)", p.second.data(), p.second.size());
    ImGui::InputTextMultiline("lines", p.lines.data(), p.lines.size(), ImVec2(-1, 160));
    ImGui::End();
    return {};
}

// What the backend wrote this frame and what Dear ImGui asked for at the end of the last one.
K::SystemResult Record(K::ResMut<Probe> probe, K::MessageReader<I::TextComposition> compositions, K::MessageReader<I::TextCommitted> commits,
                       K::Res<I::TextInputRequest> request, K::Res<W::WindowState> state) {
    Probe& p = probe.Get();
    if (state->known && state->scaleFactor != p.scaleLogged) {
        p.scaleLogged = state->scaleFactor;
        Note("window " + std::to_string(state->physicalSize.x) + "x" + std::to_string(state->physicalSize.y) + " px, scale " +
             std::to_string(state->scaleFactor));
    }
    for (const I::TextComposition* c : compositions.Read()) {
        Note("frame " + std::to_string(p.frame) + ": composition " + Shown(c->text) + " cursor byte " + std::to_string(c->cursorByte) +
             ", selection bytes " + std::to_string(c->selectionBytes));
    }
    for (const I::TextCommitted* c : commits.Read()) Note("frame " + std::to_string(p.frame) + ": committed " + Shown(c->text));
    const I::TextInputRequest& now = *request;
    if (!p.requestLogged || !(now == p.logged)) {
        p.logged = now;
        p.requestLogged = true;
        Note("frame " + std::to_string(p.frame) + ": text input " + (now.enabled ? "on" : "off") + ", area (" +
             std::to_string(now.areaPosition.x) + ", " + std::to_string(now.areaPosition.y) + ") size (" + std::to_string(now.areaSize.x) +
             ", " + std::to_string(now.areaSize.y) + "), caret " + std::to_string(now.cursorOffset) + " (logical pixels)");
    }
    return {};
}

K::SystemOptions InUpdate(std::string name) {
    K::SystemOptions options;
    options.name = std::move(name);
    K::Mount mount;
    mount.schedule = std::string(O::DefaultSchedules::frame);
    mount.stage = std::string(O::DefaultSchedules::update);
    options.mounts.push_back(std::move(mount));
    return options;
}

O::ProductDescription Describe(const std::int64_t frames) {
    O::WorldDescription document;
    document.name = "Document";
    document.units = {"entity_ids", "world_time", "transform", "camera", "input", "window", "window_camera", "world_render", "world_imgui",
                      "sdl_window"};
    GYO::Plugins::WorldImgui::WorldImguiOptions imgui;
    imgui.settingsDirectory.reset();
    imgui.settingsApplication.clear();  // imgui.ini not kept: every run starts with the same layout
    document.options.Set(std::move(imgui));
    document.build = [frames](O::WorldSetup& setup) {
        K::Registrar& r = setup.Registrar();
        r.Resource<Probe>({.name = "Probe"});
        r.AddSystem<&Widgets>(InUpdate("Widgets"));
        r.AddSystem<&Record>(InUpdate("Record"));
        setup.Prepare([frames](K::World& w) -> GYO::Engine::Base::Result<void, O::OrchestrationError> {
            Probe probe;
            probe.framesLeft = frames;
            w.SetResource(std::move(probe));
            // The camera the UI is drawn over: 2D, on the window.
            w.Insert(kUiCamera, C::Camera{});
            w.Insert(kUiCamera, C::Camera2d{});
            w.Insert(kUiCamera, C::kMainTarget);
            w.Insert(kUiCamera, C::Projection{C::OrthographicProjection::Default2d()});
            w.Insert(kUiCamera, C::ComputedCamera{});
            w.Insert(kUiCamera, C::CameraView{});
            const T::Transform at;
            w.Insert(kUiCamera, at);
            w.Insert(kUiCamera, T::GlobalTransform{T::ToMatrix(at)});
            return {};
        });
    };
    O::WorldDescription render;
    render.name = "Render";
    render.extractFrom = "Document";
    render.units = {"entity_ids", "render_world", "camera_render", "imgui_render", "sdl_gpu"};

    O::ProductDescription description;
    description.name = "imgui_text_input_example";
    W::WindowSettings settings;
    settings.title = "imgui_text_input";
    settings.size = {1280, 720};
    description.options.Set(settings);
    description.worlds.push_back(std::move(document));
    description.worlds.push_back(std::move(render));
    return description;
}

void LogError(const std::string& text) { ::GYO::Engine::Base::Log(::GYO::Engine::Base::LogLevel::Error, "example", text); }

} // namespace

int main(int argc, char** argv) {
    std::int64_t frames = -1;
    for (int i = 1; i < argc; ++i) {
        const std::string_view argument(argv[i]);
        if (argument == "--frames" && i + 1 < argc) {
            frames = std::stoll(argv[++i]);
        } else {
            LogError("unknown argument '" + std::string(argument) + "' (--frames N)");
            return 2;
        }
    }
    auto built = O::Product::Build(Describe(frames), O::MakeRegisteredUnits());
    if (!built) {
        const O::ProductStartupReport& report = built.error();
        std::string text = "the Product did not start: " + report.message + (report.detail.empty() ? "" : "\n" + report.detail);
        for (const O::UnitReportedError& unit : report.unitErrors) text += "\n" + unit.unit + ": " + unit.code + ": " + unit.message;
        LogError(text);
        return 1;
    }
    std::unique_ptr<O::Product> product = std::move(built).value();
    const auto* gpu = std::as_const(product->Buffer()).Find<G::SDLGPUStatus>();
    const auto* pump = std::as_const(product->Buffer()).Find<GYO::Plugins::SDLWindow::SDLWindowPump>();
    const O::RunnerExit exit = product->Run();
    if (exit.code == O::RunnerExitCode::Failure) {
        LogError(exit.reason);
        return 1;
    }
    bool failed = false;
    if (gpu != nullptr && gpu->FramesFailed() > 0) {
        LogError("drawing: " + std::to_string(gpu->FramesFailed()) + " frames failed; last: " + gpu->LastFailure());
        failed = true;
    }
    if (pump != nullptr && pump->RefusedRequests() > 0) {
        LogError("window: " + std::to_string(pump->RefusedRequests()) + " requests refused; last: " + pump->LastRefusal());
        failed = true;
    }
    if (gpu != nullptr) {
        Note("driver " + gpu->DriverName() + ": " + std::to_string(gpu->FramesShown()) + " frames shown, " +
             std::to_string(gpu->FramesSkipped()) + " skipped");
    }
    if (gpu == nullptr || gpu->FramesShown() == 0) {
        LogError("no frame was shown");
        failed = true;
    }
    return failed ? 1 : 0;
}
