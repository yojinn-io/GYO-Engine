#pragma once

#include "editor/foundation/Description.hpp"
#include "editor/foundation/Problems.hpp"
#include "editor/foundation/gui/Look.hpp"

#include "engine/json/Document.hpp"

#include <optional>
#include <string>
#include <vector>

// The values of a thing's fields, as the game's description says to show them.
namespace editor::gui {

// A value as an author reads it: an angle in degrees, a choice by its name, with its unit. One that is not of the
// field's type is shown as it is written.
[[nodiscard]] std::string TextOfValue(const Speech& speech, const Field& field, const std::optional<GYO::Engine::Json::Value>& value);

// A row for each field, with what is wrong with it under it. A member the description does not have comes after them, as
// written.
void DrawFields(const Speech& speech, const std::vector<Field>& fields, const GYO::Engine::Json::ObjectView& data,
                const Problems& problems);

} // namespace editor::gui
