// render.data: the depth of field (render-pipeline G declaration 1.3, G1-1 and the pass data of G1-2): DepthOfField's
// defaults are Bevy's, the circle of confusion's scale is Bevy's coc_scale_factor (against the tests' CPU reference,
// DepthOfFieldReference.hpp), a depth's distance from the projection's z terms is the one its inverse gives, and
// CameraDepthOfFieldPasses gives Bevy's two passes of each mode, the Bokeh auxiliary target taken from the cache.
#include <doctest/doctest.h>

#include <cmath>
#include <cstring>
#include <limits>
#include <numbers>
#include <string>
#include <vector>

#include "DepthOfFieldReference.hpp"
#include "engine/math/linear/Matrix4.hpp"
#include "engine/render/DepthOfField.hpp"
#include "engine/render/Drawables.hpp"
#include "engine/render/Pipeline2d.hpp"
#include "engine/render/RenderShaders.hpp"
#include "engine/render/RenderTargetCache.hpp"
#include "engine/render/RenderTargets.hpp"
#include "engine/render/RenderTextures.hpp"
#include "engine/render/ShaderAbi.hpp"

namespace R = GYO::Engine::Render;
namespace M = GYO::Engine::Math;
namespace Abi = GYO::Engine::Render::ShaderAbi;
namespace D = GYO::Test::DepthOfField;

namespace {

bool Near(const double a, const double b, const double relative = 1e-6) { return std::abs(a - b) <= relative * std::max(1.0, std::abs(b)); }

Abi::DepthOfFieldParameters ParametersOf(const R::PassFullscreen& pass) {
    Abi::DepthOfFieldParameters p{};
    REQUIRE(pass.parameters.size() == sizeof(p));
    std::memcpy(&p, pass.parameters.data(), sizeof(p));
    return p;
}

constexpr float kFov = std::numbers::pi_v<float> / 3.0F;

// A camera's frame: its picture (Hdr or bytes) made by SyncCameraPictures on a 40 x 24 main target, its depth, its
// DepthOfField.
struct Frame {
    R::RenderTextures textures;
    R::RenderShaders shaders;
    R::CameraPictures pictures;
    R::RenderTargetCache cache;
    R::ExtractedCamera camera;

    Frame(const R::DepthOfField& dof, const bool hdr) {
        textures.SetMainSize(R::TargetSize{40, 24});
        const R::CameraPictureNeed need = *R::PictureNeedOf(4, std::nullopt, hdr, 1, true);
        R::SyncCameraPictures(std::vector<R::CameraPictureNeed>{need}, textures, pictures);
        camera.entity = 4;
        camera.is3d = true;
        camera.hdr = hdr;
        camera.picture = pictures.Of(4)->picture;
        camera.depth = textures.CreateTarget(R::RenderTargetDesc{.format = R::RenderTargetFormat::Depth});
        camera.computed.clipFromView = M::MakePerspective(kFov, 40.0F / 24.0F, 0.1F, 100.0F);
        camera.depthOfField = R::ViewDepthOfFieldOf(dof, camera.computed.clipFromView);
    }
};

} // namespace

TEST_CASE("render: DepthOfField's defaults are Bevy's") {
    const R::DepthOfField d{};
    CHECK_MESSAGE((d.mode == R::DepthOfField::Mode::Gaussian && d.focalDistance == 10.0F && d.sensorHeight == 0.01866F && d.apertureFStops == 1.0F &&
                   d.maxCircleOfConfusionDiameter == 64.0F && d.maxDepth == std::numeric_limits<float>::infinity()),
                  "[dof-defaults] bevy_post_process/src/dof/mod.rs:330-342 (the sensor and f-stops: PhysicalCameraParameters::default)");
}

TEST_CASE("render: DepthOfFieldCocScale is Bevy's coc_scale_factor, from the view's height at the focal plane") {
    bool perspective = true;
    for (const float aspect : {1.0F, 2.5F}) {
        for (const float focal : {0.5F, 2.5F, 12.0F}) {
            for (const float fStops : {1.0F, 2.8F, 16.0F}) {
                R::DepthOfField dof;
                dof.focalDistance = focal;
                dof.apertureFStops = fStops;
                const M::Matrix4 projection = M::MakePerspective(kFov, aspect, 0.1F, 100.0F);
                const double expected = D::CocScale(dof.sensorHeight, fStops, D::PerspectiveViewHeight(focal, kFov));
                perspective = perspective && Near(R::DepthOfFieldCocScale(dof, projection), expected, 1e-5);
            }
        }
    }
    CHECK_MESSAGE(perspective, "[dof-coc-scale-perspective] 2 s tan(fov / 2) as the view's height, any aspect (mod.rs:704-734)");
    R::DepthOfField dof;
    dof.sensorHeight = 0.5F;
    dof.apertureFStops = 2.0F;
    const M::Matrix4 orthographic = M::MakeOrthographic(-8.0F, 8.0F, -3.0F, 3.0F, 0.0F, 50.0F);
    CHECK_MESSAGE(Near(R::DepthOfFieldCocScale(dof, orthographic), D::CocScale(0.5, 2.0, 6.0), 1e-5),
                  "[dof-coc-scale-orthographic] the area's height, whatever the focal distance");
    R::DepthOfField zero;
    zero.focalDistance = 0.0F;
    const float atZero = R::DepthOfFieldCocScale(zero, M::MakePerspective(kFov, 1.0F, 0.1F, 100.0F));
    CHECK_MESSAGE((std::isfinite(atZero) && Near(atZero, zero.sensorHeight / std::numeric_limits<float>::epsilon(), 1e-5)),
                  "[dof-coc-scale-zero] a focal distance of 0: the product at least FLT_EPSILON, finite (no NaN)");
    R::DepthOfField inside;
    inside.focalDistance = 0.01F;
    const float within = R::DepthOfFieldCocScale(inside, M::MakePerspective(kFov, 1.0F, 0.001F, 100.0F));
    CHECK_MESSAGE(Near(within, inside.sensorHeight / std::numeric_limits<float>::epsilon(), 1e-5),
                  "[dof-coc-scale-inside] the view's height below the sensor's: clamped the same way");
}

