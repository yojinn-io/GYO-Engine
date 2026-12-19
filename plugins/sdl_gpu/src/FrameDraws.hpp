#pragma once

// The render targets one frame's passes drew on, layer by layer (a plane's is 0), held until the frame is handed to the
// GPU (render-pipeline declaration 14.14): what a pass draws on a target is its picture only once the frame that drew it
// was submitted, as the frame's receipt says. A frame that was not (cancelled, refused) leaves every target as it was. No SDL here: the
// adapter (src/adapters/sdl/GPUDevice.cpp) holds one and asks it.

#include <algorithm>
#include <cstdint>
#include <utility>
#include <vector>

#include "engine/render/RenderTextures.hpp"

namespace GYO::Plugins::SDLGPU {

class FrameDraws final {
public:
    // A target and one of its layers.
    using Layer = std::pair<std::uint32_t, std::uint32_t>;

    // A pass of this frame begins drawing on a layer of the target, which has a picture or not (from a frame handed
    // before): true when its picture is undefined here (it has none, and no pass of this frame drew on that layer yet),
    // so the pass clears it instead of keeping it.
    bool Begin(const std::uint32_t target, const std::uint32_t layer, const bool picture) {
        if (std::find(drawn_.begin(), drawn_.end(), Layer{target, layer}) != drawn_.end()) return false;
        drawn_.emplace_back(target, layer);
        return !picture;
    }
    // Whether a pass of this frame drew on the target (on any layer): a later pass of the frame may sample it.
    [[nodiscard]] bool Drew(const std::uint32_t target) const noexcept {
        return std::any_of(drawn_.begin(), drawn_.end(), [&](const Layer& drawn) { return drawn.first == target; });
    }
    // The frame was handed to the GPU: each target its passes drew on goes in the receipt, and each layer is given back
    // (the backend keeps its picture from then on); the frame's account is cleared.
    std::vector<Layer> Commit(Engine::Render::RenderFrameReceipt& receipt) {
        for (const Layer& drawn : drawn_) receipt.RecordDrawn(Engine::Render::TextureId{drawn.first});
        std::vector<Layer> drawn = std::move(drawn_);
        drawn_.clear();
        return drawn;
    }
    // A new frame: nothing drawn yet (a frame not handed to the GPU is forgotten here).
    void Clear() noexcept { drawn_.clear(); }

private:
    std::vector<Layer> drawn_;
};

} // namespace GYO::Plugins::SDLGPU
