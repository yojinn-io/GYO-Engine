#include "engine/orchestration/WorldGeneration.hpp"

#include "engine/base/Assert.hpp"
#include "engine/orchestration/GenerationGate.hpp"

namespace GYO::Engine::Orchestration {

namespace Detail {

bool IsGenerating(Kernel::Res<WorldGeneration> generation) {
    return generation->generating;
}

bool HasGenerated(Kernel::Res<WorldGeneration> generation) {
    return !generation->generating;
}

} // namespace Detail

Kernel::ConditionRef WhileGenerating() {
    return Kernel::Condition<&Detail::IsGenerating>("WhileGenerating");
}

Kernel::ConditionRef AfterGenerating() {
    return Kernel::Condition<&Detail::HasGenerated>("AfterGenerating");
}

} // namespace GYO::Engine::Orchestration

namespace GYO::Engine::Orchestration {

void GenerationGate::Hold() noexcept { holds_.fetch_add(1, std::memory_order_acq_rel); }

void GenerationGate::Release() noexcept {
    const std::size_t before = holds_.fetch_sub(1, std::memory_order_acq_rel);
    GYO_ASSERT(before > 0 && "GenerationGate::Release without a Hold");
}

} // namespace GYO::Engine::Orchestration
