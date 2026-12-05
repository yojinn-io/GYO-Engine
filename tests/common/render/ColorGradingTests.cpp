// render.data: the colour grading and the Linear curve (render-pipeline D declaration 1.3 point 4, judgment D1-1): the
// component's defaults are Bevy's, render's packing (ViewColorGradingOf) is Bevy's ColorGradingUniform, and the tests'
// CPU reference (ColorGradingReference.hpp) gives values of Bevy's formulas worked out by hand.
#include <doctest/doctest.h>

#include <cmath>
#include <cstring>
#include <numbers>

#include "ColorGradingReference.hpp"
#include "engine/render/Compose.hpp"
#include "engine/render/Drawables.hpp"
#include "engine/render/Lights.hpp"
#include "engine/render/Pipeline2d.hpp"
#include "engine/render/RenderShaders.hpp"
#include "engine/render/ShaderAbi.hpp"

namespace R = GYO::Engine::Render;
namespace Abi = GYO::Engine::Render::ShaderAbi;
namespace CG = GYO::Test::ColorGrading;
using Method = R::Tonemapping::Method;

namespace {

bool Near(const double a, const double b, const double within) { return std::abs(a - b) <= within; }
bool Near(const CG::V3 a, const CG::V3 b, const double within) { return Near(a.x, b.x, within) && Near(a.y, b.y, within) && Near(a.z, b.z, within); }

} // namespace

TEST_CASE("render: ColorGrading's defaults are Bevy's and grade nothing; Linear is its own method") {
    const R::ColorGrading g{};
    CHECK_MESSAGE((g.global.exposure == 0.0F && g.global.temperature == 0.0F && g.global.tint == 0.0F && g.global.hue == 0.0F &&
                   g.global.postSaturation == 1.0F && g.global.midtonesRange.x == 0.2F && g.global.midtonesRange.y == 0.7F),
                  "[cg-global-defaults] bevy_render/src/view/mod.rs:646-657");
    const R::ColorGrading::Section s{};
    CHECK_MESSAGE((s.saturation == 1.0F && s.contrast == 1.0F && s.gamma == 1.0F && s.gain == 1.0F && s.lift == 0.0F && g.shadows == s &&
                   g.midtones == s && g.highlights == s),
                  "[cg-section-defaults] mod.rs:659-669");
    const R::ViewColorGrading v = R::ViewColorGradingOf(g);
    CHECK_MESSAGE(v.parts == 0, "[cg-parts-none] the defaults run no part");
    CHECK_MESSAGE((static_cast<int>(Method::Linear) == GYO_TONEMAP_LINEAR && GYO_TONEMAP_LINEAR != GYO_TONEMAP_NONE), "[cg-linear-value] one list of values");
}

TEST_CASE("render: the parts that run are Bevy's pipeline flags") {
    R::ColorGrading hue{};
    hue.global.hue = 0.5F;
    R::ColorGrading temperature{};
    temperature.global.temperature = 0.1F;
    R::ColorGrading tint{};
    tint.global.tint = -0.1F;
    R::ColorGrading section{};
    section.highlights.gain = 1.5F;
    R::ColorGrading exposure{};
    exposure.global.exposure = 1.0F;
    exposure.global.postSaturation = 0.5F;
    CHECK_MESSAGE(R::ViewColorGradingOf(hue).parts == R::kColorGradingHueRotate, "[cg-parts-hue] a hue other than 0");
    CHECK_MESSAGE((R::ViewColorGradingOf(temperature).parts == R::kColorGradingWhiteBalance && R::ViewColorGradingOf(tint).parts == R::kColorGradingWhiteBalance),
                  "[cg-parts-balance] a temperature or a tint other than 0");
    CHECK_MESSAGE(R::ViewColorGradingOf(section).parts == R::kColorGradingSectional, "[cg-parts-section] any section other than the default");
    CHECK_MESSAGE(R::ViewColorGradingOf(exposure).parts == 0, "[cg-parts-exposure] the exposure and the saturation after the curve need no part");
}

