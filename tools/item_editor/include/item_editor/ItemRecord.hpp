#pragma once

#include "item_editor/Error.hpp"

#include "engine/json/Document.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

// One record of the game's item database: an items/<i>/item.json of version 4 (object_fps_pvp's format; the game reads
// it with sim::ParseItem and sim::ParseItemLook). The editor keeps its own knowledge of that format, every field and its
// limits; the alignment tests (tests/item_editor) check it against the game's reading.
//
//   { "version": 4, "id": "nail_ammo", "name": { "line": "item.nail_ammo.name", "text": "釘" },
//     "slots": ["pocket", "pack"], "stack": 60, "ammo": { "caliber": "nail" },
//     "ground": { "size": [0.2, 0.12, 0.15] }, "look": { "color": [0.75, 0.6, 0.2] } }
namespace item_editor {

inline constexpr std::int64_t kItemVersion = 4;

// Limits, in bytes (the game's: ItemDefinition.hpp, WeaponRules.hpp).
inline constexpr std::size_t kMaxIdBytes = 64;
inline constexpr std::size_t kMaxLineBytes = 64;
inline constexpr std::size_t kMaxNameBytes = 128;
inline constexpr std::size_t kMaxDescriptionBytes = 1024;
inline constexpr std::size_t kMaxSlotBytes = 32;
inline constexpr std::size_t kMaxCaliberBytes = 32;
inline constexpr std::uint64_t kMaxStack = 4'294'967'295ULL;

// A text the player reads: its line id (the key a table of another language replaces the text by) and the text.
struct Line final {
    std::string line;
    std::string text;
    friend bool operator==(const Line&, const Line&) = default;
};

// A slot inside a container: its name and the kind of item it takes.
struct ContainerSlot final {
    std::string name;
    std::string kind;
    friend bool operator==(const ContainerSlot&, const ContainerSlot&) = default;
};

using Triple = std::array<double, 3>;

// Every member of the record but its version. Optional members are nullopt (container: empty) when the file has none.
struct ItemFields final {
    std::string id;
    Line name;
    std::optional<Line> description;
    std::vector<std::string> slots;
    std::optional<std::string> weapon; // an entry of weapons/weapons.json
    std::optional<std::uint64_t> stack;
    std::optional<std::string> caliber; // ammo.caliber
    std::vector<ContainerSlot> container;
    Triple groundSize{};
    std::optional<Triple> color; // look.color
    friend bool operator==(const ItemFields&, const ItemFields&) = default;
};

// The fields an edit names, in the order a window shows them. id and the line ids are not among them: an id is what
// saves and lists name the item by, a line id what another language's table replaces the text by.
enum class Field : std::uint8_t { Name, Description, Slots, Weapon, Stack, Caliber, Container, GroundSize, Color };

struct FieldInfo final {
    Field field;
    std::string_view name;        // what an edit names it by
    std::string_view description; // one line for people
    bool optional;                // null removes it
};

[[nodiscard]] std::span<const FieldInfo> Fields() noexcept;
[[nodiscard]] const FieldInfo* FindField(std::string_view name) noexcept;

// The field set to value: a JSON value of the field's form (null removes an optional one). InvalidValue, with the
// field's name in the detail, when the value is not of that form or breaks a limit of the field itself; fields is then
// unchanged. A description given where there was none gets the line id item.<id>.description.
[[nodiscard]] Result<void> SetField(ItemFields& fields, Field field, GYO::Engine::Json::Value value);

// The field's value as compact JSON (null for a missing optional one).
[[nodiscard]] std::string FieldText(const ItemFields& fields, Field field);

// A rule of the record broken by its fields together (each field alone is within its limits).
struct Problem final {
    std::string item;  // the item's id, or its file when it has none
    std::string field; // the field's name, or empty for the record as a whole
    std::string message;
    friend bool operator==(const Problem&, const Problem&) = default;
};

// The rules between the fields of one record: ammunition stacks; a weapon or a container does not.
[[nodiscard]] std::vector<Problem> CheckRecord(const ItemFields& fields);

// A member of the file as read: its name and its value as compact JSON, numbers as written.
struct RawMember final {
    std::string key;
    std::string value;
    friend bool operator==(const RawMember&, const RawMember&) = default;
};

// An item file as read: its fields and its members in file order.
struct ItemFile final {
    ItemFields fields;
    std::vector<RawMember> members;
};

// Reads an item file. InvalidItem when it is not JSON, not of version 4, has a member version 4 has not, misses name,
// slots or ground, or a member breaks the form or the limits of its field (the detail names it). Rules between fields
// are not checked here (CheckRecord): a file breaking one still opens, so that it can be mended.
[[nodiscard]] Result<ItemFile> ReadItem(std::string_view text);

// The file's text with fields: one member a line, in the order of the file as read (members); a member whose field
// did not change since then keeps its text from the file; a member added goes where version 4 orders it; a member
// whose field is gone is left out. A new record has no members. InvalidValue when a text cannot be written as JSON.
[[nodiscard]] Result<std::string> WriteItem(const ItemFields& fields, const ItemFile& read);

} // namespace item_editor
