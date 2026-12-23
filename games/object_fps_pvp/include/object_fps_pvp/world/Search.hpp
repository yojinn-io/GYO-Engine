#pragma once

// A player searching a holder that is no player (inventory-i4-search declaration section 4): a container lying on the
// ground, or a corpse (inventory-i4-corpse-search declaration 4.1). E at it (Interacted) starts the search; the holder's items are revealed to that player one by one, by the
// search rules (GameRules' tables.search: how long each takes, in which order); only what is revealed to a player is
// sent to its connection (ShowPlayers), and only that can it take (MoveItems). The state is the searcher's own:
// Searching (what it searches, when the next item is revealed) and Revealed (what has been revealed to it, under which
// holder). The authority alone decides them; the Match sends the search to the player's own connection only, and what
// was revealed only as the items themselves (inventory-i4-ui Q4: a Client knows what it was sent, not the list).
//
//   FixedUpdate/PostUpdate MoveItems  the authority (GroundItems): E at a holder searchable begins its search (another
//                                     stops; E at the corpse it searches does nothing); what the step took off the ground is
//                                     a TakenOffGround each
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

// What an interaction at a target does for a player.
enum class InteractKind : std::uint8_t {
    PickUp,
    Search,
    Nothing,
};

// What an interaction at a target does for a player (searching: its Searching; none: it has none). searchable: the
// target is a holder a player can search (Searchable); lying: it is an item lying on the ground. A holder the player is
// not searching -- a container, a corpse, a chest -- is searched; the one it searches: nothing, its search goes on (a
// container on the ground is picked up by PickUpAsked, the user's 2026-12-24; before, by a second E). Any other item on the
// ground is picked up.
[[nodiscard]] inline InteractKind InteractKindOf(const bool searchable, const bool lying, const Searching* searching, const K::EntityId target) {
    if (searchable) return searching != nullptr && searching->holder == target ? InteractKind::Nothing : InteractKind::Search;
    return lying ? InteractKind::PickUp : InteractKind::Nothing;
}

// The items of a holder no player holds (its tree), in the order a search reveals them (sim::SearchOrder::Slots): the
// item in each place, the places in ItemTree::Places' order -- the holder's own slots, then its containers in
// pre-order.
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
