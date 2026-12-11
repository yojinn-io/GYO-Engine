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

namespace {

TextureId MakeHistory(RenderTextures& textures, const std::optional<TextureId>& output, const bool hdr) {
    RenderTargetDesc desc;
    desc.size = FollowTarget{output};
    desc.format = hdr ? RenderTargetFormat::Rgba16Float : RenderTargetFormat::Rgba8Unorm;
    desc.filter = TextureFilter::Linear;
    return textures.CreateTarget(desc);
}

void Release(const TaaHistories::Entry& gone, RenderTextures& textures) {
    for (const TextureId history : gone.histories) textures.Release(history);
}

} // namespace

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

const TaaHistories::Entry* TaaHistories::Of(const std::uint64_t camera) const noexcept {
    const auto it = std::find_if(entries.begin(), entries.end(), [&](const Entry& e) { return e.camera == camera; });
    return it != entries.end() ? &*it : nullptr;
}

std::vector<CameraTaa> SyncTaaHistories(const std::span<const TaaNeed> needs, const std::uint64_t table, RenderTextures& textures,
                                        TaaHistories& histories) {
    if (histories.table != table) {
        for (const TaaHistories::Entry& gone : histories.entries) Release(gone, textures);
        histories.entries.clear();
        histories.table = table;
    }
    std::vector<CameraTaa> drawn;
    std::vector<TaaHistories::Entry> kept;
    for (const TaaNeed& need : needs) {
        auto found = std::find_if(histories.entries.begin(), histories.entries.end(), [&](const TaaHistories::Entry& e) { return e.camera == need.camera; });
        if (found != histories.entries.end() && (found->output != need.output || found->hdr != need.hdr)) {
            Release(*found, textures);
            histories.entries.erase(found);
            found = histories.entries.end();
        }
        TaaHistories::Entry entry;
        bool made = false;
        if (found != histories.entries.end()) {
            entry = *found;
            histories.entries.erase(found);
        } else {
            entry.camera = need.camera;
            entry.output = need.output;
            entry.hdr = need.hdr;
            entry.histories = {MakeHistory(textures, need.output, need.hdr), MakeHistory(textures, need.output, need.hdr)};
            made = true;
        }
        // The history the frame before wrote (the other one of the pair, by the count's parity).
        const TextureId previous = entry.histories[(entry.frames + 1) % 2];
        CameraTaa taa;
        taa.reset = need.reset || made || !textures.HasPicture(previous);
        if (taa.reset) entry.frames = 0;
        taa.write = entry.histories[entry.frames % 2];
        taa.read = entry.histories[(entry.frames + 1) % 2];
        taa.jitter = TaaJitterOf(entry.frames);
        taa.jitteredClipFromWorld = Math::Multiply(JitterProjection(need.clipFromView, taa.jitter, need.viewSize), need.viewFromWorld);
        taa.previousClipFromWorld = taa.reset ? need.clipFromWorld : entry.previousClipFromWorld;
        drawn.push_back(taa);
        entry.frames += 1;
        entry.previousClipFromWorld = need.clipFromWorld;
        kept.push_back(entry);
    }
    for (const TaaHistories::Entry& gone : histories.entries) Release(gone, textures);
    histories.entries = std::move(kept);
    return drawn;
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
