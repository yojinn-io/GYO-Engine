#pragma once

#include "item_editor/Error.hpp"
#include "item_editor/ItemRecord.hpp"

#include "engine/io/helpers/UserFiles.hpp"
#include "engine/json/Document.hpp"

#include <cstddef>
#include <functional>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

// An item database being edited: a gyo.item_db document (ItemDocument.hpp), its records changed a step at a time with
// undo, and saved to its file. Every file is named by its host path (engine/io's AbsoluteNativePath): the document,
// and a weapon while it is edited. The document's file holds a weapon as a reference relative to the document's
// folder, read with engine/io's ResolveNativeReference and written with NativeReferenceTo. A reference that names no
// file (its form, or '..' above the root) is kept as written and told, not refused. Whether a reference names a
// content file is AssetBuilder's to judge, not the editor's.
namespace item_editor {

// A file a record names that is not there (or whose being there cannot be told).
struct MissingFile final {
    std::string id;   // the record
    std::string path; // its host path
    friend bool operator==(const MissingFile&, const MissingFile&) = default;
};

// A weapon reference in the document that names no file: held, and written back, as the document has it.
struct BrokenReference final {
    std::string id;        // the record
    std::string reference; // as the document writes it
    std::string reason;    // why it names no file (engine/io's error)
    friend bool operator==(const BrokenReference&, const BrokenReference&) = default;
};

class ItemDatabase final {
public:
    // Reads the document at file (an AbsoluteNativePath). ReadFailed when it cannot be read; InvalidDocument, its detail
    // starting with file, when ParseItemDocument refuses it. A weapon reference that names no file does not refuse it:
    // it is one of BrokenReferences().
    [[nodiscard]] static Result<ItemDatabase> Open(std::string file);

    // The document's file (an AbsoluteNativePath); empty until it is opened or saved.
    [[nodiscard]] const std::string& File() const noexcept { return file_; }
    // The text the document's file holds for its records, each weapon a reference from the document: what Save writes.
    // InvalidDocument when it has no file yet, or ItemDocumentText refuses the records.
    [[nodiscard]] Result<std::string> Text() const;
    // How the document writes the weapon of the record of that id: relative to its file's folder; a broken reference as
    // it was read; the host path itself while there is no file; empty when it has none. UnknownItem; InvalidReference
    // when there is no relative path to it (another drive or share): saving is refused then.
    [[nodiscard]] Result<std::string> WeaponReference(std::string_view id) const;
    // In the document's order.
    [[nodiscard]] std::span<const ItemFields> Items() const noexcept { return Now(); }
    [[nodiscard]] const ItemFields* Find(std::string_view id) const noexcept;

    // Sets a field of the record of that id (Fields names them; a weapon by its AbsoluteNativePath, which takes the
    // place of a broken reference): one step to undo when the value changes; false when it was already that. UnknownItem, UnknownField, or SetField's InvalidValue; nothing
    // changes then.
    [[nodiscard]] Result<bool> Set(std::string_view id, std::string_view field, GYO::Engine::Json::Value value);

    // A list field (slots, container) of the record of that id changed by one element (ItemRecord.hpp's
    // InsertElement, RemoveElement, MoveElement). One step, as Set; UnknownItem, UnknownField, or their errors.
    [[nodiscard]] Result<bool> InsertElement(std::string_view id, std::string_view field, std::size_t index,
                                             GYO::Engine::Json::Value element);
    [[nodiscard]] Result<bool> RemoveElement(std::string_view id, std::string_view field, std::size_t index);
    [[nodiscard]] Result<bool> MoveElement(std::string_view id, std::string_view field, std::size_t from, std::size_t to);

    // A new record of that id at the end: a copy of the record of id from, or else named by its id, in no slot, with
    // a ground box of 0.2 m. One step. InvalidValue when the id is empty or another record has it; UnknownItem when
    // from names none.
    [[nodiscard]] Result<void> AddItem(std::string_view id, std::optional<std::string_view> from = std::nullopt);

    // Takes the record of that id out. One step. UnknownItem. What else names the id is not looked at: it is not in
    // the document.
    [[nodiscard]] Result<void> RemoveItem(std::string_view id);

    // Moves the record of that id to stand at index. One step when it moves; false when it is there already.
    // UnknownItem; InvalidValue when index is out of the records.
    [[nodiscard]] Result<bool> MoveItem(std::string_view id, std::size_t index);

    [[nodiscard]] bool CanUndo() const noexcept { return done_ > 0; }
    [[nodiscard]] bool CanRedo() const noexcept { return done_ + 1 < states_.size(); }
    // Takes back the last step, or does again the last one taken back; false when there is none.
    bool Undo();
    bool Redo();

    // Whether the records differ from the file (a database never saved: whether it has any).
    [[nodiscard]] bool Unsaved() const noexcept;

    // The files the records name that are not there, in the records' order, as they were looked at after the last
    // change (open, edit, undo, redo). They do not stop saving: a file may come later; making the game's data from
    // the document refuses them.
    [[nodiscard]] const std::vector<MissingFile>& MissingFiles() const noexcept { return missing_; }
    // The weapon references that name no file, in the records' order, as they are now (a step undone brings one back).
    // Saving writes them as they were read; setting the weapon anew takes one away.
    [[nodiscard]] const std::vector<BrokenReference>& BrokenReferences() const noexcept { return broken_; }

    // Writes the document to its file. InvalidDocument when it has none yet; ChangedOnDisk when the file is no longer
    // what was opened or last saved (nothing written); else as SaveAs.
    [[nodiscard]] Result<void> Save();
    // Writes the document to file (an AbsoluteNativePath), which is then its file: each weapon written relative to its
    // folder, a broken reference as it was read. Its own file is saved as Save does. InvalidReference when a weapon has no relative path from there;
    // InvalidDocument when ItemDocumentText refuses the records; ReadFailed, WriteFailed; nothing changes then.
    // ReadFailed when the file was written but its stamp could not be read: it is the database's file and nothing is
    // unsaved, but the next Save is refused as ChangedOnDisk.
    [[nodiscard]] Result<void> SaveAs(const std::string& file);

private:
    using Records = std::vector<ItemFields>;
    // The records, and the ids whose weapon is a broken reference held as written (with why): one step's memento.
    struct State final {
        Records records;
        std::map<std::string, std::string, std::less<>> broken;
        friend bool operator==(const State&, const State&) = default;
    };

    [[nodiscard]] const Records& Now() const noexcept { return states_[done_].records; }
    // A new step: the state after it (the steps taken back are dropped).
    void Step(State state);
    [[nodiscard]] Result<bool> SetFields(std::size_t index, ItemFields fields, bool weaponSet = false);
    // The record of id changed by change(ItemFields&, Field): one step when it changes. UnknownItem, UnknownField.
    template <class Change>
    [[nodiscard]] Result<bool> ChangeRecord(std::string_view id, std::string_view field, Change&& change);
    // What follows from the state after each change: the files not found, the broken references.
    void Refresh();
    // The text for records written as a document at documentFile holds them.
    [[nodiscard]] Result<std::string> TextAt(const std::string& documentFile) const;
    // Writes the document to file, which is then its file (Save, SaveAs).
    [[nodiscard]] Result<void> Write(const std::string& file);

    std::string file_;
    GYO::Engine::IO::Helpers::FileStamp stamp_{};
    State saved_;
    // The state after each step, the first as opened (a memento a step): states_[done_] is now.
    std::vector<State> states_{State{}};
    std::size_t done_ = 0;
    std::vector<MissingFile> missing_;
    std::vector<BrokenReference> broken_;
};

} // namespace item_editor
