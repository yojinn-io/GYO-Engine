// The editor's table of element kinds against the ui Module's codec (master's ElementKindsMatchUi,
// ElementFieldsAtTheirBounds and DefaultsDeclareTheirColors, on the UiDocument instead of master's JSON): one kind per
// element type, each kind's defaults read by the codec, its focusability, action and binding as the codec takes them,
// its own fields at their bounds, and the colours its defaults name declared in a document that had them not.
#include "TestSupport.hpp"

#include "ui_editor/ElementKinds.hpp"
#include "ui_editor/Fragments.hpp"

#include <algorithm>
#include <iterator>
#include <optional>
#include <string>

using namespace ui_editor;
using namespace ui_editor_tests;
namespace Ui = GYO::Engine::Ui;

namespace {

// A document whose colours are its own: none of the palette's but the backdrop, and a "panel" of another value.
UiDocument DocumentWithOwnColors() {
    UiDocument document = NewDocument();
    document.colors.clear();
    document.colors.emplace("transparent", Ui::UiColor{});
    document.colors.emplace("panel", Ui::UiColor{0x1D / 255.0F, 0x2A / 255.0F, 0x3A / 255.0F, 1.0F});
    return document;
}

// The document with the element at the end of its first canvas, in the focus order when focusable.
UiDocument WithElement(UiDocument document, UiElement element, const bool focusable) {
    if (focusable) document.canvases[0].focusOrder.push_back(element.id);
    document.canvases[0].children.push_back(std::move(element));
    return document;
}

bool CodecTakes(const UiDocument& document) { return Ui::UiDocumentCodec::Validate(document).has_value(); }

} // namespace

TEST_CASE("The editor has one kind per element type of the ui Module") {
    using Ui::UiElementType;
    constexpr UiElementType kTypes[]{UiElementType::Container, UiElementType::Panel, UiElementType::Image,
                                     UiElementType::Text, UiElementType::Button, UiElementType::HorizontalSlider,
                                     UiElementType::FixedStepList, UiElementType::TextField};
    CHECK(ElementKinds().size() == std::size(kTypes));
    for (const UiElementType type : kTypes) {
        const ElementKind& kind = KindOf(type);
        CHECK(kind.uiType == type);
        CHECK(FindElementKind(kind.type) == &kind);
    }
    CHECK(FindElementKind("slider") == nullptr);
}

TEST_CASE("Each kind's defaults are what its table entry says, and the codec takes them") {
    for (const ElementKind& kind : ElementKinds()) {
        const std::string label(kind.type);
        UiDocument document = NewDocument();
        auto made = MakeDefaultElement(document, "main", kind);
        REQUIRE_MESSAGE((made), (label));
        const UiElement& element = made->element;
        CHECK_MESSAGE((element.type == kind.uiType), (label));
        CHECK_MESSAGE((element.id == label + "_1"), (label));
        // Its gyo.ui text names its kind as the table does.
        auto text = ElementText(document, "main", element);
        REQUIRE_MESSAGE((text), (label));
        CHECK_MESSAGE((text->find("\"type\": \"" + label + "\"") != std::string::npos), (label));
        CHECK_MESSAGE((CodecTakes(WithElement(document, element, kind.focusable))), (label + ": the codec takes the defaults"));

        const auto action = std::find_if(document.actions.begin(), document.actions.end(),
                                         [&](const auto& each) { return each.id == element.action; });
        CHECK_MESSAGE(((action != document.actions.end() ? std::optional(action->payload) : std::nullopt) ==
                          kind.actionPayload),
                      (label + ": the action payload matches the declared action"));
        const auto binding = std::find_if(document.bindings.begin(), document.bindings.end(),
                                          [&](const auto& each) { return each.id == element.binding; });
        CHECK_MESSAGE(((binding != document.bindings.end() ? std::optional(binding->type) : std::nullopt) ==
                          kind.bindingType),
                      (label + ": the binding type matches the declared binding"));
        CHECK_MESSAGE((!element.textureAsset.empty() == kind.textureAsset), (label + ": textureAsset matches"));
        for (const ElementColorField& field : kind.colors) {
            CHECK_MESSAGE((text->find("\"" + std::string(field.key) + "\": " + (field.source ? "{" : "\"")) != std::string::npos),
                          (label + ": carries " + std::string(field.key)));
        }
        for (const ElementIntegerField& field : kind.integers) {
            CHECK_MESSAGE((text->find("\"" + std::string(field.key) + "\": ") != std::string::npos), (label));
        }
        for (const ElementStringField& field : kind.strings) {
            CHECK_MESSAGE((text->find("\"" + std::string(field.key) + "\": \"") != std::string::npos), (label));
        }
        CHECK_MESSAGE((kind.styledText == (text->find("\"text\": {") == std::string::npos &&
                                          text->find("\"text_color\"") != std::string::npos)),
                      (label + ": styledText marks a styled element without a text source"));
    }
}

