#pragma once

// One step of item moves as one unit of work (the authority's MoveItems): every tree the step reaches -- the players'
// and the standing holders' (StandingSlots), and the items on the ground with what is inside them -- read once and changed by the plans' effects
// (world/ItemPlans.hpp); at the end, each item the step read compared with how the step found it. The trees are the one
// source of where an item is and how many it counts until then.

#include "object_fps_pvp/world/Components.hpp"
#include "object_fps_pvp/world/ItemPlans.hpp"
#include "object_fps_pvp/world/ItemTree.hpp"

#include "engine/base/Assert.hpp"
#include "engine/kernel/Kernel.hpp"

#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <utility>
#include <variant>
#include <vector>

namespace object_fps_pvp::world {

// Where an item is (held: its ItemIn; or on the ground) and its count (none: it does not stack).
struct ItemState final {
    std::variant<ItemIn, OnGround> at;
    std::optional<std::uint32_t> count;
    friend bool operator==(const ItemState&, const ItemState&) = default;
};

// An item the step changed: how the step found it (made: as it was made, a SplitNew's new stack or one brought in) and how it left it
// (none: gone, a stack merged away).
struct ItemChange final {
    K::EntityId item = 0;
    ItemState was;
    std::optional<ItemState> now;
    bool made = false;
};

// An item on the ground as the step has left it: the item, its count, where it lies, and its own tree (what is inside
// it; the root's depth 1, as ItemTree::OfGround reads it).
struct LyingItem final {
    Item item;
    std::optional<std::uint32_t> count;
    OnGround on;
    ItemTree inside;
};

// What only the World tells an effect: a SplitNew's new stack (its entity, spawned with its Item and ItemIn{holder, slot}
// before the effect; its Stack is the step's changes'); where a DetachItem's item lands.
struct WorldSays final {
    K::EntityId made = 0;
    OnGround landing{};
};

// The sources are read as ItemTree::Of reads them (each a Get<T>(id): a System's Queries, or a World): held gives
// HeldItems, items Item and ItemIn, stacks Stack, ground Item and OnGround, standing the holders StandingSlots knows.
template <class Held, class Items, class Stacks, class Ground, class Standing>
class ItemStep final {
public:
    ItemStep(const GameRules& rules, const Held& held, const Items& items, const Stacks& stacks, const Ground& ground, const Standing& standing)
        : rules_(&rules), held_(&held), items_(&items), stacks_(&stacks), ground_(&ground), standing_(&standing) {}

    // A player's tree, read the first time it is asked for.
    ItemTree& PlayerTree(const K::EntityId player) {
        return Rooted(player, [&] { return ItemTree::OfPlayer(*rules_, *held_, *items_, *stacks_, player); });
    }
    // An item on the ground as the step has left it, read the first time it is asked for (none: it is not there, or the
    // step has taken it).
    LyingItem* OnGroundNow(const K::EntityId id) {
        if (const auto found = lying_.find(id); found != lying_.end()) return &found->second;
        if (before_.contains(id)) return nullptr;
        const Item* item = ground_->template Get<Item>(id);
        const OnGround* on = ground_->template Get<OnGround>(id);
        if (item == nullptr || on == nullptr) return nullptr;
        std::optional<std::uint32_t> count;
        if (const Stack* stack = stacks_->template Get<Stack>(id)) count = stack->count;
        LyingItem& lying = lying_.emplace(id, LyingItem{*item, count, *on, ItemTree::OfGround(*rules_, *held_, *items_, *stacks_, id, item->definition)})
                               .first->second;
        before_.emplace(id, ItemState{*on, count});
        Found(lying.inside);
        return &lying;
    }
    // The tree of a holder a player searches, as the step has left it: a standing one's, or a container's on the ground (none:
    // no holder, or neither).
    ItemTree* SearchedTree(const K::EntityId holder) {
        if (holder == 0) return nullptr;
        if (const auto slots = StandingSlots(*rules_, *standing_, holder)) {
            return &Rooted(holder, [&] { return ItemTree::OfStanding(*rules_, *held_, *items_, *stacks_, holder, *slots); });
        }
        LyingItem* lying = OnGroundNow(holder);
        if (lying == nullptr || lying->inside.SlotsOf(holder).empty()) return nullptr;
        return &lying->inside;
    }
    // Whether an item is still there (in a tree or on the ground), as the step has left it: one the step has not read
    // is as the World has it.
    [[nodiscard]] bool Exists(const K::EntityId id) const {
        if (before_.contains(id)) return lying_.contains(id) || TreeHolding(*this, id) != nullptr;
        return items_->template Get<ItemIn>(id) != nullptr || ground_->template Get<OnGround>(id) != nullptr;
    }
    // The items that lay on the ground when the step began and that the step has taken into a tree (one may lie on the
    // ground again, dropped after).
    [[nodiscard]] const std::set<K::EntityId>& TakenOffGround() const { return taken_; }

