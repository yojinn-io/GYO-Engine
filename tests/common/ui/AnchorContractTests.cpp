// The gyo.ui Data Contract of version 10 (docs/architecture/target/v2/ui.zh-Hant.md, section 4.1; UI-19): a rect's
// anchors read from a value source. Tags "[ui-v10-...]" are the mutants' expectations.
#include <doctest/doctest.h>

#include <array>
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
  "bindings": [{"id": "share", "type": "number"}, {"id": "whole", "type": "integer"}, {"id": "on", "type": "boolean"},
               {"id": "rows", "type": "list<object>", "item_fields": {"share": "number", "name": "string"}}],
  "canvases": [{"id": "main", "backdrop_color": "white", "focus_order": [], "children": [)" +
           std::string(child) + "]}]}";
}

[[nodiscard]] std::string Panel(const std::string_view rect) {
    return R"({"type": "panel", "id": "e", "rect": {)" + std::string(rect) + "}}";
}
[[nodiscard]] std::string List(const std::string_view child) {
    return R"({"type": "fixed_step_list", "id": "l", "binding": "rows", "max_items": 2, "item_step": [0, 5], "template": [)" +
           std::string(child) + "]}";
}

void CheckRefused(const std::string& json, const UiFailureCode code, const std::string_view pointer, const std::string_view tag) {
    CAPTURE(json);
    auto parsed = UiDocumentCodec::Parse(json, "anchor");
    REQUIRE_FALSE_MESSAGE(parsed, tag);
    CHECK_MESSAGE(parsed.error().code == code, tag << " " << parsed.error().message);
    CHECK_MESSAGE(parsed.error().jsonPointer == "/canvases/0/children/0" + std::string(pointer),
                  tag << " " << parsed.error().jsonPointer);
}

// The four axes an anchor can be read on, each alone: as written, and where an error points.
struct AnchorAxis final {
    std::string_view rect;
    std::string_view pointer;
};
constexpr std::array kAnchorAxes{
    AnchorAxis{R"("anchor_min": [{"binding": "share"}, 0])", "/rect/anchor_min/0"},
    AnchorAxis{R"("anchor_min": [0, {"binding": "share"}])", "/rect/anchor_min/1"},
    AnchorAxis{R"("anchor_max": [{"binding": "share"}, 1])", "/rect/anchor_max/0"},
    AnchorAxis{R"("anchor_max": [1, {"binding": "share"}])", "/rect/anchor_max/1"},
};

} // namespace

TEST_CASE("ui_contract: the golden of version 10 (anchors read from a value source)") {
    const std::string golden = ReadContractFile("golden_v10.json");
    const std::string canonical = ReadContractFile("golden_v10_canonical.json");
    CHECK_MESSAGE(SerializeParsed(golden) == canonical, "[ui-v10-written-back]");
    CHECK_MESSAGE(SerializeParsed(canonical) == canonical, "[ui-v10-written-back] the canonical form is stable");

    const UiDocument parsed = ParseOrFail(golden, "golden_v10");
    CHECK(parsed.version == 10U);
    const std::vector<UiElement>& children = parsed.canvases[0].children;
    const auto binding = [](const std::string& id) { return UiValueReference{UiValueReferenceKind::Binding, id}; };
    const auto field = [](const std::string& id) { return UiValueReference{UiValueReferenceKind::ItemField, id}; };

    const UiRectTransform& fill = FindChild(children, "health_track").children[0].rect;
    CHECK_MESSAGE(fill.anchorMaxSources[0] == binding("health"), "[ui-v10-read]");
    CHECK_FALSE(fill.anchorMaxSources[1]);
    CHECK(fill.anchorMax.y == 1.0F);
    CHECK_FALSE(fill.anchorMinSources[0]);
    CHECK_FALSE(fill.anchorMinSources[1]);

    const UiRectTransform& cooling = FindChild(children, "cooling").rect;
    CHECK_FALSE(cooling.anchorMinSources[0]);
    CHECK(cooling.anchorMin.x == 0.5F);
    CHECK_MESSAGE(cooling.anchorMinSources[1] == binding("cooled"), "[ui-v10-read]");

    const UiRectTransform& span = FindChild(children, "span_list").itemTemplate[0].rect;
    CHECK_MESSAGE(span.anchorMinSources[0] == field("from"), "[ui-v10-read]");
    CHECK_MESSAGE(span.anchorMaxSources[0] == field("to"), "[ui-v10-read]");
}

TEST_CASE("ui_contract: an anchor read from a value source needs version 10, on each axis") {
    for (const AnchorAxis& axis : kAnchorAxes) {
        static_cast<void>(ParseOrFail(Document(10, Panel(axis.rect)), axis.rect));
        CheckRefused(Document(9, Panel(axis.rect)), UiFailureCode::UnsupportedVersion, axis.pointer, "[ui-v10-gate]");
    }
}

