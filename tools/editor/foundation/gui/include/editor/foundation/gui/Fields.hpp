#pragma once

#include "editor/foundation/Description.hpp"
#include "editor/foundation/Problems.hpp"
#include "editor/foundation/Values.hpp"
#include "editor/foundation/gui/Look.hpp"

#include "engine/json/Document.hpp"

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
    bool goes = false; // to what a reference names, when it is clicked
};

struct FieldEdits final {
    enum class Act : std::uint8_t {
        Set = 1,
        AddRow,    // the member is the place after the list's last, or a list that is not there with this one row
        RemoveRow, // the member is the row
    };
    struct Edit final {
        std::string member; // as a problem names it, "pools[0].entries[2].weight"
        // Each thing's, as JSON; null takes it out. None for one that keeps what it has.
        std::vector<std::optional<std::string>> values;
        // For who has more to do with a row than to set it.
        Act act = Act::Set;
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
};

// A row for each field, with what is wrong with it under it. Any value the author gives is taken: what the description
// does not allow is a problem that is said. One it cannot be edited as, and a member the description does not have, are
// shown as written. Where several things do not have the same value that is said in its place, and what is given then is
// every one's; one that has nothing there, or what cannot be read, is given nothing it was not asked for. Lists and ranges
// that differ are only shown. A field that does not belong where it is has a row only while it is there. A problem at no row
// is said under them all.
[[nodiscard]] FieldEdits DrawFields(const Speech& speech, const FieldsShown& shown);
// A place as the rows name it, "Pools 1 / Entries 3 / Weight"; what the fields do not have is as it is written.
[[nodiscard]] std::string NameOfPlace(const Speech& speech, const std::vector<Field>& fields, const GYO::Engine::Json::Value& data, std::string_view member);
// A member the editor does not know, which it keeps.
void DrawUnknown(const Speech& speech, std::string_view name, const std::string& value);

} // namespace editor::gui
