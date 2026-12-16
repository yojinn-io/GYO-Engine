#include "ui_editor/ElementKinds.hpp"

#include "ElementTree.hpp"

#include "engine/base/Assert.hpp"
#include "engine/json/Writer.hpp"
#include "engine/ui/UiDocumentCodec.hpp"

#include <algorithm>
#include <initializer_list>
#include <iterator>
#include <set>
#include <utility>
#include <vector>

namespace ui_editor {
namespace {

namespace Base = GYO::Engine::Base;
namespace Json = GYO::Engine::Json;
namespace Ui = GYO::Engine::Ui;
using Ui::UiActionPayloadType;
using Ui::UiBindingType;
using Ui::UiElementType;

constexpr ElementColorField kPanelColors[]{
    {"Panel", "color", true},
};
constexpr ElementColorField kImageColors[]{
    {"Image tint", "tint", true},
};
constexpr ElementColorField kTextFieldColors[]{
    {"Placeholder", "placeholder_color", false},
};
constexpr ElementIntegerField kTextFieldIntegers[]{
    {"Max length", "max_length", 1, 1024},
};
constexpr ElementStringField kTextFieldStrings[]{
    {"Placeholder", "placeholder"},
};
constexpr ElementColorField kSliderColors[]{
    {"Track", "track_color", false},
    {"Fill", "fill_color", false},
    {"Thumb", "thumb_color", false},
};

constexpr ElementKind kKinds[]{
    {.type = "container", .uiType = UiElementType::Container},
    {.type = "panel", .uiType = UiElementType::Panel, .colors = kPanelColors},
    {.type = "image", .uiType = UiElementType::Image, .colors = kImageColors, .textureAsset = true},
    {.type = "text", .uiType = UiElementType::Text},
    {.type = "button", .uiType = UiElementType::Button, .focusable = true, .actionPayload = UiActionPayloadType::None},
    {.type = "horizontal_slider",
     .uiType = UiElementType::HorizontalSlider,
     .focusable = true,
     .actionPayload = UiActionPayloadType::Number,
     .bindingType = UiBindingType::Number,
     .colors = kSliderColors},
    {.type = "fixed_step_list", .uiType = UiElementType::FixedStepList, .bindingType = UiBindingType::List},
    {.type = "text_field",
     .uiType = UiElementType::TextField,
     .focusable = true,
     .actionPayload = UiActionPayloadType::String,
     .bindingType = UiBindingType::String,
     .colors = kTextFieldColors,
     .styledText = true,
     .integers = kTextFieldIntegers,
     .strings = kTextFieldStrings},
};

// Master's default document (UiDocumentBridge::CreateDefault) at the newest version, its font a file not chosen.
std::string NewDocumentText() {
    return R"({"schema": "gyo.ui", "version": )" + std::to_string(Ui::kUiSchemaVersion) + R"(,
  "design_canvas": {"size": [1280.0, 720.0], "scale_mode": "fit"},
  "fonts": {"default": ")" + std::string(kFontPlaceholder) + R"("},
  "default_font": "default",
  "colors": {"transparent": "#00000000", "white": "#FFFFFFFF", "panel": "#303746EE", "button": "#344054FF",
             "button_focused": "#3979A8FF", "button_pressed": "#245878FF", "track": "#465064FF", "accent": "#43A7D5FF"},
  "actions": [],
  "bindings": [],
  "canvases": [{"id": "main", "backdrop_color": "transparent", "focus_order": [], "children": []}]})";
}

const UiDocument& Palette() {
    static const UiDocument palette = NewDocument();
    return palette;
}

// Declares a colour of the palette the defaults name, when the document does not declare one of that name.
void DeclareColor(UiDocument& document, const std::string& name) {
    if (document.colors.contains(name)) return;
    const auto found = Palette().colors.find(name);
    GYO_ASSERT(found != Palette().colors.end());
    document.colors.emplace(name, found->second);
}

bool DeclarationUsed(const UiDocument& document, const std::string_view id) {
    return std::any_of(document.actions.begin(), document.actions.end(), [&](const auto& each) { return each.id == id; }) ||
           std::any_of(document.bindings.begin(), document.bindings.end(), [&](const auto& each) { return each.id == id; });
}

std::string DeclareAction(UiDocument& document, const std::string_view prefix, const UiActionPayloadType payload) {
    std::string id = UniqueDeclarationId(prefix, [&](const std::string_view each) { return DeclarationUsed(document, each); });
    document.actions.push_back({.id = id, .payload = payload});
    return id;
}

