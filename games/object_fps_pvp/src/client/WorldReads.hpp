#pragma once

// What a World has, asked of one that may not register the type (a Solo World has no net; an arena without doors none).

#include "object_fps_pvp/world/Components.hpp"
#include "object_fps_pvp/world/PlayerActions.hpp"
#include "object_fps_pvp/world/PvpWorld.hpp"
#include "object_fps_pvp/world/Sight.hpp"

#include "engine/kernel/Kernel.hpp"
#include "engine/world_time/TimeTypes.hpp"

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

// Whether what the own player looks at may be acted on so now, by the rules the Match asks (world::JudgeAction). It lives:
// a dead one looks at nothing (InteractionFocus). item: the thing's, nullptr when it is none (a chest, a corpse); or the weapon in
// hand with its final rules.
[[nodiscard]] inline bool MayDo(const GYO::Kernel::World& world, const world::PlayerAction action, const world::Item* item,
                         const sim::WeaponRules* weapon = nullptr) {
    const auto* rules = FindResource<world::GameRules>(world);
    const auto* info = FindResource<world::MatchInfo>(world);
    const auto* tick = FindResource<GYO::Engine::WorldTime::Tick>(world);
    if (rules == nullptr || info == nullptr || tick == nullptr) return false;
    return !world::JudgeAction({.action = action, .rules = *rules, .playing = world::IsPlaying(*info, tick->value), .alive = true, .item = item, .weapon = weapon});
}

} // namespace object_fps_pvp::client
