#include "editor/level/MapCommands.hpp"

#include "editor/foundation/GameProgram.hpp"
#include "editor/foundation/Settings.hpp"
#include "editor/level/Level.hpp"
#include "editor/level/NewMap.hpp"

#include "engine/shell/CommandLine.hpp"

#include <cstdint>
#include <ostream>
#include <utility>

namespace editor::level {
namespace {

namespace Base = GYO::Engine::Base;
namespace Shell = GYO::Engine::Shell;
using Shell::Arguments;
using Shell::Positional;
using Shell::ValueShape;
using Reply = Result<Shell::Reply>;

constexpr std::string_view kId = "id";
constexpr std::string_view kName = "name";
constexpr std::string_view kWidth = "width";
constexpr std::string_view kDepth = "depth";

Reply Done(Maps& maps, Result<MapPlan> plan) {
    if (!plan) return Base::Err(std::move(plan).error());
    if (!plan->change) {
        maps.refused = std::move(*plan);
        return Base::Err(Error::Make(ErrorCode::CannotPlace, "nothing was done"));
    }
    const auto steps = StepsOf(*plan->change, *maps.project, maps.workspace);
    if (!steps) return Base::Err(steps.error());
    if (auto done = Do(*steps); !done) {
        maps.refused.problems = {{.message = Phrase{"maps.stopped", {}}}};
        return Base::Err(std::move(done).error());
    }
    return Shell::Reply{AllWords().Text(plan->change->done, Language::English) + "\n", {}};
}

Reply NotSaid() { return Base::Err(Error::Make(ErrorCode::Unknown, "the game does not say what a new map is made of")); }

Reply New(Maps& maps, const Arguments& arguments) {
    if (!maps.project->description.newMap) return NotSaid();
    NewMapRequest asked{std::string(arguments.String(kId)), std::string(arguments.String(kName))};
    if (arguments.Has(kWidth)) asked.width = static_cast<std::uint32_t>(arguments.Integer(kWidth));
    if (arguments.Has(kDepth)) asked.depth = static_cast<std::uint32_t>(arguments.Integer(kDepth));
    return Done(maps, PlanNewMap(*maps.project, maps.workspace, asked, maps.ask));
}

Reply Remove(Maps& maps, const Arguments& arguments) {
    if (!maps.project->description.newMap) return NotSaid();
    return Done(maps, PlanRemoveMap(*maps.project, maps.workspace, std::string(arguments.String(kId)), {}, maps.ask));
}

MapOperationTable MakeOperations() {
    const auto size = ValueShape::Integer(kLeastSize, kMostSize);
    MapOperationTable table;
    table.Add({std::string(op::kNewMap), "Open a new map of flat ground. It goes into the game's files at once.",
               {Positional(std::string(kId), "What its files are called: a to z, 0 to 9 and _"), Positional(std::string(kName), "What the players see"),
                Shell::Optional(std::string(kWidth), size, "In metres"), Shell::Optional(std::string(kDepth), size, "In metres")},
               Shell::Effect::WritesOutside}, &New);
    table.Add({std::string(op::kRemoveMap), "Take a map that was opened with this editor out of the game, at once. Its files are moved, not deleted.",
               {Positional(std::string(kId), "What its files are called")}, Shell::Effect::WritesOutside}, &Remove);
    return table;
}

} // namespace

const MapOperationTable& MapOperations() {
    static const MapOperationTable table = MakeOperations();
    return table;
}

std::string MapCommandsHelp() {
    std::string text;
    for (const Shell::OperationInfo& info : MapOperations().Infos()) {
        text += "  gyo_editor " + info.name + " <game folder> " + Shell::Usage(info) + "\n      " + info.description + "\n";
    }
    return text;
}

int RunMapCommand(const std::span<const std::string> words, const std::string& userFolder, std::ostream& out, std::ostream& err) {
    const auto failed = [&](const auto& error, const int status) {
        err << "error: " << Base::Describe(error) << '\n';
        return status;
    };
    const Shell::OperationInfo* const info = words.empty() ? nullptr : MapOperations().Find(words[0]);
    if (info == nullptr || words.size() < 2) {
        err << "error: not a command and a game folder\n";
        return 2;
    }
    const auto arguments = Shell::ArgumentsFromCommandLine(*info, words.subspan(2));
    if (!arguments) return failed(arguments.error(), 2);
    auto opened = OpenProject(words[1]);
    if (!opened) return failed(opened.error(), 3);
    const auto project = std::make_shared<const Project>(std::move(*opened));
    Workspace workspace(userFolder, project->description.product, project->folder, project->content);
    auto ask = EachInItsTime(AskGame(project, workspace));
    Maps maps{project, std::move(workspace), std::move(ask)};
    const auto called = MapOperations().CallText(maps, info->name, *arguments);
    if (!called) return failed(called.error(), 2);
    if (!*called) {
        editor::Print(out, maps.refused.problems, AllWords());
        return failed(called->error(), maps.refused.isGames ? 5 : 4);
    }
    out << (*called)->text;
    return 0;
}

} // namespace editor::level
