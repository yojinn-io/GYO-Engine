// The editor's window on the backends: sdl_window and sdl_gpu draw it, sdl_audio plays the preview. Only the gui
// variant's executable compiles this file; the Product's units are the executable's (gyo_product_units).
#include "audio_editor/Gui.hpp"
#include "audio_preview/PreviewPlayer.hpp"

#include "engine/base/Error.hpp"
#include "engine/base/Log.hpp"
#include "engine/orchestration/Orchestration.hpp"
#include "engine/orchestration/RegisteredUnits.hpp"
#include "plugins/sdl_audio/AudioOutput.hpp"

#include <memory>
#include <string>
#include <utility>

namespace audio_editor {
namespace {

namespace Base = GYO::Engine::Base;
namespace O = GYO::Engine::Orchestration;

void LogError(const std::string& text) { Base::Log(Base::LogLevel::Error, "audio_editor", text); }

} // namespace

int RunEditorWindow(const std::string& file) {
    O::ProductDescription description = DescribeEditor(file, true);
    // The preview's mixer: one sound at a time, no game around it.
    GYO::Plugins::SDLAudio::AudioOutputOptions audio;
    audio.mixer = audio_preview::PreviewMixerConfig();
    description.options.Set(audio);
    auto built = O::Product::Build(std::move(description), O::MakeRegisteredUnits());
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
    if (const auto* output = std::as_const(product->Buffer()).Find<GYO::Plugins::SDLAudio::AudioOutput>();
        output != nullptr && output->Failure()) {
        Base::Log(Base::LogLevel::Warning, "audio_editor",
                  "no audio device, the preview is silent: " + Base::Describe(*output->Failure()));
    }
    const O::RunnerExit exit = product->Run();
    if (exit.code == O::RunnerExitCode::Failure) {
        LogError(exit.reason);
        return 1;
    }
    return 0;
}

} // namespace audio_editor
