#pragma once

#include <span>
#include <string>

#include "engine/shell/Operation.hpp"
#include "engine/shell/ShellFailure.hpp"

// An operation's arguments from a command line. The words are those after the command (the program and its
// subcommand already taken):
//
//     gyo_voxel_map_editor import-gox town.gox town.grid.json --exclude-layer "ref*" --cell-size 0.25
//                                     ^ words
//
// - Positional parameters take the words that do not start with "--", in parameter order; a word more is refused.
// - Any other parameter is "--name value", with "-" for each "_" of its name. A value starting with "--" is missing
//   (a negative number such as -1 is a value). A Boolean is "--name" alone (true). An Array takes the option once per
//   item; an item that is itself an array of scalars is written comma-separated ("0,0,0"). A deeper item cannot be
//   written on the command line. Giving a scalar option twice is refused.
// - Words become JSON as their parameter's kind: Integer a whole decimal number, Number any finite number, Boolean
//   (positional) "true" or "false", String and Choice the word itself. Whether the value fits (ranges, choices,
//   required parameters) is left to the call that takes the arguments.
namespace GYO::Engine::Shell {

// The arguments object as JSON text, for Json::Parse and OperationTable::Call. InvalidArguments for words the
// parameters do not take (detail: the word, or the option, and why); WriteFailed when the JSON cannot be written.
[[nodiscard]] ShellResult<std::string> ArgumentsFromCommandLine(const OperationInfo& info,
                                                                std::span<const std::string> words);

// The parameters as a command line takes them, for a tool's help text:
// "<grid> <map-dir> [--cell-size <number>] [--exclude-layer <string>]...". Optional positional parameters are in
// brackets; a required option is not.
[[nodiscard]] std::string Usage(const OperationInfo& info);

} // namespace GYO::Engine::Shell
