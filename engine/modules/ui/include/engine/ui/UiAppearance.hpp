#pragma once

// The look gyo.ui documents do not write (docs/architecture/target/v2/ui.zh-Hant.md, section 4.8; Design Invariant
// UI-11): the caret, the composition's underline, a selection's shade, a text field's inset, a placeholder's alpha, a
// text's colour and an image's tint when not written, a slider's parts, the ellipsis. Its values come from data only:
// the engine's file (world_ui's data/ui_appearance.defaults.json) writes every field, an author's writes the fields it
// changes (Godot's project theme, scene/theme/theme_db.cpp:57). The type has no defaults of its own.
//
// The data contract "gyo.ui_appearance", version 1:
//   { "schema": "gyo.ui_appearance", "version": 1,
//     "text_field": { "caret_width": em, "composition_underline": em, "selection_alpha": 0..1,
//                     "inset": share of the width, "placeholder_alpha": 0..1 },
//     "text": { "color": "#RRGGBB[AA]", "ellipsis": string, "ellipsis_fallback": string },
//     "image": { "tint": "#RRGGBB[AA]" },
//     "slider": { "label": [x, y, width, height], "track": [x, y, width, height] (shares of the slider's box, 0..1),
//                 "track_min_height": px, "thumb_width": share of the height, "thumb_min_width": px,
//                 "thumb_height": times the track's height } }

#include <cstddef>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "engine/math/geometry/Rect.hpp"
#include "engine/ui/UiTypes.hpp"

namespace GYO::Engine::Ui {

struct UiAppearance final {
    static constexpr bool kInSummary = false;

    struct TextField final {
        float caretWidth;            // pixels per em
        float compositionUnderline;  // pixels per em
        float selectionAlpha;        // times the text's alpha
        float inset;                 // of the field's width, on each side
        float placeholderAlpha;      // times the text colour's alpha, when the placeholder's colour is not written
    };
    struct Text final {
        UiColor color;  // when a text's colour is not written
        std::string ellipsis;
        std::string ellipsisFallback;  // when the font has no glyph of the ellipsis
    };
    struct Image final {
        UiColor tint;  // when an image's tint is not written
    };
    struct Slider final {
        Math::Rect label;  // shares of the slider's box
        Math::Rect track;  // shares of the slider's box
        float trackMinHeight;  // pixels
        float thumbWidth;      // of the slider's height
        float thumbMinWidth;   // pixels
        float thumbHeight;     // times the track's height
    };

    TextField textField;
    Text text;
    Image image;
    Slider slider;
};

// A "gyo.ui_appearance" file read: the fields it writes and their values, not yet over anything (parse once, then
// apply: the engine's file is completed, an author's applied over the engine's).
class UiAppearancePatch final {
public:
    using Value = std::variant<float, UiColor, std::string, Math::Rect>;

    // The asset or file it was read from (what a failure of CompleteUiAppearance names).
    [[nodiscard]] const std::string& Source() const noexcept { return source_; }

private:
    struct Entry final {
        std::size_t field;  // its place in the data contract's field list
        Value value;
    };

    friend UiResult<UiAppearancePatch> ParseUiAppearance(std::string_view json, std::string_view source);
    friend UiAppearance ApplyUiAppearance(const UiAppearance& base, const UiAppearancePatch& patch);
    friend UiResult<UiAppearance> CompleteUiAppearance(const UiAppearancePatch& patch);

    std::string source_;
    std::vector<Entry> entries_;
};

// json read as a "gyo.ui_appearance" file. A failure names source and the field (its JSON pointer): not JSON (with the
// parser's detail), another schema or version, a section or field it does not know, a value of the wrong type or out
// of its range, a string with a control character.
[[nodiscard]] UiResult<UiAppearancePatch> ParseUiAppearance(std::string_view json, std::string_view source);

// base with the fields patch writes replaced (an author's file over the engine's).
[[nodiscard]] UiAppearance ApplyUiAppearance(const UiAppearance& base, const UiAppearancePatch& patch);

// patch as a whole appearance (the engine's file): a failure names the first field it does not write.
[[nodiscard]] UiResult<UiAppearance> CompleteUiAppearance(const UiAppearancePatch& patch);

} // namespace GYO::Engine::Ui
