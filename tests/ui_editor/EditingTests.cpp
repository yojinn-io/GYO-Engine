// Editing a document: each change one step of Undo, a drag one step however many frames it took, the newest 256 states
// kept, the document unsaved whenever it is not the state saved (master's DefaultAndUndo and
// TransactionCoalescingAndSavePoint); the element operations and the clipboard (master's ElementClipboard), the
// canvases, and the values given as gyo.ui text, checked by the ui Module's codec.
#include "TestSupport.hpp"

#include "ui_editor/DocumentHistory.hpp"
#include "ui_editor/Editor.hpp"
#include "ui_editor/ElementKinds.hpp"

#include <algorithm>
#include <array>
#include <string>
#include <vector>

using namespace ui_editor;
using namespace ui_editor_tests;
namespace Ui = GYO::Engine::Ui;

namespace {

const UiCanvas& Main(const Editor& editor) { return editor.Document().canvases.at(0); }

std::vector<std::string> Ids(const std::vector<UiElement>& elements) {
    std::vector<std::string> ids;
    for (const UiElement& element : elements) ids.push_back(element.id);
    return ids;
}

// An editor whose new document has its font chosen, so it can be saved.
Editor Chosen() {
    Editor editor;
    REQUIRE(editor.ChooseFile(PathField::OfFont("default"), Utf8(kFont)));
    return editor;
}

Ui::UiRectTransform Moved(Ui::UiRectTransform rect, const float x) {
    rect.position.x = x;
    return rect;
}

} // namespace

TEST_CASE("Undo gives the document back as it was before the change, and Redo as after it") {
    Editor editor;
    const std::string before = CodecText(editor.Document());
    CHECK_FALSE(editor.CanUndo());
    auto id = editor.AddElement("main", std::nullopt, "button");
    REQUIRE(id);
    const std::string after = CodecText(editor.Document());
    CHECK(editor.CanUndo());
    REQUIRE(editor.Undo());
    CHECK(CodecText(editor.Document()) == before);
    CHECK(editor.CanRedo());
    REQUIRE(editor.Redo());
    CHECK(CodecText(editor.Document()) == after);
    // A new change drops what could be redone.
    REQUIRE(editor.Undo());
    static_cast<void>(editor.AddCanvas());
    CHECK_FALSE(editor.CanRedo());
    // A change that changes nothing is no step.
    const std::size_t steps = editor.History().Steps();
    REQUIRE(editor.RenameCanvas("main", "main"));
    CHECK(editor.History().Steps() == steps);
}

TEST_CASE("A drag is one step, and a cancelled one leaves the document as it was") {
    Editor editor = Chosen();
    auto id = editor.AddElement("main", std::nullopt, "panel");
    REQUIRE(id);
    const Ui::UiRectTransform start = Main(editor).children[0].rect;
    const std::size_t steps = editor.History().Steps();
    editor.BeginEdit();
    CHECK_FALSE(editor.CanUndo()); // not in a transaction
    for (const float x : {10.0F, 20.0F, 30.0F}) REQUIRE(editor.SetElementRect("main", *id, Moved(start, x)));
    CHECK(Main(editor).children[0].rect.position.x == 30.0F); // shown at once
    editor.EndEdit();
    CHECK_MESSAGE(editor.History().Steps() == steps + 1, "a drag is one step");
    REQUIRE(editor.Undo());
    CHECK_MESSAGE(Main(editor).children[0].rect.position.x == 0.0F, "one undo gives the state from before the drag");
    REQUIRE(editor.Redo());
    CHECK(Main(editor).children[0].rect.position.x == 30.0F);

    editor.BeginEdit();
    REQUIRE(editor.SetElementRect("main", *id, Moved(start, 99.0F)));
    editor.CancelEdit();
    CHECK(Main(editor).children[0].rect.position.x == 30.0F);
    CHECK(editor.History().Steps() == steps + 1);
    // A drag that ends where it began is no step.
    editor.BeginEdit();
    REQUIRE(editor.SetElementRect("main", *id, Moved(start, 50.0F)));
    REQUIRE(editor.SetElementRect("main", *id, Moved(start, 30.0F)));
    editor.EndEdit();
    CHECK(editor.History().Steps() == steps + 1);
}

