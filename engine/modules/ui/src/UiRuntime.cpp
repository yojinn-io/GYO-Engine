#include "engine/ui/UiRuntime.hpp"
#include "engine/ui/UiNode.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <cstddef>
#include <iomanip>
#include <locale>
#include <memory>
#include <optional>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

#include "engine/base/Assert.hpp"
#include "engine/math/scalar/Scalar.hpp"
#include "engine/text/Caret.hpp"
#include "engine/ui/UiDocumentCodec.hpp"
#include "UiTextEllipsis.hpp"

namespace GYO::Engine::Ui {
namespace {

// The thickness of a composition's underline and the width of the caret, in pixels per em.
constexpr float kUnderlineThickness = 0.06F;
constexpr float kCaretWidth = 0.08F;
// How opaque a selection's shade is, times the text's alpha.
constexpr float kSelectionAlpha = 0.35F;
// A placeholder whose colour is not written is its field's text colour at this much of its alpha (Godot's LineEdit:
// font_placeholder_color is font_color at 0.6 alpha, scene/theme/default_theme.cpp).
constexpr float kPlaceholderAlpha = 0.6F;
// A text's colour and an image's tint when not written: white (an image's tint multiplies its texture, so white
// draws the texture as it is; Unity's Graphic.color and Bevy's ImageNode::color are white by default).
constexpr UiColor kUnwrittenColor{1.0F, 1.0F, 1.0F, 1.0F};
// A text field's text is inset from its left and right edges by this much of its width (master's).
constexpr float kFieldInset = 0.04F;

[[nodiscard]] Text::HorizontalAlign ToTextAlign(const UiHorizontalAlign align) noexcept {
    switch (align) {
    case UiHorizontalAlign::Left: return Text::HorizontalAlign::Left;
    case UiHorizontalAlign::Center: return Text::HorizontalAlign::Center;
    case UiHorizontalAlign::Right: return Text::HorizontalAlign::Right;
    }
    return Text::HorizontalAlign::Left;
}

// A laid-out text aligned in its bounds: the layout's top-left corner on a whole pixel.
struct PlacedText final {
    const Text::TextLayout* layout{};
    Math::Vec2 origin{};
};

// Null layout: the font is not in text (the text is not drawn this frame). With wrapWidth the lines break to fit it
// and are aligned within it (the text Module aligns them), so the block is wrapWidth wide.
[[nodiscard]] PlacedText PlaceText(UiText& text, const std::string& fontAsset, const float sizePx,
                                   const std::string_view utf8, const UiHorizontalAlign horizontal,
                                   const UiVerticalAlign vertical, const Math::Rect bounds,
                                   const std::optional<float> wrapWidth = std::nullopt) {
    const Text::TextLayout* layout = text.Layout(fontAsset, sizePx, utf8, ToTextAlign(horizontal), wrapWidth);
    if (layout == nullptr) return {};
    const Math::Vec2 aligned =
        AlignUiText(bounds, {wrapWidth.value_or(layout->width), layout->height}, horizontal, vertical);
    return {layout, {std::round(aligned.x), std::round(aligned.y)}};
}

void AppendGlyphs(UiText& text, const PlacedText& placed, const UiColor color, const Math::Rect clip,
                  UiDrawList& drawList) {
    const Text::RasterResult raster = text.Rasterize(*placed.layout);
    for (std::size_t index = 0; index < raster.placements.size(); ++index) {
        const Text::GlyphPlacement& placement = raster.placements[index];
        if (placement.status != Text::GlyphRasterStatus::Placed) continue;
        const Text::PositionedGlyph& glyph = placed.layout->glyphs[index];
        const Math::Rect rect{
            placed.origin.x + std::round(glyph.x) + static_cast<float>(placement.left),
            placed.origin.y + std::round(glyph.y) - static_cast<float>(placement.top),
            static_cast<float>(placement.rect.width),
            static_cast<float>(placement.rect.height),
        };
        drawList.commands.emplace_back(UiGlyphDraw{rect, placement.page, placement.rect.x, placement.rect.y, color, clip});
    }
}

// The bounds a text field's text is laid out in: inset like master's.
[[nodiscard]] Math::Rect FieldTextBounds(const Math::Rect pixels) noexcept {
    const float inset = pixels.width * kFieldInset;
    return {pixels.x + inset, pixels.y, Math::Max(0.0F, pixels.width - inset * 2.0F), pixels.height};
}

[[nodiscard]] UiFailure RuntimeError(
    UiFailureCode code,
    std::string message,
    std::string path = {}) {
    return {code, std::move(message), {}, std::move(path)};
}

[[nodiscard]] bool IsValidViewport(UiViewport viewport) noexcept {
    return std::isfinite(viewport.width) && std::isfinite(viewport.height) &&
           viewport.width > 0.0F && viewport.height > 0.0F;
}

[[nodiscard]] bool MatchesScalar(
    const UiScalarValue& value,
    UiScalarType type) noexcept {
    switch (type) {
    case UiScalarType::String:
    case UiScalarType::Enum: return std::holds_alternative<std::string>(value);
    case UiScalarType::Integer: return std::holds_alternative<std::int64_t>(value);
    case UiScalarType::Number: return std::holds_alternative<double>(value);
    case UiScalarType::Boolean: return std::holds_alternative<bool>(value);
    }
    return false;
}

[[nodiscard]] bool MatchesBinding(
    const UiBindingValue& value,
    UiBindingType type) noexcept {
    switch (type) {
    case UiBindingType::String:
    case UiBindingType::Enum: return std::holds_alternative<std::string>(value);
    case UiBindingType::Integer: return std::holds_alternative<std::int64_t>(value);
    case UiBindingType::Number: return std::holds_alternative<double>(value);
    case UiBindingType::Boolean: return std::holds_alternative<bool>(value);
    case UiBindingType::List: return std::holds_alternative<UiList>(value);
    }
    return false;
}

[[nodiscard]] const UiBindingDeclaration* FindBindingDeclaration(
    const UiDocument& document,
    std::string_view id) noexcept {
    const auto found = std::find_if(
        document.bindings.begin(),
        document.bindings.end(),
        [id](const UiBindingDeclaration& candidate) { return candidate.id == id; });
    return found == document.bindings.end() ? nullptr : &*found;
}

[[nodiscard]] UiResult<const UiBindingValue*> ResolveBinding(
    const UiDocument& document,
    const UiBindingTable& bindings,
    std::string_view id) {
    const UiBindingDeclaration* declaration = FindBindingDeclaration(document, id);
    if (declaration == nullptr) {
        return Base::Err(RuntimeError(
            UiFailureCode::MissingReference,
            "UI document refers to unknown binding '" + std::string(id) + "'"));
    }
    const auto found = bindings.find(std::string(id));
    if (found == bindings.end()) {
        return Base::Err(RuntimeError(
            UiFailureCode::MissingBinding,
            "binding value '" + std::string(id) + "' was not supplied"));
    }
    if (!MatchesBinding(found->second, declaration->type)) {
        return Base::Err(RuntimeError(
            UiFailureCode::BindingTypeMismatch,
            "binding value '" + std::string(id) + "' has the wrong type"));
    }
    if (declaration->type == UiBindingType::Enum) {
        const std::string& selected = std::get<std::string>(found->second);
        if (std::find(declaration->enumValues.begin(), declaration->enumValues.end(), selected) ==
            declaration->enumValues.end()) {
            return Base::Err(RuntimeError(
                UiFailureCode::BindingTypeMismatch,
                "enum binding '" + std::string(id) + "' is outside its declared domain"));
        }
    }
    if (declaration->type == UiBindingType::List) {
        const UiList& list = std::get<UiList>(found->second);
        for (const UiListItem& item : list.items) {
            if (item.fields.size() != declaration->itemFields.size()) {
                return Base::Err(RuntimeError(
                    UiFailureCode::BindingTypeMismatch,
                    "list binding '" + std::string(id) + "' has an invalid item shape"));
            }
            for (const auto& [name, type] : declaration->itemFields) {
                const auto field = item.fields.find(name);
                if (field == item.fields.end() || !MatchesScalar(field->second, type)) {
                    return Base::Err(RuntimeError(
                        UiFailureCode::BindingTypeMismatch,
                        "list binding '" + std::string(id) + "' field '" + name + "' has the wrong type"));
                }
            }
        }
    }
    return &found->second;
}

[[nodiscard]] UiResult<UiScalarValue> ResolveScalar(
    const UiDocument& document,
    const UiBindingTable& bindings,
    const UiValueReference& reference,
    const UiListItem* item) {
    if (reference.kind == UiValueReferenceKind::ItemField) {
        if (item == nullptr) {
            return Base::Err(RuntimeError(
                UiFailureCode::RuntimeState,
                "item_field was evaluated outside a list item"));
        }
        const auto found = item->fields.find(reference.id);
        if (found == item->fields.end()) {
            return Base::Err(RuntimeError(
                UiFailureCode::MissingBinding,
                "list item field '" + reference.id + "' was not supplied"));
        }
        return found->second;
    }

    auto resolved = ResolveBinding(document, bindings, reference.id);
    if (!resolved) return Base::Err(std::move(resolved).error());
    const UiBindingValue& value = *resolved.value();
    return std::visit(
        [](const auto& typed) -> UiResult<UiScalarValue> {
            using T = std::decay_t<decltype(typed)>;
            if constexpr (std::is_same_v<T, UiList>) {
                return Base::Err(RuntimeError(
                    UiFailureCode::BindingTypeMismatch,
                    "a list cannot be formatted as scalar text"));
            } else {
                return UiScalarValue{typed};
            }
        },
        value);
}

[[nodiscard]] std::string FormatScalar(
    const UiScalarValue& value,
    UiNumberFormat format) {
    return std::visit(
        [format](const auto& typed) -> std::string {
            using T = std::decay_t<decltype(typed)>;
            if constexpr (std::is_same_v<T, std::string>) {
                return typed;
            } else if constexpr (std::is_same_v<T, bool>) {
                return typed ? "true" : "false";
            } else {
                std::ostringstream output;
                output.imbue(std::locale::classic());
                if (format.showPlus) output << std::showpos;
                output << std::fixed << std::setprecision(format.decimals)
                       << static_cast<double>(typed);
                return output.str();
            }
        },
        value);
}

[[nodiscard]] UiResult<std::string> SelectionKey(
    const UiDocument& document,
    const UiBindingTable& bindings,
    std::string_view bindingId) {
    auto resolved = ResolveBinding(document, bindings, bindingId);
    if (!resolved) return Base::Err(std::move(resolved).error());
    const UiBindingValue& value = *resolved.value();
    if (const auto* text = std::get_if<std::string>(&value)) {
        return *text;
    }
    if (const auto* boolean = std::get_if<bool>(&value)) {
        return *boolean ? "true" : "false";
    }
    return Base::Err(RuntimeError(
        UiFailureCode::BindingTypeMismatch,
        "selection binding must be boolean or enum"));
}

[[nodiscard]] UiResult<std::string> EvaluateText(
    const UiTextSource& source,
    const UiDocument& document,
    const UiBindingTable& bindings,
    const UiListItem* item) {
    switch (source.kind) {
    case UiTextSourceKind::Literal:
        return source.literal;
    case UiTextSourceKind::Value: {
        auto value = ResolveScalar(document, bindings, source.value, item);
        if (!value) return Base::Err(std::move(value).error());
        return FormatScalar(value.value(), source.format);
    }
    case UiTextSourceKind::Compose: {
        std::string result;
        for (std::size_t index = 0; index < source.composeFormat.size();) {
            const char current = source.composeFormat[index];
            if (current == '{' && index + 1U < source.composeFormat.size() &&
                source.composeFormat[index + 1U] == '{') {
                result.push_back('{');
                index += 2U;
                continue;
            }
            if (current == '}' && index + 1U < source.composeFormat.size() &&
                source.composeFormat[index + 1U] == '}') {
                result.push_back('}');
                index += 2U;
                continue;
            }
            if (current != '{') {
                result.push_back(current);
                ++index;
                continue;
            }
            const std::size_t end = source.composeFormat.find('}', index + 1U);
            const std::string name = source.composeFormat.substr(index + 1U, end - index - 1U);
            // Validate guarantees every referenced placeholder exists.
            const auto placeholderEntry = source.placeholders.find(name);
            GYO_ASSERT(placeholderEntry != source.placeholders.end());
            const UiTextPlaceholder& placeholder = placeholderEntry->second;
            auto value = ResolveScalar(document, bindings, placeholder.value, item);
            if (!value) return Base::Err(std::move(value).error());
            result += FormatScalar(value.value(), placeholder.format);
            index = end + 1U;
        }
        return result;
    }
    case UiTextSourceKind::Select: {
        auto key = SelectionKey(document, bindings, source.selectionBinding);
        if (!key) return Base::Err(std::move(key).error());
        const auto selected = source.cases.find(key.value());
        if (selected == source.cases.end()) {
            return Base::Err(RuntimeError(
                UiFailureCode::BindingTypeMismatch,
                "text selection has no case for '" + key.value() + "'"));
        }
        return selected->second;
    }
    }
    GYO_UNREACHABLE();
}

[[nodiscard]] UiResult<UiColor> EvaluateColor(
    const UiColorSource& source,
    const UiDocument& document,
    const UiBindingTable& bindings) {
    std::string colorId;
    if (source.kind == UiColorSourceKind::Color) {
        colorId = source.color;
    } else {
        auto key = SelectionKey(document, bindings, source.selectionBinding);
        if (!key) return Base::Err(std::move(key).error());
        const auto selected = source.cases.find(key.value());
        if (selected == source.cases.end()) {
            return Base::Err(RuntimeError(
                UiFailureCode::BindingTypeMismatch,
                "color selection has no case for '" + key.value() + "'"));
        }
        colorId = selected->second;
    }
    const auto color = document.colors.find(colorId);
    if (color == document.colors.end()) {
        return Base::Err(RuntimeError(UiFailureCode::MissingReference, "unknown color '" + colorId + "'"));
    }
    return color->second;
}

// Validate guarantees every colour an element names exists.
[[nodiscard]] UiColor NamedColor(const UiDocument& document, std::string_view id) {
    const auto color = document.colors.find(std::string(id));
    GYO_ASSERT(color != document.colors.end());
    return color->second;
}

[[nodiscard]] UiCanvasFit MakeFit(const UiDocument& document, UiViewport viewport) noexcept {
    return FitDesignCanvas(document.designCanvas.size, viewport);
}

// The element's rect in its parent's: its pivot at its anchors' pivot point moved by position, and size around it (so
// a size that grows grows away from the pivot: right and down at 0, left and up at 1, Godot's grow direction).
[[nodiscard]] Math::Rect ResolveDesignRect(
    const UiRectTransform& transform,
    Math::Rect parent,
    Math::Vec2 position,
    Math::Vec2 size) noexcept {
    const float anchorWidth = transform.anchorMax.x - transform.anchorMin.x;
    const float anchorHeight = transform.anchorMax.y - transform.anchorMin.y;
    const float anchorPivotX = parent.x +
        (transform.anchorMin.x + anchorWidth * transform.pivot.x) * parent.width;
    const float anchorPivotY = parent.y +
        (transform.anchorMin.y + anchorHeight * transform.pivot.y) * parent.height;
    return {
        anchorPivotX + position.x - transform.pivot.x * size.x,
        anchorPivotY + position.y - transform.pivot.y * size.y,
        size.x,
        size.y,
    };
}

[[nodiscard]] constexpr float Axis(const Math::Vec2 value, const std::size_t axis) noexcept {
    return axis == 0 ? value.x : value.y;
}

[[nodiscard]] Math::Rect ToPixels(Math::Rect design, UiCanvasFit fit) noexcept {
    return {
        fit.offset.x + design.x * fit.scale,
        fit.offset.y + design.y * fit.scale,
        design.width * fit.scale,
        design.height * fit.scale,
    };
}

[[nodiscard]] const UiElement* FindElement(
    const std::vector<UiElement>& elements,
    std::string_view id) noexcept {
    for (const UiElement& element : elements) {
        if (element.id == id) return &element;
        if (const UiElement* child = FindElement(element.children, id)) return child;
    }
    return nullptr;
}

// What an element reads from the bindings and its list item, resolved: its colour (Panel, Image), its text and the
// text's colour (Text, Button, HorizontalSlider; a TextField's text colour), its value (HorizontalSlider,
// FixedStepList, TextField). Resolved once in the walk and handed to the visit, which takes them as they are.
struct ElementReads final {
    // A panel's colour (none: not written, not drawn) or an image's tint (kUnwrittenColor when not written).
    std::optional<UiColor> color;
    std::string text;
    UiColor textColor = kUnwrittenColor;
    const UiBindingValue* value{};
};

// The first read that does not resolve is why the element is left out of the frame.
[[nodiscard]] UiResult<ElementReads> ResolveElementReads(
    const UiElement& element,
    const UiListItem* item,
    const UiDocument& document,
    const UiBindingTable& bindings) {
    ElementReads reads;
    // None when the colour is not written.
    const auto resolveColor = [&](const std::optional<UiColorSource>& source) -> UiResult<std::optional<UiColor>> {
        if (!source) return std::optional<UiColor>{};
        auto color = EvaluateColor(*source, document, bindings);
        if (!color) return Base::Err(std::move(color).error());
        return std::optional<UiColor>(color.value());
    };
    const auto resolveTextColor = [&]() -> UiResult<void> {
        auto color = resolveColor(element.textStyle.color);
        if (!color) return Base::Err(std::move(color).error());
        reads.textColor = color.value().value_or(kUnwrittenColor);
        return {};
    };
    const auto resolveText = [&]() -> UiResult<void> {
        auto text = EvaluateText(element.text, document, bindings, item);
        if (!text) return Base::Err(std::move(text).error());
        reads.text = std::move(text).value();
        return resolveTextColor();
    };
    const auto resolveValue = [&]() -> UiResult<void> {
        auto value = ResolveBinding(document, bindings, element.binding);
        if (!value) return Base::Err(std::move(value).error());
        reads.value = value.value();
        return {};
    };
    UiResult<void> resolved;
    switch (element.type) {
    case UiElementType::Container:
        break;
    case UiElementType::Panel:
    case UiElementType::Image: {
        auto color = resolveColor(element.color);
        if (!color) return Base::Err(std::move(color).error());
        reads.color = element.type == UiElementType::Image ? color.value().value_or(kUnwrittenColor) : color.value();
        break;
    }
    case UiElementType::Text:
    case UiElementType::Button:
        resolved = resolveText();
        break;
    case UiElementType::HorizontalSlider:
        resolved = resolveText();
        if (resolved) resolved = resolveValue();
        break;
    case UiElementType::FixedStepList:
        resolved = resolveValue();
        break;
    case UiElementType::TextField:
        resolved = resolveTextColor();
        if (resolved) resolved = resolveValue();
        break;
    }
    if (!resolved) return Base::Err(std::move(resolved).error());
    return reads;
}

// The font asset id an element's text uses. Validate guarantees the alias exists.
[[nodiscard]] const std::string& FontAssetOf(const UiElement& element, const UiDocument& document) {
    const std::string& alias = element.textStyle.font.empty() ? document.defaultFont : element.textStyle.font;
    const auto font = document.fonts.find(alias);
    GYO_ASSERT(font != document.fonts.end());
    return font->second;
}

[[nodiscard]] bool Wraps(const UiElement& element) noexcept {
    return element.textStyle.lineBreak.value_or(UiLineBreak::NoWrap) == UiLineBreak::WordBoundary;
}

// The list item an element is evaluated in: the item for text and the index
// for the evaluated layout. Both are empty outside fixed-step list templates.
struct ListPosition final {
    const UiListItem* item{};
    std::optional<std::size_t> index;
};

// What an element shown this frame resolved to before it is sized and placed.
struct ResolvedElement final {
    Math::Vec2 position;
    ElementReads reads;
};

// Whether the element is shown (version 4's visible; true when not written), its position (a value source per axis,
// or position) and its reads. None: hidden, which is no failure. A failure: why the element is left out.
[[nodiscard]] UiResult<std::optional<ResolvedElement>> ResolveElement(
    const UiElement& element,
    const UiListItem* item,
    const UiDocument& document,
    const UiBindingTable& bindings) {
    if (element.visible) {
        auto shown = ResolveScalar(document, bindings, *element.visible, item);
        if (!shown) return Base::Err(std::move(shown).error());
        // Validate types the source boolean; ResolveBinding and the item's shape check the value.
        if (!std::get<bool>(shown.value())) return std::optional<ResolvedElement>{};
    }
    Math::Vec2 position = element.rect.position;
    for (std::size_t axis = 0; axis < 2; ++axis) {
        if (!element.rect.positionSources[axis]) continue;
        auto value = ResolveScalar(document, bindings, *element.rect.positionSources[axis], item);
        if (!value) return Base::Err(std::move(value).error());
        // A number or an integer (Validate).
        const double read = std::holds_alternative<double>(value.value())
            ? std::get<double>(value.value())
            : static_cast<double>(std::get<std::int64_t>(value.value()));
        if (!std::isfinite(read) || std::fabs(read) > static_cast<double>(std::numeric_limits<float>::max())) {
            return Base::Err(RuntimeError(UiFailureCode::RuntimeState,
                                          "element '" + element.id + "' read a position that is not finite"));
        }
        (axis == 0 ? position.x : position.y) = static_cast<float>(read);
    }
    auto reads = ResolveElementReads(element, item, document, bindings);
    if (!reads) return Base::Err(std::move(reads).error());
    return std::optional<ResolvedElement>{ResolvedElement{position, std::move(reads).value()}};
}

// The trees the layout walks. Each has a Node (a place whose elements are walked), Children(node, visit) calling
// visit(element, its node) for the elements there in order, Rows(list's node, count, visit) calling visit(index, the
// row's node) for a fixed-step list's rows below count, and Entity(node).
//
// The document's elements (a UiRuntime's own layout, which its interaction hits until it moves onto the element
// entities): a node is a list of elements and the template its rows repeat.
struct DocumentTree final {
    struct Node final {
        const std::vector<UiElement>* children{};
        const std::vector<UiElement>* rowTemplate{};
    };

