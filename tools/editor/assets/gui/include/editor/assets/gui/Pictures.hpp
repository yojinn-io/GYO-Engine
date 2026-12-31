#pragma once

#include "editor/foundation/gui/Shapes.hpp"

#include <imgui.h>

#include <memory>
#include <vector>

// Pictures as Dear ImGui draws them. It has to be there as long as the context: whoever draws one does not keep it.
namespace editor::assets::gui {

class Pictures final {
public:
    // Once a frame, before any is drawn: what was not drawn for a while is let go.
    void Update();
    // The whole of it, or no wider and higher than so many pixels, for one that is drawn small.
    [[nodiscard]] ImTextureRef Of(const editor::gui::ImageRef& image, int most = 0);

private:
    struct One final {
        editor::gui::ImageRef image;
        int most;
        std::unique_ptr<ImTextureData> texture;
        int drawn; // the frame it was last asked for
    };
    std::vector<One> all_;
};

} // namespace editor::assets::gui
