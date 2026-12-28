#pragma once

// Font files' bytes into Dear ImGui's atlas. Which fonts is the caller's (world_imgui: the engine's, default_fonts, by
// default). Dear ImGui rasterizes them itself (its stb_truetype, TrueType and CFF outlines), loading each glyph the
// first time it is drawn at a size (Dear ImGui 1.92's dynamic fonts), so no glyph range is chosen here.

#include <cstddef>
#include <span>

struct ImFont;
struct ImFontAtlas;

namespace GYO::Plugins::Imgui {

// Adds a font file's bytes to an atlas at this size in pixels (the size Dear ImGui draws text at unless a window pushes
// another) and answers it. Bytes that are not a font stop at Dear ImGui's assertion (IM_ASSERT is GYO_ASSERT). The
// atlas copies the bytes in this call (ImFontAtlas::AddFont in Dear ImGui 1.92.5): they need not outlive it, and an
// ImFontConfig's FontData is the copy, not what was given.
ImFont* AddFontFromBytes(ImFontAtlas& atlas, std::span<const std::byte> bytes, float sizePixels);

// Merges a font file's bytes into the font added last (Dear ImGui's ImFontConfig::MergeMode) and answers that font: a
// character is drawn from the first of its fonts, in the order added, that has a glyph for it (Dear ImGui 1.92 asks
// them in turn when it loads the glyph), so the fonts merged after the first are its fallbacks. The atlas must have a
// font already (Dear ImGui's assertion otherwise); bytes as AddFontFromBytes's.
ImFont* MergeFontFromBytes(ImFontAtlas& atlas, std::span<const std::byte> bytes, float sizePixels);

} // namespace GYO::Plugins::Imgui
