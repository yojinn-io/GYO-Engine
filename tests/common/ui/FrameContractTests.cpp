// The gyo.ui Data Contract of version 9 (docs/architecture/target/v2/ui.zh-Hant.md, section 4.1; UI-18): radius,
// border, an image's slice and a slider's show_value. Tags "[ui-v9-...]" are the mutants' expectations.
#include <doctest/doctest.h>

#include <array>
#include <string>
#include <string_view>
#include <vector>

#include "UiContractSupport.hpp"

namespace GYO::Test::Ui {
namespace {

using Four = std::array<float, 4>;

[[nodiscard]] std::string Document(const int version, const std::string_view child) {
    return R"({"schema": "gyo.ui", "version": )" + std::to_string(version) +
           R"(, "design_canvas": {"size": [100, 100], "scale_mode": "fit"}, "fonts": {"ui": "test.font"},
  "default_font": "ui", "colors": {"white": "#FFFFFFFF", "accent": "#E08020FF"},
  "actions": [{"id": "go", "payload": "none"}, {"id": "set", "payload": "number"}, {"id": "rename", "payload": "string"}],
  "bindings": [{"id": "amount", "type": "number"}, {"id": "label", "type": "string"}],
  "canvases": [{"id": "main", "backdrop_color": "white", "focus_order": [], "children": [)" +
           std::string(child) + "]}]}";
}

// An element of each kind that takes members besides the ones it needs.
[[nodiscard]] std::string Panel(const std::string_view members) {
    return R"({"type": "panel", "id": "e", )" + std::string(members) + "}";
}
[[nodiscard]] std::string Image(const std::string_view members) {
    return R"({"type": "image", "id": "e", "texture_asset": "icons", )" + std::string(members) + "}";
}
[[nodiscard]] std::string Button(const std::string_view members) {
    return R"({"type": "button", "id": "e", "text": {"literal": "Go"}, "action": "go", )" + std::string(members) + "}";
}
[[nodiscard]] std::string Slider(const std::string_view members) {
    return R"({"type": "horizontal_slider", "id": "e", "text": {"literal": "S"}, "action": "set", "binding": "amount",
      "minimum": 0, "maximum": 1, "step": 0.1, "value_format": {"decimals": 0, "show_plus": false}, )" +
           std::string(members) + "}";
}
[[nodiscard]] std::string Field(const std::string_view members) {
    return R"({"type": "text_field", "id": "e", "action": "rename", "binding": "label", "max_length": 4, )" +
           std::string(members) + "}";
}
[[nodiscard]] std::string Text(const std::string_view members) {
    return R"({"type": "text", "id": "e", "text": {"literal": "T"}, )" + std::string(members) + "}";
}

constexpr std::string_view kColors = R"("border": {"width": 1, "colors": {"normal": "white"}})";
constexpr std::string_view kPanelBorder = R"("border": {"width": 1, "color": {"color": "white"}})";

void CheckRefused(const std::string& json, const UiFailureCode code, const std::string_view pointer, const std::string_view tag) {
    CAPTURE(json);
    auto parsed = UiDocumentCodec::Parse(json, "frame");
    REQUIRE_FALSE_MESSAGE(parsed, tag);
    CHECK_MESSAGE(parsed.error().code == code, tag << " " << parsed.error().message);
    CHECK_MESSAGE(parsed.error().jsonPointer == "/canvases/0/children/0" + std::string(pointer),
                  tag << " " << parsed.error().jsonPointer);
}

[[nodiscard]] UiElement ElementOf(const std::string& child) {
    return ParseOrFail(Document(9, child), "frame").canvases[0].children[0];
}

} // namespace

TEST_CASE("ui_contract: the golden of version 9 (radius, border, slice and show_value)") {
    const std::string golden = ReadContractFile("golden_v9.json");
    const std::string canonical = ReadContractFile("golden_v9_canonical.json");
    CHECK_MESSAGE(SerializeParsed(golden) == canonical, "[ui-v9-written-back]");
    CHECK_MESSAGE(SerializeParsed(canonical) == canonical, "[ui-v9-written-back] the canonical form is stable");

    const UiDocument parsed = ParseOrFail(golden, "golden_v9");
    CHECK(parsed.version == 9U);
    const std::vector<UiElement>& children = parsed.canvases[0].children;

    const UiElement& panel = FindChild(children, "info");
    REQUIRE(panel.radius);
    CHECK_MESSAGE((*panel.radius == Four{12.0F, 12.0F, 12.0F, 12.0F}), "[ui-v9-four] one number is all four");
    REQUIRE(panel.border);
    CHECK((panel.border->width == Four{2.0F, 2.0F, 2.0F, 2.0F}));
    CHECK(panel.border->color == UiColorSource{.color = "accent"});

    const UiElement& line = FindChild(children, "line");
    REQUIRE(line.border);
    CHECK_MESSAGE((line.border->width == Four{0.0F, 0.0F, 0.0F, 1.0F}), "[ui-v9-four] left, top, right, bottom");
    CHECK_FALSE(line.radius);
    CHECK_FALSE(line.color);

    const UiElement& button = FindChild(children, "go_button");
    CHECK_MESSAGE((*button.radius == Four{4.0F, 3.0F, 2.0F, 1.0F}), "[ui-v9-four] the corners clockwise from the top left");
    CHECK(button.border->colors.normal == UiColorSource{.color = "gray"});
    CHECK_FALSE_MESSAGE(button.border->colors.focused, "[ui-v9-states-not-filled]");
    CHECK_FALSE_MESSAGE(button.border->colors.pressed, "[ui-v9-states-not-filled]");
    CHECK(button.border->colors.hovered == UiColorSource{.kind = UiColorSourceKind::Value, .value = {UiValueReferenceKind::Binding, "item_color"}});

    const UiElement& image = FindChild(children, "card");
    REQUIRE(image.slice);
    CHECK((image.slice->insets == Four{8.0F, 6.0F, 8.0F, 6.0F}));
    CHECK(image.slice->scale == 0.5F);
    CHECK_FALSE(FindChild(children, "plain_card").slice->scale);

    CHECK(FindChild(children, "volume_slider").showValue == false);
    CHECK((*FindChild(children, "name_field").radius == Four{5.0F, 5.0F, 5.0F, 5.0F}));
}

TEST_CASE("ui_contract: version 9 reads its members on the elements that take them; not written they are not there") {
    for (const std::string& child : {Panel(R"("radius": 3)"), Panel(kPanelBorder), Button(R"("radius": 3)"), Button(kColors),
                                     Slider(R"("radius": 3)"), Slider(kColors), Slider(R"("show_value": true)"),
                                     Field(R"("radius": 3)"), Field(kColors), Image(R"("slice": {"insets": 3})")}) {
        CAPTURE(child);
        static_cast<void>(ElementOf(child));
    }
    const UiElement plain = ElementOf(Slider(R"("point_size": 10)"));
    CHECK_FALSE(plain.radius);
    CHECK_FALSE(plain.border);
    CHECK_FALSE(plain.showValue);
    const std::string written = SerializeParsed(Document(9, Slider(R"("point_size": 10)")));
    for (const std::string_view key : {"radius", "border", "slice", "show_value"}) {
        CHECK_MESSAGE(written.find("\"" + std::string(key) + "\"") == std::string::npos, "[ui-v9-written-back] " << key);
    }
}

TEST_CASE("ui_contract: a document before version 9 with one of its members is refused at that member") {
    const auto refused = [](const std::string& child, const std::string_view pointer) {
        CheckRefused(Document(8, child), UiFailureCode::UnsupportedVersion, pointer, "[ui-v9-gate]");
    };
    refused(Panel(R"("radius": 3)"), "/radius");
    refused(Panel(kPanelBorder), "/border");
    refused(Button(R"("radius": 0)"), "/radius");
    refused(Button(kColors), "/border");
    refused(Slider(R"("show_value": true)"), "/show_value");
    refused(Field(kColors), "/border");
    refused(Image(R"("slice": {"insets": 3})"), "/slice");
}

TEST_CASE("ui_contract: version 9's lengths are finite and not negative, and what a border needs is written") {
    const auto invalid = [](const std::string& child, const std::string_view pointer, const std::string_view tag) {
        CheckRefused(Document(9, child), UiFailureCode::ValidationFailed, pointer, tag);
    };
    invalid(Panel(R"("radius": -1)"), "/radius", "[ui-v9-lengths]");
    invalid(Panel(R"("radius": [0, 0, 1e39, 0])"), "/radius", "[ui-v9-lengths]");
    invalid(Panel(R"("radius": [1, 2])"), "/radius", "[ui-v9-four]");
    invalid(Panel(R"("radius": [1, 2, "3", 4])"), "/radius/2", "[ui-v9-four]");
    invalid(Panel(R"("radius": "3")"), "/radius", "[ui-v9-four]");
    invalid(Panel(R"("border": {"width": [1, 1, -1, 1], "color": {"color": "white"}})"), "/border/width", "[ui-v9-lengths]");
    invalid(Panel(R"("border": {"color": {"color": "white"}})"), "/border/width", "[ui-v9-required]");
    invalid(Panel(R"("border": {"width": 1})"), "/border/color", "[ui-v9-required]");
    invalid(Button(R"("border": {"width": 1})"), "/border/colors", "[ui-v9-required]");
    invalid(Button(R"("border": {"width": 1, "colors": {"focused": "white"}})"), "/border/colors/normal", "[ui-v9-required]");
    invalid(Image(R"("slice": {"insets": [1, 1, 1, -1]})"), "/slice/insets", "[ui-v9-lengths]");
    invalid(Image(R"("slice": {"scale": 1})"), "/slice/insets", "[ui-v9-required]");
    invalid(Image(R"("slice": {"insets": 1, "scale": 0})"), "/slice/scale", "[ui-v9-slice-scale]");
    invalid(Image(R"("slice": {"insets": 1, "scale": 1e39})"), "/slice/scale", "[ui-v9-slice-scale]");
    // Each kind of element writes its border's colour its own way, and the others take none of these.
    invalid(Panel(kColors), "/border/colors", "[ui-v9-keys]");
    invalid(Button(kPanelBorder), "/border/color", "[ui-v9-keys]");
    invalid(Text(R"("radius": 3)"), "/radius", "[ui-v9-keys]");
    invalid(Image(R"("radius": 3)"), "/radius", "[ui-v9-keys]");
    invalid(Panel(R"("slice": {"insets": 3})"), "/slice", "[ui-v9-keys]");
    invalid(Button(R"("show_value": false)"), "/show_value", "[ui-v9-keys]");

    CheckRefused(Document(9, Panel(R"("border": {"width": 1, "color": {"color": "none"}})")), UiFailureCode::MissingReference,
                 "/border/color", "[ui-v9-border-color]");
    CheckRefused(Document(9, Button(R"("border": {"width": 1, "colors": {"normal": "white", "hovered": "none"}})")),
                 UiFailureCode::MissingReference, "/border/colors/hovered", "[ui-v9-border-color]");
}

TEST_CASE("ui_contract: a document built in code is held to version 9's rules as one read is") {
    UiDocument document = ParseOrFail(Document(9, Text(R"("point_size": 10)")), "frame");
    document.canvases[0].children[0].radius = Four{1.0F, 1.0F, 1.0F, 1.0F};
    auto written = UiDocumentCodec::Serialize(document);
    REQUIRE_FALSE(written);
    CHECK_MESSAGE(written.error().jsonPointer == "/canvases/0/children/0/radius", "[ui-v9-taken] " << written.error().jsonPointer);

    document = ParseOrFail(Document(9, Panel(kPanelBorder)), "frame");
    document.canvases[0].children[0].border->color.reset();
    written = UiDocumentCodec::Serialize(document);
    REQUIRE_FALSE(written);
    CHECK(written.error().jsonPointer == "/canvases/0/children/0/border/color");

    document = ParseOrFail(Document(9, Button(kColors)), "frame");
    document.canvases[0].children[0].border->colors.normal.reset();
    written = UiDocumentCodec::Serialize(document);
    REQUIRE_FALSE(written);
    CHECK(written.error().jsonPointer == "/canvases/0/children/0/border/colors/normal");

    // The colour the other kind of element has would not be written.
    document = ParseOrFail(Document(9, Button(kColors)), "frame");
    document.canvases[0].children[0].border->color = document.canvases[0].children[0].border->colors.normal;
    written = UiDocumentCodec::Serialize(document);
    REQUIRE_FALSE(written);
    CHECK(written.error().jsonPointer == "/canvases/0/children/0/border/color");

    for (const auto state : {&UiButtonColors::normal, &UiButtonColors::focused, &UiButtonColors::pressed, &UiButtonColors::hovered}) {
        document = ParseOrFail(Document(9, Panel(kPanelBorder)), "frame");
        document.canvases[0].children[0].border->colors.*state = document.canvases[0].children[0].border->color;
        written = UiDocumentCodec::Serialize(document);
        REQUIRE_FALSE(written);
        CHECK(written.error().jsonPointer == "/canvases/0/children/0/border/colors");
    }
}

} // namespace GYO::Test::Ui