std::string DeclareBinding(UiDocument& document, const std::string_view prefix, Ui::UiBindingDeclaration binding) {
    binding.id = UniqueDeclarationId(prefix, [&](const std::string_view each) { return DeclarationUsed(document, each); });
    document.bindings.push_back(std::move(binding));
    return document.bindings.back().id;
}

void Vec2(Json::Writer& writer, const double x, const double y) {
    writer.BeginArray();
    writer.Double(x);
    writer.Double(y);
    writer.EndArray();
}

void Rect(Json::Writer& writer, const double width, const double height) {
    writer.Key("rect");
    writer.BeginObject();
    writer.Key("anchor_min");
    Vec2(writer, 0.5, 0.5);
    writer.Key("anchor_max");
    Vec2(writer, 0.5, 0.5);
    writer.Key("pivot");
    Vec2(writer, 0.5, 0.5);
    writer.Key("position");
    Vec2(writer, 0.0, 0.0);
    writer.Key("size_delta");
    Vec2(writer, width, height);
    writer.EndObject();
}

void ColorSource(Json::Writer& writer, const std::string_view key, const std::string_view color) {
    writer.Key(key);
    writer.BeginObject();
    writer.Key("color");
    writer.String(color);
    writer.EndObject();
}

void TextStyle(Json::Writer& writer, const double pointSize, const std::string_view horizontal) {
    writer.Key("point_size");
    writer.Double(pointSize);
    ColorSource(writer, "text_color", "white");
    writer.Key("horizontal_align");
    writer.String(horizontal);
    writer.Key("vertical_align");
    writer.String("center");
}

void TextVisual(Json::Writer& writer, const std::string_view literal) {
    writer.Key("text");
    writer.BeginObject();
    writer.Key("literal");
    writer.String(literal);
    writer.EndObject();
    TextStyle(writer, 24.0, "center");
}

void Background(Json::Writer& writer) {
    writer.Key("background");
    writer.BeginObject();
    writer.Key("normal");
    writer.String("button");
    writer.Key("focused");
    writer.String("button_focused");
    writer.Key("pressed");
    writer.String("button_pressed");
    writer.EndObject();
}

void Member(Json::Writer& writer, const std::string_view key, const std::string_view value) {
    writer.Key(key);
    writer.String(value);
}

