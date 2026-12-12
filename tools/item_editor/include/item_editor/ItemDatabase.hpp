#pragma once

#include "item_editor/Error.hpp"
#include "item_editor/ItemRecord.hpp"

#include "engine/io/helpers/UserFiles.hpp"
#include "engine/json/Document.hpp"

#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

// An item database being edited: a gyo.item_db document (ItemDocument.hpp) under a content root, its records changed a
// step at a time with undo, and saved to its file. Every file is named by its content path under that root
// (engine/asset/ContentPath.hpp; a path of this machine becomes one at the operations, References.hpp): the document,
// and a weapon while it is edited. The document's file holds a weapon as a reference from the document
// (Asset::ResolveReferencePath reads it, Asset::ReferencePathTo writes it).
namespace item_editor {

// A file a record names that is not there (or whose being there cannot be told).
struct MissingFile final {
    std::string id;   // the record
    std::string path; // its content path
    friend bool operator==(const MissingFile&, const MissingFile&) = default;
};

class ItemDatabase final {
public:
    // A database with no record and no file yet, under contentRoot (a path of this machine; empty: none yet).
    explicit ItemDatabase(std::string contentRoot = {}) : root_(std::move(contentRoot)) {}

    // Reads the document at path (a content path) under contentRoot (not empty). ReadFailed when it cannot be read;
    // InvalidDocument when ParseItemDocument refuses it, InvalidReference when a weapon is no reference from it to a
    // file under the root (Asset::ResolveReferencePath), the detail of both starting with path.
    [[nodiscard]] static Result<ItemDatabase> Open(std::string contentRoot, std::string path);

    // The content root the database's files are under, as it was given.
    [[nodiscard]] const std::string& ContentRoot() const noexcept { return root_; }
    // The document's content path; empty until it is opened or saved.
    [[nodiscard]] const std::string& Path() const noexcept { return path_; }
    // The document's file on this machine (Asset::JoinContentRoot); empty until it is opened or saved.
    [[nodiscard]] std::string File() const;
    // The text the document's file holds for its records, each weapon a reference from the document: what Save writes.
    // InvalidDocument when it has no file yet, or ItemDocumentText refuses the records.
    [[nodiscard]] Result<std::string> Text() const;
    // How the document writes a weapon (a content path): a reference from its file; the content path itself while
    // there is no file.
    [[nodiscard]] std::string WeaponReference(std::string_view weapon) const;
    // In the document's order.
    [[nodiscard]] std::span<const ItemFields> Items() const noexcept { return Now(); }
    [[nodiscard]] const ItemFields* Find(std::string_view id) const noexcept;

    // Sets a field of the record of that id (Fields names them; a weapon by its content path): one step to undo when the
    // value changes; false when it was already that. UnknownItem, UnknownField, or SetField's InvalidValue; nothing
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

    // Writes the document to its file. InvalidDocument when it has none yet; ChangedOnDisk when the file is no longer
    // what was opened or last saved (nothing written); else as SaveAs.
    [[nodiscard]] Result<void> Save();
    // Writes the document to path (a content path; the database has a content root), which is then its file: each weapon written as a reference from
    // it. Its own file is saved as Save does. InvalidDocument when ItemDocumentText refuses the records; ReadFailed,
    // WriteFailed; nothing changes then. ReadFailed when the file was written but its stamp could not be read: path is
    // its file and nothing is unsaved, but the next Save is refused as ChangedOnDisk.
    [[nodiscard]] Result<void> SaveAs(const std::string& path);

private:
    using Records = std::vector<ItemFields>;

    [[nodiscard]] const Records& Now() const noexcept { return states_[done_]; }
    // A new step: the records after it (the steps taken back are dropped).
    void Step(Records records);
    [[nodiscard]] Result<bool> SetFields(std::size_t index, ItemFields fields);
    // The record of id changed by change(ItemFields&, Field): one step when it changes. UnknownItem, UnknownField.
    template <class Change>
    [[nodiscard]] Result<bool> ChangeRecord(std::string_view id, std::string_view field, Change&& change);
    // What follows from the records after each change: the files not found.
    void Refresh();
    // The text for records written as a document at documentPath (a content path) holds them.
    [[nodiscard]] Result<std::string> TextAt(std::string_view documentPath) const;
    // Writes the document to its content path path, which is then its file (SaveAs, after the path is known).
    [[nodiscard]] Result<void> Write(const std::string& path);

    std::string root_;
    std::string path_;
    GYO::Engine::IO::Helpers::FileStamp stamp_{};
    Records saved_;
    // The records after each step, the first as opened (a memento a step): states_[done_] is now.
    std::vector<Records> states_{Records{}};
    std::size_t done_ = 0;
    std::vector<MissingFile> missing_;
};

} // namespace item_editor
