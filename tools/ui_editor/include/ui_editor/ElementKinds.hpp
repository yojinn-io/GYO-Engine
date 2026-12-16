#pragma once

#include "ui_editor/Error.hpp"
#include "ui_editor/Fragments.hpp"
#include "ui_editor/UiSource.hpp"

#include "engine/ui/UiDocument.hpp"

#include <functional>
#include <optional>
#include <span>
#include <string>
#include <string_view>

// What the editor knows about each gyo.ui element kind, in one place (master's ElementSchema): adding an element kind
// to the editor means adding one entry here. The authoritative format is the ui Module's codec; tests keep this table
// in line with it (ElementKindTests). A kind's new element is written in gyo.ui's own words and read by the codec
// (ParseElement), so the defaults are checked by the codec's rules.
namespace ui_editor {

// A colour member that only this kind has (text and background styles are shared by every kind that has them).
struct ElementColorField final {
    std::string_view label; // the inspector's label
    std::string_view key;   // the element's member
    bool source;            // true: a colour source object {"color": name}; false: a colour name
};

// An integer or text member that only this kind has, edited in the inspector.
struct ElementIntegerField final {
    std::string_view label;
    std::string_view key;
    int minimum;
    int maximum;
};

struct ElementStringField final {
    std::string_view label;
    std::string_view key;
};

struct ElementKind final {
    std::string_view type; // gyo.ui's name of the kind
    GYO::Engine::Ui::UiElementType uiType{};
    bool focusable{}; // takes part in the canvas's focus order
    std::optional<GYO::Engine::Ui::UiActionPayloadType> actionPayload{}; // of the action it sends; none: it sends none
    std::optional<GYO::Engine::Ui::UiBindingType> bindingType{};         // of the binding it reads; none: it reads none
    std::span<const ElementColorField> colors{};
    bool textureAsset{}; // names an image file
    bool styledText{};   // has the text style without a text source
    std::span<const ElementIntegerField> integers{};
    std::span<const ElementStringField> strings{};
};

// What a new document's font and a new image element hold until the author chooses a file (marked kNotChosenProblem).
inline constexpr std::string_view kFontPlaceholder = "font.ttf";
inline constexpr std::string_view kImagePlaceholder = "image.png";

// Every kind, in the order the editor offers them.
[[nodiscard]] std::span<const ElementKind> ElementKinds() noexcept;
[[nodiscard]] const ElementKind* FindElementKind(std::string_view type) noexcept;
// The kind of an element; every UiElementType has one.
[[nodiscard]] const ElementKind& KindOf(GYO::Engine::Ui::UiElementType type) noexcept;

// A new document (master's default): the newest version, a design canvas of 1280x720, one font alias "default" whose
// file is kFontPlaceholder, master's palette of colours, and one empty canvas "main" on a transparent backdrop.
[[nodiscard]] UiDocument NewDocument();

// "<prefix>_<n>" for the first n that names no element of the document (in any canvas, templates included).
[[nodiscard]] std::string UniqueElementId(const UiDocument& document, std::string_view prefix);
// "<prefix>.<n>" for the first n that used does not take.
[[nodiscard]] std::string UniqueDeclarationId(std::string_view prefix, const std::function<bool(std::string_view)>& used);

// A new element of kind with master's defaults, its id unused in the document, read in canvasId. Declares in document
// the action and binding it needs (under ids not yet used) and the colours of NewDocument's palette it names that the
// document has not. An image names kImagePlaceholder. The version is the one the document needs for it
// (ParseElement); InvalidDocument as the codec refuses it.
[[nodiscard]] Result<ParsedElement> MakeDefaultElement(UiDocument& document, std::string_view canvasId,
                                                       const ElementKind& kind);

// A new empty canvas under an unused id ("canvas.<n>"), its transparent backdrop declared in document.
[[nodiscard]] UiCanvas MakeDefaultCanvas(UiDocument& document);

} // namespace ui_editor
