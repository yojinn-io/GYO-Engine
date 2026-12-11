#include "engine/ui/UiLayout.hpp"
#include "engine/ui/UiNode.hpp"
#include "engine/ui/UiRoot.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "engine/base/Assert.hpp"
#include "engine/math/scalar/Scalar.hpp"
#include "engine/text/Caret.hpp"
#include "engine/ui/UiDocumentCodec.hpp"
#include "UiDetail.hpp"
#include "UiTextEllipsis.hpp"

namespace GYO::Engine::Ui {
using namespace Detail;

namespace {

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
                                           const UiViewport viewport, const float insetShare, UiText& text) {
    const float sizePx = field.textStyle.pointSize * MakeFit(document, viewport).scale;
    const PlacedText placed = PlaceText(text, FontAssetOf(field, document), sizePx, utf8,
                                        field.textStyle.horizontalAlign, field.textStyle.verticalAlign,
                                        FieldTextBounds(pixels, insetShare));
    if (placed.layout == nullptr) return utf8.size();
    const Text::Caret caret =
        Text::HitTest(*placed.layout, pointPixels.x - placed.origin.x, pointPixels.y - placed.origin.y);
    return static_cast<std::size_t>(caret.byteOffset);
}

} // namespace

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

UiResult<std::vector<UiAction>> InteractUiNodes(const UiNodeQueries& queries, const Kernel::EntityId root,
                                                UiRootState& state, const UiBindingTable& bindings,
                                                const UiInput& input, const UiTextFilter& filter,
                                                const UiAppearance& appearance, UiText& text,
                                                std::optional<UiEditing>& edit) {
    // A root is updated once its canvas is spawned (world_ui's SyncUiNodes).
    GYO_ASSERT(state.spawnedDocument != nullptr);
    const UiDocument& document = *state.spawnedDocument;
    const UiCanvas* canvas = FindCanvas(document, state.spawnedCanvas);
    GYO_ASSERT(canvas != nullptr);
    const bool pointerMoved = input.pointerAvailable && state.pointer &&
        (input.pointerPixels.x != state.pointer->x || input.pointerPixels.y != state.pointer->y);
    // The pointer as this frame leaves it, on every way out, a failure's too (the next frame tells a move from it).
    struct PointerTrack final {
        UiRootState& state;
        const UiInput& input;
        ~PointerTrack() {
            state.pointer = input.pointerAvailable ? std::optional<Math::Vec2>(input.pointerPixels) : std::nullopt;
        }
    } const track{state, input};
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
    state.pressed.reset();
    std::vector<UiAction> events;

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
            return events;
        }
        for (const UiTextInput& entry : input.text) ApplyTextInput(*edit, entry, *editing, filter);
        // An activate submits the committed text only (UI-5: the composition is shown, never submitted). That the
        // input method's own Enter is no activate is the input mapping's (world_ui's MapUiInput).
        if (input.activatePressed) {
            state.pressed = editField;
            events.push_back(act(*editing, *editField, std::move(edit->text)));
            edit.reset();
            return events;
        }
    }

    if (input.cancelPressed) {
        state.captured.reset();
        if (canvas->cancelAction) events.push_back(UiAction{root, *canvas->cancelAction, {}, std::monostate{}, {}});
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
                                                input.pointerPixels, state.viewport,
                                                appearance.textField.inset, text);
                edit->selectAll = false;
            }
        } else if (hitElement->type == UiElementType::HorizontalSlider) {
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
    return events;
}

} // namespace GYO::Engine::Ui
