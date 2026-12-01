#pragma once

#include "engine/kernel/World.hpp"
#include "engine/logging/Level.hpp"

#include <string_view>

// The snapshot Inspect writes (Inspect.hpp): its whole run of records, from "begin" to "end", in one call; nothing
// it reads (spans of the FrozenRegistry) is kept after it returns.

namespace GYO::Engine::WorldInspection::Detail {

// sourceWorld: the World this one extracts from (WorldSetup::ExtractFrom), named in the extract reads; empty: none.
void WriteRegistrySnapshot(const Kernel::World& world, Logging::Level level, std::string_view sourceWorld);

} // namespace GYO::Engine::WorldInspection::Detail
