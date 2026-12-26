#pragma once

#include "asset_builder/Error.hpp"

#include "engine/shell/OperationTable.hpp"

#include <string_view>

// AssetBuilder's operations: each registered once in the table, called by the command line and tests
// (engine/modules/shell). They work on files only, so the context holds nothing.
namespace asset_builder {

struct Session final {};

using OperationTable = GYO::Engine::Shell::OperationTable<Session, Error>;

// asset.import, asset.build, asset.check and asset.bake. Reply::text is what the command line prints; Reply::data is a JSON
// object. asset.check answers whether a build would change anything: up_to_date, and the outputs missing, the outputs
// different and the ids unregistered. asset.bake answers what became of each deployed file (Bake.hpp) and the build's
// output.
void AddOperations(OperationTable& table);

// The table with every operation.
[[nodiscard]] OperationTable MakeOperationTable();

// The command line's command for an operation ("import" ↔ asset.import, "build" ↔ asset.build, "check" ↔
// asset.check, "bake" ↔ asset.bake); empty when the command is none of them.
[[nodiscard]] std::string_view OperationForCommand(std::string_view command);

} // namespace asset_builder
