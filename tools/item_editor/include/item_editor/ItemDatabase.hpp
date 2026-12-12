#pragma once

#include "item_editor/Error.hpp"
#include "item_editor/ItemRecord.hpp"

#include "engine/json/Document.hpp"

#include <cstddef>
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

// A record: its file as items.json names it (relative to items/), the file as last read or saved, and its fields now.
struct ItemEntry final {
    std::string path;
    ItemFile saved;
    ItemFields fields;
};

// An item file items.json lists that did not open.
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
    // In items.json's order.
    [[nodiscard]] std::span<const ItemEntry> Items() const noexcept { return items_; }
    [[nodiscard]] std::span<const ItemFailure> Failures() const noexcept { return failures_; }
    // The weapon table's entries, in its order: what an item's weapon may name.
    [[nodiscard]] std::span<const std::string> Weapons() const noexcept { return weapons_; }
    // The kinds of the character's equipment slots.
    [[nodiscard]] std::span<const std::string> CharacterKinds() const noexcept { return characterKinds_; }

    [[nodiscard]] const ItemEntry* Find(std::string_view id) const noexcept;

    // Sets a field of the item of that id (Fields names them): one step to undo when the value changes; false when
    // it was already that. UnknownItem, UnknownField, or SetField's InvalidValue; nothing changes then.
    [[nodiscard]] Result<bool> Set(std::string_view id, std::string_view field, GYO::Engine::Json::Value value);

    // A list field (slots, container) changed by one element: element inserted before index (index == the size: at the
    // end), the element at index removed, or the element at from moved to stand at to. One step, as Set; InvalidValue
    // when the field is not a list or an index is out of it, or the list that results is not one the field takes (a
    // last slot removed: an empty list; a container is removed by setting it to null).
    [[nodiscard]] Result<bool> Insert(std::string_view id, std::string_view field, std::size_t index,
                                      GYO::Engine::Json::Value element);
    [[nodiscard]] Result<bool> Remove(std::string_view id, std::string_view field, std::size_t index);
    [[nodiscard]] Result<bool> Move(std::string_view id, std::string_view field, std::size_t from, std::size_t to);

    [[nodiscard]] bool CanUndo() const noexcept { return done_ > 0; }
    [[nodiscard]] bool CanRedo() const noexcept { return done_ < steps_.size(); }
    // Takes back the last step, or does again the last one taken back; false when there is none.
    bool Undo();
    bool Redo();

    // Whether a record differs from its file.
    [[nodiscard]] bool Unsaved() const noexcept;

    // The rules the game checks that the records break now: each record's (CheckRecord), and those between records
    // and the tables: ids apart, a weapon in the weapon table, one text a line id, a slot of each kind an item names
    // (the character's or inside a container).
    [[nodiscard]] std::vector<Problem> Check() const;

    // Writes the records that differ from their files, and only those; their paths relative to the root, in order.
    // InvalidContent when Check finds a problem (the detail lists them), nothing written; WriteFailed when a file
    // cannot be written (those before it are written and saved).
    [[nodiscard]] Result<std::vector<std::string>> Save();

private:
    struct Step final {
        std::size_t item;
        ItemFields before;
        ItemFields after;
    };

    // The list field's elements as compact JSON, for Insert, Remove and Move. Also UnknownItem, UnknownField.
    [[nodiscard]] Result<std::vector<std::string>> ListOf(std::string_view id, std::string_view field) const;
    // Set with the list of those elements.
    [[nodiscard]] Result<bool> SetList(std::string_view id, std::string_view field, const std::vector<std::string>& elements);

    explicit ItemDatabase(std::string root) : root_(std::move(root)) {}
    [[nodiscard]] std::string PathOf(const ItemEntry& entry) const;

    std::string root_;
    std::vector<ItemEntry> items_;
    std::vector<ItemFailure> failures_;
    std::vector<std::string> weapons_;
    std::vector<std::string> characterKinds_;
    std::vector<Step> steps_;
    std::size_t done_ = 0; // steps_[0, done_) are applied
};

} // namespace item_editor
