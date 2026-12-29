#include "engine/ui/UiLayout.hpp"
#include "engine/ui/UiNode.hpp"
#include "engine/ui/UiRoot.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <cstddef>
#include <initializer_list>
#include <iomanip>
#include <locale>
#include <memory>
#include <optional>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

#include "engine/base/Assert.hpp"
#include "engine/math/scalar/Scalar.hpp"
#include "engine/ui/UiDocumentCodec.hpp"
#include "UiDetail.hpp"
#include "UiTextEllipsis.hpp"

namespace GYO::Engine::Ui {
using namespace Detail;

namespace {

[[nodiscard]] bool MatchesScalar(
    const UiScalarValue& value,
    UiScalarType type) noexcept {
    switch (type) {
    case UiScalarType::String:
    case UiScalarType::Enum: return std::holds_alternative<std::string>(value);
    case UiScalarType::Integer: return std::holds_alternative<std::int64_t>(value);
    case UiScalarType::Number: return std::holds_alternative<double>(value);
    case UiScalarType::Boolean: return std::holds_alternative<bool>(value);
    case UiScalarType::Color: return std::holds_alternative<UiColor>(value);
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
    case UiBindingType::Color: return std::holds_alternative<UiColor>(value);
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

// The case a selection is in: an enum's value, or "true" or "false" (a boolean binding, or from version 8 a boolean
// list item field of the row).
[[nodiscard]] UiResult<std::string> SelectionKey(
    const UiDocument& document,
    const UiBindingTable& bindings,
    const UiValueReference& selection,
    const UiListItem* item) {
    auto resolved = ResolveScalar(document, bindings, selection, item);
    if (!resolved) return Base::Err(std::move(resolved).error());
    const UiScalarValue& value = resolved.value();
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
        auto key = SelectionKey(document, bindings, source.selection, item);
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

// A colour from its source: a named colour, the colour of the selected case, or (version 8) the colour a binding or the
// row's list item field holds, as it is.
[[nodiscard]] UiResult<UiColor> EvaluateColor(
    const UiColorSource& source,
    const UiDocument& document,
    const UiBindingTable& bindings,
    const UiListItem* item) {
    std::string colorId;
    switch (source.kind) {
    case UiColorSourceKind::Value: {
        auto value = ResolveScalar(document, bindings, source.value, item);
        if (!value) return Base::Err(std::move(value).error());
        // Validate types the source color; ResolveBinding and the item's shape check the value.
        return std::get<UiColor>(value.value());
    }
    case UiColorSourceKind::Color:
        colorId = source.color;
        break;
    case UiColorSourceKind::Select: {
        auto key = SelectionKey(document, bindings, source.selection, item);
        if (!key) return Base::Err(std::move(key).error());
        const auto selected = source.cases.find(key.value());
        if (selected == source.cases.end()) {
            return Base::Err(RuntimeError(
                UiFailureCode::BindingTypeMismatch,
                "color selection has no case for '" + key.value() + "'"));
        }
        colorId = selected->second;
        break;
    }
    }
    const auto color = document.colors.find(colorId);
    if (color == document.colors.end()) {
        return Base::Err(RuntimeError(UiFailureCode::MissingReference, "unknown color '" + colorId + "'"));
    }
    return color->second;
}

// Where an element is held in its parent this frame: its rect's anchors and position, each as written or read.
struct ResolvedPlace final {
    Math::Vec2 anchorMin;
    Math::Vec2 anchorMax;
    Math::Vec2 position;
};

// The element's rect in its parent's: its pivot at its anchors' pivot point moved by position, and size around it (so
// a size that grows grows away from the pivot: right and down at 0, left and up at 1, Godot's grow direction).
[[nodiscard]] Math::Rect ResolveDesignRect(
    const ResolvedPlace& place,
    Math::Vec2 pivot,
    Math::Rect parent,
    Math::Vec2 size) noexcept {
    const float anchorWidth = place.anchorMax.x - place.anchorMin.x;
    const float anchorHeight = place.anchorMax.y - place.anchorMin.y;
    const float anchorPivotX = parent.x + (place.anchorMin.x + anchorWidth * pivot.x) * parent.width;
    const float anchorPivotY = parent.y + (place.anchorMin.y + anchorHeight * pivot.y) * parent.height;
    return {
        anchorPivotX + place.position.x - pivot.x * size.x,
        anchorPivotY + place.position.y - pivot.y * size.y,
        size.x,
        size.y,
    };
}

[[nodiscard]] constexpr float Axis(const Math::Vec2 value, const std::size_t axis) noexcept {
    return axis == 0 ? value.x : value.y;
}

[[nodiscard]] constexpr float& AxisOf(Math::Vec2& value, const std::size_t axis) noexcept {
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
// are. A colour not written is left not written (composition draws the appearance's text colour and tint, falls a
// background state back to another, and does not draw a fill). The first read that does not resolve is why the element
// is left out of the frame.
[[nodiscard]] UiResult<UiNodeReads> ResolveElementReads(
    const UiElement& element,
    const UiListItem* item,
    const UiDocument& document,
    const UiBindingTable& bindings) {
    UiNodeReads reads;
    // None when the colour is not written.
    const auto resolveColor = [&](const std::optional<UiColorSource>& source) -> UiResult<std::optional<UiColor>> {
        if (!source) return std::optional<UiColor>{};
        auto color = EvaluateColor(*source, document, bindings, item);
        if (!color) return Base::Err(std::move(color).error());
        return std::optional<UiColor>(color.value());
    };
    // Each colour of colors (source, where it is resolved to) in turn; the first that does not resolve is the failure.
    const auto resolveColors =
        [&](const std::initializer_list<std::pair<const std::optional<UiColorSource>*, std::optional<UiColor>*>> colors)
        -> UiResult<void> {
        for (const auto& [source, resolvedTo] : colors) {
            auto color = resolveColor(*source);
            if (!color) return Base::Err(std::move(color).error());
            *resolvedTo = color.value();
        }
        return {};
    };
    const auto resolveStates = [&](const UiButtonColors& colors, UiStateColors& resolvedTo) -> UiResult<void> {
        return resolveColors({{&colors.normal, &resolvedTo.normal},
                              {&colors.focused, &resolvedTo.focused},
                              {&colors.pressed, &resolvedTo.pressed},
                              {&colors.hovered, &resolvedTo.hovered}});
    };
    const auto resolveBackground = [&]() -> UiResult<void> {
        auto background = resolveStates(element.background, reads.background);
        if (!background || !element.border) return background;
        return resolveStates(element.border->colors, reads.border);
    };
    const auto resolveTextColor = [&]() -> UiResult<void> {
        auto color = resolveColor(element.textStyle.color);
        if (!color) return Base::Err(std::move(color).error());
        reads.textColor = color.value();
        return {};
    };
    const auto resolveText = [&]() -> UiResult<void> {
        auto text = EvaluateText(element.text, document, bindings, item);
        if (!text) return Base::Err(std::move(text).error());
        reads.text = std::move(text).value();
        return resolveTextColor();
    };
    const auto resolveTexture = [&]() -> UiResult<void> {
        if (!element.textureSource) {
            reads.textureAsset = element.textureAsset;
            return {};
        }
        auto texture = ResolveScalar(document, bindings, *element.textureSource, item);
        if (!texture) return Base::Err(std::move(texture).error());
        // Validate types the source string; ResolveBinding and the item's shape check the value.
        reads.textureAsset = std::get<std::string>(std::move(texture).value());
        return {};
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
        resolved = resolveColors({{&element.color, &reads.color}});
        if (resolved && element.border) resolved = resolveColors({{&element.border->color, &reads.border.normal}});
        break;
    case UiElementType::Image:
        resolved = resolveColors({{&element.color, &reads.color}});
        if (resolved) resolved = resolveTexture();
        break;
    case UiElementType::Text:
        resolved = resolveText();
        break;
    case UiElementType::Button:
        resolved = resolveText();
        if (resolved) resolved = resolveBackground();
        break;
    case UiElementType::HorizontalSlider:
        resolved = resolveText();
        if (resolved) resolved = resolveValue();
        if (resolved) resolved = resolveBackground();
        if (resolved) {
            resolved = resolveColors({{&element.trackColor, &reads.trackColor},
                                      {&element.fillColor, &reads.fillColor},
                                      {&element.thumbColor, &reads.thumbColor}});
        }
        break;
    case UiElementType::FixedStepList:
        resolved = resolveValue();
        break;
    case UiElementType::TextField:
        resolved = resolveTextColor();
        if (resolved) resolved = resolveValue();
        if (resolved) resolved = resolveBackground();
        if (resolved) resolved = resolveColors({{&element.placeholderColor, &reads.placeholderColor}});
        break;
    }
    if (!resolved) return Base::Err(std::move(resolved).error());
    return reads;
}

// The list item an element is evaluated in: the item for text and the index
// for the evaluated layout. Both are empty outside fixed-step list templates.
struct ListPosition final {
    const UiListItem* item{};
    std::optional<std::size_t> index;
};

// What an element shown this frame resolved to before it is sized and placed.
struct ResolvedElement final {
    ResolvedPlace place;
    UiNodeReads reads;
};

[[nodiscard]] UiFailure NotFinite(const UiElement& element, const std::string_view member) {
    return RuntimeError(UiFailureCode::RuntimeState,
                        "element '" + element.id + "' read a " + std::string(member) + " that is not finite");
}

// The number a rect's member reads, a number or an integer (Validate); member names it in the failure of one that is
// not finite.
[[nodiscard]] UiResult<double> ReadRectNumber(
    const UiValueReference& source,
    const UiElement& element,
    const std::string_view member,
    const UiListItem* item,
    const UiDocument& document,
    const UiBindingTable& bindings) {
    auto value = ResolveScalar(document, bindings, source, item);
    if (!value) return Base::Err(std::move(value).error());
    const double read = std::holds_alternative<double>(value.value())
        ? std::get<double>(value.value())
        : static_cast<double>(std::get<std::int64_t>(value.value()));
    if (!std::isfinite(read)) return Base::Err(NotFinite(element, member));
    return read;
}

// Puts what the element's anchors read over the numbers written in place.
[[nodiscard]] UiResult<void> ResolveAnchors(
    ResolvedPlace& place,
    const UiElement& element,
    const UiListItem* item,
    const UiDocument& document,
    const UiBindingTable& bindings) {
    const UiRectTransform& rect = element.rect;
    for (std::size_t axis = 0; axis < 2; ++axis) {
        float& anchorMin = AxisOf(place.anchorMin, axis);
        float& anchorMax = AxisOf(place.anchorMax, axis);
        for (const auto& [source, anchor, member] :
             {std::tuple{&rect.anchorMinSources[axis], &anchorMin, "anchor_min"},
              std::tuple{&rect.anchorMaxSources[axis], &anchorMax, "anchor_max"}}) {
            if (!*source) continue;
            auto read = ReadRectNumber(**source, element, member, item, document, bindings);
            if (!read) return Base::Err(std::move(read).error());
            *anchor = static_cast<float>(Math::Clamp(read.value(), 0.0, 1.0));
        }
        // Validate orders the anchors written; a value read may come out the other side of the other one.
        anchorMax = Math::Max(anchorMin, anchorMax);
    }
    return {};
}

// The same for the element's position.
[[nodiscard]] UiResult<void> ResolvePosition(
    ResolvedPlace& place,
    const UiElement& element,
    const UiListItem* item,
    const UiDocument& document,
    const UiBindingTable& bindings) {
    const UiRectTransform& rect = element.rect;
    for (std::size_t axis = 0; axis < 2; ++axis) {
        if (!rect.positionSources[axis]) continue;
        auto read = ReadRectNumber(*rect.positionSources[axis], element, "position", item, document, bindings);
        if (!read) return Base::Err(std::move(read).error());
        if (std::fabs(read.value()) > static_cast<double>(std::numeric_limits<float>::max())) {
            return Base::Err(NotFinite(element, "position"));
        }
        AxisOf(place.position, axis) = static_cast<float>(read.value());
    }
    return {};
}

// Whether the element is shown (version 4's visible; true when not written), its place and its reads. None: hidden,
// which is no failure. A failure: why the element is left out.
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
    ResolvedPlace place{element.rect.anchorMin, element.rect.anchorMax, element.rect.position};
    if (auto read = ResolveAnchors(place, element, item, document, bindings); !read) {
        return Base::Err(std::move(read).error());
    }
    if (auto read = ResolvePosition(place, element, item, document, bindings); !read) {
        return Base::Err(std::move(read).error());
    }
    auto reads = ResolveElementReads(element, item, document, bindings);
    if (!reads) return Base::Err(std::move(reads).error());
    return std::optional<ResolvedElement>{ResolvedElement{place, std::move(reads).value()}};
}

// The tree the layout walks: a root's element entities (UiNode.hpp). Children(node, visit) calls visit(element, its
// entity) for the elements below node in order; Rows(list, count, visit) calls visit(index, the row's entity) for a
// fixed-step list's rows below count. A node is an entity; its elements are its children with a UiNode, a list's
// rows the children of its UiListItems, its first child (in attach order, which is row order: rows change only at the
// tail).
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
        const std::span<const Node> below = ChildrenOf(list);
        if (below.empty() || !queries.listItems.Contains(below.front())) return;
        for (const Node row : ChildrenOf(below.front())) {
            const UiListRow* at = queries.rows.Get<UiListRow>(row);
            if (at != nullptr && at->index < count) visit(at->index, row);
        }
    }
};

// The sizes of elements (version 4's fit_content and size limits; Bevy's Val::Auto with min and max sizes,
// bevy_ui/src/ui_node.rs). Without them an element's size is its anchors' span of its parent plus size_delta, as
// before. With fit_content an axis is the element's content: a text's laid out (at the size it is drawn at, then
// back in design units), a panel's or a container's the least that holds each of its children shown (Godot's
// PanelContainer, scene/gui/panel_container.cpp): a child anchored at the start needs its position and the part of
// its size after its pivot, a child stretched across it needs its own content less its size_delta; children anchored
// elsewhere, or at an anchor that is read, are placed in whatever size the parent ends with (counted, a share that
// comes to 0 or 1 would make the parent jump). Other kinds have no content. Width comes first: a text's height is
// measured broken at the width its element ended with (taffy measures text the same way).
struct ElementSizer final {
    using Node = NodeTree::Node;
    const NodeTree& tree;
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
        const float span = Axis(resolved.place.anchorMax, axis) - Axis(resolved.place.anchorMin, axis);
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
            if (IsAnchorRead(child.rect, axis)) return;
            auto resolved = ResolveElement(child, position.item, document, bindings);
            if (!resolved || !resolved.value()) return;
            const ResolvedElement& shown = *resolved.value();
            const float anchorMin = Axis(shown.place.anchorMin, axis);
            const float anchorMax = Axis(shown.place.anchorMax, axis);
            // On y the child's own width, in this element's width. A child of negative size is left out of the walk,
            // so it holds nothing.
            const float childWidth = axis == 1 ? Size(child, childNode, shown, position, 0, width, 0.0F) : 0.0F;
            if (childWidth < 0.0F) return;
            if (anchorMin == 0.0F && anchorMax == 0.0F) {
                const float size = Size(child, childNode, shown, position, axis, 0.0F, childWidth);
                if (size < 0.0F) return;
                content = Math::Max(content,
                                    Axis(shown.place.position, axis) + (1.0F - Axis(child.rect.pivot, axis)) * size);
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
// resolved (shown, its place and reads), sized and placed in its parent,
// visited, then its list items (fixed-step lists only) and its children follow
// in document order. An element hidden (visible false) is left out with its
// list items and children, which is no failure. An element of negative size, or
// whose place or reads do not resolve, is left out with its list items and
// children, told in skipped; its siblings go on. Both walks leave out the same
// elements, so what is drawn is what takes part in hits, focus and events.
template <class Visit>
struct ElementWalk final {
    using Node = NodeTree::Node;
    const NodeTree& tree;
    const UiDocument& document;
    const UiBindingTable& bindings;
    const ElementSizer& sizer;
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
            const Math::Rect design = ResolveDesignRect(shown.place, element.rect.pivot, parent, {width, height});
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
template <class Visit>
void WalkTree(const NodeTree& tree, const NodeTree::Node top, const UiDocument& document,
              const UiBindingTable& bindings, UiText& text, const UiCanvasFit fit, Visit& visit,
              std::vector<UiSkippedElement>& skipped) {
    const Math::Rect root{0.0F, 0.0F, fit.size.x, fit.size.y};
    const ElementSizer sizer{tree, document, bindings, text, fit.scale};
    ElementWalk<Visit>{tree, document, bindings, sizer, visit, skipped}(top, root, root, {});
}

// A border's widths on one axis in extent whole pixels. A width is at least one pixel and the same for the same number
// written, whatever part of a pixel the element is at. Those that do not fit share extent in their proportion.
void FitBorder(float& first, float& second, const float extent, const float scale) noexcept {
    // Double: the product and the sum of finite floats are finite.
    const auto whole = [scale](const double width) {
        return width > 0.0 ? Math::Max(1.0, std::round(width * scale)) : 0.0;
    };
    const double start = whole(first);
    const double sum = start + whole(second);
    const bool fits = sum <= extent;
    first = static_cast<float>(fits ? start : std::round(extent * (start / sum)));
    second = fits ? static_cast<float>(sum - start) : extent - first;
}

// The corners' radii held in width by height: all four in one proportion so that two on an edge fit on it (CSS's
// rule), then none reaches under the border of the side across from it (Godot's adapt_values has the same limit).
[[nodiscard]] std::array<float, 4> FitRadius(const std::array<float, 4>& radius, const std::array<float, 4>& border,
                                             const float width, const float height, const float scale) noexcept {
    const auto [topLeft, topRight, bottomRight, bottomLeft] = radius;
    // Double: the sum of two finite floats is finite.
    double fit = static_cast<double>(scale);
    for (const auto& [first, second, extent] :
         {std::tuple{topLeft, topRight, width}, std::tuple{topRight, bottomRight, height},
          std::tuple{bottomRight, bottomLeft, width}, std::tuple{bottomLeft, topLeft, height}}) {
        const double sum = static_cast<double>(first) + static_cast<double>(second);
        if (sum > 0.0) fit = Math::Min(fit, static_cast<double>(extent) / sum);
    }
    const auto [left, top, right, bottom] = border;
    const auto held = [fit](const float written, const float across, const float down) {
        return Math::Min(static_cast<float>(static_cast<double>(written) * fit), Math::Min(across, down));
    };
    return {held(topLeft, width - right, height - bottom), held(topRight, width - left, height - bottom),
            held(bottomRight, width - left, height - top), held(bottomLeft, width - right, height - top)};
}

// What one element laid out at design, clipped to clip, adds to a layout (in pixels of fit's viewport).
[[nodiscard]] UiEvaluatedElement Evaluated(const UiElement& element, const Math::Rect design, const Math::Rect clip,
                                           const UiCanvasFit fit, const std::size_t drawOrder,
                                           const ListPosition& position, const Kernel::EntityId node) {
    const Math::Rect pixels = ToPixels(design, fit);
    return {
        element.id,
        element.type,
        pixels,
        ToPixels(clip, fit),
        drawOrder,
        IsInteractive(element.type),
        position.index,
        node,
        RadiusIn(element, SnapToPixels(pixels), fit.scale),
    };
}

} // namespace

namespace Detail {

[[nodiscard]] Text::HorizontalAlign ToTextAlign(const UiHorizontalAlign align) noexcept {
    switch (align) {
    case UiHorizontalAlign::Left: return Text::HorizontalAlign::Left;
    case UiHorizontalAlign::Center: return Text::HorizontalAlign::Center;
    case UiHorizontalAlign::Right: return Text::HorizontalAlign::Right;
    }
    return Text::HorizontalAlign::Left;
}

// Null layout: the font is not in text (the text is not drawn this frame). With wrapWidth the lines break to fit it
// and are aligned within it (the text Module aligns them), so the block is wrapWidth wide.
[[nodiscard]] PlacedText PlaceText(UiText& text, const std::string& fontAsset, const float sizePx,
                                   const std::string_view utf8, const UiHorizontalAlign horizontal,
                                   const UiVerticalAlign vertical, const Math::Rect bounds,
                                   const std::optional<float> wrapWidth) {
    const Text::TextLayout* layout = text.Layout(fontAsset, sizePx, utf8, ToTextAlign(horizontal), wrapWidth);
    if (layout == nullptr) return {};
    const Math::Vec2 aligned =
        AlignUiText(bounds, {wrapWidth.value_or(layout->width), layout->height}, horizontal, vertical);
    return {layout, {std::round(aligned.x), std::round(aligned.y)}};
}

[[nodiscard]] Math::Rect FieldTextBounds(const Math::Rect pixels, const float insetShare) noexcept {
    const float inset = pixels.width * insetShare;
    return {pixels.x + inset, pixels.y, Math::Max(0.0F, pixels.width - inset * 2.0F), pixels.height};
}

[[nodiscard]] UiFailure RuntimeError(
    UiFailureCode code,
    std::string message,
    std::string path) {
    return {code, std::move(message), {}, std::move(path)};
}

[[nodiscard]] bool IsValidViewport(UiViewport viewport) noexcept {
    return std::isfinite(viewport.width) && std::isfinite(viewport.height) &&
           viewport.width > 0.0F && viewport.height > 0.0F;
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
            } else if constexpr (std::is_same_v<T, UiColor>) {
                // A text reading a colour shows it as colors writes one.
                return EncodeSrgbHexColor(typed);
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

[[nodiscard]] Math::Rect SnapToPixels(const Math::Rect pixels) noexcept {
    const auto first = [](const float edge) { return std::ceil(edge - 0.5F); };
    const float left = first(pixels.x);
    const float top = first(pixels.y);
    return {left, top, first(pixels.x + pixels.width) - left, first(pixels.y + pixels.height) - top};
}

[[nodiscard]] std::array<float, 4> BorderIn(const UiElement& element, const Math::Rect rect, const float scale) noexcept {
    if (!element.border) return {};
    std::array<float, 4> border = element.border->width;
    FitBorder(border[0], border[2], rect.width, scale);
    FitBorder(border[1], border[3], rect.height, scale);
    return border;
}

[[nodiscard]] std::array<float, 4> RadiusIn(const UiElement& element, const Math::Rect rect, const float scale) noexcept {
    if (!element.radius) return {};
    return FitRadius(*element.radius, BorderIn(element, rect, scale), rect.width, rect.height, scale);
}

} // namespace Detail

std::shared_ptr<const UiElement> NodeElementOf(const UiElement& element) {
    auto copy = std::make_shared<UiElement>(element);
    copy->children.clear();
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
    const UiCanvasFit fit = FitDesignCanvas(document.designCanvas, viewport);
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

UiCanvasFit FitDesignCanvas(const UiDesignCanvas& canvas, UiViewport viewport) noexcept {
    const Math::Vec2 design = canvas.size;
    const float across = viewport.width / design.x;
    const float down = viewport.height / design.y;
    const float scale = Math::Min(across, down);
    if (canvas.scaleMode == UiScaleMode::Expand) {
        // The axis that sets the scale keeps the design size as it is: divided back from the pixels it could come out
        // a rounding error off, and a viewport of the design's shape would be laid out differently from fit.
        return {scale, {}, {across > scale ? viewport.width / scale : design.x,
                            down > scale ? viewport.height / scale : design.y}};
    }
    return {scale, {
        (viewport.width - design.x * scale) * 0.5F,
        (viewport.height - design.y * scale) * 0.5F,
    }, design};
}

bool ContainsUiPoint(Math::Rect rect, Math::Vec2 point) noexcept {
    return point.x >= rect.x && point.y >= rect.y &&
           point.x < rect.x + rect.width && point.y < rect.y + rect.height;
}

bool ContainsUiPoint(const Math::Rect rect, const std::array<float, 4>& radius, const Math::Vec2 point) noexcept {
    if (!ContainsUiPoint(rect, point)) return false;
    const float left = point.x - rect.x;
    const float top = point.y - rect.y;
    const float right = rect.x + rect.width - point.x;
    const float bottom = rect.y + rect.height - point.y;
    // Each corner on its own: the corner nearest the point need not be the one that cuts it off, as a radius may be
    // longer than half a side (Bevy's contains_point takes the nearest, its radii being at most half).
    const auto cutOff = [](const float r, const float across, const float down) {
        if (across >= r || down >= r) return false;
        const float x = r - across;
        const float y = r - down;
        return x * x + y * y > r * r;
    };
    return !cutOff(radius[0], left, top) && !cutOff(radius[1], right, top) && !cutOff(radius[2], right, bottom) &&
           !cutOff(radius[3], left, bottom);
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

Math::Vec2 ToViewportPixels(const UiRootState& state, const Math::Vec2 logicalPixels) noexcept {
    return {logicalPixels.x * state.scaleFactor - state.viewportPosition.x,
            logicalPixels.y * state.scaleFactor - state.viewportPosition.y};
}

std::optional<UiCanvasFit> CanvasFitOf(const UiRootState& state) noexcept {
    if (state.spawnedDocument == nullptr || !IsValidViewport(state.viewport)) return std::nullopt;
    return FitDesignCanvas(state.spawnedDocument->designCanvas, state.viewport);
}

std::optional<Math::Vec2> ToCanvasPoint(const UiRootState& state, const Math::Vec2 logicalPixels) noexcept {
    const std::optional<UiCanvasFit> fit = CanvasFitOf(state);
    if (!fit) return std::nullopt;
    const Math::Vec2 pixels = ToViewportPixels(state, logicalPixels);
    return Math::Vec2{(pixels.x - fit->offset.x) / fit->scale, (pixels.y - fit->offset.y) / fit->scale};
}

const UiCanvas* FindCanvas(const UiDocument& document, const std::string_view id) noexcept {
    for (const UiCanvas& canvas : document.canvases) {
        if (canvas.id == id) return &canvas;
    }
    return nullptr;
}

} // namespace GYO::Engine::Ui
