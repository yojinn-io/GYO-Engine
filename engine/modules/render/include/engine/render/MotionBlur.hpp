#pragma once

// A 3D camera's motion blur (render-pipeline G declaration section 2), as Bevy's bevy_post_process/src/motion_blur has it
// (at 6a911653f; line numbers below are of motion_blur/mod.rs): a camera with MotionBlur (Drawables.hpp) has its prepass
// write motion (CameraHistory.hpp) and draws on a picture; a pass in its PostProcess phase after its TAA and before its
// bloom (Bevy's motion_blur.before(bloom), :179, its TAA in EarlyPostProcess) reads its current picture, its motion and
// its depth and writes the other picture (TakePostProcessWrite, Compose.hpp).

#include <optional>

#include "engine/render/RenderCommands.hpp"
#include "engine/render/RenderTextures.hpp"

namespace GYO::Engine::Render {

class RenderShaders;
struct ExtractedCamera;
struct CameraPictures;

// A camera's motion blur pass (Bevy's motion_blur node, bevy_post_process/src/motion_blur/mod.rs:184-245; kMotionBlur*, ShaderAbi.hpp), taking a write of its
// pictures. nullopt: the camera has no MotionBlur drawn this frame (none, or Msaa above Off), samples 0 or a shutter angle
// of 0 or below (Bevy's, :204), its history starts this frame (CameraHistory::reset: a CameraCut, a camera without one
// yet; Bevy has no such case), or no picture, motion or depth. shaders: the render World's.
[[nodiscard]] std::optional<PassFullscreen> CameraMotionBlurPass(RenderShaders& shaders, ExtractedCamera& camera, CameraPictures& pictures,
                                                                 RenderTextures& textures);

} // namespace GYO::Engine::Render
