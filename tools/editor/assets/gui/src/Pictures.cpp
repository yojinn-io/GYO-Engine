#include "editor/assets/gui/Pictures.hpp"

#include <imgui_internal.h>

#include <algorithm>
#include <cstddef>
#include <cstring>

namespace editor::assets::gui {
namespace {

constexpr int kFramesKept = 3; // the frame before is drawn with it still

} // namespace

void Pictures::Update() {
    std::erase_if(all_, [](const One& one) {
        ImTextureData& texture = *one.texture;
        if (texture.Status == ImTextureStatus_Destroyed) {
            ImGui::UnregisterUserTexture(&texture);
            return true;
        }
        if (one.drawn + kFramesKept < ImGui::GetFrameCount() && texture.Status == ImTextureStatus_OK) {
            // As Dear ImGui lets its own go.
            texture.WantDestroyNextFrame = true;
            texture.UnusedFrames = kFramesKept;
            texture.SetStatus(ImTextureStatus_WantDestroy);
        }
        return false;
    });
}

ImTextureRef Pictures::Of(const editor::gui::ImageRef& image, const int most) {
    const auto same = [&](const One& one) { return one.image == image && one.most == most && !one.texture->WantDestroyNextFrame; };
    auto found = std::ranges::find_if(all_, same);
    if (found == all_.end()) {
        const int width = static_cast<int>(image->Width());
        const int height = static_cast<int>(image->Height());
        const int step = most == 0 ? 1 : std::max((std::max(width, height) + most - 1) / most, 1);
        auto texture = std::make_unique<ImTextureData>();
        texture->Create(ImTextureFormat_RGBA32, std::max(width / step, 1), std::max(height / step, 1));
        texture->UseColors = true;
        const auto pixels = image->Pixels();
        for (int y = 0; y < texture->Height; ++y) {
            for (int x = 0; x < texture->Width; ++x) {
                const std::size_t from = (static_cast<std::size_t>(y * step) * static_cast<std::size_t>(width) + static_cast<std::size_t>(x * step)) * 4;
                std::memcpy(texture->GetPixelsAt(x, y), pixels.data() + from, 4);
            }
        }
        ImGui::RegisterUserTexture(texture.get());
        found = all_.insert(all_.end(), One{image, most, std::move(texture), 0});
    }
    found->drawn = ImGui::GetFrameCount();
    return found->texture->GetTexRef();
}

} // namespace editor::assets::gui