    template <class Visit>
    void Children(const Node node, Visit&& visit) const {
        for (const UiElement& element : *node.children) visit(element, Node{&element.children, &element.itemTemplate});
    }
    template <class Visit>
    void Rows(const Node list, const std::size_t count, Visit&& visit) const {
        for (std::size_t index = 0; index < count; ++index) visit(index, Node{list.rowTemplate, nullptr});
    }
    [[nodiscard]] static EntityStore::EntityId Entity(Node) noexcept { return {}; }
};

// A root's element entities (UiNode.hpp): a node is an entity; its elements are its children with a UiNode, a list's
// rows the children of its UiListItems (in attach order, which is row order: rows change only at the tail).
struct NodeTree final {
    using Node = Kernel::EntityId;
    const UiNodeQueries& queries;

    [[nodiscard]] std::span<const Node> ChildrenOf(const Node node) const {
        const Kernel::Children* children = queries.children.Get<Kernel::Children>(node);
        if (children == nullptr) return {};
        return {children->begin(), children->size()};
    }
    template <class Visit>
    void Children(const Node node, Visit&& visit) const {
        for (const Node child : ChildrenOf(node)) {
            const UiNode* element = queries.nodes.Get<UiNode>(child);
            if (element != nullptr && element->element) visit(*element->element, child);
        }
    }
    template <class Visit>
    void Rows(const Node list, const std::size_t count, Visit&& visit) const {
        for (const Node child : ChildrenOf(list)) {
            if (!queries.listItems.Contains(child)) continue;
            for (const Node row : ChildrenOf(child)) {
                const UiListRow* at = queries.rows.Get<UiListRow>(row);
                if (at != nullptr && at->index < count) visit(at->index, row);
            }
            return;
        }
    }
    [[nodiscard]] static EntityStore::EntityId Entity(const Node node) noexcept { return node; }
};

// The sizes of elements (version 4's fit_content and size limits; Bevy's Val::Auto with min and max sizes,
// bevy_ui/src/ui_node.rs). Without them an element's size is its anchors' span of its parent plus size_delta, as
// before. With fit_content an axis is the element's content: a text's laid out (at the size it is drawn at, then
// back in design units), a panel's or a container's the least that holds each of its children shown (Godot's
// PanelContainer, scene/gui/panel_container.cpp): a child anchored at the start needs its position and the part of
// its size after its pivot, a child stretched across it needs its own content less its size_delta; children anchored
// elsewhere are placed in whatever size the parent ends with. Other kinds have no content. Width comes first: a text's
// height is measured broken at the width its element ended with (taffy measures text the same way).
template <class Tree>
struct ElementSizer final {
    using Node = typename Tree::Node;
    const Tree& tree;
    const UiDocument& document;
    const UiBindingTable& bindings;
    UiText& text;
    float scale;