TEST_CASE("render: the white balance's matrix is Bevy's") {
    // Worked out apart (Python, double) from view/mod.rs:829-858 for temperature 0.1, tint -0.05.
    const CG::Matrix expected = {{{1.186109, 0.544526, 0.069373}, {-0.026043, 0.871956, -0.004088}, {-0.003338, -0.018009, 0.607871}}};
    const CG::Matrix reference = CG::WhiteBalance(0.1, -0.05);
    R::ColorGrading g{};
    g.global.temperature = 0.1F;
    g.global.tint = -0.05F;
    const R::ViewColorGrading v = R::ViewColorGradingOf(g);
    bool referenceRight = true;
    bool packed = true;
    for (int i = 0; i < 3; ++i) {
        const float row[3] = {v.balance[i].x, v.balance[i].y, v.balance[i].z};
        for (int j = 0; j < 3; ++j) {
            referenceRight = referenceRight && Near(reference[i][j], expected[i][j], 1e-6);
            packed = packed && Near(row[j], reference[i][j], 1e-5);
        }
    }
    CHECK_MESSAGE(referenceRight, "[cg-balance-reference] the reference's matrix is Bevy's (as rows)");
    CHECK_MESSAGE(packed, "[cg-balance] render's matrix is the reference's, rows times the colour");
    const R::ViewColorGrading zero = R::ViewColorGradingOf(R::ColorGrading{});
    CHECK_MESSAGE((Near(zero.balance[0].x, 1.0, 1e-5) && Near(zero.balance[1].y, 1.0, 1e-5) && Near(zero.balance[2].z, 1.0, 1e-5) &&
                   Near(zero.balance[0].y, 0.0, 1e-4)),
                  "[cg-balance-zero] D65 itself: about the identity");
}

TEST_CASE("render: the sections, the exposure and the saturations are packed by section") {
    R::ColorGrading g{};
    g.global.exposure = 0.5F;
    g.global.hue = 0.25F;
    g.global.postSaturation = 0.75F;
    g.global.midtonesRange = {0.3F, 0.6F};
    g.shadows = {2.0F, 3.0F, 4.0F, 5.0F, 6.0F};
    g.midtones = {7.0F, 8.0F, 9.0F, 10.0F, 11.0F};
    g.highlights = {12.0F, 13.0F, 14.0F, 15.0F, 16.0F};
    const R::ViewColorGrading v = R::ViewColorGradingOf(g);
    CHECK_MESSAGE((v.saturation.x == 2.0F && v.saturation.y == 7.0F && v.saturation.z == 12.0F && v.contrast.y == 8.0F && v.gamma.z == 14.0F &&
                   v.gain.x == 5.0F && v.lift.z == 16.0F),
                  "[cg-sections] x shadows, y midtones, z highlights");
    CHECK_MESSAGE((v.exposure == 0.5F && v.hue == 0.25F && v.postSaturation == 0.75F && v.midtonesRange.x == 0.3F && v.midtonesRange.y == 0.6F),
                  "[cg-global] as they are");
    const Abi::GpuColorGrading gpu = Abi::ToGpu(v);
    CHECK_MESSAGE((gpu.saturation[1] == 7.0F && gpu.lift[2] == 16.0F && gpu.exposureHueSaturationParts[0] == 0.5F &&
                   gpu.exposureHueSaturationParts[3] == static_cast<float>(v.parts) && gpu.midtonesRange[1] == 0.6F && gpu.balance[1][1] == v.balance[1].y),
                  "[cg-gpu] the shader's lanes");
}

