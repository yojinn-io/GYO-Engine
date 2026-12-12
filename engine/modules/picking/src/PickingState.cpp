#include "engine/picking/PickingState.hpp"

#include <algorithm>
#include <utility>

namespace GYO::Engine::Picking {

namespace {

bool HoversEntity(const std::vector<Hover>& hovered, Kernel::EntityId e) {
    return std::ranges::any_of(hovered, [e](const Hover& h) { return h.entity == e; });
}

template <class Pointers>
auto* FindIn(Pointers& pointers, PointerId pointer) {
    const auto it = std::ranges::lower_bound(pointers, pointer, {}, &detail::PointerState::id);
    return it != pointers.end() && it->id == pointer ? &*it : nullptr;
}

} // namespace

const detail::PointerState* PickingState::Find(PointerId pointer) const { return FindIn(pointers_, pointer); }

detail::PointerState& PickingState::Get(PointerId pointer) {
    if (detail::PointerState* known = FindIn(pointers_, pointer)) {
        return *known;
    }
    const auto it = std::ranges::lower_bound(pointers_, pointer, {}, &detail::PointerState::id);
    detail::PointerState added;
    added.id = pointer;
    return *pointers_.insert(it, std::move(added));
}

std::span<const Hover> PickingState::Hovered(PointerId pointer) const {
    const detail::PointerState* state = Find(pointer);
    return state != nullptr ? std::span<const Hover>(state->hovered) : std::span<const Hover>();
}

bool PickingState::IsDirectlyHovered(Kernel::EntityId e) const {
    return std::ranges::any_of(pointers_, [e](const detail::PointerState& p) { return HoversEntity(p.hovered, e); });
}

bool PickingState::IsHovered(Kernel::EntityId e) const {
    return std::ranges::any_of(pointers_, [e](const detail::PointerState& p) {
        return std::ranges::find(p.hoverTree, e) != p.hoverTree.end();
    });
}

bool PickingState::IsPressed(Kernel::EntityId e) const {
    return std::ranges::any_of(pointers_, [e](const detail::PointerState& p) {
        return std::ranges::any_of(p.buttons, [e](const detail::ButtonState& b) {
            return std::ranges::any_of(b.pressing, [e](const detail::Press& press) { return press.entity == e; });
        });
    });
}

std::vector<std::pair<PointerId, PointerLocation>> PickingState::Pointers() const {
    std::vector<std::pair<PointerId, PointerLocation>> located;
    for (const detail::PointerState& p : pointers_) {
        if (p.location.has_value()) located.emplace_back(p.id, *p.location);
    }
    return located;
}

void PickingState::Capture(PointerId pointer, Kernel::EntityId e, const HitData& hit) {
    Get(pointer).captured = Hover{.entity = e, .hit = hit};
}

std::optional<Hover> PickingState::ReleaseCapture(PointerId pointer) {
    detail::PointerState* state = FindIn(pointers_, pointer);
    if (state == nullptr) {
        return std::nullopt;
    }
    return std::exchange(state->captured, std::nullopt);
}

} // namespace GYO::Engine::Picking
