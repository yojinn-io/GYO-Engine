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

// Adds a font file's bytes (ToolFontBytes(), or a tool's own) to an atlas at this size in pixels (the size Dear ImGui
// draws text at unless a window pushes another) and answers it. Bytes that are not a font stop at Dear ImGui's
// assertion (IM_ASSERT is GYO_ASSERT). The atlas reads the bytes in place and never frees them: they must outlive it.
ImFont* AddFontFromBytes(ImFontAtlas& atlas, std::span<const std::byte> bytes, float sizePixels);

// Merges a font file's bytes into the font added last (Dear ImGui's ImFontConfig::MergeMode) and answers that font: a
// character is drawn from the first of its fonts, in the order added, that has a glyph for it (Dear ImGui 1.92 asks
// them in turn when it loads the glyph), so the fonts merged after the first are its fallbacks. The atlas must have a
// font already (Dear ImGui's assertion otherwise); bytes as AddFontFromBytes's.
ImFont* MergeFontFromBytes(ImFontAtlas& atlas, std::span<const std::byte> bytes, float sizePixels);

} // namespace GYO::Plugins::Imgui
