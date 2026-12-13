#pragma once

// The components of a player, in one place: every way a player is made (the entry, a local game, a test or a script
// that puts its players in itself) takes them from PlayerParts, whose types are PlayerBundle's, the entry's spawn's;
// a component a player needs is added here.

#include "object_fps_pvp/world/Components.hpp"
#include "object_fps_pvp/world/Search.hpp"

#include "engine/kernel/Kernel.hpp"

#include <cstdint>
#include <tuple>
#include <utility>

namespace object_fps_pvp::world {

// What a player starts from: where it stands, its life, whose it is and what it holds in hand. The rest starts empty.
struct PlayerStart final {
    PlayerBody body;
    PlayerCombat combat;
    std::uint64_t user = 0;
    ActiveItem active;
};

// A player's components. A player keeps its default weapon's timing (WeaponTiming) itself: the default weapon is no
// item. It carries its search's state (world/Search.hpp) from the start: no search, nothing revealed.
using PlayerBundle = K::Bundle<PlayerBody, PlayerCombat, ShotRecord, HitRecord, PickupRecord, Owner, PlayerInput, PlayerMotion,
                               ActiveItem, WeaponTiming, Searching, Revealed>;

namespace detail {
template <class Bundle>
struct PartsOf;
template <class... C>
struct PartsOf<K::Bundle<C...>> {
    using Type = std::tuple<C...>;
};
} // namespace detail

// A player's components with their first values, in PlayerBundle's order.
[[nodiscard]] inline detail::PartsOf<PlayerBundle>::Type PlayerParts(const PlayerStart& start) {
    return {start.body,    start.combat,   ShotRecord{}, HitRecord{},    PickupRecord{}, Owner{start.user},
            PlayerInput{}, PlayerMotion{}, start.active, WeaponTiming{}, Searching{},    Revealed{}};
}

// Puts a player's components on an id the caller chose: what the entry spawns, for a test or a script that puts its
// players in itself (its items: PutCarried, world/Carried.hpp).
inline void PutPlayer(K::World& world, const K::EntityId id, const PlayerStart& start) {
    std::apply([&](auto&&... parts) { (world.Insert(id, std::move(parts)), ...); }, PlayerParts(start));
}

} // namespace object_fps_pvp::world