TEST_CASE("render: ViewDepthOfFieldOf takes the projection's z and w terms; a depth's distance by them is the inverse's, for either projection") {
    R::DepthOfField dof;
    dof.mode = R::DepthOfField::Mode::Bokeh;
    dof.focalDistance = 3.0F;
    dof.maxCircleOfConfusionDiameter = 20.0F;
    dof.maxDepth = 40.0F;
    const M::Matrix4 perspective = M::MakePerspective(kFov, 1.5F, 0.1F, 100.0F);
    const R::ViewDepthOfField view = R::ViewDepthOfFieldOf(dof, perspective);
    CHECK_MESSAGE((view.mode == R::DepthOfField::Mode::Bokeh && view.focalDistance == 3.0F && view.maxCircleOfConfusionDiameter == 20.0F &&
                   view.maxDepth == 40.0F && view.cocScale == R::DepthOfFieldCocScale(dof, perspective)),
                  "[dof-view] the component's values and the scale");
    const auto distanceOf = [](const R::ViewDepthOfField& v, const double depth) { return (v.zOffset - depth * v.wOffset) / (depth * v.wScale - v.zScale); };
    const auto wOf = [](const R::ViewDepthOfField& v, const double distance) { return v.wScale * distance + v.wOffset; };
    bool distances = true;
    for (const double depth : {0.0, 0.3, 0.9, 0.999, 1.0}) distances = distances && Near(distanceOf(view, depth), D::DistanceOf(perspective, depth), 1e-4);
    CHECK_MESSAGE(distances, "[dof-view-depth-perspective] (zOffset - d wOffset) / (d wScale - zScale): the near plane at 0, the far one at 1");
    CHECK_MESSAGE(Near(wOf(view, 3.0) / wOf(view, 12.0), 3.0 / 12.0), "[dof-view-w-perspective] the w ratio: Bevy's s / d");
    const M::Matrix4 orthographic = M::MakeOrthographic(-8.0F, 8.0F, -3.0F, 3.0F, 0.5F, 50.0F);
    const R::ViewDepthOfField flat = R::ViewDepthOfFieldOf(dof, orthographic);
    bool flatDistances = true;
    for (const double depth : {0.0, 0.3, 1.0}) flatDistances = flatDistances && Near(distanceOf(flat, depth), D::DistanceOf(orthographic, depth), 1e-4);
    CHECK_MESSAGE(flatDistances, "[dof-view-depth-orthographic] the same formula for an orthographic projection");
    CHECK_MESSAGE(Near(wOf(flat, 3.0) / wOf(flat, 12.0), 1.0), "[dof-view-w-orthographic] the w ratio 1: no s / d");
}

TEST_CASE("render: a Gaussian depth of field is a horizontal and a vertical pass, each reading the picture and the depth and writing the other") {
    R::DepthOfField dof;
    dof.focalDistance = 4.0F;
    Frame f(dof, true);
    const R::TextureId colour = f.camera.picture->colour;
    const std::vector<R::PassFullscreen> passes = R::CameraDepthOfFieldPasses(f.shaders, f.camera, f.pictures, f.textures, f.cache);
    REQUIRE_MESSAGE(passes.size() == 2, "[dof-gaussian-count] two passes");
    const R::TextureId second = *f.camera.picture->second;
    const auto named = [&](const R::PassFullscreen& p) { const std::string* n = f.shaders.NameOf(p.shader); return n != nullptr ? *n : std::string(); };
    CHECK_MESSAGE((named(passes[0]) == "dof_gaussian.frag" && named(passes[1]) == "dof_gaussian.frag" &&
                   passes[0].inputs == std::vector<R::TextureId>{colour, *f.camera.depth} && passes[0].target == second &&
                   passes[1].inputs == std::vector<R::TextureId>{second, *f.camera.depth} && passes[1].target == colour &&
                   passes[0].moreTargets.empty() && !passes[0].viewport && passes[0].blend == R::BlendMode::Opaque && !f.camera.secondCurrent),
                  "[dof-gaussian-passes] the picture and the depth, written whole into the other picture, twice: the colour current again");
    const Abi::DepthOfFieldParameters first = ParametersOf(passes[0]);
    const Abi::DepthOfFieldParameters last = ParametersOf(passes[1]);
    CHECK_MESSAGE((first.direction[0] == 1.0F && first.direction[1] == 0.0F && last.direction[0] == 0.0F && last.direction[1] == 1.0F),
                  "[dof-gaussian-direction] horizontal, then vertical (Bevy's gaussian_horizontal, gaussian_vertical)");
    const R::ViewDepthOfField& v = *f.camera.depthOfField;
    CHECK_MESSAGE((first.lens[0] == v.focalDistance && first.lens[1] == v.cocScale && first.lens[2] == v.maxCircleOfConfusionDiameter &&
                   first.lens[3] == v.maxDepth && first.projection[0] == v.zScale && first.projection[1] == v.zOffset &&
                   first.projection[2] == v.wScale && first.projection[3] == v.wOffset),
                  "[dof-gaussian-parameters] the lens and the projection's z and w terms");
}

