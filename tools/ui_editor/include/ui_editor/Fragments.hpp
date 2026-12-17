#pragma once

#include "ui_editor/Error.hpp"
#include "ui_editor/UiSource.hpp"

#include <array>
#include <cstdint>
#include <string>
#include <string_view>

// Parts of a document as gyo.ui text: an element (without its children), a canvas's own members (without its id and
// elements), the declarations (design canvas, fonts, default font, colors, actions, bindings). They are read and
// written by the ui Module's codec alone: the part is put in a document of its own with the document's declarations,
// the codec reads or writes that whole document, and the part is taken out of it. So a part given as text is checked
// by the codec's own rules, in the context of the document's declarations, and the editor has no reader or writer of
// the format beside the codec's.
//
// A part the codec refuses only because the document's version is older than the part needs (UnsupportedVersion) is
// read at the lowest version that takes it, which comes back with it: the document's version is raised to it when the
// part goes in (master raised it to 2 for a text field).
namespace ui_editor {

struct ParsedElement final {
    UiElement element;     // without children
    std::uint32_t version; // the version the document needs for it
};

struct ParsedCanvas final {
    UiCanvas canvas; // its elements those of the canvas it was read for
    std::uint32_t version;
};

struct ParsedDeclarations final {
    UiDocument declarations; // without canvases
    std::uint32_t version;
};

// The members a declarations text may have, in the order the codec writes them.
inline constexpr std::array<std::string_view, 6> kDeclarationMembers{"design_canvas", "fonts", "default_font",
                                                                     "colors", "actions", "bindings"};

// The element as the codec writes it in canvasId (two-space indentation, a trailing newline), without its children.
// InvalidDocument (CodecError at "element") when the codec does not write it with the document's declarations.
[[nodiscard]] Result<std::string> ElementText(const UiDocument& document, std::string_view canvasId,
                                              const UiElement& element);

// An element from its gyo.ui text, read in canvasId with the document's declarations. InvalidValue for text that is no
// JSON object, or one with children (those are added, removed and moved one by one); InvalidDocument (CodecError at
// "element") as the codec refuses it.
[[nodiscard]] Result<ParsedElement> ParseElement(const UiDocument& document, std::string_view canvasId,
                                                 std::string_view text);

// The canvas's own members as the codec writes them (backdrop_color, default_focus, cancel_action, focus_order,
// hover_moves_focus; not its id and children). InvalidDocument as ElementText.
[[nodiscard]] Result<std::string> CanvasText(const UiDocument& document, const UiCanvas& canvas);

// The canvas current with its own members from text (current's id and elements kept), read as the codec reads a
// canvas with those elements: a focus order names elements of it. InvalidValue for text that is no JSON object, or
// one with an id or children; InvalidDocument (CodecError at "canvas") as the codec refuses it.
[[nodiscard]] Result<ParsedCanvas> ParseCanvas(const UiDocument& document, const UiCanvas& current,
                                               std::string_view text);

// The declarations as the codec writes them (two-space indentation, a trailing newline).
[[nodiscard]] Result<std::string> DeclarationsText(const UiDocument& document);

// The declarations with the members of text in place of the document's (the others kept), as the codec reads them on
// their own: an action or binding id unique, the default font one of the fonts. InvalidValue for text that is no JSON
// object, or one with another member (kDeclarationMembers); InvalidDocument (CodecError at "declarations") as the
// codec refuses it. Whether the elements still name what is declared is the save's to check.
[[nodiscard]] Result<ParsedDeclarations> ParseDeclarations(const UiDocument& document, std::string_view text);

} // namespace ui_editor
