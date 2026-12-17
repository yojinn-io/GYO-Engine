#pragma once

#include "ui_editor/DocumentHistory.hpp"
#include "ui_editor/Error.hpp"
#include "ui_editor/References.hpp"
#include "ui_editor/UiSource.hpp"

#include "engine/io/helpers/UserFiles.hpp"
#include "engine/ui/UiDocument.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace ui_editor {

// The editor's state behind its window, without Dear ImGui: the document (its paths as absolute host paths while it
// is edited, references relative to its folder in its file) with its history, and the element copied. The window and
// the command line call it through the operations (Operations.hpp); a test calls it directly. A canvas is named by
// its id, an element by its canvas and its id (unique in the canvas); an element is found through children, a list's
// template being edited with its list (SetElement). What a value may be is checked by the ui Module's codec: a part
// given as text when it is given (Fragments.hpp), the whole document when it is saved (an edit may leave it in a
// state the codec refuses, such as a focus order naming an element of another kind, for the author to put right).
// A file given is a host path (UTF-8), held as its AbsolutePath.
class Editor final {
public:
    // A new document (NewDocument; its font not chosen yet).
    Editor();

    // ---- files
    // A gyo.ui_source (its file then the document's), or a game's gyo.ui: an import, a document no file holds (unsaved,
    // with no file) whose fonts and images are asset ids, kept as written and marked (ImportedReferences) for the
    // author to choose the files they stand for; it is saved as a gyo.ui_source only, never as the game's gyo.ui. The
    // kind is told by the schema member, not the name. ReadFailed, or InvalidDocument as ParseDocument refuses it; the
    // document before stays. A reference of a gyo.ui_source that names no file from its folder is kept as written in
    // BrokenReferences(), and a file it names that is not there in MissingFiles(): not errors, so the author can put
    // them right.
    [[nodiscard]] Result<void> Open(const std::string& path);
    // A new document, not saved anywhere; nothing to lose (not Unsaved()). Its font is not chosen yet.
    void New();
    // Saves to the document's file: ChangedOnDisk when that file is no longer what was opened or last saved;
    // SaveAs's errors otherwise. A document never saved (new or imported) has no file: InvalidDocument.
    [[nodiscard]] Result<void> Save();
    // Writes the document at path (its name ending in kDocumentSuffix; InvalidDocument otherwise) as a gyo.ui_source
    // with its references relative to it (ReferencesTo: InvalidReference when they cannot be, a path that did not
    // resolve when the document was read and would name a file from there included; an import's asset ids and the
    // files not chosen yet are saved as written, not refused): InvalidDocument when the codec refuses the document,
    // WriteFailed. The
    // document's own file, however path names it, is Save (ChangedOnDisk included). Only that file is written; nothing
    // else is read or touched. The document's file is then path, and it is saved.
    [[nodiscard]] Result<void> SaveAs(const std::string& path);

    // ---- the elements (each one step; UnknownElement for a canvas or element that is not there)
    // A new element of kind (ElementKinds.hpp; InvalidValue for another name) at the end of parent's children, or of
    // the canvas's when parent is none, with MakeDefaultElement's defaults; a focusable one joins the end of the focus
    // order, an image is marked as its file not chosen. Returns its id.
    [[nodiscard]] Result<std::string> AddElement(std::string_view canvas, std::optional<std::string_view> parent,
                                                 std::string_view kind);
    // The element and everything below it go, and their ids from the focus order (the default focus too).
    [[nodiscard]] Result<void> RemoveElement(std::string_view canvas, std::string_view id);
    // The element to parent's children (none: the canvas's), at index in them once it left its place (none: the end).
    // InvalidValue when parent is the element or below it, or index is past the end.
    [[nodiscard]] Result<void> MoveElement(std::string_view canvas, std::string_view id,
                                           std::optional<std::string_view> parent, std::optional<std::size_t> index);
    // A copy of the element right after it (PasteElement's ids and focus order). Returns the copy's id.
    [[nodiscard]] Result<std::string> DuplicateElement(std::string_view canvas, std::string_view id);
    // The element and everything below it, with their broken references, to the clipboard (no step).
    [[nodiscard]] Result<void> CopyElement(std::string_view canvas, std::string_view id);
    // The clipboard's element right after the element after (as its sibling), or at the end of the canvas when after
    // is none (master's PasteElement): every id in the copy renamed to one the document does not use
    // ("<id>_copy_<n>"), each focusable element joining the end of the focus order, its broken references kept.
    // InvalidValue when the clipboard is empty. Returns the pasted element's id.
    [[nodiscard]] Result<std::string> PasteElement(std::string_view canvas, std::optional<std::string_view> after);
    [[nodiscard]] bool HasClipboard() const noexcept { return clipboard_.has_value(); }

    // ---- the canvases (each one step)
    // MakeDefaultCanvas at the end. Returns its id.
    std::string AddCanvas();
    [[nodiscard]] Result<void> RemoveCanvas(std::string_view id);
    // InvalidValue when another canvas has the id to.
    [[nodiscard]] Result<void> RenameCanvas(std::string_view from, std::string to);

