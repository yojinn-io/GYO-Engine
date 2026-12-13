#pragma once

// The components of a player, in one place: every way a player is made (the entry, a local game, a test or a script
// that puts its players in itself) takes them from PlayerParts, and the entry's spawn takes their types from it
// (PlayerBundle), so a component a player needs is added here once.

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

// A player's components with their first values. A player keeps its default weapon's timing (WeaponTiming) itself:
// the default weapon is no item. It carries its search's state (world/Search.hpp) from the start: no search, nothing
// revealed.
[[nodiscard]] inline auto PlayerParts(const PlayerStart& start) {
    return std::tuple{start.body,     start.combat,   ShotRecord{},   HitRecord{},    PickupRecord{}, Owner{start.user},
                      PlayerInput{},  PlayerMotion{}, start.active,   WeaponTiming{}, Searching{},    Revealed{}};
}

namespace detail {
template <class Parts>
struct BundleOf;
template <class... C>
struct BundleOf<std::tuple<C...>> {
    using Type = K::Bundle<C...>;
};
} // namespace detail

// The types of PlayerParts, as the Kernel's Spawn names them.
using PlayerBundle = detail::BundleOf<decltype(PlayerParts(PlayerStart{}))>::Type;

// Puts a player's components on an id the caller chose: what the entry spawns, for a test or a script that puts its
// players in itself (its items: PutCarried, world/Carried.hpp).
inline void InsertPlayer(K::World& world, const K::EntityId id, const PlayerStart& start) {
    std::apply([&](auto&&... parts) { (world.Insert(id, std::move(parts)), ...); }, PlayerParts(start));
}

} // namespace object_fps_pvp::world
