// Motion blur's data (render-pipeline G declaration 2.4, G2-1; ctest render.data): MotionBlur's defaults against Bevy's,
// the noise against Bevy's formula, when render's CameraMotionBlurPass draws and what it reads and writes, and the CPU
// reference's own steps (MotionBlurReference.hpp, which sdl_gpu.motion_blur compares the GPU with). Tags "[mb-...]" are the
// mutants' expectations.
#include <doctest/doctest.h>

#include <cmath>
#include <cstdint>
#include <cstring>
#include <optional>
#include <vector>

#include "engine/render/CameraHistory.hpp"
#include "engine/render/Drawables.hpp"
#include "engine/render/MotionBlur.hpp"
#include "engine/render/Pipeline2d.hpp"
#include "engine/render/RenderShaders.hpp"
#include "engine/render/RenderTargets.hpp"
#include "engine/render/RenderTextures.hpp"
#include "engine/render/ShaderAbi.hpp"

#include "MotionBlurReference.hpp"

namespace R = GYO::Engine::Render;
namespace Abi = GYO::Engine::Render::ShaderAbi;
namespace B = GYO::Test::MotionBlur;

namespace {

// A Hdr camera with a picture, a motion target, a depth, a MotionBlur and a history not starting this frame.
struct Camera {
    R::RenderTextures textures;
    R::RenderShaders shaders;
    R::CameraPictures pictures;
    R::ExtractedCamera camera;

    Camera() {
        textures.SetMainSize(R::TargetSize{40, 24});
        R::SyncCameraPictures(std::vector<R::CameraPictureNeed>{*R::PictureNeedOf(4, std::nullopt, true, 1, true)}, textures, pictures);
        camera.entity = 4;
        camera.is3d = true;
        camera.hdr = true;
        camera.picture = pictures.Of(4)->picture;
        camera.depth = textures.CreateTarget(R::RenderTargetDesc{});
        camera.motion = textures.CreateTarget(R::RenderTargetDesc{});
        R::CameraHistory history;
        history.reset = false;
        history.frame = 70;
        camera.history = history;
        camera.motionBlur = R::MotionBlur{0.75F, 3};
    }
};

B::Image Uniform(const std::uint32_t width, const std::uint32_t height, const B::Rgba colour) {
    B::Image image(width, height);
    for (B::Rgba& pixel : image.pixels) pixel = colour;
    return image;
}

B::Motions Still(const std::uint32_t width, const std::uint32_t height) {
    return B::Motions{width, height, std::vector<std::array<float, 2>>(static_cast<std::size_t>(width) * height, {0.0F, 0.0F})};
}

B::Depths Far(const std::uint32_t width, const std::uint32_t height, const double depth = 1.0) {
    return B::Depths{width, height, std::vector<double>(static_cast<std::size_t>(width) * height, depth)};
}

} // namespace

TEST_CASE("render: MotionBlur's defaults are Bevy's; the noise is Bevy's interleaved gradient noise, 64 frames apart") {
    const R::MotionBlur blur;
    CHECK_MESSAGE((blur.shutterAngle == 0.5F && blur.samples == 1U), "[mb-defaults] shutter angle 0.5, one sample each way (motion_blur/mod.rs:112-116)");
    // fract(52.9829189 * fract(0.06711056 x + 0.00583715 y)), x and y moved by 5.588238 * (frame % 64): in double.
    CHECK_MESSAGE((std::abs(B::Noise(1.0F, 0.0F, 0) - 0.5557134F) < 1e-4F && std::abs(B::Noise(0.0F, 1.0F, 0) - 0.3092692F) < 1e-4F &&
                   std::abs(B::Noise(3.0F, 2.0F, 5) - 0.3120540F) < 1e-3F && B::Noise(0.0F, 0.0F, 0) == 0.0F),
                  "[mb-noise] Bevy's constants (utils.wesl:43-46)");
    CHECK_MESSAGE(B::Noise(3.0F, 2.0F, 69) == B::Noise(3.0F, 2.0F, 5), "[mb-noise-period] frame modulo 64");
}

TEST_CASE("render: CameraMotionBlurPass reads the picture, the motion and the depth, writes the other picture; its parameters") {
    Camera c;
    const R::TextureId source = c.camera.picture->colour;
    const std::optional<R::PassFullscreen> pass = R::CameraMotionBlurPass(c.shaders, c.camera, c.pictures, c.textures);
    REQUIRE(pass.has_value());
    CHECK_MESSAGE((pass->inputs == std::vector<R::TextureId>{source, *c.camera.motion, *c.camera.depth} && pass->target == c.camera.picture->second &&
                   c.camera.secondCurrent && pass->moreTargets.empty()),
                  "[mb-pass-io] Bevy's three inputs; the other picture becomes the current one");
    CHECK_MESSAGE(*c.shaders.NameOf(pass->shader) == "motion_blur.frag", "[mb-pass-shader] its shader");
    Abi::MotionBlurParameters parameters{};
    REQUIRE(pass->parameters.size() == sizeof(parameters));
    std::memcpy(&parameters, pass->parameters.data(), sizeof(parameters));
    CHECK_MESSAGE((parameters.shutterAngle == 0.75F && parameters.samples == 3.0F && parameters.frame == 6.0F && parameters.unused == 0.0F),
                  "[mb-pass-parameters] its shutter angle, its samples, the camera's frames since its history started modulo 64 (the noise's: 70 is 6)");
}

