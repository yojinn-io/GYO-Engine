#pragma once

// The logo's one state for the Product (in ProductSetup::Buffer, made by BootLogoModule::Configure): where it is, the
// picture it draws and the generation gate it holds while it shows. One thread (CCR-5): the World that draws runs on
// the Product's thread (it extracts, so it is never lent, O-13).

#include <cstdint>
#include <memory>

#include "engine/image/ImageData.hpp"
#include "engine/orchestration/GenerationGate.hpp"
#include "engine/render/RenderCommands.hpp"

namespace GYO::Engine::BootLogo::Detail {

enum class Phase : std::uint8_t {
    // Turned off, or no World that draws has joined yet: nothing drawn, the gate not held. (Enums start at 1 here, as the
    // engine's error codes do: 0 is no phase.)
    Off = 1,
    // A World that draws has joined (the gate is held); its first frame has not run.
    Waiting,
    Shown,
    Fading,
    // Faded out: the gate let go, the picture dropped.
    Done,
};

class BootLogoState final {
public:
    // on false: turned off (nothing drawn, the gate not held). picture null while on: the background alone.
    BootLogoState(bool on, std::shared_ptr<const Image::ImageData> picture, Render::Color8 background, double seconds,
                  Orchestration::GenerationGate& gate);

    // A World that draws has boot_logo: the first time, the logo waits for that World's first frame and holds the gate.
    void Join() noexcept;
    // One frame of real time of the World that draws: advances the phase (it stays while the minimum time is not up, or
    // a World still holds its generation and the longest wait is not up) and gives this frame's opacity, 0 when nothing
    // is drawn.
    float Advance(std::int64_t realDeltaNanoseconds) noexcept;

    [[nodiscard]] const std::shared_ptr<const Image::ImageData>& Picture() const noexcept { return picture_; }
    [[nodiscard]] Render::Color8 Background() const noexcept { return background_; }

private:
    bool on_;
    std::shared_ptr<const Image::ImageData> picture_;
    Render::Color8 background_;
    std::int64_t minimum_;
    Orchestration::GenerationGate* gate_;
    Phase phase_ = Phase::Off;
    std::int64_t shown_ = 0;
    std::int64_t fading_ = 0;
};

} // namespace GYO::Engine::BootLogo::Detail