TEST_CASE("The history keeps the newest 256 states") {
    Editor editor;
    for (int i = 0; i < 300; ++i) static_cast<void>(editor.AddCanvas());
    CHECK(editor.History().Steps() == DocumentHistory::kCapacity);
    int undone = 0;
    while (editor.Undo()) ++undone;
    CHECK(undone == 255);
    CHECK(editor.Document().canvases.size() == 1 + 300 - 255);
    CHECK_MESSAGE(editor.Unsaved(), "the state saved went with the oldest steps");
}

TEST_CASE("The document is unsaved whenever it is not the state saved") {
    const auto folder = WorkDirectory("save-point");
    Editor editor = Chosen();
    REQUIRE(editor.SaveAs(Utf8(folder / "menu.ui_source.json")));
    CHECK_FALSE(editor.Unsaved());
    static_cast<void>(editor.AddCanvas());
    CHECK(editor.Unsaved());
    REQUIRE(editor.Undo());
    CHECK_MESSAGE(!editor.Unsaved(), "undoing to the state saved");
    REQUIRE(editor.Redo());
    CHECK(editor.Unsaved());
    REQUIRE(editor.Save());
    CHECK_FALSE(editor.Unsaved());
    REQUIRE(editor.Undo());
    CHECK(editor.Unsaved());
    // A step that replaces the state saved: unsaved however it is undone and redone.
    static_cast<void>(editor.AddCanvas());
    CHECK(editor.Unsaved());
    REQUIRE(editor.Undo());
    CHECK(editor.Unsaved());
    // A drag is unsaved while it is going on, and not once it ends where it began.
    REQUIRE(editor.Save());
    auto id = editor.AddElement("main", std::nullopt, "panel");
    REQUIRE(id);
    REQUIRE(editor.Save());
    editor.BeginEdit();
    const Ui::UiRectTransform start = Main(editor).children[0].rect;
    REQUIRE(editor.SetElementRect("main", *id, Moved(start, 5.0F)));
    CHECK(editor.Unsaved());
    REQUIRE(editor.SetElementRect("main", *id, start));
    editor.EndEdit();
    CHECK_FALSE(editor.Unsaved());
}

TEST_CASE("An element is added with its kind's defaults, a focusable one into the focus order") {
    Editor editor;
    auto panel = editor.AddElement("main", std::nullopt, "panel");
    REQUIRE(panel);
    CHECK(*panel == "panel_1");
    auto button = editor.AddElement("main", *panel, "button");
    REQUIRE(button);
    CHECK(*button == "button_1");
    auto second = editor.AddElement("main", *panel, "button");
    REQUIRE(second);
    CHECK(*second == "button_2");
    CHECK(Ids(Main(editor).children) == std::vector<std::string>{"panel_1"});
    CHECK(Ids(Main(editor).children[0].children) == std::vector<std::string>{"button_1", "button_2"});
    CHECK(Main(editor).focusOrder == std::vector<std::string>{"button_1", "button_2"});
    // Each button sends an action of its own.
    CHECK(Main(editor).children[0].children[0].action == "action.button.1");
    CHECK(Main(editor).children[0].children[1].action == "action.button.2");
    auto image = editor.AddElement("main", std::nullopt, "image");
    REQUIRE(image);
    const auto broken = editor.BrokenReferences();
    REQUIRE(broken.size() == 2); // the font and the image: no file chosen yet
    CHECK(broken[1].where == "canvases.main." + *image + ".texture_asset");
    CHECK(broken[1].problem == kNotChosenProblem);

    auto unknown = editor.AddElement("main", std::nullopt, "slider");
    REQUIRE_FALSE(unknown);
    CHECK(unknown.error().code == ErrorCode::InvalidValue);
    auto nowhere = editor.AddElement("missing", std::nullopt, "panel");
    REQUIRE_FALSE(nowhere);
    CHECK(nowhere.error().code == ErrorCode::UnknownElement);
    CHECK(editor.AddElement("main", std::string_view("missing"), "panel").error().code == ErrorCode::UnknownElement);
}