    [[nodiscard]] static float Limit(const UiElement& element, const std::size_t axis, float size) noexcept {
        if (element.rect.maxSize[axis]) size = Math::Min(size, *element.rect.maxSize[axis]);
        if (element.rect.minSize[axis]) size = Math::Max(size, *element.rect.minSize[axis]);
        return size;
    }

    // The size on axis in a parent parentExtent long on it; on y, width is the element's own width. node: where the
    // element's children are.
    [[nodiscard]] float Size(const UiElement& element, const Node node, const ResolvedElement& resolved,
                             const ListPosition& position, const std::size_t axis, const float parentExtent,
                             const float width) const {
        if (element.rect.fitContent && (*element.rect.fitContent)[axis]) {
            return Limit(element, axis, Content(element, node, resolved, position, axis, width).value_or(0.0F));
        }
        const float span = Axis(element.rect.anchorMax, axis) - Axis(element.rect.anchorMin, axis);
        return Limit(element, axis, parentExtent * span + Axis(element.rect.sizeDelta, axis));
    }

    // None: the kind has no content.
    [[nodiscard]] std::optional<float> Content(const UiElement& element, const Node node,
                                               const ResolvedElement& resolved, const ListPosition& position,
                                               const std::size_t axis, const float width) const {
        switch (element.type) {
        case UiElementType::Text:
        case UiElementType::Button:
            return TextContent(element, resolved.reads.text, axis, width);
        case UiElementType::Panel:
        case UiElementType::Container:
            return ChildrenContent(node, position, axis, width);
        case UiElementType::Image:
        case UiElementType::HorizontalSlider:
        case UiElementType::FixedStepList:
        case UiElementType::TextField:
            return std::nullopt;
        }
        return std::nullopt;
    }

