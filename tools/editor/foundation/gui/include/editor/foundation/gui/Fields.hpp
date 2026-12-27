#pragma once

#include "editor/foundation/Description.hpp"
#include "editor/foundation/Problems.hpp"
#include "editor/foundation/Values.hpp"
#include "editor/foundation/gui/Look.hpp"

#include "engine/json/Document.hpp"

#include <optional>
#include <string>
#include <string_view>
#include <vector>

// The values of a thing's fields, to change as the game's description says: an angle in degrees, a choice by its name.
namespace editor::gui {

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
};

struct FieldEdits final {
    struct Edit final {
        std::string member; // '.' goes into a group
        // Each thing's, as JSON; null takes it out. None for one that keeps what it has.
        std::vector<std::optional<std::string>> values;
    };
    std::vector<Edit> made;
    // A value is being dragged or typed: what comes until that ends is one change.
    bool goesOn = false;
    // One has ended, also when another began with it.
    bool hasEnded = false;
    // What that change was so far is taken back.
    bool isGivenUp = false;
};

// A row for each field, with what is wrong with it under it. Any value the author gives is taken: what the description
// does not allow is a problem that is said. One it cannot be edited as, and a member the description does not have, are
// shown as written. Where several things do not have the same value that is said in its place, and what is given then is
// every one's; one that has nothing there, or what cannot be read, is given nothing it was not asked for.
[[nodiscard]] FieldEdits DrawFields(const Speech& speech, const FieldsShown& shown);
// A member the editor does not know, which it keeps.
void DrawUnknown(const Speech& speech, std::string_view name, const std::string& value);

} // namespace editor::gui
