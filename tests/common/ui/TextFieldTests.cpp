#include <doctest/doctest.h>

#include "UiTestSupport.hpp"
#include "engine/ui/UiDocumentCodec.hpp"
#include "engine/ui/UiRuntime.hpp"

#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

// gyo.ui version 2's text_field (docs/architecture/target/v2/ui.zh-Hant.md, sections 4.1 and 4.5; UI-4, UI-5): ported
// from master's tests/common/ui/UiTextFieldTests.cpp. The field's text is now glyphs drawn with the test font
// ("test.font"); the caret and composition marks are checked in TextPlacementTests.cpp. Tags "[ui-...]" are the
// mutants' expectations.
namespace GYO::Test::Ui {
using namespace GYO::Engine::Ui;
namespace Math = GYO::Engine::Math;
namespace {

// A 100x100 design canvas drawn 1:1: the field is 80x20 at the top left, the
// button 80x20 below it.
constexpr std::string_view kTextFieldDocument = R"json({
  "schema": "gyo.ui",
  "version": 2,
  "design_canvas": { "size": [100, 100], "scale_mode": "fit" },
  "fonts": { "ui": "test.font" },
  "default_font": "ui",
  "colors": {
    "background": "#000000FF",
    "white": "#FFFFFFFF",
    "gray": "#808080FF",
    "normal": "#202020FF",
    "focused": "#804000FF",
    "editing": "#C06000FF"
  },
  "actions": [
    { "id": "submit_address", "payload": "string" },
    { "id": "go", "payload": "none" },
    { "id": "back", "payload": "none" }
  ],
  "bindings": [
    { "id": "address", "type": "string", "preview": "" }
  ],
  "canvases": [
    {
      "id": "main",
      "backdrop_color": "background",
      "cancel_action": "back",
      "focus_order": ["address_field", "go_button"],
      "children": [
        {
          "type": "text_field",
          "id": "address_field",
          "rect": { "anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [0, 0], "size_delta": [80, 20] },
          "point_size": 10,
          "text_color": { "color": "white" },
          "action": "submit_address",
          "background": { "normal": "normal", "focused": "focused", "pressed": "editing" },
          "binding": "address",
          "max_length": 8,
          "placeholder": "host:port",
          "placeholder_color": "gray"
        },
        {
          "type": "button",
          "id": "go_button",
          "rect": { "anchor_min": [0, 0], "anchor_max": [0, 0], "pivot": [0, 0], "position": [0, 50], "size_delta": [80, 20] },
          "text": { "literal": "Go" },
          "text_color": { "color": "white" },
          "action": "go",
          "background": { "normal": "normal" }
        }
      ]
    }
  ]
})json";

constexpr UiViewport kViewport{100.0F, 100.0F};

// The test font under the document's font id: the field's text is laid out and drawn.
UiText& Text() {
    static UiText text = GYO::Test::UiSupport::TextWithFont();
    return text;
}

using GYO::Test::UiSupport::Replace;

[[nodiscard]] UiRuntime Runtime() {
    auto parsed = UiDocumentCodec::Parse(kTextFieldDocument, "text-field-test");
    REQUIRE(parsed);
    UiRuntime runtime;
    REQUIRE(runtime.Initialize(std::make_shared<const UiDocument>(std::move(parsed).value())));
    REQUIRE(runtime.ActivateCanvas("main"));
    return runtime;
}

[[nodiscard]] UiBindingTable Bindings(std::string address = {}) {
    return {{"address", UiBindingValue{std::move(address)}}};
}

[[nodiscard]] UiInput Activate() {
    UiInput input;
    input.activatePressed = true;
    return input;
}

[[nodiscard]] UiInput Typed(std::vector<UiTextInput> text) {
    UiInput input;
    input.text = std::move(text);
    return input;
}

[[nodiscard]] UiTextInput Insert(std::string text) {
    return {UiTextInputKind::Insert, std::move(text)};
}

[[nodiscard]] UiTextInput Key(const UiTextInputKind kind) {
    return {kind, {}};
}

// Starts editing the focused field, applies text, submits, and returns what
// was submitted (nullopt when nothing was).
[[nodiscard]] std::optional<std::string> EditAndSubmit(UiRuntime& runtime, const UiBindingTable& bindings,
                                                       std::vector<UiTextInput> text) {
    REQUIRE(runtime.Update(Activate(), bindings, kViewport, Text()));
    REQUIRE(runtime.InteractionState().editingElement == "address_field");
    REQUIRE(runtime.Update(Typed(std::move(text)), bindings, kViewport, Text()));
    auto submitted = runtime.Update(Activate(), bindings, kViewport, Text());
    REQUIRE(submitted);
    for (const UiActionEvent& event : submitted.value()) {
        if (event.action == "submit_address") {
            CHECK(event.sourceElement == "address_field");
            const auto* submittedText = std::get_if<std::string>(&event.payload);
            REQUIRE(submittedText != nullptr);
            return *submittedText;
        }
    }
    return std::nullopt;
}

// The glyphs of the field (80 x 20 at the top left; the button's are below it).
[[nodiscard]] std::vector<UiGlyphDraw> FieldGlyphs(const UiFrame& frame) {
    std::vector<UiGlyphDraw> out;
    for (const UiGlyphDraw& g : GYO::Test::UiSupport::All<UiGlyphDraw>(frame.drawList)) {
        if (g.rect.y + g.rect.height * 0.5F < 20.0F) out.push_back(g);
    }
    return out;
}

} // namespace

