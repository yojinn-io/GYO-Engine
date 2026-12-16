// The editor's window on the backends: sdl_window and sdl_gpu draw it. Only the gui variant's executable compiles this
// file; the Product's units are the executable's (gyo_product_units).
#include "voxel_map_editor/Gui.hpp"

#include "engine/base/Log.hpp"
#include "engine/orchestration/Orchestration.hpp"
#include "engine/orchestration/RegisteredUnits.hpp"

#include <memory>
#include <string>
#include <utility>

namespace voxel_map_editor {
namespace {

namespace Base = GYO::Engine::Base;
namespace O = GYO::Engine::Orchestration;

void LogError(const std::string& text) { Base::Log(Base::LogLevel::Error, "voxel_map_editor", text); }

} // namespace

int RunEditorWindow(const EditorPaths& paths) {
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
    if (exit.code == O::RunnerExitCode::Failure) {
        LogError(exit.reason);
        return 1;
    }
    return 0;
}

} // namespace voxel_map_editor
