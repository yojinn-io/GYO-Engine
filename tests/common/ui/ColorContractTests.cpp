// The gyo.ui Data Contract of version 8 (docs/architecture/target/v2/ui.zh-Hant.md, section 4.1; UI-17): the color
// type, a colour read from a value source, a colour selected by a list item field, and the colours written as a name
// before version 8 taking a selection or a value source; a text selected by a list item field as a colour is.
// Tags "[ui-v8-...]" are the mutants' expectations.
#include <doctest/doctest.h>

#include <limits>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "UiContractSupport.hpp"

namespace GYO::Test::Ui {
namespace {

// A document of version with these bindings and canvas children (members of the JSON arrays).
[[nodiscard]] std::string Document(const int version, const std::string_view bindings, const std::string_view children) {
    return R"({"schema": "gyo.ui", "version": )" + std::to_string(version) +
           R"(, "design_canvas": {"size": [100, 100], "scale_mode": "fit"}, "fonts": {"ui": "test.font"},
  "default_font": "ui", "colors": {"white": "#FFFFFFFF", "accent": "#E08020FF"},
  "actions": [{"id": "go", "payload": "none"}, {"id": "set", "payload": "number"}, {"id": "rename", "payload": "string"}],
  "bindings": [)" + std::string(bindings) +
           R"(], "canvases": [{"id": "main", "backdrop_color": "white", "focus_order": [], "children": [)" +
           std::string(children) + "]}]}";
}

constexpr std::string_view kColor = R"({"id": "tint", "type": "color"})";
constexpr std::string_view kFlag = R"({"id": "flag", "type": "boolean"})";
constexpr std::string_view kNumber = R"({"id": "amount", "type": "number"})";
constexpr std::string_view kText = R"({"id": "label", "type": "string"})";
constexpr std::string_view kRows =
    R"({"id": "rows", "type": "list<object>", "item_fields": {"tint": "color", "on": "boolean", "label": "string"}})";
// The rows a document before version 8 can declare.
constexpr std::string_view kOldRows =
    R"({"id": "rows", "type": "list<object>", "item_fields": {"on": "boolean", "label": "string"}})";

[[nodiscard]] std::string Join(const std::vector<std::string_view>& parts) {
    std::string joined;
    for (const std::string_view part : parts) {
        if (!joined.empty()) joined += ", ";
        joined += part;
    }
    return joined;
}

[[nodiscard]] std::string Panel(const std::string_view color) {
    return R"({"type": "panel", "id": "p", "color": )" + std::string(color) + "}";
}
[[nodiscard]] std::string List(const std::string_view element) {
    return R"({"type": "fixed_step_list", "id": "l", "binding": "rows", "max_items": 2, "item_step": [0, 10], "template": [)" +
           std::string(element) + "]}";
}
[[nodiscard]] std::string Image(const std::string_view tint) {
    return R"({"type": "image", "id": "i", "texture_asset": "icons", "tint": )" + std::string(tint) + "}";
}
// A text with text and its members besides.
[[nodiscard]] std::string Text(const std::string_view text, const std::string_view members = {}) {
    std::string element = R"({"type": "text", "id": "t", "text": )" + std::string(text);
    if (!members.empty()) element += ", " + std::string(members);
    return element + "}";
}
[[nodiscard]] std::string Button(const std::string_view background) {
    return R"({"type": "button", "id": "b", "text": {"literal": "Go"}, "action": "go", "background": {)" +
           std::string(background) + "}}";
}
// A slider bound to binding with members besides.
[[nodiscard]] std::string Slider(const std::string_view members, const std::string_view binding = "amount") {
    return R"({"type": "horizontal_slider", "id": "s", "text": {"literal": "S"}, "action": "set", "binding": ")" +
           std::string(binding) +
           R"(", "minimum": 0, "maximum": 1, "step": 0.1, "value_format": {"decimals": 0, "show_plus": false}, )" +
           std::string(members) + "}";
}
[[nodiscard]] std::string Field(const std::string_view members) {
    return R"({"type": "text_field", "id": "f", "action": "rename", "binding": "label", "max_length": 4, "placeholder": "x", )" +
           std::string(members) + "}";
}

constexpr std::string_view kFlagCases = R"("cases": {"false": "white", "true": "accent"})";

[[nodiscard]] std::string Select(const std::string_view key) {
    return R"({"select": {)" + std::string(key) + ", " + std::string(kFlagCases) + "}}";
}
// A text selected by key between two texts.
[[nodiscard]] std::string TextSelect(const std::string_view key) {
    return R"({"select": {)" + std::string(key) + R"(, "cases": {"false": "off", "true": "on"}}})";
}