TEST_CASE("ui_text_field: UTF-8 editing helpers step by code point and keep one line") {
    const std::string_view text = "a\xE6\x97\xA5" "b"; // a 日 b
    CHECK(UiCodePointCount(text) == 3U);
    CHECK(UiNextCodePoint(text, 0) == 1U);
    CHECK_MESSAGE(UiNextCodePoint(text, 1) == 4U, "a multi-byte code point is one step");
    CHECK(UiPreviousCodePoint(text, 4) == 1U);
    CHECK(UiPreviousCodePoint(text, 0) == 0U);
    CHECK(UiNextCodePoint(text, text.size()) == text.size());
    CHECK_MESSAGE(UiSingleLineText("a\tb\nc\x7F" "d") == "abcd", "control characters are dropped");
    CHECK_MESSAGE(UiSingleLineText("x\xE6\x97" "y") == "xy", "a cut sequence is dropped");
    CHECK(UiSingleLineText("\xE6\x97\xA5") == "\xE6\x97\xA5");
}

TEST_CASE("ui_text_field: gyo.ui version 2 reads, validates and writes text_field") {
    auto parsed = UiDocumentCodec::Parse(kTextFieldDocument, "text-field-test");
    REQUIRE(parsed);
    CHECK(parsed.value().version == 2U);
    auto serialized = UiDocumentCodec::Serialize(parsed.value());
    REQUIRE(serialized);
    auto reparsed = UiDocumentCodec::Parse(serialized.value(), "round-trip");
    REQUIRE(reparsed);
    const UiElement& field = reparsed.value().canvases[0].children[0];
    CHECK(reparsed.value().version == 2U);
    CHECK(field.type == UiElementType::TextField);
    CHECK(field.maxLength == 8U);
    CHECK(field.placeholder == "host:port");
    CHECK(field.placeholderColor == "gray");
    CHECK(field.textStyle.verticalAlign == UiVerticalAlign::Center);
    CHECK(reparsed.value().actions[0].payload == UiActionPayloadType::String);
    auto again = UiDocumentCodec::Serialize(reparsed.value());
    REQUIRE(again);
    CHECK_MESSAGE(again.value() == serialized.value(), "the canonical form is stable");
}