TEST_CASE("render: no motion blur pass without MotionBlur, with samples 0 or a shutter angle of 0 or below, on a reset, without motion") {
    const auto none = [](void (*change)(R::ExtractedCamera&)) {
        Camera c;
        change(c.camera);
        const bool drawn = R::CameraMotionBlurPass(c.shaders, c.camera, c.pictures, c.textures).has_value();
        return !drawn && !c.camera.secondCurrent;
    };
    CHECK_MESSAGE(none([](R::ExtractedCamera& camera) { camera.motionBlur.reset(); }), "[mb-pass-none] no MotionBlur");
    CHECK_MESSAGE(none([](R::ExtractedCamera& camera) { camera.motionBlur->samples = 0; }), "[mb-pass-no-samples] samples 0 (Bevy's, mod.rs:204)");
    CHECK_MESSAGE(none([](R::ExtractedCamera& camera) { camera.motionBlur->shutterAngle = 0.0F; }), "[mb-pass-no-shutter] a shutter angle of 0");
    CHECK_MESSAGE(none([](R::ExtractedCamera& camera) { camera.motionBlur->shutterAngle = -0.5F; }), "[mb-pass-negative-shutter] below 0");
    CHECK_MESSAGE(none([](R::ExtractedCamera& camera) { camera.history->reset = true; }),
                  "[mb-pass-reset] its history starts this frame (a CameraCut, a new camera): no blur across the cut");
    CHECK_MESSAGE(none([](R::ExtractedCamera& camera) { camera.history.reset(); }), "[mb-pass-no-history] no motion this frame");
    CHECK_MESSAGE(none([](R::ExtractedCamera& camera) { camera.motion.reset(); }), "[mb-pass-no-motion] no motion target");
    CHECK_MESSAGE(none([](R::ExtractedCamera& camera) { camera.picture.reset(); }), "[mb-pass-no-picture] no picture");
}

TEST_CASE("render: the motion blur reference: still pixels as they are; a moving one averages along its motion; a still sample in front is left out") {
    constexpr std::uint32_t kW = 16;
    constexpr std::uint32_t kH = 4;
    // A ramp of red across x, all at one depth.
    B::Image picture(kW, kH);
    for (std::uint32_t y = 0; y < kH; ++y) {
        for (std::uint32_t x = 0; x < kW; ++x) picture.At(x, y) = B::Rgba{x / 15.0, 0.0, 0.0, 1.0};
    }
    const B::Depths depths = Far(kW, kH, 0.5);
    const B::Image still = B::Apply(picture, Still(kW, kH), depths, 0.5F, 3, 0);
    CHECK_MESSAGE(still.pixels == picture.pixels, "[mb-ref-still] no motion: every pixel as it was");
    B::Motions slow = Still(kW, kH);
    for (auto& m : slow.values) m = {0.5F / kW, 0.0F};
    CHECK_MESSAGE(B::Apply(picture, slow, depths, 1.0F, 3, 0).pixels == picture.pixels, "[mb-ref-under-a-pixel] moving under a pixel: as it was");
    // Everything moves 4 pixels right at one depth: each sample's own motion carries it over the pixel (weight 1), so a
    // pixel is the mean of the ramp along its exposure, the ramp's value at the mean of the steps.
    B::Motions moving = Still(kW, kH);
    for (auto& m : moving.values) m = {4.0F / kW, 0.0F};
    const B::Image blurred = B::Apply(picture, moving, depths, 1.0F, 2, 0);
    // Pixel (8, 1): noise 0 at frame 0 there? The steps are 0.5 * 4 * (i + noise) / 2 pixels for i in -2..1, their mean
    // 0.5 * 4 * (noise - 0.5) / 2 pixels.
    const float noise = B::Noise(8.0F, 1.0F, 0);
    const double meanStep = 0.5 * 4.0 * (noise - 0.5) / 2.0;
    CHECK_MESSAGE(std::abs(blurred.At(8, 1)[0] - (8.0 + meanStep) / 15.0) < 1e-4, "[mb-ref-ramp] the mean of the ramp along the exposure");
    // A still pixel in front (nearer: depth 0.25) at x 10: the moving pixels beside it do not take it (it could not have
    // moved over them), so pixel 9's samples that fall on 10 count 0.
    B::Depths withFront = depths;
    B::Motions withStill = moving;
    for (std::uint32_t y = 0; y < kH; ++y) {
        withFront.values[static_cast<std::size_t>(y) * kW + 10] = 0.25;
        withStill.values[static_cast<std::size_t>(y) * kW + 10] = {0.0F, 0.0F};
    }
    B::Image marked = picture;
    for (std::uint32_t y = 0; y < kH; ++y) marked.At(10, y) = B::Rgba{0.0, 1.0, 0.0, 1.0};
    const B::Image guarded = B::Apply(marked, withStill, withFront, 1.0F, 2, 0);
    bool clean = true;
    for (std::uint32_t x : {8U, 9U, 11U, 12U}) clean = clean && guarded.At(x, 1)[1] < 0.5;
    CHECK_MESSAGE(clean, "[mb-ref-foreground] a still sample in front is left out: no green bleeds beside it (Bevy's velocity weight)");
    CHECK_MESSAGE(guarded.At(10, 1) == marked.At(10, 1), "[mb-ref-foreground-still] the still pixel itself as it was");
}
