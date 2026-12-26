// render.data: the distance fog's data (render-pipeline D declaration 1.3 point 3, judgment D1-1): DistanceFog's
// defaults are Bevy's, render's packing (ViewFogOf) is Bevy's GpuFog, and the tests' CPU reference (FogReference.hpp)
// gives values of Bevy's formulas worked out by hand.
#include <doctest/doctest.h>

#include <cmath>
#include <cstring>
#include <variant>

#include "FogReference.hpp"
#include "engine/math/scalar/ColorSpace.hpp"
#include "engine/render/Drawables.hpp"
#include "engine/render/Lights.hpp"
#include "engine/render/Pipeline2d.hpp"
#include "engine/render/ShaderAbi.hpp"
#include "engine/render/StandardMaterial.hpp"

namespace R = GYO::Engine::Render;
namespace Abi = GYO::Engine::Render::ShaderAbi;
namespace Fog = GYO::Test::Fog;

namespace {

bool Near(const double a, const double b, const double within) { return std::abs(a - b) <= within; }

} // namespace

TEST_CASE("render: DistanceFog's defaults are Bevy's; StandardMaterial takes the fog by default") {
    const R::DistanceFog f{};
    const auto* linear = std::get_if<R::DistanceFog::Linear>(&f.falloff);
    CHECK_MESSAGE((f.color == R::Color8{255, 255, 255, 255} && f.directionalLightColor == R::Color8{0, 0, 0, 0} && f.directionalLightExponent == 8.0F &&
                   linear != nullptr && linear->start == 0.0F && linear->end == 100.0F),
                  "[fog-defaults] bevy_pbr/src/fog.rs:469-479: white, no light colour, exponent 8, Linear 0 to 100");
    CHECK_MESSAGE(R::StandardMaterial{}.fogEnabled, "[fog-material-default] pbr_material.rs:946");
}

TEST_CASE("render: a fog is packed as Bevy's GpuFog") {
    R::DistanceFog f{};
    f.color = {188, 255, 0, 128};
    f.directionalLightColor = {255, 188, 0, 51};
    f.directionalLightExponent = 4.0F;
    f.falloff = R::DistanceFog::Linear{2.0F, 30.0F};
    const R::ViewFog v = R::ViewFogOf(f);
    const float half = GYO::Engine::Math::DecodeSrgb(188.0F / 255.0F);
    CHECK_MESSAGE((v.falloff == R::kFogLinear && v.be.x == 2.0F && v.be.y == 30.0F), "[fog-linear] start and end in be");
    CHECK_MESSAGE((Near(v.colour.x, half, 1e-6) && v.colour.y == 1.0F && v.colour.z == 0.0F && Near(v.colour.w, 128.0 / 255.0, 1e-6)),
                  "[fog-colour-decoded] the colour to linear light, alpha its strength as it is");
    CHECK_MESSAGE((v.directionalLightColour.x == 1.0F && Near(v.directionalLightColour.y, half, 1e-6) && Near(v.directionalLightColour.w, 0.2, 1e-6) &&
                   v.directionalLightExponent == 4.0F),
                  "[fog-light-colour] the light's colour decoded too");
    f.falloff = R::DistanceFog::Exponential{0.05F};
    CHECK_MESSAGE((R::ViewFogOf(f).falloff == R::kFogExponential && R::ViewFogOf(f).be.x == 0.05F), "[fog-exponential] the density in be.x");
    f.falloff = R::DistanceFog::ExponentialSquared{0.07F};
    CHECK_MESSAGE((R::ViewFogOf(f).falloff == R::kFogExponentialSquared && R::ViewFogOf(f).be.x == 0.07F), "[fog-exponential-squared] its own kind");
    f.falloff = R::DistanceFog::Atmospheric{{0.1F, 0.2F, 0.3F}, {0.4F, 0.5F, 0.6F}};
    const R::ViewFog a = R::ViewFogOf(f);
    CHECK_MESSAGE((a.falloff == R::kFogAtmospheric && a.be.x == 0.1F && a.be.z == 0.3F && a.bi.x == 0.4F && a.bi.z == 0.6F),
                  "[fog-atmospheric] the extinction in be, the inscattering in bi");
    CHECK_MESSAGE(R::ViewFog{}.falloff == R::kFogOff, "[fog-off] no fog by default");
    const Abi::GpuFog gpu = Abi::ToGpu(a);
    CHECK_MESSAGE((gpu.falloff[0] == R::kFogAtmospheric && gpu.beExponent[3] == 4.0F && gpu.bi[1] == 0.5F && gpu.beExponent[0] == 0.1F), "[fog-gpu] the shader's lanes");
}