TEST_CASE("ui_text_field: gyo.ui rejects a text field outside its contract") {
    const auto rejected = [](const std::string& text) {
        auto parsed = UiDocumentCodec::Parse(text, "text-field-test");
        return parsed ? std::optional<UiFailureCode>{} : std::optional<UiFailureCode>{parsed.error().code};
    };
    const std::string document(kTextFieldDocument);
    CHECK_MESSAGE(rejected(Replace(document, "\"version\": 2", "\"version\": 1")) == UiFailureCode::UnsupportedVersion,
                  "version 1 has no text_field and no string payload");
    CHECK_MESSAGE(rejected(Replace(Replace(document, "\"version\": 2", "\"version\": 1"),
                                   "{ \"id\": \"submit_address\", \"payload\": \"string\" }",
                                   "{ \"id\": \"submit_address\", \"payload\": \"none\" }")) ==
                      UiFailureCode::UnsupportedVersion,
                  "a text_field in version 1 is a version error before any type mismatch");
    CHECK(rejected(Replace(document, "\"max_length\": 8", "\"max_length\": 0")) == UiFailureCode::ValidationFailed);
    CHECK(rejected(Replace(document, "\"action\": \"submit_address\"", "\"action\": \"go\"")) ==
          UiFailureCode::BindingTypeMismatch);
    CHECK(rejected(Replace(document, "{ \"id\": \"address\", \"type\": \"string\", \"preview\": \"\" }",
                           "{ \"id\": \"address\", \"type\": \"number\", \"preview\": 0 }")) ==
          UiFailureCode::BindingTypeMismatch);
    CHECK(rejected(Replace(document, "\"placeholder\": \"host:port\",", "")) == UiFailureCode::ValidationFailed);
    CHECK_MESSAGE(rejected(Replace(document, "\"max_length\": 8", "\"max_length\": 8, \"text\": { \"literal\": \"x\" }")) ==
                      UiFailureCode::ValidationFailed,
                  "a text field shows its binding, not a text source");
    CHECK_MESSAGE(!rejected(Replace(document, "\"focus_order\": [\"address_field\", \"go_button\"]",
                                    "\"focus_order\": [\"go_button\"]")).has_value(),
                  "[ui-focus-order-partial] a field left out of the focus order is pressed with the pointer only");
}

TEST_CASE("ui_text_field: A text field edits a copy of its binding and submits it as a string action") {
    UiRuntime runtime = Runtime();
    const UiBindingTable bindings = Bindings("10.0");
    CHECK(EditAndSubmit(runtime, bindings, {Insert(".1"), Key(UiTextInputKind::MoveHome), Insert("1")}) == "110.0.1");
    CHECK_MESSAGE(runtime.InteractionState().editingElement.empty(), "a submit ends the edit");

    CHECK(EditAndSubmit(runtime, Bindings("ab"), {Key(UiTextInputKind::Backspace)}) == "a");
    CHECK(EditAndSubmit(runtime, Bindings("ab"), {Key(UiTextInputKind::MoveLeft), Key(UiTextInputKind::MoveLeft),
                                                   Key(UiTextInputKind::Delete)}) == "b");
    CHECK(EditAndSubmit(runtime, Bindings("ab"), {Key(UiTextInputKind::MoveHome), Key(UiTextInputKind::MoveEnd),
                                                   Insert("c")}) == "abc");
    CHECK_MESSAGE(EditAndSubmit(runtime, Bindings("a\xE6\x97\xA5"), {Key(UiTextInputKind::Backspace)}) == "a",
                  "Backspace removes a whole code point");
    CHECK_MESSAGE(EditAndSubmit(runtime, Bindings("ab"), {Key(UiTextInputKind::SelectAll), Insert("z")}) == "z",
                  "typing replaces a selection");
    CHECK(EditAndSubmit(runtime, Bindings("ab"), {Key(UiTextInputKind::SelectAll), Key(UiTextInputKind::Backspace)}) == "");
    CHECK_MESSAGE(EditAndSubmit(runtime, Bindings(), {Insert("123456789")}) == "12345678",
                  "max_length counts code points and stops insertion");
    CHECK(EditAndSubmit(runtime, Bindings(), {Insert("\xE6\x97\xA5\xE6\x9C\xAC\xE8\xAA\x9E\xE6\x97\xA5\xE6\x9C\xAC"
                                                     "\xE8\xAA\x9E\xE6\x97\xA5\xE6\x9C\xAC\xE8\xAA\x9E")}) ==
          "\xE6\x97\xA5\xE6\x9C\xAC\xE8\xAA\x9E\xE6\x97\xA5\xE6\x9C\xAC\xE8\xAA\x9E\xE6\x97\xA5\xE6\x9C\xAC");
    CHECK_MESSAGE(EditAndSubmit(runtime, Bindings(), {Insert("a\tb\n")}) == "ab", "a field is one line");
}