struct Refused final {
    std::string name;
    std::string json;
    UiFailureCode code;
    std::string pointer;
    std::string_view tag;
};

void CheckRefused(const Refused& refused) {
    auto parsed = UiDocumentCodec::Parse(refused.json, refused.name);
    REQUIRE_FALSE_MESSAGE(parsed, refused.tag << " " << refused.name << " read");
    CHECK_MESSAGE(parsed.error().code == refused.code, refused.tag << " " << refused.name << ": " << parsed.error().message);
    CHECK_MESSAGE(parsed.error().jsonPointer == refused.pointer, refused.tag << " " << refused.name << ": "
                                                                            << parsed.error().jsonPointer);
}

} // namespace

TEST_CASE("ui_contract: the golden of version 8 (colours read from a value source or selected by a list item field)") {
    const std::string golden = ReadContractFile("golden_v8.json");
    const std::string canonical = ReadContractFile("golden_v8_canonical.json");
    CHECK(canonical.back() == '\n');
    CHECK_MESSAGE(SerializeParsed(golden) == canonical, "[ui-v8-written-back]");
    CHECK_MESSAGE(SerializeParsed(canonical) == canonical, "[ui-v8-written-back] the canonical form is stable");

    const UiDocument parsed = ParseOrFail(golden, "golden_v8");
    CHECK(parsed.version == 8U);
    const UiBindingDeclaration& itemColor = parsed.bindings[0];
    CHECK(itemColor.type == UiBindingType::Color);
    REQUIRE(itemColor.preview.has_value());
    // #7A8C5C read as sRGB, held linear, alpha 1.
    const UiColor preview = std::get<UiColor>(*itemColor.preview);
    CHECK_MESSAGE(preview.green == doctest::Approx(0.26225F).epsilon(0.0001), "[ui-v8-color-preview]");
    CHECK(preview.alpha == 1.0F);
    CHECK(parsed.bindings[4].itemFields.at("tint") == UiScalarType::Color);
    const UiList& rows = std::get<UiList>(*parsed.bindings[4].preview);
    CHECK_MESSAGE(std::get<UiColor>(rows.items[0].fields.at("tint")).alpha == doctest::Approx(128.0F / 255.0F),
                  "[ui-v8-color-preview] an item field's colour");

    const std::vector<UiElement>& children = parsed.canvases[0].children;
    const UiColorSource fromBinding{.kind = UiColorSourceKind::Value, .value = {UiValueReferenceKind::Binding, "item_color"}};
    CHECK_MESSAGE(children[0].color == fromBinding, "[ui-v8-read]");
    const UiElement& icon = children[1].itemTemplate[0];
    const UiColorSource fromField{.kind = UiColorSourceKind::Value, .value = {UiValueReferenceKind::ItemField, "tint"}};
    CHECK_MESSAGE(icon.color == fromField, "[ui-v8-read]");
    const UiElement& label = children[1].itemTemplate[1];
    REQUIRE(label.textStyle.color.has_value());
    CHECK(label.textStyle.color->kind == UiColorSourceKind::Select);
    const UiValueReference selected{UiValueReferenceKind::ItemField, "selected"};
    CHECK_MESSAGE(label.textStyle.color->selection == selected, "[ui-v8-read]");
    const UiElement& state = children[1].itemTemplate[2];
    CHECK(state.text.kind == UiTextSourceKind::Select);
    CHECK_MESSAGE(state.text.selection == selected, "[ui-v8-read] a text selected by a list item field");
    const UiButtonColors& background = children[2].background;
    REQUIRE(background.normal.has_value());
    CHECK(background.normal->kind == UiColorSourceKind::Select);
    CHECK_MESSAGE(background.focused == background.normal, "the focused colour not written is the normal one");
    CHECK(background.pressed == UiColorSource{.color = "white"});
    CHECK(background.hovered == fromBinding);
    CHECK(children[3].trackColor == UiColorSource{.color = "gray"});
    REQUIRE(children[3].fillColor.has_value());
    CHECK(children[3].fillColor->kind == UiColorSourceKind::Select);
    REQUIRE(children[3].thumbColor.has_value());
    CHECK(children[3].thumbColor->kind == UiColorSourceKind::Value);
    REQUIRE(children[4].placeholderColor.has_value());
    CHECK(children[4].placeholderColor->kind == UiColorSourceKind::Value);

    // A colour written as a name before version 8 is written back as a name; a selection or a value source as an
    // object; a colour preview as #RRGGBBAA.
    for (const std::string_view written :
         {std::string_view(R"("track_color": "gray")"), std::string_view(R"("pressed": "white")"),
          std::string_view(R"("preview": "#7A8C5CFF")"), std::string_view(R"("tint": "#FF000080")"),
          std::string_view(R"("type": "color")"), std::string_view(R"("tint": "color")")}) {
        CHECK_MESSAGE(canonical.find(written) != std::string::npos, "[ui-v8-written-back] " << written);
    }
}

TEST_CASE("ui_contract: what version 8 adds is a version error at the member in a document of version 7") {
    const std::vector<Refused> refused{
        {"a color binding", Document(7, kColor, ""), UiFailureCode::UnsupportedVersion, "/bindings/0/type",
         "[ui-v8-version]"},
        {"a color item field", Document(7, Join({kRows}), ""), UiFailureCode::UnsupportedVersion,
         "/bindings/0/item_fields/tint", "[ui-v8-version]"},
        {"a panel's colour read from a binding", Document(7, kNumber, Panel(R"({"binding": "amount"})")),
         UiFailureCode::UnsupportedVersion, "/canvases/0/children/0/color", "[ui-v8-version]"},
        {"a tint read from an item field", Document(7, kOldRows, List(Image(R"({"item_field": "label"})"))),
         UiFailureCode::UnsupportedVersion, "/canvases/0/children/0/template/0/tint", "[ui-v8-version]"},
        {"a text colour read from a binding",
         Document(7, kNumber, Text(R"({"literal": "A"})", R"("text_color": {"binding": "amount"})")),
         UiFailureCode::UnsupportedVersion, "/canvases/0/children/0/text_color", "[ui-v8-version]"},
        {"a text colour selected by an item field",
         Document(7, kOldRows, List(Text(R"({"literal": "A"})", R"("text_color": )" + Select(R"("item_field": "on")")))),
         UiFailureCode::UnsupportedVersion, "/canvases/0/children/0/template/0/text_color/item_field", "[ui-v8-version]"},
        {"a text selected by an item field", Document(7, kOldRows, List(Text(TextSelect(R"("item_field": "on")")))),
         UiFailureCode::UnsupportedVersion, "/canvases/0/children/0/template/0/text/item_field", "[ui-v8-version]"},
        {"a background selected", Document(7, kFlag, Button(R"("normal": )" + Select(R"("binding": "flag")"))),
         UiFailureCode::UnsupportedVersion, "/canvases/0/children/0/background/normal", "[ui-v8-version]"},
        {"a hovered background read from a binding", Document(7, kNumber, Button(R"("hovered": {"binding": "amount"})")),
         UiFailureCode::UnsupportedVersion, "/canvases/0/children/0/background/hovered", "[ui-v8-version]"},
        {"a track selected", Document(7, Join({kNumber, kFlag}), Slider(R"("track_color": )" + Select(R"("binding": "flag")"))),
         UiFailureCode::UnsupportedVersion, "/canvases/0/children/0/track_color", "[ui-v8-version]"},
        {"a fill read from a binding", Document(7, kNumber, Slider(R"("fill_color": {"binding": "amount"})")),
         UiFailureCode::UnsupportedVersion, "/canvases/0/children/0/fill_color", "[ui-v8-version]"},
        {"a thumb read from a binding", Document(7, kNumber, Slider(R"("thumb_color": {"binding": "amount"})")),
         UiFailureCode::UnsupportedVersion, "/canvases/0/children/0/thumb_color", "[ui-v8-version]"},
        {"a placeholder colour selected",
         Document(7, Join({kText, kFlag}), Field(R"("placeholder_color": )" + Select(R"("binding": "flag")"))),
         UiFailureCode::UnsupportedVersion, "/canvases/0/children/0/placeholder_color", "[ui-v8-version]"},
    };
    for (const Refused& each : refused) CheckRefused(each);

    // Version 7 still reads the names and the selections by a binding it wrote before.
    CHECK(UiDocumentCodec::Parse(
        Document(7, kFlag, Join({Panel(Select(R"("binding": "flag")")), Button(R"("normal": "white")")})), "v7"));
}

TEST_CASE("ui_contract: a color preview holds a colour, as the colors do") {
    // A document a program builds holds linear channels in [0,1] in its previews, as hex decodes to.
    auto golden = UiDocumentCodec::Parse(ReadContractFile("golden_v8.json"), "golden_v8.json");
    REQUIRE(golden);
    {
        UiDocument document = golden.value();
        REQUIRE(document.bindings[0].id == "item_color");
        document.bindings[0].preview = UiColor{2.0F, 0.0F, 0.0F, 1.0F};
        auto validation = UiDocumentCodec::Validate(document);
        REQUIRE_MESSAGE(!validation, "[ui-v8-color-preview] a color preview out of [0,1]");
        CHECK(validation.error().code == UiFailureCode::ValidationFailed);
        CHECK_MESSAGE(validation.error().jsonPointer == "/bindings/0/preview", "[ui-v8-color-preview]");
    }
    {
        UiDocument document = golden.value();
        REQUIRE(document.bindings[4].id == "rooms");
        UiList& rooms = std::get<UiList>(*document.bindings[4].preview);
        REQUIRE_FALSE(rooms.items.empty());
        rooms.items[0].fields.at("tint") = UiColor{0.0F, std::numeric_limits<float>::quiet_NaN(), 0.0F, 1.0F};
        auto validation = UiDocumentCodec::Validate(document);
        REQUIRE_MESSAGE(!validation, "[ui-v8-color-preview] a list preview's color field out of [0,1]");
        CHECK(validation.error().code == UiFailureCode::ValidationFailed);
        CHECK_MESSAGE(validation.error().jsonPointer == "/bindings/4/preview/0/tint", "[ui-v8-color-preview]");
    }
}

TEST_CASE("ui_contract: a colour reads only a color, and a color is a value to show, not a key or a number") {
    const std::string bindings = Join({kColor, kFlag, kNumber, kText, kRows});
    const auto in = [&](const std::string_view children) { return Document(8, bindings, children); };
    const std::vector<Refused> refused{
        {"a colour reading a number", in(Panel(R"({"binding": "amount"})")), UiFailureCode::BindingTypeMismatch,
         "/canvases/0/children/0/color", "[ui-v8-value-type]"},
        {"a colour reading a string item field", in(List(Image(R"({"item_field": "label"})"))),
         UiFailureCode::BindingTypeMismatch, "/canvases/0/children/0/template/0/tint", "[ui-v8-value-type]"},
        {"a background reading a boolean", in(Button(R"("pressed": {"binding": "flag"})")),
         UiFailureCode::BindingTypeMismatch, "/canvases/0/children/0/background/pressed", "[ui-v8-value-type]"},
        {"an item field outside a list", in(Panel(R"({"item_field": "tint"})")), UiFailureCode::ValidationFailed,
         "/canvases/0/children/0/color", "[ui-v8-item-field-outside]"},
        {"a text selected by a color", in(Text(R"({"select": {"binding": "tint", "cases": {}}})")),
         UiFailureCode::BindingTypeMismatch, "/canvases/0/children/0/text/binding", "[ui-v8-color-not-a-key]"},
        {"a colour selected by a color", in(Panel(Select(R"("binding": "tint")"))), UiFailureCode::BindingTypeMismatch,
         "/canvases/0/children/0/color/binding", "[ui-v8-color-not-a-key]"},
        {"a slider bound to a color", in(Slider(R"("track_color": "white")", "tint")), UiFailureCode::BindingTypeMismatch,
         "/canvases/0/children/0/binding", "[ui-v8-color-not-a-key]"},
        {"visible reading a color", in(R"({"type": "container", "id": "c", "visible": {"binding": "tint"}})"),
         UiFailureCode::BindingTypeMismatch, "/canvases/0/children/0/visible", "[ui-v8-color-not-a-key]"},
        {"a colour selected by a string item field",
         in(List(Text(R"({"literal": "A"})", R"("text_color": )" + Select(R"("item_field": "label")")))),
         UiFailureCode::BindingTypeMismatch, "/canvases/0/children/0/template/0/text_color/item_field",
         "[ui-v8-select-field-boolean]"},
        {"a selection by an item field not covering false and true",
         in(List(Text(R"({"literal": "A"})",
                      R"("text_color": {"select": {"item_field": "on", "cases": {"true": "white"}}})"))),
         UiFailureCode::ValidationFailed, "/canvases/0/children/0/template/0/text_color/cases",
         "[ui-v8-select-field-boolean]"},
        {"a selection by an item field outside a list", in(Panel(Select(R"("item_field": "on")"))),
         UiFailureCode::ValidationFailed, "/canvases/0/children/0/color/item_field", "[ui-v8-item-field-outside]"},
        {"a background written as {\"color\": name}", in(Button(R"("normal": {"color": "white"})")),
         UiFailureCode::ValidationFailed, "/canvases/0/children/0/background/normal/color", "[ui-v8-named-form]"},
        {"a colour preview that is not hex", Document(8, R"({"id": "tint", "type": "color", "preview": "red"})", ""),
         UiFailureCode::ValidationFailed, "/bindings/0/preview", "[ui-v8-color-preview]"},
    };
    for (const Refused& each : refused) CheckRefused(each);

    // What each one should have written reads.
    const std::vector<std::string> accepted{
        in(Panel(R"({"binding": "tint"})")),
        in(List(Join({Image(R"({"item_field": "tint"})"),
                      R"({"type": "text", "id": "t", "text": {"literal": "A"}, "text_color": )" +
                          Select(R"("item_field": "on")") + "}"}))),
        in(Button(R"("pressed": {"binding": "tint"}, "normal": )" + Select(R"("binding": "flag")"))),
        in(Slider(R"("track_color": "white", "fill_color": {"binding": "tint"}, "thumb_color": )" +
                  Select(R"("binding": "flag")"))),
        in(Field(R"("placeholder_color": {"binding": "tint"})")),
        // A text shows a color as colors writes one.
        in(Text(R"({"binding": "tint"})")),
        in(List(Text(R"({"compose": {"format": "{c}", "placeholders": {"c": {"item_field": "tint"}}}})"))),
    };
    for (const std::string& json : accepted) {
        auto parsed = UiDocumentCodec::Parse(json, "accepted");
        CHECK_MESSAGE(parsed, json << "\n" << (parsed ? std::string() : parsed.error().message + " at " + parsed.error().jsonPointer));
    }

    // A background written without its normal colour is written back: what is written is kept, whichever states.
    auto pressedOnly = UiDocumentCodec::Parse(in(Button(R"("pressed": {"binding": "tint"})")), "pressed only");
    REQUIRE(pressedOnly);
    auto written = UiDocumentCodec::Serialize(pressedOnly.value());
    REQUIRE(written);
    CHECK_MESSAGE(written.value().find(R"("pressed")") != std::string::npos, "[ui-v8-written-back] a pressed colour alone");
}

TEST_CASE("ui_contract: a text is selected by its row's boolean field, as a colour is") {
    const std::string bindings = Join({kFlag, kRows});
    const auto in = [&](const std::string_view children) { return Document(8, bindings, children); };
    const std::vector<Refused> refused{
        {"a text selected by a string item field", in(List(Text(TextSelect(R"("item_field": "label")")))),
         UiFailureCode::BindingTypeMismatch, "/canvases/0/children/0/template/0/text/item_field",
         "[ui-v8-select-field-boolean]"},
        {"a text selected by an item field not covering false and true",
         in(List(Text(R"({"select": {"item_field": "on", "cases": {"true": "on"}}})"))), UiFailureCode::ValidationFailed,
         "/canvases/0/children/0/template/0/text/cases", "[ui-v8-select-field-boolean]"},
        {"a text selected by an item field outside a list", in(Text(TextSelect(R"("item_field": "on")"))),
         UiFailureCode::ValidationFailed, "/canvases/0/children/0/text/item_field", "[ui-v8-item-field-outside]"},
        {"a text selected by both a binding and an item field",
         in(List(Text(TextSelect(R"("binding": "flag", "item_field": "on")")))), UiFailureCode::ValidationFailed,
         "/canvases/0/children/0/template/0/text/select", "[ui-v8-select-key]"},
        {"a text selected by nothing", in(List(Text(R"({"select": {"cases": {"false": "off", "true": "on"}}})"))),
         UiFailureCode::ValidationFailed, "/canvases/0/children/0/template/0/text/select", "[ui-v8-select-key]"},
    };
    for (const Refused& each : refused) CheckRefused(each);

    for (const std::string& json : {in(List(Text(TextSelect(R"("item_field": "on")")))),
                                    in(List(Text(TextSelect(R"("binding": "flag")"))))}) {
        auto parsed = UiDocumentCodec::Parse(json, "accepted");
        CHECK_MESSAGE(parsed, json << "\n" << (parsed ? std::string() : parsed.error().message + " at " + parsed.error().jsonPointer));
    }
}

} // namespace GYO::Test::Ui
