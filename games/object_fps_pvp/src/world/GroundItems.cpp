#include "object_fps_pvp/world/GroundItems.hpp"

#include "object_fps_pvp/world/FinalStats.hpp"
#include "object_fps_pvp/world/GameSystems.hpp"
#include "object_fps_pvp/world/Interaction.hpp"
#include "object_fps_pvp/world/ItemRequests.hpp"
#include "object_fps_pvp/world/Search.hpp"
#include "object_fps_pvp/world/Sight.hpp"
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
#include <utility>
#include <set>
#include <string>

namespace object_fps_pvp::world {

namespace A = GYO::Engine::Authority;
namespace Base = GYO::Engine::Base;
namespace P = GYO::Engine::Physics3d;
namespace RB = GYO::Engine::Rollback;
namespace T = GYO::Engine::Transform;
namespace WT = GYO::Engine::WorldTime;

P::Cuboid GroundBox(const GameRules& rules, const Item& item) { return P::Cuboid{rules.items[item.definition].ground.size * 0.5F}; }

T::Transform GroundPose(const GameRules& rules, const Item& item, const OnGround& lying) {
    T::Transform pose;
    pose.translation = lying.position + Math::Vec3{0.0F, 0.5F * rules.items[item.definition].ground.size.y, 0.0F};
    // A turn about +Y by the yaw takes +Z to the facing (sim::ViewDirection), as a target's.
    pose.rotation = Math::MakeQuaternionFromAxisAngle(Math::Vec3{0.0F, 1.0F, 0.0F}, lying.yaw);
    return pose;
}

std::vector<HeldPlace> PlacesInOrder(const GameRules& rules, const std::span<const HeldEntry> held) {
    return PlacesInOrder(rules, held, rules.slots);
}

std::vector<HeldPlace> PlacesInOrder(const GameRules& rules, const std::span<const HeldEntry> held, const std::span<const sim::EquipmentSlot> own) {
    std::vector<HeldPlace> places;
    for (std::size_t i = 0; i < own.size(); ++i) places.push_back(HeldPlace{0, static_cast<std::uint32_t>(i + 1), own[i].kind, 1});
    // The containers directly in one holder (0: the holder itself), by slot.
    const auto containersIn = [&](const K::EntityId in) {
        std::vector<const HeldEntry*> found;
        for (const HeldEntry& entry : held) {
            if (entry.in != in || entry.item.definition >= rules.items.size()) continue;
            if (!rules.items[entry.item.definition].container.empty()) found.push_back(&entry);
        }
        std::sort(found.begin(), found.end(), [](const HeldEntry* a, const HeldEntry* b) { return a->slot < b->slot; });
        return found;
    };
    // A container's own slots, then the containers inside it; depth: how deep an item put in its slots is.
    const auto visit = [&](const auto& self, const HeldEntry& container, const std::uint32_t depth) -> void {
        if (depth > kMaxCarriedDepth) return;
        const std::vector<sim::EquipmentSlot>& slots = rules.items[container.item.definition].container;
        for (std::size_t i = 0; i < slots.size(); ++i) places.push_back(HeldPlace{container.id, static_cast<std::uint32_t>(i + 1), slots[i].kind, depth});
        for (const HeldEntry* inner : containersIn(container.id)) self(self, *inner, depth + 1);
    };
    for (const HeldEntry* container : containersIn(0)) visit(visit, *container, 2);
    return places;
}

PickupPlan PlanPickup(const GameRules& rules, const std::span<const HeldEntry> held, const Item& item, const std::optional<std::uint32_t> count,
                      const std::uint32_t height) {
    PickupPlan plan;
    const sim::ItemDefinition& definition = rules.items[item.definition];
    const std::vector<HeldPlace> places = PlacesInOrder(rules, held);
    // Whether a place is free for the item: of a kind it goes in, nothing in it, and its tree no deeper than
    // kMaxCarriedDepth from there.
    const auto free = [&](const HeldPlace& place) {
        if (place.depth + height - 1 > kMaxCarriedDepth) return false;
        if (std::find(definition.slots.begin(), definition.slots.end(), place.kind) == definition.slots.end()) return false;
        return std::none_of(held.begin(), held.end(), [&](const HeldEntry& entry) { return entry.in == place.in && entry.slot == place.slot; });
    };
    const auto putInto = [&](const HeldPlace& place) {
        plan.into = place.in;
        plan.slot = place.slot;
    };
    // An item that stacks has its count (every stackable item is made with a Stack): a caller without one is wrong.
    GYO_ASSERT(!definition.stack || count.has_value());
    if (!definition.stack) {
        const auto found = std::find_if(places.begin(), places.end(), free);
        if (found == places.end()) {
            plan.refused = PickupRefusal::NoSlot;
        } else {
            putInto(*found);
        }
        return plan;
    }
    // A stack, holder by holder in the places' order (the character's slots, then each container's): first into that
    // holder's stacks of the same item by slot, each up to the item's stack, then what is left whole into its first free
    // slot; only what does not fit there goes on to the next holder (the pockets full, into the pack).
    std::uint32_t rest = count.value_or(0);
    for (auto group = places.begin(); group != places.end() && rest != 0;) {
        const K::EntityId in = group->in;
        const auto end = std::find_if(group, places.end(), [&](const HeldPlace& place) { return place.in != in; });
        for (auto place = group; place != end && rest != 0; ++place) {
            for (const HeldEntry& entry : held) {
                if (entry.in != in || entry.slot != place->slot || entry.item.definition != item.definition || !entry.count) continue;
                if (*entry.count >= *definition.stack) continue;
                const std::uint32_t added = std::min(rest, *definition.stack - *entry.count);
                plan.merges.emplace_back(entry.id, added);
                rest -= added;
            }
        }
        if (rest != 0) {
            if (const auto found = std::find_if(group, end, free); found != end) {
                putInto(*found);
                return plan;
            }
        }
        group = end;
    }
    if (rest == 0) return plan;
    if (plan.merges.empty()) {
        plan.refused = PickupRefusal::NoRoom;
        return plan;
    }
    plan.left = rest;
    return plan;
}
namespace {

// What an item on the ground carries besides OnGround, derived from it at both ends: its pose, its box as a Sensor
// collider, Interactable and the rules' ground item reach.
using GroundDerived = K::CommandsFor<K::Inserts<T::Transform, P::Collider, Sensor, Interactable, InteractionReach>,
                                     K::Removes<T::Transform, P::Collider, Sensor, Interactable, InteractionReach>>;

template <class Commands>
void TakeGroundDerived(Commands& commands, const K::EntityId id) {
    commands.template Remove<T::Transform>(id);
    commands.template Remove<P::Collider>(id);
    commands.template Remove<Sensor>(id);
    commands.template Remove<Interactable>(id);
    commands.template Remove<InteractionReach>(id);
}

// Both ends, FixedUpdate/First: each item on the ground stands where its OnGround says (its pose made again when it
// differs), and the first time it is a reachable Sensor box (collider, Sensor, Interactable, the ground item reach); an item
// that carries them and is no longer on the ground (a Client told of a pickup) loses them. (The authority takes them
// off in the pickup's own batch: MoveItems.)
K::SystemResult PoseGroundItems(K::Query<K::Read<Item>, K::Read<OnGround>> lying, K::Query<K::Read<T::Transform>> poses,
                                K::Query<K::Read<Sensor>> sensors, K::Query<K::Read<Item>, K::Read<Sensor>, K::Without<OnGround>> lifted,
                                K::Res<GameRules> rules, GroundDerived commands) {
    lying.ForEach([&](const K::EntityId id, const Item& item, const OnGround& ground) {
        const T::Transform pose = GroundPose(*rules, item, ground);
        if (const T::Transform* now = poses.Get<T::Transform>(id); now == nullptr || !(*now == pose)) commands.Insert(id, pose);
        if (sensors.Contains(id)) return;
        commands.Insert(id, P::Collider{P::Shape{GroundBox(*rules, item)}});
        commands.Insert(id, Sensor{});
        commands.Insert(id, Interactable{});
        commands.Insert(id, InteractionReach{rules->tables.groundItems.reach});
    });
    lifted.ForEach([&](const K::EntityId id, const Item&, const Sensor&) { TakeGroundDerived(commands, id); });
    return {};
}
// ---- MoveItems: the one System that moves items (inventory-i4-move declaration 4.1)

// A holder's tree as the step has changed it so far: its items, each with the container it is in (0: the holder
// itself). Every move of the step reads and writes the trees it touches (the commands apply after the System): an
// actor's own tree (no other actor reaches it) and the tree of a holder searched (kept for the step: every searcher of
// that holder sees the moves before its own; inventory-i4-search declaration 4.5).
class HeldTree final {
public:
    // own: the holder's own slots (a player's: the character's; a container on the ground: its definition's); depth:
    // how deep the holder is (a player 0; a container on the ground 1, where it goes when it is picked up).
    HeldTree(const GameRules& rules, const K::EntityId holder, const std::span<const sim::EquipmentSlot> own, const std::uint32_t depth,
             std::vector<HeldEntry> entries)
        : rules_(rules), holder_(holder), own_(own), depth_(depth), entries_(std::move(entries)) {}

