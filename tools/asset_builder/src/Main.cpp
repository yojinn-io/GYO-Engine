#include "asset_builder/Operations.hpp"

#include "engine/json/Document.hpp"
#include "engine/os/Console.hpp"
#include "engine/shell/CommandLine.hpp"

#include <iostream>
#include <span>
#include <string>
#include <string_view>

namespace {

using namespace asset_builder;
namespace Base = GYO::Engine::Base;

constexpr std::string_view kHelp =
    "Usage:\n"
    "  gyo_asset_builder import --content <content root> --file <file> --path <content path>\n"
    "                           --id <asset id> --type <type> [--catalog <catalog>] [--settings <JSON>]\n"
    "  gyo_asset_builder build --content <content root> [--source <content path>]\n"
    "  gyo_asset_builder check --content <content root> [--source <content path>]\n"
    "  gyo_asset_builder bake <build directory> [--product <product>]\n"
    "  gyo_asset_builder --help\n"
    "\n"
    "import copies a file to <content path> under the content root (not when it already\n"
    "is that file) and adds or updates its entry. A sound must be 48000 Hz PCM16 and a\n"
    "model must load under its settings, as the game reads them; other types are only\n"
    "registered. A new id goes to --catalog or to the first catalog content.json lists;\n"
    "a catalog that changes is written whole, one entry per line.\n"
    "build reads asset_build.json beside content.json and makes each build's outputs\n"
    "from its source, registering those no catalog has. Nothing is written unless\n"
    "every build passes. check says what a build would change, and writes nothing.\n"
    "bake runs the product's content target in a configured build directory (the\n"
    "command its content/<product>/bake.json names) and tells what became of each\n"
    "file: processed, cached, kept or copied; on a failure, which file and the\n"
    "processor's output. --product may be left out when the build directory has\n"
    "one product's content.\n"
    "Exit status: 0 done (check: up to date), 2 usage, 3 a file could not be read or\n"
    "written, or the build directory has no content of that product, 4 refused\n"
    "(check: a build would change something), 5 the bake failed.\n";

int ExitCode(const Error& error) {
    switch (error.code) {
    case ErrorCode::ReadFailed:
    case ErrorCode::WriteFailed:
    case ErrorCode::NotConfigured: return 3;
    case ErrorCode::BakeFailed: return 5;
    default: return 4;
    }
}

int Fail(const Error& error) {
    std::cerr << "error: " << Base::Describe(error) << '\n';
    return ExitCode(error);
}

int Usage(const std::string_view message) {
    std::cerr << "error: " << message << "\n\n" << kHelp;
    return 2;
}

// Whether asset.check's data says up_to_date false (a build would change something).
bool OutOfDate(const std::string& data) {
    const auto document = GYO::Engine::Json::Parse(data);
    if (!document) return false;
    const auto object = document->Root().AsObject();
    if (!object) return false;
    const auto upToDate = object->Find("up_to_date");
    return upToDate && upToDate->AsBool() && !*upToDate->AsBool();
}

// A command: its words through the operation's parameters, then the call. Usage (2) when the words do not fit; the
// operation's own error by ExitCode; its text on stdout, or check's out-of-date content on stderr with 4.
int Command(const std::string_view operation, const std::span<const std::string> words) {
    const OperationTable table = MakeOperationTable();
    const GYO::Engine::Shell::OperationInfo* info = table.Find(operation);
    auto arguments = GYO::Engine::Shell::ArgumentsFromCommandLine(*info, words);
    if (!arguments) return Usage(Base::Describe(arguments.error()));
    Session session;
    auto called = table.CallText(session, operation, *arguments);
    if (!called) return Usage(Base::Describe(called.error()));
    if (!*called) return Fail(called->error());
    const auto& reply = **called;
    if (operation == "asset.check" && OutOfDate(reply.data)) {
        std::cerr << reply.text;
        return 4;
    }
    std::cout << reply.text;
    return 0;
}

int Run(const std::span<const std::string> arguments) {
    if (arguments.size() < 2) return Usage("no command");
    const std::string_view command = arguments[1];
    if (command == "--help") {
        std::cout << kHelp;
        return 0;
    }
    if (const std::string_view operation = OperationForCommand(command); !operation.empty()) {
        return Command(operation, arguments.subspan(2));
    }
    return Usage("unknown command " + std::string(command));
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