// Design Invariant 5 (guard): which characters are kept is the product's
// check function; the same document keeps different text under another one.
TEST_CASE("ui_text_field: A text field keeps only what the product's check function returns") {
    UiRuntime runtime = Runtime();
    CHECK_MESSAGE(EditAndSubmit(runtime, Bindings(), {Insert("a1b2")}) == "a1b2", "without a filter all is kept");
    std::vector<std::string> seen;
    runtime.SetTextFilter([&seen](const std::string_view element, const std::string_view text) {
        seen.emplace_back(std::string(element) + ":" + std::string(text));
        std::string digits;
        for (const char c : text) {
            if (c >= '0' && c <= '9') digits += c;
        }
        return digits;
    });
    CHECK(EditAndSubmit(runtime, Bindings(), {Insert("a1b2")}) == "12");
    CHECK(seen == std::vector<std::string>{"address_field:a1b2"});
}

// Design Invariant 6 (guard): a composition is shown, never edited or submitted.
TEST_CASE("ui_text_field: A text field shows a composition but never submits it") {
    UiRuntime runtime = Runtime();
    const UiBindingTable bindings = Bindings("ab");
    const UiTextInput composing{UiTextInputKind::Composition, "\xE3\x81\xAB\xE3\x81\xBB", 3};

    CHECK_MESSAGE(EditAndSubmit(runtime, bindings, {Key(UiTextInputKind::MoveLeft), composing}) == "ab",
                  "Enter during a composition submits only the committed text");

    REQUIRE(runtime.Update(Activate(), bindings, kViewport, Text()));
    REQUIRE(runtime.Update(Typed({Key(UiTextInputKind::MoveLeft), composing}), bindings, kViewport, Text()));
    auto composed = runtime.Compose(bindings, kViewport, Text());
    REQUIRE(composed);
    // "a", the composition's two kana at the cursor, "b": four glyphs, the caret inside the composition.
    CHECK_MESSAGE(FieldGlyphs(composed.value()).size() == 4U, "[ui-composition-shown]");
    REQUIRE(composed.value().editArea.has_value());

    UiInput cancel;
    cancel.cancelPressed = true;
    auto cancelled = runtime.Update(cancel, bindings, kViewport, Text());
    REQUIRE(cancelled);
    CHECK_MESSAGE(cancelled.value().empty(), "cancel discards the edit and is not the canvas cancel action");
    CHECK(runtime.InteractionState().editingElement.empty());

    REQUIRE(runtime.Update(Activate(), bindings, kViewport, Text()));
    REQUIRE(runtime.Update(Typed({composing}), bindings, kViewport, Text()));
    UiInput next;
    next.focusNextPressed = true;
    auto moved = runtime.Update(next, bindings, kViewport, Text());
    REQUIRE(moved);
    CHECK_MESSAGE(moved.value().empty(), "losing focus submits nothing");
    CHECK(runtime.InteractionState().editingElement.empty());
    CHECK(runtime.InteractionState().focusedElement == "go_button");
}

