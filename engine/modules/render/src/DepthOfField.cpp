// Ported from Bevy (bevy_post_process/src/dof/mod.rs; 6a911653f), modified. MIT License: licenses/Bevy-LICENSE-MIT.txt.
// A 3D camera's depth of field (DepthOfField.hpp).
#include "engine/render/DepthOfField.hpp"

#include <algorithm>
#include <cstring>
#include <limits>
#include <optional>
#include <string_view>

#include "engine/render/Compose.hpp"
#include "engine/render/Pipeline2d.hpp"
#include "engine/render/RenderShaders.hpp"
#include "engine/render/RenderTargetCache.hpp"
#include "engine/render/ShaderAbi.hpp"

namespace GYO::Engine::Render {

namespace {

PassFullscreen DepthOfFieldPass(RenderShaders& shaders, const std::string_view source, const PostProcessWrite& write, std::vector<TextureId> inputs,
                                const ViewDepthOfField& dof, const Math::Vec2 direction) {
    PassFullscreen pass;
    pass.target = write.destination;
    pass.shader = shaders.Named(ShaderAbi::ShaderName(source));
    pass.inputs = std::move(inputs);
    ShaderAbi::DepthOfFieldParameters parameters{};
    parameters.lens[0] = dof.focalDistance;
    parameters.lens[1] = dof.cocScale;
    parameters.lens[2] = dof.maxCircleOfConfusionDiameter;
    parameters.lens[3] = dof.maxDepth;
    parameters.projection[0] = dof.zScale;
    parameters.projection[1] = dof.zOffset;
    parameters.projection[2] = dof.wScale;
    parameters.projection[3] = dof.wOffset;
    parameters.direction[0] = direction.x;
    parameters.direction[1] = direction.y;
    pass.parameters.resize(sizeof(parameters));
    std::memcpy(pass.parameters.data(), &parameters, sizeof(parameters));
    return pass;
}

} // namespace

float DepthOfFieldCocScale(const DepthOfField& dof, const Math::Matrix4& clipFromView) noexcept {
    const auto& m = clipFromView.values;
    const float viewHeight = 2.0F * (m[11] * dof.focalDistance + m[15]) / m[5];
    const float product = dof.apertureFStops * viewHeight * (viewHeight - dof.sensorHeight);
    return dof.sensorHeight / std::max(product, std::numeric_limits<float>::epsilon());
}

ViewDepthOfField ViewDepthOfFieldOf(const DepthOfField& dof, const Math::Matrix4& clipFromView) noexcept {
    ViewDepthOfField view;
    view.mode = dof.mode;
    view.focalDistance = dof.focalDistance;
    view.cocScale = DepthOfFieldCocScale(dof, clipFromView);
    view.maxCircleOfConfusionDiameter = dof.maxCircleOfConfusionDiameter;
    view.maxDepth = dof.maxDepth;
    view.zScale = clipFromView.values[10];
    view.zOffset = clipFromView.values[14];
    view.wScale = clipFromView.values[11];
    view.wOffset = clipFromView.values[15];
    return view;
}

std::vector<PassFullscreen> CameraDepthOfFieldPasses(RenderShaders& shaders, ExtractedCamera& camera, CameraPictures& pictures, RenderTextures& textures,
                                                     RenderTargetCache& cache) {
    std::vector<PassFullscreen> passes;
    if (!camera.depthOfField || !camera.picture || !camera.depth) return passes;
    const ViewDepthOfField& dof = *camera.depthOfField;
    const TextureId depth = *camera.depth;
    // A camera with a picture always has a write (TakePostProcessWrite).
    const auto take = [&] { return *TakePostProcessWrite(camera, pictures, textures); };
    if (dof.mode == DepthOfField::Mode::Gaussian) {
        for (const Math::Vec2 direction : {Math::Vec2{1.0F, 0.0F}, Math::Vec2{0.0F, 1.0F}}) {
            const PostProcessWrite write = take();
            passes.push_back(DepthOfFieldPass(shaders, ShaderAbi::kDepthOfFieldGaussianFragmentSource, write, {write.source, depth}, dof, direction));
        }
        return passes;
    }
    // Bokeh: the auxiliary target is of the pictures' description (Bevy's prepare_auxiliary_depth_of_field_textures), the
    // first pass writing it whole before the second reads it (RP-3).
    const PostProcessWrite first = take();
    const TextureId auxiliary = cache.Take(textures, PictureDescOf(pictures.Of(camera.entity)->need));
    PassFullscreen pass = DepthOfFieldPass(shaders, ShaderAbi::kDepthOfFieldBokehFirstFragmentSource, first, {first.source, depth}, dof, {});
    pass.moreTargets = {auxiliary};
    passes.push_back(std::move(pass));
    const PostProcessWrite second = take();
    passes.push_back(DepthOfFieldPass(shaders, ShaderAbi::kDepthOfFieldBokehSecondFragmentSource, second, {second.source, auxiliary, depth}, dof, {}));
    return passes;
}

} // namespace GYO::Engine::Render