TEST_CASE("A text field raises an older document's version, as the codec needs") {
    const auto folder = WorkDirectory("version");
    const auto document = folder / "v1.ui_source.json";
    std::string text = SourceNaming("ui.ttf", "logo.png", "icon.png");
    text.replace(text.find(R"("version": 6)"), 12, R"("version": 1)");
    WriteText(document, text);
    Editor editor;
    REQUIRE(editor.Open(Utf8(document)));
    CHECK(editor.Document().version == 1);
    REQUIRE(editor.AddElement("main", std::nullopt, "button"));
    CHECK(editor.Document().version == 1);
    REQUIRE(editor.AddElement("main", std::nullopt, "text_field"));
    CHECK(editor.Document().version == 2);
    REQUIRE(editor.Undo());
    CHECK(editor.Document().version == 1);
}

TEST_CASE("The expand scale mode raises an older document's version and is saved") {
    const auto folder = WorkDirectory("expand");
    const auto document = folder / "v6.ui_source.json";
    WriteText(document, SourceNaming("ui.ttf", "logo.png", "icon.png"));
    Editor editor;
    REQUIRE(editor.Open(Utf8(document)));
    REQUIRE(editor.Document().version == 6);
    REQUIRE(editor.SetDeclarations(R"({"design_canvas": {"size": [1280.0, 720.0], "scale_mode": "expand"}})"));
    CHECK_MESSAGE(editor.Document().version == 7, "[ui-editor-expand] " << editor.Document().version);
    REQUIRE(editor.Save());
    Editor again;
    REQUIRE(again.Open(Utf8(document)));
    CHECK_MESSAGE(again.Document().designCanvas.scaleMode == Ui::UiScaleMode::Expand, "[ui-editor-expand] not saved");
    CHECK(again.Document().version == 7);
}

TEST_CASE("A frame written into an element raises an older document's version and is saved") {
    const auto folder = WorkDirectory("frame");
    const auto document = folder / "v6.ui_source.json";
    WriteText(document, SourceNaming("ui.ttf", "logo.png", "icon.png"));
    Editor editor;
    REQUIRE(editor.Open(Utf8(document)));
    REQUIRE(editor.Document().version == 6);
    auto panel = editor.AddElement("main", std::nullopt, "panel");
    REQUIRE(panel);
    std::string text = *editor.ElementText("main", *panel);
    text.insert(text.rfind('}'), R"(, "radius": 12, "border": {"width": [0, 0, 0, 2], "color": {"color": "white"}})");
    REQUIRE(editor.SetElement("main", *panel, text));
    CHECK_MESSAGE(editor.Document().version == 9, "[ui-editor-frame] " << editor.Document().version);
    REQUIRE(editor.Save());
    Editor again;
    REQUIRE(again.Open(Utf8(document)));
    CHECK(again.Document().version == 9);
    const auto& children = again.Document().canvases.front().children;
    const auto saved = std::find_if(children.begin(), children.end(), [&](const Ui::UiElement& child) { return child.id == *panel; });
    REQUIRE(saved != children.end());
    REQUIRE_MESSAGE(saved->border, "[ui-editor-frame] not saved");
    CHECK(saved->border->width == std::array<float, 4>{0.0F, 0.0F, 0.0F, 2.0F});
    CHECK(saved->radius == std::array<float, 4>{12.0F, 12.0F, 12.0F, 12.0F});
}

