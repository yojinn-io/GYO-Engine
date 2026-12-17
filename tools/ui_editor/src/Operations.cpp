#include "ui_editor/Operations.hpp"

#include "ui_editor/Commands.hpp"
#include "ui_editor/ElementKinds.hpp"

#include "ElementTree.hpp"

#include "engine/base/Error.hpp"
#include "engine/json/Writer.hpp"
#include "engine/shell/ObjectText.hpp"

#include <array>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace ui_editor {
namespace {

namespace Base = GYO::Engine::Base;
namespace Json = GYO::Engine::Json;
namespace Shell = GYO::Engine::Shell;
namespace Math = GYO::Engine::Math;
namespace Ui = GYO::Engine::Ui;
using Shell::Effect;
using Shell::ValueShape;
using Reply = Result<Shell::Reply>;

using Shell::Optional;
using Shell::Positional;
using Shell::Required;

// The reply: the text, and the members write writes into the data object.
template <class Write>
Reply Answer(std::string text, Write&& write) {
    auto data = Shell::ObjectText(std::forward<Write>(write));
    if (!data) {
        return Base::Err(Error::Make(ErrorCode::WriteFailed, "the reply's data could not be written",
                                     Base::Describe(data.error())));
    }
    return Shell::Reply{.text = std::move(text), .data = std::move(data).value()};
}

// What the editor cannot show after a change: the broken references and the files not found.
std::string Notes(const Editor& editor) {
    std::string notes;
    const auto count = [](const std::size_t n, const char* what) {
        return std::to_string(n) + " " + what + (n == 1 ? "" : "s");
    };
    if (const std::size_t broken = editor.BrokenReferences().size(); broken > 0) notes += count(broken, "broken reference");
    if (const std::size_t missing = editor.MissingFiles().size(); missing > 0) {
        notes += (notes.empty() ? "" : "; ") + count(missing, "file") + " not found";
    }
    return notes.empty() ? notes : " (" + notes + ")";
}

// A change done: its text, the notes, whether the document is unsaved, and the id it answers with when it has one.
Reply Changed(const Editor& editor, std::string text, const std::optional<std::string>& id = std::nullopt) {
    return Answer(std::move(text) + Notes(editor), [&](Json::Writer& writer) {
        if (id) {
            writer.Key("id");
            writer.String(*id);
        }
        writer.Key("unsaved");
        writer.Bool(editor.Unsaved());
    });
}

Reply ChangedBy(const Editor& editor, Result<void> done, std::string text) {
    if (!done) return Base::Err(std::move(done).error());
    return Changed(editor, std::move(text));
}

Reply Made(const Editor& editor, Result<std::string> id, const std::string& text) {
    if (!id) return Base::Err(std::move(id).error());
    return Changed(editor, text + " " + *id, *id);
}

std::optional<std::string_view> OptionalString(const Shell::Arguments& arguments, const std::string_view name) {
    if (!arguments.Has(name)) return std::nullopt;
    return arguments.String(name);
}

std::string String(const Shell::Arguments& arguments, const std::string_view name) {
    return std::string(arguments.String(name));
}

std::vector<std::string> KindNames() {
    std::vector<std::string> names;
    for (const ElementKind& kind : ElementKinds()) names.emplace_back(kind.type);
    return names;
}

// A two-number array checked as ui.set_rect's parameters are.
Math::Vec2 Vec2Of(const Json::ArrayView items) {
    std::array<float, 2> values{};
    std::size_t at = 0;
    for (const Json::Value item : items) values[at++] = static_cast<float>(*item.AsDouble());
    return {values[0], values[1]};
}

void WriteElements(Json::Writer& writer, const std::vector<UiElement>& elements) {
    writer.BeginArray();
    for (const UiElement& element : elements) {
        writer.BeginObject();
        writer.Key("id");
        writer.String(element.id);
        writer.Key("type");
        writer.String(KindOf(element.type).type);
        writer.Key("children");
        WriteElements(writer, element.children);
        writer.EndObject();
    }
    writer.EndArray();
}

} // namespace

