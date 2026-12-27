#pragma once

#include "editor/foundation/Description.hpp"
#include "editor/foundation/Problems.hpp"

#include "engine/json/Document.hpp"

#include <functional>
#include <map>
#include <optional>
#include <string>
#include <vector>

// The values of a thing's fields: what is wrong with them by the description, and those of a new one.
namespace editor {

// The ids each list has, in order; a list that could not be read is not here, and nothing is said about its references.
using ListIds = std::map<std::string, std::vector<std::string>, std::less<>>;

// Every problem in data (severity, member, message; the caller adds where the object is). A member the description does
// not have is not a problem: the description may be older than the game.
[[nodiscard]] Problems CheckValues(const std::vector<Field>& fields, const GYO::Engine::Json::ObjectView& data,
                                   const ListIds& lists);

// One value alone, as CheckValues does it; the problems' members start with the field's name.
[[nodiscard]] Problems CheckValue(const Field& field, const GYO::Engine::Json::Value& value, const ListIds& lists);

struct Placement final {
    Three at{};
    std::optional<double> yaw{}; // none: the description's own
    bool operator==(const Placement&) const = default;
};

// Why no new one can be made: the field that has nothing to start with, and what the author can do about it.
[[nodiscard]] std::optional<Problem> WhyNoNew(const Kind& kind, const ListIds& lists);
// The data of a new one there, as JSON text: each field's initial value, a reference's first id; optional ones are left
// out. CannotPlace, naming the field, when WhyNoNew has a reason.
[[nodiscard]] Result<std::string> NewValues(const Kind& kind, const Placement& where, const ListIds& lists);

// What a field that is empty, or holds what it cannot, can be filled with to go on from, as JSON text. None for one the
// editor only shows as written, and for a reference into an empty list.
[[nodiscard]] std::optional<std::string> StartValue(const Field& field, const ListIds& lists);

} // namespace editor