TEST_CASE("An anchor read from a binding raises an older document's version and is saved") {
    const auto folder = WorkDirectory("anchor");
    const auto document = folder / "v6.ui_source.json";
    WriteText(document, SourceNaming("ui.ttf", "logo.png", "icon.png"));
    Editor editor;
    REQUIRE(editor.Open(Utf8(document)));
    REQUIRE(editor.Document().version == 6);
    // The slider declares the number binding the panel reads.
    auto slider = editor.AddElement("main", std::nullopt, "horizontal_slider");
    REQUIRE(slider);
    REQUIRE_FALSE(editor.Document().bindings.empty());
    const Ui::UiValueReference share{Ui::UiValueReferenceKind::Binding, editor.Document().bindings.back().id};
    REQUIRE(editor.SetElement("main", *slider, R"({"type": "panel", "id": "bar", "rect": {"anchor_max": [{"binding": ")" +
                                                   share.id + R"("}, 1]}})"));
    CHECK_MESSAGE(editor.Document().version == 10, "[ui-editor-anchor] " << editor.Document().version);
    REQUIRE(editor.Save());
    Editor again;
    REQUIRE(again.Open(Utf8(document)));
    CHECK(again.Document().version == 10);
    const auto& children = again.Document().canvases.front().children;
    const auto saved = std::find_if(children.begin(), children.end(), [](const Ui::UiElement& child) { return child.id == "bar"; });
    REQUIRE(saved != children.end());
    CHECK_MESSAGE(saved->rect.anchorMaxSources[0] == share, "[ui-editor-anchor] not saved");
}

TEST_CASE("A picture read from a binding names no file: its broken reference goes, and it is saved as written") {
    const auto folder = WorkDirectory("picture");
    const auto document = folder / "v6.ui_source.json";
    WriteText(document, SourceNaming("ui.ttf", "/not-relative.png", "icon.png"));
    Editor editor;
    REQUIRE(editor.Open(Utf8(document)));
    REQUIRE(editor.BrokenReferences().size() == 1);
    // The text field declares the string binding the image reads.
    REQUIRE(editor.AddElement("main", std::nullopt, "text_field"));
    REQUIRE_FALSE(editor.Document().bindings.empty());
    const Ui::UiValueReference icon{Ui::UiValueReferenceKind::Binding, editor.Document().bindings.back().id};
    const std::string read = R"({"type": "image", "id": "logo", "texture_asset": {"binding": ")" + icon.id + R"("}})";
    REQUIRE(editor.SetElement("main", "logo", read));
    CHECK_MESSAGE(editor.Document().version == 11, "[ui-editor-picture] " << editor.Document().version);
    CHECK_MESSAGE(editor.BrokenReferences().empty(), "[ui-editor-picture]");
    CHECK_MESSAGE(editor.MissingFiles().size() == 2, "[ui-editor-picture] the font and the row's icon");
    CHECK_FALSE_MESSAGE(editor.ChooseFile(PathField::OfTexture("main", "logo"), "a.png"), "[ui-editor-picture] it has no file");
    REQUIRE(editor.Save());
    Editor again;
    REQUIRE(again.Open(Utf8(document)));
    const UiElement& saved = Main(again).children.front();
    CHECK_MESSAGE(saved.textureSource == icon, "[ui-editor-picture] not saved");
    CHECK(saved.textureAsset.empty());
    // A file given in its place is one again.
    REQUIRE(again.SetElement("main", "logo", R"({"type": "image", "id": "logo", "texture_asset": "a.png"})"));
    CHECK_FALSE(Main(again).children.front().textureSource);
    CHECK(again.ChooseFile(PathField::OfTexture("main", "logo"), Utf8(folder / "b.png")));
}

