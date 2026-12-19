#include "engine/orchestration/GenerationGate.hpp"

#include "engine/base/Assert.hpp"

namespace GYO::Engine::Orchestration {

void GenerationGate::Hold() noexcept { holds_.fetch_add(1, std::memory_order_acq_rel); }

void GenerationGate::Release() noexcept {
    std::size_t before = holds_.load(std::memory_order_acquire);
    do {
        GYO_ASSERT(before > 0 && "GenerationGate::Release without a Hold");
        if (before == 0) return;
    } while (!holds_.compare_exchange_weak(before, before - 1, std::memory_order_acq_rel, std::memory_order_acquire));
}

} // namespace GYO::Engine::Orchestration
