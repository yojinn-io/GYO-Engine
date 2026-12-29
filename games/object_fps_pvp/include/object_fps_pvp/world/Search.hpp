#pragma once

// A player searching a holder that is no player (inventory-i4-search declaration section 4): a container lying on the
// ground, a corpse (inventory-i4-corpse-search declaration 4.1) or a loot chest (loot-tables declaration 2.4). E at it (its "search", world/Bindings.hpp) starts the search; the holder's items are revealed to that player one by one, by the
// search rules (GameRules' tables.search: how long each takes, in which order); only what is revealed to a player is
// sent to its connection (ShowPlayers), and only that can it take (MoveItems). The state is the searcher's own:
// Searching (what it searches, when the next item is revealed) and Revealed (what has been revealed to it, under which
// holder). The authority alone decides them; the Match sends the search to the player's own connection only, and what
// was revealed only as the items themselves (inventory-i4-ui Q4: a Client knows what it was sent, not the list).
//
//   FixedUpdate/PostUpdate StopSearches  the authority, before MoveItems: a player whose Client shows its search no more
//                                     (kPressStopSearch) before all was revealed begins it anew the next time
//   FixedUpdate/PostUpdate MoveItems  the authority (GroundItems): E at a holder searchable begins its search (another
//                                     stops; E at the corpse or chest it searches does nothing); what the step took off the ground is
//                                     a TakenOffGround each, and what was revealed under a holder taken is forgotten by
//                                     every player (Forget); a container a player drops is known to that player
//                                     (own-drop-known declaration 1): all in it revealed, its search done
//   FixedUpdate/Last SearchItems      the authority, after the sync point that ends PostUpdate (where MoveItems left the
//                                     items): a search stops (the searcher dead, the holder taken off the ground this
//                                     step, gone or no longer searchable, the searcher out of its reach; not done, it
//                                     begins anew the next time: Interrupt) and reveals at
//                                     most one item a step; what is revealed under a holder that is no longer the
//                                     item's outermost holder is forgotten by every player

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

// On every player: the holder it searches (0: none), the step its next item is revealed at (0: none waits now) and how far
// the search has come: the items found and those left to reveal, as of the last one (left 0: none waits). found counts
// what was revealed there when the search began too, and an item taken since stays counted, so found / (found + left) does
// not go back as the player takes things. Only the authority writes it; it does not roll back.
struct Searching final {
    K::EntityId holder = 0;
    std::uint64_t next = 0;
    std::uint16_t found = 0;
    std::uint16_t left = 0;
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

// On every player: the items revealed to it, sorted, and the holders all of whose items were (an item put there since is
// searched for, but ends nothing: StopSearches). Only the authority writes it; it does not roll back.
struct Revealed final {
    std::vector<RevealedItem> items;
    std::vector<K::EntityId> done;
    [[nodiscard]] bool Done(const K::EntityId holder) const { return std::find(done.begin(), done.end(), holder) != done.end(); }
    [[nodiscard]] bool Has(const K::EntityId holder, const K::EntityId item) const {
        return std::binary_search(items.begin(), items.end(), RevealedItem{holder, item});
    }
    void Add(const K::EntityId holder, const K::EntityId item) {
        const RevealedItem entry{holder, item};
        const auto at = std::lower_bound(items.begin(), items.end(), entry);
        if (at == items.end() || *at != entry) items.insert(at, entry);
    }
    void AddDone(const K::EntityId holder) {
        if (!Done(holder)) done.push_back(holder);
    }
    friend bool operator==(const Revealed&, const Revealed&) = default;
};
void HashValue(K::Hasher& h, const Revealed& v);

// What was revealed under a holder is forgotten, and that all of it was.
void Forget(Revealed& revealed, K::EntityId holder);

// A search not done ends, and what it had revealed is forgotten: the next one at the holder begins with its first item (the
// user's 2026-12-24: the page closed, the player dead, gone out of reach or searching another). One done, once, stays: also
// while an item another put there since waits.
void Interrupt(Searching& searching, Revealed& revealed);

// The holders a System reads a search's through, as one parameter (a named struct; target/kernel DI-KS 1): the items
// lying on the ground and the holders that stand where they are.
struct SearchHolders final {
    using ParamFields = K::TypeList<K::Query<K::Read<Item>, K::Read<OnGround>>, StandingHolders>;
    K::Query<K::Read<Item>, K::Read<OnGround>> ground;
    StandingHolders standing;
};

// Whether an item of this definition lying on the ground is a holder a player can search: a container.
[[nodiscard]] inline bool SearchableItem(const GameRules& rules, const std::uint32_t definition) {
    return definition < rules.items.size() && !rules.items[definition].container.empty();
}

// Whether an entity is a holder a player can search: a standing one (StandingSlots), or an item lying on the ground that is
// (SearchableItem).
[[nodiscard]] inline bool Searchable(const GameRules& rules, const SearchHolders& holders, const K::EntityId id) {
    if (StandingSlots(rules, holders.standing, id)) return true;
    const Item* item = holders.ground.Get<Item>(id);
    return item != nullptr && SearchableItem(rules, item->definition);
}

// The tree of a holder searchable (Searchable says so): a standing one's (ItemTree::OfStanding) or a container on the ground's
// (ItemTree::OfGround). Read through held, items and stacks as ItemTree reads them.
template <class Held, class Items, class Stacks>
[[nodiscard]] ItemTree SearchedTreeOf(const GameRules& rules, const SearchHolders& holders, const Held& held, const Items& items,
                                      const Stacks& stacks, const K::EntityId holder) {
    if (const auto slots = StandingSlots(rules, holders.standing, holder)) return ItemTree::OfStanding(rules, held, items, stacks, holder, *slots);
    return ItemTree::OfGround(rules, held, items, stacks, holder, holders.ground.Get<Item>(holder)->definition);
}

// The items of a holder no player holds (its tree), in the order a search reveals them (sim::SearchOrder::Slots): the
// item in each place, the places in ItemTree::Places' order -- the holder's own slots, then its containers in
// pre-order; last what is inside the containers that are shut there (ItemTree::ShutAway: a pack not worn).
[[nodiscard]] std::vector<K::EntityId> SearchOrderOf(const GameRules& rules, const ItemTree& tree);

// The wire form of the search (sent to the player's own connection only).
[[nodiscard]] GYO::Engine::Net::Codec<Searching> SearchingCodec();

// The search's System as an order target, and its registration: Searching and Revealed (decision data, no rollback; the
// Match sends Searching to the player's own connection, Revealed to none) and SearchItems. After every registration of
// the core.
struct SearchItemsSystem final {
    static constexpr std::string_view kName = "SearchItems";
};
void RegisterSearch(GYO::Engine::Orchestration::WorldSetup& setup);

} // namespace object_fps_pvp::world