// The handlers, named apart from the core's functions of the same name.
namespace handlers {
namespace {

// ---- the command line's commands

Reply Info(Editor&, const Shell::Arguments& arguments) {
    auto text = InfoText(String(arguments, key::kFile));
    if (!text) return Base::Err(std::move(text).error());
    return Answer(std::move(text).value(), [](Json::Writer&) {});
}

Reply Validate(Editor&, const Shell::Arguments& arguments) {
    auto text = ValidateText(String(arguments, key::kFile));
    if (!text) return Base::Err(std::move(text).error());
    return Answer(std::move(text).value(), [](Json::Writer&) {});
}

Reply Roundtrip(Editor&, const Shell::Arguments& arguments) {
    auto text = RoundtripText(String(arguments, key::kDocument));
    if (!text) return Base::Err(std::move(text).error());
    return Answer(std::move(text).value(), [](Json::Writer&) {});
}

// ---- files

Reply Open(Editor& editor, const Shell::Arguments& arguments) {
    const std::string path = String(arguments, key::kPath);
    if (auto opened = editor.Open(path); !opened) return Base::Err(std::move(opened).error());
    return Changed(editor, (editor.ImportedFrom().empty() ? "Opened " : "Imported a game's gyo.ui ") + path);
}

Reply New(Editor& editor, const Shell::Arguments&) {
    editor.New();
    return Changed(editor, "New document");
}

Reply Save(Editor& editor, const Shell::Arguments& arguments) {
    auto saved = arguments.Has(key::kPath) ? editor.SaveAs(String(arguments, key::kPath)) : editor.Save();
    if (!saved) return Base::Err(std::move(saved).error());
    return Changed(editor, "Saved " + editor.DocumentPath());
}

// ---- the elements

Reply AddElement(Editor& editor, const Shell::Arguments& arguments) {
    const std::string kind = String(arguments, key::kKind);
    return Made(editor, editor.AddElement(arguments.String(key::kCanvas), OptionalString(arguments, key::kParent), kind),
                "Added " + kind);
}

Reply RemoveElement(Editor& editor, const Shell::Arguments& arguments) {
    const std::string id = String(arguments, key::kElement);
    return ChangedBy(editor, editor.RemoveElement(arguments.String(key::kCanvas), id), "Removed " + id);
}

Reply MoveElement(Editor& editor, const Shell::Arguments& arguments) {
    const std::string id = String(arguments, key::kElement);
    const std::optional<std::size_t> index =
        arguments.Has(key::kIndex) ? std::optional<std::size_t>(static_cast<std::size_t>(arguments.Integer(key::kIndex)))
                                   : std::nullopt;
    return ChangedBy(editor, editor.MoveElement(arguments.String(key::kCanvas), id, OptionalString(arguments, key::kParent), index),
                     "Moved " + id);
}

Reply DuplicateElement(Editor& editor, const Shell::Arguments& arguments) {
    return Made(editor, editor.DuplicateElement(arguments.String(key::kCanvas), arguments.String(key::kElement)),
                "Duplicated as");
}

Reply CopyElement(Editor& editor, const Shell::Arguments& arguments) {
    const std::string id = String(arguments, key::kElement);
    if (auto copied = editor.CopyElement(arguments.String(key::kCanvas), id); !copied) return Base::Err(std::move(copied).error());
    return Answer("Copied " + id, [](Json::Writer&) {});
}

Reply PasteElement(Editor& editor, const Shell::Arguments& arguments) {
    return Made(editor, editor.PasteElement(arguments.String(key::kCanvas), OptionalString(arguments, key::kAfter)),
                "Pasted");
}

Reply SetElement(Editor& editor, const Shell::Arguments& arguments) {
    const std::string id = String(arguments, key::kElement);
    return ChangedBy(editor, editor.SetElement(arguments.String(key::kCanvas), id, arguments.String(key::kValue)),
                     "Set " + id);
}

Reply SetRect(Editor& editor, const Shell::Arguments& arguments) {
    const std::string canvasId = String(arguments, key::kCanvas);
    const std::string id = String(arguments, key::kElement);
    // The members not given keep their values; an element that is not there is the Editor's to tell.
    Ui::UiRectTransform rect;
    if (const UiCanvas* canvas = detail::FindCanvas(editor.Document(), canvasId)) {
        if (const UiElement* element = detail::FindElement(canvas->children, id)) rect = element->rect;
    }
    const std::pair<std::string_view, Math::Vec2*> members[]{{key::kAnchorMin, &rect.anchorMin},
                                                            {key::kAnchorMax, &rect.anchorMax},
                                                            {key::kPivot, &rect.pivot},
                                                            {key::kPosition, &rect.position},
                                                            {key::kSizeDelta, &rect.sizeDelta}};
    for (const auto& [name, member] : members) {
        if (arguments.Has(name)) *member = Vec2Of(arguments.Array(name));
    }
    if (auto set = editor.SetElementRect(canvasId, id, rect); !set) return Base::Err(std::move(set).error());
    // A rect names no file: the notes (which look for the files) are not read again, a drag calling it every frame.
    return Answer("Set the rect of " + id, [&](Json::Writer& writer) {
        writer.Key("unsaved");
        writer.Bool(editor.Unsaved());
    });
}

// ---- the canvases and declarations

Reply AddCanvas(Editor& editor, const Shell::Arguments&) {
    const std::string id = editor.AddCanvas();
    return Changed(editor, "Added canvas " + id, id);
}

Reply RemoveCanvas(Editor& editor, const Shell::Arguments& arguments) {
    const std::string id = String(arguments, key::kCanvas);
    return ChangedBy(editor, editor.RemoveCanvas(id), "Removed canvas " + id);
}

Reply RenameCanvas(Editor& editor, const Shell::Arguments& arguments) {
    const std::string to = String(arguments, key::kTo);
    return ChangedBy(editor, editor.RenameCanvas(arguments.String(key::kCanvas), to), "Renamed the canvas " + to);
}

Reply SetCanvas(Editor& editor, const Shell::Arguments& arguments) {
    const std::string id = String(arguments, key::kCanvas);
    return ChangedBy(editor, editor.SetCanvas(id, arguments.String(key::kValue)), "Set canvas " + id);
}

Reply SetDeclarations(Editor& editor, const Shell::Arguments& arguments) {
    return ChangedBy(editor, editor.SetDeclarations(arguments.String(key::kValue)), "Set the declarations");
}

Reply ChooseFile(Editor& editor, const Shell::Arguments& arguments) {
    const bool font = arguments.Has(key::kFont);
    const bool image = arguments.Has(key::kCanvas) && arguments.Has(key::kElement);
    if (font == image || (font && (arguments.Has(key::kCanvas) || arguments.Has(key::kElement)))) {
        return Base::Err(Error::Make(ErrorCode::InvalidValue, "either a font alias, or an image's canvas and element"));
    }
    const PathField field = font ? PathField::OfFont(String(arguments, key::kFont))
                                 : PathField::OfTexture(String(arguments, key::kCanvas), String(arguments, key::kElement));
    const std::string path = String(arguments, key::kPath);
    return ChangedBy(editor, editor.ChooseFile(field, path), "Chose " + path);
}

// ---- history and state

Reply Undo(Editor& editor, const Shell::Arguments&) {
    const bool undone = editor.Undo();
    return Answer(undone ? "Undone" : "Nothing to undo", [&](Json::Writer& writer) {
        writer.Key("changed");
        writer.Bool(undone);
        writer.Key("unsaved");
        writer.Bool(editor.Unsaved());
    });
}

Reply Redo(Editor& editor, const Shell::Arguments&) {
    const bool redone = editor.Redo();
    return Answer(redone ? "Redone" : "Nothing to redo", [&](Json::Writer& writer) {
        writer.Key("changed");
        writer.Bool(redone);
        writer.Key("unsaved");
        writer.Bool(editor.Unsaved());
    });
}

Reply Inspect(Editor& editor, const Shell::Arguments&) {
    const UiDocument& document = editor.Document();
    std::string text = "Document " + (editor.DocumentPath().empty() ? std::string("(not saved)") : editor.DocumentPath()) +
                       "; " + std::to_string(document.canvases.size()) + " canvases" +
                       (editor.Unsaved() ? "; unsaved" : "") + Notes(editor);
    return Answer(std::move(text), [&](Json::Writer& writer) {
        writer.Key("document_path");
        writer.String(editor.DocumentPath());
        writer.Key("imported_from");
        writer.String(editor.ImportedFrom());
        writer.Key("version");
        writer.Uint(document.version);
        writer.Key("fonts");
        writer.BeginObject();
        for (const auto& [alias, path] : document.fonts) {
            writer.Key(alias);
            writer.String(path);
        }
        writer.EndObject();
        writer.Key("canvases");
        writer.BeginArray();
        for (const UiCanvas& canvas : document.canvases) {
            writer.BeginObject();
            writer.Key("id");
            writer.String(canvas.id);
            writer.Key("focus_order");
            writer.BeginArray();
            for (const std::string& id : canvas.focusOrder) writer.String(id);
            writer.EndArray();
            writer.Key("elements");
            WriteElements(writer, canvas.children);
            writer.EndObject();
        }
        writer.EndArray();
        writer.Key("missing_files");
        writer.BeginArray();
        for (const std::string& file : editor.MissingFiles()) writer.String(file);
        writer.EndArray();
        writer.Key("broken_references");
        writer.BeginArray();
        for (const BrokenReference& broken : editor.BrokenReferences()) {
            writer.BeginObject();
            writer.Key("where");
            writer.String(broken.where);
            writer.Key("reference");
            writer.String(broken.reference);
            writer.Key("problem");
            writer.String(broken.problem);
            writer.EndObject();
        }
        writer.EndArray();
        writer.Key("can_undo");
        writer.Bool(editor.CanUndo());
        writer.Key("can_redo");
        writer.Bool(editor.CanRedo());
        writer.Key("unsaved");
        writer.Bool(editor.Unsaved());
    });
}

} // namespace
} // namespace handlers