// The kind's default element (master's MakeDefaultElement) in gyo.ui text, its declarations and colours added to the
// document.
std::string DefaultText(UiDocument& document, const ElementKind& kind) {
    std::vector<std::string> colors;
    std::string text;
    Json::Writer writer(text);
    writer.BeginObject();
    Member(writer, "type", kind.type);
    Member(writer, "id", UniqueElementId(document, kind.type));
    Rect(writer, 240.0, 72.0);
    switch (kind.uiType) {
    case UiElementType::Container: break;
    case UiElementType::Panel:
        ColorSource(writer, "color", "panel");
        colors = {"panel"};
        break;
    case UiElementType::Image:
        Member(writer, "texture_asset", kImagePlaceholder);
        writer.Key("source_uv");
        writer.BeginArray();
        for (const double value : {0.0, 0.0, 1.0, 1.0}) writer.Double(value);
        writer.EndArray();
        ColorSource(writer, "tint", "white");
        colors = {"white"};
        break;
    case UiElementType::Text:
        TextVisual(writer, "Text");
        colors = {"white"};
        break;
    case UiElementType::Button:
        TextVisual(writer, "Button");
        Member(writer, "action", DeclareAction(document, "action.button", UiActionPayloadType::None));
        Background(writer);
        colors = {"white", "button", "button_focused", "button_pressed"};
        break;
    case UiElementType::HorizontalSlider:
        TextVisual(writer, "Value");
        Member(writer, "action", DeclareAction(document, "action.slider", UiActionPayloadType::Number));
        Background(writer);
        Member(writer, "binding",
               DeclareBinding(document, "binding.number", {.id = {}, .type = UiBindingType::Number, .enumValues = {},
                                                           .itemFields = {}, .preview = 0.5}));
        writer.Key("minimum");
        writer.Double(0.0);
        writer.Key("maximum");
        writer.Double(1.0);
        writer.Key("step");
        writer.Double(0.1);
        writer.Key("value_format");
        writer.BeginObject();
        writer.Key("decimals");
        writer.Uint(1);
        writer.Key("show_plus");
        writer.Bool(false);
        writer.EndObject();
        Member(writer, "track_color", "track");
        Member(writer, "fill_color", "accent");
        Member(writer, "thumb_color", "white");
        colors = {"white", "button", "button_focused", "button_pressed", "track", "accent"};
        break;
    case UiElementType::FixedStepList: {
        Ui::UiBindingDeclaration list{.id = {}, .type = UiBindingType::List, .enumValues = {},
                                      .itemFields = {{"label", Ui::UiScalarType::String}}, .preview = {}};
        list.preview = Ui::UiList{.items = {Ui::UiListItem{.fields = {{"label", std::string("Item")}}}}};
        Member(writer, "binding", DeclareBinding(document, "binding.list", std::move(list)));
        writer.Key("max_items");
        writer.Uint(8);
        writer.Key("item_step");
        Vec2(writer, 0.0, 36.0);
        writer.Key("template");
        writer.BeginArray();
        writer.BeginObject();
        Member(writer, "type", "text");
        Member(writer, "id", UniqueElementId(document, "list_item"));
        Rect(writer, 220.0, 32.0);
        writer.Key("text");
        writer.BeginObject();
        Member(writer, "item_field", "label");
        writer.Key("format");
        writer.BeginObject();
        writer.Key("decimals");
        writer.Uint(0);
        writer.Key("show_plus");
        writer.Bool(false);
        writer.EndObject();
        writer.EndObject();
        TextStyle(writer, 20.0, "left");
        writer.EndObject();
        writer.EndArray();
        colors = {"white"};
        break;
    }
    case UiElementType::TextField:
        TextStyle(writer, 24.0, "left");
        Member(writer, "action", DeclareAction(document, "action.text", UiActionPayloadType::String));
        Background(writer);
        Member(writer, "binding",
               DeclareBinding(document, "binding.text", {.id = {}, .type = UiBindingType::String, .enumValues = {},
                                                         .itemFields = {}, .preview = std::string()}));
        writer.Key("max_length");
        writer.Uint(32);
        Member(writer, "placeholder", "Text");
        Member(writer, "placeholder_color", "track");
        colors = {"white", "button", "button_focused", "button_pressed", "track"};
        break;
    }
    writer.EndObject();
    const auto finished = writer.Finish();
    GYO_ASSERT(finished.has_value()); // the defaults are UTF-8 and finite
    for (const std::string& color : colors) DeclareColor(document, color);
    return text;
}

} // namespace

std::span<const ElementKind> ElementKinds() noexcept { return kKinds; }

const ElementKind* FindElementKind(const std::string_view type) noexcept {
    const auto found = std::find_if(std::begin(kKinds), std::end(kKinds), [&](const ElementKind& kind) { return kind.type == type; });
    return found == std::end(kKinds) ? nullptr : &*found;
}

const ElementKind& KindOf(const UiElementType type) noexcept {
    const auto found = std::find_if(std::begin(kKinds), std::end(kKinds), [&](const ElementKind& kind) { return kind.uiType == type; });
    GYO_ASSERT(found != std::end(kKinds));
    return *found;
}

UiDocument NewDocument() {
    auto document = Ui::UiDocumentCodec::Parse(NewDocumentText(), "ui_editor.new");
    GYO_ASSERT(document.has_value());
    return std::move(document).value();
}

std::string UniqueElementId(const UiDocument& document, const std::string_view prefix) {
    std::set<std::string, std::less<>> used;
    for (const UiCanvas& canvas : document.canvases) detail::CollectIds(canvas.children, used);
    for (std::size_t suffix = 1;; ++suffix) {
        std::string candidate = std::string(prefix) + "_" + std::to_string(suffix);
        if (!used.contains(candidate)) return candidate;
    }
}

std::string UniqueDeclarationId(const std::string_view prefix, const std::function<bool(std::string_view)>& used) {
    for (std::size_t suffix = 1;; ++suffix) {
        std::string candidate = std::string(prefix) + "." + std::to_string(suffix);
        if (!used(candidate)) return candidate;
    }
}

Result<ParsedElement> MakeDefaultElement(UiDocument& document, const std::string_view canvasId, const ElementKind& kind) {
    const std::string text = DefaultText(document, kind);
    return ParseElement(document, canvasId, text);
}

UiCanvas MakeDefaultCanvas(UiDocument& document) {
    UiCanvas canvas;
    canvas.id = UniqueDeclarationId("canvas", [&](const std::string_view id) { return detail::FindCanvas(document, id) != nullptr; });
    canvas.backdropColor = "transparent";
    DeclareColor(document, canvas.backdropColor);
    return canvas;
}

} // namespace ui_editor
