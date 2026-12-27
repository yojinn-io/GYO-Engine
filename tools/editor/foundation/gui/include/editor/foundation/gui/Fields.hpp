#pragma once

#include "editor/foundation/Description.hpp"
#include "editor/foundation/Problems.hpp"
#include "editor/foundation/Values.hpp"
#include "editor/foundation/gui/Look.hpp"

#include "engine/json/Document.hpp"

#include <optional>
#include <string>
#include <vector>

// The values of a thing's fields, to change as the game's description says: an angle in degrees, a choice by its name.
namespace editor::gui {

struct FieldsShown final {
    const std::vector<Field>& fields;
    GYO::Engine::Json::ObjectView data;
    // The same thing's data in the file; none for one the file does not have.
    std::optional<GYO::Engine::Json::ObjectView> saved;
    const Problems& problems;
    const ListIds& lists;
    std::string reveal{}; // the path of a field to scroll to
};

struct FieldEdits final {
    struct Edit final {
        std::string member; // '.' goes into a group
        std::string value;  // JSON; null takes it out
    };
    std::vector<Edit> made;
    // A value is being dragged or typed: what comes until that ends is one change.
    bool goesOn = false;
};

// A row for each field, with what is wrong with it under it. Any value the author gives is taken: what the description
// does not allow is a problem that is said. One it cannot be edited as, and a member the description does not have, are
// shown as written.
[[nodiscard]] FieldEdits DrawFields(const Speech& speech, const FieldsShown& shown);

} // namespace editor::gui