TEST_CASE("render: a Bokeh depth of field writes an auxiliary target of the picture's description, taken from the cache, which its second pass reads") {
    R::DepthOfField dof;
    dof.mode = R::DepthOfField::Mode::Bokeh;
    Frame f(dof, false);
    const R::TextureId colour = f.camera.picture->colour;
    const std::vector<R::PassFullscreen> passes = R::CameraDepthOfFieldPasses(f.shaders, f.camera, f.pictures, f.textures, f.cache);
    REQUIRE_MESSAGE(passes.size() == 2, "[dof-bokeh-count] two passes");
    REQUIRE_MESSAGE(passes[0].moreTargets.size() == 1, "[dof-bokeh-passes] the first pass writes a second target");
    const R::TextureId auxiliary = passes[0].moreTargets[0];
    const R::TextureId second = *f.camera.picture->second;
    const auto named = [&](const R::PassFullscreen& p) { const std::string* n = f.shaders.NameOf(p.shader); return n != nullptr ? *n : std::string(); };
    CHECK_MESSAGE((named(passes[0]) == "dof_bokeh_first.frag" && named(passes[1]) == "dof_bokeh_second.frag" &&
                   passes[0].inputs == std::vector<R::TextureId>{colour, *f.camera.depth} && passes[0].target == second &&
                   passes[1].inputs == std::vector<R::TextureId>{second, auxiliary, *f.camera.depth} && passes[1].target == colour &&
                   passes[1].moreTargets.empty()),
                  "[dof-bokeh-io] the first: the picture and the depth into the other picture and the auxiliary; the second: those and the depth");
    const R::RenderTargetDesc* desc = f.textures.FindTarget(auxiliary);
    REQUIRE(desc != nullptr);
    CHECK_MESSAGE((*desc == R::PictureDescOf(f.pictures.Of(4)->need) && desc->format == R::RenderTargetFormat::Rgba8Unorm),
                  "[dof-bokeh-auxiliary-desc] the picture's description (bytes here: no Hdr)");
    CHECK_MESSAGE((f.cache.Count() == 1 && ParametersOf(passes[0]).direction[0] == 0.0F && ParametersOf(passes[1]).direction[1] == 0.0F),
                  "[dof-bokeh-cache] taken from render_world's cache; no direction for the Bokeh passes");
    f.cache.EndFrame(f.textures);
    f.camera.secondCurrent = false;
    const std::vector<R::PassFullscreen> next = R::CameraDepthOfFieldPasses(f.shaders, f.camera, f.pictures, f.textures, f.cache);
    REQUIRE(next.size() == 2);
    CHECK_MESSAGE((next[0].moreTargets == std::vector<R::TextureId>{auxiliary} && f.cache.Count() == 1),
                  "[dof-bokeh-cache-kept] the next frame takes the same target again, none made");
}

TEST_CASE("render: no depth of field passes for a camera without it, a picture or a depth") {
    R::DepthOfField dof;
    Frame f(dof, true);
    R::ExtractedCamera none = f.camera;
    none.depthOfField.reset();
    CHECK_MESSAGE(R::CameraDepthOfFieldPasses(f.shaders, none, f.pictures, f.textures, f.cache).empty(), "[dof-none] no DepthOfField");
    R::ExtractedCamera noDepth = f.camera;
    noDepth.depth.reset();
    CHECK_MESSAGE(R::CameraDepthOfFieldPasses(f.shaders, noDepth, f.pictures, f.textures, f.cache).empty(), "[dof-no-depth] no depth to read");
    R::ExtractedCamera noPicture = f.camera;
    noPicture.picture.reset();
    CHECK_MESSAGE(R::CameraDepthOfFieldPasses(f.shaders, noPicture, f.pictures, f.textures, f.cache).empty(), "[dof-no-picture] no picture");
    CHECK_MESSAGE((R::DepthOfFieldSkipped(4) && !R::DepthOfFieldSkipped(1)), "[dof-skipped] a multisampled depth is not drawn with");
}