    // ---- values given as gyo.ui text (Fragments.hpp; each one step, none when nothing changes). A path in the text is
    // a file named as on this machine (AbsolutePath), but for the text a broken reference already holds there, which
    // stays as it is.
    // The element's own members (not its children; a list's template with it: the current one when text has none).
    // InvalidValue when a new id is one the canvas has. A new id is renamed in the focus order; an element whose kind
    // changes leaves the focus order, or joins its end, as its new kind is focusable or not.
    [[nodiscard]] Result<void> SetElement(std::string_view canvas, std::string_view id, std::string_view text);
    // The canvas's own members (ParseCanvas).
    [[nodiscard]] Result<void> SetCanvas(std::string_view canvas, std::string_view text);
    // The declarations given (ParseDeclarations); a font alias that goes takes its broken reference with it.
    [[nodiscard]] Result<void> SetDeclarations(std::string_view text);
    // The file of a font alias or an image (a PathField): no longer a broken reference. One step.
    [[nodiscard]] Result<void> ChooseFile(const PathField& field, std::string_view file);
    // The element's rect as the canvas's gizmo leaves it; not checked until the save (one step, or a transaction's).
    [[nodiscard]] Result<void> SetElementRect(std::string_view canvas, std::string_view id,
                                              const GYO::Engine::Ui::UiRectTransform& rect);

    // ---- the parts as gyo.ui text (Fragments.hpp)
    [[nodiscard]] Result<std::string> ElementText(std::string_view canvas, std::string_view id) const;
    [[nodiscard]] Result<std::string> CanvasText(std::string_view canvas) const;
    [[nodiscard]] Result<std::string> DeclarationsText() const;

    // ---- history
    // A continuous edit (a drag): its changes become one step when it ends (DocumentHistory).
    void BeginEdit() { history_.BeginTransaction(); }
    void EndEdit() { history_.EndTransaction(); }
    void CancelEdit() { history_.CancelTransaction(); }
    bool Undo() { return history_.Undo(); }
    bool Redo() { return history_.Redo(); }
    [[nodiscard]] bool CanUndo() const noexcept { return history_.CanUndo(); }
    [[nodiscard]] bool CanRedo() const noexcept { return history_.CanRedo(); }
    [[nodiscard]] const DocumentHistory& History() const noexcept { return history_; }
    // Grows whenever the document or its broken references may have changed, a document replaced included (Open,
    // New): what the window's preview compares to know whether to build its copy again.
    [[nodiscard]] std::uint64_t Revision() const noexcept { return replaced_ + history_.Revision(); }

    // ---- what the window shows
    [[nodiscard]] const UiDocument& Document() const noexcept { return history_.Document(); }
    [[nodiscard]] const BrokenFields& Broken() const noexcept { return history_.Broken(); }
    [[nodiscard]] bool Unsaved() const { return history_.Unsaved(); }
    // Absolute host paths; empty when there is none.
    [[nodiscard]] const std::string& DocumentPath() const noexcept { return documentPath_; }
    // The game's gyo.ui the document was imported from, until it is saved; empty otherwise.
    [[nodiscard]] const std::string& ImportedFrom() const noexcept { return importedFrom_; }
    // The references that name no file the author chose, as long as the document has them (a file chosen again is no
    // longer one): kept as written, written back as written, and not read.
    [[nodiscard]] std::vector<BrokenReference> BrokenReferences() const;
    // The files the document names that are not there (its broken references aside).
    [[nodiscard]] std::vector<std::string> MissingFiles() const;

private:
    struct Clipboard final {
        UiElement element;
        std::vector<std::pair<std::string, BrokenReason>> broken; // an image's id in the copy, its reason
    };

    // The document replaced.
    void Reset(DocumentHistory history, std::string path, std::string importedFrom,
               GYO::Engine::IO::Helpers::FileStamp stamp);
    // SaveAs by AbsolutePath.
    [[nodiscard]] Result<void> Write(std::string path);
    // The element of the current document, everything below it, and its images' broken references.
    [[nodiscard]] Result<Clipboard> CopyOf(std::string_view canvas, std::string_view id) const;
    // The clipboard's element in the draft's canvas, after the element after or at its end; its new id.
    [[nodiscard]] Result<std::string> Paste(DocumentState& draft, std::string_view canvas,
                                            std::optional<std::string_view> after, const Clipboard& clipboard) const;

    DocumentHistory history_;
    std::string documentPath_;
    std::string importedFrom_;
    GYO::Engine::IO::Helpers::FileStamp stamp_; // what the document's file was when opened or last saved
    std::optional<Clipboard> clipboard_;
    // The revisions of the documents replaced, so that Revision() keeps growing across a replacement.
    std::uint64_t replaced_ = 0;
};

} // namespace ui_editor
