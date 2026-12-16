#include "object_fps_pvp/world/ItemTree.hpp"

#include "engine/base/Assert.hpp"

#include <algorithm>
#include <utility>

namespace object_fps_pvp::world {

CorpseCharacter CharacterOf(const GameRules& rules, const Corpse& corpse) {
    GYO_ASSERT(corpse.character == 0 && "a corpse's character is the players' (no character table is read yet)");
    return CorpseCharacter{rules.slots, rules.character.get()};
}

ItemTree::ItemTree(const GameRules& rules, const K::EntityId root, const std::span<const sim::EquipmentSlot> own, const std::uint32_t depth,
                   std::vector<HeldEntry> entries)
    : rules_(&rules), root_(root), own_(own), depth_(depth), entries_(std::move(entries)) {}

const HeldEntry* ItemTree::Find(const K::EntityId id) const {
    const auto found = std::find_if(entries_.begin(), entries_.end(), [id](const HeldEntry& entry) { return entry.id == id; });
    return found == entries_.end() ? nullptr : &*found;
}

HeldEntry* ItemTree::Find(const K::EntityId id) { return const_cast<HeldEntry*>(std::as_const(*this).Find(id)); }

std::span<const sim::EquipmentSlot> ItemTree::SlotsOf(const K::EntityId holder) const {
    if (holder == root_) return own_;
    const HeldEntry* entry = Find(holder);
    if (entry == nullptr || entry->item.definition >= rules_->items.size()) return {};
    return rules_->items[entry->item.definition].container;
}

const HeldEntry* ItemTree::In(const K::EntityId holder, const std::uint32_t slot) const {
    const auto found =
        std::find_if(entries_.begin(), entries_.end(), [&](const HeldEntry& entry) { return entry.in == holder && entry.slot == slot; });
    return found == entries_.end() ? nullptr : &*found;
}

HeldEntry* ItemTree::In(const K::EntityId holder, const std::uint32_t slot) {
    return const_cast<HeldEntry*>(std::as_const(*this).In(holder, slot));
}

std::uint32_t ItemTree::DepthOf(const K::EntityId holder) const {
    std::uint32_t depth = depth_;
    for (K::EntityId at = holder; at != root_; at = Find(at)->in) ++depth;
    return depth;
}

std::uint32_t ItemTree::HeightOf(const K::EntityId item) const {
    std::uint32_t height = 1;
    for (const HeldEntry& entry : entries_) {
        if (entry.in == item) height = std::max(height, 1 + HeightOf(entry.id));
    }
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
    // The containers directly in a holder, by slot.
    const auto containersIn = [&](const K::EntityId holder) {
        std::vector<const HeldEntry*> found;
        for (const HeldEntry& entry : entries_) {
            if (entry.in != holder || entry.item.definition >= rules_->items.size()) continue;
            if (!rules_->items[entry.item.definition].container.empty()) found.push_back(&entry);
        }
        std::sort(found.begin(), found.end(), [](const HeldEntry* a, const HeldEntry* b) { return a->slot < b->slot; });
        return found;
    };
    // A container's own slots (depth: the container's), then the containers inside it.
    const auto visit = [&](const auto& self, const HeldEntry& container, const std::uint32_t depth) -> void {
        if (depth + 1 > kMaxCarriedDepth) return;
        const std::vector<sim::EquipmentSlot>& slots = rules_->items[container.item.definition].container;
        for (std::size_t i = 0; i < slots.size(); ++i) places.push_back(HeldPlace{container.id, static_cast<std::uint32_t>(i + 1), slots[i].kind, depth});
        for (const HeldEntry* inner : containersIn(container.id)) self(self, *inner, depth + 1);
    };
    for (const HeldEntry* container : containersIn(root_)) visit(visit, *container, depth_ + 1);
    return places;
}

std::vector<const HeldEntry*> ItemTree::InPlaceOrder() const {
    std::vector<const HeldEntry*> found;
    for (const HeldPlace& place : Places()) {
        if (const HeldEntry* entry = In(place.holder, place.slot)) found.push_back(entry);
    }
    return found;
}

std::vector<HeldEntry> ItemTree::Take(const K::EntityId item) {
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

void ItemTree::Graft(std::vector<HeldEntry> subtree, const K::EntityId holder, const std::uint32_t slot) {
    subtree.front().in = holder;
    subtree.front().slot = slot;
    entries_.insert(entries_.end(), subtree.begin(), subtree.end());
}

} // namespace object_fps_pvp::world
