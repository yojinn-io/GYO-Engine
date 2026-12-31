#include "editor/level/MapCommands.hpp"

#include "editor/foundation/GameProgram.hpp"
#include "editor/foundation/Settings.hpp"
#include "editor/level/Level.hpp"
#include "editor/level/NewMap.hpp"
#include "editor/level/TerrainImport.hpp"

#include "engine/shell/CommandLine.hpp"

#include <cstddef>
#include <cstdint>
#include <ostream>
#include <utility>
#include <vector>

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
constexpr std::string_view kFile = "file";
constexpr std::string_view kLayers = "layers";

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
    std::string text = AllWords().Text(plan->change->done, Language::English) + "\n";
    for (const Phrase& note : plan->change->notes) text += AllWords().Text(note, Language::English) + "\n";
    return Shell::Reply{std::move(text), {}};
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

// Whoever has the game gets the whole file, and the game's files are public: what is not used is in it as well.
Reply Layers(Maps& maps, const Arguments& arguments) {
    if (!maps.project->description.newMap) return NotSaid();
    const std::string map(arguments.String(kId));
    const std::string file = arguments.Has(kFile) ? std::string(arguments.String(kFile)) : ImportedFile(*maps.project, map);
    const auto layers = ReadLayers(*maps.project, map, file);
    if (!layers) return Base::Err(layers.error());
    const auto listed = [](const std::vector<std::string>& names) {
        std::string text;
        for (const std::string& name : names) text += (text.empty() ? "" : ", ") + name;
        return text;
    };
    std::string text = "All of these are in the file, also those that are not used.\n";
    if (layers->isOther) text += AllWords().Text({"terrain.other_layers", {}}, Language::English) + "\n";
    for (std::size_t at = 0; at < layers->all.size(); ++at) {
        const TerrainLayer& layer = layers->all[at];
        text += std::to_string(at + 1) + (layer.isUsed ? "  used      " : "  not used  ") + "\"" + layer.name + "\"  ";
        text += layer.hasBlocks ? std::to_string(layer.blocks) + " blocks" : "no blocks of its own";
        if (!layer.isShown) text += ", hidden in Goxel";
        if (!layer.unread.empty()) text += ", also has: " + listed(layer.unread);
        text += "\n";
    }
    if (!layers->unread.empty()) text += "The file also has: " + listed(layers->unread) + "\n";
    return Shell::Reply{std::move(text), {}};
}

Reply Import(Maps& maps, const Arguments& arguments) {
    if (!maps.project->description.newMap) return NotSaid();
    TerrainRequest asked{std::string(arguments.String(kId)), std::string(arguments.String(kFile)), {}};
    if (arguments.Has(kLayers)) {
        for (const auto number : arguments.Array(kLayers)) asked.layers.push_back(static_cast<std::size_t>(Shell::IntegerOf(number) - 1));
    } else {
        const auto layers = ReadLayers(*maps.project, asked.map, asked.file);
        if (!layers) return Base::Err(layers.error());
        if (layers->isOther) {
            maps.refused.problems = {{.message = Phrase{"terrain.other_layers", {}}}};
            return Base::Err(Error::Make(ErrorCode::CannotPlace, "nothing was done"));
        }
        for (std::size_t at = 0; at < layers->all.size(); ++at) {
            if (layers->all[at].isUsed) asked.layers.push_back(at);
        }
    }
    return Done(maps, PlanTerrain(*maps.project, maps.workspace, asked, maps.ask));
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
    table.Add({std::string(op::kTerrainLayers), "List every layer of the .gox file a map's ground is from, and whether it is used.",
               {Positional(std::string(kId), "The map"), Shell::Optional(std::string(kFile), ValueShape::String(), "Another .gox file, as it would be used for the map")},
               Shell::Effect::ReadOnly}, &Layers);
    table.Add({std::string(op::kImportTerrain), "Make the ground of a map that was opened with this editor from a .gox file. It goes into the game's files at once.",
               {Positional(std::string(kId), "The map"), Positional(std::string(kFile), "The .gox file"),
                Shell::Optional(std::string(kLayers), ValueShape::ArrayOf(ValueShape::Integer(1), 1),
                                "A layer that is used, by its number, given once for each. Without any: those used the last time, or else those Goxel shows")},
               Shell::Effect::WritesOutside}, &Import);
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
