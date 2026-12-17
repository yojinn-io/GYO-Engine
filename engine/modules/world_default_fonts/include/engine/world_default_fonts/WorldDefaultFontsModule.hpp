#pragma once

// world_default_fonts (docs/architecture/target/v2/default-fonts.zh-Hant.md): the engine's fonts as the fallbacks of
// world_ui's UiText, in the World the UI lives in (config/modules.csv default=follow: carried whenever the product
// carries world_ui; a World gets them when its units list names it, or names no unit). When the World is made (its
// prepare function, after world_ui's), each font of DefaultFontsOptions::fallbacks is added in order with
// UiText::AddFallbackFont: a character a document's font has no glyph for is drawn from the first of them that has
// one (Godot's Font fallbacks). Each is added under the added value's id Asset::AddedAssetId("default_fonts." + its
// name), which no catalog's asset id is: a document's font is never taken for one of them. A document's own fonts stay
// its fonts; the gyo.ui Data Contract does not change.
//
// The author leaves the engine's fonts out by not carrying this Module (DISABLE_MODULES, or a units list that does
// not name it), gives another list in DefaultFontsOptions, or adds more with UiText::AddFallbackFont (AGENTS §1.10).
//
// A font of the list that cannot be added (bytes that are not a font, or that the text Module cannot open) is left
// out and told in DefaultFontsState; the others are added all the same and the World goes on (as world_ui tells a
// document's font it cannot add in the root's UiRootState). What follows is the author's.
//
// The list's bytes are read once, when the World is first built (Product::Build): each font is copied then
// (Text::FontData::FromBytes takes a vector; about 10 MB with the engine's two) and kept in the Product's buffer by
// the World's name. The World built again when it is replaced (Product::ReplaceWorld) takes the fonts read then and
// never reads the options' bytes again: the author's bytes need only last until Product::Build returns.

#include <vector>

#include "engine/default_fonts/DefaultFonts.hpp"
#include "engine/orchestration/Module.hpp"
#include "engine/orchestration/Setup.hpp"
#include "engine/ui/UiTypes.hpp"

namespace GYO::Engine::WorldDefaultFonts {

// WorldDescription::options; none given: the engine's fonts.
struct DefaultFontsOptions final {
    // Added to UiText's fallback order in this order. The bytes are read when the World is first built (above).
    // Empty: none.
    std::vector<DefaultFonts::EmbeddedFont> fallbacks =
        std::vector<DefaultFonts::EmbeddedFont>(DefaultFonts::Fonts().begin(), DefaultFonts::Fonts().end());
};

// Which fonts of DefaultFontsOptions::fallbacks were not added, in their order: each a ui UiFailure with code
// FontUnusable, its message naming the font, the text Module's failure in its detail. Empty when every one was.
struct DefaultFontsState final {
    // Not in the World summary: what happened when the World was made, not simulation state.
    static constexpr bool kInSummary = false;

    std::vector<Ui::UiFailure> failures;
};

class WorldDefaultFontsModule final : public Orchestration::Module {
public:
    void Configure(Orchestration::ProductSetup& setup) override;
    void Build(Orchestration::WorldSetup& setup) override;
};

} // namespace GYO::Engine::WorldDefaultFonts
