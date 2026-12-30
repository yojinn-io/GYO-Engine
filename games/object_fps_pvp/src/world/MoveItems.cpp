#include "world/MoveItems.hpp"

#include "object_fps_pvp/world/Bindings.hpp"
#include "object_fps_pvp/world/GroundItems.hpp"
#include "object_fps_pvp/world/ItemPlans.hpp"
#include "object_fps_pvp/world/ItemStep.hpp"
#include "object_fps_pvp/world/ItemTree.hpp"
#include "object_fps_pvp/world/FinalStats.hpp"
#include "object_fps_pvp/world/GameSystems.hpp"
#include "object_fps_pvp/world/Interaction.hpp"
#include "object_fps_pvp/world/ItemRequests.hpp"
#include "object_fps_pvp/world/PlayerActions.hpp"
#include "object_fps_pvp/world/Search.hpp"
#include "object_fps_pvp/world/Sight.hpp"
#include "object_fps_pvp/world/UseItems.hpp"
#include "world/DropPlace.hpp"
#include "world/GroundDerived.hpp"
#include "world/Wielding.hpp"

#include "engine/authority/Registrations.hpp"
#include "engine/base/Assert.hpp"
#include "engine/physics_3d/Collider.hpp"
#include "engine/rollback/Registrations.hpp"
#include "engine/world_time/TimeTypes.hpp"

#include <algorithm>
#include <limits>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