    // An empty text, or one whose font is not in text, measures as nothing (it is not drawn).
    [[nodiscard]] float TextContent(const UiElement& element, const std::string& utf8, const std::size_t axis,
                                    const float width) const {
        if (utf8.empty()) return 0.0F;
        std::optional<float> wrapWidth;
        if (Wraps(element)) {
            if (axis == 1) {
                wrapWidth = width * scale;
            } else if (element.rect.maxSize[0]) {
                wrapWidth = *element.rect.maxSize[0] * scale;
            }
        }
        const Text::TextLayout* layout = text.Layout(FontAssetOf(element, document), element.textStyle.pointSize * scale,
                                                     utf8, ToTextAlign(element.textStyle.horizontalAlign), wrapWidth);
        if (layout == nullptr) return 0.0F;
        return (axis == 0 ? layout->width : layout->height) / scale;
    }

    [[nodiscard]] float ChildrenContent(const Node node, const ListPosition& position, const std::size_t axis,
                                        const float width) const {
        float content = 0.0F;
        tree.Children(node, [&](const UiElement& child, const Node childNode) {
            auto resolved = ResolveElement(child, position.item, document, bindings);
            if (!resolved || !resolved.value()) return;
            const ResolvedElement& shown = *resolved.value();
            const float anchorMin = Axis(child.rect.anchorMin, axis);
            const float anchorMax = Axis(child.rect.anchorMax, axis);
            // On y the child's own width, in this element's width. A child of negative size is left out of the walk,
            // so it holds nothing.
            const float childWidth = axis == 1 ? Size(child, childNode, shown, position, 0, width, 0.0F) : 0.0F;
            if (childWidth < 0.0F) return;
            if (anchorMin == 0.0F && anchorMax == 0.0F) {
                const float size = Size(child, childNode, shown, position, axis, 0.0F, childWidth);
                if (size < 0.0F) return;
                content = Math::Max(content, Axis(shown.position, axis) + (1.0F - Axis(child.rect.pivot, axis)) * size);
            } else if (anchorMin == 0.0F && anchorMax == 1.0F) {
                const std::optional<float> own = Content(child, childNode, shown, position, axis, childWidth);
                if (!own) return;
                content = Math::Max(content, Limit(child, axis, *own) - Axis(child.rect.sizeDelta, axis));
            }
        });
        return content;
    }
};

// The single layout walk shared by evaluation and composition: each element is
// resolved (shown, its position and reads), sized and placed in its parent,
// visited, then its list items (fixed-step lists only) and its children follow
// in document order. An element hidden (visible false) is left out with its
// list items and children, which is no failure. An element of negative size, or
// whose position or reads do not resolve, is left out with its list items and
// children, told in skipped; its siblings go on. Both walks leave out the same
// elements, so what is drawn is what takes part in hits, focus and events.
template <class Tree, class Visit>
struct ElementWalk final {
    using Node = typename Tree::Node;
    const Tree& tree;
    const UiDocument& document;
    const UiBindingTable& bindings;
    const ElementSizer<Tree>& sizer;
    Visit& visit;
    std::vector<UiSkippedElement>& skipped;

