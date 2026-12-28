#include "object_fps_pvp/world/ItemTree.hpp"

#include "engine/base/Assert.hpp"

#include <algorithm>
#include <utility>

namespace object_fps_pvp::world {

ItemTree::ItemTree(const GameRules& rules, const K::EntityId root, const std::span<const sim::EquipmentSlot> own, const std::uint32_t depth,
                   std::vector<HeldEntry> entries)
    : rules_(&rules), root_(root), own_(own), depth_(depth), entries_(std::move(entries)) {
    Index();
}

void ItemTree::Index() {
    at_.clear();
    children_.clear();
    for (std::size_t i = 0; i < entries_.size(); ++i) {
        at_[entries_[i].id] = i;
        Link(entries_[i]);
    }
}

// After the items of its holder in a lower slot or the same one (an item put later comes after).
void ItemTree::Link(const HeldEntry& entry) {
    std::vector<K::EntityId>& list = children_[entry.in];
    const auto after = std::upper_bound(list.begin(), list.end(), entry.slot,
                                        [&](const std::uint32_t slot, const K::EntityId id) { return slot < Find(id)->slot; });
    list.insert(after, entry.id);
}

void ItemTree::Unlink(const HeldEntry& entry) {
    std::vector<K::EntityId>& list = children_[entry.in];
    const auto found = std::find(list.begin(), list.end(), entry.id);
    GYO_ASSERT(found != list.end());
    list.erase(found);
}

// An item in the tree (the changes name only those).
HeldEntry& ItemTree::At(const K::EntityId id) {
    const auto found = at_.find(id);
    GYO_ASSERT(found != at_.end());
    return entries_[found->second];
}

const std::vector<K::EntityId>& ItemTree::ChildrenOf(const K::EntityId holder) const {
    static const std::vector<K::EntityId> none;
    const auto found = children_.find(holder);
    return found == children_.end() ? none : found->second;
}

const HeldEntry* ItemTree::Find(const K::EntityId id) const {
    const auto found = at_.find(id);
    return found == at_.end() ? nullptr : &entries_[found->second];
}

const sim::ItemDefinition* ItemTree::DefinitionOf(const Item& item) const {
    return item.definition < rules_->items.size() ? &rules_->items[item.definition] : nullptr;
}

std::span<const sim::EquipmentSlot> ItemTree::AllSlotsOf(const K::EntityId holder) const {
    if (holder == root_) return own_;
    const HeldEntry* entry = Find(holder);
    const sim::ItemDefinition* definition = entry != nullptr ? DefinitionOf(entry->item) : nullptr;
    return definition != nullptr ? std::span<const sim::EquipmentSlot>(definition->container) : std::span<const sim::EquipmentSlot>{};
}

std::span<const sim::EquipmentSlot> ItemTree::SlotsOf(const K::EntityId holder) const {
    if (holder == root_) return own_;
    const HeldEntry* entry = Find(holder);
    const sim::ItemDefinition* definition = entry != nullptr ? DefinitionOf(entry->item) : nullptr;
    if (definition == nullptr || definition->container.empty()) return {};
    const std::span<const sim::EquipmentSlot> in = SlotsOf(entry->in);
    // In a holder that is shut, shut too.
    if (entry->slot == 0 || entry->slot > in.size()) return {};
    if (!HoldsIn(*rules_, *definition, &in[entry->slot - 1])) return {};
    return definition->container;
}

const HeldEntry* ItemTree::In(const K::EntityId holder, const std::uint32_t slot) const {
    for (const K::EntityId id : ChildrenOf(holder)) {
        const HeldEntry* entry = Find(id);
        if (entry->slot == slot) return entry;
    }
    return nullptr;
}

std::uint32_t ItemTree::DepthOf(const K::EntityId holder) const {
    std::uint32_t depth = depth_;
    for (K::EntityId at = holder; at != root_; at = Find(at)->in) ++depth;
    return depth;
}

std::uint32_t ItemTree::HeightOf(const K::EntityId item) const {
    std::uint32_t height = 1;
    for (const K::EntityId inside : ChildrenOf(item)) height = std::max(height, 1 + HeightOf(inside));
    return height;
}

bool ItemTree::Within(const K::EntityId holder, const K::EntityId item) const {
    for (K::EntityId at = holder; at != root_; at = Find(at)->in) {
        if (at == item) return true;
    }
    return false;
}

std::vector<HeldPlace> ItemTree::Places() const {
    std::vector<HeldPlace> places;
    for (std::size_t i = 0; i < own_.size(); ++i) places.push_back(HeldPlace{root_, static_cast<std::uint32_t>(i + 1), own_[i].kind, depth_});
    // A container's own slots (depth: the container's), then the containers inside it, by slot.
    const auto visit = [&](const auto& self, const K::EntityId holder, const std::uint32_t depth) -> void {
        for (const K::EntityId id : ChildrenOf(holder)) {
            const std::span<const sim::EquipmentSlot> slots = SlotsOf(id);
            if (slots.empty() || depth + 1 > kMaxCarriedDepth) continue;
            for (std::size_t i = 0; i < slots.size(); ++i) places.push_back(HeldPlace{id, static_cast<std::uint32_t>(i + 1), slots[i].kind, depth});
            self(self, id, depth + 1);
        }
    };
    visit(visit, root_, depth_ + 1);
    return places;
}

std::vector<const HeldEntry*> ItemTree::InPlaceOrder() const {
    std::vector<const HeldEntry*> found;
    for (const HeldPlace& place : Places()) {
        if (const HeldEntry* entry = In(place.holder, place.slot)) found.push_back(entry);
    }
    return found;
}

std::vector<const HeldEntry*> ItemTree::ShutAway() const {
    std::vector<const HeldEntry*> found;
    const auto visit = [&](const auto& self, const K::EntityId holder) -> void {
        for (const K::EntityId id : ChildrenOf(holder)) {
            if (SlotsOf(id).empty()) {
                for (const K::EntityId inside : ChildrenOf(id)) found.push_back(Find(inside));
            }
            self(self, id);
        }
    };
    visit(visit, root_);
    return found;
}

void ItemTree::Add(const HeldEntry& entry) {
    at_[entry.id] = entries_.size();
    entries_.push_back(entry);
    Link(entries_.back());
}

void ItemTree::Move(const K::EntityId item, const K::EntityId holder, const std::uint32_t slot) {
    HeldEntry& entry = At(item);
    Unlink(entry);
    entry.in = holder;
    entry.slot = slot;
    Link(entry);
}

void ItemTree::SetCount(const K::EntityId item, const std::uint32_t count) { At(item).count = count; }

std::vector<HeldEntry> ItemTree::Take(const K::EntityId item) {
    std::vector<K::EntityId> gone{item};
    // One by one: GCC 14 takes a range insert into the vector being walked for an overflow (-Wstringop-overflow).
    for (std::size_t i = 0; i < gone.size(); ++i) {
        for (const K::EntityId child : ChildrenOf(gone[i])) gone.push_back(child);
    }
    std::vector<HeldEntry> taken;
    for (const K::EntityId id : gone) taken.push_back(*Find(id));
    std::erase_if(entries_, [&](const HeldEntry& entry) { return std::find(gone.begin(), gone.end(), entry.id) != gone.end(); });
    Index();
    return taken;
}

void ItemTree::Graft(std::vector<HeldEntry> subtree, const K::EntityId holder, const std::uint32_t slot) {
    subtree.front().in = holder;
    subtree.front().slot = slot;
    for (const HeldEntry& entry : subtree) Add(entry);
}

} // namespace object_fps_pvp::world
