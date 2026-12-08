#include "plugins/imgui/ImguiFont.hpp"

#include <imgui.h>

namespace GYO::Plugins::Imgui {

ImFont* AddFontFromBytes(ImFontAtlas& atlas, const std::span<const std::byte> bytes, const float sizePixels) {
    ImFontConfig config;
    // The bytes are the program's: the atlas must not free them.
    config.FontDataOwnedByAtlas = false;
    // Dear ImGui takes the data as void*; it reads it only (FontDataOwnedByAtlas false).
    return atlas.AddFontFromMemoryTTF(const_cast<std::byte*>(bytes.data()), static_cast<int>(bytes.size()), sizePixels,
                                      &config);
}

} // namespace GYO::Plugins::Imgui
