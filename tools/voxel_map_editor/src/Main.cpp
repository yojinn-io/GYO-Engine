#include "voxel_map_editor/Document.hpp"
#include "voxel_map_editor/Operations.hpp"

#if GYO_VOXEL_MAP_EDITOR_GUI
#include "voxel_map_editor/Gui.hpp"
#endif

#include "engine/json/Document.hpp"
#include "engine/os/Console.hpp"
#include "engine/shell/CommandLine.hpp"

#include <iostream>
#include <span>
#include <string>
#include <string_view>

namespace {

using namespace voxel_map_editor;
namespace Base = GYO::Engine::Base;

constexpr std::string_view kHelp =
    "Usage:\n"
    "  gyo_voxel_map_editor edit        <grid> <map-dir>\n"
    "  gyo_voxel_map_editor build-map   <grid> <map-dir>\n"
    "  gyo_voxel_map_editor verify-map  <grid> <map-dir>\n"
    "  gyo_voxel_map_editor inspect     <grid>\n"
    "  gyo_voxel_map_editor inspect-map <map-dir>\n"
    "  gyo_voxel_map_editor import-boxes <json> <pointer> <grid>\n"
    "  gyo_voxel_map_editor import-gox <file.gox> <grid> [--exclude-layer <pattern>]...\n"
    "                       [--block <RRGGBB>=<shape>]... [--cell-size <metres>]\n"
    "  gyo_voxel_map_editor synthesize building|km2-ground|km2-building <map-dir> [--size <cells>] [--grid <grid>]\n"
    "  gyo_voxel_map_editor bake-nav   <map-dir> <settings> <bodies> <nav-dir>\n"
    "  gyo_voxel_map_editor verify-nav <map-dir> <settings> <bodies> <nav-dir>\n"
    "  gyo_voxel_map_editor --help\n"
    "\n"
    "edit opens the window (the gui variant; with no command it opens with nothing\n"
    "open): <grid> is a new grid when it does not exist, and each save writes it and\n"
    "the map in <map-dir> together. The keys are Goxel's (README).\n"
    "build-map bakes a gyo.voxel_grid into the chunked map: <map-dir>/map.json and its\n"
    "region files under <map-dir>/regions (region files of the old map that the new\n"
    "index does not list are removed). Every text is read back with the voxel_map\n"
    "Module first. verify-map bakes again and compares map.json and every region\n"
    "file it lists. inspect summarizes a grid; inspect-map reads a map with the\n"
    "voxel_map Module only and summarizes it.\n"
    "A map goes into a game's content with AssetBuilder's import (--file\n"
    "<map-dir>/map.json, --type voxel_map): it copies the index and the regions the\n"
    "index names and registers them.\n"
    "import-boxes makes a grid of cubes from the boxes at a JSON pointer (for\n"
    "example /walls), each {\"min\": [x, y, z], \"max\": [x, y, z]} in whole cells.\n"
    "import-gox makes a grid of a Goxel file: the visible layers with blocks of their\n"
    "own, merged in file order, minus the layers whose name matches an\n"
    "--exclude-layer pattern ('*' any run, '?' one character). Goxel's (x, y, z) is\n"
    "the cell (x, z, y). One block per colour, named c_rrggbb, a cube unless --block\n"
    "gives the colour a shape (cube, slab, stair). --cell-size is 0.5 by default.\n"
    "synthesize makes a synthetic grid in memory and bakes it into <map-dir>: building\n"
    "(256 x 48 x 256 cells), km2-ground and km2-building (--size x --size cells, 2000\n"
    "by default, a multiple of 16). --grid also writes the grid (source_sha256 is of\n"
    "that text). A km2 map takes gigabytes of memory and tens of seconds.\n"
    "bake-nav bakes where a body can walk on a map: <settings> is the map's\n"
    "<map>.nav.json, <bodies> the game's nav_bodies.json, and the data goes to\n"
    "<nav-dir>/<body>/nav.json and its tiles, for every body the settings name.\n"
    "verify-nav says whether that data is of this map, these settings and this version\n"
    "of the tool.\n"
    "Exit status: 0 done, 1 an input the formats refuse, 2 usage, 3 a file could\n"
    "not be read or written, 4 verify-map found a different map or verify-nav data\n"
    "that is out of date.\n";

int Fail(const Error& error) {
    std::cerr << "error: " << Base::Describe(error) << '\n';
    switch (error.code) {
    case ErrorCode::ReadFailed:
    case ErrorCode::WriteFailed: return 3;
    // A value the command's options take in form but not in fact (a --block that is not <RRGGBB>=<shape>).
    case ErrorCode::InvalidOption: return 2;
    default: return 1;
    }
}

int Usage(const std::string_view message) {
    std::cerr << "error: " << message << "\n\n" << kHelp;
    return 2;
}

// Whether a verify operation's data says same false (it found something else).
bool Different(const std::string& data) {
    const auto document = GYO::Engine::Json::Parse(data);
    if (!document) return false;
    const auto object = document->Root().AsObject();
    if (!object) return false;
    const auto same = object->Find("same");
    return same && same->AsBool() && !*same->AsBool();
}

// A command: its words through the operation's parameters, then the call. Usage (2) when the words do not fit; the
// operation's own error by Fail; its text on stdout, or what a verify command found different on stderr with 4.
int Command(const std::string_view operation, const std::span<const std::string> words) {
    const OperationTable table = MakeOperationTable();
    const GYO::Engine::Shell::OperationInfo* info = table.Find(operation);
    auto arguments = GYO::Engine::Shell::ArgumentsFromCommandLine(*info, words);
    if (!arguments) return Usage(Base::Describe(arguments.error()));
    // The commands work on files only: the document they are given stays closed.
    VoxelDocument document;
    auto called = table.CallText(document, operation, *arguments);
    if (!called) return Usage(Base::Describe(called.error()));
    if (!*called) return Fail(called->error());
    const auto& reply = **called;
    if (Different(reply.data)) {
        std::cerr << reply.text;
        return 4;
    }
    std::cout << reply.text;
    return 0;
}

int Run(const std::span<const std::string> arguments) {
#if GYO_VOXEL_MAP_EDITOR_GUI
    // No command: the window with nothing open. The commands are dispatched before anything touches a window or a
    // device, so they run where there is no display.
    if (arguments.size() < 2) return RunEditorWindow({});
#endif
    if (arguments.size() < 2) return Usage("a command is required");
    const std::string& command = arguments[1];
    if (command == "--help" || command == "-h") {
        std::cout << kHelp;
        return 0;
    }
    if (command == "edit") {
        if (arguments.size() != 4) return Usage("edit takes <grid> <map-dir>");
#if GYO_VOXEL_MAP_EDITOR_GUI
        return RunEditorWindow({arguments[2], arguments[3]});
#else
        return Usage("this build has no window (the cli variant): edit needs the gui variant");
#endif
    }
    if (const std::string_view operation = OperationForCommand(command); !operation.empty()) {
        return Command(operation, arguments.subspan(2));
    }
    return Usage("unknown command " + command);
}

} // namespace

int main(int argc, char* argv[]) {
    namespace Console = GYO::Engine::OS::Console;
    const auto output = Console::Utf8ConsoleOutput::Enable();
    auto arguments = Console::CommandLineUtf8(argc, argv);
    if (!arguments) {
        std::cerr << "error: " << Base::Describe(arguments.error()) << '\n';
        return 2;
    }
    return Run(*arguments);
}