    // An effect on the trees: the item it names is taken from wherever the step has it (a tree, or the ground) into the
    // tree that holds the effect's holder or onto. Returns the items new to that tree (a subtree from elsewhere, a new
    // stack). A stack an effect leaves at 0 is gone; a detached item lies on the ground.
    std::vector<K::EntityId> Apply(const MoveEffect& effect, const WorldSays& says = {}) {
        std::vector<K::EntityId> joined;
        std::visit(EachEffect{[&](const PlaceItem& place) {
                                  ItemTree& into = HolderOf(place.holder);
                                  std::vector<HeldEntry> moved;
                                  if (const auto lying = lying_.find(place.item); lying != lying_.end()) {
                                      moved.push_back(HeldEntry{place.item, place.slot, lying->second.item, lying->second.count, place.holder});
                                      moved.insert(moved.end(), lying->second.inside.Entries().begin(), lying->second.inside.Entries().end());
                                      if (std::holds_alternative<OnGround>(before_.at(place.item).at)) taken_.insert(place.item);
                                      lying_.erase(lying);
                                  } else if (ItemTree& from = Holding(place.item); &from == &into) {
                                      into.Move(place.item, place.holder, place.slot);
                                      return;
                                  } else {
                                      moved = from.Take(place.item);
                                  }
                                  for (const HeldEntry& entry : moved) joined.push_back(entry.id);
                                  into.Graft(std::move(moved), place.holder, place.slot);
                              },
                              [&](const MoveCount& count) {
                                  ItemTree& into = Holding(count.onto);
                                  into.SetCount(count.onto, *into.Find(count.onto)->count + count.count);
                                  if (const auto lying = lying_.find(count.from); lying != lying_.end()) {
                                      *lying->second.count -= count.count;
                                      if (*lying->second.count == 0) lying_.erase(lying);
                                      return;
                                  }
                                  ItemTree& from = Holding(count.from);
                                  const std::uint32_t left = *from.Find(count.from)->count - count.count;
                                  from.SetCount(count.from, left);
                                  if (left == 0) from.Take(count.from);
                              },
                              [&](const SplitNew& split) {
                                  ItemTree& from = Holding(split.from);
                                  from.SetCount(split.from, *from.Find(split.from)->count - split.count);
                                  HolderOf(split.holder).Add(HeldEntry{says.made, split.slot, split.item, split.count, split.holder});
                                  before_.emplace(says.made, ItemState{ItemIn{split.holder, split.slot}, split.count});
                                  made_.insert(says.made);
                                  joined.push_back(says.made);
                              },
                              [&](const SwapItems& swap) {
                                  ItemTree& first = Holding(swap.item);
                                  ItemTree& second = Holding(swap.with);
                                  std::vector<HeldEntry> item = first.Take(swap.item);
                                  std::vector<HeldEntry> with = second.Take(swap.with);
                                  if (&first != &second) {
                                      for (const HeldEntry& entry : item) joined.push_back(entry.id);
                                      for (const HeldEntry& entry : with) joined.push_back(entry.id);
                                  }
                                  const HeldEntry was = item.front();
                                  const HeldEntry there = with.front();
                                  second.Graft(std::move(item), there.in, there.slot);
                                  first.Graft(std::move(with), was.in, was.slot);
                              },
                              [&](const DetachItem& detach) {
                                  ItemTree& from = Holding(detach.item);
                                  // Its own list: on the ground it holds items, in the slot it left it may not have.
                                  const std::span<const sim::EquipmentSlot> slots = from.DefinitionOf(from.Find(detach.item)->item)->container;
                                  std::vector<HeldEntry> taken = from.Take(detach.item);
                                  const HeldEntry top = taken.front();
                                  taken.erase(taken.begin());
                                  lying_.emplace(top.id, LyingItem{top.item, top.count, says.landing, ItemTree(*rules_, top.id, slots, 1, std::move(taken))});
                              }},
                   effect);
        return joined;
    }

