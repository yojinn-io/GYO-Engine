// The gyo.ui Data Contract (Design Invariant UI-2): master's codec tests (tests/common/ui/UiDocumentCodecTests.cpp and
// the codec cases of UiTextFieldTests.cpp), master's golden documents, pvp_lobby.json, and the JSON Module's strict
// reading. Every validation rule's reverse case is UiValidationRuleTests.cpp.

#include <doctest/doctest.h>

#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <initializer_list>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "UiContractSupport.hpp"
#include "engine/ui/UiDocumentCodec.hpp"

namespace GYO::Test::Ui {
namespace {

// master engine/ui/src/UiColor.cpp:24-28 (SrgbToLinear) frozen from master 43bccad; the input is formed as at :76-79.
// The volatile offset keeps the comparison at run time so both sides use the platform's std::pow.
volatile unsigned gByteOffset = 0U;

[[nodiscard]] float LegacySrgbToLinear(const float value) noexcept {
    return value <= 0.04045F ? value / 12.92F : std::pow((value + 0.055F) / 1.055F, 2.4F);
}

[[nodiscard]] std::string Document() {
    return ReadContractFile("document_v1.json");
}

[[nodiscard]] std::string TextFieldDocument() {
    return ReadContractFile("golden_v2.json");
}

[[nodiscard]] std::optional<UiFailureCode> Rejected(const std::string& text) {
    auto parsed = UiDocumentCodec::Parse(text, "text-field-test");
    return parsed ? std::optional<UiFailureCode>{} : std::optional<UiFailureCode>{parsed.error().code};
}

// The canonical golden: two-space indentation, one trailing newline, a fixed point of Parse -> Serialize and the
// output for the source document. When master froze its output and it is not the canonical file itself, the two hold
// the same JSON values and master's reads back to the golden: they differ only in exponent text (master's nlohmann
// wrote 1e+300 and 2.5e-07, the JSON Module writes the shortest round-trip text, 1e300 and 2.5e-7; J-5).
void CheckGolden(const std::string_view source, const std::string_view canonical, const std::string_view master = {}) {
    const std::string golden = ReadContractFile(canonical);
    REQUIRE(golden.size() > 1U);
    CHECK(golden.back() == '\n');
    CHECK_FALSE(golden.ends_with("\n\n"));

    CHECK(SerializeParsed(ReadContractFile(source)) == golden);
    CHECK(SerializeParsed(golden) == golden);
    if (!master.empty()) {
        const std::string frozen = ReadContractFile(master);
        CheckJsonValuesEqual(golden, frozen);
        CHECK_MESSAGE(SerializeParsed(frozen) == golden, "master's frozen output reads back to the same document");
    }
}

} // namespace

TEST_CASE("ui_contract: Parse reads UTF-8 and converts sRGB colours to linear") {
    const UiDocument document = ParseOrFail(Document(), "memory://test-ui");
    CHECK(document.version == 1U);
    REQUIRE(document.canvases.size() == 1U);
    CHECK(document.canvases[0].children.size() == 5U);
    CHECK(document.colors.at("gray").red == doctest::Approx(0.21586F).epsilon(0.0001));
    CHECK(document.colors.at("gray").alpha == 1.0F);
    CHECK(document.canvases[0].children[0].children[0].text.literal == "ゲームスタート");
}

TEST_CASE("ui_contract: Serialize is deterministic, indented, UTF-8 and in master's field order") {
    const UiDocument document = ParseOrFail(Document());
    const std::string first = SerializeOrFail(document);
    const std::string second = SerializeOrFail(document);
    CHECK(first == second);
    CHECK(first.ends_with("\n"));
    CHECK_FALSE(first.ends_with("\n\n"));
    CHECK(first.find("ゲームスタート") != std::string::npos);
    CHECK(first.find("#808080FF") != std::string::npos);
    CHECK(first.starts_with("{\n"
                            "  \"schema\": \"gyo.ui\",\n"
                            "  \"version\": 1,\n"
                            "  \"design_canvas\": {\n"
                            "    \"size\": [\n"
                            "      100.0,\n"
                            "      100.0\n"
                            "    ],\n"
                            "    \"scale_mode\": \"fit\"\n"
                            "  },\n"
                            "  \"fonts\": {\n"
                            "    \"ui\": \"test.font\"\n"
                            "  },\n"
                            "  \"default_font\": \"ui\",\n"
                            "  \"colors\": {\n"));

    const UiDocument roundTrip = ParseOrFail(first);
    CHECK(roundTrip.canvases[0].focusOrder.size() == 3U);
}

TEST_CASE("ui_contract: unknown properties are rejected; a focus order need not list every element") {
    const std::string unknown = Replace(Document(), "\"version\": 1", "\"version\": 1, \"mystery\": true");
    auto unknownResult = UiDocumentCodec::Parse(unknown, "unknown.json");
    REQUIRE_FALSE(unknownResult);
    CHECK(unknownResult.error().code == UiFailureCode::ValidationFailed);
    CHECK(unknownResult.error().source == "unknown.json");
    CHECK(unknownResult.error().jsonPointer == "/mystery");

    // A focus order may leave an interactive element out (the keyboard passes it); what it names must be one.
    const std::string partial = Replace(Document(), R"(["button_one", "button_two", "gamma_slider"])",
                                        R"(["button_one", "button_two"])");
    CHECK_MESSAGE(!Rejected(partial).has_value(), "[ui-focus-order-partial]");
    for (const char* named : {R"(["button_one", "button_two", "outcome"])", R"(["button_one", "button_two", "nowhere"])"}) {
        auto namedResult = UiDocumentCodec::Parse(Replace(Document(), R"(["button_one", "button_two", "gamma_slider"])", named));
        REQUIRE_FALSE_MESSAGE(namedResult, "[ui-focus-order-names-interactive] " << named);
        CHECK(namedResult.error().code == UiFailureCode::ValidationFailed);
        CHECK(namedResult.error().jsonPointer == "/canvases/0/focus_order");
    }
}

// A binding's preview is the editor's sample: it may be left out. Written, it is checked as before; the writer writes
// it only when there is one.
TEST_CASE("ui_contract: a binding without a preview reads, writes without one, and is left out of the preview") {
    const std::string text = Replace(Document(), R"({ "id": "gamma", "type": "number", "preview": 1.0 })",
                                     R"({ "id": "gamma", "type": "number" })");
    auto parsed = UiDocumentCodec::Parse(text);
    REQUIRE_MESSAGE(parsed, "[ui-preview-optional] " << (parsed ? std::string() : parsed.error().message));
    const UiDocument document = std::move(parsed).value();
    CHECK_MESSAGE(!document.bindings[0].preview.has_value(), "[ui-preview-optional]");
    REQUIRE(document.bindings[1].preview.has_value());
    auto serialized = UiDocumentCodec::Serialize(document);
    REQUIRE(serialized);
    CHECK_MESSAGE(serialized.value().find(R"("id": "gamma",)") != std::string::npos, serialized.value());
    const UiDocument again = ParseOrFail(serialized.value());
    CHECK_MESSAGE(!again.bindings[0].preview.has_value(), "[ui-preview-written-when-there]");
    REQUIRE_MESSAGE(again.bindings[1].preview.has_value(), "[ui-preview-written-when-there] a preview there is written");
    CHECK(std::get<std::string>(*again.bindings[1].preview) == "win");
    // Written, it is still checked.
    CHECK(Rejected(Replace(Document(), R"("preview": 1.0)", R"("preview": "one")")) == UiFailureCode::ValidationFailed);

    // The editor's preview leaving the element out is checked where a document is shown (RuntimeTests.cpp, "an
    // editor's preview leaves out ...").
}

TEST_CASE("ui_contract: an interactive list template child is rejected") {
    UiDocument document = ParseOrFail(Document());
    UiElement& list = document.canvases[0].children[3];
    list.itemTemplate[0].type = UiElementType::Button;
    list.itemTemplate[0].action = "one";
    list.itemTemplate[0].background = {.normal = UiColorSource{.color = "normal"}, .focused = UiColorSource{.color = "focused"},
                                       .pressed = UiColorSource{.color = "pressed"}, .hovered = {}};
    auto validation = UiDocumentCodec::Validate(document);
    REQUIRE_FALSE(validation);
    CHECK(validation.error().code == UiFailureCode::ValidationFailed);
    CHECK(validation.error().jsonPointer == "/canvases/0/children/3/template/0");
    CHECK(validation.error().message.find("forbidden") != std::string::npos);
}

TEST_CASE("ui_contract: slider bindings are typed") {
    UiDocument document = ParseOrFail(Document());
    document.canvases[0].children[2].binding = "rooms";
    auto validation = UiDocumentCodec::Validate(document);
    REQUIRE_FALSE(validation);
    CHECK(validation.error().code == UiFailureCode::BindingTypeMismatch);
    CHECK(validation.error().jsonPointer == "/canvases/0/children/2/binding");
}

TEST_CASE("ui_contract: the sRGB hex codec keeps alpha linear and writes uppercase") {
    auto decoded = DecodeSrgbHexColor("#ff800080");
    REQUIRE(decoded);
    CHECK(decoded.value().red == 1.0F);
    CHECK(decoded.value().green == doctest::Approx(0.21586F).epsilon(0.0001));
    CHECK(decoded.value().alpha == 128.0F / 255.0F);
    CHECK(EncodeSrgbHexColor(decoded.value()) == "#FF800080");

    for (const std::string_view bad : {"", "#", "ff8000", "#ff80", "#ff800", "#ff8000801", "#gg8000", "#ff80008z",
                                       "x#ff8000"}) {
        CAPTURE(bad);
        auto failed = DecodeSrgbHexColor(bad, "colors.json", "/colors/bad");
        REQUIRE_FALSE(failed);
        CHECK(failed.error().code == UiFailureCode::ValidationFailed);
        CHECK(failed.error().source == "colors.json");
        CHECK(failed.error().jsonPointer == "/colors/bad");
    }
}

TEST_CASE("ui_contract: an unsupported schema or version is rejected") {
    auto schemaResult = UiDocumentCodec::Parse(Replace(Document(), R"("schema": "gyo.ui")", R"("schema": "other.ui")"));
    REQUIRE_FALSE(schemaResult);
    CHECK(schemaResult.error().code == UiFailureCode::UnsupportedSchema);
    CHECK(schemaResult.error().jsonPointer == "/schema");

    // Versions 2 to 11 are supported; 0, 12 and -1 are not.
    for (const char* unsupported : {"\"version\": 0", "\"version\": 12", "\"version\": -1"}) {
        CAPTURE(unsupported);
        auto versionResult = UiDocumentCodec::Parse(Replace(Document(), "\"version\": 1", unsupported));
        REQUIRE_FALSE(versionResult);
        CHECK(versionResult.error().code == UiFailureCode::UnsupportedVersion);
        CHECK(versionResult.error().jsonPointer == "/version");
    }
    CHECK(UiDocumentCodec::Parse(Replace(Document(), "\"version\": 1", "\"version\": 2")).has_value());
    CHECK(UiDocumentCodec::Parse(Replace(Document(), "\"version\": 1", "\"version\": 3")).has_value());
    CHECK(UiDocumentCodec::Parse(Replace(Document(), "\"version\": 1", "\"version\": 4")).has_value());
    CHECK(UiDocumentCodec::Parse(Replace(Document(), "\"version\": 1", "\"version\": 5")).has_value());
    CHECK(UiDocumentCodec::Parse(Replace(Document(), "\"version\": 1", "\"version\": 6")).has_value());
    CHECK(UiDocumentCodec::Parse(Replace(Document(), "\"version\": 1", "\"version\": 7")).has_value());
    CHECK(UiDocumentCodec::Parse(Replace(Document(), "\"version\": 1", "\"version\": 8")).has_value());
    CHECK(UiDocumentCodec::Parse(Replace(Document(), "\"version\": 1", "\"version\": 9")).has_value());
    CHECK(UiDocumentCodec::Parse(Replace(Document(), "\"version\": 1", "\"version\": 10")).has_value());
    CHECK(UiDocumentCodec::Parse(Replace(Document(), "\"version\": 1", "\"version\": 11")).has_value());
}

TEST_CASE("ui_contract: duplicate public ids are rejected") {
    UiDocument document = ParseOrFail(Document());
    const auto expectDuplicate = [&document](const std::string_view pointer) {
        auto validation = UiDocumentCodec::Validate(document);
        REQUIRE_FALSE(validation);
        CHECK(validation.error().code == UiFailureCode::ValidationFailed);
        CHECK(validation.error().jsonPointer == pointer);
    };

    SUBCASE("action") {
        document.actions.push_back(document.actions.front());
        expectDuplicate("/actions/4/id");
    }
    SUBCASE("binding") {
        document.bindings.push_back(document.bindings.front());
        expectDuplicate("/bindings/3/id");
    }
    SUBCASE("canvas") {
        document.canvases.push_back(document.canvases.front());
        expectDuplicate("/canvases/1/id");
    }
    SUBCASE("element") {
        document.canvases[0].children.push_back(document.canvases[0].children[1]);
        expectDuplicate("/canvases/0/children/5/id");
    }
}

TEST_CASE("ui_contract: action and binding ids share one namespace") {
    SUBCASE("in-memory validation reports the conflicting binding id") {
        UiDocument document = ParseOrFail(Document());
        document.bindings[0].id = document.actions[3].id;
        auto validation = UiDocumentCodec::Validate(document);
        REQUIRE_FALSE(validation);
        CHECK(validation.error().code == UiFailureCode::ValidationFailed);
        CHECK(validation.error().jsonPointer == "/bindings/0/id");
        CHECK(validation.error().message.find("globally unique") != std::string::npos);
    }
    SUBCASE("JSON parsing applies the same validation rule") {
        const std::string collision = Replace(Document(), R"("id": "gamma")", R"("id": "set_gamma")");
        auto parsed = UiDocumentCodec::Parse(collision, "collision.json");
        REQUIRE_FALSE(parsed);
        CHECK(parsed.error().code == UiFailureCode::ValidationFailed);
        CHECK(parsed.error().source == "collision.json");
        CHECK(parsed.error().jsonPointer == "/bindings/0/id");
    }
}

TEST_CASE("ui_contract: references and list item fields are typed") {
    UiDocument document = ParseOrFail(Document());

    SUBCASE("a selection needs an enum or boolean binding") {
        document.canvases[0].children[4].text.selection.id = "gamma";
        auto validation = UiDocumentCodec::Validate(document);
        REQUIRE_FALSE(validation);
        CHECK(validation.error().code == UiFailureCode::BindingTypeMismatch);
        CHECK(validation.error().jsonPointer == "/canvases/0/children/4/text/binding");
    }
    SUBCASE("list preview item fields are exact") {
        std::get<UiList>(*document.bindings[2].preview).items[0].fields.erase("kills");
        auto validation = UiDocumentCodec::Validate(document);
        REQUIRE_FALSE(validation);
        CHECK(validation.error().code == UiFailureCode::ValidationFailed);
        CHECK(validation.error().jsonPointer == "/bindings/2/preview/0");
        CHECK(validation.error().message.find("fields") != std::string::npos);
    }
}

TEST_CASE("ui_contract: fixed_step_list item_step must be finite in float") {
    SUBCASE("non-finite values set in memory are rejected with their location") {
        for (const float bad : {std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity(),
                                -std::numeric_limits<float>::infinity()}) {
            for (int axis = 0; axis < 2; ++axis) {
                UiDocument document = ParseOrFail(Document());
                UiElement* list = FindElementById(document.canvases[0].children, "room_list");
                REQUIRE(list != nullptr);
                (axis == 0 ? list->itemStep.x : list->itemStep.y) = bad;
                const auto validation = UiDocumentCodec::Validate(document);
                REQUIRE_FALSE(validation);
                CHECK(validation.error().code == UiFailureCode::ValidationFailed);
                CHECK(validation.error().jsonPointer == "/canvases/0/children/3/item_step");
            }
        }
    }
    SUBCASE("a finite JSON number beyond the float range is rejected") {
        for (const char* beyond : {"[0, 1e39]", "[-1e39, 0]", "[0, 3.4028236e38]"}) {
            CAPTURE(beyond);
            const auto parsed = UiDocumentCodec::Parse(
                Replace(Document(), "\"item_step\": [0, 9]", std::string("\"item_step\": ") + beyond));
            REQUIRE_FALSE(parsed);
            CHECK(parsed.error().code == UiFailureCode::ValidationFailed);
            CHECK(parsed.error().jsonPointer == "/canvases/0/children/3/item_step");
        }
    }
    SUBCASE("the largest finite float is still accepted, also from a double that rounds to it") {
        for (const char* largest : {"[0, 3.4028234663852886e38]", "[0, 3.4028235e38]"}) {
            CAPTURE(largest);
            const UiDocument document =
                ParseOrFail(Replace(Document(), "\"item_step\": [0, 9]", std::string("\"item_step\": ") + largest));
            CHECK(document.canvases[0].children[3].itemStep.y == std::numeric_limits<float>::max());
        }
    }
}

TEST_CASE("ui_contract: compose rejects unknown, unused and malformed formats") {
    UiDocument document = ParseOrFail(Document());
    UiTextSource& source = document.canvases[0].children[3].itemTemplate[0].text;
    const std::string at = "/canvases/0/children/3/template/0/text";
    const auto expectInvalid = [&document](const std::string& pointer) {
        auto validation = UiDocumentCodec::Validate(document);
        REQUIRE_FALSE(validation);
        CHECK(validation.error().code == UiFailureCode::ValidationFailed);
        CHECK(validation.error().jsonPointer == pointer);
    };

    SUBCASE("unknown") {
        source.composeFormat = "{missing}";
        expectInvalid(at + "/format");
    }
    SUBCASE("invalid name") {
        source.placeholders.emplace("9lives", source.placeholders.at("name"));
        source.composeFormat = "{name} {kills} {9lives}";
        expectInvalid(at + "/format");
    }
    SUBCASE("unused") {
        source.placeholders.emplace("unused", source.placeholders.at("name"));
        expectInvalid(at + "/placeholders");
    }
    SUBCASE("unclosed") {
        source.composeFormat = "{name";
        expectInvalid(at + "/format");
    }
    SUBCASE("unmatched closing brace") {
        source.composeFormat = "{name}} {kills}";
        expectInvalid(at + "/format");
    }
    SUBCASE("escaped braces are text") {
        source.composeFormat = "{{{name}}} {kills}";
        CHECK(UiDocumentCodec::Validate(document));
    }
}

TEST_CASE("ui_contract: the golden of master's test document (v1, UTF-8) is master's output byte for byte") {
    CheckGolden("document_v1.json", "document_v1_master_canonical.json");
}

TEST_CASE("ui_contract: the golden of master's synthetic document (v1)") {
    CheckGolden("golden_v1.json", "golden_v1_canonical.json", "golden_v1_master_canonical.json");

    // Spot checks of what the golden pins (the full comparisons above are authoritative).
    const std::string serialized = SerializeParsed(ReadContractFile("golden_v1.json"));
    CHECK(serialized.find(R"("schema": "gyo.ui")") != std::string::npos);
    CHECK(serialized.find(R"("version": 1,)") != std::string::npos);
    CHECK_MESSAGE(serialized.find("0.10000000149011612") != std::string::npos, "0.1 after the float round trip");
    CHECK(serialized.find(R"("#A1B2C3D4")") != std::string::npos);
    CHECK_MESSAGE(serialized.find(R"("#102030FF")") != std::string::npos, "#RRGGBB gains FF");
    CHECK_MESSAGE(serialized.find(R"("preview": -3)") != std::string::npos, "an integer preview stays an integer");
}

TEST_CASE("ui_contract: the golden of master's text field document (v2)") {
    CheckGolden("golden_v2.json", "golden_v2_canonical.json");
}

TEST_CASE("ui_contract: sRGB hex colours round-trip every byte") {
    for (unsigned byte = 0; byte < 256U; ++byte) {
        CAPTURE(byte);
        std::array<char, 10> lower{};
        std::array<char, 10> upper{};
        std::snprintf(lower.data(), lower.size(), "#%02x%02x%02x%02x", byte, byte, byte, byte);
        std::snprintf(upper.data(), upper.size(), "#%02X%02X%02X%02X", byte, byte, byte, byte);
        auto decoded = DecodeSrgbHexColor(lower.data());
        REQUIRE(decoded);
        CHECK(EncodeSrgbHexColor(decoded.value()) == upper.data());
        // #RRGGBB defaults alpha to FF.
        auto opaque = DecodeSrgbHexColor(std::string_view(upper.data(), 7));
        REQUIRE(opaque);
        CHECK(EncodeSrgbHexColor(opaque.value()) == std::string(upper.data(), 7) + "FF");
    }

    // Decoded binary32 patterns. The linear segment and alpha are exact constants captured on master 43bccad;
    // everything that goes through std::pow is compared at run time with the decode frozen from master, because
    // libm pow may round differently across platforms.
    struct DecodedBits final {
        unsigned byte;
        std::uint32_t rgb;
        std::uint32_t alpha;
    };
    constexpr std::array<DecodedBits, 4> kDecoded{{
        {0U, 0x00000000U, 0x00000000U},
        {1U, 0x399F22B4U, 0x3B808081U},
        {10U, 0x3B46EB61U, 0x3D20A0A1U},
        {255U, 0x3F800000U, 0x3F800000U},
    }};
    for (const DecodedBits& expected : kDecoded) {
        CAPTURE(expected.byte);
        std::array<char, 10> hex{};
        std::snprintf(hex.data(), hex.size(), "#%02X%02X%02X%02X", expected.byte, expected.byte, expected.byte,
                      expected.byte);
        auto decoded = DecodeSrgbHexColor(hex.data());
        REQUIRE(decoded);
        CHECK(std::bit_cast<std::uint32_t>(decoded.value().red) == expected.rgb);
        CHECK(std::bit_cast<std::uint32_t>(decoded.value().green) == expected.rgb);
        CHECK(std::bit_cast<std::uint32_t>(decoded.value().blue) == expected.rgb);
        CHECK(std::bit_cast<std::uint32_t>(decoded.value().alpha) == expected.alpha);
    }

    for (unsigned byte = 0; byte < 256U; ++byte) {
        CAPTURE(byte);
        const float scaled = static_cast<float>(byte + gByteOffset) * (1.0F / 255.0F);
        const float expected = LegacySrgbToLinear(scaled);
        std::array<char, 10> hex{};
        std::snprintf(hex.data(), hex.size(), "#%02X%02X%02X%02X", byte, byte, byte, byte);
        auto decoded = DecodeSrgbHexColor(hex.data());
        REQUIRE(decoded);
        CHECK(std::bit_cast<std::uint32_t>(decoded.value().red) == std::bit_cast<std::uint32_t>(expected));
        CHECK(std::bit_cast<std::uint32_t>(decoded.value().alpha) == std::bit_cast<std::uint32_t>(scaled));
    }
}

TEST_CASE("ui_contract: Parse maps array positions to fields") {
    const UiDocument document = ParseOrFail(ReadContractFile("golden_v1.json"));

    // design_canvas.size [x, y]
    CHECK(document.designCanvas.size.x == 333.3F);
    CHECK(document.designCanvas.size.y == 187.5F);

    const UiCanvas& canvas = document.canvases.at(0);
    const UiElement& frame = FindChild(canvas.children, "frame");

    // source_uv [x, y, width, height]
    const UiElement& iconUv = FindChild(frame.children, "icon_uv");
    CHECK(iconUv.sourceUv.x == 0.125F);
    CHECK(iconUv.sourceUv.y == 0.25F);
    CHECK(iconUv.sourceUv.width == 0.5F);
    CHECK(iconUv.sourceUv.height == 0.75F);

    // Omitted source_uv keeps the full texture.
    const UiElement& iconFull = FindChild(frame.children, "icon_full");
    CHECK(iconFull.sourceUv.x == 0.0F);
    CHECK(iconFull.sourceUv.y == 0.0F);
    CHECK(iconFull.sourceUv.width == 1.0F);
    CHECK(iconFull.sourceUv.height == 1.0F);

    // rect.* [x, y]
    CHECK(iconUv.rect.anchorMin.x == 0.25F);
    CHECK(iconUv.rect.anchorMin.y == 0.125F);
    CHECK(iconUv.rect.anchorMax.x == 0.25F);
    CHECK(iconUv.rect.anchorMax.y == 0.125F);
    CHECK(iconUv.rect.pivot.x == 0.3F);
    CHECK(iconUv.rect.pivot.y == 0.7F);
    CHECK(iconUv.rect.position.x == 0.1F);
    CHECK(iconUv.rect.position.y == -0.2F);
    CHECK(iconUv.rect.sizeDelta.x == 48.0F);
    CHECK(iconUv.rect.sizeDelta.y == 32.0F);

    CHECK(iconFull.rect.anchorMin.x == 0.75F);
    CHECK(iconFull.rect.anchorMin.y == 0.5F);
    CHECK(iconFull.rect.anchorMax.x == 1.0F);
    CHECK(iconFull.rect.anchorMax.y == 0.75F);
    CHECK(iconFull.rect.pivot.x == 1.0F);
    CHECK(iconFull.rect.pivot.y == 0.0F);
    CHECK(iconFull.rect.position.x == -3.3F);
    CHECK(iconFull.rect.position.y == 4.4F);

    const UiElement& slider = FindChild(canvas.children, "volume_slider");
    CHECK(slider.rect.anchorMin.x == 0.1F);
    CHECK(slider.rect.anchorMin.y == 0.6F);
    CHECK(slider.rect.anchorMax.x == 0.9F);
    CHECK(slider.rect.anchorMax.y == 0.6F);
    CHECK(slider.rect.position.y == 0.3F);
    CHECK(slider.rect.sizeDelta.y == 22.2F);

    const UiElement& farAway = FindChild(canvas.children, "far_away");
    CHECK(farAway.rect.position.x == 1.0e30F);
    CHECK(farAway.rect.position.y == -2.5e-30F);
    CHECK(farAway.rect.sizeDelta.x == 1.0e-30F);
    CHECK(farAway.rect.sizeDelta.y == 3.0e20F);

    // item_step [x, y]
    const UiElement& list = FindChild(canvas.children, "entries_list");
    CHECK(list.itemStep.x == 0.5F);
    CHECK(list.itemStep.y == 10.1F);
    CHECK(list.rect.position.x == 20.2F);
    CHECK(list.rect.position.y == 30.3F);
    CHECK(list.rect.sizeDelta.x == 90.9F);
    CHECK(list.rect.sizeDelta.y == 8.8F);
}

TEST_CASE("ui_contract: version 2 reads, validates and writes text_field") {
    const UiDocument parsed = ParseOrFail(TextFieldDocument(), "text-field-test");
    CHECK(parsed.version == 2U);
    const std::string serialized = SerializeOrFail(parsed);
    const UiDocument reparsed = ParseOrFail(serialized, "round-trip");
    const UiElement& field = reparsed.canvases[0].children[0];
    CHECK(reparsed.version == 2U);
    CHECK(field.type == UiElementType::TextField);
    CHECK(field.binding == "address");
    CHECK(field.action == "submit_address");
    CHECK(field.maxLength == 8U);
    CHECK(field.placeholder == "host:port");
    CHECK(field.placeholderColor == UiColorSource{.color = "gray"});
    CHECK_MESSAGE(field.textStyle.verticalAlign == UiVerticalAlign::Center, "a text field is centred by default");
    CHECK(field.textStyle.horizontalAlign == UiHorizontalAlign::Left);
    CHECK(field.background.pressed == UiColorSource{.color = "editing"});
    CHECK(reparsed.actions[0].payload == UiActionPayloadType::String);
    CHECK_MESSAGE(SerializeOrFail(reparsed) == serialized, "the canonical form is stable");

    // The omitted background states default in turn: focused to normal, pressed to focused.
    const UiElement& go = reparsed.canvases[0].children[1];
    CHECK(go.background.normal == UiColorSource{.color = "normal"});
    CHECK(go.background.focused == UiColorSource{.color = "normal"});
    CHECK(go.background.pressed == UiColorSource{.color = "normal"});
    CHECK(go.textStyle.horizontalAlign == UiHorizontalAlign::Center);
    CHECK(go.textStyle.verticalAlign == UiVerticalAlign::Center);
    CHECK(go.textStyle.pointSize == 16.0F);
}

TEST_CASE("ui_contract: version 3 reads, validates and writes text_overflow as it was written") {
    const std::string version3 = Replace(Replace(ReadContractFile("document_v1.json"), "\"version\": 1", "\"version\": 3"),
                                         R"("point_size": 7,)", R"("point_size": 7, "text_overflow": "ellipsis",)");
    const UiDocument parsed = ParseOrFail(version3, "text-overflow-test");
    CHECK(parsed.version == 3U);
    const UiElement& row = parsed.canvases[0].children[3].itemTemplate[0];
    CHECK(row.textStyle.overflow == UiTextOverflow::Ellipsis);
    CHECK_MESSAGE(!parsed.canvases[0].children[4].textStyle.overflow, "not written: none (clip when drawn)");
    const std::string serialized = SerializeOrFail(parsed);
    const std::size_t written = serialized.find(R"("text_overflow": "ellipsis")");
    CHECK_MESSAGE(written != std::string::npos, "[ui-overflow-written]");
    CHECK_MESSAGE(serialized.find(R"("text_overflow")") == written, "[ui-overflow-unwritten]");
    CHECK_MESSAGE(serialized.find("text_overflow", written + 2) == std::string::npos, "[ui-overflow-unwritten]");
    const UiDocument reparsed = ParseOrFail(serialized, "round-trip");
    CHECK(reparsed.canvases[0].children[3].itemTemplate[0].textStyle.overflow == UiTextOverflow::Ellipsis);
    CHECK_MESSAGE(SerializeOrFail(reparsed) == serialized, "the canonical form is stable");

    // clip written is kept, so the document is written as it was read.
    const UiDocument clipped =
        ParseOrFail(Replace(version3, R"("text_overflow": "ellipsis")", R"("text_overflow": "clip")"), "clip");
    CHECK(clipped.canvases[0].children[3].itemTemplate[0].textStyle.overflow == UiTextOverflow::Clip);
    CHECK_MESSAGE(SerializeOrFail(clipped).find(R"("text_overflow": "clip")") != std::string::npos,
                  "[ui-overflow-written]");

    // Version 2 has no text_overflow, whatever its value: a version error at the element.
    for (const char* value : {"ellipsis", "clip"}) {
        INFO(value);
        auto version2 = UiDocumentCodec::Parse(
            Replace(Replace(version3, "\"version\": 3", "\"version\": 2"), R"("text_overflow": "ellipsis")",
                    std::string(R"("text_overflow": ")") + value + "\""));
        REQUIRE_FALSE_MESSAGE(version2, "[ui-overflow-version] version 2 read text_overflow");
        CHECK_MESSAGE(version2.error().code == UiFailureCode::UnsupportedVersion, "[ui-overflow-version]");
        CHECK(version2.error().jsonPointer == "/canvases/0/children/3/template/0/text_overflow");
    }
}

TEST_CASE("ui_contract: the golden of version 4 (line_break, visible, position sources, fit_content, size limits)") {
    CheckGolden("golden_v4.json", "golden_v4_canonical.json");

    const UiDocument parsed = ParseOrFail(ReadContractFile("golden_v4.json"), "golden_v4");
    CHECK(parsed.version == 4U);
    const UiElement& name = parsed.canvases[0].children[0].itemTemplate[0];
    REQUIRE(name.rect.positionSources[0].has_value());
    CHECK(name.rect.positionSources[0]->kind == UiValueReferenceKind::ItemField);
    CHECK(name.rect.positionSources[0]->id == "x");
    CHECK_FALSE(name.rect.positionSources[1].has_value());
    CHECK(name.rect.position.y == 2.0F);
    CHECK(name.rect.maxSize[0] == 50.0F);
    CHECK_FALSE(name.rect.maxSize[1].has_value());
    REQUIRE(name.visible.has_value());
    CHECK(name.visible->kind == UiValueReferenceKind::ItemField);
    CHECK(name.textStyle.lineBreak == UiLineBreak::NoWrap);
    const UiElement& close = parsed.canvases[0].children[1];
    CHECK(close.rect.positionSources[1]->id == "row.y");
    CHECK(close.textStyle.lineBreak == UiLineBreak::WordBoundary);
    CHECK_FALSE(close.visible.has_value());
    const UiElement& tooltip = parsed.canvases[0].children[2];
    REQUIRE(tooltip.rect.fitContent.has_value());
    CHECK((*tooltip.rect.fitContent)[0]);
    CHECK((*tooltip.rect.fitContent)[1]);
    CHECK(tooltip.rect.minSize[0] == 40.0F);
    CHECK(tooltip.rect.maxSize[0] == 120.0F);
    CHECK(tooltip.rect.maxSize[1] == 60.0F);
    CHECK(tooltip.visible->id == "tooltip.open");
    CHECK_FALSE(tooltip.children[0].rect.fitContent.has_value());
    CHECK(tooltip.children[0].rect.minSize[1] == 8.0F);
}

TEST_CASE("ui_contract: version 4 writes line_break, fit_content and the limits only when written") {
    const std::string canonical = ReadContractFile("golden_v4_canonical.json");
    // Not written: not written back (no_wrap and not sized by content are what a reader gives).
    const std::string unwritten = SerializeParsed(Replace(Replace(canonical, R"(,
              "line_break": "no_wrap")", ""), R"(,
            "fit_content": [
              true,
              true
            ])", ""));
    CHECK_MESSAGE(unwritten.find(R"("line_break": "no_wrap")") == std::string::npos, "[ui-line-break-unwritten]");
    CHECK_MESSAGE(unwritten.find("fit_content") == std::string::npos, "[ui-fit-unwritten]");
    // Written no_wrap is kept, as text_overflow clip is.
    CHECK_MESSAGE(canonical.find(R"("line_break": "no_wrap")") != std::string::npos, "[ui-line-break-written]");
    // One axis sized by its content is written with the other false.
    const UiDocument oneAxis = ParseOrFail(Replace(canonical, R"("fit_content": [
              true,
              true
            ])", R"("fit_content": [false, true])"), "one-axis");
    CHECK_FALSE((*oneAxis.canvases[0].children[2].rect.fitContent)[0]);
    CHECK(SerializeOrFail(oneAxis).find("\"fit_content\": [\n              false,\n              true\n            ]") !=
          std::string::npos);
    // Written with neither axis is written back as read, as written no_wrap is.
    const std::string neither = SerializeParsed(Replace(canonical, R"("fit_content": [
              true,
              true
            ])", R"("fit_content": [false, false])"));
    CHECK_MESSAGE(neither.find("\"fit_content\": [\n              false,\n              false\n            ]") !=
                      std::string::npos,
                  "[ui-fit-written]");
}

TEST_CASE("ui_contract: a version 4 member in a document of version 3 is a version error at the member") {
    const std::string document = Replace(ReadContractFile("golden_v4.json"), "\"version\": 4", "\"version\": 3");
    struct Member final {
        const char* name;
        const char* from;
        const char* to;
        const char* pointer;
    };
    // Each document keeps one version 4 member and drops the others, so the failure is that member's.
    const std::string bare = Replace(Replace(Replace(Replace(Replace(Replace(Replace(Replace(Replace(
        document,
        R"("position": [{ "item_field": "x" }, 2], "size_delta": [60, 16], "max_width": 50 },)", R"("position": [0, 2], "size_delta": [60, 16] },)"),
        R"("visible": { "item_field": "used" },)", ""),
        R"(,
              "line_break": "no_wrap")", ""),
        R"("position": [0, { "binding": "row.y" }])", R"("position": [0, 0])"),
        R"("line_break": "word_boundary",
          "action")", R"("action")"),
        R"("position": [{ "binding": "tooltip.x" }, 30], "fit_content": [true, true], "min_width": 40, "max_width": 120, "max_height": 60 },)",
        R"("position": [0, 30], "size_delta": [100, 50] },)"),
        R"("visible": { "binding": "tooltip.open" },)", ""),
        R"("size_delta": [-8, -8], "min_height": 8 },)", R"("size_delta": [-8, -8] },)"),
        R"(,
              "line_break": "word_boundary")", "");
    REQUIRE_MESSAGE(UiDocumentCodec::Parse(bare, "bare"), "version 3 without the version 4 members reads");
    for (const Member& member : std::initializer_list<Member>{
             {"position source", R"("position": [0, 30], "size_delta": [100, 50] },)",
              R"("position": [{ "binding": "tooltip.x" }, 30], "size_delta": [100, 50] },)",
              "/canvases/0/children/2/rect/position/0"},
             {"fit_content", R"("position": [0, 30], "size_delta": [100, 50] },)",
              R"("position": [0, 30], "fit_content": [true, false] },)", "/canvases/0/children/2/rect/fit_content"},
             {"fit_content of neither axis", R"("position": [0, 30], "size_delta": [100, 50] },)",
              R"("position": [0, 30], "size_delta": [100, 50], "fit_content": [false, false] },)",
              "/canvases/0/children/2/rect/fit_content"},
             {"min_width", R"("position": [0, 30], "size_delta": [100, 50] },)",
              R"("position": [0, 30], "size_delta": [100, 50], "min_width": 1 },)", "/canvases/0/children/2/rect/min_width"},
             {"max_height", R"("position": [0, 30], "size_delta": [100, 50] },)",
              R"("position": [0, 30], "size_delta": [100, 50], "max_height": 1 },)", "/canvases/0/children/2/rect/max_height"},
             {"visible", R"("color": { "color": "panel" },)", R"("visible": { "binding": "tooltip.open" }, "color": { "color": "panel" },)",
              "/canvases/0/children/2/visible"},
             {"line_break", R"("action": "close")", R"("line_break": "no_wrap", "action": "close")",
              "/canvases/0/children/1/line_break"}}) {
        INFO(member.name);
        auto parsed = UiDocumentCodec::Parse(Replace(bare, member.from, member.to), "v3");
        REQUIRE_FALSE_MESSAGE(parsed, "[ui-v4-version] version 3 read a version 4 member");
        CHECK_MESSAGE(parsed.error().code == UiFailureCode::UnsupportedVersion, "[ui-v4-version]");
        CHECK(parsed.error().jsonPointer == member.pointer);
    }
}

TEST_CASE("ui_contract: the golden of version 5 (pickable)") {
    CheckGolden("golden_v5.json", "golden_v5_canonical.json");

    const UiDocument parsed = ParseOrFail(ReadContractFile("golden_v5.json"), "golden_v5");
    CHECK(parsed.version == 5U);
    const UiElement& list = parsed.canvases[0].children[0];
    CHECK_FALSE(list.pickable.has_value());
    REQUIRE(list.itemTemplate[0].pickable.has_value());
    CHECK(*list.itemTemplate[0].pickable);
    const UiElement& frame = parsed.canvases[0].children[1];
    REQUIRE(frame.pickable.has_value());
    CHECK_FALSE(*frame.pickable);
    CHECK_FALSE(frame.children[0].pickable.has_value());
}

TEST_CASE("ui_contract: pickable is written back only when written, needs version 5 and is a boolean") {
    const std::string canonical = ReadContractFile("golden_v5_canonical.json");
    // [ui-v5-pickable] not written: not written back; written true is kept (as written no_wrap is).
    const std::string unwritten = SerializeParsed(Replace(canonical, R"(,
          "pickable": false)", ""));
    CHECK_MESSAGE(unwritten.find(R"("pickable": false)") == std::string::npos, "[ui-v5-pickable]");
    CHECK_MESSAGE(unwritten.find(R"("pickable": true)") != std::string::npos, "[ui-v5-pickable]");

    // A version 4 document writing it, true or false, is a version error at the member.
    const std::string version4 = Replace(ReadContractFile("golden_v5.json"), "\"version\": 5", "\"version\": 4");
    const std::string withoutTrue = Replace(version4, R"("pickable": true,)", "");
    auto falseIn4 = UiDocumentCodec::Parse(withoutTrue, "v4");
    REQUIRE_FALSE_MESSAGE(falseIn4, "[ui-v5-pickable] version 4 read pickable");
    CHECK(falseIn4.error().code == UiFailureCode::UnsupportedVersion);
    CHECK(falseIn4.error().jsonPointer == "/canvases/0/children/1/pickable");
    auto trueIn4 = UiDocumentCodec::Parse(Replace(version4, R"("pickable": false,)", ""), "v4");
    REQUIRE_FALSE_MESSAGE(trueIn4, "[ui-v5-pickable] version 4 read pickable");
    CHECK(trueIn4.error().code == UiFailureCode::UnsupportedVersion);
    CHECK(trueIn4.error().jsonPointer == "/canvases/0/children/0/template/0/pickable");
    CHECK_MESSAGE(UiDocumentCodec::Parse(Replace(withoutTrue, R"("pickable": false,)", ""), "v4"),
                  "version 4 without pickable reads");

    // Not a boolean.
    auto number = UiDocumentCodec::Parse(Replace(ReadContractFile("golden_v5.json"), R"("pickable": false)",
                                                 R"("pickable": 0)"), "number");
    REQUIRE_FALSE(number);
    CHECK(number.error().code == UiFailureCode::ValidationFailed);
    CHECK(number.error().jsonPointer == "/canvases/0/children/1/pickable");
}

TEST_CASE("ui_contract: the golden of version 6 (the pointer's fields)") {
    CheckGolden("golden_v6.json", "golden_v6_canonical.json");

    const UiDocument parsed = ParseOrFail(ReadContractFile("golden_v6.json"), "golden_v6");
    CHECK(parsed.version == 6U);
    REQUIRE(parsed.canvases[0].hoverMovesFocus.has_value());
    CHECK(*parsed.canvases[0].hoverMovesFocus);
    const UiElement& start = parsed.canvases[0].children[0];
    REQUIRE(start.activateOn.has_value());
    CHECK(*start.activateOn == UiActivateOn::Press);
    CHECK(start.background.hovered == UiColorSource{.color = "hover"});
    const UiElement& quit = parsed.canvases[0].children[1];
    CHECK_FALSE(quit.activateOn.has_value());
    CHECK_FALSE(quit.background.hovered.has_value());

    // [ui-v6-written-back] written: written back; none of the three, none written back.
    const std::string canonical = ReadContractFile("golden_v6_canonical.json");
    const std::string written = SerializeParsed(ReadContractFile("golden_v6.json"));
    CHECK_MESSAGE(written.find(R"("activate_on": "press")") != std::string::npos, "[ui-v6-written-back]");
    CHECK_MESSAGE(written.find(R"("hovered": "hover")") != std::string::npos, "[ui-v6-written-back]");
    CHECK_MESSAGE(written.find(R"("hover_moves_focus": true)") != std::string::npos, "[ui-v6-written-back]");
    const std::string unwritten = SerializeParsed(Replace(Replace(Replace(canonical, R"(,
          "activate_on": "press")", ""), R"(,
            "hovered": "hover")", ""), R"(
      "hover_moves_focus": true,)", ""));
    CHECK_MESSAGE(unwritten.find("activate_on") == std::string::npos, "[ui-v6-written-back]");
    CHECK_MESSAGE(unwritten.find("hovered") == std::string::npos, "[ui-v6-written-back]");
    CHECK_MESSAGE(unwritten.find("hover_moves_focus") == std::string::npos, "[ui-v6-written-back]");
}

TEST_CASE("ui_contract: the golden of version 7 (the expand scale mode), which an older version does not take") {
    CheckGolden("golden_v7.json", "golden_v7_canonical.json");
    const std::string golden = ReadContractFile("golden_v7.json");
    const UiDocument parsed = ParseOrFail(golden, "golden_v7");
    CHECK(parsed.version == 7U);
    CHECK_MESSAGE(parsed.designCanvas.scaleMode == UiScaleMode::Expand, "[ui-v7-read]");
    CHECK_MESSAGE(SerializeOrFail(parsed).find(R"("scale_mode": "expand")") != std::string::npos, "[ui-v7-written-back]");

    // Version 7 takes fit too, written back as it is.
    const std::string fit = Replace(golden, R"("scale_mode": "expand")", R"("scale_mode": "fit")");
    CHECK_MESSAGE(ParseOrFail(fit).designCanvas.scaleMode == UiScaleMode::Fit, "[ui-v7-read]");
    CHECK_MESSAGE(SerializeParsed(fit).find(R"("scale_mode": "fit")") != std::string::npos, "[ui-v7-written-back]");

    auto older = UiDocumentCodec::Parse(Replace(golden, "\"version\": 7", "\"version\": 6"), "v6");
    REQUIRE_FALSE_MESSAGE(older, "[ui-v7-version] version 6 read expand");
    CHECK_MESSAGE(older.error().code == UiFailureCode::UnsupportedVersion, "[ui-v7-version]");
    CHECK(older.error().jsonPointer == "/design_canvas/scale_mode");
    CHECK(older.error().message == "the expand scale mode needs gyo.ui version 7");

    // A mode that does not exist: the message gives those that do.
    auto unknown = UiDocumentCodec::Parse(Replace(golden, R"("scale_mode": "expand")", R"("scale_mode": "fill")"), "fill");
    REQUIRE_FALSE_MESSAGE(unknown, "[ui-v7-unknown-mode]");
    CHECK(unknown.error().code == UiFailureCode::ValidationFailed);
    CHECK(unknown.error().jsonPointer == "/design_canvas/scale_mode");
    CHECK_MESSAGE(unknown.error().message == R"(scale_mode must be "fit" or "expand", not "fill")", "[ui-v7-unknown-mode]");
}

TEST_CASE("ui_contract: the pointer's fields need version 6, a known activate_on on a button, a known colour") {
    const std::string golden = ReadContractFile("golden_v6.json");
    struct Member final {
        std::string_view name;
        std::string_view text;
        std::string_view pointer;
    };
    const std::array<Member, 3> members{{
        {"hover_moves_focus", R"(
      "hover_moves_focus": true,)", "/canvases/0/hover_moves_focus"},
        {"activate_on", R"(
          "activate_on": "press",)", "/canvases/0/children/0/activate_on"},
        {"hovered", R"(, "hovered": "hover")", "/canvases/0/children/0/background/hovered"},
    }};
    // Version 5 without them reads; with any one of them it is a version error at the member.
    std::string bare = Replace(golden, "\"version\": 6", "\"version\": 5");
    for (const Member& member : members) bare = Replace(bare, member.text, "");
    REQUIRE_MESSAGE(UiDocumentCodec::Parse(bare, "v5"), "version 5 without the version 6 members reads");
    for (const Member& member : members) {
        INFO(member.name);
        std::string only = Replace(golden, "\"version\": 6", "\"version\": 5");
        for (const Member& other : members) {
            if (other.name != member.name) only = Replace(only, other.text, "");
        }
        auto parsed = UiDocumentCodec::Parse(only, "v5");
        REQUIRE_FALSE_MESSAGE(parsed, "[ui-v6-version] version 5 read a version 6 member");
        CHECK_MESSAGE(parsed.error().code == UiFailureCode::UnsupportedVersion, "[ui-v6-version]");
        CHECK_MESSAGE(parsed.error().jsonPointer == member.pointer, "[ui-v6-version]");
    }

    auto hold = UiDocumentCodec::Parse(Replace(golden, R"("activate_on": "press")", R"("activate_on": "hold")"), "hold");
    REQUIRE_FALSE_MESSAGE(hold, "[ui-v6-activate-on]");
    CHECK_MESSAGE(hold.error().code == UiFailureCode::ValidationFailed, "[ui-v6-activate-on]");
    CHECK(hold.error().jsonPointer == "/canvases/0/children/0/activate_on");

    const std::string panel = Replace(golden, R"(      "children": [
        {)", R"(      "children": [
        { "type": "panel", "id": "strip", "activate_on": "press", "color": { "color": "normal" } },
        {)");
    CHECK_MESSAGE(Rejected(panel).has_value(), "[ui-v6-activate-on] on a panel");
    auto onPanel = UiDocumentCodec::Parse(panel, "panel");
    REQUIRE_FALSE_MESSAGE(onPanel, "[ui-v6-activate-on] on a panel");
    CHECK(onPanel.error().jsonPointer == "/canvases/0/children/0/activate_on");

    auto unknown = UiDocumentCodec::Parse(Replace(golden, R"("hovered": "hover")", R"("hovered": "glow")"), "glow");
    REQUIRE_FALSE_MESSAGE(unknown, "[ui-v6-hovered-color]");
    CHECK_MESSAGE(unknown.error().code == UiFailureCode::MissingReference, "[ui-v6-hovered-color] as an unknown normal");
    CHECK(unknown.error().jsonPointer == "/canvases/0/children/0/background/hovered");
}

TEST_CASE("ui_contract: a text field outside its contract is rejected") {
    const std::string document = TextFieldDocument();
    const std::string version1 = Replace(document, "\"version\": 2", "\"version\": 1");

    auto stringPayload = UiDocumentCodec::Parse(version1);
    REQUIRE_FALSE(stringPayload);
    CHECK_MESSAGE(stringPayload.error().code == UiFailureCode::UnsupportedVersion,
                  "version 1 has no string payload");
    CHECK(stringPayload.error().jsonPointer == "/actions/0/payload");

    auto textField = UiDocumentCodec::Parse(Replace(version1, R"({ "id": "submit_address", "payload": "string" })",
                                                    R"({ "id": "submit_address", "payload": "none" })"));
    REQUIRE_FALSE(textField);
    CHECK_MESSAGE(textField.error().code == UiFailureCode::UnsupportedVersion,
                  "a text_field in version 1 is a version error before any type mismatch");
    CHECK(textField.error().jsonPointer == "/canvases/0/children/0/type");

    CHECK(Rejected(Replace(document, "\"max_length\": 8", "\"max_length\": 0")) == UiFailureCode::ValidationFailed);
    CHECK(Rejected(Replace(document, R"("action": "submit_address")", R"("action": "go")")) ==
          UiFailureCode::BindingTypeMismatch);
    CHECK(Rejected(Replace(document, R"({ "id": "address", "type": "string", "preview": "" })",
                           R"({ "id": "address", "type": "number", "preview": 0 })")) ==
          UiFailureCode::BindingTypeMismatch);
    CHECK(Rejected(Replace(document, R"("placeholder": "host:port",)", "")) == UiFailureCode::ValidationFailed);
    CHECK_MESSAGE(Rejected(Replace(document, "\"max_length\": 8", R"("max_length": 8, "text": { "literal": "x" })")) ==
                      UiFailureCode::ValidationFailed,
                  "a text field shows its binding, not a text source");
    CHECK_MESSAGE(!Rejected(Replace(document, R"("focus_order": ["address_field", "go_button"])",
                                    R"("focus_order": ["go_button"])")).has_value(),
                  "[ui-focus-order-partial]");
}

TEST_CASE("ui_contract: master's pvp_lobby.json reads, validates and round-trips") {
    const std::string text = ReadContractFile("pvp_lobby.json");
    const UiDocument document = ParseOrFail(text, "pvp_lobby.json");
    CHECK(document.version == 2U);
    CHECK(document.designCanvas.size.x == 1280.0F);
    CHECK(document.designCanvas.size.y == 720.0F);
    REQUIRE(document.canvases.size() == 1U);
    const UiCanvas& lobby = document.canvases[0];
    CHECK(lobby.id == "lobby");
    CHECK(lobby.focusOrder == std::vector<std::string>{"address", "refresh", "create", "join", "leave", "quit"});
    CHECK(lobby.defaultFocus == std::optional<std::string>{"refresh"});
    CHECK_FALSE(lobby.cancelAction.has_value());

    const std::string serialized = SerializeOrFail(document);
    CHECK(SerializeParsed(serialized) == serialized);
    CheckJsonValuesEqual(SerializeParsed(text), serialized);
}

TEST_CASE("ui_contract: the strict JSON reader's rejections are InvalidJson") {
    const std::string document = Document();
    const auto expectInvalidJson = [](const std::string& text) {
        auto parsed = UiDocumentCodec::Parse(text, "strict.json");
        REQUIRE_FALSE(parsed);
        CHECK(parsed.error().code == UiFailureCode::InvalidJson);
        CHECK(parsed.error().source == "strict.json");
        CHECK(parsed.error().jsonPointer.empty());
        CHECK_FALSE(parsed.error().message.empty());
        return parsed.error().detail;
    };

    SUBCASE("a repeated key, which master's reader let through, names its place") {
        const std::string detail =
            expectInvalidJson(Replace(document, R"("default_font": "ui",)", R"("default_font": "ui", "default_font": "ui",)"));
        CHECK(detail.find("/default_font") != std::string::npos);
    }
    SUBCASE("a byte order mark") {
        expectInvalidJson("\xEF\xBB\xBF" + document);
    }
    SUBCASE("invalid UTF-8") {
        expectInvalidJson(Replace(document, "TWO", "T\xC0\xAFO"));
    }
    SUBCASE("syntax") {
        expectInvalidJson(Replace(document, R"("default_font": "ui",)", R"("default_font": "ui",,)"));
        expectInvalidJson("");
        expectInvalidJson(document + "{}");
    }
    SUBCASE("a number beyond double") {
        expectInvalidJson(Replace(document, "\"item_step\": [0, 9]", "\"item_step\": [0, 1e400]"));
    }
}

TEST_CASE("ui_contract: Serialize refuses a document it cannot write") {
    SUBCASE("one that does not validate, with Validate's failure") {
        UiDocument document = ParseOrFail(Document());
        document.defaultFont = "missing";
        auto serialized = UiDocumentCodec::Serialize(document);
        REQUIRE_FALSE(serialized);
        CHECK(serialized.error().code == UiFailureCode::MissingReference);
        CHECK(serialized.error().jsonPointer == "/default_font");
    }
    SUBCASE("a string that is not UTF-8") {
        UiDocument document = ParseOrFail(Document());
        document.canvases[0].children[1].text.literal = "T\xC0\xAFO";
        auto serialized = UiDocumentCodec::Serialize(document);
        REQUIRE_FALSE(serialized);
        CHECK(serialized.error().code == UiFailureCode::InvalidJson);
    }
    SUBCASE("a preview number that is not finite (master wrote null)") {
        UiDocument document = ParseOrFail(Document());
        document.bindings[0].preview = std::numeric_limits<double>::quiet_NaN();
        auto serialized = UiDocumentCodec::Serialize(document);
        REQUIRE_FALSE(serialized);
        CHECK(serialized.error().code == UiFailureCode::InvalidJson);
    }
}

TEST_CASE("ui_contract: a document built in code stays version 1 unless it needs version 2") {
    UiDocument document = ParseOrFail(Document());
    UiDocument built;
    built.fonts = document.fonts;
    built.defaultFont = document.defaultFont;
    built.colors = document.colors;
    built.actions = document.actions;
    built.bindings = document.bindings;
    built.canvases = document.canvases;
    CHECK(built.version == 1U);
    CHECK(built.designCanvas.size.x == 1280.0F);
    CHECK(built.designCanvas.size.y == 720.0F);
    const std::string serialized = SerializeOrFail(built);
    CHECK(serialized.starts_with("{\n  \"schema\": \"gyo.ui\",\n  \"version\": 1,\n  \"design_canvas\": {\n"
                                 "    \"size\": [\n      1280.0,\n      720.0\n    ],\n"));
    CHECK(SerializeParsed(serialized) == serialized);
}

} // namespace GYO::Test::Ui
