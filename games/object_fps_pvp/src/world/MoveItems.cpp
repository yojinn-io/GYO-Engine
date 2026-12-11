#include "world/MoveItems.hpp"

#include "object_fps_pvp/world/GroundItems.hpp"
#include "object_fps_pvp/world/ItemPlans.hpp"
#include "object_fps_pvp/world/ItemTree.hpp"
#include "object_fps_pvp/world/FinalStats.hpp"
#include "object_fps_pvp/world/GameSystems.hpp"
#include "object_fps_pvp/world/Interaction.hpp"
#include "object_fps_pvp/world/ItemRequests.hpp"
#include "object_fps_pvp/world/Search.hpp"
#include "object_fps_pvp/world/Sight.hpp"
#include "world/GroundDerived.hpp"
#include "world/Wielding.hpp"

#include "engine/authority/Registrations.hpp"
#include "engine/base/Assert.hpp"
#include "engine/math/linear/Quaternion.hpp"
#include "engine/physics_3d/Collider.hpp"
#include "engine/physics_3d/SpatialQuery.hpp"
#include "engine/rollback/Registrations.hpp"
#include "engine/world_time/TimeTypes.hpp"

#include <algorithm>
#include <limits>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <variant>

namespace object_fps_pvp::world {

namespace A = GYO::Engine::Authority;
namespace Base = GYO::Engine::Base;
namespace P = GYO::Engine::Physics3d;
namespace RB = GYO::Engine::Rollback;
namespace T = GYO::Engine::Transform;
namespace WT = GYO::Engine::WorldTime;

namespace {

// Where an item a player drops lands (declaration 4.3.4): drop_distance before its feet along its facing, facing as it
// does; a wall between (the walls a shot meets, from the feet raised by the body's radius) or the arena's bounds past
// there: at its feet. Either way its height is the first face below (a wall's top or the floor plane), looked for from
// that raised height down to the kill height; none: its feet's. (A player in the air drops onto what is below it.)
Base::Result<OnGround, P::Physics3dError> DropPlace(const Walls& walls, const GameRules& rules, const PlayerBody& body) {
    const float distance = rules.tables.groundItems.dropDistance;
    const Math::Vec3 ahead = sim::ViewDirection(body.yaw, 0.0F);
    const Math::Vec3 raised = body.feet + Math::Vec3{0.0F, rules.body.radius, 0.0F};
    Math::Vec3 at = body.feet + ahead * distance;
    bool blocked = at.x < 0.0F || at.x > rules.arena.width || at.z < 0.0F || at.z > rules.arena.depth;
    if (!blocked) {
        auto wall = P::CastRay(walls, Math::Ray{raised, ahead}, distance);
        if (!wall) return Base::Err(std::move(wall).error());
        blocked = wall->has_value();
    }
    if (blocked) at = body.feet;
    auto floor = GroundUnder(walls, rules, Math::Vec3{at.x, body.feet.y, at.z}, rules.body.radius);
    if (!floor) return Base::Err(std::move(floor).error());
    return OnGround{*floor, body.yaw};
}

// The players as the moves read and write them: where each stands (a drop), whether it lives, what it holds in hand
// and when it last picked something up; what it searches and what has been revealed to it (world/Search.hpp).
using MovePlayers =
    K::Query<K::Read<PlayerBody>, K::Read<PlayerCombat>, K::Write<ActiveItem>, K::Write<PickupRecord>, K::Write<Searching>, K::Write<Revealed>>;
using MoveCommands = K::CommandsFor<K::Inserts<ItemIn, OnGround, Stack>,
                                    K::Removes<ItemIn, OnGround, T::Transform, P::Collider, Sensor, Interactable, InteractionReach>>;

// What the step has changed so far, as MoveItems writes it at the end: the items taken off the ground (an item taken whole
// is not there for a later actor), removed, and made (their Stack is inserted at the end), and the counts changed.
struct StepChanges final {
    std::set<K::EntityId> taken;
    std::set<K::EntityId> removed;
    std::set<K::EntityId> made;
    std::map<K::EntityId, std::uint32_t> counts;

