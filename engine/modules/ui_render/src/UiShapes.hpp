#pragma once

// The draw commands that are more than one rectangle (docs/architecture/target/v2/ui.zh-Hant.md, section 4.7), as
// triangles of the 2D pass. Not public: AppendUiDrawList (UiPass.hpp) calls them.

#include <cstddef>

#include "engine/render/RenderCommands.hpp"
#include "engine/ui/UiTypes.hpp"
#include "engine/ui_render/UiRenderModule.hpp"

namespace GYO::Engine::UiRender {

// The most vertices and indices a command's triangles take.
struct UiRoom final {
    std::size_t vertices = 0;
    std::size_t indices = 0;
};
[[nodiscard]] UiRoom RoomFor(const Ui::UiDrawCommand& command) noexcept;

// A box: its fill and its border with rounded corners.
void AppendUiBox(Render::Pass2D& pass, const Ui::UiBoxDraw& box);

// An image, whole or in nine parts.
void AppendUiImage(Render::Pass2D& pass, const Ui::UiImageDraw& image, const UiPicture& picture);

} // namespace GYO::Engine::UiRender