namespace object_fps_pvp::world {

namespace A = GYO::Engine::Authority;
namespace Base = GYO::Engine::Base;
namespace P = GYO::Engine::Physics3d;
namespace RB = GYO::Engine::Rollback;
namespace T = GYO::Engine::Transform;
namespace WT = GYO::Engine::WorldTime;

namespace {

// The players as the moves read and write them: whose each is (a request is its user's), where it stands (a drop),
// whether it lives, when it last picked something up; what it searches and what has been revealed to it
// (world/Search.hpp); what is on its body (a use). A change of the weapon in hand is SwitchWeapons' (declaration
// 4.3); a move only renames the slot in hand when the weapon there changes weapon slots (HandFollows).
using MovePlayers = K::Query<K::Read<Owner>, K::Read<CharacterKindId>, K::Read<PlayerBody>, K::Read<PlayerCombat>, K::Read<BodyEffects>, K::Write<PickupRecord>, K::Write<Searching>, K::Write<Revealed>>;
using MoveCommands = K::CommandsFor<K::Inserts<ItemIn, OnGround, Stack>,
                                    K::Removes<ItemIn, OnGround, T::Transform, P::Collider, Sensor, Interactable, InteractionReach>>;

// The states of an item brought in, but for its Stack: a count is Commit's to write.
using StateCommands = K::CommandsFor<K::Inserts<WeaponTiming, Magazine>, K::Removes<>>;
using MoveStacks = K::Query<K::Write<Stack>>;
// The items one step moves (world/ItemStep.hpp), read through the System's Queries.
using MoveItemStep = ItemStep<PickupHeldQuery, PickupInQuery, MoveStacks, K::Query<K::Read<Item>, K::Read<OnGround>>, StandingHolders>;

// What the step reads its items from: the ground and the standing holders, the players' trees, the counts (which only Commit
// writes) and the rounds (of an item that leaves the World).
struct ItemReads final {
    using ParamFields = K::TypeList<SearchHolders, PickupHeldQuery, PickupInQuery, MoveStacks, K::Query<K::Read<Magazine>>>;
    SearchHolders holders;
    PickupHeldQuery held;
    PickupInQuery items;
    MoveStacks stacks;
    K::Query<K::Read<Magazine>> magazines;
};
// What the step writes besides the counts. Only Commit writes where an item is, whether it is still there and what was
// taken off the ground (commit); a move writes the rest as it is carried out (effects): a new stack's entity, that of an
// item brought in and its states, a reload stopped, a weapon taken, a use begun.
struct ItemCommit final {
    using ParamFields = K::TypeList<MoveCommands, K::Despawn, K::MessageWriter<TakenOffGround>>;
    MoveCommands commands;
    K::Despawn despawn;
    K::MessageWriter<TakenOffGround> taken;
};
struct ItemEffects final {
    using ParamFields = K::TypeList<K::Spawn<K::Bundle<Item, ItemIn>>, StateCommands, K::Query<K::Write<WeaponTiming>>, K::Query<K::Write<ActiveItem>>, K::Query<K::Write<ItemUse>>,
                                     K::MessageWriter<WeaponTaken>>;
    K::Spawn<K::Bundle<Item, ItemIn>> spawn;
    StateCommands states;
    K::Query<K::Write<WeaponTiming>> timings;
    K::Query<K::Write<ActiveItem>> hands;
    K::Query<K::Write<ItemUse>> itemsInUse;
    K::MessageWriter<WeaponTaken> weapons;
};
struct ItemWrites final {
    using ParamFields = K::TypeList<ItemCommit, ItemEffects>;
    ItemCommit commit;
    ItemEffects effects;
};
// A request's life: the record of those carried out, the requests waiting, the results not yet sent, when the game has
// begun, and how long a step is (a use's end).
struct ItemRequestsAt final {
    using ParamFields = K::TypeList<K::ResMut<ItemRequestRecord>, K::ResMut<ItemInbox>, K::ResMut<ItemOutbox>, K::Res<MatchInfo>, K::Res<WT::Tick>, K::Res<WT::ActiveTime>>;
    K::ResMut<ItemRequestRecord> record;
    K::ResMut<ItemInbox> inbox;
    K::ResMut<ItemOutbox> outbox;
    K::Res<MatchInfo> info;
    K::Res<WT::Tick> tick;
    K::Res<WT::ActiveTime> time;
};

// What MoveItems works with for one step: the items, the players' state a move reads and writes, and what a move writes
// as it is carried out.
struct MoveStep final {
    const GameRules& rules;
    MoveItemStep& itemStep;
    MovePlayers& players;
    ItemEffects& effects;
    std::uint64_t now = 0;
    std::uint64_t nanos = 0;
    bool playing = false;
    // The weapons the actor whose moves are carried out took so far, in order (HandFollows tells of one).
    std::vector<K::EntityId> taken{};
};

// Whether an item is in one of the actor's own slots that wield what they hold.
bool InWeaponSlot(const GameRules& rules, const HeldEntry& entry, const K::EntityId actor) {
    return entry.in == actor && CanWield(rules, entry.slot) && BaseWeaponRules(rules, entry.item) != nullptr;
}

struct MoveOutcome final {
    std::optional<ItemRefusal> refused;
    std::uint32_t left = 0;
    std::vector<CarriedItem> back{};
};

// What only the World tells an effect: a new stack's entity; where a dropped item lands.
Base::Result<WorldSays, K::KernelError> SaysOf(MoveStep& step, const CharacterKindId kind, const PlayerBody& body, const Walls& walls, const MoveEffect& effect) {
    WorldSays says;
    if (const SplitNew* split = std::get_if<SplitNew>(&effect)) {
        auto spawned = step.effects.spawn.New(split->item, ItemIn{split->holder, split->slot});
        if (!spawned) return Base::Err(std::move(spawned).error());
        says.made = *spawned;
    }
    if (std::holds_alternative<DetachItem>(effect)) {
        auto place = DropPlace(walls, step.rules, body.feet, KindOf(step.rules, kind).bodySize.radius, body.yaw);
        if (!place) return Base::Err(K::KernelError(K::KernelErrorCode::SystemFailed, "object_fps_pvp: a drop's ray failed: " + place.error().message));
        says.landing = *place;
    }
    return says;
}

// One effect of an actor's request (from: the tree its item comes from), with what follows it: a reload stopped, a weapon
// taken, what the actor knows of the tree it searches (searched; nullptr: none).
void CarryOut(MoveStep& step, const ItemTree& own, const ItemTree* searched, const K::EntityId actor, const Reached from, const MoveEffect& effect, const WorldSays& says) {
    std::vector<K::EntityId> moved;
    if (const PlaceItem* place = std::get_if<PlaceItem>(&effect)) moved = {place->item};
    if (const SwapItems* swap = std::get_if<SwapItems>(&effect)) moved = {swap->item, swap->with};
    if (const DetachItem* detach = std::get_if<DetachItem>(&effect)) moved = {detach->item};
    const auto wieldable = [&](const K::EntityId id) {
        const HeldEntry* entry = own.Find(id);
        return entry != nullptr && InWeaponSlot(step.rules, *entry, actor);
    };
    std::set<K::EntityId> wielded;
    for (const K::EntityId id : moved) {
        if (wieldable(id)) wielded.insert(id);
    }
    const std::vector<K::EntityId> joined = step.itemStep.Apply(effect, says);
    for (const K::EntityId id : moved) {
        // From one of the actor's weapon slots to another: nothing of the weapon changes but its slot.
        if (wielded.contains(id) && wieldable(id)) continue;
        // An item moved or dropped stops its reload (a weapon that reloads is the one in hand; declaration 4.3). What the
        // hand does then is SwitchWeapons' (the slot in hand holds no weapon any more).
        StopReload(step.effects.timings, id);
        // A weapon put in one of the actor's weapon slots is taken as one picked up is (pvp-inventory-ui-layout declaration
        // 11.8): what the hand does is SwitchWeapons'.
        if (wieldable(id)) step.taken.push_back(id);
    }
    // What comes into the searched holder's tree from the actor's (or is made there) is revealed to it: it knows what it
    // put there (declaration 4.5).
    for (const K::EntityId id : joined) {
        if (searched != nullptr && searched->Find(id) != nullptr) step.players.GetMut<Revealed>(actor)->Add(searched->Root(), id);
    }
    // So it knows a container it carried and drops, with all in it (own-drop-known declaration 1): nothing to search for.
    // Not one dropped out of the holder it searches: what is inside that may not be revealed to it.
    if (const DetachItem* detach = std::get_if<DetachItem>(&effect); detach != nullptr && from == Reached::Own) {
        if (const ItemTree* inside = step.itemStep.SearchedTree(detach->item)) {
            auto revealed = step.players.GetMut<Revealed>(actor);
            for (const HeldEntry& entry : inside->Entries()) revealed->Add(detach->item, entry.id);
            revealed->AddDone(detach->item);
        }
    }
}

// One request on the actor's trees (declaration 4.3; inventory-i4-search declaration 4.5): PlanMove decides, then the
// step applies its effects. The actor reaches its own tree and the tree of the holder it searches.
Base::Result<MoveOutcome, K::KernelError> Carry(MoveStep& step, ItemTree& own, const K::EntityId actor, const CharacterKindId kind, const PlayerBody& body,
                                                const Walls& walls, const ItemOp& op) {
    ItemTree* searched = step.itemStep.SearchedTree(step.players.Get<Searching>(actor)->holder);
    std::optional<SearchedReach> reach;
    if (searched != nullptr) reach.emplace(*searched, *step.players.Get<Revealed>(actor));
    const MoveDecision decision = PlanMove(MoveReach{own, reach}, op);
    // In no tree reached: held by another, or on the ground: out of reach; never there or gone in this step: gone.
    if (std::holds_alternative<NotHeld>(decision)) return MoveOutcome{step.itemStep.Exists(op.item) ? ItemRefusal::OutOfReach : ItemRefusal::Gone, 0};
    if (const ItemRefusal* refused = std::get_if<ItemRefusal>(&decision)) return MoveOutcome{*refused, 0};
    const MovePlan& plan = std::get<MovePlan>(decision);
    for (const MoveEffect& effect : plan.effects) {
        auto says = SaysOf(step, kind, body, walls, effect);
        if (!says) return Base::Err(std::move(says).error());
        CarryOut(step, own, searched, actor, plan.from, effect, *says);
    }
    return MoveOutcome{std::nullopt, plan.left};
}

// An item of a tree as it is outside the World (CarriedOf's form). count: how many of a stack go (none: all).
CarriedItem AsCarried(const ItemReads& reads, const ItemTree& tree, const HeldEntry& entry, const std::optional<std::uint32_t> count = std::nullopt) {
    CarriedItem item{tree.DefinitionOf(entry.item)->id, tree.AllSlotsOf(entry.in)[entry.slot - 1].name, 0, count ? *count : entry.count.value_or(0), {}};
    if (const Magazine* magazine = reads.magazines.Get<Magazine>(entry.id)) item.rounds = magazine->rounds;
    for (std::uint32_t slot = 1; slot <= tree.AllSlotsOf(entry.id).size(); ++slot) {
        if (const HeldEntry* inside = tree.In(entry.id, slot)) item.contents.push_back(AsCarried(reads, tree, *inside));
    }
    return item;
}

// Why a PutAway is not carried out, of its first part that does not go (none: all of them go).
std::optional<ItemRefusal> JudgePutAway(const MoveStep& step, const ItemTree& own, const std::vector<ItemPart>& parts) {
    if (parts.empty()) return ItemRefusal::BadCount;
    for (auto part = parts.begin(); part != parts.end(); ++part) {
        const HeldEntry* entry = own.Find(part->item);
        if (entry == nullptr) return step.itemStep.Exists(part->item) ? ItemRefusal::OutOfReach : ItemRefusal::Gone;
        // Named before, by itself or in what holds it: it is gone by then.
        if (std::any_of(parts.begin(), part, [&](const ItemPart& before) { return before.item == part->item || own.Within(before.item, part->item) || own.Within(part->item, before.item); })) {
            return ItemRefusal::Gone;
        }
        if (part->count != 0 && (!entry->count || part->count > *entry->count)) return ItemRefusal::BadCount;
        if (!CanPutAway(step.rules, *own.DefinitionOf(entry->item), own.HeightOf(part->item) == 1)) return ItemRefusal::NotEmpty;
    }
    return std::nullopt;
}

// The parts of a PutAway leave the World, all or none. The hand follows as after a drop (HandFollows).
MoveOutcome PutAway(MoveStep& step, const ItemReads& reads, const ItemTree& own, const std::vector<ItemPart>& parts) {
    MoveOutcome outcome{JudgePutAway(step, own, parts)};
    if (outcome.refused) return outcome;
    for (const ItemPart& part : parts) {
        const HeldEntry& entry = *own.Find(part.item);
        const std::optional<std::uint32_t> some = part.count != 0 && part.count < *entry.count ? std::optional(part.count) : std::nullopt;
        outcome.back.push_back(AsCarried(reads, own, entry, some));
        step.itemStep.Remove(part.item, some);
    }
    return outcome;
}

// An item brought in, checked: what it makes, and how it is judged where it goes.
struct Brought final {
    CarriedPlan plan;
    Placing what;
    std::optional<std::uint32_t> count;
};
std::optional<Brought> CheckBrought(const GameRules& rules, const CarriedItem& item) {
    std::optional<CarriedPlan> plan = PlanBrought(rules, item);
    if (!plan) return std::nullopt;
    const PlannedItem& top = plan->items.front();
    const Placing what{top.item, std::nullopt, static_cast<std::uint32_t>(CarriedHeight(std::span(&item, 1)))};
    const std::optional<std::uint32_t> count = top.stack ? std::optional(top.stack->count) : std::nullopt;
    return Brought{std::move(*plan), what, count};
}

// The items of a plan as a tree has them, once each has its id (ids: in the plan's order).
std::vector<HeldEntry> EntriesOf(const CarriedPlan& plan, const std::span<const K::EntityId> ids, const K::EntityId holder) {
    std::vector<HeldEntry> entries;
    entries.reserve(plan.items.size());
    for (std::size_t i = 0; i < plan.items.size(); ++i) {
        const PlannedItem& item = plan.items[i];
        entries.push_back(HeldEntry{ids[i], item.slot, item.item, item.stack ? std::optional(item.stack->count) : std::nullopt, item.parent ? ids[*item.parent] : holder});
    }
    return entries;
}

// The plan with its first item where it goes, and of a stack what the stacks there did not take.
CarriedPlan Placed(CarriedPlan plan, const BringPlan& bring) {
    PlannedItem& top = plan.items.front();
    top.slot = bring.place->slot;
    for (const HolderTakes::Onto& onto : bring.onto) top.stack->count -= onto.count;
    return plan;
}

// A brought item goes where its plan says: onto the stacks there, and what is left as an entity of its own, made with
// all it has. A weapon is taken as one picked up is.
Base::Result<void, K::KernelError> BringIn(MoveStep& step, const Brought& brought, const BringPlan& bring) {
    for (const HolderTakes::Onto& onto : bring.onto) step.itemStep.BringOnto(onto.stack, onto.count);
    if (!bring.place) return {};
    const CarriedPlan plan = Placed(brought.plan, bring);
    std::vector<K::EntityId> ids;
    auto made = MakeCarried(
        plan, bring.place->holder,
        [&](const Item& item, const ItemIn& in) {
            auto id = step.effects.spawn.New(item, in);
            if (id) ids.push_back(*id);
            return id;
        },
        [&](const K::EntityId id, auto state) {
            if constexpr (!std::is_same_v<decltype(state), Stack>) step.effects.states.Insert(id, std::move(state));
        });
    if (!made) return Base::Err(std::move(made).error());
    step.itemStep.Bring(EntriesOf(plan, ids, bring.place->holder));
    if (plan.items.front().weapon) step.taken.push_back(ids.front());
    return {};
}

// A TakeOut: the one item it brings into the actor's own tree (PlanBring). Refused, it goes back as it came.
Base::Result<MoveOutcome, K::KernelError> TakeOut(MoveStep& step, const ItemReads& reads, const ItemTree& own, const ItemAsked& request) {
    const auto refuse = [&](const ItemRefusal why) { return MoveOutcome{why, 0, request.brought}; };
    const std::optional<Brought> brought = request.brought.size() == 1 ? CheckBrought(step.rules, request.brought.front()) : std::nullopt;
    if (!brought) return refuse(ItemRefusal::BadItem);
    const std::variant<ItemRefusal, BringPlan> decision = PlanBring(own, brought->what, brought->count, request.op);
    if (const ItemRefusal* refused = std::get_if<ItemRefusal>(&decision)) return refuse(*refused);
    const BringPlan& plan = std::get<BringPlan>(decision);
    MoveOutcome outcome{std::nullopt, plan.left};
    if (plan.out) {
        outcome.back.push_back(AsCarried(reads, own, *own.Find(*plan.out)));
        step.itemStep.Remove(*plan.out);
    }
    if (plan.left != 0) {
        outcome.back.push_back(request.brought.front());
        outcome.back.back().count = plan.left;
    }
    if (auto in = BringIn(step, *brought, plan); !in) return Base::Err(std::move(in).error());
    return outcome;
}

// A Give: each item where a pickup puts it, those before it there already; all of them whole, or none. Tried first on a
// copy of the tree, with ids no item has.
Base::Result<MoveOutcome, K::KernelError> Give(MoveStep& step, const ItemTree& own, const ItemAsked& request) {
    if (request.brought.empty()) return MoveOutcome{ItemRefusal::BadItem};
    std::vector<Brought> all;
    ItemTree trial = own;
    K::EntityId id = std::numeric_limits<K::EntityId>::max();
    for (const CarriedItem& item : request.brought) {
        std::optional<Brought> brought = CheckBrought(step.rules, item);
        if (!brought) return MoveOutcome{ItemRefusal::BadItem};
        const std::variant<ItemRefusal, BringPlan> decision = PlanBring(trial, brought->what, brought->count, {});
        const BringPlan* plan = std::get_if<BringPlan>(&decision);
        if (plan == nullptr) return MoveOutcome{std::get<ItemRefusal>(decision)};
        if (plan->left != 0) return MoveOutcome{ItemRefusal::SlotTaken};
        for (const HolderTakes::Onto& onto : plan->onto) trial.SetCount(onto.stack, *trial.Find(onto.stack)->count + onto.count);
        if (plan->place) {
            std::vector<K::EntityId> ids(brought->plan.items.size());
            for (K::EntityId& each : ids) each = id--;
            trial.Graft(EntriesOf(Placed(brought->plan, *plan), ids, plan->place->holder), plan->place->holder, plan->place->slot);
        }
        all.push_back(std::move(*brought));
    }
    for (const Brought& brought : all) {
        const auto decision = PlanBring(own, brought.what, brought.count, {});
        const BringPlan* plan = std::get_if<BringPlan>(&decision);
        GYO_ASSERT(plan != nullptr && plan->left == 0);  // as on the copy: where an item goes does not depend on ids
        if (auto in = BringIn(step, brought, *plan); !in) return Base::Err(std::move(in).error());
    }
    return MoveOutcome{};
}

// An item on the ground picked up (inventory-i2 declaration 4.5, this declaration 4.3.3): PlanPickup into the actor's tree, a
// container whole with what is inside it as the step has left it. Nothing at what does not lie there (any more).
void PickUp(MoveStep& step, ItemTree& tree, const K::EntityId actor, const K::EntityId target) {
    const LyingItem* lying = step.itemStep.OnGroundNow(target);
    if (lying == nullptr) return;
    const Item item = lying->item;
    const PickupPlan plan = PlanPickup(tree, target, item, lying->count, lying->inside.HeightOf(target));
    if (plan.refused) return;
    for (const MoveEffect& effect : plan.effects) step.itemStep.Apply(effect);
    if (!plan.effects.empty()) {
        if (auto record = step.players.GetMut<PickupRecord>(actor); record && record.Read().tick != step.now) record->tick = step.now;
    }
    if (!plan.effects.empty() && std::holds_alternative<PlaceItem>(plan.effects.back())) {
        // Whoever searched it knows nothing of it any more, the actor too: here and not at the step's end, which would
        // forget as well what the actor knows of it dropping it again in this step.
        for (const K::EntityId player : step.players.Entities()) Forget(step.players.GetMut<Revealed>(player).Get(), target);
        if (step.effects.timings.Get<WeaponTiming>(target) != nullptr) step.effects.timings.GetMut<WeaponTiming>(target).Get() = WeaponTiming{};
        // A weapon picked up: SwitchWeapons takes it out the next step if the actor is still empty-handed and it is
        // in one of the actor's own slots then (one put in a container is not in hand; declaration 4.3.3).
        if (BaseWeaponRules(step.rules, item) != nullptr) step.taken.push_back(target);
    }
}

// E at a holder: its search begins (another the actor was searching is interrupted: Interrupt; SearchItems times the first
// item), or goes on if it is the one it searches.
void Search(MoveStep& step, const Act& used) {
    if (auto searching = step.players.GetMut<Searching>(used.actor); searching && searching.Read().holder != used.target) {
        Interrupt(searching.Get(), step.players.GetMut<Revealed>(used.actor).Get());
        searching.Get() = Searching{used.target, 0};
    }
}

// The quick slot after its stack was used up: the next of the same the actor carries (PlanRefill), as if the actor had
// moved it there.
void Refill(MoveStep& step, const ItemTree& own, const K::EntityId actor, const StackUsedUp& was) {
    if (const auto place = PlanRefill(own, was.slot, was.definition)) CarryOut(step, own, nullptr, actor, Reached::Own, *place, {});
}

// The hand after the actor's moves of the step, in the step itself: a Client never sees the items moved and the hand not.
// Then the weapon SwitchWeapons takes out, at most one a player and step however many moves there were: the messages of a
// World are kept up to a number, and one player's moves must not push out another's.
void HandFollows(MoveStep& step, const ItemReads& reads, const ItemTree& tree, const K::EntityId actor) {
    auto cell = step.effects.hands.GetMut<ActiveItem>(actor);
    if (!cell) return;
    ActiveItem active = cell.Read();
    const K::EntityId inHand = active.slot != 0 ? ItemTree::InSlot(reads.held, reads.items, actor, active.slot) : 0;
    FollowWeapons(active, [&](const std::uint32_t slot) {
        const HeldEntry* now = slot != 0 ? tree.Find(ItemTree::InSlot(reads.held, reads.items, actor, slot)) : nullptr;
        return now != nullptr && InWeaponSlot(step.rules, *now, actor) ? now->slot : slot;
    });
    if (!(active == cell.Read())) cell.Get() = active;
    // Another weapon in the hand's slot, from another weapon slot too, or the same one put in anew: SwitchWeapons takes it out.
    const HeldEntry* there = active.slot != 0 ? tree.In(actor, active.slot) : nullptr;
    const bool anew = there != nullptr && std::find(step.taken.begin(), step.taken.end(), there->id) != step.taken.end();
    if (there != nullptr && (there->id != inHand || anew) && InWeaponSlot(step.rules, *there, actor)) {
        step.effects.weapons.Send(WeaponTaken{actor, there->id, step.now});
        return;
    }
    // Else the first weapon taken that is in a weapon slot still.
    const auto kept = std::find_if(step.taken.begin(), step.taken.end(), [&](const K::EntityId id) {
        const HeldEntry* entry = tree.Find(id);
        return entry != nullptr && InWeaponSlot(step.rules, *entry, actor);
    });
    if (kept != step.taken.end()) step.effects.weapons.Send(WeaponTaken{actor, *kept, step.now});
}

PlayerAction ActionOf(const ItemOpKind kind) {
    switch (kind) {
    case ItemOpKind::Move:
    case ItemOpKind::Split:
    case ItemOpKind::Stow:
    case ItemOpKind::Give: return PlayerAction::Move;
    case ItemOpKind::Drop: return PlayerAction::Drop;
    case ItemOpKind::Use: return PlayerAction::Use;
    case ItemOpKind::PutAway:
    case ItemOpKind::TakeOut: return PlayerAction::Stash;
    }
    GYO_ASSERT(false);
    return PlayerAction::Move;
}

// The item a request names, as the step has left it, in what the actor reaches and knows (nullptr: not there, or not revealed
// to it, which Carry refuses: no rule's reason tells what a hidden item is).
const Item* RequestedItem(MoveStep& step, const ItemTree& own, const K::EntityId actor, const K::EntityId item) {
    if (const HeldEntry* entry = own.Find(item)) return &entry->item;
    const ItemTree* searched = step.itemStep.SearchedTree(step.players.Get<Searching>(actor)->holder);
    if (searched == nullptr || !step.players.Get<Revealed>(actor)->Has(searched->Root(), item)) return nullptr;
    const HeldEntry* entry = searched->Find(item);
    return entry != nullptr ? &entry->item : nullptr;
}

// The actor begins to use an item of its own tree, as the step has left it (JudgeUse), or why not. The weapon that
// was in its hand when the step began stops its reload: one the step moved is SwitchWeapons' to follow, which ends
// the use then.
std::optional<ItemRefusal> Use(MoveStep& step, const ItemReads& reads, const ItemTree& own, const K::EntityId actor, const K::EntityId item) {
    const HeldEntry* entry = own.Find(item);
    auto use = step.effects.itemsInUse.GetMut<ItemUse>(actor);
    const std::uint32_t maximumHp = FinalCharacterStats(ViewOf(step.rules, reads.items), actor, *step.players.Get<CharacterKindId>(actor)).maximumHp;
    const auto refused = JudgeUse({.rules = step.rules,
                                   .playing = step.playing,
                                   .combat = *step.players.Get<PlayerCombat>(actor),
                                   .maximumHp = maximumHp,
                                   .effects = *step.players.Get<BodyEffects>(actor),
                                   .hand = *step.effects.hands.Get<ActiveItem>(actor),
                                   .use = use.Read(),
                                   .item = entry != nullptr ? &entry->item : nullptr,
                                   .count = entry != nullptr ? entry->count.value_or(1) : 0,
                                   .now = step.now});
    // In no tree of its own: held by another, or on the ground: out of reach; never there or gone in this step: gone.
    if (refused == ItemRefusal::OutOfReach && !step.itemStep.Exists(item)) return ItemRefusal::Gone;
    if (refused) return refused;
    const std::optional<Wielded> inHand = WieldedBy(step.rules, step.effects.hands, reads.held, reads.items, actor);
    const std::uint32_t definition = entry->item.definition;
    BeginUse(use.Get(), item, definition, TakeOf(step.rules, definition)->seconds, inHand ? inHand->state : 0, step.effects.timings, step.now, step.nanos);
    return std::nullopt;
}

// A request asked again: the result kept for it.
ItemRequestResult AnswerOf(const ItemAsked& request, const ItemRequestRecord::Kept& kept) {
    return ItemRequestResult{request.peer, request.request, kept.refused, kept.left, kept.back};
}

// A request not carried out: what a TakeOut brought goes back.
MoveOutcome NotDone(const ItemAsked& request, const ItemRefusal why) {
    return MoveOutcome{why, 0, request.op.kind == ItemOpKind::TakeOut ? request.brought : std::vector<CarriedItem>{}};
}

// The step's changes as commands, each item's once: where it is (ItemIn, or OnGround with what a ground item derives
// taken off when it leaves the ground) and its count (a new stack's Stack inserted; another's written); an item gone is
// despawned. Then what the step took off the ground, a TakenOffGround each: the step's start and end do not tell of one
// dropped again.
void Commit(const MoveItemStep& itemStep, ItemCommit& commit, MoveStacks& stacks) {
    for (const ItemChange& change : itemStep.Changes()) {
        if (!change.now) {
            commit.despawn.Entity(change.item);
            continue;
        }
        const ItemState& now = *change.now;
        if (now.at != change.was.at) {
            if (std::holds_alternative<OnGround>(change.was.at)) {
                commit.commands.Remove<OnGround>(change.item);
                TakeGroundDerived(commit.commands, change.item);
            } else if (std::holds_alternative<OnGround>(now.at)) {
                commit.commands.Remove<ItemIn>(change.item);
            }
            std::visit([&](const auto& at) { commit.commands.Insert(change.item, at); }, now.at);
        }
        if (change.made) {
            if (now.count) commit.commands.Insert(change.item, Stack{*now.count});
        } else if (now.count != change.was.count) {
            stacks.GetMut<Stack>(change.item)->count = *now.count;
        }
    }
    for (const K::EntityId item : itemStep.TakenOffGround()) commit.taken.Send(TakenOffGround{item});
}

// The authority, FixedUpdate/PostUpdate after RunBindings: every move of an item -- E at an item on the ground, or at what
// has a holder searched (Act), what is asked to be picked up (PickUpAsked) and the users' requests (the ItemInbox, all taken; each for the
// player its user owns) -- in one order: the actors by ascending id, each its E first, then what it picks up, then its
// requests in the order they were put, and last its quick slot, if the stack there was used up (StackUsedUp), is filled
// again. Each move reads where the
// step's earlier moves left the items (ItemStep); the step's changes are one batch of commands (an item is held or on
// the ground, never between), and what it took off the ground a TakenOffGround each (SearchItems). A request is carried
// out once: one the ItemRequestRecord kept is answered with its kept result; a user with no player is answered NoPlayer,
// and one of another leg is never carried out (OtherLeg). Each
// request is answered (its result goes into the ItemOutbox: SendItemResults sends it to its peer); E is not (the Client's
// prompt said whether it fits). Once one brought an item in, a player's next that crosses the World's edge waits for the
// next step, with those after it: an item has its states only then (the rounds that go back with it).
K::SystemResult MoveItems(K::MessageReader<Act> acts, K::MessageReader<PickUpAsked> pickUps, K::MessageReader<StackUsedUp> usedUp, MovePlayers players, Walls walls, K::Res<GameRules> rules, ItemReads reads,
                          ItemWrites writes, ItemRequestsAt requests) {
    struct Work final {
        std::vector<const Act*> uses;
        std::vector<const PickUpAsked*> pickUps;
        std::vector<ItemAsked> requests;
        const StackUsedUp* refill = nullptr;  // the quick slot's
    };
    std::map<K::EntityId, Work> work;
    // One that nobody asked (a switch's) is never the items': a search needs someone (scene-format 3.1).
    for (const Act* act : acts.Read()) {
        if (players.Contains(act->actor)) work[act->actor].uses.push_back(act);
    }
    for (const PickUpAsked* asked : pickUps.Read()) work[asked->actor].pickUps.push_back(asked);
    for (const StackUsedUp* stack : usedUp.Read()) {
        if (players.Contains(stack->holder) && stack->slot == QuickSlot(*rules)) work[stack->holder].refill = stack;
    }
    if (!requests.inbox.Read().Empty()) {
        std::map<std::uint64_t, K::EntityId> owned;
        for (const K::EntityId id : players.Entities()) owned.emplace(players.Get<Owner>(id)->userId, id);
        for (ItemAsked& request : requests.inbox->TakeAll()) {
            const auto found = owned.find(request.user);
            if (found != owned.end() && !request.otherLeg) {
                work[found->second].requests.push_back(std::move(request));
                continue;
            }
            // Of another leg, or of a user with no player: its kept result, else why not. Not kept (a number without a
            // player is carried out once it has one), but for one that crosses the World's edge: what it brought is on
            // its way back, and must not come in as well.
            const ItemRequestRecord::Kept* kept = requests.record.Read().Find(request.user, request.request);
            if (kept != nullptr) {
                requests.outbox->Put(AnswerOf(request, *kept));
                continue;
            }
            MoveOutcome undone = NotDone(request, request.otherLeg ? ItemRefusal::OtherLeg : ItemRefusal::NoPlayer);
            if (CrossesTheWorld(request.op.kind)) requests.record->Keep(request.user, ItemRequestRecord::Kept{request.request, undone.refused, 0, undone.back});
            requests.outbox->Put(ItemRequestResult{request.peer, request.request, undone.refused, 0, std::move(undone.back)});
        }
    }
    if (work.empty()) return {};
    MoveItemStep itemStep(*rules, reads.held, reads.items, reads.stacks, reads.holders.ground, reads.holders.standing);
    MoveStep step{*rules, itemStep, players, writes.effects, requests.tick->value, static_cast<std::uint64_t>(requests.time->delta),
                  IsPlaying(*requests.info, requests.tick->value)};
    for (const auto& [actor, todo] : work) {
        ItemTree& tree = itemStep.PlayerTree(actor);
        step.taken.clear();
        const bool alive = players.Get<PlayerCombat>(actor)->life == sim::LifeState::Alive;
        const auto refusal = [&](const PlayerAction action, const Item* item) {
            return JudgeAction({.action = action, .rules = *rules, .playing = step.playing, .alive = alive, .item = item});
        };
        const auto mayAt = [&](const PlayerAction action, const K::EntityId target) {
            const LyingItem* lying = itemStep.OnGroundNow(target);
            return !refusal(action, lying != nullptr ? &lying->item : nullptr);
        };
        for (const Act* used : todo.uses) {
            // A holder -- a container on the ground, a corpse, a loot chest -- is searched, another item on the ground picked
            // up; at anything else E is not the items'.
            const bool holder = itemStep.SearchedTree(used->target) != nullptr;
            if (!mayAt(holder ? PlayerAction::Search : PlayerAction::PickUp, used->target)) continue;
            if (holder) {
                Search(step, *used);
            } else {
                PickUp(step, tree, used->actor, used->target);
            }
        }
        // Only a container is held at: the gun behind a pack another took meanwhile is not picked up in its place.
        for (const PickUpAsked* asked : todo.pickUps) {
            if (itemStep.SearchedTree(asked->target) == nullptr) continue;
            if (mayAt(PlayerAction::PickUp, asked->target)) PickUp(step, tree, asked->actor, asked->target);
        }
        bool cameIn = false;
        for (auto next = todo.requests.begin(); next != todo.requests.end(); ++next) {
            const ItemAsked& request = *next;
            if (cameIn && CrossesTheWorld(request.op.kind)) {
                for (; next != todo.requests.end(); ++next) requests.inbox->Put(*next);
                break;
            }
            if (const ItemRequestRecord::Kept* kept = requests.record.Read().Find(request.user, request.request)) {
                requests.outbox->Put(AnswerOf(request, *kept));
                continue;
            }
            MoveOutcome outcome{refusal(ActionOf(request.op.kind), RequestedItem(step, tree, actor, request.op.item))};
            if (outcome.refused) {
                outcome = NotDone(request, *outcome.refused);
            } else if (request.op.kind == ItemOpKind::Use) {
                outcome.refused = Use(step, reads, tree, actor, request.op.item);
            } else if (request.op.kind == ItemOpKind::PutAway) {
                outcome = PutAway(step, reads, tree, request.parts);
            } else if (request.op.kind == ItemOpKind::TakeOut || request.op.kind == ItemOpKind::Give) {
                auto brought = request.op.kind == ItemOpKind::TakeOut ? TakeOut(step, reads, tree, request) : Give(step, tree, request);
                if (!brought) return Base::Err(std::move(brought).error());
                outcome = std::move(*brought);
                cameIn = !outcome.refused;
            } else {
                auto carried = Carry(step, tree, actor, *players.Get<CharacterKindId>(actor), *players.Get<PlayerBody>(actor), walls, request.op);
                if (!carried) return Base::Err(std::move(carried).error());
                outcome = *carried;
            }
            requests.record->Keep(request.user, ItemRequestRecord::Kept{request.request, outcome.refused, outcome.left, outcome.back});
            requests.outbox->Put(ItemRequestResult{request.peer, request.request, outcome.refused, outcome.left, std::move(outcome.back)});
        }
        if (todo.refill != nullptr) {
            // Not of one that died in this step: what it carried is its corpse's.
            const Item next{todo.refill->definition};
            if (!refusal(PlayerAction::Move, &next)) Refill(step, tree, actor, *todo.refill);
        }
        HandFollows(step, reads, tree, actor);
    }
    Commit(itemStep, writes.commit, reads.stacks);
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
    K::SystemOptions move = FixedSystem(std::string(MoveItemsSystem::kName), std::string(O::DefaultSchedules::postUpdate), {RunBindingsSystem{}}, Networked(setup));
    move.mounts.front().sets.push_back(ItemMoveSet{});
    RB::RollbackEntry(setup).SkipDuringResimulation(move);
    r.AddSystem<&MoveItems>(std::move(move));
}
} // namespace object_fps_pvp::world
