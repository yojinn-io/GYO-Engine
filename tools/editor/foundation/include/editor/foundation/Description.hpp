#pragma once

#include "editor/foundation/Error.hpp"
#include "editor/foundation/Words.hpp"

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

// What a game says can be put in its maps: gyo.game_description, written by the game's program
// (tools/editor/docs/game-contract.zh-Hant.md, section 2). The editor knows no kind of any game: what it can place, what
// it shows and what it checks all come from here.
namespace editor {

enum class FieldType : std::uint8_t {
    Number = 1,
    Integer,
    Angle,
    Boolean,
    Text,
    Id,
    Choice,
    Position,
    Size,
    Color,
    Reference,
    Group,
    Raw, // shown as written; a type this editor does not know is one
};

struct Choice final {
    std::string value;
    LocalText label;
};

struct Field final {
    std::string name;
    FieldType type = FieldType::Raw;
    LocalText label;
    LocalText help;
    std::string unit;
    bool optional = false;
    // The value a new one starts with, as JSON text.
    std::optional<std::string> initial;
    // Number, Integer, Angle. above itself is not taken.
    std::optional<double> min;
    std::optional<double> max;
    std::optional<double> above;
    bool nonzero = false;
    // Text, Id.
    std::optional<std::uint64_t> minBytes;
    std::optional<std::uint64_t> maxBytes;
    std::vector<Choice> choices;
    // Reference: the list its id is in.
    std::string list;
    // Group.
    std::vector<Field> fields;
};

using Three = std::array<double, 3>;

// The box a thing is shown as. Its size: one size field, three number fields (width, height, depth) or fixed. Where the
// position is in it: 0 to 1 along each side. Its color: a field, or fixed.
struct Box final {
    std::variant<std::string, std::array<std::string, 3>, Three> size;
    Three pivot{};
    std::variant<std::string, Three> color;
};

// The largest id a scene's object can have (the scene format, section 2).
inline constexpr std::uint64_t kMaxObjectId = 99'999;

struct Kind final {
    std::string kind; // the scene file's "set"
    LocalText label;
    std::string icon; // a name of the editor's icons; none, or one it does not have, is drawn as "unknown"
    std::uint64_t firstId = 0;
    std::string at;
    std::string yaw;
    Box box;
    bool againstWall = false;
    std::vector<Field> fields;

    // '.' goes into a group.
    [[nodiscard]] const Field* FindField(std::string_view path) const noexcept;
};

// Where the ids a reference can name come from: the files an index lists, or the catalog's entries of a type.
struct ListSource final {
    std::string name;
    LocalText label;
    std::string index;
    std::string member;
    std::string catalogType; // empty: the index
};

struct PlayerSource final {
    std::string file;
    std::string height; // '.' walks into an object
    std::string radius;
};

struct Description final {
    std::string product;
    std::string title;
    std::string content; // relative to the project's folder
    std::string maps;
    PlayerSource player;
    std::vector<ListSource> lists;
    std::vector<Kind> kinds;
    // Where a text is in one language only: it is shown in that one.
    std::vector<std::string> untranslated;

    [[nodiscard]] const Kind* FindKind(std::string_view kind) const noexcept;
};

// InvalidFormat, naming the member, for what the format does not allow. Members it does not know are skipped.
[[nodiscard]] Result<Description> ParseDescription(std::string_view text);

} // namespace editor