// Design Invariant 4: the edit is a copy that a change of the binding overtakes.
TEST_CASE("ui_text_field: A text field discards its edit when the binding changes or the pointer leaves") {
    UiRuntime runtime = Runtime();
    REQUIRE(runtime.Update(Activate(), Bindings("old"), kViewport, Text()));
    REQUIRE(runtime.Update(Typed({Insert("x")}), Bindings("old"), kViewport, Text()));
    auto overtaken = runtime.Update(Activate(), Bindings("new"), kViewport, Text());
    REQUIRE(overtaken);
    CHECK_MESSAGE(overtaken.value().empty(), "an edit of a value that changed is not submitted");
    CHECK(runtime.InteractionState().editingElement.empty());

    UiInput pressField;
    pressField.pointerAvailable = true;
    pressField.pointerPrimaryPressed = true;
    pressField.pointerPixels = {10.0F, 10.0F};
    REQUIRE(runtime.Update(pressField, Bindings(), kViewport, Text()));
    CHECK_MESSAGE(runtime.InteractionState().editingElement == "address_field", "a press on the field starts editing");

    UiInput hoverButton;
    hoverButton.pointerAvailable = true;
    hoverButton.pointerPixels = {10.0F, 60.0F};
    REQUIRE(runtime.Update(hoverButton, Bindings(), kViewport, Text()));
    hoverButton.pointerPixels = {12.0F, 60.0F};
    REQUIRE(runtime.Update(hoverButton, Bindings(), kViewport, Text()));
    CHECK_MESSAGE(runtime.InteractionState().editingElement == "address_field",
                  "moving the pointer over another element does not end the edit");
    CHECK(runtime.InteractionState().focusedElement == "address_field");

    UiInput pressButton = hoverButton;
    pressButton.pointerPrimaryPressed = true;
    auto pressed = runtime.Update(pressButton, Bindings(), kViewport, Text());
    REQUIRE(pressed);
    CHECK(runtime.InteractionState().editingElement.empty());
    REQUIRE(pressed.value().size() == 1U);
    CHECK_MESSAGE(pressed.value()[0].action == "go", "a press elsewhere ends the edit and acts as usual");
}

TEST_CASE("ui_text_field: A text field shows its binding, or its placeholder when empty") {
    UiRuntime runtime = Runtime();
    auto empty = runtime.Compose(Bindings(), kViewport, Text());
    REQUIRE(empty);
    const std::vector<UiGlyphDraw> placeholder = FieldGlyphs(empty.value());
    // "host:port": nine glyphs (the test font has no ':' and draws its .notdef).
    REQUIRE(placeholder.size() == 9U);
    CHECK_MESSAGE(placeholder[0].color.red == doctest::Approx(placeholder[0].color.green),
                  "the placeholder uses its own color");
    CHECK_MESSAGE(placeholder[0].color.red < 0.5F, "[ui-placeholder-color]");
    CHECK_FALSE(empty.value().editArea.has_value());

    auto filled = runtime.Compose(Bindings("10.0.0.1"), kViewport, Text());
    REQUIRE(filled);
    const std::vector<UiGlyphDraw> value = FieldGlyphs(filled.value());
    REQUIRE(value.size() == 8U);
    CHECK(value[0].color.red == doctest::Approx(1.0F));
    CHECK_MESSAGE(value[0].clip.width <= 80.0F, "[ui-field-clip] the text is clipped to the field");

    REQUIRE(runtime.Update(Activate(), Bindings("ab"), kViewport, Text()));
    REQUIRE(runtime.Update(Typed({Key(UiTextInputKind::SelectAll)}), Bindings("ab"), kViewport, Text()));
    auto editing = runtime.Compose(Bindings("ab"), kViewport, Text());
    REQUIRE(editing);
    // The selection: a shade of the text's colour at 0.35 of its alpha over the two glyphs.
    bool shade = false;
    for (const UiQuadDraw& q : GYO::Test::UiSupport::All<UiQuadDraw>(editing.value().drawList)) {
        shade = shade || q.color.alpha == doctest::Approx(0.35F);
    }
    CHECK_MESSAGE(shade, "[ui-selection-shade]");
}

