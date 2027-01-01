#include "editor/level/gui/MapFile.hpp"

#include <algorithm>
#include <utility>

namespace editor::level::gui {
namespace {

bool Is(const std::uint64_t step, const std::uint64_t other) { return step != 0 && step == other; }

} // namespace

// The numbers of a history only grow.
std::uint64_t StepOrder::NewIn(std::uint64_t Pair::*const of, const std::uint64_t last) const {
    const bool isNew = last > seen_.*of && std::ranges::none_of(made_, [&](const Pair& one) { return one.*of == last; });
    return isNew ? last : 0;
}

void StepOrder::See(const Steps& scene, const Steps& file) {
    for (const auto& [steps, of] : {std::pair{&scene, &Pair::scene}, {&file, &Pair::file}}) {
        if (steps->last != 0 || steps->next != 0) continue;
        for (Pair& one : made_) one.*of = 0;
    }
    const Pair made{NewIn(&Pair::scene, scene.last), NewIn(&Pair::file, file.last)};
    seen_ = {scene.last, file.last};
    if (made.scene == 0 && made.file == 0) return;
    for (Pair& one : made_) {
        if (one.scene > scene.last) one.scene = 0;
        if (one.file > file.last) one.file = 0;
    }
    std::erase_if(made_, [](const Pair& one) { return one.scene == 0 && one.file == 0; });
    made_.push_back(made);
}

StepOrder::Which StepOrder::ToUndo(const Steps& scene, const Steps& file) const {
    const auto last = std::ranges::find_if(made_.rbegin(), made_.rend(), [&](const Pair& one) { return Is(one.scene, scene.last) || Is(one.file, file.last); });
    if (last == made_.rend()) return {.scene = scene.last != 0};
    return {Is(last->scene, scene.last), Is(last->file, file.last)};
}

StepOrder::Which StepOrder::ToRedo(const Steps& scene, const Steps& file) const {
    const auto first = std::ranges::find_if(made_, [&](const Pair& one) { return Is(one.scene, scene.next) || Is(one.file, file.next); });
    if (first == made_.end()) return {};
    return {Is(first->scene, scene.next), Is(first->file, file.next)};
}

} // namespace editor::level::gui