TEST_CASE("A removed element takes everything below it, and their ids leave the focus order") {
    Editor editor = Chosen();
    auto panel = editor.AddElement("main", std::nullopt, "panel");
    REQUIRE(panel);
    auto button = editor.AddElement("main", *panel, "button");
    REQUIRE(button);
    auto other = editor.AddElement("main", std::nullopt, "button");
    REQUIRE(other);
    REQUIRE(editor.SetCanvas("main", R"({"backdrop_color": "transparent", "focus_order": ["button_1", "button_2"],
                                         "default_focus": "button_1"})"));
    REQUIRE(editor.RemoveElement("main", *panel));
    CHECK(Ids(Main(editor).children) == std::vector<std::string>{*other});
    CHECK(Main(editor).focusOrder == std::vector<std::string>{*other});
    CHECK_FALSE(Main(editor).defaultFocus.has_value());
    CHECK(editor.RemoveElement("main", *panel).error().code == ErrorCode::UnknownElement);
    CHECK(editor.SaveAs(Utf8(WorkDirectory("remove") / "menu.ui_source.json")));
}

TEST_CASE("An element moves into another or the canvas, at a place, but not into itself") {
    Editor editor;
    auto a = editor.AddElement("main", std::nullopt, "panel");
    auto b = editor.AddElement("main", std::nullopt, "panel");
    auto c = editor.AddElement("main", std::nullopt, "panel");
    REQUIRE((a && b && c));
    auto child = editor.AddElement("main", *a, "text");
    REQUIRE(child);
    REQUIRE(editor.MoveElement("main", *c, std::nullopt, 0));
    CHECK(Ids(Main(editor).children) == std::vector<std::string>{*c, *a, *b});
    REQUIRE(editor.MoveElement("main", *b, *a, std::nullopt));
    CHECK(Ids(Main(editor).children) == std::vector<std::string>{*c, *a});
    CHECK(Ids(Main(editor).children[1].children) == std::vector<std::string>{*child, *b});
    REQUIRE(editor.MoveElement("main", *b, *a, 0));
    CHECK(Ids(Main(editor).children[1].children) == std::vector<std::string>{*b, *child});
    CHECK(editor.MoveElement("main", *a, *b, std::nullopt).error().code == ErrorCode::InvalidValue);
    CHECK(editor.MoveElement("main", *a, *a, std::nullopt).error().code == ErrorCode::InvalidValue);
    CHECK(editor.MoveElement("main", *c, std::nullopt, 3).error().code == ErrorCode::InvalidValue);
    CHECK(Ids(Main(editor).children) == std::vector<std::string>{*c, *a});
}

TEST_CASE("Copy and paste: new ids, right after the element, focusable ones into the focus order") {
    Editor editor = Chosen();
    auto panel = editor.AddElement("main", std::nullopt, "panel");
    REQUIRE(panel);
    auto button = editor.AddElement("main", *panel, "button");
    REQUIRE(button);
    auto list = editor.AddElement("main", std::nullopt, "fixed_step_list");
    REQUIRE(list);
    CHECK_FALSE(editor.HasClipboard());
    CHECK(editor.PasteElement("main", std::nullopt).error().code == ErrorCode::InvalidValue);
    CHECK(editor.CopyElement("main", "missing").error().code == ErrorCode::UnknownElement);
    REQUIRE(editor.CopyElement("main", *panel));

    auto first = editor.PasteElement("main", *panel);
    REQUIRE(first);
    CHECK(*first == *panel + "_copy_1");
    CHECK(Ids(Main(editor).children) == std::vector<std::string>{*panel, *first, *list});
    CHECK(Main(editor).children[1].children[0].id == *button + "_copy_1");
    CHECK(Main(editor).focusOrder == std::vector<std::string>{*button, *button + "_copy_1"});
    CHECK(editor.PasteElement("main", *panel).value() == *panel + "_copy_2");
    // After a nested element: into its parent.
    REQUIRE(editor.CopyElement("main", *button));
    auto nested = editor.PasteElement("main", *button);
    REQUIRE(nested);
    CHECK(*nested == *button + "_copy_3");
    CHECK(Ids(Main(editor).children[0].children) == std::vector<std::string>{*button, *nested});
    // With nothing after: the end of the canvas; a list's template gets new ids too.
    REQUIRE(editor.CopyElement("main", *list));
    auto copy = editor.PasteElement("main", std::nullopt);
    REQUIRE(copy);
    CHECK(Main(editor).children.back().id == *copy);
    CHECK(Main(editor).children.back().itemTemplate[0].id != Main(editor).children[3].itemTemplate[0].id);
    CHECK(editor.PasteElement("missing", std::nullopt).error().code == ErrorCode::UnknownElement);
    CHECK_MESSAGE(editor.SaveAs(Utf8(WorkDirectory("clipboard") / "menu.ui_source.json")),
                  "the document stays valid after every paste");
    // Duplicate is a copy right after the element.
    auto duplicate = editor.DuplicateElement("main", *panel);
    REQUIRE(duplicate);
    CHECK(Main(editor).children[1].id == *duplicate);
}

