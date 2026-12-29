// The gyo.ui Data Contract of version 11 (docs/architecture/target/v2/ui.zh-Hant.md, section 4.1; UI-21): an image's
// picture read from a value source. Tags "[ui-v11-...]" are the mutants' expectations.
#include <doctest/doctest.h>

#include <string>
#include <string_view>
#include <vector>

#include "UiContractSupport.hpp"

namespace GYO::Test::Ui {
namespace {

[[nodiscard]] std::string Document(const int version, const std::string_view child) {
    return R"({"schema": "gyo.ui", "version": )" + std::to_string(version) +
           R"(, "design_canvas": {"size": [100, 100], "scale_mode": "fit"}, "fonts": {"ui": "test.font"},
  "default_font": "ui", "colors": {"white": "#FFFFFFFF"}, "actions": [],
  "bindings": [{"id": "icon", "type": "string"}, {"id": "count", "type": "integer"},
               {"id": "kind", "type": "enum", "values": ["a", "b"]},
               {"id": "rows", "type": "list<object>", "item_fields": {"icon": "string", "count": "integer"}}],
  "canvases": [{"id": "main", "backdrop_color": "white", "focus_order": [], "children": [)" +
           std::string(child) + "]}]}";
}

[[nodiscard]] std::string Image(const std::string_view texture) {
    return R"({"type": "image", "id": "e", "texture_asset": )" + std::string(texture) + "}";
}
[[nodiscard]] std::string List(const std::string_view child) {
    return R"({"type": "fixed_step_list", "id": "l", "binding": "rows", "max_items": 2, "item_step": [0, 5], "template": [)" +
           std::string(child) + "]}";
}

constexpr std::string_view kRead = R"({"binding": "icon"})";
constexpr std::string_view kReadRow = R"({"item_field": "icon"})";

void CheckRefused(const std::string& json, const UiFailureCode code, const std::string_view pointer, const std::string_view tag) {
    CAPTURE(json);
    auto parsed = UiDocumentCodec::Parse(json, "image");
    REQUIRE_FALSE_MESSAGE(parsed, tag);
    CHECK_MESSAGE(parsed.error().code == code, tag << " " << parsed.error().message);
    CHECK_MESSAGE(parsed.error().jsonPointer == "/canvases/0/children/0" + std::string(pointer),
                  tag << " " << parsed.error().jsonPointer);
}

} // namespace

TEST_CASE("ui_contract: the golden of version 11 (an image's picture read from a value source)") {
    const std::string golden = ReadContractFile("golden_v11.json");
    const std::string canonical = ReadContractFile("golden_v11_canonical.json");
    CHECK_MESSAGE(SerializeParsed(golden) == canonical, "[ui-v11-written-back]");
    CHECK_MESSAGE(SerializeParsed(canonical) == canonical, "[ui-v11-written-back] the canonical form is stable");

    const UiDocument parsed = ParseOrFail(golden, "golden_v11");
    CHECK(parsed.version == 11U);
    const std::vector<UiElement>& children = parsed.canvases[0].children;
    const UiElement& quick = FindChild(children, "quick_icon");
    CHECK_MESSAGE((quick.textureSource == UiValueReference{UiValueReferenceKind::Binding, "quick"}), "[ui-v11-read]");
    CHECK(quick.textureAsset.empty());
    const UiElement& frame = FindChild(children, "frame");
    CHECK_FALSE(frame.textureSource);
    CHECK(frame.textureAsset == "ui.frame");
    const UiElement& row = FindChild(children, "row_list").itemTemplate[0];
    CHECK_MESSAGE((row.textureSource == UiValueReference{UiValueReferenceKind::ItemField, "icon"}), "[ui-v11-read]");
}

TEST_CASE("ui_contract: a picture read from a value source needs version 11") {
    static_cast<void>(ParseOrFail(Document(11, Image(kRead)), "binding"));
    static_cast<void>(ParseOrFail(Document(11, List(Image(kReadRow))), "item field"));
    CheckRefused(Document(10, Image(kRead)), UiFailureCode::UnsupportedVersion, "/texture_asset", "[ui-v11-gate]");
    CheckRefused(Document(10, List(Image(kReadRow))), UiFailureCode::UnsupportedVersion, "/template/0/texture_asset",
                 "[ui-v11-gate]");
}

TEST_CASE("ui_contract: a picture is read from a string that is there") {
    const auto refused = [](const std::string_view texture, const UiFailureCode code) {
        CheckRefused(Document(11, Image(texture)), code, "/texture_asset", "[ui-v11-source]");
    };
    refused(R"({"binding": "count"})", UiFailureCode::BindingTypeMismatch);
    refused(R"({"binding": "kind"})", UiFailureCode::BindingTypeMismatch);
    refused(R"({"binding": "rows"})", UiFailureCode::BindingTypeMismatch);
    refused(R"({"binding": "none"})", UiFailureCode::MissingReference);
    refused(kReadRow, UiFailureCode::ValidationFailed); // outside a template
    refused(R"({"binding": "icon", "item_field": "icon"})", UiFailureCode::ValidationFailed);
    refused("{}", UiFailureCode::ValidationFailed);
    refused(R"("")", UiFailureCode::ValidationFailed);
    refused("3", UiFailureCode::ValidationFailed);
    CheckRefused(Document(11, List(Image(R"({"item_field": "count"})"))), UiFailureCode::BindingTypeMismatch,
                 "/template/0/texture_asset", "[ui-v11-source]");
}

TEST_CASE("ui_contract: a document built in code names a picture or reads it, not both") {
    UiDocument document = ParseOrFail(Document(11, Image(kRead)), "both");
    document.canvases[0].children[0].textureAsset = "icons.bandage";
    auto serialized = UiDocumentCodec::Serialize(document);
    REQUIRE_FALSE_MESSAGE(serialized, "[ui-v11-both]");
    CHECK(serialized.error().code == UiFailureCode::ValidationFailed);
    CHECK(serialized.error().jsonPointer == "/canvases/0/children/0/texture_asset");
}

} // namespace GYO::Test::Ui