    void operator()(const Node parentNode, Math::Rect parent, Math::Rect parentClip, ListPosition position) const {
        tree.Children(parentNode, [&](const UiElement& element, const Node node) {
            auto resolved = ResolveElement(element, position.item, document, bindings);
            if (!resolved) {
                skipped.push_back({element.id, position.index, std::move(resolved).error()});
                return;
            }
            if (!resolved.value()) return;
            const ResolvedElement& shown = *resolved.value();
            // A negative width is told before the height is measured at it.
            const float width = sizer.Size(element, node, shown, position, 0, parent.width, 0.0F);
            const float height =
                width < 0.0F ? 0.0F : sizer.Size(element, node, shown, position, 1, parent.height, width);
            if (width < 0.0F || height < 0.0F) {
                skipped.push_back({element.id, position.index,
                                   RuntimeError(UiFailureCode::RuntimeState,
                                                "element '" + element.id + "' resolved to a negative size")});
                return;
            }
            const Math::Rect design = ResolveDesignRect(element.rect, parent, shown.position, {width, height});
            const Math::Rect clip = Math::Intersection(parentClip, design);
            visit(element, design, clip, position, shown.reads, Tree::Entity(node));
            if (element.type == UiElementType::FixedStepList) {
                const UiList& list = std::get<UiList>(*shown.reads.value);
                const std::size_t count = Math::Min(element.maxItems, list.items.size());
                tree.Rows(node, count, [&](const std::size_t index, const Node row) {
                    Math::Rect itemRect = design;
                    itemRect.x += element.itemStep.x * static_cast<float>(index);
                    itemRect.y += element.itemStep.y * static_cast<float>(index);
                    (*this)(row, itemRect, Math::Intersection(clip, itemRect), ListPosition{&list.items[index], index});
                });
            }
            (*this)(node, design, clip, position);
        });
    }
};

// Each binding at its preview value (an editor's preview).
[[nodiscard]] UiBindingTable PreviewBindings(const UiDocument& document) {
    UiBindingTable bindings;
    for (const UiBindingDeclaration& declaration : document.bindings) {
        if (declaration.preview) bindings.emplace(declaration.id, *declaration.preview);
    }
    return bindings;
}

// The elements at top in tree, laid out in the document's design canvas; fit is the design canvas in the viewport (a
// text is measured at the size it is drawn at).
template <class Tree, class Visit>
void WalkTree(const Tree& tree, const typename Tree::Node top, const UiDocument& document,
              const UiBindingTable& bindings, UiText& text, const UiCanvasFit fit, Visit& visit,
              std::vector<UiSkippedElement>& skipped) {
    const Math::Rect root{0.0F, 0.0F, document.designCanvas.size.x, document.designCanvas.size.y};
    const ElementSizer<Tree> sizer{tree, document, bindings, text, fit.scale};
    ElementWalk<Tree, Visit>{tree, document, bindings, sizer, visit, skipped}(top, root, root, {});
}

template <class Visit>
void WalkCanvas(const UiDocument& document, const UiCanvas& canvas, const UiBindingTable& bindings, UiText& text,
                const UiCanvasFit fit, Visit& visit, std::vector<UiSkippedElement>& skipped) {
    const DocumentTree tree;
    WalkTree(tree, DocumentTree::Node{&canvas.children, nullptr}, document, bindings, text, fit, visit, skipped);
}

// What one element laid out at design, clipped to clip, adds to a layout (in pixels of fit's viewport).
[[nodiscard]] UiEvaluatedElement Evaluated(const UiElement& element, const Math::Rect design, const Math::Rect clip,
                                           const UiCanvasFit fit, const std::size_t drawOrder,
                                           const ListPosition& position, const EntityStore::EntityId node) {
    return {
        element.id,
        element.type,
        ToPixels(design, fit),
        ToPixels(clip, fit),
        drawOrder,
        element.type == UiElementType::Button || element.type == UiElementType::HorizontalSlider ||
            element.type == UiElementType::TextField,
        position.index,
        node,
    };
}

[[nodiscard]] double QuantizeSlider(const UiElement& slider, double value) noexcept {
    value = Math::Clamp(value, slider.minimum, slider.maximum);
    const double steps = std::round((value - slider.minimum) / slider.step);
    return Math::Clamp(slider.minimum + steps * slider.step, slider.minimum, slider.maximum);
}

[[nodiscard]] UiResult<double> SliderValue(
    const UiDocument& document,
    const UiBindingTable& bindings,
    const UiElement& slider) {
    auto value = ResolveBinding(document, bindings, slider.binding);
    if (!value) return Base::Err(std::move(value).error());
    return std::get<double>(*value.value());
}

[[nodiscard]] UiResult<std::string> FieldValue(
    const UiDocument& document,
    const UiBindingTable& bindings,
    const UiElement& field) {
    auto value = ResolveBinding(document, bindings, field.binding);
    if (!value) return Base::Err(std::move(value).error());
    return std::get<std::string>(*value.value());
}

[[nodiscard]] UiResult<std::optional<UiActionEvent>> SliderEvent(
    const UiDocument& document,
    const UiBindingTable& bindings,
    const UiElement& slider,
    double candidate) {
    auto current = SliderValue(document, bindings, slider);
    if (!current) return Base::Err(std::move(current).error());
    const double quantized = QuantizeSlider(slider, candidate);
    if (std::abs(quantized - current.value()) <= 1.0e-9) {
        return std::nullopt;
    }
    return UiActionEvent{
        slider.action, slider.id, quantized};
}

[[nodiscard]] UiResult<std::optional<UiActionEvent>> SliderPointerEvent(
    const UiDocument& document,
    const UiBindingTable& bindings,
    const UiElement& slider,
    Math::Rect sliderPixels,
    float pointerX) {
    if (sliderPixels.width <= 0.0F) {
        return Base::Err(RuntimeError(
            UiFailureCode::RuntimeState, "slider resolved to a non-positive width"));
    }
    const double ratio = Math::Clamp(
        static_cast<double>((pointerX - sliderPixels.x) / sliderPixels.width), 0.0, 1.0);
    return SliderEvent(
        document,
        bindings,
        slider,
        slider.minimum + (slider.maximum - slider.minimum) * ratio);
}

// The text field being edited (Design Invariant 4): the edit lives only
// until it is submitted, cancelled, unfocused or overtaken by its binding.
struct TextEdit final {
    std::string element;
    std::string text;
    std::size_t cursor{};          // bytes, at a code point boundary
    bool selectAll{};
    std::string composition;       // shown only (Design Invariant 6)
    std::int32_t compositionCursorByte{-1};
    std::string startValue;        // the binding value when editing began
};

[[nodiscard]] std::size_t SequenceLength(const unsigned char lead) noexcept {
    return lead < 0x80 ? 1 : (lead >> 5) == 0x6 ? 2 : (lead >> 4) == 0xE ? 3 : (lead >> 3) == 0x1E ? 4 : 0;
}

// The byte offset of code point index (clamped to the end) in valid UTF-8.
[[nodiscard]] std::size_t CodePointOffset(std::string_view utf8, std::size_t index) noexcept {
    std::size_t offset = 0;
    while (index > 0 && offset < utf8.size()) {
        offset = UiNextCodePoint(utf8, offset);
        --index;
    }
    return offset;
}

void ApplyTextInput(TextEdit& edit, const UiTextInput& input, const UiElement& field, const UiTextFilter& filter) {
    const auto clearSelection = [&edit] {
        if (!edit.selectAll) return false;
        edit.text.clear();
        edit.cursor = 0;
        edit.selectAll = false;
        return true;
    };
    switch (input.kind) {
    case UiTextInputKind::Insert: {
        // Committed text ends a composition (the input method committed it).
        edit.composition.clear();
        edit.compositionCursorByte = -1;
        // The filter's result is cleaned too: ui keeps one line of whole code points.
        std::string accepted = UiSingleLineText(filter ? filter(field.id, input.text) : input.text);
        if (accepted.empty()) break;
        clearSelection();
        const std::size_t used = UiCodePointCount(edit.text);
        const std::size_t room = field.maxLength > used ? field.maxLength - used : 0;
        accepted.resize(CodePointOffset(accepted, room));
        edit.text.insert(edit.cursor, accepted);
        edit.cursor += accepted.size();
        break;
    }
    case UiTextInputKind::Composition:
        edit.composition = UiSingleLineText(input.text);
        edit.compositionCursorByte = input.cursorByte;
        break;
    case UiTextInputKind::Backspace:
        if (clearSelection() || edit.cursor == 0) break;
        {
            const std::size_t previous = UiPreviousCodePoint(edit.text, edit.cursor);
            edit.text.erase(previous, edit.cursor - previous);
            edit.cursor = previous;
        }
        break;
    case UiTextInputKind::Delete:
        if (clearSelection() || edit.cursor >= edit.text.size()) break;
        edit.text.erase(edit.cursor, UiNextCodePoint(edit.text, edit.cursor) - edit.cursor);
        break;
    case UiTextInputKind::MoveLeft:
        edit.selectAll = false;
        edit.cursor = UiPreviousCodePoint(edit.text, edit.cursor);
        break;
    case UiTextInputKind::MoveRight:
        edit.selectAll = false;
        edit.cursor = UiNextCodePoint(edit.text, edit.cursor);
        break;
    case UiTextInputKind::MoveHome:
        edit.selectAll = false;
        edit.cursor = 0;
        break;
    case UiTextInputKind::MoveEnd:
        edit.selectAll = false;
        edit.cursor = edit.text.size();
        break;
    case UiTextInputKind::SelectAll:
        edit.selectAll = !edit.text.empty();
        edit.cursor = edit.text.size();
        break;
    }
}

struct ComposeContext final {
    const UiDocument& document;
    const UiInteractionState& interaction;
    std::string_view pressedElement;
    UiCanvasFit fit;
    UiFrame& frame;
    UiText& text;
    const TextEdit* edit{};
};

// The width an element's text lines are fitted to: none for clip (the default), width for ellipsis.
[[nodiscard]] std::optional<float> FitWidth(const UiElement& element, const float width) noexcept {
    switch (element.textStyle.overflow.value_or(UiTextOverflow::Clip)) {
    case UiTextOverflow::Clip: return std::nullopt;
    case UiTextOverflow::Ellipsis: return width;
    }
    return std::nullopt;
}

// utf8 in element's font and size, aligned in pixelBounds, its lines wider than fitWidth ellipsized (none: left as
// they are, clipped by clipPixels); an empty text, or one whose font is not in text, draws nothing. A text that wraps
// (line_break word_boundary) breaks its lines to fit pixelBounds' width, and with fitWidth the lines below
// pixelBounds' height are left out and the last one shown ends with the ellipsis (Detail::EllipsizeWrapped).
void AppendText(const UiElement& element, const std::string_view utf8, const UiColor color,
                const UiHorizontalAlign align, const Math::Rect pixelBounds, const std::optional<float> fitWidth,
                const Math::Rect clipPixels, ComposeContext& context) {
    if (utf8.empty()) return;
    const std::string& font = FontAssetOf(element, context.document);
    const float sizePx = element.textStyle.pointSize * context.fit.scale;
    const std::optional<float> wrapWidth = Wraps(element) ? std::optional<float>(pixelBounds.width) : std::nullopt;
    std::optional<std::string> fitted;
    if (fitWidth && wrapWidth) {
        fitted = Detail::EllipsizeWrapped(context.text, font, sizePx, utf8, ToTextAlign(align), *fitWidth,
                                          pixelBounds.height);
    } else if (fitWidth) {
        fitted = Detail::EllipsizeLines(context.text, font, sizePx, utf8, ToTextAlign(align), *fitWidth);
    }
    const PlacedText placed = PlaceText(context.text, font, sizePx, fitted ? std::string_view(*fitted) : utf8, align,
                                        element.textStyle.verticalAlign, pixelBounds, wrapWidth);
    if (placed.layout == nullptr) return;
    AppendGlyphs(context.text, placed, color, clipPixels, context.frame.drawList);
}

// A text field's editing marks over its text: the selection, the composition's underline and the caret. Offsets are
// bytes of the shown text.
void AppendEditMarks(const PlacedText& placed, const TextEdit& edit, const std::size_t shownSize, const float sizePx,
                     const UiColor color, const Math::Rect clip, const Math::Rect field, ComposeContext& context) {
    const Text::TextLayout& layout = *placed.layout;
    UiDrawList& drawList = context.frame.drawList;
    std::vector<Text::Rect> rects;
    if (edit.selectAll && shownSize > 0) {
        Text::RangeRects(layout, 0, Detail::SnapToGrapheme(layout, shownSize), rects);
        UiColor shade = color;
        shade.alpha *= kSelectionAlpha;
        for (const Text::Rect& r : rects) {
            drawList.commands.emplace_back(UiQuadDraw{{placed.origin.x + r.x, placed.origin.y + r.y, r.width, r.height}, shade, clip});
        }
    }
    const float thickness = Math::Max(1.0F, std::round(sizePx * kUnderlineThickness));
    const std::uint32_t compositionBegin = Detail::SnapToGrapheme(layout, edit.cursor);
    const std::uint32_t compositionEnd = Detail::SnapToGrapheme(layout, edit.cursor + edit.composition.size());
    if (compositionEnd > compositionBegin) {
        rects.clear();
        Text::RangeRects(layout, compositionBegin, compositionEnd, rects);
        for (const Text::Rect& r : rects) {
            drawList.commands.emplace_back(UiQuadDraw{
                {placed.origin.x + r.x, placed.origin.y + r.y + r.height - thickness, r.width, thickness}, color, clip});
        }
    }
    // The composition's caret is in bytes of the composition (input's unit); SnapToGrapheme keeps it on a boundary.
    const std::size_t cursor = edit.compositionCursorByte < 0
        ? edit.cursor + edit.composition.size()
        : edit.cursor + Math::Min(static_cast<std::size_t>(edit.compositionCursorByte), edit.composition.size());
    const Text::CaretRect caret = Text::CaretAt(layout, Text::Caret{Detail::SnapToGrapheme(layout, cursor)});
    const float width = Math::Max(1.0F, std::round(sizePx * kCaretWidth));
    drawList.commands.emplace_back(UiQuadDraw{
        {placed.origin.x + caret.x, placed.origin.y + caret.top, width, caret.height}, color, clip});
    context.frame.editArea = UiEditArea{field, placed.origin.x + caret.x - field.x};
}

// A quad of the colour named; a name not written draws nothing.
void AppendFill(const UiDocument& document, UiDrawList& drawList, const Math::Rect rect, const std::string_view name,
                const Math::Rect clip) {
    if (name.empty()) return;
    drawList.commands.emplace_back(UiQuadDraw{rect, NamedColor(document, name), clip});
}

// The background colour of a pressable element in its state. A state not written is the one before it (pressed:
// focused; focused: normal), as the reader fills them, so a document drawn and the same document written and read
// again draw alike.
[[nodiscard]] std::string_view StateColor(const UiElement& element, const bool pressed, const bool focused) noexcept {
    const UiButtonColors& colors = element.background;
    const std::string_view whenFocused = colors.focused.empty() ? std::string_view(colors.normal) : colors.focused;
    if (pressed) return colors.pressed.empty() ? whenFocused : colors.pressed;
    if (focused) return whenFocused;
    return colors.normal;
}

// Composition of one element laid out at pixels, clipped to clipPixels, from what it reads; the walk supplies its list
// items and children.
void ComposeElement(const UiElement& element, const Math::Rect pixels, const Math::Rect clipPixels,
                    const ElementReads& reads, ComposeContext& context) {
    UiDrawList& drawList = context.frame.drawList;
    const bool pressed =
        context.interaction.capturedElement == element.id || context.pressedElement == element.id;
    const bool focused = context.interaction.focusedElement == element.id;

    switch (element.type) {
    case UiElementType::Container:
    case UiElementType::FixedStepList:
        // The walk composes a list's items.
        break;
    case UiElementType::Panel:
        if (reads.color) drawList.commands.emplace_back(UiQuadDraw{pixels, *reads.color, clipPixels});
        break;
    case UiElementType::Image:
        drawList.commands.emplace_back(UiImageDraw{pixels, element.sourceUv, element.textureAsset, *reads.color, clipPixels});
        break;
    case UiElementType::Text:
        AppendText(element, reads.text, reads.textColor, element.textStyle.horizontalAlign, pixels,
                   FitWidth(element, pixels.width), clipPixels, context);
        break;
    case UiElementType::Button:
        AppendFill(context.document, drawList, pixels, StateColor(element, pressed, focused), clipPixels);
        AppendText(element, reads.text, reads.textColor, element.textStyle.horizontalAlign, pixels,
                   FitWidth(element, pixels.width), clipPixels, context);
        break;
    case UiElementType::HorizontalSlider: {
        AppendFill(context.document, drawList, pixels, StateColor(element, pressed, focused), clipPixels);
        const double clamped = Math::Clamp(std::get<double>(*reads.value), element.minimum, element.maximum);
        const float ratio = static_cast<float>((clamped - element.minimum) / (element.maximum - element.minimum));
        const Math::Rect textBounds{
            pixels.x + pixels.width * 0.04F,
            pixels.y + pixels.height * 0.08F,
            pixels.width * 0.92F,
            pixels.height * 0.48F,
        };
        // The value is shown whole; the label fits in what is left of the line beside it.
        const std::string value = FormatScalar(UiScalarValue{clamped}, element.valueFormat);
        const Text::TextLayout* valueLayout =
            context.text.Layout(FontAssetOf(element, context.document), element.textStyle.pointSize * context.fit.scale,
                                value, Text::HorizontalAlign::Right);
        const float valueWidth = valueLayout == nullptr ? 0.0F : valueLayout->width;
        AppendText(element, reads.text, reads.textColor, UiHorizontalAlign::Left, textBounds,
                   FitWidth(element, Math::Max(0.0F, textBounds.width - valueWidth)), clipPixels, context);
        AppendText(element, value, reads.textColor, UiHorizontalAlign::Right, textBounds, std::nullopt, clipPixels,
                   context);
        const Math::Rect track{
            pixels.x + pixels.width * 0.04F,
            pixels.y + pixels.height * 0.72F,
            pixels.width * 0.92F,
            Math::Max(2.0F, pixels.height * 0.10F),
        };
        AppendFill(context.document, drawList, track, element.trackColor, clipPixels);
        AppendFill(context.document, drawList, {track.x, track.y, track.width * ratio, track.height}, element.fillColor,
                   clipPixels);
        const float thumbWidth = Math::Max(6.0F, pixels.height * 0.14F);
        AppendFill(context.document, drawList,
                   {track.x + track.width * ratio - thumbWidth * 0.5F, track.y - track.height, thumbWidth,
                    track.height * 3.0F},
                   element.thumbColor, clipPixels);
        break;
    }
    case UiElementType::TextField: {
        const bool editing = context.edit != nullptr && context.edit->element == element.id;
        AppendFill(context.document, drawList, pixels,
                   StateColor(element, editing || context.pressedElement == element.id, focused), clipPixels);
        UiColor color = reads.textColor;
        std::string shown;
        if (editing) {
            const TextEdit& edit = *context.edit;
            shown = edit.text;
            shown.insert(edit.cursor, edit.composition);
        } else {
            shown = std::get<std::string>(*reads.value);
            if (shown.empty() && !element.placeholder.empty()) {
                shown = element.placeholder;
                if (element.placeholderColor.empty()) {
                    color.alpha *= kPlaceholderAlpha;
                } else {
                    color = NamedColor(context.document, element.placeholderColor);
                }
            }
        }
        // The text is inset like the slider's label and clipped to the field: a field does not scroll, so it is
        // sized for its max_length.
        const Math::Rect fieldClip = Math::Intersection(clipPixels, pixels);
        const float sizePx = element.textStyle.pointSize * context.fit.scale;
        // An empty field being edited is laid out too: its caret is a line high.
        const PlacedText placed = PlaceText(context.text, FontAssetOf(element, context.document), sizePx, shown,
                                            element.textStyle.horizontalAlign, element.textStyle.verticalAlign,
                                            FieldTextBounds(pixels));
        if (placed.layout == nullptr) break;
        if (!shown.empty()) AppendGlyphs(context.text, placed, color, fieldClip, drawList);
        if (editing) AppendEditMarks(placed, *context.edit, shown.size(), sizePx, color, fieldClip, pixels, context);
        break;
    }
    }
}

} // namespace

std::shared_ptr<const UiElement> NodeElementOf(const UiElement& element) {
    auto copy = std::make_shared<UiElement>(element);
    copy->children.clear();
    copy->itemTemplate.clear();
    return copy;
}

UiResult<UiLayout> LayoutUiNodes(const UiNodeQueries& queries, const Kernel::EntityId root, const UiDocument& document,
                                 const UiBindingTable& bindings, const UiViewport viewport, UiText& text) {
    if (!IsValidViewport(viewport)) {
        return Base::Err(RuntimeError(UiFailureCode::RuntimeState, "UI viewport must be finite and positive"));
    }
    UiLayout result;
    std::size_t drawOrder = 0;
    const UiCanvasFit fit = MakeFit(document, viewport);
    auto evaluate = [&](const UiElement& element, Math::Rect design, Math::Rect clip, ListPosition position,
                        const ElementReads&, const EntityStore::EntityId node) {
        result.elements.push_back(Evaluated(element, design, clip, fit, drawOrder++, position, node));
    };
    const NodeTree tree{queries};
    WalkTree(tree, root, document, bindings, text, fit, evaluate, result.skipped);
    return result;
}

UiResult<UiNodeReads> ResolveUiNodeReads(const UiElement& element, const UiListItem* item, const UiDocument& document,
                                         const UiBindingTable& bindings) {
    auto reads = ResolveElementReads(element, item, document, bindings);
    if (!reads) return Base::Err(std::move(reads).error());
    UiNodeReads result;
    result.color = reads.value().color;
    result.text = std::move(reads.value().text);
    result.textColor = reads.value().textColor;
    if (reads.value().value != nullptr) result.value = *reads.value().value;
    return result;
}

std::size_t UiCodePointCount(const std::string_view utf8) noexcept {
    std::size_t count = 0;
    for (std::size_t offset = 0; offset < utf8.size(); offset = UiNextCodePoint(utf8, offset)) ++count;
    return count;
}

std::size_t UiPreviousCodePoint(const std::string_view utf8, std::size_t offset) noexcept {
    offset = Math::Min(offset, utf8.size());
    if (offset == 0) return 0;
    --offset;
    while (offset > 0 && (static_cast<unsigned char>(utf8[offset]) & 0xC0) == 0x80) --offset;
    return offset;
}

std::size_t UiNextCodePoint(const std::string_view utf8, std::size_t offset) noexcept {
    if (offset >= utf8.size()) return utf8.size();
    ++offset;
    while (offset < utf8.size() && (static_cast<unsigned char>(utf8[offset]) & 0xC0) == 0x80) ++offset;
    return offset;
}

std::string UiSingleLineText(const std::string_view utf8) {
    std::string result;
    for (std::size_t index = 0; index < utf8.size();) {
        const auto lead = static_cast<unsigned char>(utf8[index]);
        const std::size_t length = SequenceLength(lead);
        bool whole = length != 0 && index + length <= utf8.size();
        for (std::size_t next = 1; whole && next < length; ++next) {
            whole = (static_cast<unsigned char>(utf8[index + next]) & 0xC0) == 0x80;
        }
        if (!whole) {
            ++index;
            continue;
        }
        if (length > 1 || (lead >= 0x20 && lead != 0x7F)) result.append(utf8.substr(index, length));
        index += length;
    }
    return result;
}

UiCanvasFit FitDesignCanvas(Math::Vec2 designSize, UiViewport viewport) noexcept {
    const float scale = Math::Min(viewport.width / designSize.x, viewport.height / designSize.y);
    return {scale, {
        (viewport.width - designSize.x * scale) * 0.5F,
        (viewport.height - designSize.y * scale) * 0.5F,
    }};
}

bool ContainsUiPoint(Math::Rect rect, Math::Vec2 point) noexcept {
    return point.x >= rect.x && point.y >= rect.y &&
           point.x < rect.x + rect.width && point.y < rect.y + rect.height;
}

Math::Vec2 AlignUiText(
    Math::Rect bounds, Math::Vec2 extent,
    UiHorizontalAlign horizontal, UiVerticalAlign vertical) noexcept {
    Math::Vec2 position{bounds.x, bounds.y};
    if (horizontal == UiHorizontalAlign::Center) {
        position.x += (bounds.width - extent.x) * 0.5F;
    } else if (horizontal == UiHorizontalAlign::Right) {
        position.x += bounds.width - extent.x;
    }
    if (vertical == UiVerticalAlign::Center) {
        position.y += (bounds.height - extent.y) * 0.5F;
    } else if (vertical == UiVerticalAlign::Bottom) {
        position.y += bounds.height - extent.y;
    }
    return position;
}

const UiEvaluatedElement* HitTestUiLayout(
    std::span<const UiEvaluatedElement> layout,
    Math::Vec2 pointPixels,
    bool interactiveOnly) noexcept {
    const UiEvaluatedElement* selected = nullptr;
    for (const UiEvaluatedElement& element : layout) {
        if (interactiveOnly && !element.interactive) continue;
        if (!ContainsUiPoint(element.boundsPixels, pointPixels) ||
            !ContainsUiPoint(element.clipPixels, pointPixels)) {
            continue;
        }
        if (selected == nullptr || element.drawOrder >= selected->drawOrder) {
            selected = &element;
        }
    }
    return selected;
}

struct UiRuntime::Impl final {
    std::shared_ptr<const UiDocument> document;
    const UiCanvas* canvas{};
    UiInteractionState interaction;
    std::string pressedElement;
    bool pointerWasAvailable{};
    Math::Vec2 lastPointerPixels{};
    std::optional<TextEdit> edit;
    UiTextFilter textFilter;

