// What a 3D camera with motion keeps from frame to frame (CameraHistory.hpp).
#include "engine/render/CameraHistory.hpp"

#include <algorithm>
#include <utility>

namespace GYO::Engine::Render {

namespace {

TextureId MakeTaaHistory(RenderTextures& textures, const std::optional<TextureId>& output, const bool hdr) {
    RenderTargetDesc desc;
    desc.size = FollowTarget{output};
    desc.format = hdr ? RenderTargetFormat::Rgba16Float : RenderTargetFormat::Rgba8Unorm;
    desc.filter = TextureFilter::Linear;
    return textures.CreateTarget(desc);
}

void ReleaseTaa(CameraHistories::Entry& entry, RenderTextures& textures) {
    if (!entry.taa) return;
    for (const TextureId history : *entry.taa) textures.Release(history);
    entry.taa.reset();
}

} // namespace

const CameraHistories::Entry* CameraHistories::Of(const std::uint64_t camera) const noexcept {
    const auto it = std::find_if(entries.begin(), entries.end(), [&](const Entry& e) { return e.camera == camera; });
    return it != entries.end() ? &*it : nullptr;
}

std::vector<SyncedCameraHistory> SyncCameraHistories(const std::span<const CameraHistoryNeed> needs, const std::uint64_t table,
                                                     RenderTextures& textures, CameraHistories& histories) {
    if (histories.table != table) {
        for (CameraHistories::Entry& gone : histories.entries) ReleaseTaa(gone, textures);
        histories.entries.clear();
        histories.table = table;
    }
    std::vector<SyncedCameraHistory> drawn;
    std::vector<CameraHistories::Entry> kept;
    for (const CameraHistoryNeed& need : needs) {
        auto found = std::find_if(histories.entries.begin(), histories.entries.end(), [&](const CameraHistories::Entry& e) { return e.camera == need.camera; });
        if (found != histories.entries.end() && (found->output != need.output || found->hdr != need.hdr)) {
            ReleaseTaa(*found, textures);
            histories.entries.erase(found);
            found = histories.entries.end();
        }
        CameraHistories::Entry entry;
        const bool made = found == histories.entries.end();
        if (made) {
            entry.camera = need.camera;
            entry.output = need.output;
            entry.hdr = need.hdr;
        } else {
            entry = *found;
            histories.entries.erase(found);
        }
        if (!need.taa) ReleaseTaa(entry, textures);
        bool taaStarts = false;
        if (need.taa && !entry.taa) {
            entry.taa = std::array<TextureId, 2>{MakeTaaHistory(textures, need.output, need.hdr), MakeTaaHistory(textures, need.output, need.hdr)};
            taaStarts = true;
        } else if (entry.taa) {
            // The TAA history the frame before wrote (the other one of the pair, by the count's parity).
            taaStarts = !textures.HasPicture((*entry.taa)[(entry.frames + 1) % 2]);
        }
        SyncedCameraHistory synced;
        CameraHistory& history = synced.history;
        history.reset = need.cut || made || taaStarts;
        if (history.reset) entry.frames = 0;
        history.frame = entry.frames;
        history.previousClipFromWorld = history.reset ? need.clipFromWorld : entry.previousClipFromWorld;
        if (entry.taa) {
            CameraTaa taa;
            taa.reset = history.reset;
            taa.write = (*entry.taa)[entry.frames % 2];
            taa.read = (*entry.taa)[(entry.frames + 1) % 2];
            taa.jitter = TaaJitterOf(entry.frames);
            taa.jitteredClipFromWorld = Math::Multiply(JitterProjection(need.clipFromView, taa.jitter, need.viewSize), need.viewFromWorld);
            synced.taa = taa;
        }
        drawn.push_back(synced);
        entry.frames += 1;
        entry.previousClipFromWorld = need.clipFromWorld;
        kept.push_back(entry);
    }
    for (CameraHistories::Entry& gone : histories.entries) ReleaseTaa(gone, textures);
    histories.entries = std::move(kept);
    return drawn;
}

} // namespace GYO::Engine::Render
