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
#include "engine/ui/UiPointerDefaults.hpp"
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

// The slider's value where the pointer is along its box; none when that is its value, or when the box has no width
// (nothing to point along: no change, as a slider laid out empty is no failure of the document).
[[nodiscard]] UiResult<std::optional<double>> SliderPointerEvent(
    const UiDocument& document,
    const UiBindingTable& bindings,
    const UiElement& slider,
    Math::Rect sliderPixels,
    float pointerX) {
    if (sliderPixels.width <= 0.0F) return std::optional<double>{};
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
    const float sizePx = field.textStyle.pointSize * FitDesignCanvas(document.designCanvas, viewport).scale;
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
                                                const UiInput& input, const UiPointerFrame& pointer,
                                                const UiPointerDefaults& pointerDefaults,
                                                const UiTextFilter& filter, const UiAppearance& appearance,
                                                UiText& text, std::optional<UiEditing>& edit) {
    // A root is updated once its canvas is spawned (world_ui's SyncUiNodes).
    GYO_ASSERT(state.spawnedDocument != nullptr);
    const UiDocument& document = *state.spawnedDocument;
    const UiCanvas* canvas = FindCanvas(document, state.spawnedCanvas);
    GYO_ASSERT(canvas != nullptr);
    // The keys show the focus (Bevy's tab navigation sets InputFocusVisible, bevy_input_focus/src/tab_navigation.rs);
    // a pointer's press hides it below.
    if (input.focusPreviousPressed || input.focusNextPressed || input.adjustPreviousPressed ||
        input.adjustNextPressed || input.activatePressed) {
        state.focusVisible = true;
    }
    // A cancel that cancelled a drag this frame is picking's (its cancel key), not the canvas's nor the edit's.
    const bool cancelPressed = input.cancelPressed && !pointer.dragCancelled;
    // This frame's layout first: only the elements it lays out (those composition draws) take part in focus, events
    // and editing; a pointer's event on an element not laid out now (hidden since it was drawn) does nothing.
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
    state.activated.reset();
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
        if (cancelPressed) {
            edit.reset();
            return events;
        }
        for (const UiTextInput& entry : input.text) ApplyTextInput(*edit, entry, *editing, filter);
        // An activate submits the committed text only (UI-5: the composition is shown, never submitted). That the
        // input method's own Enter is no activate is the input mapping's (world_ui's MapUiInput).
        if (input.activatePressed) {
            state.activated = editField;
            events.push_back(act(*editing, *editField, std::move(edit->text)));
            edit.reset();
            return events;
        }
    }

    if (cancelPressed) {
        if (canvas->cancelAction) events.push_back(UiAction{root, *canvas->cancelAction, {}, std::monostate{}, {}});
        return events;
    }

    // The pointer's events in order (UI-14): a press focuses the element and hides the focus (Bevy's click_to_focus,
    // bevy_input_focus/src/pointer_focus.rs), save on a canvas whose focus follows the pointer, where the focus is what
    // is drawn under it (Godot's PopupMenu keeps the item under the pointer lit), and acts on it; a button acts on its click unless it acts on the press;
    // a slider follows its pointer while it is held; a canvas whose focus follows the pointer moves it on a move only
    // (not when the layout moves an element under a still pointer), never while a field is edited.
    const auto endEdit = [&] {
        edit.reset();
        editField.reset();
    };
    const auto activateOn = [&pointerDefaults](const UiElement& button) { return ActivateOn(button, pointerDefaults); };
    const bool hoverMovesFocus = HoverMovesFocus(*canvas, pointerDefaults);
    if (pointer.pressedElsewhere && edit) endEdit();
    for (const UiPointerEvent& event : pointer.events) {
        const UiElement* element = present(event.node);
        if (element == nullptr) continue;
        switch (event.kind) {
        case UiPointerEventKind::Pressed:
            if (edit && editField != event.node) endEdit();
            state.focused = event.node;
            state.focusVisible = hoverMovesFocus;
            if (element->type == UiElementType::Button) {
                if (activateOn(*element) == UiActivateOn::Press) events.push_back(act(*element, event.node, std::monostate{}));
            } else if (element->type == UiElementType::TextField) {
                if (!edit) {
                    auto begun = BeginEdit(document, bindings, *element);
                    if (!begun) return Base::Err(std::move(begun).error());
                    edit = std::move(begun).value();
                    editField = event.node;
                }
                // The press puts the caret where it is (master put it at the end); not while the input method
                // composes.
                if (edit->composition.empty()) {
                    edit->cursor = CaretFromPointer(document, *element, event.boundsPixels, edit->text, event.pixels,
                                                    state.viewport, appearance.textField.inset, text);
                    edit->selectAll = false;
                }
            } else if (element->type == UiElementType::HorizontalSlider) {
                auto moved = SliderPointerEvent(document, bindings, *element, event.boundsPixels, event.pixels.x);
                if (!moved) return Base::Err(std::move(moved).error());
                if (moved.value()) events.push_back(act(*element, event.node, *moved.value()));
            }
            break;
        case UiPointerEventKind::Clicked:
            if (element->type == UiElementType::Button && activateOn(*element) == UiActivateOn::Release) {
                events.push_back(act(*element, event.node, std::monostate{}));
            }
            break;
        case UiPointerEventKind::Moved:
            if (element->type == UiElementType::HorizontalSlider && event.held) {
                auto moved = SliderPointerEvent(document, bindings, *element, event.boundsPixels, event.pixels.x);
                if (!moved) return Base::Err(std::move(moved).error());
                if (moved.value()) events.push_back(act(*element, event.node, *moved.value()));
            } else if (hoverMovesFocus && !edit) {
                state.focused = event.node;
                state.focusVisible = true;
            }
            break;
        }
    }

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
        state.activated = state.focused;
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