    [[nodiscard]] UiResult<void> BeginEdit(const UiElement& field, const UiBindingTable& bindings) {
        auto value = FieldValue(*document, bindings, field);
        if (!value) return Base::Err(std::move(value).error());
        TextEdit started;
        started.element = field.id;
        started.text = value.value();
        started.cursor = started.text.size();
        started.startValue = std::move(value).value();
        edit = std::move(started);
        interaction.editingElement = field.id;
        return {};
    }

    void EndEdit() noexcept {
        edit.reset();
        interaction.editingElement.clear();
    }

    void TrackPointer(const UiInput& input) noexcept {
        pointerWasAvailable = input.pointerAvailable;
        if (input.pointerAvailable) lastPointerPixels = input.pointerPixels;
    }

    [[nodiscard]] UiResult<UiLayout> EvaluateInternal(
        const UiBindingTable& bindings,
        UiViewport viewport,
        UiText& text) const {
        // Evaluating before ActivateCanvas is API misuse.
        GYO_ASSERT(document && canvas != nullptr);
        if (!IsValidViewport(viewport)) {
            return Base::Err(RuntimeError(
                UiFailureCode::RuntimeState,
                "UI viewport must be finite and positive"));
        }
        UiLayout result;
        std::size_t drawOrder = 0;
        const UiCanvasFit fit = MakeFit(*document, viewport);
        auto evaluate = [&](const UiElement& element, Math::Rect design, Math::Rect clip, ListPosition position,
                            const ElementReads&, EntityStore::EntityId) {
            result.elements.push_back(Evaluated(element, design, clip, fit, drawOrder++, position, {}));
        };
        WalkCanvas(*document, *canvas, bindings, text, fit, evaluate, result.skipped);
        return result;
    }

