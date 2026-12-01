#pragma once

#include <cstdint>
#include <string_view>

#include "engine/logging/Level.hpp"
#include "engine/orchestration/Setup.hpp"

// The maintenance channel (docs/architecture/target/v2/world-inspection-declaration.zh-Hant.md; Design
// Invariants in docs/architecture/target/v2/world-inspection.zh-Hant.md): a Module an author chooses. It reads
// only the Kernel's public read surface (the World's FrozenRegistry and its WorldOptions) and writes what it reads as
// logging records, one fact per record, all of category kCategory. Reading, sorting, comparing, hashing and
// showing them is for whoever reads the records (a tool, a test), not for this Module.
//
//     WorldInspection::Inspect(setup);                       // in a World's build
//
// A snapshot is a run of records from a "begin" record to an "end" record that carries how many records the
// snapshot has; every record carries "contract" (kContract), "version" (FrozenRegistry::Version()) and "n" (its
// place in the snapshot, from 0). A registry snapshot goes when the World is built and again after each change of
// the registry's version. Its first record after "begin" is the World's own declaration (WorldOptions), fixed when the
// World is made; nothing that changes while the World runs (counters, KernelSettings) is in it.
//
// Nothing is read or written while no Logger is installed (with none, every record would go to standard error)
// or while no sink takes kCategory at the options' level; the version then counts as not sent, so a sink opened
// later gets the current snapshot at the next round. While some sink already takes them, a sink opened later gets
// the next snapshot only (the version was sent). Nothing is registered in the Registry: using this changes no
// Plan, no registry content and no World summary.

namespace GYO::Engine::WorldInspection {

inline constexpr std::string_view kCategory = "world_inspection";
// The version of the records' shape (the Data Contract): raised whenever a section or field changes after the shape
// has had readers. Version 1 changed shape only before its first merge.
inline constexpr std::uint64_t kContract = 1;

struct InspectOptions final {
    Logging::Level level = Logging::Level::Debug;
};

// In the World's build. Registers a prepare function (the first snapshot) and an exchange function "out" (a new
// snapshot when FrozenRegistry::Version() differs from the version last sent). Both always succeed.
void Inspect(Orchestration::WorldSetup& setup, InspectOptions options = {});

} // namespace GYO::Engine::WorldInspection
