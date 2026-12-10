#pragma once

// A player searching a holder that is no player (inventory-i4-search declaration section 4): a container lying on the
// ground. E at it (Interacted) starts the search; the holder's items are revealed to that player one by one, by the
// search rules (GameRules' tables.search: how long each takes, in which order); only what is revealed to a player is
// sent to its connection (ShowPlayers), and only that can it take (MoveItems). The state is the searcher's own:
// Searching (what it searches, when the next item is revealed) and Revealed (what has been revealed to it, under which
// holder). The authority alone decides them; the Match sends them to the player's own connection only.
//
//   FixedUpdate/PostUpdate SearchItems  the authority, after MoveItems: a search starts (E at a holder searched), stops
//                                       (the searcher dead, the holder gone or no longer searched, the searcher out of
//                                       its reach, another search begun) and reveals at most one item a step; what is
//                                       revealed under a holder that is no longer the item's outermost holder, or no
//                                       longer searched, is forgotten

#include "object_fps_pvp/world/Components.hpp"
#include "object_fps_pvp/world/GroundItems.hpp"

#include "engine/kernel/Kernel.hpp"
#include "engine/net/Codec.hpp"
#include "engine/orchestration/Orchestration.hpp"

#include <algorithm>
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

// On every player: the items revealed to it, each with the holder it was revealed under -- that item's outermost
// holder then (an item on the ground) -- sorted by (holder, item). Only the authority writes it; it does not roll back.
struct Revealed final {
    std::vector<std::pair<K::EntityId, K::EntityId>> items;
    [[nodiscard]] bool Has(const K::EntityId root, const K::EntityId item) const {
        return std::binary_search(items.begin(), items.end(), std::pair{root, item});
    }
    void Add(const K::EntityId root, const K::EntityId item) {
        const std::pair entry{root, item};
        const auto at = std::lower_bound(items.begin(), items.end(), entry);
        if (at == items.end() || *at != entry) items.insert(at, entry);
    }
    friend bool operator==(const Revealed&, const Revealed&) = default;
};
void HashValue(K::Hasher& h, const Revealed& v);

// Whether an entity is a holder a player searches: an item lying on the ground whose definition is a container.
using SearchGroundQuery = K::Query<K::Read<Item>, K::Read<OnGround>>;
[[nodiscard]] inline bool Searched(const GameRules& rules, const SearchGroundQuery& ground, const K::EntityId id) {
    const Item* item = ground.Get<Item>(id);
    return item != nullptr && item->definition < rules.items.size() && !rules.items[item->definition].container.empty();
}

// The items of a holder no player holds (held: HeldEntries of it, its slot list own), in the order a search reveals
// them (sim::SearchOrder::Slots): the item in each place, the places in PlacesInOrder's order -- the holder's own slots,
// then its containers in pre-order.
[[nodiscard]] std::vector<K::EntityId> SearchOrderOf(const GameRules& rules, std::span<const HeldEntry> held,
                                                     std::span<const sim::EquipmentSlot> own);

// The wire forms of the two (sent to the player's own connection only): a Revealed that does not read back sorted and
// without repeats does not read.
[[nodiscard]] GYO::Engine::Net::Codec<Searching> SearchingCodec();
[[nodiscard]] GYO::Engine::Net::Codec<Revealed> RevealedCodec();

// The search's System as an order target, and its registration: Searching and Revealed (decision data, no rollback; the
// Match sends them to the player's own connection) and SearchItems. After every registration of the core.
struct SearchItemsSystem final {
    static constexpr std::string_view kName = "SearchItems";
};
void RegisterSearch(O::WorldSetup& setup);

} // namespace object_fps_pvp::world
