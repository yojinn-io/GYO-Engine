#pragma once

#include "item_editor/Error.hpp"
#include "item_editor/ItemRecord.hpp"

#include "engine/json/Document.hpp"

#include <cstddef>
#include <functional>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

// The game's item database in a content root: the records items/items.json lists, with what the game checks them
// against (the weapon table and the character's equipment slots), edited a step at a time and saved back to the files
// that changed.
namespace item_editor {

// The files the editor reads, relative to the content root (the game's: PvpWorld.cpp LoadItems, LoadWeapons,
// character::LoadCharacterRig).
inline constexpr std::string_view kItemTable = "items/items.json";
inline constexpr std::string_view kItemFolder = "items/";
inline constexpr std::string_view kWeaponTable = "weapons/weapons.json";
inline constexpr std::string_view kCharacterFile = "characters/player/character.json";

// A record: its file as items.json names it (relative to items/) and its fields now.
struct ItemEntry final {
    std::string path;
    ItemFields fields;
    friend bool operator==(const ItemEntry&, const ItemEntry&) = default;
};

// An item file items.json lists that did not open. It stays in items.json; it is not edited.
struct ItemFailure final {
    std::string path;
    Error error;
};

class ItemDatabase final {
public:
    // Reads the content root. InvalidTable when items/items.json, weapons/weapons.json or the character's file does
    // not read or is not of the form the game reads (the detail names the file); ReadFailed when one is missing. An
    // item file that does not read is a failure (Failures), the others open.
    [[nodiscard]] static Result<ItemDatabase> Open(std::string root);

    [[nodiscard]] const std::string& Root() const noexcept { return root_; }
    // In items.json's order, those that did not open left out.
    [[nodiscard]] std::span<const ItemEntry> Items() const noexcept { return Now().items; }
    [[nodiscard]] std::span<const ItemFailure> Failures() const noexcept { return failures_; }
    // The weapon table's entries, in its order: what an item's weapon may name.
    [[nodiscard]] std::span<const std::string> Weapons() const noexcept { return weapons_; }
    // The kinds of the character's equipment slots, each once, in its order.
    [[nodiscard]] std::span<const std::string> CharacterKinds() const noexcept { return characterKinds_; }

    [[nodiscard]] const ItemEntry* Find(std::string_view id) const noexcept;

    // Sets a field of the item of that id (Fields names them): one step to undo when the value changes; false when
    // it was already that. UnknownItem, UnknownField, or SetField's InvalidValue; nothing changes then.
    [[nodiscard]] Result<bool> Set(std::string_view id, std::string_view field, GYO::Engine::Json::Value value);

    // A list field (slots, container) changed by one element: element inserted before index (index == the size: at the
    // end), the element at index removed, or the element at from moved to stand at to. One step, as Set; InvalidValue
    // when the field is not a list or an index is out of it, or the list that results is not one the field takes (a
    // last slot removed: an empty list; a container is removed by setting it to null).
    [[nodiscard]] Result<bool> InsertElement(std::string_view id, std::string_view field, std::size_t index,
                                             GYO::Engine::Json::Value element);
    [[nodiscard]] Result<bool> RemoveElement(std::string_view id, std::string_view field, std::size_t index);
    [[nodiscard]] Result<bool> MoveElement(std::string_view id, std::string_view field, std::size_t from, std::size_t to);

    // A new record of that id, at the end of items.json, in the file <id>/item.json: a copy of the record of id from
    // (the line ids of its name and description made the new id's), or else named by its id, of the character's first
    // slot kind and a ground box of 0.2 m. One step. InvalidValue when the id is not 1 to 64 bytes that make a folder
    // name (no '/', '\', ':', not '.' or '..'), another record has it, or a file is at its path or items.json names
    // it; UnknownItem when from names none.
    [[nodiscard]] Result<void> AddItem(std::string_view id, std::optional<std::string_view> from = std::nullopt);

    // Takes the record of that id out of items.json; saving removes its file. One step. UnknownItem. What else names
    // the id (a scene's pickup, a merchant's offer, a save) is not looked at: the game's loading of those says it.
    [[nodiscard]] Result<void> RemoveItem(std::string_view id);

    [[nodiscard]] bool CanUndo() const noexcept { return done_ > 0; }
    [[nodiscard]] bool CanRedo() const noexcept { return done_ + 1 < states_.size(); }
    // Takes back the last step, or does again the last one taken back; false when there is none.
    bool Undo();
    bool Redo();

    // Whether a record differs from its file, or the table from items.json.
    [[nodiscard]] bool Unsaved() const noexcept;

    // The rules the game checks that the records break now: each record's (CheckRecord), and those between records
    // and the tables: ids apart, a weapon in the weapon table, one text a line id, a slot of each kind an item names
    // (the character's or inside a container).
    [[nodiscard]] std::vector<Problem> Check() const;

    // Writes what differs from the files, and only that; the paths written or removed, relative to the root: first each
    // record's file that changed or is new, then items.json when its list changed, then the removed records' files (so
    // that at each point the table names files that are there). InvalidContent when Check finds a problem (the detail
    // lists them), nothing written; WriteFailed when a file cannot be written or removed (what came before it is done
    // and saved).
    [[nodiscard]] Result<std::vector<std::string>> Save();

private:
    // What the steps change: items.json's list (the entries that did not open included) and the records.
    struct State final {
        std::vector<std::string> table;
        std::vector<ItemEntry> items;
        friend bool operator==(const State&, const State&) = default;
    };

    explicit ItemDatabase(std::string root) : root_(std::move(root)) {}
    [[nodiscard]] const State& Now() const noexcept { return states_[done_]; }
    // A new step: the state after it (the steps taken back are dropped).
    void Step(State state);
    // The list field's elements as compact JSON, for InsertElement, RemoveElement, MoveElement. Also UnknownItem,
    // UnknownField.
    [[nodiscard]] Result<std::vector<std::string>> ListOf(std::string_view id, std::string_view field) const;
    // Set with a list of those elements.
    [[nodiscard]] Result<bool> SetList(std::string_view id, std::string_view field, const std::vector<std::string>& elements);

    std::string root_;
    std::vector<ItemFailure> failures_;
    std::vector<std::string> weapons_;
    std::vector<std::string> characterKinds_;
    // On disk: items.json's list and each record's file, by path, as last read or saved.
    std::vector<std::string> savedTable_;
    std::map<std::string, ItemFile, std::less<>> savedFiles_;
    // The state after each step, the first as opened (a memento a step): states_[done_] is now.
    std::vector<State> states_;
    std::size_t done_ = 0;
};

} // namespace item_editor
