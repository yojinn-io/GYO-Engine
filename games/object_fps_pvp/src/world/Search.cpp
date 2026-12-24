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
#include <set>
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
    HashValue(h, v.found);
    HashValue(h, v.left);
}

void HashValue(K::Hasher& h, const Revealed& v) {
    HashValue(h, static_cast<std::uint64_t>(v.items.size()));
    for (const RevealedItem& entry : v.items) {
        HashValue(h, entry.holder);
        HashValue(h, entry.item);
    }
    HashValue(h, static_cast<std::uint64_t>(v.done.size()));
    for (const K::EntityId holder : v.done) HashValue(h, holder);
}

std::vector<K::EntityId> SearchOrderOf(const GameRules& rules, const ItemTree& tree) {
    std::vector<K::EntityId> order;
    switch (rules.tables.search.order) {
    case sim::SearchOrder::Slots:
        for (const HeldEntry* entry : tree.InPlaceOrder()) order.push_back(entry->id);
        break;
    }
    return order;
}

N::Codec<Searching> SearchingCodec() {
    return {[](N::NetWriter& w, const Searching& v) {
                w.Value(v.holder);
                w.Value(v.next);
                w.Value(v.found);
                w.Value(v.left);
            },
            [](N::NetReader& r, Searching& v) { return r.Value(v.holder) && r.Value(v.next) && r.Value(v.found) && r.Value(v.left); },
            // 2: how far it has come.
            2};
}

