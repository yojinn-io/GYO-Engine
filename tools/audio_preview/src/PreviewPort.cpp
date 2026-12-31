#include "audio_preview/PreviewPort.hpp"

#include "engine/base/Log.hpp"
#include "engine/orchestration/Orchestration.hpp"

#include <string>
#include <utility>

namespace audio_preview {

namespace Audio = GYO::Engine::Audio;
namespace Base = GYO::Engine::Base;

PreviewPlayer PreviewPort::Take() noexcept {
    auto taken = std::exchange(submitter, std::nullopt);
    Audio::Mixer* const played = taken ? mixer : nullptr;
    return {std::move(taken), played};
}

void OfferPreview(GYO::Engine::Orchestration::ProductSetup& setup) {
    PreviewPort port;
    port.mixer = setup.Buffer().Find<Audio::Mixer>();
    if (port.mixer == nullptr) {
        Base::Log(Base::LogLevel::Info, "audio_preview", "no mixer in the Product (sdl_audio is not carried): the preview is silent");
    } else if (auto submitter = port.mixer->CreateSubmitter(); submitter) {
        port.submitter.emplace(std::move(submitter).value());
    } else {
        setup.Report("NoSubmitter", "the mixer gave no submitter: " + std::string(Audio::ToString(submitter.error().code)) + ": " + submitter.error().message);
        return;
    }
    setup.Buffer().Create<PreviewPort>(std::move(port));
}

} // namespace audio_preview
