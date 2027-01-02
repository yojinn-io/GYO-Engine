// What the level editor asks of the game, without a window (tools/editor/docs/game-contract.zh-Hant.md):
//
//   gyo_object_fps_pvp-inspect describe FILE    writes the game's description (world/GameDescription.hpp) to FILE. The
//                                               one in the repository is games/object_fps_pvp/editor/description.json:
//                                               write it again after changing what a scene object's data may say
//   gyo_object_fps_pvp-inspect check ASK ANSWER reads the game's content with the files ASK gives in place of the
//                                               content's, and writes what does not read to ANSWER (world/ContentCheck.hpp)
//
//   gyo_object_fps_pvp-inspect nav-settings CONTENT ARENA ANSWER
//                                               writes to ANSWER what the terrain of the arena file ARENA
//                                               ("maps/pvp_arena.json") has to be baked with (world/NavSettings.hpp)
//   gyo_object_fps_pvp-inspect nav-settings CONTENT ARENA --write SETTINGS
//                                               writes those settings themselves, for voxel_map_editor bake-nav; nothing
//                                               when there is nothing to bake
//
// Ends with 0 when it did what was asked, 1 when it could not (said on the standard error), 2 when it was not asked
// rightly. Only who makes the levels runs it: it is in the package for the editor, not for a player.

#include "object_fps_pvp/world/SceneKinds.hpp"
#include "object_fps_pvp/world/ContentCheck.hpp"
#include "object_fps_pvp/world/ContentRead.hpp"
#include "object_fps_pvp/world/NavSettings.hpp"
#include "world/ContentText.hpp"
#include "world/GameDescription.hpp"

#include "engine/base/Error.hpp"
#include "engine/base/Span.hpp"
#include "engine/io/fs/NativeFileSystem.hpp"
#include "engine/io/helpers/WriteFileAtomically.hpp"
#include "engine/os/Console.hpp"

#include <cstddef>
#include <iostream>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace {

namespace Base = GYO::Engine::Base;
namespace IO = GYO::Engine::IO;
namespace PW = object_fps_pvp::world;

int Usage() {
    std::cerr << "usage: gyo_object_fps_pvp-inspect describe FILE\n"
                 "       gyo_object_fps_pvp-inspect check ASK ANSWER\n"
                 "       gyo_object_fps_pvp-inspect nav-settings CONTENT ARENA (ANSWER | --write SETTINGS)\n";
    return 2;
}

template <typename Error>
int Failed(const std::string& path, const Error& error) {
    std::cerr << path << ": " << Base::Describe(error) << '\n';
    return 1;
}

int Write(const std::string& path, const std::string& text) {
    const auto uri = IO::FS::NativeFileUri(path);
    if (!uri) return Failed(path, uri.error());
    IO::FS::NativeFileSystem files;
    // The text's bytes as they are: its lines end the same on every machine.
    const auto bytes = std::as_bytes(std::span(text));
    const auto written = IO::Helpers::WriteFileAtomically(files, *uri, Base::ConstSpan<std::byte>(bytes.data(), bytes.size()),
                                                          {.createParentDirectories = true});
    if (!written) return Failed(path, written.error());
    return 0;
}

int Check(const std::string& ask, const std::string& answer) {
    IO::FS::NativeFileSystem files;
    std::string error;
    const auto asked = PW::ReadContentText(files, ask, error);
    if (!asked) {
        std::cerr << error << '\n';
        return 2;
    }
    const auto request = PW::ParseCheckRequest(*asked, error);
    if (!request) {
        std::cerr << ask << ": " << error << '\n';
        return 2;
    }
    std::vector<PW::ReplacedFile> replaced;
    for (const auto& [path, file] : request->replace) {
        auto text = PW::ReadContentText(files, file, error);
        if (!text) {
            std::cerr << error << '\n';
            return 2;
        }
        replaced.push_back({.path = path, .text = std::move(*text)});
    }
    const PW::ContentRead read = PW::CheckGameContent(request->content, PW::SceneKinds(), replaced, request->privateAssets);
    if (!read.unknown.empty()) {
        for (const std::string& path : read.unknown) std::cerr << ask << ": '" << path << "' is of no kind the game checks\n";
        return 2;
    }
    return Write(answer, PW::CheckAnswerText(read));
}

// settings: whether to is the settings file itself, not the editor's answer.
int NavSettings(const std::string& content, const std::string& arena, const std::string& to, const bool settings) {
    const auto answer = PW::AskNavSettings(content, PW::SceneKinds(), arena);
    if (!answer) {
        std::cerr << arena << ": maps/arenas.json does not list it\n";
        return 2;
    }
    for (const auto& problem : answer->problems) std::cerr << problem.error << '\n';
    if (answer->refused) std::cerr << arena << ": " << answer->refused->en << '\n';
    if (answer->notNeeded) std::cerr << arena << ": " << answer->notNeeded->en << '\n';
    for (const auto& one : answer->leftOut) std::cerr << arena << ": no size fits '" << one.character << "' (object " << one.object << ")\n";
    // Not done, though it is answered: whoever runs it by hand is not to take the old settings for new ones.
    const bool failed = answer->refused || !answer->problems.empty();
    if (settings && answer->settings.empty()) return failed ? 1 : 0;
    const int written = Write(to, settings ? answer->settings : PW::NavAnswerText(*answer));
    return written != 0 ? written : (failed ? 1 : 0);
}

} // namespace

int main(int argc, char** argv) {
    namespace Console = GYO::Engine::OS::Console;
    const auto output = Console::Utf8ConsoleOutput::Enable();
    const auto arguments = Console::CommandLineUtf8(argc, argv);
    if (!arguments) {
        std::cerr << Base::Describe(arguments.error()) << '\n';
        return 2;
    }
    if (arguments->size() == 3 && (*arguments)[1] == "describe") return Write((*arguments)[2], PW::DescribeGame());
    if (arguments->size() == 4 && (*arguments)[1] == "check") return Check((*arguments)[2], (*arguments)[3]);
    if (arguments->size() >= 5 && (*arguments)[1] == "nav-settings") {
        const bool settings = (*arguments)[4] == "--write";
        if (arguments->size() == (settings ? 6U : 5U)) return NavSettings((*arguments)[2], (*arguments)[3], arguments->back(), settings);
    }
    return Usage();
}