    // What crosses the World's edge (CrossesTheWorld), which no effect of a plan inside it does.
    // An item with what is inside it, just spawned, in its place (entries: it first, each after its holder).
    void Bring(std::vector<HeldEntry> entries) {
        const HeldEntry top = entries.front();
        for (const HeldEntry& entry : entries) {
            before_.emplace(entry.id, ItemState{ItemIn{entry.in, entry.slot}, entry.count});
            made_.insert(entry.id);
        }
        HolderOf(top.in).Graft(std::move(entries), top.in, top.slot);
    }
    void BringOnto(const K::EntityId stack, const std::uint32_t count) {
        ItemTree& tree = Holding(stack);
        tree.SetCount(stack, *tree.Find(stack)->count + count);
    }
    // An item with what is inside it is gone, or (count) so many of a stack that has more.
    void Remove(const K::EntityId item, const std::optional<std::uint32_t> count = std::nullopt) {
        ItemTree& tree = Holding(item);
        if (count) {
            tree.SetCount(item, *tree.Find(item)->count - *count);
        } else {
            tree.Take(item);
        }
    }

    // Each item the step read or made whose place or count the step changed, by id: how the step found it, and how it
    // left it.
    [[nodiscard]] std::vector<ItemChange> Changes() const {
        std::map<K::EntityId, ItemState> now;
        const auto held = [&](const ItemTree& tree) {
            for (const HeldEntry& entry : tree.Entries()) now.emplace(entry.id, ItemState{ItemIn{entry.in, entry.slot}, entry.count});
        };
        for (const auto& [root, tree] : rooted_) held(tree);
        for (const auto& [id, lying] : lying_) {
            now.emplace(id, ItemState{lying.on, lying.count});
            held(lying.inside);
        }
        std::vector<ItemChange> changes;
        for (const auto& [id, was] : before_) {
            const auto found = now.find(id);
            std::optional<ItemState> after;
            if (found != now.end()) after = found->second;
            const bool made = made_.contains(id);
            if (!made && after == was) continue;
            changes.push_back(ItemChange{id, was, after, made});
        }
        return changes;
    }

private:
    // The tree whose root no one holds (a player, a corpse), made the first time it is asked for.
    template <class Make>
    ItemTree& Rooted(const K::EntityId root, const Make& make) {
        auto found = rooted_.find(root);
        if (found == rooted_.end()) {
            found = rooted_.emplace(root, make()).first;
            Found(found->second);
        }
        return found->second;
    }
    // How the step found each item of a tree it reads.
    void Found(const ItemTree& tree) {
        for (const HeldEntry& entry : tree.Entries()) before_.emplace(entry.id, ItemState{ItemIn{entry.in, entry.slot}, entry.count});
    }
    // The tree an item is in (none: in none of the step's trees).
    template <class Self>
    static auto* TreeHolding(Self& self, const K::EntityId id) {
        using Tree = decltype(&self.rooted_.begin()->second);
        for (auto& [root, tree] : self.rooted_) {
            if (tree.Find(id) != nullptr) return Tree{&tree};
        }
        for (auto& [root, lying] : self.lying_) {
            if (lying.inside.Find(id) != nullptr) return Tree{&lying.inside};
        }
        return Tree{nullptr};
    }
    // The tree an effect's item is in (a plan names only items in the trees it reached, which the step holds).
    ItemTree& Holding(const K::EntityId id) {
        ItemTree* tree = TreeHolding(*this, id);
        GYO_ASSERT(tree != nullptr);
        return *tree;
    }
    // The tree an effect's holder is in: the root of a tree, or an item in one (as Holding's).
    ItemTree& HolderOf(const K::EntityId holder) {
        for (auto& [root, tree] : rooted_) {
            if (tree.Holds(holder)) return tree;
        }
        for (auto& [root, lying] : lying_) {
            if (lying.inside.Holds(holder)) return lying.inside;
        }
        GYO_ASSERT(false);
        return rooted_.begin()->second;
    }

    const GameRules* rules_;
    const Held* held_;
    const Items* items_;
    const Stacks* stacks_;
    const Ground* ground_;
    const Standing* standing_;
    // The players' trees and the standing holders' (a root's id is one or the other, never both).
    std::map<K::EntityId, ItemTree> rooted_;
    std::map<K::EntityId, LyingItem> lying_;
    std::map<K::EntityId, ItemState> before_;
    std::set<K::EntityId> made_;
    std::set<K::EntityId> taken_;
};

} // namespace object_fps_pvp::world
