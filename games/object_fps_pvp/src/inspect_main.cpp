// What the level editor asks of the game, without a window (tools/editor/docs/game-contract.zh-Hant.md):
//
//   gyo_object_fps_pvp-inspect describe FILE    writes the game's description (world/GameDescription.hpp) to FILE. The
//                                               one in the repository is games/object_fps_pvp/editor/description.json:
//                                               write it again after changing what a scene object's data may say
//
// Ends with 0 when it did what was asked, 1 when it could not (said on the standard error), 2 when it was not asked
// rightly. It is not installed with the game: only who makes the levels runs it.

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
#include <vector>

namespace {

namespace Base = GYO::Engine::Base;
namespace IO = GYO::Engine::IO;

int Usage() {
    std::cerr << "usage: gyo_object_fps_pvp-inspect describe FILE\n";
    return 2;
}

template <typename Error>
int Failed(const std::string& path, const Error& error) {
    std::cerr << path << ": " << Base::Describe(error) << '\n';
    return 1;
}

int Describe(const std::string& path) {
    const std::string text = object_fps_pvp::world::DescribeGame();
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

} // namespace

int main(int argc, char** argv) {
    namespace Console = GYO::Engine::OS::Console;
    const auto output = Console::Utf8ConsoleOutput::Enable();
    const auto arguments = Console::CommandLineUtf8(argc, argv);
    if (!arguments) {
        std::cerr << Base::Describe(arguments.error()) << '\n';
        return 2;
    }
    if (arguments->size() == 3 && (*arguments)[1] == "describe") return Describe((*arguments)[2]);
    return Usage();
}
