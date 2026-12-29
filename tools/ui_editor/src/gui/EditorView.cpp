// What the window's parts do alike (EditorState.hpp): the operations' calls, the dialogs, the selection, the edits of
// the selected element, and the preview's pointer.
#include "gui/EditorState.hpp"

#include "ElementTree.hpp"

#include "engine/base/Error.hpp"
#include "engine/base/Log.hpp"
#include "engine/io/path/PathUtils.hpp"
#include "engine/json/Document.hpp"
#include "engine/time/MonotonicClock.hpp"

#include <algorithm>
#include <cstddef>

namespace ui_editor::gui {
namespace {

namespace Base = GYO::Engine::Base;
namespace Json = GYO::Engine::Json;
namespace Math = GYO::Engine::Math;
namespace Picking = GYO::Engine::Picking;
namespace Shell = GYO::Engine::Shell;
namespace Time = GYO::Engine::Time;
namespace Ui = GYO::Engine::Ui;
namespace W = GYO::Engine::Window;

// The preview's own pointer (picking's Custom kind), apart from the window's mouse.
constexpr Picking::PointerId kPreviewPointer{Picking::PointerId::Kind::Custom, 1};

void LogRefused(const std::string_view operation, const std::string& why) {
    Base::Log(Base::LogLevel::Warning, "ui_editor", std::string(operation) + " refused: " + why);
}

void WritePair(Json::Writer& writer, const std::string_view key, const Math::Vec2 value) {
    writer.Key(key);
    writer.BeginArray();
    writer.Double(value.x);
    writer.Double(value.y);
    writer.EndArray();
}

} // namespace

std::optional<std::string> Run(EditorState& state, const std::string_view name,
                               const Shell::ShellResult<std::string>& arguments) {
    const auto refused = [&](const std::string& why) -> std::optional<std::string> {
        LogRefused(name, why);
        state.status = std::string(name) + " refused: " + why;
        return std::nullopt;
    };
    if (!arguments) return refused(Base::Describe(arguments.error()));
    auto called = state.operations.CallText(*state.editor, name, *arguments);
    if (!called) return refused(Base::Describe(called.error()));
    if (!*called) return refused(Base::Describe(called->error()));
    state.status = std::move((*called)->text);
    return std::move((*called)->data);
}

Shell::ShellResult<std::string> NoArguments() {
    return ArgumentsOf([](Json::Writer&) {});
}

void Member(Json::Writer& writer, const std::string_view key, const std::string_view value) {
    writer.Key(key);
    writer.String(value);
}

Shell::ShellResult<std::string> PathArgument(const std::string_view path) {
    return ArgumentsOf([&](Json::Writer& writer) { Member(writer, key::kPath, path); });
}

std::optional<std::string> IdOf(const std::optional<std::string>& data) {
    if (!data) return std::nullopt;
    const auto document = Json::Parse(*data);
    if (!document) return std::nullopt;
    const auto object = document->Root().AsObject();
    if (!object) return std::nullopt;
    const auto id = object->Find("id");
    if (!id) return std::nullopt;
    const auto text = id->AsString();
    if (!text) return std::nullopt;
    return std::string(*text);
}

GizmoRect GizmoRectOf(const Ui::UiRectTransform& rect) {
    return {rect.anchorMin, rect.anchorMax, rect.pivot, rect.position, rect.sizeDelta};
}

Ui::UiRectTransform WithGizmoRect(Ui::UiRectTransform rect, const GizmoRect& gizmo) {
    rect.anchorMin = gizmo.anchorMin;
    rect.anchorMax = gizmo.anchorMax;
    rect.pivot = gizmo.pivot;
    rect.position = gizmo.position;
    rect.sizeDelta = gizmo.sizeDelta;
    return rect;
}

void CheckFiles(EditorState& state, const double now) {
    FileChecks& files = state.files;
    const std::uint64_t revision = state.editor->Revision();
    const bool due = now - files.checkedAt >= FileChecks::kRecheckSeconds;
    if (files.revision == revision && !due) return;
    files.revision = revision;
    files.broken = state.editor->BrokenReferences();
    std::vector<std::pair<std::string, bool>> paths;
    static_cast<void>(ForEachPathField(state.editor->Document(), [&](const std::string& path, const std::string&,
                                                                     const PathField& field) -> Result<void> {
        paths.emplace_back(path, state.editor->Broken().ReasonOf(field) != nullptr);
        return {};
    }));
    if (paths == files.paths && !due) return;
    files.paths = std::move(paths);
    files.checkedAt = now;
    std::set<std::string, std::less<>> missing;
    for (std::string& file : state.editor->MissingFiles()) missing.insert(std::move(file));
    if (missing != files.missing) {
        files.missing = std::move(missing);
        ++files.generation;
    }
}

void EditorView::Ask(DialogPurpose purpose) {
    W::ShowFileDialog request;
    const W::FileDialogFilter document{"UI document or a game's gyo.ui", {"json"}};
    const std::string folder =
        editor.DocumentPath().empty() ? std::string() : GYO::Engine::IO::Path::Parent(editor.DocumentPath());
    switch (purpose.kind) {
    case DialogPurpose::Kind::OpenDocument:
        request.kind = W::FileDialogKind::OpenFile;
        request.filters = {document};
        request.defaultLocation = editor.DocumentPath();
        break;
    case DialogPurpose::Kind::SaveDocumentAs:
        request.kind = W::FileDialogKind::SaveFile;
        request.filters = {{"UI document", {"json"}}};
        request.defaultLocation = editor.DocumentPath();
        break;
    case DialogPurpose::Kind::ChooseFile: {
        request.kind = W::FileDialogKind::OpenFile;
        const bool font = purpose.field.kind == PathField::Kind::Font;
        request.filters = {font ? W::FileDialogFilter{"Font", {"ttf", "otf", "ttc", "otc"}}
                                : W::FileDialogFilter{"PNG image", {"png"}}};
        // The file chosen now, when it is one; the document's folder otherwise.
        const std::optional<std::string> current = FileOf(purpose.field);
        request.defaultLocation = current && editor.Broken().ReasonOf(purpose.field) == nullptr ? *current : folder;
        break;
    }
    }
    dialogs_.Send(s.dialogs.Ask(tags_, std::move(purpose), std::move(request)));
}

std::optional<std::string> EditorView::FileOf(const PathField& field) const {
    const UiDocument& document = editor.Document();
    if (field.kind == PathField::Kind::Font) {
        const auto found = document.fonts.find(field.alias);
        if (found == document.fonts.end()) return std::nullopt;
        return found->second;
    }
    const UiCanvas* canvas = detail::FindCanvas(document, field.canvas);
    const UiElement* element = canvas != nullptr ? detail::FindElement(canvas->children, field.element) : nullptr;
    if (element == nullptr || element->textureSource) return std::nullopt;
    return element->textureAsset;
}

void EditorView::ChooseFile(const PathField& field, const std::string& path) {
    Call(op::kChooseFile, ArgumentsOf([&](Json::Writer& writer) {
             Member(writer, key::kPath, path);
             if (field.kind == PathField::Kind::Font) {
                 Member(writer, key::kFont, field.alias);
             } else {
                 Member(writer, key::kCanvas, field.canvas);
                 Member(writer, key::kElement, field.element);
             }
         }));
}

void EditorView::KeepSelection() {
    const UiDocument& document = editor.Document();
    const UiCanvas* canvas = detail::FindCanvas(document, s.canvas);
    if (canvas == nullptr) {
        s.canvas = document.canvases.empty() ? std::string() : document.canvases.front().id;
        canvas = detail::FindCanvas(document, s.canvas);
        s.element.clear();
    }
    if (canvas == nullptr || (!s.element.empty() && detail::FindElement(canvas->children, s.element) == nullptr)) {
        s.element.clear();
    }
}

const UiCanvas* EditorView::ShownCanvas() const { return detail::FindCanvas(editor.Document(), s.canvas); }

const UiElement* EditorView::Selected() const {
    const UiCanvas* canvas = ShownCanvas();
    if (canvas == nullptr || s.element.empty()) return nullptr;
    return detail::FindElement(canvas->children, s.element);
}

void EditorView::Save() {
    if (editor.DocumentPath().empty()) {
        Ask({DialogPurpose::Kind::SaveDocumentAs, {}});
        return;
    }
    Call(op::kSave, NoArguments());
}

void EditorView::Undo() {
    Call(op::kUndo, NoArguments());
    KeepSelection();
}

void EditorView::Redo() {
    Call(op::kRedo, NoArguments());
    KeepSelection();
}

Shell::ShellResult<std::string> EditorView::ElementArgument(const std::string_view id) const {
    return ArgumentsOf([&](Json::Writer& writer) {
        Member(writer, key::kCanvas, s.canvas);
        Member(writer, key::kElement, id);
    });
}

void EditorView::Copy() {
    if (!s.element.empty()) Call(op::kCopyElement, ElementArgument(s.element));
}

void EditorView::Paste() {
    const auto pasted = IdOf(Call(op::kPasteElement, ArgumentsOf([&](Json::Writer& writer) {
                                      Member(writer, key::kCanvas, s.canvas);
                                      if (!s.element.empty()) Member(writer, key::kAfter, s.element);
                                  })));
    if (pasted) s.element = *pasted;
}

void EditorView::Remove() {
    if (s.element.empty()) return;
    if (Call(op::kRemoveElement, ElementArgument(s.element))) s.element.clear();
}

void EditorView::Duplicate() {
    if (s.element.empty()) return;
    if (const auto copy = IdOf(Call(op::kDuplicateElement, ElementArgument(s.element)))) s.element = *copy;
}

void EditorView::Move(const std::string& id, const std::optional<std::string>& parent, const std::optional<std::size_t> index) {
    Call(op::kMoveElement, ArgumentsOf([&](Json::Writer& writer) {
             Member(writer, key::kCanvas, s.canvas);
             Member(writer, key::kElement, id);
             if (parent) Member(writer, key::kParent, *parent);
             if (index) {
                 writer.Key(key::kIndex);
                 writer.Uint(*index);
             }
         }));
}

void EditorView::Shift(const int by) {
    const UiCanvas* canvas = ShownCanvas();
    if (canvas == nullptr || s.element.empty()) return;
    const UiElement* parent = detail::ParentOf(canvas->children, s.element);
    const std::vector<UiElement>& siblings = parent != nullptr ? parent->children : canvas->children;
    const auto at = std::find_if(siblings.begin(), siblings.end(), [&](const UiElement& e) { return e.id == s.element; });
    if (at == siblings.end()) return;
    const auto index = static_cast<std::ptrdiff_t>(at - siblings.begin()) + by;
    if (index < 0 || index >= static_cast<std::ptrdiff_t>(siblings.size())) return;
    Move(s.element, parent != nullptr ? std::optional<std::string>(parent->id) : std::nullopt,
         static_cast<std::size_t>(index));
}

void EditorView::SetRect(const Ui::UiRectTransform& rect) {
    const std::uint64_t before = editor.Revision();
    const bool set = Call(op::kSetRect, ArgumentsOf([&](Json::Writer& writer) {
                              Member(writer, key::kCanvas, s.canvas);
                              Member(writer, key::kElement, s.element);
                              WritePair(writer, key::kAnchorMin, rect.anchorMin);
                              WritePair(writer, key::kAnchorMax, rect.anchorMax);
                              WritePair(writer, key::kPivot, rect.pivot);
                              WritePair(writer, key::kPosition, rect.position);
                              WritePair(writer, key::kSizeDelta, rect.sizeDelta);
                          }))
                         .has_value();
    if (set) s.rectChange = RectChange{before, editor.Revision(), s.canvas, s.element, rect};
}

void EditorView::BeginRectEdit(const RectEdit by) {
    EndRectEdit(false);
    editor.BeginEdit();
    s.rectEdit = by;
}

void EditorView::EndRectEdit(const bool cancel) {
    if (s.rectEdit == RectEdit::None) return;
    s.rectEdit = RectEdit::None;
    if (cancel) {
        editor.CancelEdit();
    } else {
        editor.EndEdit();
    }
}

void EditorView::SendPointer(const Math::Vec2 position, const Picking::PointerInput::Action action) {
    if (!s.preview->target) return;
    Picking::PointerInput input;
    input.pointer = kPreviewPointer;
    input.location = Picking::PointerLocation{*s.preview->target, position};
    input.action = action;
    input.button = Picking::PointerButton::Primary;
    input.time = Time::Now();
    pointer_.Send(std::move(input));
}

} // namespace ui_editor::gui
