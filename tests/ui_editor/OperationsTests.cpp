// The UI editor's operations (tools/ui_editor/include/ui_editor/Operations.hpp): a call through the table does what
// the Editor's own call does, the Editor's failures are its errors, an edit answers with the id it made, and every
// operation's arguments have a JSON Schema.
#include "TestSupport.hpp"

#include "ui_editor/Commands.hpp"
#include "ui_editor/Editor.hpp"
#include "ui_editor/Operations.hpp"

#include "engine/base/Error.hpp"
#include "engine/json/Document.hpp"
#include "engine/json/Writer.hpp"
#include "engine/shell/Schema.hpp"
#include "engine/ui/UiDocumentCodec.hpp"

#include <string>
#include <string_view>

using namespace ui_editor;
using namespace ui_editor_tests;

namespace {

namespace Base = GYO::Engine::Base;
namespace Json = GYO::Engine::Json;
namespace Shell = GYO::Engine::Shell;

std::string Quoted(const std::string_view text) {
    std::string out;
    Json::Writer writer(out);
    writer.String(text);
    REQUIRE(writer.Finish().has_value());
    return out;
}

Shell::Reply Called(const OperationTable& table, Editor& editor, const std::string_view name,
                    const std::string_view arguments) {
    auto called = table.CallText(editor, name, arguments);
    REQUIRE_MESSAGE(called.has_value(), (called ? "" : Base::Describe(called.error())));
    REQUIRE_MESSAGE(called->has_value(), (*called ? "" : Base::Describe(called->error())));
    return std::move(*called).value();
}

Error HandlerError(const OperationTable& table, Editor& editor, const std::string_view name,
                   const std::string_view arguments) {
    auto called = table.CallText(editor, name, arguments);
    REQUIRE_MESSAGE(called.has_value(), (called ? "" : Base::Describe(called.error())));
    REQUIRE_FALSE(called->has_value());
    return called->error();
}

// A string member of a reply's data.
std::string Member(const Shell::Reply& reply, const std::string_view name) {
    auto document = Json::Parse(reply.data);
    REQUIRE_MESSAGE(document.has_value(), reply.data);
    const auto value = document->Root().AsObject()->Find(name);
    REQUIRE_MESSAGE(value.has_value(), reply.data);
    return std::string(value->AsString().value());
}

} // namespace

TEST_CASE("A call through the table leaves the editor as the Editor's own call does") {
    const OperationTable table = MakeOperationTable();
    Editor called;
    Editor direct;
    const auto added = Called(table, called, "ui.add_element", R"({"canvas": "main", "kind": "button"})");
    CHECK(Member(added, "id") == "button_1");
    REQUIRE(direct.AddElement("main", std::nullopt, "button"));
    CHECK(CodecText(called.Document()) == CodecText(direct.Document()));

    const std::string text = direct.ElementText("main", "button_1").value();
    std::string changed = text;
    changed.replace(changed.find(R"("literal": "Button")"), 19, R"("literal": "Go")");
    Called(table, called, "ui.set_element",
           R"({"canvas": "main", "element": "button_1", "value": )" + Quoted(changed) + "}");
    REQUIRE(direct.SetElement("main", "button_1", changed));
    CHECK(CodecText(called.Document()) == CodecText(direct.Document()));

    CHECK(Member(Called(table, called, "ui.add_canvas", "{}"), "id") == "canvas.1");
    Called(table, called, "ui.rename_canvas", R"({"canvas": "canvas.1", "to": "options"})");
    Called(table, called, "ui.copy_element", R"({"canvas": "main", "element": "button_1"})");
    CHECK(Member(Called(table, called, "ui.paste_element", R"({"canvas": "options"})"), "id") == "button_1_copy_1");
    Called(table, called, "ui.move_element", R"({"canvas": "main", "element": "button_1", "index": 0})");
    CHECK(Member(Called(table, called, "ui.duplicate_element", R"({"canvas": "main", "element": "button_1"})"), "id") ==
          "button_1_copy_2");
    Called(table, called, "ui.remove_element", R"({"canvas": "main", "element": "button_1_copy_2"})");
    Called(table, called, "ui.set_canvas", R"({"canvas": "options", "value": "{\"backdrop_color\": \"white\", \"focus_order\": []}"})");
    CHECK(called.Document().canvases[1].backdropColor == "white");
    Called(table, called, "ui.set_declarations", R"({"value": "{\"default_font\": \"default\"}"})");
    Called(table, called, "ui.remove_canvas", R"({"canvas": "options"})");
    CHECK(called.Document().canvases.size() == 1);
    CHECK(Called(table, called, "ui.undo", "{}").text == "Undone");
    CHECK(called.Document().canvases.size() == 2);
    CHECK(Called(table, called, "ui.redo", "{}").text == "Redone");
    CHECK(called.Document().canvases.size() == 1);
}

