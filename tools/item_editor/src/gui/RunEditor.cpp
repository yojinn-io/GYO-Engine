// The editor's window on the backends: sdl_window and sdl_gpu draw it. Only the gui variant's executable compiles this
// file; the Product's units are the executable's (gyo_product_units).
#include "item_editor/Gui.hpp"

#include "engine/base/Error.hpp"
#include "engine/base/Log.hpp"
#include "engine/orchestration/Orchestration.hpp"
#include "engine/orchestration/RegisteredUnits.hpp"

#include <memory>
#include <string>
#include <utility>

namespace item_editor {

int RunEditorWindow(const std::string& contentRoot, const std::string& file) {
    namespace Base = GYO::Engine::Base;
    namespace O = GYO::Engine::Orchestration;
    auto built = O::Product::Build(DescribeEditor(contentRoot, file, true), O::MakeRegisteredUnits());
    if (!built) {
        const O::ProductStartupReport& report = built.error();
        std::string text = "the editor did not start: " + report.message + (report.detail.empty() ? "" : "\n" + report.detail);
        for (const O::UnitReportedError& unit : report.unitErrors) {
            text += "\n" + unit.unit + ": " + unit.code + ": " + unit.message;
        }
        Base::Log(Base::LogLevel::Error, "item_editor", text);
        return 1;
    }
    std::unique_ptr<O::Product> product = std::move(built).value();
    const O::RunnerExit exit = product->Run();
    if (exit.code == O::RunnerExitCode::Failure) {
        Base::Log(Base::LogLevel::Error, "item_editor", exit.reason);
        return 1;
    }
    return 0;
}

} // namespace item_editor