    void Count(const K::EntityId id, const std::uint32_t count) { counts[id] = count; }
    void Remove(const K::EntityId id) {
        removed.insert(id);
        counts.erase(id);
    }
};

// What MoveItems works with for one step.
struct MoveStep final {
    const GameRules& rules;
    std::uint64_t now = 0;
    PickupHeldQuery& held;
    PickupInQuery& items;
    K::Query<K::Write<Stack>>& stacks;
    K::Query<K::Write<WeaponTiming>>& timings;
    K::Query<K::Read<Item>, K::Read<OnGround>>& ground;
    MovePlayers& players;
    K::Spawn<K::Bundle<Item, ItemIn>>& spawn;
    K::Despawn& despawn;
    MoveCommands& commands;
    StepChanges changes;
    // The trees of the holders searched, as the step has changed them (made when a searcher first reaches one): every
    // searcher of a holder sees the moves before its own (inventory-i4-search declaration 4.5).
    std::map<K::EntityId, ItemTree> searched;
};

// The tree of the holder the actor searches, as the step has changed it; none: it searches nothing, or the holder is
// no longer searched (picked up, in this step too).
ItemTree* SearchedTree(MoveStep& step, const K::EntityId actor) {
    const K::EntityId holder = step.players.Get<Searching>(actor)->holder;
    if (holder == 0 || step.changes.taken.contains(holder) || !Searchable(step.rules, step.ground, holder)) return nullptr;
    auto found = step.searched.find(holder);
    if (found == step.searched.end()) {
        const std::vector<sim::EquipmentSlot>& own = step.rules.items[step.ground.Get<Item>(holder)->definition].container;
        found = step.searched.emplace(holder, ItemTree::Of(step.rules, step.held, step.items, step.stacks, holder, own, 1)).first;
    }
    return &found->second;
}

struct MoveOutcome final {
    std::optional<ItemRefusal> refused;
    std::uint32_t left = 0;
};

// An item leaves its place in the actor's tree (the tree already without it there): if the actor holds it in hand (its
// ActiveItem's slot, no change under way), a change to the default weapon begins (#384's BeginChange: the reload stops;
// SwitchWeapons finds no weapon to put away and takes the default weapon out at once over its draw). Declaration 4.5.
// Under a change, it was one end of it and the other end is empty too: the change would end on the empty slot it began
// at (SwitchWeapons), so it goes to the default weapon instead.
void LeaveHand(MoveStep& step, ItemTree& tree, const K::EntityId actor, const HeldEntry& from) {
    if (from.in != actor) return;
    auto holding = step.players.GetMut<ActiveItem>(actor);
    if (!holding || holding.Read().slot == 0) return;
    const ActiveItem& was = holding.Read();
    if (!was.Changing()) {
        if (was.slot != from.slot) return;
    } else if (was.target == 0 || (from.slot != was.slot && from.slot != was.target) || tree.In(actor, was.slot) != nullptr ||
               tree.In(actor, was.target) != nullptr) {
        return;
    }
    ActiveItem begun = was;
    BeginChange(begun, 0, step.now, from.id, step.timings);
    holding.Get() = begun;
}

// One request on the actor's trees (declaration 4.3; inventory-i4-search declaration 4.5): PlanMove decides, then its
// effect is written as commands and applied to the step's trees. The actor reaches its own tree and the tree of the
// holder it searches.
Base::Result<MoveOutcome, K::KernelError> Carry(MoveStep& step, ItemTree& own, const K::EntityId actor, const PlayerBody& body,
                                                const Walls& walls, const ItemOp& op) {
    ItemTree* searched = SearchedTree(step, actor);
    std::optional<SearchedReach> reach;
    if (searched != nullptr) reach.emplace(*searched, *step.players.Get<Revealed>(actor));
    const MoveDecision decision = PlanMove(step.rules, MoveReach{own, reach}, op);
    if (std::holds_alternative<NotHeld>(decision)) {
        // Held by another, on the ground or made in this step by another: out of reach; removed or never there: gone.
        const bool there = (step.items.Contains(op.item) || step.ground.Contains(op.item) || step.changes.made.contains(op.item)) &&
                           !step.changes.removed.contains(op.item);
        return MoveOutcome{there ? ItemRefusal::OutOfReach : ItemRefusal::Gone, 0};
    }
    if (const ItemRefusal* refused = std::get_if<ItemRefusal>(&decision)) return MoveOutcome{*refused, 0};
    const MovePlan& plan = std::get<MovePlan>(decision);
    ItemTree& from = plan.from == Reached::Own ? own : *searched;
    ItemTree& into = plan.into == Reached::Own ? own : *searched;
    const HeldEntry was = *from.Find(op.item);
    // The commands (and what only the World tells) first; then the trees; then the counts as the trees have them.
    K::EntityId made = 0;
    if (const PlaceItem* place = std::get_if<PlaceItem>(&plan.effect)) {
        step.commands.Insert(place->item, ItemIn{place->holder, place->slot});
    } else if (const SplitNew* split = std::get_if<SplitNew>(&plan.effect)) {
        auto spawned = step.spawn.New(split->item, ItemIn{split->holder, split->slot});
        if (!spawned) return Base::Err(std::move(spawned).error());
        made = *spawned;
        step.changes.made.insert(made);
    } else if (const DetachItem* detach = std::get_if<DetachItem>(&plan.effect)) {
        // Taken off the ground in this step: the sync point applies every remove before every insert, so taking it off
        // and putting it back in one step would leave it both held and on the ground. Not in the actor's hands until then.
        if (step.changes.taken.contains(detach->item)) return MoveOutcome{ItemRefusal::OutOfReach, 0};
        auto place = DropPlace(walls, step.rules, body);
        if (!place) return Base::Err(K::KernelError(K::KernelErrorCode::SystemFailed, "object_fps_pvp: a drop's ray failed: " + place.error().message));
        step.commands.Remove<ItemIn>(detach->item);
        step.commands.Insert(detach->item, *place);
    }
    const std::vector<K::EntityId> joined = ApplyToTree(plan, from, into, made);
    if (const MoveCount* count = std::get_if<MoveCount>(&plan.effect)) {
        step.changes.Count(count->onto, *into.Find(count->onto)->count);
        if (const HeldEntry* left = from.Find(count->from)) {
            step.changes.Count(count->from, *left->count);
        } else {
            step.despawn.Entity(count->from);
            step.changes.Remove(count->from);
        }
    } else if (const SplitNew* split = std::get_if<SplitNew>(&plan.effect)) {
        step.changes.Count(made, *into.Find(made)->count);
        step.changes.Count(split->from, *from.Find(split->from)->count);
    }
    // What goes into the searched holder's tree from the actor's (or is made there) is revealed to it: it knows what it
    // put there (declaration 4.5).
    for (const K::EntityId id : joined) {
        if (plan.into == Reached::Searched) step.players.GetMut<Revealed>(actor)->Add(into.Root(), id);
    }
    if (plan.from == Reached::Own && (std::holds_alternative<PlaceItem>(plan.effect) || std::holds_alternative<DetachItem>(plan.effect))) {
        LeaveHand(step, own, actor, was);
    }
    return MoveOutcome{std::nullopt, plan.left};
}

// E at an item on the ground (inventory-i2 declaration 4.5, this declaration 4.3.3): PlanPickup into the actor's tree.
// E at a container on the ground the actor is not searching begins its search (EStartsSearch; SearchItems goes on with
// it); the container it searches is picked up whole with what is inside it as the step has left it
// (inventory-i4-search declaration 4.1, 4.5, the user's Q1 C).
void PickUp(MoveStep& step, ItemTree& tree, const Interacted& used) {
    K::Query<K::Read<Item>, K::Read<OnGround>>& ground = step.ground;
    const K::EntityId target = used.target;
    if (!ground.Contains(target) || step.changes.taken.contains(target)) return;
    const Item item = *ground.Get<Item>(target);
    if (EStartsSearch(step.rules.items[item.definition], step.players.Get<Searching>(used.actor), target)) {
        // Its search begins (another it was searching stops); SearchItems times the first item.
        if (auto searching = step.players.GetMut<Searching>(used.actor)) searching.Get() = Searching{target, 0};
        return;
    }
    const auto searchedTree = step.searched.find(target);
    std::optional<std::uint32_t> count;
    if (const auto found = step.changes.counts.find(target); found != step.changes.counts.end()) {
        count = found->second;
    } else if (const Stack* stack = step.stacks.Get<Stack>(target)) {
        count = stack->count;
    }
    // The item's own tree: the one the step keeps while it is searched, else as it is.
    const ItemTree inside = searchedTree != step.searched.end()
                                ? searchedTree->second
                                : ItemTree::Of(step.rules, step.held, step.items, step.stacks, target, step.rules.items[item.definition].container, 1);
    const PickupPlan plan = PlanPickup(step.rules, tree, item, count, inside.HeightOf(target));
    if (plan.refused) return;
    std::uint32_t merged = 0;
    for (const auto& [into, added] : plan.merges) {
        HeldEntry& onto = *tree.Find(into);
        *onto.count += added;
        step.changes.Count(into, *onto.count);
        merged += added;
    }
    if (merged != 0) step.changes.Count(target, *count - merged);
    if (merged != 0 || plan.slot != 0) {
        if (auto record = step.players.GetMut<PickupRecord>(used.actor); record && record.Read().tick != used.tick) record->tick = used.tick;
    }
    if (plan.slot != 0) {
        step.commands.Remove<OnGround>(target);
        TakeGroundDerived(step.commands, target);
        step.commands.Insert(target, ItemIn{plan.into, plan.slot});
        if (step.timings.Get<WeaponTiming>(target) != nullptr) step.timings.GetMut<WeaponTiming>(target).Get() = WeaponTiming{};
        // The item and what is inside it join the tree.
        std::vector<HeldEntry> subtree{HeldEntry{target, plan.slot, item, merged != 0 ? std::optional{*count - merged} : count, plan.into}};
        subtree.insert(subtree.end(), inside.Entries().begin(), inside.Entries().end());
        tree.Graft(std::move(subtree), plan.into, plan.slot);
        // Only into the actor's own slot: ActiveItem names the character's slots (a weapon put in a container is not
        // in hand; declaration 4.3.3).
        if (plan.into == used.actor && BaseWeaponRules(step.rules, item) != nullptr) {
            // Empty-handed (the default weapon in hand, no change under way): a change to the weapon picked up
            // begins as a select begins one (BeginChange) -- the default weapon is put away, then the new one taken out.
            if (auto holding = step.players.GetMut<ActiveItem>(used.actor); holding && holding.Read().slot == 0 && !holding.Read().Changing()) {
                ActiveItem begun = holding.Read();
                // The default weapon in hand keeps its state on the player.
                BeginChange(begun, plan.slot, used.tick, used.actor, step.timings);
                holding.Get() = begun;
            }
        }
        step.changes.taken.insert(target);
    } else if (plan.left == 0) {
        step.despawn.Entity(target);
        step.changes.Remove(target);
        step.changes.taken.insert(target);
    }
}

// The authority, FixedUpdate/PostUpdate after JudgeInteractions: every move of an item -- E at an item on the ground
// (Interacted) and the players' requests (the ledger's inbox, all taken) -- in one order: the actors by ascending id, each
// its E first, then its requests in the order they were put. Each move reads where the step's earlier moves left the items (ItemTree,
// the step's counts), and is one batch of commands (an item is held or on the ground, never between). A request is
// carried out once: one the ledger kept is answered with its kept result. Each request is answered (its result goes
// into the ledger's outbox: SendItemResults sends it to its peer); E is not (the Client's prompt said whether it fits).
K::SystemResult MoveItems(K::MessageReader<Interacted> interacted, K::Query<K::Read<Item>, K::Read<OnGround>> ground,
                          PickupHeldQuery held, PickupInQuery items, K::Query<K::Write<Stack>> stacks, K::Query<K::Write<WeaponTiming>> timings,
                          MovePlayers players, Walls walls, K::Res<GameRules> rules, K::Res<MatchInfo> info, K::Res<WT::Tick> tick,
                          K::ResMut<ItemRequestLedger> ledger, K::Spawn<K::Bundle<Item, ItemIn>> spawn, K::Despawn despawn, MoveCommands commands) {
    struct Work final {
        std::vector<const Interacted*> uses;
        std::vector<ItemAsked> requests;
    };
    std::map<K::EntityId, Work> work;
    for (const Interacted* used : interacted.Read()) work[used->actor].uses.push_back(used);
    if (!ledger.Read().inbox.empty()) {
        for (ItemAsked& request : std::exchange(ledger->inbox, {})) work[request.actor].requests.push_back(std::move(request));
    }
    if (work.empty()) return {};
    MoveStep step{*rules, tick->value, held, items, stacks, timings, ground, players, spawn, despawn, commands, {}, {}};
    const bool playing = info->phase == MatchPhase::Playing && tick->value >= info->startTick;
    for (const auto& [actor, todo] : work) {
        ItemTree tree = ItemTree::Of(*rules, held, items, stacks, actor, rules->slots, 0);
        for (const Interacted* used : todo.uses) PickUp(step, tree, *used);
        for (const ItemAsked& request : todo.requests) {
            if (const ItemRequestLedger::Kept* kept = ledger.Read().Find(request.user, request.request)) {
                ledger->outbox.push_back(ItemRequestResult{request.peer, request.request, kept->refused, kept->left});
                continue;
            }
            MoveOutcome outcome;
            if (!players.Contains(actor)) {
                outcome.refused = ItemRefusal::NoPlayer;
            } else if (!playing) {
                outcome.refused = ItemRefusal::NotPlaying;
            } else if (players.Get<PlayerCombat>(actor)->life != sim::LifeState::Alive) {
                outcome.refused = ItemRefusal::NotAlive;
            } else {
                auto carried = Carry(step, tree, actor, *players.Get<PlayerBody>(actor), walls, request.op);
                if (!carried) return Base::Err(std::move(carried).error());
                outcome = *carried;
            }
            // No player is not a request carried out (AskItemRequests does not keep it either): the same number is carried
            // out once the user has a player.
            if (outcome.refused != ItemRefusal::NoPlayer) ledger->Keep(request.user, ItemRequestLedger::Kept{request.request, outcome.refused, outcome.left});
            ledger->outbox.push_back(ItemRequestResult{request.peer, request.request, outcome.refused, outcome.left});
        }
    }
    // The counts the step changed: an item it made gets its Stack, the others' are written.
    for (const auto& [id, count] : step.changes.counts) {
        if (step.changes.made.contains(id)) {
            commands.Insert(id, Stack{count});
        } else if (auto stack = stacks.GetMut<Stack>(id); stack && stack.Read().count != count) {
            stack->count = count;
        }
    }
    return {};
}
} // namespace

void RegisterMoveItems(O::WorldSetup& setup) {
    K::Registrar& r = setup.Registrar();
    // The authority's moves write decision data that does not roll back (Item, OnGround, ItemIn: only the authority
    // says where an item is). The authority's start check AU-E6 refuses such a writer in a resimulated schedule unless
    // it is skipped while resimulating; it is truly never resimulated (the Match does not roll back, a Client does not
    // run it), so it says so.
    r.Set({.name = std::string(ItemMoveSet::kName), .schedule = std::string(O::DefaultSchedules::fixed), .after = {JudgeShotsSystem{}}});
    K::SystemOptions move = FixedSystem(std::string(MoveItemsSystem::kName), std::string(O::DefaultSchedules::postUpdate), {JudgeInteractionsSystem{}}, Networked(setup));
    move.mounts.front().sets.push_back(ItemMoveSet{});
    RB::RollbackEntry(setup).SkipDuringResimulation(move);
    r.AddSystem<&MoveItems>(std::move(move));
}
} // namespace object_fps_pvp::world
