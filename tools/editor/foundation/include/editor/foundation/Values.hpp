#pragma once

#include "editor/foundation/Description.hpp"
#include "editor/foundation/Problems.hpp"

#include "engine/json/Document.hpp"

#include <functional>
#include <map>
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

// The data of a new one at a position, as JSON text: each field's initial value, a reference's first id; optional ones
// are left out. CannotPlace, naming the field, when one has nothing to start with.
[[nodiscard]] Result<std::string> NewValues(const Kind& kind, const Three& at, const ListIds& lists);

} // namespace editor
