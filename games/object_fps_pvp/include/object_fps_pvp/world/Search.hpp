#pragma once

// A player searching a holder that is no player (inventory-i4-search declaration section 4): a container lying on the
// ground. E at it (Interacted) starts the search; the holder's items are revealed to that player one by one, by the
// search rules (GameRules' tables.search: how long each takes, in which order); only what is revealed to a player is
// sent to its connection (ShowPlayers), and only that can it take (MoveItems). The state is the searcher's own:
// Searching (what it searches, when the next item is revealed) and Revealed (what has been revealed to it, under which
// holder). The authority alone decides them; the Match sends them to the player's own connection only.
//
//   FixedUpdate/PostUpdate MoveItems  the authority (GroundItems): E at a holder searchable begins its search (another
//                                     stops); what the step took off the ground is a TakenOffGround each
//   FixedUpdate/Last SearchItems      the authority, after the sync point that ends PostUpdate (where MoveItems left the
//                                     items): a search stops (the searcher dead, the holder taken off the ground this
//                                     step, gone or no longer searchable, the searcher out of its reach) and reveals at
//                                     most one item a step; what is revealed under a holder taken off the ground this
//                                     step, or that is no longer the item's outermost holder, is forgotten by every
//                                     player (the holder dropped again, even in the same step, is searched anew)

#include "object_fps_pvp/world/Components.hpp"
#include "object_fps_pvp/world/ItemTree.hpp"

#include "engine/kernel/Kernel.hpp"
#include "engine/net/Codec.hpp"
#include "engine/orchestration/Orchestration.hpp"

#include <algorithm>
#include <compare>
#include <cstdint>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

namespace object_fps_pvp::world {

// On every player: the holder it searches (0: none) and the step its next item is revealed at (0: none waits now). Only
// the authority writes it; it does not roll back.
struct Searching final {
    K::EntityId holder = 0;
    std::uint64_t next = 0;
    friend bool operator==(const Searching&, const Searching&) = default;
};
void HashValue(K::Hasher& h, const Searching& v);

// An item revealed to a player, with the holder it was revealed under: that item's outermost holder then (an item on
// the ground). Ordered by (holder, item).
struct RevealedItem final {
    K::EntityId holder = 0;
    K::EntityId item = 0;
    friend auto operator<=>(const RevealedItem&, const RevealedItem&) = default;
};

// On every player: the items revealed to it, sorted. Only the authority writes it; it does not roll back.
struct Revealed final {
    std::vector<RevealedItem> items;
    [[nodiscard]] bool Has(const K::EntityId holder, const K::EntityId item) const {
        return std::binary_search(items.begin(), items.end(), RevealedItem{holder, item});
    }
    void Add(const K::EntityId holder, const K::EntityId item) {
        const RevealedItem entry{holder, item};
        const auto at = std::lower_bound(items.begin(), items.end(), entry);
        if (at == items.end() || *at != entry) items.insert(at, entry);
    }
    friend bool operator==(const Revealed&, const Revealed&) = default;
};
void HashValue(K::Hasher& h, const Revealed& v);

// Whether an entity is a holder a player can search: an item lying on the ground whose definition is a container.
using SearchGroundQuery = K::Query<K::Read<Item>, K::Read<OnGround>>;
[[nodiscard]] inline bool Searchable(const GameRules& rules, const SearchGroundQuery& ground, const K::EntityId id) {
    const Item* item = ground.Get<Item>(id);
    return item != nullptr && item->definition < rules.items.size() && !rules.items[item->definition].container.empty();
}

// What E at an item lying on the ground (its definition lying) does for a player (searching: its Searching; none: it
// has none): a container it is not searching is searched; anything else is picked up -- the container it searches,
// whole with what is inside it (the user's Q1 C). The authority's MoveItems and SearchItems and the Client's prompt.
[[nodiscard]] inline bool EStartsSearch(const sim::ItemDefinition& lying, const Searching* searching, const K::EntityId target) {
    return !lying.container.empty() && (searching == nullptr || searching->holder != target);
}

// The items of a holder no player holds (its tree), in the order a search reveals them (sim::SearchOrder::Slots): the
// item in each place, the places in ItemTree::Places' order -- the holder's own slots, then its containers in
// pre-order.
[[nodiscard]] std::vector<K::EntityId> SearchOrderOf(const GameRules& rules, const ItemTree& tree);

// The wire forms of the two (sent to the player's own connection only): a Revealed that does not read back sorted and
// without repeats does not read.
[[nodiscard]] GYO::Engine::Net::Codec<Searching> SearchingCodec();
[[nodiscard]] GYO::Engine::Net::Codec<Revealed> RevealedCodec();

// The search's System as an order target, and its registration: Searching and Revealed (decision data, no rollback; the
// Match sends them to the player's own connection) and SearchItems. After every registration of the core.
struct SearchItemsSystem final {
    static constexpr std::string_view kName = "SearchItems";
};
void RegisterSearch(GYO::Engine::Orchestration::WorldSetup& setup);

} // namespace object_fps_pvp::world