TEST_CASE("A copy keeps its images' broken references under the new ids") {
    Editor editor;
    auto image = editor.AddElement("main", std::nullopt, "image");
    REQUIRE(image);
    REQUIRE(editor.CopyElement("main", *image));
    auto pasted = editor.PasteElement("main", std::nullopt);
    REQUIRE(pasted);
    const auto broken = editor.BrokenReferences();
    REQUIRE(broken.size() == 3);
    CHECK(broken[2].where == "canvases.main." + *pasted + ".texture_asset");
    CHECK(broken[2].problem == kNotChosenProblem);
}

TEST_CASE("Canvases are added, renamed and removed") {
    Editor editor;
    CHECK(editor.AddCanvas() == "canvas.1");
    CHECK(editor.AddCanvas() == "canvas.2");
    CHECK(editor.RenameCanvas("canvas.1", "canvas.2").error().code == ErrorCode::InvalidValue);
    REQUIRE(editor.RenameCanvas("canvas.1", "settings"));
    CHECK(editor.Document().canvases[1].id == "settings");
    REQUIRE(editor.RemoveCanvas("canvas.2"));
    CHECK(editor.Document().canvases.size() == 2);
    CHECK(editor.RemoveCanvas("canvas.2").error().code == ErrorCode::UnknownElement);
}

TEST_CASE("An element's members are set from its gyo.ui object, checked by the codec") {
    Editor editor;
    auto button = editor.AddElement("main", std::nullopt, "button");
    REQUIRE(button);
    auto text = editor.ElementText("main", *button);
    REQUIRE(text);
    CHECK(text->find(R"("literal": "Button")") != std::string::npos);
    std::string changed = *text;
    changed.replace(changed.find(R"("literal": "Button")"), 19, R"("literal": "Start")");
    REQUIRE(editor.SetElement("main", *button, changed));
    CHECK(Main(editor).children[0].text.literal == "Start");

    // A new id is renamed in the focus order.
    changed.replace(changed.find(R"("id": "button_1")"), 16, R"("id": "start")");
    REQUIRE(editor.SetElement("main", *button, changed));
    CHECK(Main(editor).focusOrder == std::vector<std::string>{"start"});
    // The codec refuses what gyo.ui does not take: a colour not declared, a member it does not know.
    std::string undeclared = changed;
    undeclared.replace(undeclared.find(R"("normal": "button")"), 18, R"("normal": "nothing")");
    CHECK(editor.SetElement("main", "start", undeclared).error().code == ErrorCode::InvalidDocument);
    CHECK(editor.SetElement("main", "start", "[1]").error().code == ErrorCode::InvalidValue);
    CHECK(editor.SetElement("main", "start", R"({"type": "panel", "id": "x", "children": []})").error().code ==
          ErrorCode::InvalidValue);
    // An id another element of the canvas has.
    auto other = editor.AddElement("main", std::nullopt, "panel");
    REQUIRE(other);
    std::string taken = changed;
    taken.replace(taken.find(R"("id": "start")"), 13, R"("id": "panel_1")");
    CHECK(editor.SetElement("main", "start", taken).error().code == ErrorCode::InvalidValue);
    // A kind that is not focusable leaves the focus order.
    auto panelText = editor.ElementText("main", *other);
    REQUIRE(panelText);
    std::string asPanel = *panelText;
    asPanel.replace(asPanel.find(R"("id": "panel_1")"), 15, R"("id": "start")");
    REQUIRE(editor.SetElement("main", "start", asPanel));
    CHECK(Main(editor).focusOrder.empty());
    CHECK(Main(editor).children[0].type == Ui::UiElementType::Panel);
}