    [[nodiscard]] K::EntityId Holder() const noexcept { return holder_; }
    [[nodiscard]] const std::vector<HeldEntry>& Entries() const noexcept { return entries_; }
    [[nodiscard]] HeldEntry* Find(const K::EntityId id) {
        const auto found = std::find_if(entries_.begin(), entries_.end(), [id](const HeldEntry& entry) { return entry.id == id; });
        return found == entries_.end() ? nullptr : &*found;
    }
    // A holder's id as the entries' in says it (0: the tree's holder).
    [[nodiscard]] K::EntityId InOf(const K::EntityId holder) const noexcept { return holder == holder_ ? 0 : holder; }
    [[nodiscard]] K::EntityId HolderOf(const K::EntityId in) const noexcept { return in == 0 ? holder_ : in; }
    // Whether the holder is the tree's holder or a container in it, and its slot list (empty: an item that is no
    // container).
    [[nodiscard]] bool Holds(const K::EntityId holder) { return holder == holder_ || Find(holder) != nullptr; }
    [[nodiscard]] std::span<const sim::EquipmentSlot> SlotsOf(const K::EntityId holder) {
        if (holder == holder_) return own_;
        return rules_.items[Find(holder)->item.definition].container;
    }
    // How deep a holder is.
    [[nodiscard]] std::uint32_t DepthOf(const K::EntityId holder) {
        std::uint32_t depth = depth_;
        for (K::EntityId at = InOf(holder); at != 0; at = Find(at)->in) ++depth;
        return depth;
    }
    // How deep an item's own tree goes (1: it holds nothing); the tree's holder: its whole tree.
    [[nodiscard]] std::uint32_t HeightOf(const K::EntityId item) const {
        const K::EntityId in = InOf(item);
        std::uint32_t height = 1;
        for (const HeldEntry& entry : entries_) {
            if (entry.in == in) height = std::max(height, 1 + HeightOf(entry.id));
        }
        return height;
    }
    // Whether the holder is the item or inside it.
    [[nodiscard]] bool Within(const K::EntityId holder, const K::EntityId item) {
        for (K::EntityId at = InOf(holder); at != 0; at = Find(at)->in) {
            if (at == item) return true;
        }
        return false;
    }
    [[nodiscard]] HeldEntry* In(const K::EntityId holder, const std::uint32_t slot) {
        const K::EntityId in = InOf(holder);
        const auto found = std::find_if(entries_.begin(), entries_.end(), [&](const HeldEntry& entry) { return entry.in == in && entry.slot == slot; });
        return found == entries_.end() ? nullptr : &*found;
    }
    void Add(const HeldEntry& entry) { entries_.push_back(entry); }
    // The item and what is inside it leave the tree: they are returned, the item first.
    std::vector<HeldEntry> Take(const K::EntityId item) {
        std::vector<K::EntityId> gone{item};
        for (std::size_t i = 0; i < gone.size(); ++i) {
            for (const HeldEntry& entry : entries_) {
                if (entry.in == gone[i]) gone.push_back(entry.id);
            }
        }
        std::vector<HeldEntry> taken;
        for (const K::EntityId id : gone) taken.push_back(*Find(id));
        std::erase_if(entries_, [&](const HeldEntry& entry) { return std::find(gone.begin(), gone.end(), entry.id) != gone.end(); });
        return taken;
    }

private:
    const GameRules& rules_;
    K::EntityId holder_;
    std::span<const sim::EquipmentSlot> own_;
    std::uint32_t depth_;
    std::vector<HeldEntry> entries_;
};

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
    const Math::Ray down{Math::Vec3{at.x, raised.y, at.z}, Math::Vec3{0.0F, -1.0F, 0.0F}};
    std::optional<float> below = FloorAlong(rules, down);
    if (const float range = raised.y - rules.arena.killHeight; range > 0.0F) {
        auto face = P::CastRay(walls, down, range);
        if (!face) return Base::Err(std::move(face).error());
        if (*face && (!below || (*face)->hit.t < *below)) below = (*face)->hit.t;
    }
    return OnGround{Math::Vec3{at.x, below ? raised.y - *below : body.feet.y, at.z}, body.yaw};
}

// The players as the moves read and write them: where each stands (a drop), whether it lives, what it holds in hand
// and when it last picked something up; what it searches and what has been revealed to it (world/Search.hpp).
using MovePlayers =
    K::Query<K::Read<PlayerBody>, K::Read<PlayerCombat>, K::Write<ActiveItem>, K::Write<PickupRecord>, K::Write<Searching>, K::Write<Revealed>>;
using MoveCommands = K::CommandsFor<K::Inserts<ItemIn, OnGround, Stack>,
                                    K::Removes<ItemIn, OnGround, T::Transform, P::Collider, Sensor, Interactable, InteractionReach>>;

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
    // Items the step took off the ground or removed (an item taken whole is not there for a later actor), the items it
    // made (their Stack is inserted at the end), and the counts it changed.
    std::set<K::EntityId> taken;
    std::set<K::EntityId> removed;
    std::set<K::EntityId> made;
    std::map<K::EntityId, std::uint32_t> counts;
    // The trees of the holders searched, as the step has changed them (made when a searcher first reaches one).
    std::map<K::EntityId, HeldTree> searched;
};

