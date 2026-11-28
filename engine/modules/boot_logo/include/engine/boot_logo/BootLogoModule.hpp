#pragma once

// boot_logo (docs/architecture/target/v2/boot-logo.zh-Hant.md): the engine's boot logo, a default the author can
// replace or turn off (AGENTS §1.10). It joins the World that draws (render_world's World; config/modules.csv
// default=follow: carried whenever the product carries render_world) and, from that World's first frame, lays one 2D
// pass over everything the frame drew: the background over the whole main target and the picture in its middle, its
// height kHeightOfShortSide of the target's shorter side. Its stage kBootLogoStage comes right before render_world's
// Submit, so every producer of the frame has queued before it.
//
// It stays at least BootLogoOptions::seconds of real time and as long as the author holds it (BootLogoStatus::Hold),
// then fades out over kFadeSeconds and stops. The engine does not guess when the author has loaded what it needs: the
// author says so (as Unreal's loading screen's bWaitForManualStop; Unity's splash waits for the first scene the same
// way). It shows once per Product: its state is the Product's (BootLogoStatus), so a World replaced does not show it
// again. Carried but in no World that draws (a units list that does not name it), it is Off: a product waiting for
// Finished() does not wait for a logo nobody draws.
//
// The picture is decoded in Configure: the engine's (assets/gyo_boot_logo.png, inside the program) or the author's
// PNG under world_asset's AssetOptions::contentRoot. An author's picture that cannot be read is a startup error
// (BL-E1 to BL-E3): it says what happened; the engine does not put its own picture in its place.
//
// The main target's size comes from camera's CameraTargetSizes (target 0, which window_camera writes from the window):
// read from the source World in the extract schedule when the World extracts, else from the World itself (which then
// needs camera). Until a size is known the pass is the background alone.

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>

#include "engine/image/ImageData.hpp"
#include "engine/orchestration/Module.hpp"
#include "engine/orchestration/Setup.hpp"
#include "engine/render/RenderCommands.hpp"

namespace GYO::Engine::BootLogo {

// ProductDescription::options; none given: these defaults.
struct BootLogoOptions final {
    // false: no picture is read and nothing is drawn; BootLogoStatus::Finished() from the start.
    bool enabled = true;
    // The author's picture, a PNG: a relative content path under world_asset's AssetOptions::contentRoot. Empty: the
    // engine's logo.
    std::string image;
    // Under and round the picture.
    Render::Color8 background{0, 0, 0, 255};
    // The least real time it stays before it fades, in seconds (0: it fades as soon as nobody holds it).
    double seconds = 2.0;
};

// The picture's height: this share of the main target's shorter side (its width follows the picture's proportions,
// and the whole picture is made smaller when it would be wider than the target). Close to Unity's splash logo.
inline constexpr float kHeightOfShortSide = 0.3F;
// How long the fade out takes, in seconds (Unity's splash adds 0.5 s for its fade out).
inline constexpr double kFadeSeconds = 0.5;
// The stage boot_logo inserts before render_world's kSubmitStage, in render_world's schedule.
inline constexpr std::string_view kBootLogoStage = "BootLogo";

enum class BootLogoPhase : std::uint8_t {
    // BootLogoOptions::enabled was false, or no World that draws has boot_logo: nothing is drawn.
    Off = 1,
    // Not drawn yet (no frame of the World that draws has run).
    Waiting,
    // Drawn, opaque.
    Shown,
    // Fading out.
    Fading,
    // Faded out; nothing is drawn any more.
    Done,
};

// The Product's one (in ProductSetup::Buffer, created by BootLogoModule::Configure): the author holds and releases the
// logo here and reads where it is. One thread (CCR-5): the Product's.
class BootLogoStatus final {
public:
    BootLogoStatus(BootLogoPhase phase, std::shared_ptr<const Image::ImageData> picture, Render::Color8 background,
                   double seconds);

    // The author is still loading: the logo does not fade while held. Release lets it fade once its minimum time is up.
    // Neither changes anything once it fades or is done.
    void Hold() noexcept { held_ = true; }
    void Release() noexcept { held_ = false; }
    [[nodiscard]] bool Held() const noexcept { return held_; }

    [[nodiscard]] BootLogoPhase Phase() const noexcept { return phase_; }
    // Drawn this frame (opaque or fading).
    [[nodiscard]] bool Showing() const noexcept { return phase_ == BootLogoPhase::Shown || phase_ == BootLogoPhase::Fading; }
    // Faded out, or never on (enabled false): what is under it is what the player sees.
    [[nodiscard]] bool Finished() const noexcept { return phase_ == BootLogoPhase::Done || phase_ == BootLogoPhase::Off; }

    // The picture drawn (null when Off) and the background.
    [[nodiscard]] const std::shared_ptr<const Image::ImageData>& Picture() const noexcept { return picture_; }
    [[nodiscard]] Render::Color8 Background() const noexcept { return background_; }

    // BootLogoModule's: a World that draws has it (Off becomes Waiting when there is a picture; any other phase stays).
    void Join() noexcept;
    // BootLogoModule's System, once per frame of the World that draws: one frame of real time advances the phase and
    // gives the logo's opacity this frame (0 when nothing is drawn).
    float Advance(std::int64_t realDeltaNanoseconds) noexcept;

private:
    BootLogoPhase phase_;
    std::shared_ptr<const Image::ImageData> picture_;
    Render::Color8 background_;
    std::int64_t minimum_;
    std::int64_t shown_ = 0;
    std::int64_t fading_ = 0;
    bool held_ = false;
};

class BootLogoModule final : public Orchestration::Module {
public:
    BootLogoModule() = default;

    // Reads BootLogoOptions, decodes the picture and creates BootLogoStatus (Off until a World that draws joins) in the
    // Product's buffer.
    void Configure(Orchestration::ProductSetup& setup) override;
    void Build(Orchestration::WorldSetup& setup) override;
};

} // namespace GYO::Engine::BootLogo