TEST_CASE("A list set without its template keeps it; an element keeps its children") {
    Editor editor;
    auto list = editor.AddElement("main", std::nullopt, "fixed_step_list");
    REQUIRE(list);
    auto child = editor.AddElement("main", *list, "panel");
    REQUIRE(child);
    const std::string templateId = Main(editor).children[0].itemTemplate.at(0).id;
    REQUIRE(editor.SetElement("main", *list, R"({"type": "fixed_step_list", "id": "list_1",
        "rect": {"anchor_min": [0.0, 0.0], "anchor_max": [0.0, 0.0], "pivot": [0.0, 0.0], "position": [0.0, 0.0],
                 "size_delta": [10.0, 10.0]},
        "binding": "binding.list.1", "max_items": 3, "item_step": [0.0, 20.0]})"));
    CHECK(Main(editor).children[0].maxItems == 3);
    CHECK(Main(editor).children[0].itemTemplate.at(0).id == templateId);
    CHECK(Ids(Main(editor).children[0].children) == std::vector<std::string>{*child});
}

TEST_CASE("The declarations and a canvas's members are set from their gyo.ui members") {
    Editor editor;
    auto declarations = editor.DeclarationsText();
    REQUIRE(declarations);
    CHECK(declarations->find(R"("default_font": "default")") != std::string::npos);
    REQUIRE(editor.SetDeclarations(R"({"colors": {"transparent": "#00000000", "ink": "#101010FF"}})"));
    CHECK(editor.Document().colors.contains("ink"));
    CHECK_FALSE(editor.Document().colors.contains("white"));
    CHECK(editor.SetDeclarations(R"({"canvases": []})").error().code == ErrorCode::InvalidValue);
    CHECK(editor.SetDeclarations(R"({"default_font": "nothing"})").error().code == ErrorCode::InvalidDocument);
    // A font alias whose text did not change keeps its mark; a new one is a file.
    REQUIRE(editor.SetDeclarations(R"({"fonts": {"default": "font.ttf", "title": ")" + Utf8(kFont) + R"("}})"));
    REQUIRE(editor.BrokenReferences().size() == 1);
    CHECK(editor.BrokenReferences()[0].where == "fonts.default");
    CHECK(editor.Document().fonts.at("title") == AbsolutePath(Utf8(kFont)).value());

    REQUIRE(editor.SetCanvas("main", R"({"backdrop_color": "ink", "focus_order": []})"));
    CHECK(Main(editor).backdropColor == "ink");
    auto canvasText = editor.CanvasText("main");
    REQUIRE(canvasText);
    CHECK(canvasText->find(R"("backdrop_color": "ink")") != std::string::npos);
    CHECK(canvasText->find(R"("id")") == std::string::npos);
    CHECK(editor.SetCanvas("main", R"({"id": "x"})").error().code == ErrorCode::InvalidValue);
    CHECK(editor.SetCanvas("main", R"({"backdrop_color": "nothing", "focus_order": []})").error().code ==
          ErrorCode::InvalidDocument);
}
