#pragma once

// The items (inventory-i1 declaration 3.1): the game's item table, items/items.json (version 1: the item files, paths
// relative to items/, in order), and each item's file, items/<i>/item.json (version 3; version 2 is version 3 without
// container):
//
//   { "version": 3, "id": "nailer_v2", "slots": ["primary", "pack"], "weapon": "nailer_v2/weapon.json",
//     "ground": { "size": [0.5, 0.12, 0.2], "color": [0.35, 0.35, 0.4] } }
//   { "version": 3, "id": "nail_ammo", "slots": ["pocket", "pack"], "stack": 60, "ammo": { "caliber": "nail" },
//     "ground": { "size": [0.2, 0.12, 0.15], "color": [0.75, 0.6, 0.2] } }
//   { "version": 3, "id": "pack_basic", "slots": ["backpack"],
//     "container": [ { "name": "pack_1", "kind": "pack" }, { "name": "pack_2", "kind": "pack" } ],
//     "ground": { "size": [0.4, 0.5, 0.25] } }
//
// id is stable across versions (what a save and the list a player enters with name); slots, the kinds of equipment
// slot it goes in; weapon, an entry of the weapon table (optional); stack, how many one stack holds (optional: present,
// the item stacks); ammo, the ammunition it is (optional; it stacks). A weapon does not stack. container, the slots
// inside it (optional; inventory-i4-data declaration 4.1): the same shape as a character's equipment slots, so an item
// goes in a container's slot by the same kinds; a stack holds nothing. ground, how it lies on the ground (inventory-i2
// declaration 4.2): the box a view meets to pick it up (size: width, height, depth in metres) and the colour it is
// drawn in (optional, mid grey without: a picture's, two ends with other colours play together).

#include "engine/math/linear/Vec3.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace object_fps_pvp::sim {

// How an item lies on the ground: its box (width, height, depth) and the colour of its picture.
struct GroundLook final {
    GYO::Engine::Math::Vec3 size{};
    GYO::Engine::Math::Vec3 color{0.5F, 0.5F, 0.5F};
    friend bool operator==(const GroundLook& a, const GroundLook& b) noexcept {
        return a.size.x == b.size.x && a.size.y == b.size.y && a.size.z == b.size.z && a.color.x == b.color.x && a.color.y == b.color.y &&
               a.color.z == b.color.z;
    }
};

// One equipment slot of a character (character.json's equipment_slots; inventory-i1 declaration 3.2) or of a container
// (item.json's container): its name (what a save and the list a player enters with name) and its kind (what an item's
// slots name). An item in it says which by its place in its holder's list, from 1 (ItemIn::slot).
struct EquipmentSlot final {
    std::string name;
    std::string kind;
    friend bool operator==(const EquipmentSlot&, const EquipmentSlot&) = default;
};

struct ItemDefinition final {
    std::string id;
    std::vector<std::string> slots;
    // The weapon table's entry (weapons/<path>), and its index once the table is read.
    std::optional<std::string> weaponPath;
    std::optional<std::uint32_t> weapon;
    std::optional<std::uint32_t> stack;
    std::optional<std::string> ammoCaliber;
    // The slots inside it; empty: it is not a container.
    std::vector<EquipmentSlot> container;
    GroundLook ground;
    friend bool operator==(const ItemDefinition&, const ItemDefinition&) = default;
};

// The longest item id, and the longest slot name or kind, in bytes.
inline constexpr std::size_t kMaxItemIdBytes = 64;
inline constexpr std::size_t kMaxSlotBytes = 32;

// Reads items/items.json. nullopt with error: not version 1, an entry that is not a path inside the content, an entry
// twice, or no item.
[[nodiscard]] std::optional<std::vector<std::string>> ParseItemList(std::string_view text, std::string& error);

// Reads an item file (its weapon left unresolved: weaponPath only). nullopt with error: not version 2 or 3; id not of 1 to
// 64 bytes; slots not an array of 1 to 32 byte strings, or empty; weapon not a path inside the content; stack not a
// whole number from 1 to 2^32 - 1; ammo not an object or its caliber not of 1 to 32 bytes; ammo without stack; weapon
// with stack; container in version 2, not an array of slots (each { name, kind } of 1 to 32 bytes, names apart) or empty,
// or with stack; ground missing, its size not three positive numbers or a colour channel not 0 to 1.
[[nodiscard]] std::optional<ItemDefinition> ParseItem(std::string_view text, std::string& error);

} // namespace object_fps_pvp::sim
