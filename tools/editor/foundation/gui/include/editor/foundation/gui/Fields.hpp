#pragma once

#include "editor/foundation/Description.hpp"
#include "editor/foundation/Problems.hpp"
#include "editor/foundation/Values.hpp"
#include "editor/foundation/gui/Look.hpp"

#include "engine/json/Document.hpp"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

// The values of a thing's fields, to change as the game's description says: an angle in degrees, a choice by its name.
namespace editor::gui {

// The records a reference can name, by who has them read. Without them nothing is known but their ids.
struct Referred final {
    RecordAt at{};
    // Its name for people; empty for one that is not there or has none.
    std::function<std::string(const std::string& list, bool byFile, std::string_view value)> titleOf{};
};

// For who can turn a chance into weights: a list that one is picked from by chance then has its chances to change.
struct ChancesShown final {
    struct Change final {
        std::string list;
        std::size_t row = 0;
        std::vector<double> before; // each row's chance
    };
    struct Refused final {
        std::string row;
        double chance = 0;
    };
    // The one that was changed last, while nothing else was since.
    std::optional<Change> last{};
    // What was asked for and cannot be.
    std::optional<Refused> refused{};
};

struct FieldsShown final {
    struct Thing final {
        GYO::Engine::Json::Value data;
        // The same thing's data in the file; none for one the file does not have.
        std::optional<GYO::Engine::Json::Value> saved;
    };
    const std::vector<Field>& fields;
    // All of one kind, and one at least.
    std::vector<Thing> things;
    const Problems& problems;
    const ListIds& lists;
    std::string reveal{}; // the path of a field to scroll to
    const Referred& referred;
    // Of a record: its id, which a new line's is made of, and the field it is in, which is only shown.
    std::string id{};
    std::string idField{};
    // Whether one can go to what a reference into this list names. None: from here one goes nowhere.
    std::function<bool(const std::string& list)> goes{};
    // Of a reference to a sound, by its place: why it cannot be heard now, a word; empty when it can. None: nothing is heard here.
    std::function<std::string(std::string_view member, const Field& field)> notHeard{};
    std::optional<ChancesShown> chances{}; // none: such a list has its weights
    // Fields that have a place of their own: each is drawn by another call, which is given what is wrong with it.
    std::vector<std::string> elsewhere{};
    // That call: of one field alone.
    struct Apart final {
        std::string field;
        // Where it has no value: what is said for that, and whether it can be given one.
        std::optional<std::string> unset{};
        bool canBeGiven = true;
    };
    std::optional<Apart> apart{};
};

struct FieldEdits final {
    enum class Act : std::uint8_t {
        Set = 1,
        AddRow,    // the member is the place after the list's last, or a list that is not there with this one row
        RemoveRow, // the member is the row
        SetChance, // the member is the row, the value its chance, 0 to 1
    };
    struct Edit final {
        std::string member; // as a problem names it, "pools[0].entries[2].weight"
        // Each thing's, as JSON; null takes it out. None for one that keeps what it has.
        std::vector<std::optional<std::string>> values;
        // For who has more to do with a row than to set it.
        Act act = Act::Set;
        // Of a chance: the row that alone gives or gets the difference, in place of what the last change did.
        std::optional<std::size_t> payer{};
    };
    struct Reference final {
        std::string list;
        bool byFile = false;
        std::string value;
    };
    std::vector<Edit> made;
    // A value is being dragged or typed: what comes until that ends is one change.
    bool goesOn = false;
    // One has ended, also when another began with it.
    bool hasEnded = false;
    // What that change was so far is taken back.
    bool isGivenUp = false;
    // One that was clicked to go to what it names.
    std::optional<Reference> goesTo;
    // The place of one whose sound was asked for.
    std::optional<std::string> listensTo;
};

// A row for each field, with what is wrong with it under it. Any value the author gives is taken: what the description
// does not allow is a problem that is said. One it cannot be edited as, and a member the description does not have, are
// shown as written. Where several things do not have the same value that is said in its place, and what is given then is
// every one's; one that has nothing there, or what cannot be read, is given nothing it was not asked for. Lists and ranges
// that differ are only shown. A yes or no that says what it is unwritten is that where it is not written, one with what the
// others have written. A field that does not belong where it is has a row only while it is there. A problem at no row
// is said under them all.
[[nodiscard]] FieldEdits DrawFields(const Speech& speech, const FieldsShown& shown);
// One number or yes-or-no of a thing in a column of a table, at the column's right end: bold and over what the file has once
// it is another. A number is shown to three decimals, and in full while it is changed. One that is not there is a line.
struct CellShown final {
    const Field& field;
    std::string member; // "rules.magazine.capacity"
    FieldsShown::Thing thing;
    const Problems& problems;
};
[[nodiscard]] FieldEdits DrawCell(const Speech& speech, const CellShown& shown);
// A place as the rows name it, "Pools 1 / Entries 3 / Weight"; what the fields do not have is as it is written.
[[nodiscard]] std::string NameOfPlace(const Speech& speech, const std::vector<Field>& fields, const GYO::Engine::Json::Value& data, std::string_view member);
// A value where it is only shown, on a line of its own.
[[nodiscard]] std::string ValueText(const Speech& speech, const Field& field, const std::optional<GYO::Engine::Json::Value>& value);
// A member the editor does not know, which it keeps.
void DrawUnknown(const Speech& speech, std::string_view name, const std::string& value);

} // namespace editor::gui
