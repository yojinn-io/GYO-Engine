#pragma once

// A dead or departing player's items left on a corpse (inventory-i4-death declaration 4.2 to 4.4; integration S13).
// The death rules say where the items go (sim::DeathRules: items.on_death, items.on_departure); a corpse is a new entity
// holding what the dead held itself, each item in the slot it had, what is inside a container staying in it. One with
// nothing of its own leaves no corpse.
//
//   FixedUpdate/PostUpdate LeaveCorpses  the authority (Match, Local), in ItemMoveSet (after JudgeShots), before
//                                        MoveItems: each player that died in this step, by ascending id, where the
//                                        rules say corpse
// A departure leaves its items at the Main/Update System that decides it (world/PvpWorld.cpp), by the same rule.

#include "object_fps_pvp/world/Components.hpp"
#include "object_fps_pvp/world/Sight.hpp"
#include "world/Wielding.hpp"

#include "engine/base/Result.hpp"
#include "engine/kernel/Kernel.hpp"
#include "engine/orchestration/Orchestration.hpp"

#include <cstdint>
#include <string>

namespace object_fps_pvp::world {

namespace O = GYO::Engine::Orchestration;

using CorpseSpawn = K::Spawn<K::Bundle<Corpse>>;

// The corpse a player at body leaves at tick: on the floor under its feet (GroundUnder), facing as it did; the players'
// character (0) and its user.
[[nodiscard]] GYO::Engine::Base::Result<Corpse, K::KernelError> CorpseAt(const Walls& walls, const GameRules& rules, const PlayerBody& body,
                                                                       std::uint64_t user, std::uint64_t tick);

// Leaves what dead holds itself on a new corpse (the value given): the corpse is spawned, then each such item's ItemIn
// names it with the item's own slot (commands: any that insert ItemIn), in one batch, so no step sees an item that is
// nowhere. What is inside a container is not touched: it goes with the container. dead holding nothing: nothing.
template <class Commands>
[[nodiscard]] GYO::Engine::Base::Result<void, K::KernelError> LeaveOnCorpse(const K::EntityId dead, const Corpse& corpse, const HeldQuery& held,
                                                                            const ItemQuery& items, CorpseSpawn& spawn, Commands& commands) {
    const HeldItems* list = held.Get<HeldItems>(dead);
    if (list == nullptr || list->empty()) return {};
    auto made = spawn.New(corpse);
    if (!made) return GYO::Engine::Base::Err(std::move(made).error());
    for (const K::EntityId item : *list) {
        const ItemIn* in = items.Get<ItemIn>(item);
        if (in == nullptr) continue;
        commands.Insert(item, ItemIn{*made, in->slot});
    }
    return {};
}

// Registers Corpse (decision data, never rolled back; replicated at a net's ends) and LeaveCorpses. After every
// registration of the core and the scene kinds: their authority numbers and wire ids stay.
void RegisterCorpses(O::WorldSetup& setup);

} // namespace object_fps_pvp::world
