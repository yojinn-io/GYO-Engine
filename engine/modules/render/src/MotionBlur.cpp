// A 3D camera's motion blur (MotionBlur.hpp).
#include "engine/render/MotionBlur.hpp"

#include <cstring>

#include "engine/render/Compose.hpp"
#include "engine/render/Pipeline2d.hpp"
#include "engine/render/RenderShaders.hpp"
#include "engine/render/ShaderAbi.hpp"

namespace GYO::Engine::Render {

std::optional<PassFullscreen> CameraMotionBlurPass(RenderShaders& shaders, ExtractedCamera& camera, CameraPictures& pictures, RenderTextures& textures) {
    if (!camera.motionBlur || !camera.history || !camera.motion || !camera.depth) return std::nullopt;
    const MotionBlur& blur = *camera.motionBlur;
    if (blur.samples == 0 || blur.shutterAngle <= 0.0F || camera.history->reset) return std::nullopt;
    const std::optional<PostProcessWrite> write = TakePostProcessWrite(camera, pictures, textures);
    if (!write) return std::nullopt;
    PassFullscreen pass;
    pass.target = write->destination;
    pass.shader = shaders.Named(ShaderAbi::ShaderName(ShaderAbi::kMotionBlurFragmentSource));
    pass.inputs = {write->source, *camera.motion, *camera.depth};
    const ShaderAbi::MotionBlurParameters parameters = ShaderAbi::ToMotionBlurParameters(blur.shutterAngle, blur.samples, camera.history->frame);
    pass.parameters.resize(sizeof(parameters));
    std::memcpy(pass.parameters.data(), &parameters, sizeof(parameters));
    return pass;
}

} // namespace GYO::Engine::Render
