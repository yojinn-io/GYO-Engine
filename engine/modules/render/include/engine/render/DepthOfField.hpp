#pragma once

// A 3D camera's depth of field (render-pipeline G declaration section 1), as Bevy's bevy_post_process/src/dof has it (at
// 6a911653f; line numbers below are of dof/mod.rs unless named): camera_render extracts a camera's DepthOfField with its
// circle of confusion's scale computed on the CPU, and puts its two passes in the camera's PostProcess phase after its
// bloom and before its tonemapping (Bevy's depth_of_field.after(bloom).before(tonemapping), :257). Each pass reads the
// camera's current picture and its depth and writes the other picture (TakePostProcessWrite, Compose.hpp); a Bokeh
// first pass writes a second target too, taken from render_world's RenderTargetCache each frame (Bevy takes it from its
// TextureCache, :491-523).

#include <cstdint>
#include <vector>

#include "engine/math/linear/Matrix4.hpp"
#include "engine/render/Drawables.hpp"
#include "engine/render/RenderCommands.hpp"
#include "engine/render/RenderTextures.hpp"

namespace GYO::Engine::Render {

class RenderShaders;
class RenderTargetCache;
struct ExtractedCamera;
struct CameraPictures;

// Bevy's coc_scale_factor (:686-750): sensorHeight / (apertureFStops * V * (V - sensorHeight)), the product at least
// FLT_EPSILON (a focal distance of 0 blurs nothing rather than giving NaN; V at or below the sensor's height blurs
// everything out of focus the most). V is the view's height at the focal plane, from the projection clipFromView: twice
// its clip w there over its y scale, 2 * (clipFromView[2][3] * s + clipFromView[3][3]) / clipFromView[1][1] -- a
// perspective one's 2 * s * tan(fov / 2), an orthographic one's area height, one formula for both (no projection kind
// is told apart).
[[nodiscard]] float DepthOfFieldCocScale(const DepthOfField& dof, const Math::Matrix4& clipFromView) noexcept;

// A 3D camera's DepthOfField as its passes take it (ExtractedCamera::depthOfField).
struct ViewDepthOfField final {
    DepthOfField::Mode mode = DepthOfField::Mode::Gaussian;
    float focalDistance = 0.0F;
    // DepthOfFieldCocScale.
    float cocScale = 0.0F;
    float maxCircleOfConfusionDiameter = 0.0F;
    float maxDepth = 0.0F;
    // clipFromView's clip z and clip w of a view distance z: clip z = zScale * z + zOffset, clip w = wScale * z + wOffset
    // (a perspective projection's w is z, an orthographic one's 1). A depth d of its picture is at the distance
    // (zOffset - d * wOffset) / (d * wScale - zScale), with no inverse taken; Bevy's s / d (a perspective camera's circle
    // shrinking with the distance) is the w at the focal distance over the w at the distance (1 for an orthographic one).
    float zScale = 0.0F;
    float zOffset = 0.0F;
    float wScale = 0.0F;
    float wOffset = 0.0F;

    friend bool operator==(const ViewDepthOfField&, const ViewDepthOfField&) = default;
};

// dof as a camera of projection clipFromView draws it.
[[nodiscard]] ViewDepthOfField ViewDepthOfFieldOf(const DepthOfField& dof, const Math::Matrix4& clipFromView) noexcept;

// A camera with DepthOfField whose depth is multisampled (samples above 1) does not draw it: SDL_GPU samples no
// multisampled texture (render-pipeline D declaration 0.3), Bevy binds the multisampled depth (:405-411). Counted
// (MeshRenderStatus::DepthOfFieldSkipped).
[[nodiscard]] constexpr bool DepthOfFieldSkipped(const std::uint32_t samples) noexcept { return samples > 1; }

// A camera's depth of field passes (Bevy's depth_of_field node, :759-802), each taking a write of its pictures and
// writing the whole destination:
// - Gaussian: a horizontal and a vertical pass (kDepthOfFieldGaussian*), each reading the source and the depth;
// - Bokeh: a first pass (kDepthOfFieldBokehFirst*) reading the source and the depth, writing the destination and an
//   auxiliary target (PassFullscreen::moreTargets) of the pictures' description taken from cache; a second pass
//   (kDepthOfFieldBokehSecond*) reading the source, the auxiliary target and the depth.
// None for a camera without depthOfField, a picture or a depth. shaders: the render World's.
[[nodiscard]] std::vector<PassFullscreen> CameraDepthOfFieldPasses(RenderShaders& shaders, ExtractedCamera& camera, CameraPictures& pictures,
                                                                   RenderTextures& textures, RenderTargetCache& cache);

} // namespace GYO::Engine::Render
