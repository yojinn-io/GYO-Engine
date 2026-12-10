#include "object_fps_pvp/world/Search.hpp"

#include "object_fps_pvp/sim/CombatRules.hpp"
#include "object_fps_pvp/world/GameSystems.hpp"
#include "object_fps_pvp/world/Interaction.hpp"
#include "object_fps_pvp/world/Sight.hpp"

#include "engine/authority/Registrations.hpp"
#include "engine/net/NetModule.hpp"
#include "engine/net/Replication.hpp"
#include "engine/physics_3d/Collider.hpp"
#include "engine/physics_3d/Queries.hpp"
#include "engine/rollback/Registrations.hpp"
#include "engine/world_time/TimeTypes.hpp"

#include <algorithm>
#include <map>
#include <string>

namespace object_fps_pvp::world {

namespace A = GYO::Engine::Authority;
namespace Base = GYO::Engine::Base;
namespace N = GYO::Engine::Net;
namespace P = GYO::Engine::Physics3d;
namespace RB = GYO::Engine::Rollback;
namespace T = GYO::Engine::Transform;
namespace WT = GYO::Engine::WorldTime;

void HashValue(K::Hasher& h, const Searching& v) {
    HashValue(h, v.holder);
    HashValue(h, v.next);
}

void HashValue(K::Hasher& h, const Revealed& v) {
    HashValue(h, static_cast<std::uint64_t>(v.items.size()));
    for (const auto& [root, item] : v.items) {
        HashValue(h, root);
        HashValue(h, item);
    }
}

std::vector<K::EntityId> SearchOrderOf(const GameRules& rules, const std::span<const HeldEntry> held, const std::span<const sim::EquipmentSlot> own) {
    std::vector<K::EntityId> order;
    for (const HeldPlace& place : PlacesInOrder(rules, held, own)) {
        const auto found = std::find_if(held.begin(), held.end(), [&](const HeldEntry& entry) { return entry.in == place.in && entry.slot == place.slot; });
        if (found != held.end()) order.push_back(found->id);
    }
    return order;
}

N::Codec<Searching> SearchingCodec() {
    return {[](N::NetWriter& w, const Searching& v) {
                w.Value(v.holder);
                w.Value(v.next);
            },
            [](N::NetReader& r, Searching& v) { return r.Value(v.holder) && r.Value(v.next); }, 1};
}

N::Codec<Revealed> RevealedCodec() {
    return {[](N::NetWriter& w, const Revealed& v) {
                w.Value(static_cast<std::uint32_t>(v.items.size()));
                for (const auto& [root, item] : v.items) {
                    w.Value(root);
                    w.Value(item);
                }
            },
            [](N::NetReader& r, Revealed& v) {
                std::uint32_t count = 0;
                if (!r.Value(count) || r.Remaining() / (2 * sizeof(K::EntityId)) < count) return false;
                v.items.assign(count, {});
                for (auto& [root, item] : v.items) {
                    if (!r.Value(root) || !r.Value(item)) return false;
                }
                return std::is_sorted(v.items.begin(), v.items.end()) &&
                       std::adjacent_find(v.items.begin(), v.items.end()) == v.items.end();
            },
            1};
}

namespace {

using Searchers = K::Query<K::Read<PlayerBody>, K::Read<PlayerCombat>, K::Write<Searching>, K::Write<Revealed>>;
using HolderBoxes = K::Query<K::Read<P::Collider>, K::Read<T::Transform>>;

// The holder's items in the order the search reveals them (a container on the ground: its definition's slots).
std::vector<K::EntityId> OrderOf(const GameRules& rules, const SearchGroundQuery& ground, const PickupHeldQuery& held, const PickupInQuery& items,
                                 const K::Query<K::Read<Stack>>& stacks, const K::EntityId holder) {
    const std::vector<HeldEntry> entries = HeldEntries(held, items, stacks, holder);
    return SearchOrderOf(rules, entries, rules.items[ground.Get<Item>(holder)->definition].container);
}

// The first of the holder's items not revealed to the searcher yet (0: none).
K::EntityId NextUnrevealed(const std::vector<K::EntityId>& order, const Revealed& revealed, const K::EntityId holder) {
    const auto found = std::find_if(order.begin(), order.end(), [&](const K::EntityId item) { return !revealed.Has(holder, item); });
    return found == order.end() ? 0 : *found;
}

// Whether the searcher is within the holder's reach: from its eye (ViewRay's origin) to the holder's collider, no
// farther than the holder's reach (its InteractionReach, else the rules' interaction reach) -- the reach a search
// starts within (FindInteraction). Not the view's direction: a player looking at its inventory is not aiming.
Base::Result<bool, P::Physics3dError> WithinReach(const GameRules& rules, const PlayerBody& body, const HolderBoxes& boxes, const Reaches& reaches,
                                                  const K::EntityId holder) {
    const P::Collider* collider = boxes.Get<P::Collider>(holder);
    const T::Transform* pose = boxes.Get<T::Transform>(holder);
    if (collider == nullptr || pose == nullptr) return false;
    const InteractionReach* own = reaches.Get<InteractionReach>(holder);
    const float reach = own != nullptr ? own->metres : rules.tables.interaction.reach;
    auto contact = P::FindContact(P::Shape{P::Ball{reach}}, P::Pose{ViewRay(rules, body).origin, {}}, collider->shape,
                                  P::Pose{pose->translation, pose->rotation}, 0.0F);
    if (!contact) return Base::Err(std::move(contact).error());
    return contact->has_value();
}

// The authority, FixedUpdate/Last: after the sync point that ends PostUpdate, so the step's moves (MoveItems' commands)
// and pickups are applied when it reads where each item is (declaration 4.1-4.4). For each player, by ascending id:
//   - what is revealed to it is forgotten where the item's outermost holder is no longer the holder it was revealed
//     under, or that holder is no longer searched (picked up, taken away: dropped again, it is searched anew);
//   - E at a holder searched that it is not searching starts that search (another one it was searching stops): the
//     first item after the search rules' seconds (none waits when nothing is left to reveal);
//   - a search stops when the player is not alive, the holder is no longer searched or the player is out of its reach;
//     what is revealed stays;
//   - at its step, the next item not revealed (the search rules' order) is revealed; the next after it seconds later,
//     none when nothing is left. An item put into the holder later (by another player) waits seconds too.
// A step reveals at most one item to a player. Nothing about the items themselves changes.
K::SystemResult SearchItems(K::MessageReader<Interacted> interacted, Searchers searchers, SearchGroundQuery ground, PickupHeldQuery held,
                            PickupInQuery items, K::Query<K::Read<Stack>> stacks, HolderBoxes boxes, Reaches reaches, K::Res<GameRules> rules,
                            K::Res<WT::Tick> tick, K::Res<WT::ActiveTime> time) {
    const std::uint64_t now = tick->value;
    const std::uint64_t each = sim::TicksFor(rules->tables.search.seconds, static_cast<std::uint64_t>(time->delta));
    std::map<K::EntityId, K::EntityId> started;
    for (const Interacted* used : interacted.Read()) {
        if (Searched(*rules, ground, used->target)) started[used->actor] = used->target;
    }
    const auto rootOf = [&](K::EntityId id) {
        while (const ItemIn* up = items.Get<ItemIn>(id)) id = up->holder;
        return id;
    };
    for (const K::EntityId player : searchers.Entities()) {
        auto revealed = searchers.GetMut<Revealed>(player);
        if (std::any_of(revealed.Read().items.begin(), revealed.Read().items.end(), [&](const auto& entry) {
                return !Searched(*rules, ground, entry.first) || rootOf(entry.second) != entry.first;
            })) {
            std::erase_if(revealed->items, [&](const auto& entry) { return !Searched(*rules, ground, entry.first) || rootOf(entry.second) != entry.first; });
        }
        auto searching = searchers.GetMut<Searching>(player);
        if (const auto start = started.find(player); start != started.end() && start->second != searching.Read().holder) {
            const K::EntityId holder = start->second;
            const bool waits = NextUnrevealed(OrderOf(*rules, ground, held, items, stacks, holder), revealed.Read(), holder) != 0;
            searching.Get() = Searching{holder, waits ? now + each : 0};
            continue;
        }
        const K::EntityId holder = searching.Read().holder;
        if (holder == 0) continue;
        const PlayerBody& body = *searchers.Get<PlayerBody>(player);
        bool stays = searchers.Get<PlayerCombat>(player)->life == sim::LifeState::Alive && Searched(*rules, ground, holder);
        if (stays) {
            auto within = WithinReach(*rules, body, boxes, reaches, holder);
            if (!within) {
                return Base::Err(K::KernelError(K::KernelErrorCode::SystemFailed, "object_fps_pvp: a search's reach failed: " + within.error().message));
            }
            stays = *within;
        }
        if (!stays) {
            searching.Get() = Searching{};
            continue;
        }
        const std::vector<K::EntityId> order = OrderOf(*rules, ground, held, items, stacks, holder);
        const std::uint64_t next = searching.Read().next;
        if (next == 0) {
            // Something put in since the last was revealed waits its seconds too.
            if (NextUnrevealed(order, revealed.Read(), holder) != 0) searching->next = now + each;
            continue;
        }
        if (now < next) continue;
        if (const K::EntityId item = NextUnrevealed(order, revealed.Read(), holder); item != 0) revealed->Add(holder, item);
        searching->next = NextUnrevealed(order, revealed.Read(), holder) != 0 ? next + each : 0;
    }
    return {};
}

} // namespace

void RegisterSearch(O::WorldSetup& setup) {
    K::Registrar& r = setup.Registrar();
    // Decision data the authority alone writes (as ItemIn): never rolled back.
    A::AuthorityEntry authority(setup);
    authority.Component<Searching>("Searching", {.rollback = A::RollbackChoice::NoRollback});
    authority.Component<Revealed>("Revealed", {.rollback = A::RollbackChoice::NoRollback});
    const bool networked = Networked(setup);
    if (networked) {
        // Only the player's own connection is sent them (ShowPlayers): what a player has found is its own.
        N::NetEntry net(setup);
        net.Replicate<Searching>("Searching", SearchingCodec(), {.privateComponent = true});
        net.Replicate<Revealed>("Revealed", RevealedCodec(), {.privateComponent = true});
    }
    // As MoveItems: decision data that does not roll back, written by a System never resimulated (AU-E6). In the stage
    // after MoveItems' (whose commands the stage's end applies): what it put into a holder is in that holder's tree.
    K::SystemOptions search = FixedSystem(std::string(SearchItemsSystem::kName), std::string(O::DefaultSchedules::last), {}, networked);
    RB::RollbackEntry(setup).SkipDuringResimulation(search);
    r.AddSystem<&SearchItems>(std::move(search));
}

} // namespace object_fps_pvp::world
