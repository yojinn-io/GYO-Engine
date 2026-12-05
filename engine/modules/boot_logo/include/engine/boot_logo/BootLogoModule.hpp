#pragma once

// boot_logo (docs/architecture/target/v2/boot-logo.zh-Hant.md): the engine's boot logo, a default the author can
// replace or turn off (AGENTS §1.10). It joins the World that draws (render_world's World; config/modules.csv
// default=follow: carried whenever the product carries render_world and world_time) and, from that World's first frame,
// lays one 2D pass over everything the frame drew: the background over the whole main target and the picture in its
// middle, its height kHeightOfShortSide of the target's shorter side. Its stage kBootLogoStage comes right before
// render_world's Submit, so every producer of the frame has queued before it.
//
// While it shows, the game has not started: it holds the Product's generation gate (O-14), so every World stays
// generating -- loading goes on (WhileGenerating), the game's AfterGenerating Systems wait. It stays at least
// BootLogoOptions::seconds of real time and as long as any World still generates on its own (it is loading), but no
// longer than kLongestWaitSeconds for that loading; then it fades out over kFadeSeconds, lets the gate go, and the game starts. Once per Product: a World replaced does not show
// it again. Carried but in no World that draws (a units list that does not name it), or turned off, it holds nothing.
//
// The picture is decoded in Configure: the engine's (assets/gyo_boot_logo.png, inside the program) or the author's
// PNG under world_asset's AssetOptions::contentRoot. An author's picture that cannot be read is not drawn: the logo is
// its background alone, for the same time and holding the gate the same way, and BootLogoPicture in the Product's
// buffer tells what happened (BL-E1 to BL-E3); the author decides what follows. The engine does not put its own
// picture in its place.
//
// The main target's size comes from camera's CameraTargetSizes (target 0, which window_camera writes from the window):
// read from the source World in the extract schedule when the World extracts, else from the World itself (which then
// needs camera). Until a size is known the pass is the background alone.

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "engine/base/Error.hpp"
#include "engine/orchestration/Module.hpp"
#include "engine/orchestration/Setup.hpp"
#include "engine/render/RenderCommands.hpp"

namespace GYO::Engine::BootLogo {

// ProductDescription::options; none given: these defaults.
struct BootLogoOptions final {
    // false: no picture is read, nothing is drawn and the generation gate is not held.
    bool enabled = true;
    // The author's picture, a PNG: a relative content path under world_asset's AssetOptions::contentRoot. Empty: the
    // engine's logo.
    std::string image;
    // Under and round the picture.
    Render::Color8 background{0, 0, 0, 255};
    // The least real time it stays before it fades, in seconds (0: it fades as soon as no World is loading).
    double seconds = 2.0;
};

// The picture's height: this share of the main target's shorter side (its width follows the picture's proportions,
// and the whole picture is made smaller when it would be wider than the target). Close to Unity's splash logo.
inline constexpr float kHeightOfShortSide = 0.3F;
// How long the fade out takes, in seconds (Unity's splash adds 0.5 s for its fade out).
inline constexpr double kFadeSeconds = 0.5;
// The longest it waits, from its first frame, for the Worlds that still generate on their own: then it fades even if
// they have not finished (they still generate after it, on their own; the gate no longer holds the others). The
// minimum time BootLogoOptions::seconds still counts when it is longer.
inline constexpr double kLongestWaitSeconds = 30.0;
// The stage boot_logo inserts before render_world's kSubmitStage, in render_world's schedule.
inline constexpr std::string_view kBootLogoStage = "BootLogo";

// Why the author's picture is not drawn. Zero is not a valid code.
enum class PictureFailureCode : std::uint8_t {
    // BL-E1: the author's path is not a relative content path, or the product gives no content root.
    BadPath = 1,
    // BL-E2: the file cannot be read.
    Unreadable,
    // BL-E3: not a PNG the image Module decodes.
    NotPng,
};

[[nodiscard]] constexpr const char* ToString(const PictureFailureCode code) noexcept {
    switch (code) {
    case PictureFailureCode::BadPath: return "BL-E1";
    case PictureFailureCode::Unreadable: return "BL-E2";
    case PictureFailureCode::NotPng: return "BL-E3";
    }
    return "Unknown";
}

// The author's picture is not drawn; the rest of the logo and of the Product goes on. The message names the picture.
using PictureFailure = Base::Error<PictureFailureCode>;
static_assert(Base::CodedError<PictureFailure>);

// What boot_logo puts in the Product's buffer (made in Configure, turned off or not): whether the author's picture is
// drawn, read by the author, who decides what follows (the logo still shows its background for its time).
class BootLogoPicture final {
public:
    explicit BootLogoPicture(std::optional<PictureFailure> failure) : failure_(std::move(failure)) {}

    // Null when the picture is drawn or the logo is turned off; why the author's picture is not drawn otherwise.
    [[nodiscard]] const PictureFailure* Failure() const noexcept { return failure_ ? &*failure_ : nullptr; }

private:
    std::optional<PictureFailure> failure_;
};

class BootLogoModule final : public Orchestration::Module {
public:
    BootLogoModule() = default;

    // Reads BootLogoOptions and decodes the picture into the logo's state in the Product's buffer; puts BootLogoPicture
    // there.
    void Configure(Orchestration::ProductSetup& setup) override;
    // A World that draws: the logo's stage and Systems; the first such World holds the generation gate.
    void Build(Orchestration::WorldSetup& setup) override;
};

} // namespace GYO::Engine::BootLogo
