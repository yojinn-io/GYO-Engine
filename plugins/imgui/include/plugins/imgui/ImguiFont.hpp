#pragma once

// The tools' font, inside the library (tools-port declaration section 4.2, point 4; L-4): BIZ UDPGothic 1.051 under
// the SIL Open Font License 1.1 (plugins/imgui/fonts/BIZUDPGothic-OFL.txt), Latin, kana and kanji. Dear ImGui
// rasterizes it itself (its stb_truetype), loading each glyph the first time it is drawn at a size (Dear ImGui 1.92's
// dynamic fonts), so no glyph range is chosen here.

#include <cstddef>
#include <span>

struct ImFont;
struct ImFontAtlas;

namespace GYO::Plugins::Imgui {

// The font file's bytes, for the life of the program.
[[nodiscard]] std::span<const std::byte> ToolFontBytes() noexcept;

// Adds the font to an atlas at this size in pixels (the size Dear ImGui draws text at unless a window pushes another)
// and answers it; the atlas reads the bytes in place and never frees them.
ImFont* AddToolFont(ImFontAtlas& atlas, float sizePixels);

} // namespace GYO::Plugins::Imgui
