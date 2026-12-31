#pragma once

#include "item_editor/Error.hpp"

#include "engine/json/Document.hpp"
#include "engine/json/Writer.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

// One record of the item database (gyo.item_db, ItemDocument.hpp): what an item is, its text, look and numbers, as the
// author edits them. A game's rules for them (lengths, ranges, which fields go together) are not the editor's: they
// are checked where the game's data is made from the document.
namespace item_editor {

// A slot inside a container: its name and the kind of item it takes.
struct ContainerSlot final {
    std::string name;
    std::string kind;
    friend bool operator==(const ContainerSlot&, const ContainerSlot&) = default;
};

using Triple = std::array<double, 3>;

struct ItemFields final {
    std::string id; // the record's key: not empty, one record each
    std::string name;
    std::optional<std::string> counter;                 // the word a number of them is said with
    std::optional<std::string> description;
    std::vector<std::string> slots;                     // the kinds of slot it goes in
    std::optional<std::string> weapon;                  // the weapon file it is (a path; ItemDatabase.hpp)
    std::optional<std::uint64_t> stack;                 // how many one stack holds
    std::optional<std::string> caliber;                 // the ammunition it is
    std::optional<std::vector<ContainerSlot>> container; // the slots inside it
    Triple groundSize{};                                // the box it lies in on the ground
    std::optional<Triple> color;                        // red, green, blue in [0, 1]
    // Set when the weapon is a reference read that names no file (kept, and written back, as the document has it):
    // why. Setting the weapon takes it away. Not a member of the document.
    std::optional<std::string> brokenWeapon;
    friend bool operator==(const ItemFields&, const ItemFields&) = default;
};

// The fields an edit names, in the order the document writes and a window shows them. The id is not among them: it
// is what lists and edits name the record by, and it is not changed once the record is made.
enum class Field : std::uint8_t { Name, Counter, Description, Slots, Weapon, Stack, Caliber, Container, GroundSize, Color };

struct FieldInfo final {
    Field field;
    std::string_view name;        // the document's member and what an edit names it by
    std::string_view description; // one line for people
    bool optional;                // null removes it
};

[[nodiscard]] std::span<const FieldInfo> Fields() noexcept;
[[nodiscard]] const FieldInfo* FindField(std::string_view name) noexcept;

// The field set to value, a JSON value of the field's form (null removes an optional one): name, counter, description,
// caliber a string; slots an array of strings; weapon a string; stack a whole number not negative; container an array
// of { "name": string, "kind": string }; ground_size three numbers; color three numbers. The value is then checked by
// CheckField. Setting the weapon, to any value, takes brokenWeapon away. InvalidValue, with the field's name in the
// detail, for another value; fields is then unchanged.
[[nodiscard]] Result<void> SetField(ItemFields& fields, Field field, GYO::Engine::Json::Value value);

// The record's own rules on the field's value, whatever made it: a weapon not an empty path, ground_size finite,
// color finite and in [0, 1]. InvalidValue, with the field's name in the detail.
[[nodiscard]] Result<void> CheckField(const ItemFields& fields, Field field);

// A list field (slots, container) changed by one element: element (a string for slots, { "name", "kind" } for a
// container slot) inserted before index (index == the size: at the end); the element at index removed; the element at
// from moved to stand at to. Inserting into a container the record has not makes it. UnknownField when the field is
// not a list; InvalidValue when an index is out of the list or the element is not one the field takes. fields is
// unchanged on failure.
[[nodiscard]] Result<void> InsertElement(ItemFields& fields, Field field, std::size_t index, GYO::Engine::Json::Value element);
[[nodiscard]] Result<void> RemoveElement(ItemFields& fields, Field field, std::size_t index);
[[nodiscard]] Result<void> MoveElement(ItemFields& fields, Field field, std::size_t from, std::size_t to);

// The field's value as JSON (null for a missing optional one).
void WriteField(GYO::Engine::Json::Writer& writer, const ItemFields& fields, Field field);

// The field's value as compact JSON (null for a missing optional one): the value an edit of it takes.
[[nodiscard]] std::string FieldText(const ItemFields& fields, Field field);

// Whether the record has the field (the required ones always).
[[nodiscard]] bool HasField(const ItemFields& fields, Field field) noexcept;

} // namespace item_editor
