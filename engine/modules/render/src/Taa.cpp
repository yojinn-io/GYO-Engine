// Ported from Bevy (bevy_anti_alias/src/taa/mod.rs; bevy_render/src/camera.rs; 6a911653f), modified. MIT License:
// licenses/Bevy-LICENSE-MIT.txt.
// A 3D camera's temporal anti-aliasing (Taa.hpp).
#include "engine/render/Taa.hpp"

#include <algorithm>
#include <cstring>
#include <utility>

#include "engine/render/Compose.hpp"
#include "engine/render/Pipeline2d.hpp"
#include "engine/render/RenderShaders.hpp"
#include "engine/render/ShaderAbi.hpp"

namespace GYO::Engine::Render {

Math::Matrix4 JitterProjection(Math::Matrix4 clipFromView, const Math::Vec2 offset, const Math::Vec2 viewSize) noexcept {
    if (viewSize.x <= 0.0F || viewSize.y <= 0.0F) return clipFromView;
    // Bevy: jitter = offset * (2, -2) / view_size, then clip.xy -= jitter * clip.w: its w_axis.xy -= jitter for an
    // orthographic projection (w 1), its z_axis.xy += jitter for its right-handed perspective one (w -z). Here as that
    // one formula on every column (values[column * 4 + row]), so GYO's left-handed perspective (w +z) moves by the same
    // screen offset.
    const float x = offset.x * 2.0F / viewSize.x;
    const float y = offset.y * -2.0F / viewSize.y;
    auto& m = clipFromView.values;
    for (std::size_t column = 0; column < 4; ++column) {
        m[column * 4 + 0] -= x * m[column * 4 + 3];
        m[column * 4 + 1] -= y * m[column * 4 + 3];
    }
    return clipFromView;
}

std::optional<PassFullscreen> CameraTaaPass(RenderShaders& shaders, ExtractedCamera& camera, CameraPictures& pictures, RenderTextures& textures) {
    if (!camera.taa || !camera.motion || !camera.depth) return std::nullopt;
    const std::optional<PostProcessWrite> write = TakePostProcessWrite(camera, pictures, textures);
    if (!write) return std::nullopt;
    const CameraTaa& taa = *camera.taa;
    PassFullscreen pass;
    pass.target = write->destination;
    pass.shader = shaders.Named(ShaderAbi::ShaderName(ShaderAbi::kTaaFragmentSource));
    // On a reset the history is not sampled (Bevy's RESET variant): the picture stands in its slot.
    pass.inputs = {write->source, taa.reset ? write->source : taa.read, *camera.motion, *camera.depth};
    pass.moreTargets = {taa.write};
    const ShaderAbi::TaaParameters parameters = ShaderAbi::ToTaaParameters(taa.reset, camera.hdr);
    pass.parameters.resize(sizeof(parameters));
    std::memcpy(pass.parameters.data(), &parameters, sizeof(parameters));
    return pass;
}

} // namespace GYO::Engine::Render
