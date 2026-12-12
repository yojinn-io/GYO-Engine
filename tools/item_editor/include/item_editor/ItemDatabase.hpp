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
#include <vector>

// An item database being edited: a gyo.item_db document (ItemDocument.hpp), its records changed a step at a time with
// undo, and saved to its file. While it is edited a weapon is held as an absolute path; the document's file holds it
// relative to itself (References.hpp).
namespace item_editor {

class ItemDatabase final {
public:
    // A database with no record and no file yet.
    ItemDatabase() = default;

    // Reads a document. ReadFailed when it cannot be read; InvalidDocument or InvalidReference when ParseItemDocument
    // refuses it (the detail starts with the path).
    [[nodiscard]] static Result<ItemDatabase> Open(const std::string& path);

    // The document's file; empty until it is opened or saved.
    [[nodiscard]] const std::string& Path() const noexcept { return path_; }
    // In the document's order.
    [[nodiscard]] std::span<const ItemFields> Items() const noexcept { return Now(); }
    [[nodiscard]] const ItemFields* Find(std::string_view id) const noexcept;

    // Sets a field of the record of that id (Fields names them): one step to undo when the value changes; false when
    // it was already that. A weapon's path is made absolute (relative to the working folder). UnknownItem,
    // UnknownField, or SetField's InvalidValue; nothing changes then.
    [[nodiscard]] Result<bool> Set(std::string_view id, std::string_view field, GYO::Engine::Json::Value value);

    // A list field (slots, container) changed by one element: element inserted before index (index == the size: at
    // the end), the element at index removed, or the element at from moved to stand at to. One step, as Set;
    // UnknownField when the field is not a list, InvalidValue when an index is out of it or the element is not one the
    // field takes. Inserting into a container the record has not makes it.
    [[nodiscard]] Result<bool> InsertElement(std::string_view id, std::string_view field, std::size_t index,
                                             GYO::Engine::Json::Value element);
    [[nodiscard]] Result<bool> RemoveElement(std::string_view id, std::string_view field, std::size_t index);
    [[nodiscard]] Result<bool> MoveElement(std::string_view id, std::string_view field, std::size_t from, std::size_t to);

    // A new record of that id at the end: a copy of the record of id from, or else named by its id, in no slot, with
    // a ground box of 0.2 m. One step. InvalidValue when the id is empty or another record has it; UnknownItem when
    // from names none.
    [[nodiscard]] Result<void> AddItem(std::string_view id, std::optional<std::string_view> from = std::nullopt);

    // Takes the record of that id out. One step. UnknownItem. What else names the id (a scene, a merchant, a save) is
    // not looked at: it is not in the document.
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

    // The files the records name that are not there, as "<id>: <path>" (absolute). They do not stop saving: a file
    // may come later; making the game's data from the document refuses them.
    [[nodiscard]] std::vector<std::string> MissingFiles() const;

    // Writes the document to its file. InvalidDocument when it has none yet; ChangedOnDisk when the file is no longer
    // what was opened or last saved (nothing written); else as SaveAs.
    [[nodiscard]] Result<void> Save();
    // Writes the document to path, which is then its file: each weapon written relative to it. InvalidReference when a
    // weapon has no relative path from there (another drive); InvalidDocument when ItemDocumentText refuses the
    // records; ReadFailed, WriteFailed. Nothing changes on failure.
    [[nodiscard]] Result<void> SaveAs(const std::string& path);

private:
    using Records = std::vector<ItemFields>;

    [[nodiscard]] const Records& Now() const noexcept { return states_[done_]; }
    // A new step: the records after it (the steps taken back are dropped).
    void Step(Records records);
    [[nodiscard]] Result<bool> SetFields(std::size_t index, ItemFields fields);
    // The list field's elements as compact JSON; UnknownItem, UnknownField.
    [[nodiscard]] Result<std::vector<std::string>> ListOf(std::string_view id, std::string_view field) const;
    [[nodiscard]] Result<bool> SetList(std::string_view id, std::string_view field, const std::vector<std::string>& elements);

    std::string path_;
    GYO::Engine::IO::Helpers::FileStamp stamp_{};
    Records saved_;
    // The records after each step, the first as opened (a memento a step): states_[done_] is now.
    std::vector<Records> states_{Records{}};
    std::size_t done_ = 0;
};

} // namespace item_editor
