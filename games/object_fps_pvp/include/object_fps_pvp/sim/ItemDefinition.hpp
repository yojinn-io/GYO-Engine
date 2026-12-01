#pragma once

// The items (inventory-i1 declaration 3.1): the game's item table, items/items.json (version 1: the item files, paths
// relative to items/, in order), and each item's file, items/<i>/item.json (version 1):
//
//   { "version": 1, "id": "nailer_v2", "slots": ["primary"], "weapon": "nailer_v2/weapon.json" }
//   { "version": 1, "id": "nail_ammo", "slots": ["pocket"], "stack": 60, "ammo": { "caliber": "nail" } }
//
// id is stable across versions (what a save and the list a player enters with name); slots, the kinds of equipment
// slot it goes in; weapon, an entry of the weapon table (optional); stack, how many one stack holds (optional: present,
// the item stacks); ammo, the ammunition it is (optional; it stacks). A weapon does not stack.

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace object_fps_pvp::sim {

struct ItemDefinition final {
    std::string id;
    std::vector<std::string> slots;
    // The weapon table's entry (weapons/<path>), and its index once the table is read.
    std::optional<std::string> weaponPath;
    std::optional<std::uint32_t> weapon;
    std::optional<std::uint32_t> stack;
    std::optional<std::string> ammoCaliber;
    friend bool operator==(const ItemDefinition&, const ItemDefinition&) = default;
};

// One equipment slot of a character (character.json's equipment_slots; inventory-i1 declaration 3.2): its name (what
// a save and the list a player enters with name) and its kind (what an item's slots name). An item in it says which by
// its place in the character's list, from 1 (ItemIn::slot).
struct EquipmentSlot final {
    std::string name;
    std::string kind;
    friend bool operator==(const EquipmentSlot&, const EquipmentSlot&) = default;
};

// The longest item id, and the longest slot name or kind, in bytes.
inline constexpr std::size_t kMaxItemIdBytes = 64;
inline constexpr std::size_t kMaxSlotBytes = 32;

// Reads items/items.json. nullopt with error: not version 1, an entry that is not a path inside the content, an entry
// twice, or no item.
[[nodiscard]] std::optional<std::vector<std::string>> ParseItemList(std::string_view text, std::string& error);

// Reads an item file (its weapon left unresolved: weaponPath only). nullopt with error: not version 1; id not of 1 to
// 64 bytes; slots not an array of 1 to 32 byte strings, or empty; weapon not a path inside the content; stack not a
// whole number from 1 to 2^32 - 1; ammo not an object or its caliber not of 1 to 32 bytes; ammo without stack; weapon
// with stack.
[[nodiscard]] std::optional<ItemDefinition> ParseItem(std::string_view text, std::string& error);

} // namespace object_fps_pvp::sim