TEST_CASE("ui.set_rect sets the members given, keeps the others, and calls in a transaction are one step") {
    const OperationTable table = MakeOperationTable();
    Editor editor;
    REQUIRE(editor.AddElement("main", std::nullopt, "panel"));
    const auto before = editor.Document().canvases[0].children[0].rect;
    const std::size_t steps = editor.History().Steps();
    editor.BeginEdit();
    Called(table, editor, "ui.set_rect", R"({"canvas": "main", "element": "panel_1", "position": [10, 20]})");
    const auto set = Called(table, editor, "ui.set_rect",
                            R"({"canvas": "main", "element": "panel_1", "position": [11, 21], "size_delta": [30.5, 40]})");
    editor.EndEdit();
    CHECK(set.data == R"({"unsaved":true})");
    const auto& rect = editor.Document().canvases[0].children[0].rect;
    CHECK(rect.position.x == 11.0F);
    CHECK(rect.position.y == 21.0F);
    CHECK(rect.sizeDelta.x == 30.5F);
    CHECK(rect.sizeDelta.y == 40.0F);
    CHECK_MESSAGE((rect.anchorMin.x == before.anchorMin.x && rect.anchorMax.y == before.anchorMax.y &&
                   rect.pivot.x == before.pivot.x),
                  "a member not given keeps its value");
    CHECK_MESSAGE(editor.History().Steps() == steps + 1, "the calls in one transaction are one step");
    REQUIRE(editor.Undo());
    CHECK(editor.Document().canvases[0].children[0].rect.position.x == before.position.x);
    CHECK(HandlerError(table, editor, "ui.set_rect", R"({"canvas": "main", "element": "x", "pivot": [0, 0]})").code ==
          ErrorCode::UnknownElement);
    CHECK_FALSE(table.CallText(editor, "ui.set_rect", R"({"canvas": "main", "element": "panel_1", "pivot": [0]})"));
}

TEST_CASE("ui.set_rect keeps the sources a rect's axes read, and a number set under one changes nothing") {
    const OperationTable table = MakeOperationTable();
    Editor editor;
    // The slider declares the number binding the panel reads.
    REQUIRE(editor.AddElement("main", std::nullopt, "horizontal_slider"));
    REQUIRE_FALSE(editor.Document().bindings.empty());
    const std::string binding = editor.Document().bindings.back().id;
    const auto panel = editor.AddElement("main", std::nullopt, "panel");
    REQUIRE(panel);
    REQUIRE(editor.SetElement("main", *panel, R"({"type": "panel", "id": "bar", "rect": {"anchor_max": [{"binding": ")" +
                                                  binding + R"("}, 1], "position": [0, {"binding": ")" + binding + R"("}]}})"));
    const auto rect = [&]() -> const GYO::Engine::Ui::UiRectTransform& {
        return editor.Document().canvases[0].children.back().rect;
    };
    Called(table, editor, "ui.set_rect", R"({"canvas": "main", "element": "bar", "size_delta": [30, 40]})");
    CHECK(rect().sizeDelta.x == 30.0F);
    REQUIRE_MESSAGE(rect().anchorMaxSources[0], "[ui-editor-anchor] the source is kept");
    CHECK(rect().anchorMaxSources[0]->id == binding);
    CHECK(rect().positionSources[1]);
    // The Inspector's field for the axis read: no refusal, and the document can still be written.
    Called(table, editor, "ui.set_rect", R"({"canvas": "main", "element": "bar", "anchor_max": [1.005, 1]})");
    CHECK(rect().anchorMaxSources[0]);
    CHECK_MESSAGE(GYO::Engine::Ui::UiDocumentCodec::Serialize(editor.Document()), "[ui-editor-anchor]");
}

