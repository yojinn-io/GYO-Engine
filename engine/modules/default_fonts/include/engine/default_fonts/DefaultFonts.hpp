#pragma once

// default_fonts (docs/architecture/target/v2/default-fonts.zh-Hant.md): the engine's fonts, inside the program. A
// default the author can leave out or replace (AGENTS §1.10): a product that does not link this library carries none
// of these bytes (as Bevy's default_font feature turned off), and every user takes the list from its own options
// (world_default_fonts' DefaultFontsOptions, world_imgui's WorldImguiOptions). Bytes only: no text Module, no World.
//
// The fonts, in this order:
//   [0] BIZ UDPGothic Regular (Latin, kana, JIS kanji), SIL OFL 1.1.
//   [1] Noto Sans CJK TC Regular (the TC region subset, CFF outlines: Big5's characters BIZ UDPGothic lacks, such as
//       說 and 啟), SIL OFL 1.1.
// The first is meant as a text's own font, the ones after it as the fallbacks for the characters it has no glyph for
// (Godot's editor: a main font, then its fallbacks in order).

#include <cstddef>
#include <span>
#include <string_view>

namespace GYO::Engine::DefaultFonts {

// One font file inside the program. The bytes live as long as the program.
struct EmbeddedFont final {
    // The font's PostScript name (BIZUDPGothic-Regular, NotoSansTC-Regular).
    std::string_view name;
    // The whole file, as distributed (TrueType or OpenType CFF).
    std::span<const std::byte> bytes;
};

// The engine's fonts, in the order above.
[[nodiscard]] std::span<const EmbeddedFont> Fonts() noexcept;

} // namespace GYO::Engine::DefaultFonts
