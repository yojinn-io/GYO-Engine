#include <doctest/doctest.h>

#include "UiTestSupport.hpp"
#include "UiWorldSupport.hpp"
#include "engine/ui/UiDocumentCodec.hpp"
#include "engine/ui/UiLayout.hpp"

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

using GYO::Test::UiSupport::Replace;
using GYO::Test::UiSupport::UiWorld;

// The document shown with the test font under its font id: the field's text is laid out and drawn.
[[nodiscard]] UiWorld World(std::string_view document = kTextFieldDocument) {
    return UiWorld(document, "main", kViewport, GYO::Test::UiSupport::TextWithFont());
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
[[nodiscard]] std::optional<std::string> EditAndSubmit(UiWorld& ui, const UiBindingTable& bindings,
                                                       std::vector<UiTextInput> text) {
    REQUIRE(ui.Update(Activate(), bindings));
    REQUIRE(ui.Editing() == "address_field");
    REQUIRE(ui.Update(Typed(std::move(text)), bindings));
    auto submitted = ui.Update(Activate(), bindings);
    REQUIRE(submitted);
    for (const UiAction& event : submitted.value()) {
        if (event.action == "submit_address") {
            CHECK(event.element == "address_field");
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
    UiWorld ui = World();
    const UiBindingTable bindings = Bindings("10.0");
    CHECK(EditAndSubmit(ui, bindings, {Insert(".1"), Key(UiTextInputKind::MoveHome), Insert("1")}) == "110.0.1");
    CHECK_MESSAGE(ui.Editing().empty(), "a submit ends the edit");

    CHECK(EditAndSubmit(ui, Bindings("ab"), {Key(UiTextInputKind::Backspace)}) == "a");
    CHECK(EditAndSubmit(ui, Bindings("ab"), {Key(UiTextInputKind::MoveLeft), Key(UiTextInputKind::MoveLeft),
                                                   Key(UiTextInputKind::Delete)}) == "b");
    CHECK(EditAndSubmit(ui, Bindings("ab"), {Key(UiTextInputKind::MoveHome), Key(UiTextInputKind::MoveEnd),
                                                   Insert("c")}) == "abc");
    CHECK_MESSAGE(EditAndSubmit(ui, Bindings("a\xE6\x97\xA5"), {Key(UiTextInputKind::Backspace)}) == "a",
                  "Backspace removes a whole code point");
    CHECK_MESSAGE(EditAndSubmit(ui, Bindings("ab"), {Key(UiTextInputKind::SelectAll), Insert("z")}) == "z",
                  "typing replaces a selection");
    CHECK(EditAndSubmit(ui, Bindings("ab"), {Key(UiTextInputKind::SelectAll), Key(UiTextInputKind::Backspace)}) == "");
    CHECK_MESSAGE(EditAndSubmit(ui, Bindings(), {Insert("123456789")}) == "12345678",
                  "max_length counts code points and stops insertion");
    CHECK(EditAndSubmit(ui, Bindings(), {Insert("\xE6\x97\xA5\xE6\x9C\xAC\xE8\xAA\x9E\xE6\x97\xA5\xE6\x9C\xAC"
                                                     "\xE8\xAA\x9E\xE6\x97\xA5\xE6\x9C\xAC\xE8\xAA\x9E")}) ==
          "\xE6\x97\xA5\xE6\x9C\xAC\xE8\xAA\x9E\xE6\x97\xA5\xE6\x9C\xAC\xE8\xAA\x9E\xE6\x97\xA5\xE6\x9C\xAC");
    CHECK_MESSAGE(EditAndSubmit(ui, Bindings(), {Insert("a\tb\n")}) == "ab", "a field is one line");
}

// Design Invariant 5 (guard): which characters are kept is the product's
// check function; the same document keeps different text under another one.
TEST_CASE("ui_text_field: A text field keeps only what the product's check function returns") {
    UiWorld ui = World();
    CHECK_MESSAGE(EditAndSubmit(ui, Bindings(), {Insert("a1b2")}) == "a1b2", "without a filter all is kept");
    std::vector<std::string> seen;
    ui.SetFilter([&seen](const std::string_view element, const std::string_view text) {
        seen.emplace_back(std::string(element) + ":" + std::string(text));
        std::string digits;
        for (const char c : text) {
            if (c >= '0' && c <= '9') digits += c;
        }
        return digits;
    });
    CHECK(EditAndSubmit(ui, Bindings(), {Insert("a1b2")}) == "12");
    CHECK(seen == std::vector<std::string>{"address_field:a1b2"});
}

// Design Invariant 6 (guard): a composition is shown, never edited or submitted.
TEST_CASE("ui_text_field: A text field shows a composition but never submits it") {
    UiWorld ui = World();
    const UiBindingTable bindings = Bindings("ab");
    const UiTextInput composing{UiTextInputKind::Composition, "\xE3\x81\xAB\xE3\x81\xBB", 3};

    CHECK_MESSAGE(EditAndSubmit(ui, bindings, {Key(UiTextInputKind::MoveLeft), composing}) == "ab",
                  "Enter during a composition submits only the committed text");

    REQUIRE(ui.Update(Activate(), bindings));
    REQUIRE(ui.Update(Typed({Key(UiTextInputKind::MoveLeft), composing}), bindings));
    auto composed = ui.Frame();
    REQUIRE(composed);
    // "a", the composition's two kana at the cursor, "b": four glyphs, the caret inside the composition.
    CHECK_MESSAGE(FieldGlyphs(composed.value()).size() == 4U, "[ui-composition-shown]");
    REQUIRE(composed.value().editArea.has_value());

    UiInput cancel;
    cancel.cancelPressed = true;
    auto cancelled = ui.Update(cancel, bindings);
    REQUIRE(cancelled);
    CHECK_MESSAGE(cancelled.value().empty(), "cancel discards the edit and is not the canvas cancel action");
    CHECK(ui.Editing().empty());

    REQUIRE(ui.Update(Activate(), bindings));
    REQUIRE(ui.Update(Typed({composing}), bindings));
    UiInput next;
    next.focusNextPressed = true;
    auto moved = ui.Update(next, bindings);
    REQUIRE(moved);
    CHECK_MESSAGE(moved.value().empty(), "losing focus submits nothing");
    CHECK(ui.Editing().empty());
    CHECK(ui.Focused() == "go_button");
}

// Design Invariant 4: the edit is a copy that a change of the binding overtakes.
TEST_CASE("ui_text_field: A text field discards its edit when the binding changes or the pointer leaves") {
    UiWorld ui = World();
    REQUIRE(ui.Update(Activate(), Bindings("old")));
    REQUIRE(ui.Update(Typed({Insert("x")}), Bindings("old")));
    auto overtaken = ui.Update(Activate(), Bindings("new"));
    REQUIRE(overtaken);
    CHECK_MESSAGE(overtaken.value().empty(), "an edit of a value that changed is not submitted");
    CHECK(ui.Editing().empty());

    UiInput pressField;
    pressField.pointerAvailable = true;
    pressField.pointerPrimaryPressed = true;
    pressField.pointerPixels = {10.0F, 10.0F};
    REQUIRE(ui.Update(pressField, Bindings()));
    CHECK_MESSAGE(ui.Editing() == "address_field", "a press on the field starts editing");

    UiInput hoverButton;
    hoverButton.pointerAvailable = true;
    hoverButton.pointerPixels = {10.0F, 60.0F};
    REQUIRE(ui.Update(hoverButton, Bindings()));
    hoverButton.pointerPixels = {12.0F, 60.0F};
    REQUIRE(ui.Update(hoverButton, Bindings()));
    CHECK_MESSAGE(ui.Editing() == "address_field",
                  "moving the pointer over another element does not end the edit");
    CHECK(ui.Focused() == "address_field");

    UiInput pressButton = hoverButton;
    pressButton.pointerPrimaryPressed = true;
    auto pressed = ui.Update(pressButton, Bindings());
    REQUIRE(pressed);
    CHECK(ui.Editing().empty());
    REQUIRE(pressed.value().size() == 1U);
    CHECK_MESSAGE(pressed.value()[0].action == "go", "a press elsewhere ends the edit and acts as usual");
}

TEST_CASE("ui_text_field: A text field shows its binding, or its placeholder when empty") {
    UiWorld ui = World();
    auto empty = ui.Compose(Bindings());
    REQUIRE(empty);
    const std::vector<UiGlyphDraw> placeholder = FieldGlyphs(empty.value());
    // "host:port": nine glyphs (the test font has no ':' and draws its .notdef).
    REQUIRE(placeholder.size() == 9U);
    CHECK_MESSAGE(placeholder[0].color.red == doctest::Approx(placeholder[0].color.green),
                  "the placeholder uses its own color");
    CHECK_MESSAGE(placeholder[0].color.red < 0.5F, "[ui-placeholder-color]");
    CHECK_FALSE(empty.value().editArea.has_value());

    auto filled = ui.Compose(Bindings("10.0.0.1"));
    REQUIRE(filled);
    const std::vector<UiGlyphDraw> value = FieldGlyphs(filled.value());
    REQUIRE(value.size() == 8U);
    CHECK(value[0].color.red == doctest::Approx(1.0F));
    CHECK_MESSAGE(value[0].clip.width <= 80.0F, "[ui-field-clip] the text is clipped to the field");

    REQUIRE(ui.Update(Activate(), Bindings("ab")));
    REQUIRE(ui.Update(Typed({Key(UiTextInputKind::SelectAll)}), Bindings("ab")));
    auto editing = ui.Frame();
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
    UiWorld ui = World();
    REQUIRE(ui.Update(Activate(), Bindings("ab")));
    REQUIRE(ui.Editing() == "address_field");
    const UiBindingTable none;
    auto updated = ui.Update(UiInput{}, none);
    REQUIRE_MESSAGE(updated, "[ui-skipped-edit-ends] an element's binding gone is no failure of the update");
    CHECK_MESSAGE(ui.Editing().empty(), "[ui-skipped-edit-ends]");

    auto frame = ui.Frame();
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
    REQUIRE(ui.Update(press, none));
    CHECK_MESSAGE(ui.Editing().empty(), "[ui-skipped-no-hit]");

    UiInput next;
    next.focusNextPressed = true;
    REQUIRE(ui.Update(next, none));
    CHECK_MESSAGE(ui.Focused() == "go_button", "[ui-skipped-no-focus]");
    REQUIRE(ui.Update(next, none));
    CHECK_MESSAGE(ui.Focused() == "go_button", "[ui-skipped-no-focus] it does not come round to the field");
    auto pressed = ui.Update(Activate(), none);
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
    UiWorld ui = World(text);
    UiBindingTable both = Bindings("ab");
    both.emplace("lit", UiBindingValue{true});
    REQUIRE(ui.Update(Activate(), both));
    REQUIRE(ui.Editing() == "address_field");
    REQUIRE(ui.Update(UiInput{}, Bindings("ab")));
    CHECK_MESSAGE(ui.Editing().empty(), "[ui-skipped-edit-ends] left out for its colour");

    // In the frame it is left out, what is typed and an activate do not reach it: nothing is submitted.
    REQUIRE(ui.Update(Activate(), both));
    REQUIRE(ui.Editing() == "address_field");
    UiInput typedAndActivated = Typed({Insert("c")});
    typedAndActivated.activatePressed = true;
    auto submitted = ui.Update(typedAndActivated, Bindings("ab"));
    REQUIRE(submitted);
    CHECK_MESSAGE(submitted.value().empty(), "[ui-skipped-edit-no-submit]");
    CHECK(ui.Editing().empty());
}


// An action names the element entity it came from (UiAction::node, whose UiNode is the element the action names); the
// canvas's cancel comes from no element.
TEST_CASE("ui_text_field: an action names the element entity it came from") {
    UiWorld ui = World();
    UiInput next;
    next.focusNextPressed = true;
    REQUIRE(ui.Update(next, Bindings()));
    auto activated = ui.Update(Activate(), Bindings());
    REQUIRE(activated);
    REQUIRE(activated.value().size() == 1);
    const UiAction& go = activated.value()[0];
    CHECK(go.action == "go");
    CHECK(go.root == UiWorld::kRoot);
    REQUIRE_MESSAGE(go.node.has_value(), "[ui-action-node]");
    const UiNode* node = ui.World().Get<UiNode>(*go.node);
    REQUIRE_MESSAGE(node != nullptr, "[ui-action-node]");
    CHECK_MESSAGE(node->element->id == "go_button", "[ui-action-node]");

    UiInput cancel;
    cancel.cancelPressed = true;
    auto cancelled = ui.Update(cancel, Bindings());
    REQUIRE(cancelled);
    REQUIRE(cancelled.value().size() == 1);
    CHECK(cancelled.value()[0].action == "back");
    CHECK_MESSAGE(!cancelled.value()[0].node.has_value(), "[ui-action-node] the cancel comes from no element");
}

// A document shown again on the same canvas (a hot reload) spawns its elements again; the focus goes back to the
// element of the same id, and the edit goes on in the field of the same id while its binding is what the edit began
// from (declaration v8-arch-gyo2-ui-node-entities, section 3.5).
TEST_CASE("ui_text_field: a document shown again keeps the focus and the edit by the elements' ids") {
    const std::string reloaded = Replace(std::string(kTextFieldDocument), R"("placeholder": "host:port")",
                                         R"("placeholder": "address")");
    SUBCASE("the focus") {
        UiWorld ui = World();
        UiInput next;
        next.focusNextPressed = true;
        REQUIRE(ui.Update(next, Bindings()));
        REQUIRE(ui.Focused() == "go_button");
        ui.Show(reloaded);
        REQUIRE(ui.Update({}, Bindings()));
        CHECK_MESSAGE(ui.Focused() == "go_button", "[ui-reload-focus]");
    }
    SUBCASE("the focused element gone: default focus") {
        UiWorld ui = World();
        UiInput next;
        next.focusNextPressed = true;
        REQUIRE(ui.Update(next, Bindings()));
        REQUIRE(ui.Focused() == "go_button");
        std::string renamed = Replace(reloaded, R"("id": "go_button")", R"("id": "go_next")");
        renamed = Replace(renamed, R"(["address_field", "go_button"])", R"(["address_field", "go_next"])");
        ui.Show(renamed);
        REQUIRE(ui.Update({}, Bindings()));
        CHECK_MESSAGE(ui.Focused() == "address_field", "[ui-reload-focus] not there: the first of the focus order");
    }
    SUBCASE("the edit, its binding unchanged") {
        UiWorld ui = World();
        REQUIRE(ui.Update(Activate(), Bindings()));
        REQUIRE(ui.Update(Typed({Insert("ab")}), Bindings()));
        ui.Show(reloaded);
        REQUIRE(ui.Update({}, Bindings()));
        REQUIRE_MESSAGE(ui.Editing() == "address_field", "[ui-reload-edit]");
        auto submitted = ui.Update(Activate(), Bindings());
        REQUIRE(submitted);
        REQUIRE(submitted.value().size() == 1);
        CHECK_MESSAGE(std::get<std::string>(submitted.value()[0].payload) == "ab", "[ui-reload-edit]");
    }
    SUBCASE("the edit, its binding changed meanwhile") {
        UiWorld ui = World();
        REQUIRE(ui.Update(Activate(), Bindings()));
        REQUIRE(ui.Update(Typed({Insert("ab")}), Bindings()));
        ui.Show(reloaded);
        REQUIRE(ui.Update({}, Bindings("10.0.0.1")));
        CHECK_MESSAGE(ui.Editing().empty(), "[ui-reload-edit-binding-changed]");
        CHECK(ui.Focused() == "address_field");
    }
    SUBCASE("the edit, shown again and its binding changed by a System after the update") {
        // The second sync (before the layout) is the one that meets the new document: the edit is not drawn.
        UiWorld ui = World();
        REQUIRE(ui.Update(Activate(), Bindings()));
        REQUIRE(ui.Update(Typed({Insert("ab")}), Bindings()));
        REQUIRE(ui.Frame().value().editArea.has_value());
        ui.ShowInUpdate(reloaded, Bindings("10.0.0.1"));
        auto frame = ui.Frame();
        REQUIRE(frame);
        CHECK_MESSAGE(!frame.value().editArea.has_value(), "[ui-reload-edit-binding-changed] not drawn");
        CHECK_MESSAGE(ui.Editing().empty(), "[ui-reload-edit-binding-changed]");
    }
}

} // namespace GYO::Test::Ui