TEST_CASE("ui.open, ui.choose_file and ui.save open, import and save") {
    const OperationTable table = MakeOperationTable();
    const auto folder = WorkDirectory("operations-save");
    Editor editor;
    const auto imported = Called(table, editor, "ui.open", R"({"path": )" + Quoted(Utf8(kPvpMenu)) + "}");
    CHECK(imported.text.starts_with("Imported a game's gyo.ui"));
    CHECK(imported.text.find("(1 broken reference)") != std::string::npos);
    CHECK(HandlerError(table, editor, "ui.save", "{}").code == ErrorCode::InvalidDocument);
    CHECK(HandlerError(table, editor, "ui.choose_file", R"({"path": "a.ttf"})").code == ErrorCode::InvalidValue);
    CHECK(HandlerError(table, editor, "ui.choose_file", R"({"path": "a.ttf", "font": "ui", "canvas": "main"})").code ==
          ErrorCode::InvalidValue);
    CHECK(HandlerError(table, editor, "ui.choose_file", R"({"path": "a.ttf", "font": "none"})").code ==
          ErrorCode::UnknownElement);
    Called(table, editor, "ui.choose_file", R"({"path": )" + Quoted(Utf8(kFont)) + R"(, "font": "ui"})");
    const std::string path = Utf8(folder / "menu.ui_source.json");
    const auto saved = Called(table, editor, "ui.save", R"({"path": )" + Quoted(path) + "}");
    CHECK(saved.text == "Saved " + path);
    CHECK(saved.data == R"({"unsaved":false})");
    Editor reopened;
    Called(table, reopened, "ui.open", R"({"path": )" + Quoted(path) + "}");
    CHECK(reopened.DocumentPath() == path);
    Called(table, reopened, "ui.new", "{}");
    CHECK(reopened.DocumentPath().empty());
}

TEST_CASE("The Editor's failures are its errors; values outside a parameter are the table's") {
    const OperationTable table = MakeOperationTable();
    Editor editor;
    CHECK(HandlerError(table, editor, "ui.open", R"({"path": "/none/a.ui_source.json"})").code == ErrorCode::ReadFailed);
    CHECK(HandlerError(table, editor, "ui.remove_element", R"({"canvas": "main", "element": "x"})").code ==
          ErrorCode::UnknownElement);
    CHECK(HandlerError(table, editor, "ui.set_element", R"({"canvas": "main", "element": "x", "value": "{}"})").code ==
          ErrorCode::UnknownElement);
    CHECK_FALSE(table.CallText(editor, "ui.add_element", R"({"canvas": "main", "kind": "slider"})"));
    CHECK_FALSE(table.CallText(editor, "ui.move_element", R"({"canvas": "main", "element": "x", "index": -1})"));
    CHECK(editor.Document().canvases[0].children.empty());
}

TEST_CASE("ui.inspect tells the document, its elements and what is not there") {
    const OperationTable table = MakeOperationTable();
    Editor editor;
    Called(table, editor, "ui.add_element", R"({"canvas": "main", "kind": "image"})");
    const auto inspected = Called(table, editor, "ui.inspect", "{}");
    CHECK(inspected.text.find("Document (not saved); 1 canvases") == 0);
    CHECK(inspected.data.find(R"("elements":[{"id":"image_1","type":"image","children":[]}])") != std::string::npos);
    CHECK(inspected.data.find(R"("where":"canvases.main.image_1.texture_asset")") != std::string::npos);
    CHECK(inspected.data.find(R"("can_undo":true)") != std::string::npos);
}

TEST_CASE("ui.info, ui.validate and ui.roundtrip say what the command line prints") {
    const OperationTable table = MakeOperationTable();
    Editor editor;
    const std::string source = Utf8(kPvpMenuSource);
    const auto info = Called(table, editor, "ui.info", R"({"file": )" + Quoted(source) + "}");
    CHECK(info.text == *InfoText(source));
    CHECK(info.text.find("gyo.ui_source, gyo.ui version 2, 2 canvases") != std::string::npos);
    const auto valid = Called(table, editor, "ui.validate", R"({"file": )" + Quoted(Utf8(kPvpMenu)) + "}");
    CHECK(valid.text.find("valid (a game's gyo.ui, opened as an import)") != std::string::npos);
    const auto roundtrip = Called(table, editor, "ui.roundtrip", R"({"document": )" + Quoted(source) + "}");
    CHECK(roundtrip.text.find("byte for byte the same") != std::string::npos);
    CHECK(HandlerError(table, editor, "ui.roundtrip", R"({"document": )" + Quoted(Utf8(kPvpMenu)) + "}").code ==
          ErrorCode::InvalidDocument);
}

TEST_CASE("Every operation's arguments have a JSON Schema that reads back") {
    const OperationTable table = MakeOperationTable();
    for (const Shell::OperationInfo& info : table.Infos()) {
        CAPTURE(info.name);
        CHECK(info.name.rfind("ui.", 0) == 0);
        const auto schema = Shell::InputSchema(info);
        REQUIRE(schema.has_value());
        CHECK(Json::Parse(*schema).has_value());
    }
    CHECK(OperationForCommand("info") == "ui.info");
    CHECK(OperationForCommand("validate") == "ui.validate");
    CHECK(OperationForCommand("roundtrip") == "ui.roundtrip");
    CHECK(OperationForCommand("open").empty());
}
