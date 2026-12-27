#pragma once

// What a World has, asked of one that may not register the type (a Solo World has no net; an arena without doors none).

#include "engine/kernel/Kernel.hpp"

namespace object_fps_pvp::client {

// T's value in the World, or null (also when the World does not register T).
template <class T>
[[nodiscard]] const T* FindResource(const GYO::Kernel::World& world) {
    return world.Types().ResourceIdOf<T>() ? world.Resource<T>() : nullptr;
}
template <class T>
[[nodiscard]] const T* FindComponent(const GYO::Kernel::World& world, const GYO::Kernel::EntityId id) {
    return world.Types().ComponentIdOf<T>() ? world.Get<T>(id) : nullptr;
}

} // namespace object_fps_pvp::client