namespace {

using Searchers = K::Query<K::Read<PlayerBody>, K::Read<PlayerCombat>, K::Read<CharacterKindId>, K::Write<Searching>, K::Write<Revealed>>;
using HolderBoxes = K::Query<K::Read<P::Collider>, K::Read<T::Transform>>;

// The holder's items in the order the search reveals them (its tree's places: a corpse's character's slots, a
// container on the ground's definition's).
std::vector<K::EntityId> OrderOf(const GameRules& rules, const SearchHolders& holders, const PickupHeldQuery& held, const PickupInQuery& items,
                                 const K::Query<K::Read<Stack>>& stacks, const K::EntityId holder) {
    // Read as MoveItems reads it.
    return SearchOrderOf(rules, SearchedTreeOf(rules, holders, held, items, stacks, holder));
}

// The first of the holder's items not revealed to the searcher yet (0: none), and how many are not.
struct Unrevealed final {
    K::EntityId first = 0;
    std::uint16_t count = 0;
};
Unrevealed UnrevealedOf(const std::vector<K::EntityId>& order, const Revealed& revealed, const K::EntityId holder) {
    Unrevealed left;
    for (const K::EntityId item : order) {
        if (revealed.Has(holder, item)) continue;
        if (left.first == 0) left.first = item;
        ++left.count;
    }
    return left;
}

// Whether the searcher is within the holder's reach: from its eye (ViewRay's origin) to the holder's collider, no
// farther than the holder's reach (its InteractionReach, else the rules' interaction reach) -- the reach a search
// starts within (FindInteraction). Not the view's direction: a player looking at its inventory is not aiming.
Base::Result<bool, P::Physics3dError> WithinReach(const GameRules& rules, const CharacterKindId kind, const PlayerBody& body, const HolderBoxes& boxes,
                                                  const Reaches& reaches, const K::EntityId holder) {
    const P::Collider* collider = boxes.Get<P::Collider>(holder);
    const T::Transform* pose = boxes.Get<T::Transform>(holder);
    if (collider == nullptr || pose == nullptr) return false;
    const InteractionReach* own = reaches.Get<InteractionReach>(holder);
    const float reach = own != nullptr ? own->metres : rules.tables.interaction.reach;
    auto contact = P::FindContact(P::Shape{P::Ball{reach}}, P::Pose{ViewRay(KindOf(rules, kind).bodySize, body).origin, {}}, collider->shape,
                                  P::Pose{pose->translation, pose->rotation}, 0.0F);
    if (!contact) return Base::Err(std::move(contact).error());
    return contact->has_value();
}

// A search not done ends, and what it had revealed is forgotten: the next one at the holder begins with its first item (the
// user's 2026-12-24). One done, once, stays: also while an item another put there since waits.
void Interrupt(Searching& searching, Revealed& revealed) {
    if (searching.next == 0 || revealed.Done(searching.holder)) return;
    std::erase_if(revealed.items, [&](const RevealedItem& entry) { return entry.holder == searching.holder; });
    searching = Searching{};
}

// The authority, FixedUpdate/PostUpdate before MoveItems: the players that asked for it (kPressStopSearch) have their own
// search interrupted. Before MoveItems: an E of the same step, pressed after the page closed, begins a search this must not end.
K::SystemResult StopSearches(K::Query<K::Read<PlayerInput>, K::Write<Searching>, K::Write<Revealed>> players) {
    for (const K::EntityId player : players.Entities()) {
        if (!players.Get<PlayerInput>(player)->Pressed(kPressStopSearch)) continue;
        Interrupt(players.GetMut<Searching>(player).Get(), players.GetMut<Revealed>(player).Get());
    }
    return {};
}

// The authority, FixedUpdate/Last: after the sync point that ends PostUpdate, so the step's moves (MoveItems' commands)
// and pickups are applied when it reads where each item is (declaration 4.1-4.4). What MoveItems took off the ground
// this step (TakenOffGround) is read as it happened: one dropped again in the same step lies on the ground, its own
// outermost holder and searchable, as if nobody had taken it. For each player, by ascending id:
//   - what is revealed to it is forgotten where the holder it was revealed under was taken off the ground this step, or
//     the item's outermost holder is no longer that holder;
//   - a search MoveItems began this step (E at a holder searchable: Searching{holder, 0}) waits the search rules' seconds
//     for its first item (none waits when nothing is left to reveal);
//   - a search stops when the player is not alive, the holder was taken off the ground this step or is no longer
//     searchable, or the player is out of its reach; what is revealed stays (on the step it begins too), but not when the
//     player died with the search not done (Interrupt);
//   - at its step, the next item not revealed (the search rules' order) is revealed; the next after it seconds later,
//     none when nothing is left. An item put into the holder later (by another player) waits seconds too;
//   - how far it has come (found, left) is counted anew when its first item starts to wait, and at each revealed.
// A step reveals at most one item to a player. Nothing about the items themselves changes.
K::SystemResult SearchItems(Searchers searchers, SearchHolders holders, PickupHeldQuery held,
                            PickupInQuery items, K::Query<K::Read<Stack>> stacks, HolderBoxes boxes, Reaches reaches, K::Res<GameRules> rules,
                            K::Res<WT::Tick> tick, K::Res<WT::ActiveTime> time, K::MessageReader<TakenOffGround> taken) {
    const std::uint64_t now = tick->value;
    const std::uint64_t each = sim::TicksFor(rules->tables.search.seconds, static_cast<std::uint64_t>(time->delta));
    std::set<K::EntityId> takenOff;
    for (const TakenOffGround* message : taken.Read()) takenOff.insert(message->item);
    const auto stale = [&](const RevealedItem& entry) {
        return takenOff.contains(entry.holder) || ItemTree::RootOf(items, entry.item) != entry.holder;
    };
    const auto anew = [&](const K::EntityId holder) { return takenOff.contains(holder) || !Searchable(*rules, holders, holder); };
    for (const K::EntityId player : searchers.Entities()) {
        auto revealed = searchers.GetMut<Revealed>(player);
        if (std::any_of(revealed.Read().items.begin(), revealed.Read().items.end(), stale)) std::erase_if(revealed->items, stale);
        if (std::any_of(revealed.Read().done.begin(), revealed.Read().done.end(), anew)) std::erase_if(revealed->done, anew);
        auto searching = searchers.GetMut<Searching>(player);
        const K::EntityId holder = searching.Read().holder;
        if (holder == 0) continue;
        const PlayerBody& body = *searchers.Get<PlayerBody>(player);
        bool stays = searchers.Get<PlayerCombat>(player)->life == sim::LifeState::Alive && !takenOff.contains(holder) &&
                     Searchable(*rules, holders, holder);
        if (stays) {
            auto within = WithinReach(*rules, *searchers.Get<CharacterKindId>(player), body, boxes, reaches, holder);
            if (!within) {
                return Base::Err(K::KernelError(K::KernelErrorCode::SystemFailed, "object_fps_pvp: a search's reach failed: " + within.error().message));
            }
            stays = *within;
        }
        if (!stays) {
            if (searchers.Get<PlayerCombat>(player)->life != sim::LifeState::Alive) Interrupt(searching.Get(), revealed.Get());
            searching.Get() = Searching{};
            continue;
        }
        const std::uint64_t next = searching.Read().next;
        if (next != 0 && now < next) continue;
        const std::vector<K::EntityId> order = OrderOf(*rules, holders, held, items, stacks, holder);
        if (next == 0) {
            // A search begun this step (MoveItems), or something put in since the last was revealed: its seconds.
            if (const Unrevealed left = UnrevealedOf(order, revealed.Read(), holder); left.first != 0) {
                searching.Get() = Searching{holder, now + each, static_cast<std::uint16_t>(order.size() - left.count), left.count};
            } else if (!revealed.Read().Done(holder)) {
                revealed->done.push_back(holder);
            }
            continue;
        }
        std::uint16_t found = searching.Read().found;
        auto [item, left] = UnrevealedOf(order, revealed.Read(), holder);
        if (item != 0) {
            revealed->Add(holder, item);
            ++found;
            --left;
        }
        searching.Get() = Searching{holder, left != 0 ? next + each : 0, found, left};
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
        // Only the player's own connection is sent the search (ShowPlayers): what a player has found is its own. What
        // was revealed is sent as the items (ShowPlayers shows them to that connection), not as a list.
        N::NetEntry net(setup);
        net.Replicate<Searching>("Searching", SearchingCodec(), {.privateComponent = true});
    }
    // As MoveItems: decision data that does not roll back, written by a System never resimulated (AU-E6). In the stage
    // after MoveItems' (whose commands the stage's end applies): what it put into a holder is in that holder's tree.
    K::SystemOptions search = FixedSystem(std::string(SearchItemsSystem::kName), std::string(O::DefaultSchedules::last), {}, networked);
    RB::RollbackEntry(setup).SkipDuringResimulation(search);
    r.AddSystem<&SearchItems>(std::move(search));
    K::SystemOptions stop = FixedSystem("StopSearches", std::string(O::DefaultSchedules::postUpdate), {}, networked);
    stop.mounts.front().before = {MoveItemsSystem{}};
    RB::RollbackEntry(setup).SkipDuringResimulation(stop);
    r.AddSystem<&StopSearches>(std::move(stop));
}

} // namespace object_fps_pvp::world
