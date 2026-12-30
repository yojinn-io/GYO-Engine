#pragma once

// The one way the items a holder holds are removed with it (a player that departs, a corpse whose time is over).

#include "object_fps_pvp/world/Components.hpp"
#include "world/Wielding.hpp"

#include "engine/kernel/Kernel.hpp"

namespace object_fps_pvp::world {

// Removes the items holder holds, each container's own first (deepest first): no item is left without an ItemIn while
// it is not on the ground (inventory-i4-data declaration 4.8). The holder itself is the caller's.
inline void DespawnHeld(const K::EntityId holder, const HeldQuery& held, K::Despawn& despawn) {
    if (const HeldItems* list = held.Get<HeldItems>(holder)) {
        for (const K::EntityId item : *list) {
            DespawnHeld(item, held, despawn);
            despawn.Entity(item);
        }
    }
}

} // namespace object_fps_pvp::world
