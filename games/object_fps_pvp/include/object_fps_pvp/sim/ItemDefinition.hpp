#pragma once

// The items (inventory-i1 declaration 3.1): the game's item table, items/items.json (version 1: the item files, paths
// relative to items/, in order), and each item's file, items/<i>/item.json (version 6; focus-card declaration 3.1):
//
//   { "version": 6, "id": "nailer_v2", "name": { "line": "item.nailer_v2.name", "text": "ネイラー" },
//     "slots": ["weapon", "pack"], "weapon": "nailer_v2/weapon.json",
//     "ground": { "size": [0.5, 0.12, 0.2] }, "look": { "color": [0.35, 0.35, 0.4] } }
//   { "version": 6, "id": "nail_ammo", "name": { "line": "item.nail_ammo.name", "text": "釘" },
//     "slots": ["pocket", "pack"], "stack": 60, "ammo": { "caliber": "nail" }, "ground": { "size": [0.2, 0.12, 0.15] } }
//   { "version": 6, "id": "pack_basic", "name": { "line": "item.pack_basic.name", "text": "バックパック" },
//     "slots": ["backpack", "pocket"], "container": [ { "name": "pack_1", "kind": "pack" }, { "name": "pack_2", "kind": "pack" } ],
//     "ground": { "size": [0.4, 0.5, 0.25] } }
//   { "version": 6, "id": "bandage", "name": { "line": "item.bandage.name", "text": "包帯" },
//     "slots": ["pocket", "pack"], "stack": 5, "use": { "take": { "seconds": 3, "walk": 500, "hp": 20, "cures": ["bleeding"] } },
//     "ground": { "size": [0.12, 0.08, 0.12] }, "look": { "icon": "object_fps_pvp.icon.bandage" } }
//
// id is stable across versions (what a save and the list a player enters with name); name, what the player reads it as,
// and description, a few words on it (optional): each a line id and its text (the line id names one text: another
// language's table replaces the text by it); slots, the kinds of equipment slot it goes in; weapon, an entry of the
// weapon table (optional); stack, how many one stack holds (optional: present, the item stacks); ammo, the ammunition it
// is (optional; it stacks). A weapon does not stack. value, what one of it is worth, any item's (optional: without it, it
// cannot be sold; pvp-currency declaration 3.1). container, the slots inside it (optional; inventory-i4-data
// declaration 4.1): the same shape as a character's equipment slots, so an item goes in a container's slot by the same
// kinds; a stack holds nothing. use, what a player does with it (optional; it stacks, as one of the stack is used up;
// pvp-effects-round1 declaration 3.3): take, the one way there is. ground, how it lies on the ground (inventory-i2
// declaration 4.2): the box a view meets to pick it up (size: width, height, depth in metres).
//
// All of that is the item's definition (ItemDefinition: what both ends play by, the rules digest takes it whole). look is
// the picture's alone (ItemLook: a Client reads it; another one does not change the play): the colour it is drawn in
// (optional, mid grey without) and its picture, an id of the asset catalog (optional).

#include "object_fps_pvp/data/Refusal.hpp"

#include "engine/math/linear/Vec3.hpp"

#include <algorithm>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace object_fps_pvp::sim {

// How an item lies on the ground: its box (width, height, depth).
struct GroundShape final {
    GYO::Engine::Math::Vec3 size{};
    friend bool operator==(const GroundShape& a, const GroundShape& b) noexcept {
        return a.size.x == b.size.x && a.size.y == b.size.y && a.size.z == b.size.z;
    }
};

// A text the player reads: its line id (one text each) and the text.
struct ItemLine final {
    std::string line;
    std::string text;
    friend bool operator==(const ItemLine&, const ItemLine&) = default;
};

// One equipment slot of a character (character.json's equipment_slots; inventory-i1 declaration 3.2) or of a container
// (item.json's container): its name (what a save and the list a player enters with name) and its kind (what an item's
// slots name). An item in it says which by its place in its holder's list, from 1 (ItemIn::slot). wield: a weapon in it
// can be held in hand; without it the slot only carries. wear: what is in it is worn (world::HoldsIn: an item that can be
// worn is open only there). A character's slots alone say either, never a container's. any: every item goes in it, whatever
// its kind. No file says it: only the game's own lists have such slots (a loot chest's, world/Containers.hpp SlotsOf), so
// what files give is hashed without it.
struct EquipmentSlot final {
    std::string name;
    std::string kind;
    bool wield = false;
    bool wear = false;
    bool any = false;
    friend bool operator==(const EquipmentSlot&, const EquipmentSlot&) = default;
};

// The most slots a file may give a holder whose slots are numbered: a scene's chest, a kind's corpse (the page shows any
// number, turning pages: client/InventoryView.hpp).
inline constexpr std::uint32_t kMaxNumberedSlots = 24;