TEST_CASE("render: a camera's fog goes to its lit materials' view; fogEnabled to StandardMaterial's flags") {
    R::DistanceFog f{};
    f.falloff = R::DistanceFog::Exponential{0.25F};
    R::ExtractedCamera camera;
    camera.is3d = true;
    camera.fog = R::ViewFogOf(f);
    const R::ViewLighting lighting = R::ViewLightingOf(camera);
    const Abi::GpuView view = Abi::ToGpu(lighting);
    CHECK_MESSAGE((lighting.fog.falloff == R::kFogExponential && view.fog.falloff[0] == R::kFogExponential && view.fog.beExponent[0] == 0.25F),
                  "[fog-view] the view's buffer, after the lights");
    R::StandardMaterial off{};
    off.fogEnabled = false;
    const auto flagW = [](const R::StandardMaterial& m) {
        const R::Material3d made = R::StandardMaterialOf(m);
        Abi::StandardMaterialParameters p{};
        const auto* bytes = std::get_if<std::vector<std::uint8_t>>(&made.parameters);
        REQUIRE((bytes != nullptr && bytes->size() == sizeof(p)));
        std::memcpy(&p, bytes->data(), sizeof(p));
        return p.flags[3];
    };
    CHECK_MESSAGE((flagW(R::StandardMaterial{}) == 1.0F && flagW(off) == 0.0F), "[fog-flag] fogEnabled in the parameters' flags.w");
}

TEST_CASE("render: the fog's reference gives Bevy's values") {
    const Fog::V3 light{0.8, 0.4, 0.2};
    const Fog::V3 ahead{0.0, 0.0, -1.0};
    R::DistanceFog f{};
    f.color = {0, 0, 0, 255};
    f.falloff = R::DistanceFog::Linear{10.0F, 20.0F};
    const Fog::V3 mid = Fog::Apply(f, light, 15.0, ahead);
    CHECK_MESSAGE((Near(mid.x, 0.4, 1e-12) && Near(mid.y, 0.2, 1e-12)), "[fog-ref-linear] halfway between start and end: half the fog");
    CHECK_MESSAGE(Near(Fog::Apply(f, light, 5.0, ahead).x, 0.8, 1e-12), "[fog-ref-linear-before] before the start: none");
    f.falloff = R::DistanceFog::Exponential{0.1F};
    CHECK_MESSAGE(Near(Fog::Apply(f, light, 10.0, ahead).x, 0.8 / std::exp(10.0 * static_cast<double>(0.1F)), 1e-9), "[fog-ref-exponential] 1 − 1/e^(d·density) of fog");
    f.falloff = R::DistanceFog::ExponentialSquared{0.1F};
    const double d2 = 10.0 * static_cast<double>(0.1F);
    CHECK_MESSAGE(Near(Fog::Apply(f, light, 10.0, ahead).x, 0.8 / std::exp(d2 * d2), 1e-9), "[fog-ref-exponential-squared] squared");
    f.color = {255, 255, 255, 255};
    f.falloff = R::DistanceFog::Atmospheric{{0.1F, 0.0F, 0.0F}, {0.0F, 0.1F, 0.0F}};
    const Fog::V3 atm = Fog::Apply(f, light, 10.0, ahead);
    const double k = 1.0 - 1.0 / std::exp(10.0 * static_cast<double>(0.1F));
    CHECK_MESSAGE((Near(atm.x, 0.8 * (1.0 - k), 1e-9) && Near(atm.y, 0.4 + k, 1e-9) && Near(atm.z, 0.2, 1e-12)),
                  "[fog-ref-atmospheric] the red taken away, the green added, per channel");
    R::DistanceFog s{};
    s.color = {0, 0, 0, 255};
    s.directionalLightColor = {255, 255, 255, 255};
    s.directionalLightExponent = 2.0F;
    s.falloff = R::DistanceFog::Exponential{1000.0F};
    const Fog::V3 lit = Fog::Apply(s, light, 1.0, ahead, {{{0.0, 0.0, -1.0}, {2.0, 2.0, 2.0}}, {{0.0, std::sqrt(0.5), -std::sqrt(0.5)}, {1.0, 0.0, 0.0}}}, 0.5);
    CHECK_MESSAGE((Near(lit.x, 0.5 * (2.0 + 0.5), 1e-9) && Near(lit.y, 1.0, 1e-9)), "[fog-ref-scattering] each light by its alignment^exponent, times the exposure");
}
