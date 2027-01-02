#pragma once

#include "editor/assets/Assets.hpp"
#include "editor/foundation/Saving.hpp"

#include "engine/shell/OperationTable.hpp"

#include <iosfwd>
#include <span>
#include <string>
#include <string_view>

// What can be done to a game's assets, by name.
namespace editor::assets {

namespace op {
inline constexpr std::string_view kList = "assets.list";
inline constexpr std::string_view kUses = "assets.uses";
inline constexpr std::string_view kCheck = "assets.check";
inline constexpr std::string_view kImport = "assets.import";
inline constexpr std::string_view kReplace = "assets.replace";
inline constexpr std::string_view kExport = "assets.export";
inline constexpr std::string_view kDelete = "assets.delete";
} // namespace op

// Their parameters.
namespace arg {
inline constexpr std::string_view kKind = "kind";
inline constexpr std::string_view kAsset = "asset";
inline constexpr std::string_view kFile = "file";
inline constexpr std::string_view kName = "name";
inline constexpr std::string_view kMadeBy = "made_by";
inline constexpr std::string_view kLicense = "license";
inline constexpr std::string_view kFrom = "from";
inline constexpr std::string_view kSame = "same";
inline constexpr std::string_view kBase = "base";
} // namespace arg

struct Session final {
    Assets assets;
    // The game, before a model is exchanged.
    PendingSave::Ask ask;
    // What the last call found wrong, also of a file it brought in.
    Problems problems{};
};

using OperationTable = GYO::Engine::Shell::OperationTable<Session, Error>;
[[nodiscard]] const OperationTable& Operations();

// What the command line takes, for the program's help.
[[nodiscard]] std::string CommandsHelp();
// <operation> <game folder> [its words]. The exit status is as level::RunCommand's; 5: something is wrong with an asset.
[[nodiscard]] int RunCommand(std::span<const std::string> words, const std::string& userFolder, std::ostream& out, std::ostream& err);

} // namespace editor::assets
