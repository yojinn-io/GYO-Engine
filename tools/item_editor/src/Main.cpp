#if GYO_ITEM_EDITOR_GUI
#include "item_editor/Gui.hpp"
#endif
#include "item_editor/Operations.hpp"

#include "engine/base/Assert.hpp"
#include "engine/json/Document.hpp"
#include "engine/os/Console.hpp"
#include "engine/shell/CommandLine.hpp"

#include <iostream>
#include <span>
#include <string>
#include <string_view>

namespace {

using namespace item_editor;
namespace Base = GYO::Engine::Base;

constexpr std::string_view kHelp =
    "Usage:\n"
#if GYO_ITEM_EDITOR_GUI
    "  gyo_item_editor [[<document>] --content <content root>]\n"
#endif
    "  gyo_item_editor info <document> --content <content root>\n"
    "  gyo_item_editor roundtrip <document> --content <content root>\n"
    "  gyo_item_editor set <document> <id> <field> <value> --content <content root>\n"
    "  gyo_item_editor add <document> <id> [--from <id>] --content <content root>\n"
    "  gyo_item_editor remove <document> <id> --content <content root>\n"
    "  gyo_item_editor --help\n"
    "\n"
#if GYO_ITEM_EDITOR_GUI
    "Without a command the editor opens its window, under the content root and with\n"
    "the document given. The commands below need no window.\n"
#endif
    "A document (gyo.item_db) is an item database: one record per item, its name,\n"
    "description, slots, weapon file, stack, caliber, container, ground size and color.\n"
    "The document and the files it names are under a content root (the folder\n"
    "AssetBuilder's --content names); it names the weapon file by a path relative to\n"
    "itself. Making a game's data from it is AssetBuilder's; the editor writes nothing else.\n"
    "info lists the records and the files the document names that are not there.\n"
    "roundtrip reads a document and writes it again in memory: done when the text\n"
    "comes back byte for byte (the file is only read).\n"
    "set, add and remove open the document, make the one change and save it. A value\n"
    "is JSON: 90, '\"Nails\"' (a string in quotes), '[0.2, 0.1, 0.1]', null to remove;\n"
    "a weapon is a file under the content root, named as on this machine (absolute, or\n"
    "relative to the working folder), as '\"content/weapons/a/weapon.json\"'.\n"
    "remove does not change what else names the id.\n"
    "Exit status: 0 done, 2 usage, 3 a file could not be read or written,\n"
    "4 an invalid document, value or path, a document roundtrip does not write back\n"
    "byte for byte, or the file changed on disk.\n";

int ExitCode(const Error& error) {
    switch (error.code) {
    case ErrorCode::ReadFailed:
    case ErrorCode::WriteFailed: return 3;
    case ErrorCode::InvalidDocument:
    case ErrorCode::InvalidReference:
    case ErrorCode::ChangedOnDisk:
    case ErrorCode::UnknownItem:
    case ErrorCode::UnknownField:
    case ErrorCode::InvalidValue: return 4;
    }
    return 4;
}

int Fail(const Error& error) {
    std::cerr << "error: " << Base::Describe(error) << '\n';
    return ExitCode(error);
}

int Usage(const std::string_view message) {
    std::cerr << "error: " << message << "\n\n" << kHelp;
    return 2;
}

// A command: its words through the operation's parameters, then the call. Usage (2) when the words do not fit; the
// operation's own error by ExitCode; its text on stdout.
int Command(const std::string_view operation, const std::span<const std::string> words) {
    const OperationTable table = MakeOperationTable();
    const GYO::Engine::Shell::OperationInfo* info = table.Find(operation);
    if (info == nullptr) return Usage("no such command");
    auto arguments = GYO::Engine::Shell::ArgumentsFromCommandLine(*info, words);
    if (!arguments) return Usage(Base::Describe(arguments.error()));
    // The commands work on files: the database they are given is not used.
    ItemDatabase unused;
    auto called = table.CallText(unused, operation, *arguments);
    if (!called) return Usage(Base::Describe(called.error()));
    if (!*called) return Fail(called->error());
    std::cout << (*called)->text;
    return 0;
}

#if GYO_ITEM_EDITOR_GUI
// The window, its words read as a command's are: --content <content root> and, if given, a document under it.
int Window(const std::span<const std::string> words) {
    namespace Shell = GYO::Engine::Shell;
    Shell::Parameter document = Shell::Positional(std::string(key::kDocument), "The document to open");
    document.required = false;
    const Shell::OperationInfo info{
        .name = "window",
        .description = "The editor's window.",
        .parameters = {document, Shell::Required(std::string(key::kContent), Shell::ValueShape::String(), "The content root")}};
    auto text = Shell::ArgumentsFromCommandLine(info, words);
    if (!text) return Usage(Base::Describe(text.error()));
    // The JSON the command line was turned into: an object of strings.
    const auto parsed = GYO::Engine::Json::Parse(*text);
    GYO_ASSERT(parsed.has_value());
    const auto object = parsed->Root().AsObject();
    GYO_ASSERT(object.has_value());
    const auto member = [&](const std::string_view name) {
        const auto value = object->Find(name);
        if (!value) return std::string();
        const auto string = value->AsString();
        GYO_ASSERT(string.has_value());
        return std::string(*string);
    };
    // The window is named by its --content; a first word without one is a command this editor does not have.
    if (!object->Find(key::kContent)) return Usage("unknown command " + words.front());
    return RunEditorWindow(member(key::kContent), member(key::kDocument));
}
#endif

int Run(const std::span<const std::string> arguments) {
#if GYO_ITEM_EDITOR_GUI
    // No command: the window. The commands are dispatched before anything touches a window or a device, so they run where
    // there is no display.
    if (arguments.size() < 2) return RunEditorWindow({}, {});
#endif
    if (arguments.size() < 2) return Usage("no command");
    const std::string_view command = arguments[1];
    if (command == "--help") {
        std::cout << kHelp;
        return 0;
    }
    if (const std::string_view operation = OperationForCommand(command); !operation.empty()) {
        return Command(operation, arguments.subspan(2));
    }
#if GYO_ITEM_EDITOR_GUI
    return Window(arguments.subspan(1));
#else
    return Usage("unknown command " + std::string(command));
#endif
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