TEST_CASE("A focusable kind is one the codec puts in a focus order, and no other") {
    for (const ElementKind& kind : ElementKinds()) {
        UiDocument document = NewDocument();
        auto made = MakeDefaultElement(document, "main", kind);
        REQUIRE(made);
        CHECK_MESSAGE((CodecTakes(WithElement(document, made->element, true)) == kind.focusable),
                      (std::string(kind.type) + ": focusable matches the codec's interactive elements"));
    }
}

TEST_CASE("A kind's own fields at their bounds are taken by the codec") {
    for (const ElementKind& kind : ElementKinds()) {
        for (const ElementIntegerField& field : kind.integers) {
            for (const int value : {field.minimum, field.maximum}) {
                UiDocument document = NewDocument();
                auto made = MakeDefaultElement(document, "main", kind);
                REQUIRE(made);
                std::string text = ElementText(document, "main", made->element).value();
                const std::string key = "\"" + std::string(field.key) + "\": ";
                const std::size_t at = text.find(key) + key.size();
                text.replace(at, text.find_first_of(",\n", at) - at, std::to_string(value));
                CHECK_MESSAGE((ParseElement(document, "main", text)), (std::string(kind.type) + ": " +
                                                                        std::string(field.key) + " at its bound"));
            }
            UiDocument document = NewDocument();
            auto made = MakeDefaultElement(document, "main", kind);
            REQUIRE(made);
            std::string text = ElementText(document, "main", made->element).value();
            const std::string key = "\"" + std::string(field.key) + "\": ";
            const std::size_t at = text.find(key) + key.size();
            text.replace(at, text.find_first_of(",\n", at) - at, std::to_string(field.minimum - 1));
            CHECK_MESSAGE((!ParseElement(document, "main", text)), (std::string(field.key) + " below its bound"));
        }
        for (const ElementStringField& field : kind.strings) {
            UiDocument document = NewDocument();
            auto made = MakeDefaultElement(document, "main", kind);
            REQUIRE(made);
            std::string text = ElementText(document, "main", made->element).value();
            const std::string key = "\"" + std::string(field.key) + "\": \"";
            const std::size_t at = text.find(key) + key.size();
            text.replace(at, text.find('"', at) - at, "");
            CHECK_MESSAGE((ParseElement(document, "main", text)), (std::string(kind.type) + ": an empty " +
                                                                    std::string(field.key)));
        }
    }
}

TEST_CASE("The colours a kind's defaults name are declared where the document had them not") {
    for (const ElementKind& kind : ElementKinds()) {
        UiDocument document = DocumentWithOwnColors();
        auto made = MakeDefaultElement(document, "main", kind);
        REQUIRE_MESSAGE((made), (std::string(kind.type)));
        CHECK_MESSAGE((CodecTakes(WithElement(document, made->element, kind.focusable))),
                      (std::string(kind.type) + ": a new element in a document with its own colours"));
        CHECK_MESSAGE((document.colors.at("panel") == DocumentWithOwnColors().colors.at("panel")),
                      "a declared colour keeps its value");
    }
    UiDocument document = DocumentWithOwnColors();
    document.colors.erase("transparent");
    document.canvases[0].backdropColor = "panel";
    document.canvases.push_back(MakeDefaultCanvas(document));
    CHECK(document.canvases.back().id == "canvas.1");
    CHECK_MESSAGE((CodecTakes(document)), "a new canvas in a document with its own colours");
}

TEST_CASE("A new document is master's default, its font a file not chosen yet") {
    const UiDocument document = NewDocument();
    CHECK(document.version == Ui::kUiSchemaVersion);
    CHECK(document.fonts.at("default") == kFontPlaceholder);
    CHECK(document.defaultFont == "default");
    CHECK(document.colors.size() == 8);
    REQUIRE(document.canvases.size() == 1);
    CHECK(document.canvases[0].id == "main");
    CHECK(document.canvases[0].backdropColor == "transparent");
}
