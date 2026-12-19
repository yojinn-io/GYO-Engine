#include "engine/render/RenderTargetCache.hpp"

namespace GYO::Engine::Render {

TextureId RenderTargetCache::Take(RenderTextures& textures, const RenderTargetDesc& desc) {
    for (Entry& entry : entries_) {
        if (entry.taken || entry.desc != desc) continue;
        entry.taken = true;
        entry.framesSinceTaken = 0;
        return entry.id;
    }
    const TextureId id = textures.CreateTarget(desc);
    entries_.push_back(Entry{id, desc, true, 0});
    return id;
}

void RenderTargetCache::EndFrame(RenderTextures& textures) {
    for (Entry& entry : entries_) {
        ++entry.framesSinceTaken;
        entry.taken = false;
        if (entry.framesSinceTaken >= kCachedTargetFrames) textures.Release(entry.id);
    }
    std::erase_if(entries_, [](const Entry& entry) { return entry.framesSinceTaken >= kCachedTargetFrames; });
}

} // namespace GYO::Engine::Render
