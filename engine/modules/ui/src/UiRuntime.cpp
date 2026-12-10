#include "engine/ui/UiLayout.hpp"
#include "engine/ui/UiNode.hpp"
#include "engine/ui/UiRoot.hpp"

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

// What an element reads (UiNodeReads): resolved once in the walk and handed to the visit, which takes them as they
// are. A text colour not written is kUnwrittenColor (UiColor's default).
// The first read that does not resolve is why the element is left out of the frame.
[[nodiscard]] UiResult<UiNodeReads> ResolveElementReads(
    const UiElement& element,
    const UiListItem* item,
    const UiDocument& document,
    const UiBindingTable& bindings) {
    UiNodeReads reads;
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
        reads.value = *value.value();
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
    UiNodeReads reads;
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

// The tree the layout walks: a root's element entities (UiNode.hpp). Children(node, visit) calls visit(element, its
// entity) for the elements below node in order; Rows(list, count, visit) calls visit(index, the row's entity) for a
// fixed-step list's rows below count. A node is an entity; its elements are its children with a UiNode, a list's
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
            visit(element, design, clip, position, shown.reads, node);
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

// What one element laid out at design, clipped to clip, adds to a layout (in pixels of fit's viewport).
[[nodiscard]] UiEvaluatedElement Evaluated(const UiElement& element, const Math::Rect design, const Math::Rect clip,
                                           const UiCanvasFit fit, const std::size_t drawOrder,
                                           const ListPosition& position, const Kernel::EntityId node) {
    return {
        element.id,
        element.type,
        ToPixels(design, fit),
        ToPixels(clip, fit),
        drawOrder,
        IsInteractive(element.type),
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

// The slider's value moved to candidate, quantized; none when that is its value already.
[[nodiscard]] UiResult<std::optional<double>> SliderEvent(
    const UiDocument& document,
    const UiBindingTable& bindings,
    const UiElement& slider,
    double candidate) {
    auto current = SliderValue(document, bindings, slider);
    if (!current) return Base::Err(std::move(current).error());
    const double quantized = QuantizeSlider(slider, candidate);
    if (std::abs(quantized - current.value()) <= 1.0e-9) {
        return std::optional<double>{};
    }
    return std::optional<double>{quantized};
}

[[nodiscard]] UiResult<std::optional<double>> SliderPointerEvent(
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

void ApplyTextInput(UiEditing& edit, const UiTextInput& input, const UiElement& field, const UiTextFilter& filter) {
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

// What composing a root's elements reads besides each element: its focus, its pressed and held elements.
struct ComposeContext final {
    const UiDocument& document;
    std::optional<Kernel::EntityId> focused;
    std::optional<Kernel::EntityId> pressed;
    std::optional<Kernel::EntityId> captured;
    UiCanvasFit fit;
    UiFrame& frame;
    UiText& text;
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
void AppendEditMarks(const PlacedText& placed, const UiEditing& edit, const std::size_t shownSize, const float sizePx,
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

// Composition of one element entity (node) laid out at pixels, clipped to clipPixels, from what it reads; edit: its
// edit while it is the text field being edited.
void ComposeElement(const UiElement& element, const Math::Rect pixels, const Math::Rect clipPixels,
                    const UiNodeReads& reads, const Kernel::EntityId node, const UiEditing* edit,
                    ComposeContext& context) {
    UiDrawList& drawList = context.frame.drawList;
    const bool pressedNow = context.pressed == node;
    const bool pressed = context.captured == node || pressedNow;
    const bool focused = context.focused == node;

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
        const bool editing = edit != nullptr;
        AppendFill(context.document, drawList, pixels, StateColor(element, editing || pressedNow, focused), clipPixels);
        UiColor color = reads.textColor;
        std::string shown;
        if (editing) {
            shown = edit->text;
            shown.insert(edit->cursor, edit->composition);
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
        if (editing) AppendEditMarks(placed, *edit, shown.size(), sizePx, color, fieldClip, pixels, context);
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
                                 const UiBindingTable& bindings, const UiViewport viewport, UiText& text,
                                 std::vector<UiNodeReads>* reads) {
    if (!IsValidViewport(viewport)) {
        return Base::Err(RuntimeError(UiFailureCode::RuntimeState, "UI viewport must be finite and positive"));
    }
    UiLayout result;
    std::size_t drawOrder = 0;
    const UiCanvasFit fit = MakeFit(document, viewport);
    auto evaluate = [&](const UiElement& element, Math::Rect design, Math::Rect clip, ListPosition position,
                        const UiNodeReads& read, const Kernel::EntityId node) {
        result.elements.push_back(Evaluated(element, design, clip, fit, drawOrder++, position, node));
        if (reads != nullptr) reads->push_back(read);
    };
    const NodeTree tree{queries};
    WalkTree(tree, root, document, bindings, text, fit, evaluate, result.skipped);
    return result;
}

UiResult<UiNodeReads> ResolveUiNodeReads(const UiElement& element, const UiListItem* item, const UiDocument& document,
                                         const UiBindingTable& bindings) {
    return ResolveElementReads(element, item, document, bindings);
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

UiBindingTable PreviewBindings(const UiDocument& document) {
    UiBindingTable bindings;
    for (const UiBindingDeclaration& declaration : document.bindings) {
        if (declaration.preview) bindings.emplace(declaration.id, *declaration.preview);
    }
    return bindings;
}

bool IsInteractive(const UiElementType type) noexcept {
    return type == UiElementType::Button || type == UiElementType::HorizontalSlider || type == UiElementType::TextField;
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

const UiCanvas* FindCanvas(const UiDocument& document, const std::string_view id) noexcept {
    for (const UiCanvas& canvas : document.canvases) {
        if (canvas.id == id) return &canvas;
    }
    return nullptr;
}

namespace {

// An edit of field begun now: a copy of its binding, the caret at its end.
[[nodiscard]] UiResult<UiEditing> BeginEdit(const UiDocument& document, const UiBindingTable& bindings,
                                            const UiElement& field) {
    auto value = FieldValue(document, bindings, field);
    if (!value) return Base::Err(std::move(value).error());
    UiEditing started;
    started.text = value.value();
    started.cursor = started.text.size();
    started.startValue = std::move(value).value();
    return started;
}

// Where a press at pointPixels puts the caret in field (whose bounds are pixels) showing utf8: the grapheme boundary
// nearest to it; the end when the font is not in text.
[[nodiscard]] std::size_t CaretFromPointer(const UiDocument& document, const UiElement& field, const Math::Rect pixels,
                                           const std::string& utf8, const Math::Vec2 pointPixels,
                                           const UiViewport viewport, UiText& text) {
    const float sizePx = field.textStyle.pointSize * MakeFit(document, viewport).scale;
    const PlacedText placed = PlaceText(text, FontAssetOf(field, document), sizePx, utf8,
                                        field.textStyle.horizontalAlign, field.textStyle.verticalAlign,
                                        FieldTextBounds(pixels));
    if (placed.layout == nullptr) return utf8.size();
    const Text::Caret caret =
        Text::HitTest(*placed.layout, pointPixels.x - placed.origin.x, pointPixels.y - placed.origin.y);
    return static_cast<std::size_t>(caret.byteOffset);
}

} // namespace

UiResult<std::vector<UiAction>> InteractUiNodes(const UiNodeQueries& queries, const Kernel::EntityId root,
                                                UiRootState& state, const UiBindingTable& bindings,
                                                const UiInput& input, const UiTextFilter& filter, UiText& text,
                                                std::optional<UiEditing>& edit) {
    // A root is updated once its canvas is spawned (world_ui's SyncUiNodes).
    GYO_ASSERT(state.spawnedDocument != nullptr);
    const UiDocument& document = *state.spawnedDocument;
    const UiCanvas* canvas = FindCanvas(document, state.spawnedCanvas);
    GYO_ASSERT(canvas != nullptr);
    // This frame's layout first: only the elements it lays out (those composition draws) take part in hits, focus,
    // events and editing.
    auto evaluated = LayoutUiNodes(queries, root, document, bindings, state.viewport, text);
    if (!evaluated) return Base::Err(std::move(evaluated).error());
    const std::vector<UiEvaluatedElement>& layouts = evaluated.value().elements;
    const auto elementOf = [&queries](const Kernel::EntityId node) -> const UiElement* {
        const UiNode* found = queries.nodes.Get<UiNode>(node);
        return found != nullptr ? found->element.get() : nullptr;
    };
    // node's element when it is laid out this frame; null otherwise.
    const auto present = [&](const std::optional<Kernel::EntityId> node) -> const UiElement* {
        if (!node) return nullptr;
        const bool laidOut = std::any_of(layouts.begin(), layouts.end(),
                                         [node](const UiEvaluatedElement& layout) { return layout.node == *node; });
        return laidOut ? elementOf(*node) : nullptr;
    };
    const auto act = [root](const UiElement& element, const Kernel::EntityId node, UiActionPayload payload) {
        return UiAction{root, element.action, element.id, std::move(payload), node};
    };
    const auto trackPointer = [&state, &input] {
        state.pointer = input.pointerAvailable ? std::optional<Math::Vec2>(input.pointerPixels) : std::nullopt;
    };
    state.pressed.reset();
    std::vector<UiAction> events;
    const bool pointerMoved = input.pointerAvailable && state.pointer &&
        (input.pointerPixels.x != state.pointer->x || input.pointerPixels.y != state.pointer->y);

    // The text field being edited (Design Invariant 4): left out of this frame, or a change of its binding, discards
    // the edit; cancel discards it; the text inputs apply in order; activate submits it as the field's string action.
    // An activate that arrives with a discarded edit does not start another. The field edited is the focused one.
    std::optional<Kernel::EntityId> editField = edit ? state.focused : std::nullopt;
    bool editDiscarded = false;
    const UiElement* editing = nullptr;
    if (edit) {
        editing = present(editField);
        // A field laid out has its value resolved.
        if (editing == nullptr || FieldValue(document, bindings, *editing).value() != edit->startValue) {
            edit.reset();
            editField.reset();
            editing = nullptr;
            editDiscarded = true;
        }
    }
    if (editing != nullptr) {
        if (input.cancelPressed) {
            edit.reset();
            trackPointer();
            return events;
        }
        for (const UiTextInput& entry : input.text) ApplyTextInput(*edit, entry, *editing, filter);
        // An activate submits the committed text only (UI-5: the composition is shown, never submitted). That the
        // input method's own Enter is no activate is the input mapping's (world_ui's MapUiInput).
        if (input.activatePressed) {
            state.pressed = editField;
            events.push_back(act(*editing, *editField, std::move(edit->text)));
            edit.reset();
            trackPointer();
            return events;
        }
    }

    if (input.cancelPressed) {
        state.captured.reset();
        if (canvas->cancelAction) events.push_back(UiAction{root, *canvas->cancelAction, {}, std::monostate{}, {}});
        trackPointer();
        return events;
    }

    const UiEvaluatedElement* hit = input.pointerAvailable ? HitTestUiLayout(layouts, input.pointerPixels, true) : nullptr;
    // While a field is being edited only a press moves the focus, so moving the pointer across the canvas does not
    // end the edit.
    if (hit != nullptr && (input.pointerPrimaryPressed || (pointerMoved && !edit))) state.focused = hit->node;
    if (input.pointerPrimaryPressed && edit && (hit == nullptr || hit->node != editField)) {
        edit.reset();
        editField.reset();
    }

    bool pointerSliderProcessed = false;
    if (input.pointerPrimaryPressed && hit != nullptr) {
        const UiElement* hitElement = elementOf(hit->node);
        // Hits come from this frame's layout of the root's element entities.
        GYO_ASSERT(hitElement != nullptr);
        state.pressed = hit->node;
        if (hitElement->type == UiElementType::Button) {
            events.push_back(act(*hitElement, hit->node, std::monostate{}));
        } else if (hitElement->type == UiElementType::TextField) {
            if (!edit) {
                auto begun = BeginEdit(document, bindings, *hitElement);
                if (!begun) return Base::Err(std::move(begun).error());
                edit = std::move(begun).value();
                editField = hit->node;
            }
            // The press puts the caret where it is (master put it at the end); not while the input method composes.
            if (edit->composition.empty()) {
                edit->cursor = CaretFromPointer(document, *hitElement, hit->boundsPixels, edit->text,
                                                input.pointerPixels, state.viewport, text);
                edit->selectAll = false;
            }
        } else {
            state.captured = hit->node;
            auto moved = SliderPointerEvent(document, bindings, *hitElement, hit->boundsPixels, input.pointerPixels.x);
            if (!moved) return Base::Err(std::move(moved).error());
            if (moved.value()) events.push_back(act(*hitElement, hit->node, *moved.value()));
            pointerSliderProcessed = true;
        }
    }

    if (state.captured && input.pointerAvailable && !pointerSliderProcessed &&
        (input.pointerPrimaryHeld || input.pointerPrimaryReleased)) {
        const Kernel::EntityId held = *state.captured;
        const auto captured = std::find_if(layouts.begin(), layouts.end(),
                                           [held](const UiEvaluatedElement& layout) { return layout.node == held; });
        if (captured != layouts.end()) {
            const UiElement* capturedElement = elementOf(held);
            // Captures come from this frame's layout of the root's element entities.
            GYO_ASSERT(capturedElement != nullptr);
            auto moved =
                SliderPointerEvent(document, bindings, *capturedElement, captured->boundsPixels, input.pointerPixels.x);
            if (!moved) return Base::Err(std::move(moved).error());
            if (moved.value()) events.push_back(act(*capturedElement, held, *moved.value()));
        }
    }
    if (input.pointerPrimaryReleased) state.captured.reset();

    if (input.focusPreviousPressed != input.focusNextPressed && !canvas->focusOrder.empty()) {
        const std::vector<std::string>& order = canvas->focusOrder;
        const auto focusedAt = std::find_if(order.begin(), order.end(), [&state](const std::string& id) {
            return state.focused && state.Node(id) == state.focused;
        });
        const std::size_t stride = input.focusPreviousPressed ? order.size() - 1U : 1U;
        // The next (previous) one laid out; the focus stays when none is. From an element the order does not list
        // (focused by the pointer) or none, the next is the first and the previous the last.
        std::size_t index = focusedAt != order.end() ? static_cast<std::size_t>(focusedAt - order.begin())
                            : input.focusPreviousPressed ? 0U
                                                         : order.size() - 1U;
        for (std::size_t step = 0; step < order.size(); ++step) {
            index = (index + stride) % order.size();
            const std::optional<Kernel::EntityId> candidate = state.Node(order[index]);
            if (present(candidate) != nullptr) {
                state.focused = candidate;
                break;
            }
        }
    }
    if (edit && state.focused != editField) {
        edit.reset();
        editField.reset();
    }

    const UiElement* focused = present(state.focused);
    if (focused != nullptr && focused->type == UiElementType::HorizontalSlider &&
        input.adjustPreviousPressed != input.adjustNextPressed) {
        auto current = SliderValue(document, bindings, *focused);
        if (!current) return Base::Err(std::move(current).error());
        auto moved = SliderEvent(document, bindings, *focused,
                                 current.value() + (input.adjustNextPressed ? focused->step : -focused->step));
        if (!moved) return Base::Err(std::move(moved).error());
        if (moved.value()) events.push_back(act(*focused, *state.focused, *moved.value()));
    }
    if (input.activatePressed && focused != nullptr && focused->type == UiElementType::Button) {
        state.pressed = state.focused;
        events.push_back(act(*focused, *state.focused, std::monostate{}));
    }
    if (input.activatePressed && focused != nullptr && focused->type == UiElementType::TextField && !edit &&
        !editDiscarded) {
        auto begun = BeginEdit(document, bindings, *focused);
        if (!begun) return Base::Err(std::move(begun).error());
        edit = std::move(begun).value();
    }
    trackPointer();
    return events;
}

UiResult<UiFrame> ComposeUiNodes(const UiRootState& state, const std::span<const UiLaidOutElement> elements,
                                 UiText& text) {
    // A root is composed once its canvas is spawned (world_ui's SyncUiNodes).
    GYO_ASSERT(state.spawnedDocument != nullptr);
    const UiDocument& document = *state.spawnedDocument;
    const UiCanvas* canvas = FindCanvas(document, state.spawnedCanvas);
    GYO_ASSERT(canvas != nullptr);
    if (!IsValidViewport(state.viewport)) {
        return Base::Err(RuntimeError(UiFailureCode::RuntimeState, "UI viewport must be finite and positive"));
    }
    const auto backdrop = document.colors.find(canvas->backdropColor);
    if (backdrop == document.colors.end()) {
        return Base::Err(RuntimeError(UiFailureCode::MissingReference, "active canvas backdrop color is missing"));
    }
    UiFrame result;
    const Math::Rect viewportRect{0.0F, 0.0F, state.viewport.width, state.viewport.height};
    result.drawList.commands.emplace_back(UiQuadDraw{viewportRect, backdrop->second, viewportRect});
    ComposeContext context{document,      state.focused, state.pressed, state.captured,
                           MakeFit(document, state.viewport), result, text};
    for (const UiLaidOutElement& element : elements) {
        ComposeElement(*element.element, element.boundsPixels, element.clipPixels, *element.reads, element.node,
                       element.editing, context);
    }
    return result;
}

} // namespace GYO::Engine::Ui
