// The editor's table of element kinds against the ui Module's codec (master's ElementKindsMatchUi and
// DefaultsDeclareTheirColors, on the UiDocument instead of master's JSON): one kind per element type, each kind's
// defaults read by the codec, the focus order the editor keeps (the ui Module's IsInteractive) as the codec takes it,
// and the colours its defaults name declared in a document that had them not.
#include "TestSupport.hpp"

#include "ui_editor/ElementKinds.hpp"
#include "ui_editor/Fragments.hpp"

#include "engine/ui/UiLayout.hpp"

#include <iterator>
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
        CHECK_MESSAGE((CodecTakes(WithElement(document, element, Ui::IsInteractive(kind.uiType)))),
                      (label + ": the codec takes the defaults"));
        CHECK_MESSAGE((!element.textureAsset.empty() == kind.textureAsset), (label + ": textureAsset matches"));
    }
}

TEST_CASE("An interactive kind is one the codec puts in a focus order, and no other") {
    for (const ElementKind& kind : ElementKinds()) {
        UiDocument document = NewDocument();
        auto made = MakeDefaultElement(document, "main", kind);
        REQUIRE(made);
        CHECK_MESSAGE((CodecTakes(WithElement(document, made->element, true)) == Ui::IsInteractive(kind.uiType)),
                      (std::string(kind.type) + ": the editor's focus order (IsInteractive) matches the codec's"));
    }
}

TEST_CASE("The colours a kind's defaults name are declared where the document had them not") {
    for (const ElementKind& kind : ElementKinds()) {
        UiDocument document = DocumentWithOwnColors();
        auto made = MakeDefaultElement(document, "main", kind);
        REQUIRE_MESSAGE((made), (std::string(kind.type)));
        CHECK_MESSAGE((CodecTakes(WithElement(document, made->element, Ui::IsInteractive(kind.uiType)))),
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
