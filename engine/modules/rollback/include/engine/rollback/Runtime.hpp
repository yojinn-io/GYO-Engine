#pragma once

// What the rollback Module puts into a World that chose a strategy (rollback
// declaration 5.3, 5.7): the strategy to call and the step schedule; the
// rollbacks given up, sent as RollbackAbandoned (authority-rollback declaration
// 10.3: an E3 told as a message, as the time Module's TimeDiscarded; a product
// that wants it in the log forwards it with WorldLogging::Forward).

#include "engine/kernel/Hash.hpp"
#include "engine/rollback/RollbackStrategy.hpp"

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace GYO::Engine::Rollback {

// The strategy is shared with the World description that chose it (as the authority Module's AuthorityRegistry
// holds its strategy): the World does not depend on the description outliving it.
struct RollbackRuntime {
    // Not simulation state: it is not in the World summary.
    static constexpr bool kInSummary = false;
    std::shared_ptr<RollbackStrategy> strategy;
    std::string stepSchedule;
};

// A retained message: a rollback to step requested was given up at step tick (further back than depth).
struct RollbackAbandoned {
    std::uint64_t requested = 0;
    std::uint64_t tick = 0;
    std::uint64_t depth = 0;
};
inline void HashValue(Kernel::Hasher& h, const RollbackAbandoned& v) {
    HashValue(h, v.requested);
    HashValue(h, v.tick);
    HashValue(h, v.depth);
}

// The notes the exclusive rollback System leaves for the System that sends them (an ExclusiveWorld writes no message).
struct RollbackPending {
    std::vector<RollbackAbandoned> abandoned;
};
inline void HashValue(Kernel::Hasher& h, const RollbackPending& v) {
    h.U64(v.abandoned.size());
    for (const RollbackAbandoned& note : v.abandoned) HashValue(h, note);
}

// The schedule of a World with a strategy that RunRollback runs once in each rollback, after Restore and before
// Resimulate. A Module that holds values of the entities a rollback brings back (the net Module) writes them here, so
// that the steps run again see those entities whole; there is no such moment between the frame's Systems. The data
// that rolls back and the alive entities are the target step's; the Tick, the time and the inputs are still the
// present's (Resimulate rewinds them), and "resimulating" is raised. Only data that does not roll back is written here:
// the step's first run had no such write, so one of data that rolls back would make the two runs differ (R-2).
inline constexpr std::string_view kRollbackRestoredSchedule = "RollbackRestored";
inline constexpr std::string_view kRollbackRestoredStage = "Update";

// RunRollback as an order target: a System of the decide stage that must run before it orders itself `before` it.
struct RunRollbackSystem final {
    static constexpr std::string_view kName = "RunRollback";
};

// The Systems of the rollback Module (RollbackModule.cpp).
Base::Result<void, Kernel::KernelError> RecordStep(Exclusive world);
Base::Result<void, Kernel::KernelError> RunRollback(Exclusive world);
Base::Result<void, Kernel::KernelError> CorrectFrame(Exclusive world);
Base::Result<void, Kernel::KernelError> SendRollbackNotes(Kernel::ResMut<RollbackPending> pending,
                                                                  Kernel::MessageWriter<RollbackAbandoned> notes);

} // namespace GYO::Engine::Rollback
