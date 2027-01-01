#pragma once

#include "editor/foundation/gui/Fields.hpp"
#include "editor/foundation/gui/Look.hpp"
#include "editor/level/Level.hpp"

#include <optional>
#include <string>
#include <string_view>

// A thing's route beside the picture: its points as numbers, and what is done to them that is more than another value.
namespace editor::level::gui {

struct RouteWish final {
    std::optional<RouteEdit> edit; // none: points are to be added in the view
};

// The one of the kind's fields that its route is in.
[[nodiscard]] const Field& FieldOfRoute(const Kind& kind);
[[nodiscard]] bool IsOfField(std::string_view member, std::string_view field);

// Its values change as those of the other fields do, with which they are one step: they are added to those edits.
[[nodiscard]] std::optional<RouteWish> DrawRoute(const editor::gui::Speech& speech, const Level& level, const Kind& kind, const editor::gui::FieldsShown::Thing& thing,
                                                 const Route& route, const Problems& problems, const std::string& reveal, const editor::gui::Referred& referred,
                                                 editor::gui::FieldEdits& edits);

} // namespace editor::level::gui