// An effect an item gives or cures (sim/EffectDefinition.hpp): its id, and its index in the effect table once the
// tables are read (world::LoadGameContent; none before).
struct NamedEffect final {
    std::string id;
    std::optional<std::uint16_t> effect;
    friend bool operator==(const NamedEffect&, const NamedEffect&) = default;
};
// An effect given, for so long (none: until it is cured).
struct GivenEffect final {
    NamedEffect effect;
    std::optional<double> seconds;
    friend bool operator==(const GivenEffect&, const GivenEffect&) = default;
};

// An item taken: over so many seconds, in which its player walks at walk thousandths of its speed. Then its effects are
// cured, HP comes back (points; none: it gives none), its effects are given.
struct ItemTake final {
    double seconds = 0.0;
    std::uint32_t walk = 0;
    std::optional<std::uint32_t> hp;
    std::vector<GivenEffect> gives;
    std::vector<NamedEffect> cures;
    friend bool operator==(const ItemTake&, const ItemTake&) = default;
};

struct ItemDefinition final {
    std::string id;
    ItemLine name;
    std::optional<ItemLine> description;
    std::vector<std::string> slots;
    // The weapon table's entry (weapons/<path>), and its index once the table is read.
    std::optional<std::string> weaponPath;
    std::optional<std::uint32_t> weapon;
    std::optional<std::uint32_t> stack;
    // What one of it is worth; none: it cannot be sold.
    std::optional<std::uint32_t> value;
    std::optional<std::string> ammoCaliber;
    // The slots inside it; empty: it is not a container.
    std::vector<EquipmentSlot> container;
    // What using it does; none: it is not used.
    std::optional<ItemTake> take;
    GroundShape ground;
    friend bool operator==(const ItemDefinition&, const ItemDefinition&) = default;
};

// Whether the item goes in this slot: its slots name the slot's kind, or any item does.
[[nodiscard]] inline bool GoesIn(const ItemDefinition& item, const EquipmentSlot& slot) {
    return slot.any || std::find(item.slots.begin(), item.slots.end(), slot.kind) != item.slots.end();
}

// How an item is drawn (its file's look): which item (its id), its colour and its picture (empty: it has none).
struct ItemLook final {
    std::string id;
    GYO::Engine::Math::Vec3 color{0.5F, 0.5F, 0.5F};
    std::string icon{};
    friend bool operator==(const ItemLook& a, const ItemLook& b) noexcept {
        return a.id == b.id && a.icon == b.icon && a.color.x == b.color.x && a.color.y == b.color.y && a.color.z == b.color.z;
    }
};

// The most one item may be worth. It is the arithmetic's limit, not the play's: this times any count (32 bits) times a
// percentage is within 64 bits.
inline constexpr std::uint32_t kMostItemValue = 1'000'000;

// The longest item id, and the longest slot name or kind, in bytes.
inline constexpr std::size_t kMaxItemIdBytes = 64;
inline constexpr std::size_t kMaxSlotBytes = 32;
// The longest line id, name and description, in bytes. A line id has the item's own in it: item.<id>.description.
inline constexpr std::size_t kMaxLineBytes = 96;
inline constexpr std::size_t kMaxItemNameBytes = 128;
inline constexpr std::size_t kMaxItemDescriptionBytes = 1024;
// The whole of a thousandth's value: what an ItemTake::walk of walks at the full speed.
inline constexpr std::uint32_t kWholeWalk = 1000;

// Reads items/items.json. nullopt with error: not version 1, an entry that is not a path inside the content, an entry
// twice, or no item.
[[nodiscard]] std::optional<std::vector<std::string>> ParseItemList(std::string_view text, std::string& error);

// Reads an item file's definition (its weapon and its effects left unresolved: the path and the ids only). What each
// member may be is its fields' table's (ItemDefinition.cpp), which the level editor is told of. nullopt with error:
// the first member that is not that, the look's and one no item has (but in ammo) included.
[[nodiscard]] std::optional<ItemDefinition> ParseItem(std::string_view text, std::string& error);
// ... with refusal saying which member.
[[nodiscard]] std::optional<ItemDefinition> ParseItem(std::string_view text, data::Refusal& refusal);

// Reads an item file's look (its id and look only). nullopt with error: as ParseItem.
[[nodiscard]] std::optional<ItemLook> ParseItemLook(std::string_view text, std::string& error);

// The lines of the content's files, in the order the files are read: a line id has one text, whichever file says it.
class LineTexts final {
public:
    // The line the file's member says. What is wrong with it: the id has another text already.
    [[nodiscard]] std::optional<data::Refusal> Add(const std::string& line, const std::string& text, const std::string& member);
    // An item's name and description.
    [[nodiscard]] std::optional<data::Refusal> Add(const ItemDefinition& item);

private:
    std::map<std::string, std::string> texts_;
};

} // namespace object_fps_pvp::sim
