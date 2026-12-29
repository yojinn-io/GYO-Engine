#include "ui_editor/Editor.hpp"

#include "ui_editor/ElementKinds.hpp"
#include "ui_editor/Fragments.hpp"

#include "ElementTree.hpp"
#include "FileAccess.hpp"

#include "engine/io/fs/NativeFileSystem.hpp"
#include "engine/json/Document.hpp"
#include "engine/json/Writer.hpp"
#include "engine/ui/UiLayout.hpp"

#include <algorithm>
#include <map>
#include <set>
#include <span>
#include <utility>

namespace ui_editor {
namespace {

namespace Base = GYO::Engine::Base;
namespace Json = GYO::Engine::Json;
namespace Ui = GYO::Engine::Ui;
using detail::Elements;

Error InvalidDocument(std::string message, std::string where = {}) {
    return Error::Make(ErrorCode::InvalidDocument, std::move(message), std::move(where));
}

Error InvalidValue(std::string message, std::string where = {}) {
    return Error::Make(ErrorCode::InvalidValue, std::move(message), std::move(where));
}

// A new document's state: its font marked as not chosen.
DocumentState NewState() {
    DocumentState state{.document = NewDocument(), .broken = {}};
    for (const auto& [alias, path] : state.document.fonts) state.broken.Add(PathField::OfFont(alias), NotChosenReason());
    return state;
}

Result<UiCanvas*> CanvasOf(UiDocument& document, const std::string_view id) {
    UiCanvas* canvas = detail::FindCanvas(document, id);
    if (canvas == nullptr) return Base::Err(Error::Make(ErrorCode::UnknownElement, "no canvas of that id", std::string(id)));
    return canvas;
}

Result<UiElement*> ElementOf(UiCanvas& canvas, const std::string_view id) {
    UiElement* element = detail::FindElement(canvas.children, id);
    if (element == nullptr) {
        return Base::Err(Error::Make(ErrorCode::UnknownElement, "no element of that id in the canvas",
                                     canvas.id + "/" + std::string(id)));
    }
    return element;
}

Result<const UiElement*> ElementIn(const UiDocument& document, const std::string_view canvasId, const std::string_view id) {
    const UiCanvas* canvas = detail::FindCanvas(document, canvasId);
    if (canvas == nullptr) return Base::Err(Error::Make(ErrorCode::UnknownElement, "no canvas of that id", std::string(canvasId)));
    const UiElement* element = detail::FindElement(canvas->children, id);
    if (element == nullptr) {
        return Base::Err(Error::Make(ErrorCode::UnknownElement, "no element of that id in the canvas",
                                     canvas->id + "/" + std::string(id)));
    }
    return element;
}

void RemoveFromFocus(UiCanvas& canvas, const std::set<std::string, std::less<>>& ids) {
    std::erase_if(canvas.focusOrder, [&](const std::string& id) { return ids.contains(id); });
    if (canvas.defaultFocus && ids.contains(*canvas.defaultFocus)) canvas.defaultFocus.reset();
}

// The focusable (interactive) elements of elements and their children, in document order (a list's template is not focused).
void CollectFocusable(const Elements& elements, std::vector<std::string>& ids) {
    for (const UiElement& element : elements) {
        if (Ui::IsInteractive(element.type)) ids.push_back(element.id);
        CollectFocusable(element.children, ids);
    }
}

// Renames every element id under element to "<id>_copy_<n>", unused in used; records each new id in used and
// old -> new in renamed (master's RegenerateNodeIds).
void RenameCopies(UiElement& element, std::set<std::string, std::less<>>& used, std::map<std::string, std::string>& renamed) {
    for (std::size_t suffix = 1;; ++suffix) {
        std::string candidate = element.id + "_copy_" + std::to_string(suffix);
        if (used.insert(candidate).second) {
            renamed.emplace(element.id, candidate);
            element.id = std::move(candidate);
            break;
        }
    }
    for (UiElement& item : element.itemTemplate) RenameCopies(item, used, renamed);
    for (UiElement& child : element.children) RenameCopies(child, used, renamed);
}

// The image paths of element and below it, by id.
std::map<std::string, std::string> TexturesOf(const UiElement& element, const std::string& canvas) {
    std::map<std::string, std::string> textures;
    static_cast<void>(ForEachTexturePath(std::span<const UiElement>(&element, 1), canvas,
                                         [&](const std::string& path, const std::string&, const PathField& field) -> Result<void> {
                                             textures.emplace(field.element, path);
                                             return {};
                                         }));
    return textures;
}

// A list's gyo.ui object given without its template, with the template of current (the list's gyo.ui object now)
// added; none when given is not a list's object, or has a template.
std::optional<std::string> WithTemplateKept(const std::string_view given, const std::string_view current) {
    const auto parsed = Json::Parse(given);
    if (!parsed) return std::nullopt;
    const auto object = parsed->Root().AsObject();
    if (!object || object->Find("template")) return std::nullopt;
    const auto type = object->Find("type");
    if (!type) return std::nullopt;
    const auto typeName = type->AsString();
    if (!typeName || *typeName != KindOf(Ui::UiElementType::FixedStepList).type) return std::nullopt;
    const auto held = Json::Parse(current);
    if (!held) return std::nullopt;
    const auto heldObject = held->Root().AsObject();
    if (!heldObject) return std::nullopt;
    const auto heldTemplate = heldObject->Find("template");
    if (!heldTemplate) return std::nullopt;
    std::string out;
    Json::Writer writer(out);
    writer.BeginObject();
    for (const Json::Member member : *object) {
        writer.Key(member.key);
        WriteValue(writer, member.value);
    }
    writer.Key("template");
    WriteValue(writer, *heldTemplate);
    writer.EndObject();
    if (!writer.Finish()) return std::nullopt;
    return out;
}

} // namespace

Editor::Editor() : history_(NewState()) {}

// ---- files

void Editor::Reset(DocumentHistory history, std::string path, std::string importedFrom,
                   const GYO::Engine::IO::Helpers::FileStamp stamp) {
    replaced_ += history_.Revision() + 1;
    history_ = std::move(history);
    documentPath_ = std::move(path);
    importedFrom_ = std::move(importedFrom);
    stamp_ = stamp;
}

Result<void> Editor::Open(const std::string& given) {
    auto loaded = LoadDocument(given);
    if (!loaded) return Base::Err(std::move(loaded).error());
    if (loaded->kind == DocumentKind::GameUi) {
        Reset(DocumentHistory({.document = std::move(loaded->document), .broken = std::move(loaded->broken)}, false), {},
              std::move(loaded->path), {});
        return {};
    }
    Reset(DocumentHistory({.document = std::move(loaded->document), .broken = std::move(loaded->broken)}, true),
          std::move(loaded->path), {}, loaded->stamp);
    return {};
}

void Editor::New() { Reset(DocumentHistory(NewState(), true), {}, {}, {}); }

Result<void> Editor::Save() {
    if (documentPath_.empty()) return Base::Err(InvalidDocument("the document has no file yet"));
    auto now = detail::StampOf(documentPath_);
    if (!now) return Base::Err(std::move(now).error());
    if (*now != stamp_) {
        return Base::Err(Error::Make(ErrorCode::ChangedOnDisk, "the file changed since it was opened or saved", documentPath_));
    }
    return Write(documentPath_);
}

Result<void> Editor::SaveAs(const std::string& given) {
    if (!detail::EndsWith(given, kDocumentSuffix)) {
        return Base::Err(InvalidDocument("a document's name ends in " + std::string(kDocumentSuffix), given));
    }
    auto path = AbsolutePath(given);
    if (!path) return Base::Err(std::move(path).error());
    // Its own file, however it is named (engine/io compares the names as the OS resolves them): a save, so what changed
    // on disk is not saved over.
    if (!documentPath_.empty()) {
        if (const auto own = GYO::Engine::IO::FS::IsNativePathWithin(*path, documentPath_); own && *own) return Save();
    }
    return Write(std::move(path).value());
}

Result<void> Editor::Write(std::string path) {
    auto relative = ReferencesTo(Document(), path, Broken());
    if (!relative) return Base::Err(std::move(relative).error());
    auto text = UiSourceText(*relative);
    if (!text) return Base::Err(std::move(text).error());
    if (auto written = detail::WriteFileReplacing(path, std::as_bytes(std::span(text->data(), text->size()))); !written) {
        return Base::Err(std::move(written).error());
    }
    auto stamp = detail::StampOf(path);
    if (!stamp) return Base::Err(std::move(stamp).error());
    documentPath_ = std::move(path);
    importedFrom_.clear();
    stamp_ = *stamp;
    history_.MarkSaved();
    return {};
}

// ---- the elements

Result<std::string> Editor::AddElement(const std::string_view canvasId, const std::optional<std::string_view> parent,
                                       const std::string_view kindName) {
    const ElementKind* kind = FindElementKind(kindName);
    if (kind == nullptr) return Base::Err(InvalidValue("no element kind of that name", std::string(kindName)));
    DocumentState draft = history_.Draft();
    auto made = MakeDefaultElement(draft.document, canvasId, *kind);
    if (!made) return Base::Err(std::move(made).error());
    auto canvas = CanvasOf(draft.document, canvasId);
    if (!canvas) return Base::Err(std::move(canvas).error());
    Elements* into = &(*canvas)->children;
    if (parent) {
        auto found = ElementOf(**canvas, *parent);
        if (!found) return Base::Err(std::move(found).error());
        into = &(*found)->children;
    }
    std::string id = made->element.id;
    if (Ui::IsInteractive(kind->uiType)) (*canvas)->focusOrder.push_back(id);
    if (kind->textureAsset) draft.broken.Add(PathField::OfTexture((*canvas)->id, id), NotChosenReason());
    into->push_back(std::move(made->element));
    draft.document.version = std::max(draft.document.version, made->version);
    history_.Commit(std::move(draft));
    return id;
}

Result<void> Editor::RemoveElement(const std::string_view canvasId, const std::string_view id) {
    DocumentState draft = history_.Draft();
    auto canvas = CanvasOf(draft.document, canvasId);
    if (!canvas) return Base::Err(std::move(canvas).error());
    auto found = ElementOf(**canvas, id);
    if (!found) return Base::Err(std::move(found).error());
    for (const auto& [element, path] : TexturesOf(**found, (*canvas)->id)) {
        draft.broken.Clear(PathField::OfTexture((*canvas)->id, element));
    }
    std::set<std::string, std::less<>> removed;
    detail::CollectIds(Elements{**found}, removed);
    Elements* siblings = detail::SiblingsOf((*canvas)->children, id);
    std::erase_if(*siblings, [&](const UiElement& each) { return each.id == id; });
    RemoveFromFocus(**canvas, removed);
    history_.Commit(std::move(draft));
    return {};
}

Result<void> Editor::MoveElement(const std::string_view canvasId, const std::string_view id,
                                 const std::optional<std::string_view> parent, const std::optional<std::size_t> index) {
    DocumentState draft = history_.Draft();
    auto canvas = CanvasOf(draft.document, canvasId);
    if (!canvas) return Base::Err(std::move(canvas).error());
    auto found = ElementOf(**canvas, id);
    if (!found) return Base::Err(std::move(found).error());
    if (parent) {
        auto target = ElementOf(**canvas, *parent);
        if (!target) return Base::Err(std::move(target).error());
        if (detail::Contains(**found, *parent)) {
            return Base::Err(InvalidValue("an element does not go into itself or an element below it",
                                          std::string(*parent)));
        }
    }
    Elements* siblings = detail::SiblingsOf((*canvas)->children, id);
    const auto at = std::find_if(siblings->begin(), siblings->end(), [&](const UiElement& each) { return each.id == id; });
    UiElement moved = std::move(*at);
    siblings->erase(at);
    Elements* into = parent ? &detail::FindElement((*canvas)->children, *parent)->children : &(*canvas)->children;
    const std::size_t place = index.value_or(into->size());
    if (place > into->size()) {
        return Base::Err(InvalidValue("past the end of the elements there", std::to_string(place)));
    }
    into->insert(into->begin() + static_cast<std::ptrdiff_t>(place), std::move(moved));
    history_.Commit(std::move(draft));
    return {};
}

Result<std::string> Editor::DuplicateElement(const std::string_view canvasId, const std::string_view id) {
    auto copy = CopyOf(canvasId, id);
    if (!copy) return Base::Err(std::move(copy).error());
    DocumentState draft = history_.Draft();
    auto pasted = Paste(draft, canvasId, id, *copy);
    if (!pasted) return Base::Err(std::move(pasted).error());
    history_.Commit(std::move(draft));
    return pasted;
}

Result<void> Editor::CopyElement(const std::string_view canvasId, const std::string_view id) {
    auto copy = CopyOf(canvasId, id);
    if (!copy) return Base::Err(std::move(copy).error());
    clipboard_ = std::move(copy).value();
    return {};
}

Result<Editor::Clipboard> Editor::CopyOf(const std::string_view canvasId, const std::string_view id) const {
    auto found = ElementIn(Document(), canvasId, id);
    if (!found) return Base::Err(std::move(found).error());
    Clipboard copy{.element = **found, .broken = {}};
    const std::string canvas(canvasId);
    for (const auto& [element, path] : TexturesOf(copy.element, canvas)) {
        if (const BrokenReason* reason = Broken().ReasonOf(PathField::OfTexture(canvas, element))) {
            copy.broken.emplace_back(element, *reason);
        }
    }
    return copy;
}

Result<std::string> Editor::PasteElement(const std::string_view canvasId, const std::optional<std::string_view> after) {
    if (!clipboard_) return Base::Err(InvalidValue("nothing was copied"));
    DocumentState draft = history_.Draft();
    auto pasted = Paste(draft, canvasId, after, *clipboard_);
    if (!pasted) return Base::Err(std::move(pasted).error());
    history_.Commit(std::move(draft));
    return pasted;
}

Result<std::string> Editor::Paste(DocumentState& draft, const std::string_view canvasId,
                                  const std::optional<std::string_view> after, const Clipboard& clipboard) const {
    auto canvas = CanvasOf(draft.document, canvasId);
    if (!canvas) return Base::Err(std::move(canvas).error());
    Elements* siblings = &(*canvas)->children;
    if (after) {
        siblings = detail::SiblingsOf((*canvas)->children, *after);
        if (siblings == nullptr) return Base::Err(ElementOf(**canvas, *after).error());
    }
    std::set<std::string, std::less<>> used;
    for (const UiCanvas& each : draft.document.canvases) detail::CollectIds(each.children, used);
    UiElement element = clipboard.element;
    std::map<std::string, std::string> renamed;
    RenameCopies(element, used, renamed);
    for (const auto& [id, reason] : clipboard.broken) draft.broken.Add(PathField::OfTexture((*canvas)->id, renamed.at(id)), reason);
    CollectFocusable(Elements{element}, (*canvas)->focusOrder);
    std::string id = element.id;
    auto at = siblings->end();
    if (after) at = std::find_if(siblings->begin(), siblings->end(), [&](const UiElement& each) { return each.id == *after; }) + 1;
    siblings->insert(at, std::move(element));
    return id;
}

// ---- the canvases

std::string Editor::AddCanvas() {
    DocumentState draft = history_.Draft();
    UiCanvas canvas = MakeDefaultCanvas(draft.document);
    std::string id = canvas.id;
    draft.document.canvases.push_back(std::move(canvas));
    history_.Commit(std::move(draft));
    return id;
}

Result<void> Editor::RemoveCanvas(const std::string_view id) {
    DocumentState draft = history_.Draft();
    if (auto canvas = CanvasOf(draft.document, id); !canvas) return Base::Err(std::move(canvas).error());
    std::erase_if(draft.document.canvases, [&](const UiCanvas& each) { return each.id == id; });
    draft.broken.ClearCanvas(id);
    history_.Commit(std::move(draft));
    return {};
}

Result<void> Editor::RenameCanvas(const std::string_view from, std::string to) {
    DocumentState draft = history_.Draft();
    auto canvas = CanvasOf(draft.document, from);
    if (!canvas) return Base::Err(std::move(canvas).error());
    if (to != from && detail::FindCanvas(draft.document, to) != nullptr) {
        return Base::Err(InvalidValue("a canvas of that id is there", to));
    }
    draft.broken.RenameCanvas(from, to);
    (*canvas)->id = std::move(to);
    history_.Commit(std::move(draft));
    return {};
}

// ---- values given as gyo.ui text

Result<void> Editor::SetElement(const std::string_view canvasId, const std::string_view id, const std::string_view text) {
    DocumentState draft = history_.Draft();
    auto canvas = CanvasOf(draft.document, canvasId);
    if (!canvas) return Base::Err(std::move(canvas).error());
    auto found = ElementOf(**canvas, id);
    if (!found) return Base::Err(std::move(found).error());
    UiElement& old = **found;
    const std::string canvasName = (*canvas)->id;

    // A list given without its template keeps the one it has.
    std::string given(text);
    if (old.type == Ui::UiElementType::FixedStepList) {
        auto current = ui_editor::ElementText(draft.document, canvasName, old);
        if (!current) return Base::Err(std::move(current).error());
        if (auto withTemplate = WithTemplateKept(text, *current)) given = std::move(*withTemplate);
    }
    auto parsed = ParseElement(draft.document, canvasName, given);
    if (!parsed) return Base::Err(std::move(parsed).error());
    UiElement element = std::move(parsed->element);

    // Its ids, and its template's, are the canvas's own.
    std::set<std::string, std::less<>> others;
    detail::CollectIds((*canvas)->children, others);
    std::set<std::string, std::less<>> leaving;
    detail::CollectIds(Elements{old}, leaving);
    std::set<std::string, std::less<>> staying;
    detail::CollectIds(old.children, staying);
    for (const std::string& each : leaving) {
        if (!staying.contains(each)) others.erase(each);
    }
    std::set<std::string, std::less<>> coming;
    detail::CollectIds(Elements{element}, coming);
    for (const std::string& each : coming) {
        if (others.contains(each)) return Base::Err(InvalidValue("an id the canvas has", each));
    }

    // Its paths: a file given, or the broken reference that member holds as it holds it.
    const std::map<std::string, std::string> before = TexturesOf(old, canvasName);
    std::vector<std::pair<std::string, BrokenReason>> kept; // id, reason
    auto paths = ForEachTexturePath(std::span<UiElement>(&element, 1), canvasName,
                                    [&](std::string& path, const std::string& where, const PathField& field) -> Result<void> {
        // The element itself was what it is under its old id; an element of its template, under its own.
        const std::string& was = field.element == element.id ? old.id : field.element;
        const auto held = before.find(was);
        const BrokenReason* reason = draft.broken.ReasonOf(PathField::OfTexture(canvasName, was));
        if (held != before.end() && reason != nullptr && held->second == path) {
            kept.emplace_back(field.element, *reason);
            return {};
        }
        auto absolute = AbsolutePath(path);
        if (!absolute) return Base::Err(At(where, std::move(absolute).error()));
        path = std::move(absolute).value();
        return {};
    });
    if (!paths) return Base::Err(std::move(paths).error());
    for (const auto& [each, path] : before) draft.broken.Clear(PathField::OfTexture(canvasName, each));
    for (auto& [each, reason] : kept) draft.broken.Add(PathField::OfTexture(canvasName, each), std::move(reason));

    // The focus order follows the element's id, and its kind.
    UiCanvas& into = **canvas;
    if (element.id != old.id) {
        std::replace(into.focusOrder.begin(), into.focusOrder.end(), old.id, element.id);
        if (into.defaultFocus == old.id) into.defaultFocus = element.id;
    }
    if (element.type != old.type) {
        if (!Ui::IsInteractive(element.type)) {
            RemoveFromFocus(into, {element.id});
        } else if (std::find(into.focusOrder.begin(), into.focusOrder.end(), element.id) == into.focusOrder.end()) {
            into.focusOrder.push_back(element.id);
        }
    }
    element.children = std::move(old.children);
    old = std::move(element);
    draft.document.version = std::max(draft.document.version, parsed->version);
    history_.Commit(std::move(draft));
    return {};
}

Result<void> Editor::SetCanvas(const std::string_view canvasId, const std::string_view text) {
    DocumentState draft = history_.Draft();
    auto canvas = CanvasOf(draft.document, canvasId);
    if (!canvas) return Base::Err(std::move(canvas).error());
    auto parsed = ParseCanvas(draft.document, **canvas, text);
    if (!parsed) return Base::Err(std::move(parsed).error());
    **canvas = std::move(parsed->canvas);
    draft.document.version = std::max(draft.document.version, parsed->version);
    history_.Commit(std::move(draft));
    return {};
}

Result<void> Editor::SetDeclarations(const std::string_view text) {
    DocumentState draft = history_.Draft();
    auto parsed = ParseDeclarations(draft.document, text);
    if (!parsed) return Base::Err(std::move(parsed).error());
    UiDocument& declared = parsed->declarations;
    // A font's file given, or the broken reference that alias holds as it holds it.
    BrokenFields broken = draft.broken;
    for (const auto& [alias, path] : draft.document.fonts) broken.Clear(PathField::OfFont(alias));
    for (auto& [alias, path] : declared.fonts) {
        const auto held = draft.document.fonts.find(alias);
        const BrokenReason* reason = draft.broken.ReasonOf(PathField::OfFont(alias));
        if (held != draft.document.fonts.end() && reason != nullptr && held->second == path) {
            broken.Add(PathField::OfFont(alias), *reason);
            continue;
        }
        auto absolute = AbsolutePath(path);
        if (!absolute) return Base::Err(At("fonts." + alias, std::move(absolute).error()));
        path = std::move(absolute).value();
    }
    draft.broken = std::move(broken);
    draft.document.designCanvas = declared.designCanvas;
    draft.document.fonts = std::move(declared.fonts);
    draft.document.defaultFont = std::move(declared.defaultFont);
    draft.document.colors = std::move(declared.colors);
    draft.document.actions = std::move(declared.actions);
    draft.document.bindings = std::move(declared.bindings);
    draft.document.version = std::max(draft.document.version, parsed->version);
    history_.Commit(std::move(draft));
    return {};
}

Result<void> Editor::ChooseFile(const PathField& target, const std::string_view file) {
    auto absolute = AbsolutePath(file);
    if (!absolute) return Base::Err(std::move(absolute).error());
    DocumentState draft = history_.Draft();
    bool found = false;
    static_cast<void>(ForEachPathField(draft.document, [&](std::string& path, const std::string&,
                                                           const PathField& field) -> Result<void> {
        if (field == target) {
            path = *absolute;
            found = true;
        }
        return {};
    }));
    if (!found) {
        const std::string where = target.kind == PathField::Kind::Font ? "fonts." + target.alias
                                                                       : target.canvas + "/" + target.element;
        return Base::Err(Error::Make(ErrorCode::UnknownElement, "no font alias or image with a file of that name", where));
    }
    draft.broken.Clear(target);
    history_.Commit(std::move(draft));
    return {};
}

Result<void> Editor::SetElementRect(const std::string_view canvasId, const std::string_view id,
                                    const Ui::UiRectTransform& rect) {
    DocumentState draft = history_.Draft();
    auto canvas = CanvasOf(draft.document, canvasId);
    if (!canvas) return Base::Err(std::move(canvas).error());
    auto found = ElementOf(**canvas, id);
    if (!found) return Base::Err(std::move(found).error());
    (*found)->rect = rect;
    history_.Commit(std::move(draft));
    return {};
}

// ---- the parts as text

Result<std::string> Editor::ElementText(const std::string_view canvasId, const std::string_view id) const {
    auto found = ElementIn(Document(), canvasId, id);
    if (!found) return Base::Err(std::move(found).error());
    return ui_editor::ElementText(Document(), canvasId, **found);
}

Result<std::string> Editor::CanvasText(const std::string_view canvasId) const {
    const UiCanvas* canvas = detail::FindCanvas(Document(), canvasId);
    if (canvas == nullptr) return Base::Err(Error::Make(ErrorCode::UnknownElement, "no canvas of that id", std::string(canvasId)));
    return ui_editor::CanvasText(Document(), *canvas);
}

Result<std::string> Editor::DeclarationsText() const { return ui_editor::DeclarationsText(Document()); }

// ---- what is shown

std::vector<BrokenReference> Editor::BrokenReferences() const { return BrokenReferencesOf(Document(), Broken()); }

std::vector<std::string> Editor::MissingFiles() const {
    std::vector<std::string> missing;
    for (MissingFile& file : MissingFilesOf(Document(), Broken())) {
        if (std::find(missing.begin(), missing.end(), file.path) == missing.end()) missing.push_back(std::move(file.path));
    }
    return missing;
}

} // namespace ui_editor
