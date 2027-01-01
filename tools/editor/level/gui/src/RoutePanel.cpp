#include "editor/level/gui/RoutePanel.hpp"

#include "editor/foundation/JsonRead.hpp"

#include <imgui.h>

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <utility>

namespace editor::level::gui {
namespace {

namespace Gui = editor::gui;
namespace color = editor::gui::color;
using Act = Gui::FieldEdits::Act;

} // namespace

const Field& FieldOfRoute(const Kind& kind) {
    const std::string& points = kind.route->points;
    return *std::ranges::find(kind.fields, points.substr(0, points.find('.')), &Field::name);
}

bool IsOfField(const std::string_view member, const std::string_view field) {
    return member.starts_with(field) && (member.size() == field.size() || member[field.size()] == '.' || member[field.size()] == '[');
}

std::optional<RouteWish> DrawRoute(const Gui::Speech& speech, const Level& level, const Kind& kind, const Gui::FieldsShown::Thing& thing, const Route& route,
                                   const Problems& problems, const std::string& reveal, const Gui::Referred& referred, Gui::FieldEdits& edits) {
    std::optional<RouteWish> wish;
    const Field& field = FieldOfRoute(kind);
    ImGui::Separator();
    if (route.points.empty()) {
        const Field& points = *FindField(kind.fields, thing.data, kind.route->points);
        const std::string add = speech("field.add", {{"name", speech(points.fields.front().label)}});
        ImGui::AlignTextToFramePadding();
        const float right = ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x;
        ImGui::TextUnformatted(speech(field.label).c_str());
        ImGui::SameLine(right - Gui::ButtonWidth(add));
        if (ImGui::Button((add + "###route.add").c_str())) wish = RouteWish{};
        for (const Problem& problem : problems) Gui::ColoredWrapped(Gui::ColorOf(problem.severity), problem.Message(speech.words, speech.language));
        if (route.isOn && route.radius && *route.radius > 0) Gui::ColoredWrapped(color::kMuted, speech("route.none"));
        return wish;
    }
    Gui::FieldEdits own = Gui::DrawFields(speech, {.fields = kind.fields, .things = {thing}, .problems = problems, .lists = level.Game().lists, .reveal = reveal,
                                                   .referred = referred, .apart = Gui::FieldsShown::Apart{.field = field.name}});
    if (ImGui::Button((speech("route.remove") + "###route.remove").c_str())) wish = RouteWish{TakeRoute{}};
    // A new point needs a place, and the last one takes all of the route along.
    std::erase_if(own.made, [&](const Gui::FieldEdits::Edit& edit) {
        for (std::size_t i = 0; i <= route.points.size(); ++i) {
            if (edit.act == Act::Set || edit.member != detail::JoinPlace(kind.route->points, i)) continue;
            wish = edit.act == Act::AddRow ? RouteWish{} : RouteWish{TakePoint{i}};
            return true;
        }
        return false;
    });
    std::ranges::move(own.made, std::back_inserter(edits.made));
    edits.goesOn |= own.goesOn;
    edits.hasEnded |= own.hasEnded;
    edits.isGivenUp |= own.isGivenUp;
    return wish;
}

} // namespace editor::level::gui
