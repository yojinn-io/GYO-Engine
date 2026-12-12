// The viewer's window on the backends: sdl_window and sdl_gpu draw it, sdl_audio plays the sounds. Only the gui
// variant's executable compiles this file; the Product's units are the executable's (gyo_product_units).
#include "model_viewer/Gui.hpp"
#include "model_viewer/Sounds.hpp"

#include "engine/base/Error.hpp"
#include "engine/base/Log.hpp"
#include "engine/orchestration/Orchestration.hpp"
#include "engine/orchestration/RegisteredUnits.hpp"
#include "plugins/sdl_audio/AudioOutput.hpp"

#include <memory>
#include <string>
#include <utility>

namespace model_viewer {
namespace {

namespace Base = GYO::Engine::Base;
namespace O = GYO::Engine::Orchestration;

void LogError(const std::string& text) { Base::Log(Base::LogLevel::Error, "model_viewer", text); }

} // namespace

int RunViewerWindow(const std::string& contentRoot, const std::string& file) {
    O::ProductDescription description = DescribeViewer(contentRoot, file, true);
    GYO::Plugins::SDLAudio::AudioOutputOptions audio;
    audio.mixer = PreviewMixerConfig();
    description.options.Set(audio);
    auto built = O::Product::Build(std::move(description), O::MakeRegisteredUnits());
    if (!built) {
        const O::ProductStartupReport& report = built.error();
        std::string text = "the viewer did not start: " + report.message + (report.detail.empty() ? "" : "\n" + report.detail);
        for (const O::UnitReportedError& unit : report.unitErrors) {
            text += "\n" + unit.unit + ": " + unit.code + ": " + unit.message;
        }
        LogError(text);
        return 1;
    }
    std::unique_ptr<O::Product> product = std::move(built).value();
    if (const auto* output = std::as_const(product->Buffer()).Find<GYO::Plugins::SDLAudio::AudioOutput>();
        output != nullptr && output->Failure()) {
        Base::Log(Base::LogLevel::Warning, "model_viewer",
                  "no audio device, the sounds are silent: " + Base::Describe(*output->Failure()));
    }
    const O::RunnerExit exit = product->Run();
    if (exit.code == O::RunnerExitCode::Failure) {
        LogError(exit.reason);
        return 1;
    }
    return 0;
}

} // namespace model_viewer
