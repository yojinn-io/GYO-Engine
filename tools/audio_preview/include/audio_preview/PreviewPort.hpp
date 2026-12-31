#pragma once

#include "audio_preview/PreviewPlayer.hpp"

#include "engine/orchestration/Product.hpp"

#include <optional>

namespace audio_preview {

// How a tool's Product hands its mixer to the World that plays the preview.
struct PreviewPort final {
    std::optional<GYO::Engine::Audio::Submitter> submitter;
    GYO::Engine::Audio::Mixer* mixer = nullptr;

    // Once: a World built again (replaced) finds the submitter taken, and its preview is silent.
    [[nodiscard]] PreviewPlayer Take() noexcept;
};

// For the Product's configure: puts the port of its mixer (sdl_audio's) into its Buffer, one that is silent when the
// Product carries none.
void OfferPreview(GYO::Engine::Orchestration::ProductSetup& setup);

} // namespace audio_preview
