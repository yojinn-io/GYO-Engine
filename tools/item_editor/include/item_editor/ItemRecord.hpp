#pragma once

#include "item_editor/Error.hpp"

#include "engine/json/Document.hpp"

#include <array>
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
    std::optional<std::string> description;
    std::vector<std::string> slots;                     // the kinds of slot it goes in
    std::optional<std::string> weapon;                  // the weapon file it is (a path; ItemDatabase.hpp)
    std::optional<std::uint64_t> stack;                 // how many one stack holds
    std::optional<std::string> caliber;                 // the ammunition it is
    std::optional<std::vector<ContainerSlot>> container; // the slots inside it
    Triple groundSize{};                                // the box it lies in on the ground
    std::optional<Triple> color;                        // red, green, blue in [0, 1]
    friend bool operator==(const ItemFields&, const ItemFields&) = default;
};

// The fields an edit names, in the order the document writes and a window shows them. The id is not among them: it
// is what lists and edits name the record by, and it is not changed once the record is made.
enum class Field : std::uint8_t { Name, Description, Slots, Weapon, Stack, Caliber, Container, GroundSize, Color };

struct FieldInfo final {
    Field field;
    std::string_view name;        // the document's member and what an edit names it by
    std::string_view description; // one line for people
    bool optional;                // null removes it
};

[[nodiscard]] std::span<const FieldInfo> Fields() noexcept;
[[nodiscard]] const FieldInfo* FindField(std::string_view name) noexcept;

// The field set to value, a JSON value of the field's form (null removes an optional one): name, description,
// caliber a string; slots an array of strings; weapon a string not empty; stack a whole number not negative;
// container an array of { "name": string, "kind": string }; ground_size three finite numbers; color three numbers in
// [0, 1]. InvalidValue, with the field's name in the detail, for another value; fields is then unchanged.
[[nodiscard]] Result<void> SetField(ItemFields& fields, Field field, GYO::Engine::Json::Value value);

// The field's value as compact JSON (null for a missing optional one).
[[nodiscard]] std::string FieldText(const ItemFields& fields, Field field);

} // namespace item_editor