TEST_CASE("ui_contract: an anchor is read from a number or an integer that is there") {
    static_cast<void>(ParseOrFail(Document(10, Panel(R"("anchor_max": [{"binding": "whole"}, 1])")), "integer"));
    static_cast<void>(ParseOrFail(Document(10, List(Panel(R"("anchor_max": [{"item_field": "share"}, 1])"))), "field"));
    for (const AnchorAxis& axis : kAnchorAxes) {
        const std::string rect(axis.rect);
        CheckRefused(Document(10, Panel(Replace(rect, "share", "on"))), UiFailureCode::BindingTypeMismatch, axis.pointer,
                     "[ui-v10-source]");
        CheckRefused(Document(10, Panel(Replace(rect, "share", "none"))), UiFailureCode::MissingReference, axis.pointer,
                     "[ui-v10-source]");
        CheckRefused(Document(10, Panel(Replace(rect, "binding", "item_field"))), UiFailureCode::ValidationFailed,
                     axis.pointer, "[ui-v10-source] outside a template");
        CheckRefused(Document(10, List(Panel(Replace(rect, R"("binding": "share")", R"("item_field": "name")")))),
                     UiFailureCode::BindingTypeMismatch, "/template/0" + std::string(axis.pointer), "[ui-v10-source]");
    }
    CheckRefused(Document(10, Panel(R"("anchor_max": ["share", 1])")), UiFailureCode::ValidationFailed,
                 "/rect/anchor_max/0", "[ui-v10-source]");
    CheckRefused(Document(10, Panel(R"("anchor_max": [{"binding": "share"}])")), UiFailureCode::ValidationFailed,
                 "/rect/anchor_max", "[ui-v10-source]");
}

TEST_CASE("ui_contract: anchors written are in [0, 1] and in order, beside one that is read too") {
    // Whether 0.75 is below what share reads is known only as it is laid out.
    static_cast<void>(ParseOrFail(Document(10, Panel(R"("anchor_min": [0.75, 0], "anchor_max": [{"binding": "share"}, 1])")), "min"));
    static_cast<void>(ParseOrFail(Document(10, Panel(R"("anchor_min": [{"binding": "share"}, 0], "anchor_max": [0, 1])")), "max"));
    const auto invalid = [](const std::string_view rect) {
        CheckRefused(Document(10, Panel(rect)), UiFailureCode::ValidationFailed, "/rect", "[ui-v10-order]");
    };
    // The number beside a source, and the other axis, are held to the rules as before.
    invalid(R"("anchor_min": [1.5, 0], "anchor_max": [{"binding": "share"}, 1])");
    invalid(R"("anchor_min": [0, 0.75], "anchor_max": [{"binding": "share"}, 0.5])");
    invalid(R"("anchor_min": [0.75, {"binding": "share"}], "anchor_max": [0.5, 1])");
}

TEST_CASE("ui_contract: the number under an anchor's source is not used, whatever it is") {
    const std::string text = Document(10, Panel(R"("anchor_min": [0.5, 0], "anchor_max": [{"binding": "share"}, 1])"));
    const std::string written = SerializeParsed(text);
    for (const float unused : {0.0F, 1.005F, -3.0F}) {
        UiDocument document = ParseOrFail(text, "unused");
        document.canvases[0].children[0].rect.anchorMax.x = unused;
        auto serialized = UiDocumentCodec::Serialize(document);
        REQUIRE_MESSAGE(serialized, "[ui-v10-unused] " << unused);
        CHECK_MESSAGE(serialized.value() == written, "[ui-v10-unused] " << unused);
    }
}

TEST_CASE("ui_contract: an axis sized by its content does not read its anchors; the other axis may") {
    const auto refused = [](const std::string_view rect) {
        CheckRefused(Document(10, Panel(rect)), UiFailureCode::ValidationFailed, "/rect/fit_content", "[ui-v10-fit]");
    };
    refused(R"("anchor_min": [{"binding": "share"}, 0], "anchor_max": [0, 0], "fit_content": [true, false])");
    refused(R"("anchor_min": [0, 0], "anchor_max": [{"binding": "share"}, 0], "fit_content": [true, false])");
    refused(R"("anchor_min": [0, 0], "anchor_max": [0, {"binding": "share"}], "fit_content": [false, true])");
    static_cast<void>(ParseOrFail(
        Document(10, Panel(R"("anchor_min": [0, 0], "anchor_max": [{"binding": "share"}, 0], "fit_content": [false, true])")), "other"));
}

} // namespace GYO::Test::Ui