TEST_CASE("render: the grading's reference gives Bevy's values") {
    using CG::Grade;
    R::ColorGrading exposure{};
    exposure.global.exposure = 1.0F;
    CHECK_MESSAGE(Near(Grade(Method::Linear, {0.25, 0.25, 0.25}, exposure), {0.5, 0.5, 0.5}, 1e-12), "[cg-ref-exposure] one stop doubles");
    R::ColorGrading grey{};
    grey.global.postSaturation = 0.0F;
    CHECK_MESSAGE(Near(Grade(Method::Linear, {1.0, 0.0, 0.0}, grey), {0.2126, 0.2126, 0.2126}, 1e-12), "[cg-ref-saturation] after the curve, to its luminance");
    R::ColorGrading hue{};
    hue.global.hue = static_cast<float>(2.0 * std::numbers::pi / 3.0);
    CHECK_MESSAGE(Near(Grade(Method::Linear, {1.0, 0.0, 0.0}, hue), {0.0, 1.0, 0.0}, 1e-6), "[cg-ref-hue] a third of a turn takes red to green");
    R::ColorGrading mid{};
    mid.midtones.gamma = 2.0F;
    CHECK_MESSAGE(Near(Grade(Method::Linear, {0.45, 0.45, 0.45}, mid), {std::sqrt(0.45), std::sqrt(0.45), std::sqrt(0.45)}, 1e-6),
                  "[cg-ref-section] a midtone takes the midtones' gamma");
    CHECK_MESSAGE(Near(Grade(Method::Linear, {0.05, 0.05, 0.05}, mid), {0.05, 0.05, 0.05}, 1e-6), "[cg-ref-section-other] a shadow does not");
    // At the midtones' start (0.2) the margin's blend is half and half; Bevy's margin below the midtones blends them with
    // the highlights (levels.z, tonemapping.wesl:332-334), kept as Bevy has it: gamma (2 + 1) / 2.
    R::ColorGrading high = mid;
    high.highlights.gamma = 4.0F;
    CHECK_MESSAGE(Near(Grade(Method::Linear, {0.2, 0.2, 0.2}, mid), {std::pow(0.2, 1.0 / 1.5), std::pow(0.2, 1.0 / 1.5), std::pow(0.2, 1.0 / 1.5)}, 1e-6),
                  "[cg-ref-margin] the sections' values blended, then applied");
    CHECK_MESSAGE(Near(Grade(Method::Linear, {0.2, 0.2, 0.2}, high), {std::pow(0.2, 1.0 / 3.0), std::pow(0.2, 1.0 / 3.0), std::pow(0.2, 1.0 / 3.0)}, 1e-6),
                  "[cg-ref-margin-bevy] Bevy's lower margin takes the highlights' value");
    CHECK_MESSAGE(Near(Grade(Method::None, {2.0, 0.5, -1.0}, exposure), {2.0, 0.5, 0.0}, 1e-12), "[cg-ref-none] None grades nothing");
    const CG::V3 reinhard = Grade(Method::Reinhard, {1.0, 1.0, 1.0}, exposure);
    CHECK_MESSAGE(Near(reinhard, {2.0 / 3.0, 2.0 / 3.0, 2.0 / 3.0}, 1e-6), "[cg-ref-before-curve] the exposure before the curve");
}

TEST_CASE("render: a camera's grading goes to its tonemapping pass and to its lit materials' view") {
    R::ColorGrading g{};
    g.global.exposure = 1.5F;
    g.midtones.gain = 2.0F;
    R::ExtractedCamera camera;
    camera.is3d = true;
    camera.grading = R::ViewColorGradingOf(g);
    const R::ViewLighting lighting = R::ViewLightingOf(camera);
    CHECK_MESSAGE((lighting.grading.exposure == 1.5F && lighting.grading.gain.y == 2.0F && lighting.grading.parts == camera.grading.parts),
                  "[cg-view] the view takes the camera's grading");
    const Abi::GpuView view = Abi::ToGpu(lighting);
    CHECK_MESSAGE((view.grading.exposureHueSaturationParts[0] == 1.5F && view.grading.gain[1] == 2.0F), "[cg-view-gpu] after the lights in the view's buffer");
    R::RenderShaders shaders;
    const R::PassFullscreen pass = R::TonemappingPass(shaders, R::TextureId{7}, R::TextureId{3}, std::nullopt, Method::Linear, camera.grading, R::BlendMode::Opaque);
    REQUIRE(pass.parameters.size() == sizeof(Abi::TonemappingParameters));
    Abi::TonemappingParameters p{};
    std::memcpy(&p, pass.parameters.data(), sizeof(p));
    CHECK_MESSAGE((p.lanes[0] == static_cast<float>(GYO_TONEMAP_LINEAR) && p.grading.exposureHueSaturationParts[0] == 1.5F && p.grading.gain[1] == 2.0F &&
                   p.grading.exposureHueSaturationParts[3] == static_cast<float>(R::kColorGradingSectional)),
                  "[cg-pass] the pass's parameters: the method, then the same grading");
}