// A field whose binding is not supplied is left out (UiFrame::skipped): the edit on it ends, a press on it does nothing,
// the focus passes it, and the button beside it still works.
TEST_CASE("ui_text_field: a field whose binding is gone is left out: no edit, no hit, no focus; the rest works") {
    UiRuntime runtime = Runtime();
    REQUIRE(runtime.Update(Activate(), Bindings("ab"), kViewport, Text()));
    REQUIRE(runtime.InteractionState().editingElement == "address_field");
    const UiBindingTable none;
    auto updated = runtime.Update(UiInput{}, none, kViewport, Text());
    REQUIRE_MESSAGE(updated, "[ui-skipped-edit-ends] an element's binding gone is no failure of the update");
    CHECK_MESSAGE(runtime.InteractionState().editingElement.empty(), "[ui-skipped-edit-ends]");

    auto frame = runtime.Compose(none, kViewport, Text());
    REQUIRE(frame);
    REQUIRE(frame.value().skipped.size() == 1);
    CHECK(frame.value().skipped.front().id == "address_field");
    CHECK(frame.value().skipped.front().failure.code == UiFailureCode::MissingBinding);
    CHECK(FieldGlyphs(frame.value()).empty());
    CHECK_FALSE(GYO::Test::UiSupport::All<UiGlyphDraw>(frame.value().drawList).empty());

    UiInput press;
    press.pointerAvailable = true;
    press.pointerPrimaryPressed = true;
    press.pointerPixels = {40.0F, 10.0F};
    REQUIRE(runtime.Update(press, none, kViewport, Text()));
    CHECK_MESSAGE(runtime.InteractionState().editingElement.empty(), "[ui-skipped-no-hit]");

    UiInput next;
    next.focusNextPressed = true;
    REQUIRE(runtime.Update(next, none, kViewport, Text()));
    CHECK_MESSAGE(runtime.InteractionState().focusedElement == "go_button", "[ui-skipped-no-focus]");
    REQUIRE(runtime.Update(next, none, kViewport, Text()));
    CHECK_MESSAGE(runtime.InteractionState().focusedElement == "go_button", "[ui-skipped-no-focus] it does not come round to the field");
    auto pressed = runtime.Update(Activate(), none, kViewport, Text());
    REQUIRE(pressed);
    REQUIRE(pressed.value().size() == 1);
    CHECK(pressed.value().front().action == "go");
}


// A field left out for what it reads besides its value (here its text colour's selection binding): the edit on it ends
// too, so no text goes into a field that is not drawn.
TEST_CASE("ui_text_field: an edit ends when its field is left out for another binding") {
    std::string text = Replace(std::string(kTextFieldDocument), R"({ "id": "address", "type": "string", "preview": "" })",
                               R"({ "id": "address", "type": "string", "preview": "" }, { "id": "lit", "type": "boolean", "preview": true })");
    text = Replace(text, R"("text_color": { "color": "white" },
          "action": "submit_address")",
                   R"("text_color": { "select": { "binding": "lit", "cases": { "true": "white", "false": "gray" } } },
          "action": "submit_address")");
    auto parsed = UiDocumentCodec::Parse(text, "text-field-lit");
    REQUIRE_MESSAGE(parsed, parsed.error().message);
    UiRuntime runtime;
    REQUIRE(runtime.Initialize(std::make_shared<const UiDocument>(std::move(parsed).value())));
    REQUIRE(runtime.ActivateCanvas("main"));
    UiBindingTable both = Bindings("ab");
    both.emplace("lit", UiBindingValue{true});
    REQUIRE(runtime.Update(Activate(), both, kViewport, Text()));
    REQUIRE(runtime.InteractionState().editingElement == "address_field");
    REQUIRE(runtime.Update(UiInput{}, Bindings("ab"), kViewport, Text()));
    CHECK_MESSAGE(runtime.InteractionState().editingElement.empty(), "[ui-skipped-edit-ends] left out for its colour");

    // In the frame it is left out, what is typed and an activate do not reach it: nothing is submitted.
    REQUIRE(runtime.Update(Activate(), both, kViewport, Text()));
    REQUIRE(runtime.InteractionState().editingElement == "address_field");
    UiInput typedAndActivated = Typed({Insert("c")});
    typedAndActivated.activatePressed = true;
    auto submitted = runtime.Update(typedAndActivated, Bindings("ab"), kViewport, Text());
    REQUIRE(submitted);
    CHECK_MESSAGE(submitted.value().empty(), "[ui-skipped-edit-no-submit]");
    CHECK(runtime.InteractionState().editingElement.empty());
}

} // namespace GYO::Test::Ui
