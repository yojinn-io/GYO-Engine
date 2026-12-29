#pragma once

// An item's state for CarriedOf in a System, each kind through its own Query (a Query of both matches only items with
// both).

#include "object_fps_pvp/world/Components.hpp"

#include "engine/kernel/Kernel.hpp"

#include <type_traits>

namespace object_fps_pvp::world {

struct ItemStates final {
    const K::Query<K::Read<Magazine>>& magazines;
    const K::Query<K::Read<Stack>>& stacks;
    template <class T>
    [[nodiscard]] const T* Get(const K::EntityId id) const {
        static_assert(std::is_same_v<T, Magazine> || std::is_same_v<T, Stack>, "an item's state is its Magazine or its Stack");
        if constexpr (std::is_same_v<T, Magazine>) {
            return magazines.Get<Magazine>(id);
        } else {
            return stacks.Get<Stack>(id);
        }
    }
};

} // namespace object_fps_pvp::world