    // Where a press at pointPixels puts the caret in field (whose bounds are pixels) showing utf8: the grapheme
    // boundary nearest to it; the end when the font is not in text.
    [[nodiscard]] std::size_t CaretFromPointer(const UiElement& field, const Math::Rect pixels,
                                               const std::string& utf8, const Math::Vec2 pointPixels,
                                               UiViewport viewport, UiText& text) const {
        const float sizePx = field.textStyle.pointSize * MakeFit(*document, viewport).scale;
        const PlacedText placed = PlaceText(text, FontAssetOf(field, *document), sizePx, utf8, field.textStyle.horizontalAlign,
                                            field.textStyle.verticalAlign, FieldTextBounds(pixels));
        if (placed.layout == nullptr) return utf8.size();
        const Text::Caret caret =
            Text::HitTest(*placed.layout, pointPixels.x - placed.origin.x, pointPixels.y - placed.origin.y);
        return static_cast<std::size_t>(caret.byteOffset);
    }

    // laidOut: the elements laid out elsewhere, composed in its order (world_ui's element entities); none: the
    // document's canvas laid out here with bindings.
    [[nodiscard]] UiResult<UiFrame> ComposeInternal(
        const UiBindingTable& bindings,
        UiViewport viewport,
        UiText& text,
        const std::span<const UiLaidOutElement>* laidOut = nullptr) const {
        // Composing before ActivateCanvas is API misuse.
        GYO_ASSERT(document && canvas != nullptr);
        if (!IsValidViewport(viewport)) {
            return Base::Err(RuntimeError(UiFailureCode::RuntimeState, "UI viewport must be finite and positive"));
        }
        const auto backdrop = document->colors.find(canvas->backdropColor);
        if (backdrop == document->colors.end()) {
            return Base::Err(RuntimeError(UiFailureCode::MissingReference, "active canvas backdrop color is missing"));
        }
        UiFrame result;
        const Math::Rect viewportRect{0.0F, 0.0F, viewport.width, viewport.height};
        result.drawList.commands.emplace_back(UiQuadDraw{viewportRect, backdrop->second, viewportRect});
        ComposeContext context{
            *document, interaction, pressedElement, MakeFit(*document, viewport), result, text,
            edit ? &*edit : nullptr};
        if (laidOut != nullptr) {
            for (const UiLaidOutElement& element : *laidOut) {
                const UiNodeReads& reads = *element.reads;
                const ElementReads shown{reads.color, reads.text, reads.textColor,
                                         reads.value ? &*reads.value : nullptr};
                ComposeElement(*element.element, element.boundsPixels, element.clipPixels, shown, context);
            }
            return result;
        }
        auto compose = [&context](const UiElement& element, Math::Rect design, Math::Rect clip, ListPosition,
                                  const ElementReads& reads, EntityStore::EntityId) {
            ComposeElement(element, ToPixels(design, context.fit), ToPixels(clip, context.fit), reads, context);
        };
        WalkCanvas(*document, *canvas, bindings, text, context.fit, compose, result.skipped);
        return result;
    }
};

UiRuntime::UiRuntime() : impl_(std::make_unique<Impl>()) {}
UiRuntime::~UiRuntime() = default;
UiRuntime::UiRuntime(UiRuntime&&) noexcept = default;
UiRuntime& UiRuntime::operator=(UiRuntime&&) noexcept = default;

UiResult<void> UiRuntime::Initialize(std::shared_ptr<const UiDocument> document) {
    GYO_ASSERT(document != nullptr);
    auto validation = UiDocumentCodec::Validate(*document);
    if (!validation) return validation;
    impl_->document = std::move(document);
    impl_->canvas = nullptr;
    impl_->interaction = {};
    impl_->edit.reset();
    impl_->pressedElement.clear();
    impl_->pointerWasAvailable = false;
    impl_->lastPointerPixels = {};
    return {};
}

const std::shared_ptr<const UiDocument>& UiRuntime::Document() const noexcept {
    return impl_->document;
}

UiResult<void> UiRuntime::ActivateCanvas(std::string_view canvasId) {
    // Activating a canvas before Initialize is API misuse.
    GYO_ASSERT(impl_->document != nullptr);
    const auto found = std::find_if(
        impl_->document->canvases.begin(),
        impl_->document->canvases.end(),
        [canvasId](const UiCanvas& candidate) { return candidate.id == canvasId; });
    if (found == impl_->document->canvases.end()) {
        return Base::Err(RuntimeError(UiFailureCode::MissingReference, "unknown canvas '" + std::string(canvasId) + "'"));
    }
    impl_->canvas = &*found;
    impl_->interaction.activeCanvas = found->id;
    impl_->interaction.capturedElement.clear();
    impl_->EndEdit();
    impl_->pressedElement.clear();
    impl_->pointerWasAvailable = false;
    impl_->lastPointerPixels = {};
    if (found->defaultFocus) {
        impl_->interaction.focusedElement = *found->defaultFocus;
    } else if (!found->focusOrder.empty()) {
        impl_->interaction.focusedElement = found->focusOrder.front();
    } else {
        impl_->interaction.focusedElement.clear();
    }
    return {};
}

void UiRuntime::SetTextFilter(UiTextFilter filter) {
    impl_->textFilter = std::move(filter);
}

UiResult<std::vector<UiActionEvent>> UiRuntime::Update(
    const UiInput& input,
    const UiBindingTable& bindings,
    UiViewport viewport,
    UiText& text) {
    // Updating before ActivateCanvas is API misuse.
    GYO_ASSERT(impl_->document && impl_->canvas != nullptr);
    // This frame's layout first: only the elements it lays out (those Compose draws) take part in hits, focus,
    // events and editing.
    auto evaluated = impl_->EvaluateInternal(bindings, viewport, text);
    if (!evaluated) {
        return Base::Err(std::move(evaluated).error());
    }
    const std::vector<UiEvaluatedElement>& layouts = evaluated.value().elements;
    const auto present = [&](std::string_view id) -> const UiElement* {
        const bool laidOut = std::any_of(layouts.begin(), layouts.end(),
                                         [id](const UiEvaluatedElement& layout) { return layout.id == id; });
        return laidOut ? FindElement(impl_->canvas->children, id) : nullptr;
    };
    impl_->pressedElement.clear();
    std::vector<UiActionEvent> events;
    const bool pointerMoved = input.pointerAvailable &&
        impl_->pointerWasAvailable &&
        (input.pointerPixels.x != impl_->lastPointerPixels.x ||
         input.pointerPixels.y != impl_->lastPointerPixels.y);

    // The text field being edited (Design Invariant 4): left out of this
    // frame, or a change of its binding, discards the edit; cancel discards
    // it; the text inputs apply in order; activate submits it as the field's
    // string action.
    // An activate that arrives with a discarded edit does not start another.
    bool editDiscarded = false;
    const UiElement* editing = nullptr;
    if (impl_->edit) {
        editing = present(impl_->edit->element);
        // A field laid out has its value resolved.
        if (editing == nullptr || FieldValue(*impl_->document, bindings, *editing).value() != impl_->edit->startValue) {
            impl_->EndEdit();
            editing = nullptr;
            editDiscarded = true;
        }
    }
    if (editing != nullptr) {
        if (input.cancelPressed) {
            impl_->EndEdit();
            impl_->TrackPointer(input);
            return events;
        }
        for (const UiTextInput& entry : input.text) {
            ApplyTextInput(*impl_->edit, entry, *editing, impl_->textFilter);
        }
        // An activate submits the committed text only (UI-5: the composition is shown, never submitted). That the
        // input method's own Enter is no activate is the input mapping's (world_ui's MapUiInput).
        if (input.activatePressed) {
            impl_->pressedElement = editing->id;
            events.push_back({editing->action, editing->id, std::move(impl_->edit->text)});
            impl_->EndEdit();
            impl_->TrackPointer(input);
            return events;
        }
    }

    if (input.cancelPressed) {
        impl_->interaction.capturedElement.clear();
        if (impl_->canvas->cancelAction) {
            events.push_back({*impl_->canvas->cancelAction, {}, std::monostate{}});
        }
        impl_->TrackPointer(input);
        return events;
    }

    const UiEvaluatedElement* hit = input.pointerAvailable
        ? HitTestUiLayout(layouts, input.pointerPixels, true)
        : nullptr;
    // While a field is being edited only a press moves the focus, so moving
    // the pointer across the canvas does not end the edit.
    if (hit != nullptr && (input.pointerPrimaryPressed || (pointerMoved && !impl_->edit))) {
        impl_->interaction.focusedElement = hit->id;
    }
    if (input.pointerPrimaryPressed && impl_->edit && (hit == nullptr || hit->id != impl_->edit->element)) {
        impl_->EndEdit();
    }

    bool pointerSliderProcessed = false;
    if (input.pointerPrimaryPressed && hit != nullptr) {
        const UiElement* hitElement = FindElement(impl_->canvas->children, hit->id);
        // Hits come from this document's own evaluation.
        GYO_ASSERT(hitElement != nullptr);
        impl_->pressedElement = hitElement->id;
        if (hitElement->type == UiElementType::Button) {
            events.push_back({hitElement->action, hitElement->id, std::monostate{}});
        } else if (hitElement->type == UiElementType::TextField) {
            if (!impl_->edit) {
                auto begun = impl_->BeginEdit(*hitElement, bindings);
                if (!begun) return Base::Err(std::move(begun).error());
            }
            // The press puts the caret where it is (master put it at the end); not while the input method composes.
            if (impl_->edit->composition.empty()) {
                impl_->edit->cursor = impl_->CaretFromPointer(*hitElement, hit->boundsPixels, impl_->edit->text,
                                                              input.pointerPixels, viewport, text);
                impl_->edit->selectAll = false;
            }
        } else {
            impl_->interaction.capturedElement = hitElement->id;
            auto event = SliderPointerEvent(
                *impl_->document,
                bindings,
                *hitElement,
                hit->boundsPixels,
                input.pointerPixels.x);
            if (!event) return Base::Err(std::move(event).error());
            if (event.value()) events.push_back(std::move(*event.value()));
            pointerSliderProcessed = true;
        }
    }

    if (!impl_->interaction.capturedElement.empty() && input.pointerAvailable &&
        !pointerSliderProcessed && (input.pointerPrimaryHeld || input.pointerPrimaryReleased)) {
        const auto captured = std::find_if(
            layouts.begin(),
            layouts.end(),
            [this](const UiEvaluatedElement& layout) {
                return layout.id == impl_->interaction.capturedElement;
            });
        if (captured != layouts.end()) {
            const UiElement* capturedElement = FindElement(
                impl_->canvas->children,
                captured->id);
            // Captures come from this document's own evaluation.
            GYO_ASSERT(capturedElement != nullptr);
            auto event = SliderPointerEvent(
                *impl_->document,
                bindings,
                *capturedElement,
                captured->boundsPixels,
                input.pointerPixels.x);
            if (!event) return Base::Err(std::move(event).error());
            if (event.value()) events.push_back(std::move(*event.value()));
        }
    }
    if (input.pointerPrimaryReleased) impl_->interaction.capturedElement.clear();

    if (input.focusPreviousPressed != input.focusNextPressed && !impl_->canvas->focusOrder.empty()) {
        const auto focused = std::find(
            impl_->canvas->focusOrder.begin(),
            impl_->canvas->focusOrder.end(),
            impl_->interaction.focusedElement);
        const std::vector<std::string>& order = impl_->canvas->focusOrder;
        const std::size_t stride = input.focusPreviousPressed ? order.size() - 1U : 1U;
        // The next (previous) one laid out; the focus stays when none is. From an element the order does not list
        // (focused by the pointer) or none, the next is the first and the previous the last.
        std::size_t index = focused != order.end() ? static_cast<std::size_t>(focused - order.begin())
                            : input.focusPreviousPressed ? 0U
                                                         : order.size() - 1U;
        for (std::size_t step = 0; step < order.size(); ++step) {
            index = (index + stride) % order.size();
            if (present(order[index]) != nullptr) {
                impl_->interaction.focusedElement = order[index];
                break;
            }
        }
    }
    if (impl_->edit && impl_->interaction.focusedElement != impl_->edit->element) {
        impl_->EndEdit();
    }

    const UiElement* focused = present(impl_->interaction.focusedElement);
    if (focused != nullptr && focused->type == UiElementType::HorizontalSlider &&
        input.adjustPreviousPressed != input.adjustNextPressed) {
        auto current = SliderValue(*impl_->document, bindings, *focused);
        if (!current) return Base::Err(std::move(current).error());
        auto event = SliderEvent(
            *impl_->document,
            bindings,
            *focused,
            current.value() + (input.adjustNextPressed ? focused->step : -focused->step));
        if (!event) return Base::Err(std::move(event).error());
        if (event.value()) events.push_back(std::move(*event.value()));
    }
    if (input.activatePressed && focused != nullptr && focused->type == UiElementType::Button) {
        impl_->pressedElement = focused->id;
        events.push_back({focused->action, focused->id, std::monostate{}});
    }
    if (input.activatePressed && focused != nullptr && focused->type == UiElementType::TextField && !impl_->edit &&
        !editDiscarded) {
        auto begun = impl_->BeginEdit(*focused, bindings);
        if (!begun) return Base::Err(std::move(begun).error());
    }
    impl_->TrackPointer(input);
    return events;
}

UiResult<UiFrame> UiRuntime::Compose(
    const UiBindingTable& bindings,
    UiViewport viewport,
    UiText& text) const {
    return impl_->ComposeInternal(bindings, viewport, text);
}

UiResult<UiFrame> UiRuntime::ComposeLaidOut(const std::span<const UiLaidOutElement> elements, UiViewport viewport,
                                            UiText& text) const {
    return impl_->ComposeInternal({}, viewport, text, &elements);
}

UiResult<UiFrame> UiRuntime::ComposePreview(UiViewport viewport, UiText& text) const {
    // Previewing before Initialize is API misuse.
    GYO_ASSERT(impl_->document != nullptr);
    return impl_->ComposeInternal(PreviewBindings(*impl_->document), viewport, text);
}

UiResult<UiLayout> UiRuntime::EvaluateLayout(const UiBindingTable& bindings, UiViewport viewport, UiText& text) const {
    return impl_->EvaluateInternal(bindings, viewport, text);
}

UiResult<UiLayout> UiRuntime::EvaluatePreviewLayout(UiViewport viewport, UiText& text) const {
    // Previewing before Initialize is API misuse.
    GYO_ASSERT(impl_->document != nullptr);
    return impl_->EvaluateInternal(PreviewBindings(*impl_->document), viewport, text);
}

const UiInteractionState& UiRuntime::InteractionState() const noexcept {
    return impl_->interaction;
}

} // namespace GYO::Engine::Ui