// The tree of the holder the actor searches, as the step has changed it; none: it searches nothing, or the holder is
// no longer searched (picked up, in this step too).
HeldTree* SearchedTree(MoveStep& step, const K::EntityId actor) {
    const K::EntityId holder = step.players.Get<Searching>(actor)->holder;
    if (holder == 0 || step.taken.contains(holder) || !Searchable(step.rules, step.ground, holder)) return nullptr;
    auto found = step.searched.find(holder);
    if (found == step.searched.end()) {
        const std::vector<sim::EquipmentSlot>& own = step.rules.items[step.ground.Get<Item>(holder)->definition].container;
        found = step.searched.emplace(holder, HeldTree(step.rules, holder, own, 1, HeldEntries(step.held, step.items, step.stacks, holder))).first;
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
void LeaveHand(MoveStep& step, HeldTree& tree, const K::EntityId actor, const HeldEntry& from) {
    if (from.in != 0) return;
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

void SetCount(MoveStep& step, HeldTree& tree, const K::EntityId id, const std::uint32_t count) {
    tree.Find(id)->count = count;
    step.counts[id] = count;
}

// Count of a stack onto another of the same item, up to the item's stack: how many went (0: none fits).
std::uint32_t Merge(MoveStep& step, HeldTree& fromTree, HeldEntry& from, HeldTree& ontoTree, HeldEntry& onto, const std::uint32_t count) {
    const std::uint32_t most = *step.rules.items[onto.item.definition].stack;
    const std::uint32_t added = std::min(count, most - std::min(most, *onto.count));
    if (added == 0) return 0;
    SetCount(step, ontoTree, onto.id, *onto.count + added);
    SetCount(step, fromTree, from.id, *from.count - added);
    return added;
}

// What the actor may do with an id: it is in its own tree, in the searched holder's tree (revealed to it or not), or
// in neither.
enum class ItemAccess : std::uint8_t { Own, Revealed, Unrevealed, None };

// The item and what is inside it go to a slot of a holder in another tree (or the same); what goes into the searched
// holder's tree from the actor's is revealed to it (it knows what it put there; declaration 4.5).
void Place(MoveStep& step, HeldTree& from, HeldTree& into, const K::EntityId actor, const K::EntityId item, const K::EntityId holder,
           const std::uint32_t slot) {
    if (&from == &into) {
        HeldEntry* moved = into.Find(item);
        moved->in = into.InOf(holder);
        moved->slot = slot;
        return;
    }
    std::vector<HeldEntry> moved = from.Take(item);
    moved.front().in = into.InOf(holder);
    moved.front().slot = slot;
    const bool searched = into.Holder() != actor;
    for (const HeldEntry& entry : moved) {
        into.Add(entry);
        if (searched) step.players.GetMut<Revealed>(actor)->Add(into.Holder(), entry.id);
    }
}

// One request on the actor's trees (declaration 4.3; inventory-i4-search declaration 4.5): the checks in their order,
// then the operation. The actor reaches its own tree and, in the tree of the holder it searches, what has been revealed
// to it (and that holder itself, to put into).
Base::Result<MoveOutcome, K::KernelError> Carry(MoveStep& step, HeldTree& own, const K::EntityId actor, const PlayerBody& body,
                                                const Walls& walls, const ItemOp& op) {
    HeldTree* searched = SearchedTree(step, actor);
    const Revealed& revealed = *step.players.Get<Revealed>(actor);
    const auto revealedOr = [&](const K::EntityId id) {
        return id == searched->Holder() || revealed.Has(searched->Holder(), id) ? ItemAccess::Revealed : ItemAccess::Unrevealed;
    };
    const auto accessToItem = [&](const K::EntityId id) {
        if (own.Find(id) != nullptr) return ItemAccess::Own;
        return searched != nullptr && searched->Find(id) != nullptr ? revealedOr(id) : ItemAccess::None;
    };
    const auto accessToHolder = [&](const K::EntityId id) {
        if (own.Holds(id)) return ItemAccess::Own;
        return searched != nullptr && searched->Holds(id) ? revealedOr(id) : ItemAccess::None;
    };
    const ItemAccess item = accessToItem(op.item);
    if (item == ItemAccess::None) {
        // Held by another, on the ground or made in this step by another: out of reach; removed or never there: gone.
        const bool there = (step.items.Contains(op.item) || step.ground.Contains(op.item) || step.made.contains(op.item)) &&
                           !step.removed.contains(op.item);
        return MoveOutcome{there ? ItemRefusal::OutOfReach : ItemRefusal::Gone, 0};
    }
    HeldTree& source = item == ItemAccess::Own ? own : *searched;
    const HeldEntry from = *source.Find(op.item);
    if (op.kind == ItemOpKind::Drop) {
        if (item == ItemAccess::Unrevealed) return MoveOutcome{ItemRefusal::NotRevealed, 0};
        // Taken off the ground in this step: the sync point applies every remove before every insert, so taking it off
        // and putting it back in one step would leave it both held and on the ground. Not in the actor's hands until then.
        if (step.taken.contains(op.item)) return MoveOutcome{ItemRefusal::OutOfReach, 0};
        auto place = DropPlace(walls, step.rules, body);
        if (!place) return Base::Err(K::KernelError(K::KernelErrorCode::SystemFailed, "object_fps_pvp: a drop's ray failed: " + place.error().message));
        step.commands.Remove<ItemIn>(op.item);
        step.commands.Insert(op.item, *place);
        source.Take(op.item);
        if (&source == &own) LeaveHand(step, own, actor, from);
        return MoveOutcome{};
    }
    const ItemAccess to = accessToHolder(op.holder);
    if (to == ItemAccess::None) return MoveOutcome{ItemRefusal::OutOfReach, 0};
    if (item == ItemAccess::Unrevealed || to == ItemAccess::Unrevealed) return MoveOutcome{ItemRefusal::NotRevealed, 0};
    HeldTree& into = to == ItemAccess::Own ? own : *searched;
    const std::span<const sim::EquipmentSlot> slots = into.SlotsOf(op.holder);
    if (op.slot == 0 || op.slot > slots.size()) return MoveOutcome{ItemRefusal::NoSuchSlot, 0};
    const std::vector<std::string>& kinds = step.rules.items[from.item.definition].slots;
    if (std::find(kinds.begin(), kinds.end(), slots[op.slot - 1].kind) == kinds.end()) return MoveOutcome{ItemRefusal::WrongKind, 0};
    if (op.holder == op.item || (&into == &source && into.Within(op.holder, op.item))) return MoveOutcome{ItemRefusal::Cycle, 0};
    if (into.DepthOf(op.holder) + source.HeightOf(op.item) > kMaxCarriedDepth) return MoveOutcome{ItemRefusal::TooDeep, 0};
    if (op.kind == ItemOpKind::Split && (!from.count || op.count == 0 || op.count >= *from.count)) return MoveOutcome{ItemRefusal::BadCount, 0};
    HeldEntry* there = into.In(op.holder, op.slot);
    // An item in the slot not revealed to the actor is not touched (not merged onto, nor told of by SlotTaken).
    if (there != nullptr && there->id != op.item && &into != &own && !revealed.Has(into.Holder(), there->id)) {
        return MoveOutcome{ItemRefusal::NotRevealed, 0};
    }
    const bool merges = there != nullptr && there->id != op.item && there->item.definition == from.item.definition && there->count && from.count;
    if (op.kind == ItemOpKind::Move) {
        if (there != nullptr && there->id == op.item) return MoveOutcome{};
        if (there == nullptr) {
            step.commands.Insert(op.item, ItemIn{op.holder, op.slot});
            Place(step, source, into, actor, op.item, op.holder, op.slot);
            if (&source == &own) LeaveHand(step, own, actor, from);
            return MoveOutcome{};
        }
        if (!merges) return MoveOutcome{ItemRefusal::SlotTaken, 0};
        if (Merge(step, source, *source.Find(op.item), into, *there, *from.count) == 0) return MoveOutcome{ItemRefusal::SlotTaken, 0};
        const std::uint32_t left = *source.Find(op.item)->count;
        if (left == 0) {
            step.despawn.Entity(op.item);
            step.removed.insert(op.item);
            step.counts.erase(op.item);
            source.Take(op.item);
        }
        return MoveOutcome{std::nullopt, left};
    }
    // Split.
    if (there == nullptr) {
        auto made = step.spawn.New(from.item, ItemIn{op.holder, op.slot});
        if (!made) return Base::Err(std::move(made).error());
        step.made.insert(*made);
        into.Add(HeldEntry{*made, op.slot, from.item, op.count, into.InOf(op.holder)});
        if (&into != &own) step.players.GetMut<Revealed>(actor)->Add(into.Holder(), *made);
        step.counts[*made] = op.count;
        SetCount(step, source, op.item, *from.count - op.count);
        return MoveOutcome{};
    }
    if (!merges) return MoveOutcome{ItemRefusal::SlotTaken, 0};
    const std::uint32_t added = Merge(step, source, *source.Find(op.item), into, *there, op.count);
    if (added == 0) return MoveOutcome{ItemRefusal::SlotTaken, 0};
    return MoveOutcome{std::nullopt, op.count - added};
}

// E at an item on the ground (inventory-i2 declaration 4.5, this declaration 4.3.3): PlanPickup into the actor's tree.
// E at a container on the ground the actor is not searching begins its search (EStartsSearch; SearchItems goes on with
// it); the container it searches is picked up whole with what is inside it as the step has left it
// (inventory-i4-search declaration 4.1, 4.5, the user's Q1 C).
void PickUp(MoveStep& step, HeldTree& tree, const Interacted& used) {
    K::Query<K::Read<Item>, K::Read<OnGround>>& ground = step.ground;
    const K::EntityId target = used.target;
    if (!ground.Contains(target) || step.taken.contains(target)) return;
    const Item item = *ground.Get<Item>(target);
    if (EStartsSearch(step.rules.items[item.definition], step.players.Get<Searching>(used.actor), target)) {
        // Its search begins (another it was searching stops); SearchItems times the first item.
        if (auto searching = step.players.GetMut<Searching>(used.actor)) searching.Get() = Searching{target, 0};
        return;
    }
    const auto searchedTree = step.searched.find(target);
    std::optional<std::uint32_t> count;
    if (const auto found = step.counts.find(target); found != step.counts.end()) {
        count = found->second;
    } else if (const Stack* stack = step.stacks.Get<Stack>(target)) {
        count = stack->count;
    }
    const std::uint32_t height = searchedTree != step.searched.end() ? searchedTree->second.HeightOf(target) : HeldHeight(step.held, target);
    const PickupPlan plan = PlanPickup(step.rules, tree.Entries(), item, count, height);
    if (plan.refused) return;
    std::uint32_t merged = 0;
    for (const auto& [into, added] : plan.merges) {
        SetCount(step, tree, into, *tree.Find(into)->count + added);
        merged += added;
    }
    if (merged != 0) step.counts[target] = *count - merged;
    if (merged != 0 || plan.slot != 0) {
        if (auto record = step.players.GetMut<PickupRecord>(used.actor); record && record.Read().tick != used.tick) record->tick = used.tick;
    }
    if (plan.slot != 0) {
        step.commands.Remove<OnGround>(target);
        TakeGroundDerived(step.commands, target);
        const K::EntityId holder = tree.HolderOf(plan.into);
        step.commands.Insert(target, ItemIn{holder, plan.slot});
        if (step.timings.Get<WeaponTiming>(target) != nullptr) step.timings.GetMut<WeaponTiming>(target).Get() = WeaponTiming{};
        // The item and what is inside it join the tree.
        tree.Add(HeldEntry{target, plan.slot, item, merged != 0 ? std::optional{*count - merged} : count, plan.into});
        const std::vector<HeldEntry> contents =
            searchedTree != step.searched.end() ? searchedTree->second.Entries() : HeldEntries(step.held, step.items, step.stacks, target);
        for (HeldEntry inside : contents) {
            if (inside.in == 0) inside.in = target;
            tree.Add(inside);
        }
        // Only into the actor's own slot: ActiveItem names the character's slots (a weapon put in a container is not
        // in hand; declaration 4.3.3).
        if (plan.into == 0 && BaseWeaponRules(step.rules, item) != nullptr) {
            // Empty-handed (the default weapon in hand, no change under way): a change to the weapon picked up
            // begins as a select begins one (BeginChange) -- the default weapon is put away, then the new one taken out.
            if (auto holding = step.players.GetMut<ActiveItem>(used.actor); holding && holding.Read().slot == 0 && !holding.Read().Changing()) {
                ActiveItem begun = holding.Read();
                // The default weapon in hand keeps its state on the player.
                BeginChange(begun, plan.slot, used.tick, used.actor, step.timings);
                holding.Get() = begun;
            }
        }
        step.taken.insert(target);
    } else if (plan.left == 0) {
        step.despawn.Entity(target);
        step.removed.insert(target);
        step.counts.erase(target);
        step.taken.insert(target);
    }
}

// The authority, FixedUpdate/PostUpdate after JudgeInteractions: every move of an item -- E at an item on the ground
// (Interacted) and the players' requests (the ledger's inbox, all taken) -- in one order: the actors by ascending id, each
// its E first, then its requests in the order they were put. Each move reads where the step's earlier moves left the items (HeldTree,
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
    MoveStep step{*rules, tick->value, held, items, stacks, timings, ground, players, spawn, despawn, commands, {}, {}, {}, {}, {}};
    const bool playing = info->phase == MatchPhase::Playing && tick->value >= info->startTick;
    for (const auto& [actor, todo] : work) {
        HeldTree tree(*rules, actor, rules->slots, 0, HeldEntries(held, items, stacks, actor));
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
    for (const auto& [id, count] : step.counts) {
        if (step.made.contains(id)) {
            commands.Insert(id, Stack{count});
        } else if (auto stack = stacks.GetMut<Stack>(id); stack && stack.Read().count != count) {
            stack->count = count;
        }
    }
    return {};
}
} // namespace

void RegisterGroundItems(O::WorldSetup& setup) {
    K::Registrar& r = setup.Registrar();
    // The requests to move carried items (their messages, the ledger and its SendItemResults): MoveItems takes them.
    RegisterItemRequests(setup);
    r.AddSystem<&PoseGroundItems>(
        FixedSystem("PoseGroundItems", std::string(O::DefaultSchedules::first)));
    // The authority's moves write decision data that does not roll back (Item, OnGround, ItemIn: only the authority
    // says where an item is). The authority's start check AU-E6 refuses such a writer in a resimulated schedule unless
    // it is skipped while resimulating; it is truly never resimulated (the Match does not roll back, a Client does not
    // run it), so it says so.
    K::SystemOptions move = FixedSystem("MoveItems", std::string(O::DefaultSchedules::postUpdate), {JudgeInteractionsSystem{}}, Networked(setup));
    RB::RollbackEntry(setup).SkipDuringResimulation(move);
    r.AddSystem<&MoveItems>(std::move(move));
}
} // namespace object_fps_pvp::world