void AddOperations(OperationTable& table) {
    const auto canvas = [] { return Required(std::string(key::kCanvas), ValueShape::String(), "The canvas's id"); };
    const auto element = [] { return Required(std::string(key::kElement), ValueShape::String(), "The element's id in the canvas"); };
    table.Add({.name = std::string(op::kInfo),
               .description = "Describe a document (.ui_source.json) or a game's gyo.ui: its fonts, canvases and "
                              "elements, its broken references and the files it names that are not there.",
               .parameters = {Positional(std::string(key::kFile), "The document or the game's gyo.ui; only read")},
               .effect = Effect::ReadOnly},
              &handlers::Info);
    table.Add({.name = std::string(op::kValidate),
               .description = "Check a document (.ui_source.json) or a game's gyo.ui as the editor opens it: the outer "
                              "object, the gyo.ui document by the ui Module's codec, its paths.",
               .parameters = {Positional(std::string(key::kFile), "The document or the game's gyo.ui; only read")},
               .effect = Effect::ReadOnly},
              &handlers::Validate);
    table.Add({.name = std::string(op::kRoundtrip),
               .description = "Read a document and write it again in memory: whether the text comes back byte for byte.",
               .parameters = {Positional(std::string(key::kDocument), "The document (.ui_source.json); only read")},
               .effect = Effect::ReadOnly},
              &handlers::Roundtrip);
    table.Add({.name = std::string(op::kOpen),
               .description = "Open a document (.ui_source.json), or import a game's gyo.ui (a document not saved "
                              "anywhere, its fonts and images to be chosen as files).",
               .parameters = {Required(std::string(key::kPath), ValueShape::String(), "The document or the game's gyo.ui")},
               .effect = Effect::ChangesState},
              &handlers::Open);
    table.Add({.name = std::string(op::kNew),
               .description = "A new document, not saved anywhere; its font is to be chosen as a file.",
               .parameters = {},
               .effect = Effect::ChangesState},
              &handlers::New);
    table.Add({.name = std::string(op::kSave),
               .description = "Save the document as a gyo.ui_source: to its own file (refused when the file changed "
                              "since it was opened or saved), or to path, which is then its file.",
               .parameters = {Optional(std::string(key::kPath), ValueShape::String(),
                                       "Where to save, a name ending in .ui_source.json (default: the document's file)")},
               .effect = Effect::WritesOutside},
              &handlers::Save);
    table.Add({.name = std::string(op::kAddElement),
               .description = "Add an element of a kind, with its defaults, at the end of the canvas or of an element's "
                              "children.",
               .parameters = {canvas(),
                              Required(std::string(key::kKind), ValueShape::Choice(KindNames()), "The element's kind"),
                              Optional(std::string(key::kParent), ValueShape::String(), "The element it goes in (default: the canvas)")},
               .effect = Effect::ChangesState},
              &handlers::AddElement);
    table.Add({.name = std::string(op::kRemoveElement),
               .description = "Remove an element and everything below it.",
               .parameters = {canvas(), element()},
               .effect = Effect::ChangesState},
              &handlers::RemoveElement);
    table.Add({.name = std::string(op::kMoveElement),
               .description = "Move an element into another element or the canvas, at a place among its children.",
               .parameters = {canvas(), element(),
                              Optional(std::string(key::kParent), ValueShape::String(), "The element it goes in (default: the canvas)"),
                              Optional(std::string(key::kIndex), ValueShape::Integer(0), "Its place there (default: the end)")},
               .effect = Effect::ChangesState},
              &handlers::MoveElement);
    table.Add({.name = std::string(op::kDuplicateElement),
               .description = "A copy of an element, and everything below it, right after it, its ids made unique.",
               .parameters = {canvas(), element()},
               .effect = Effect::ChangesState},
              &handlers::DuplicateElement);
    table.Add({.name = std::string(op::kCopyElement),
               .description = "Copy an element and everything below it.",
               .parameters = {canvas(), element()},
               .effect = Effect::ChangesState},
              &handlers::CopyElement);
    table.Add({.name = std::string(op::kPasteElement),
               .description = "Paste the element copied, its ids made unique, after an element or at the end of a canvas.",
               .parameters = {canvas(),
                              Optional(std::string(key::kAfter), ValueShape::String(), "The element it goes after (default: the canvas's end)")},
               .effect = Effect::ChangesState},
              &handlers::PasteElement);
    table.Add({.name = std::string(op::kSetElement),
               .description = "Set an element's own members (not its children) from its gyo.ui object, checked by the "
                              "ui Module's codec; a list without a template keeps its template.",
               .parameters = {canvas(), element(),
                              Required(std::string(key::kValue), ValueShape::String(), "The element's gyo.ui object, as JSON text")},
               .effect = Effect::ChangesState},
              &handlers::SetElement);
    const auto vec2 = [](const std::string_view name, const char* what) {
        return Optional(std::string(name), ValueShape::ArrayOf(ValueShape::Number(), 2, 2), what);
    };
    table.Add({.name = std::string(op::kSetRect),
               .description = "Set an element's rect as the canvas's gizmo moves it: its anchors, pivot, position and "
                              "size_delta, each [x, y]; a member not given keeps its value. Not checked until the save.",
               .parameters = {canvas(), element(), vec2(key::kAnchorMin, "The lower anchor (0 to 1 of the parent)"),
                              vec2(key::kAnchorMax, "The upper anchor (0 to 1 of the parent)"),
                              vec2(key::kPivot, "The pivot (0 to 1 of the element)"),
                              vec2(key::kPosition, "The position, in design pixels"),
                              vec2(key::kSizeDelta, "The size beyond the anchors, in design pixels")},
               .effect = Effect::ChangesState},
              &handlers::SetRect);
    table.Add({.name = std::string(op::kAddCanvas),
               .description = "Add an empty canvas.",
               .parameters = {},
               .effect = Effect::ChangesState},
              &handlers::AddCanvas);
    table.Add({.name = std::string(op::kRemoveCanvas),
               .description = "Remove a canvas and its elements.",
               .parameters = {canvas()},
               .effect = Effect::ChangesState},
              &handlers::RemoveCanvas);
    table.Add({.name = std::string(op::kRenameCanvas),
               .description = "Rename a canvas.",
               .parameters = {canvas(), Required(std::string(key::kTo), ValueShape::String(), "Its new id")},
               .effect = Effect::ChangesState},
              &handlers::RenameCanvas);
    table.Add({.name = std::string(op::kSetCanvas),
               .description = "Set a canvas's own members (backdrop, focus order, default focus, cancel action) from "
                              "their gyo.ui object, checked by the ui Module's codec.",
               .parameters = {canvas(),
                              Required(std::string(key::kValue), ValueShape::String(), "The members, as a JSON object's text")},
               .effect = Effect::ChangesState},
              &handlers::SetCanvas);
    table.Add({.name = std::string(op::kSetDeclarations),
               .description = "Set some of the declarations (design_canvas, fonts, default_font, colors, actions, "
                              "bindings) from their gyo.ui members, checked by the ui Module's codec.",
               .parameters = {Required(std::string(key::kValue), ValueShape::String(), "The members, as a JSON object's text")},
               .effect = Effect::ChangesState},
              &handlers::SetDeclarations);
    table.Add({.name = std::string(op::kChooseFile),
               .description = "Choose the file of a font alias, or of an image element.",
               .parameters = {Required(std::string(key::kPath), ValueShape::String(), "The file"),
                              Optional(std::string(key::kFont), ValueShape::String(), "The font alias"),
                              Optional(std::string(key::kCanvas), ValueShape::String(), "The image's canvas"),
                              Optional(std::string(key::kElement), ValueShape::String(), "The image's id")},
               .effect = Effect::ChangesState},
              &handlers::ChooseFile);
    table.Add({.name = std::string(op::kUndo),
               .description = "Undo the last change to the document.",
               .parameters = {},
               .effect = Effect::ChangesState},
              &handlers::Undo);
    table.Add({.name = std::string(op::kRedo),
               .description = "Redo the last change undone.",
               .parameters = {},
               .effect = Effect::ChangesState},
              &handlers::Redo);
    table.Add({.name = std::string(op::kInspect),
               .description = "The document: its file, fonts, canvases and their elements, the broken references, the "
                              "files not found, whether it can undo or redo and whether it is unsaved.",
               .parameters = {},
               .effect = Effect::ReadOnly},
              &handlers::Inspect);
}

OperationTable MakeOperationTable() {
    OperationTable table;
    AddOperations(table);
    return table;
}

std::string_view OperationForCommand(const std::string_view command) {
    if (command == "info") return op::kInfo;
    if (command == "validate") return op::kValidate;
    if (command == "roundtrip") return op::kRoundtrip;
    return {};
}

} // namespace ui_editor
