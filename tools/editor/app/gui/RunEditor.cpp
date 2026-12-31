// The editor's window on the backends: sdl_window and sdl_gpu draw it. Only the gui variant's executable compiles this
// file; the Product's units are the executable's (gyo_product_units).
#include "EditorWindow.hpp"

#include "engine/base/Log.hpp"
#include "engine/os/Console.hpp"
#include "engine/orchestration/Orchestration.hpp"
#include "engine/orchestration/RegisteredUnits.hpp"
#include "plugins/imgui_tool_window/ToolProduct.hpp"

#include <memory>
#include <string>
#include <utility>

namespace editor::app {
namespace {

namespace Base = GYO::Engine::Base;
namespace O = GYO::Engine::Orchestration;
namespace W = GYO::Plugins::ImguiToolWindow;

void LogError(const std::string& text) { Base::Log(Base::LogLevel::Error, "editor", text); }

} // namespace

int RunEditorWindow(const EditorPaths& paths) {
    // The console beside the window is closed too, or Ctrl+C pressed in it: the window hears of it (EditorWindow::ShutDown).
    if (const auto installed = GYO::Engine::OS::Console::InstallShutdownRequests(); !installed) LogError(Base::Describe(installed.error()));
    auto built = O::Product::Build(DescribeEditor(paths, true), O::MakeRegisteredUnits());
    if (!built) {
        const O::ProductStartupReport& report = built.error();
        std::string text = "the editor did not start: " + report.message + (report.detail.empty() ? "" : "\n" + report.detail);
        for (const O::UnitReportedError& unit : report.unitErrors) {
            text += "\n" + unit.unit + ": " + unit.code + ": " + unit.message;
        }
        LogError(text);
        return 1;
    }
    std::unique_ptr<O::Product> product = std::move(built).value();
    const O::RunnerExit exit = product->Run();
    EditorWindow& window = *product->World(std::string(W::kDocumentWorld)).GetWorld().ResourceMut<EditorState>()->window;
    if (exit.code == O::RunnerExitCode::Failure) LogError(exit.reason);
    else window.Closed();
    // What is played goes on without the window, and this program with it.
    const auto plays = window.TakePlays();
    product.reset();
    return exit.code == O::RunnerExitCode::Failure ? 1 : 0;
}

} // namespace editor::app
