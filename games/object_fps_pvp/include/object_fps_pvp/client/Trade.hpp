#pragma once

// What a merchant has, asks and pays (pvp-merchant-rules declaration 3.2, 3.6): which of its offers are there in a game,
// why one cannot be taken, what an item sells for. Pure: the page shows by it and a click is decided by it. Each player's
// Client answers for its own player; the ones of a game answer alike without telling each other, as what they are asked by
// (the game, the merchant's file) is the same.

#include "object_fps_pvp/sim/ItemDefinition.hpp"
#include "object_fps_pvp/world/Carried.hpp"
#include "object_fps_pvp/world/ItemOps.hpp"
#include "object_fps_pvp/world/ItemTree.hpp"
#include "object_fps_pvp/world/Merchants.hpp"

#include "engine/kernel/Kernel.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <variant>
#include <vector>

namespace object_fps_pvp::client {

// What a merchant's stock is drawn by: a multiplayer game's World (its Match and which of its Worlds it is), or the trip a
// solo player is on (how many games its save counts). Nothing is kept: the same seed gives the same stock again.
[[nodiscard]] std::uint64_t StockSeedOfMatch(std::uint64_t matchId, std::uint64_t generation);
[[nodiscard]] std::uint64_t StockSeedOfTrip(std::uint64_t games);

// The offers that are there, each its place in the merchant's, in their order. Each is drawn on its own, by its id: another
// one's chance, or its place, does not change it.
[[nodiscard]] std::vector<std::size_t> StockOf(const world::Merchant& merchant, std::uint64_t seed);

// What of an item a player has to pay with, in the tree's order: what lies open in its slots and its worn containers (what
// the page shows), but no container with something in it. They are the tree's, there as long as it does not change.
[[nodiscard]] std::vector<const world::HeldEntry*> PayableOf(const world::ItemTree& own, std::uint32_t definition);
// How many those are together (one that does not stack: 1).
[[nodiscard]] std::uint64_t HeldOf(const world::ItemTree& own, std::uint32_t definition);

// One of those a price is paid from (the tree's, as PayableOf's), and how many of it go.
struct PaidPart final {
    const world::HeldEntry* from = nullptr;
    std::uint32_t count = 0;
};
// What a part of a price takes, of enough held (WhyNotTaken), in TakeInOrder's order: of stacks as large, what is in the pack
// goes before what is on the player. inHand: the item in hand (0: none).
[[nodiscard]] std::vector<PaidPart> PaidWith(const world::ItemTree& own, const world::ItemPrice& price, GYO::Kernel::EntityId inHand);

// What taking an offer asks of the World (AskGive): what its price takes of what the player carries, paid as PaidWith says, and
// what it gives. Of a stack the count is said, all of it too: what joins it meanwhile is not sold with it.
struct OfferTrade final {
    std::vector<world::ItemPart> parts;
    std::vector<world::CarriedItem> items;
};
[[nodiscard]] OfferTrade TradeOf(const world::MerchantOffer& offer, const world::ItemTree& own, GYO::Kernel::EntityId inHand);

// Why an offer cannot be taken, before whether it fits is asked: it was taken as often as it may be, or a part of its price
// (its place in the offer's cost) is not held, and how many are.
struct LimitReached final {
    friend bool operator==(const LimitReached&, const LimitReached&) = default;
};
struct CannotPay final {
    std::size_t part = 0;
    std::uint64_t held = 0;
    friend bool operator==(const CannotPay&, const CannotPay&) = default;
};
using OfferRefusal = std::variant<LimitReached, CannotPay>;
// taken: how many times the player took it on this trip. Whether that is as often as it may be (never, without a limit).
[[nodiscard]] bool AtLimit(const world::MerchantOffer& offer, std::uint32_t taken) noexcept;
[[nodiscard]] std::optional<OfferRefusal> WhyNotTaken(const world::MerchantOffer& offer, std::uint32_t taken, const world::ItemTree& own);

// Why a merchant does not buy, the first that is so:
//   NotBought  it buys nothing, or not this item
//   IsGiven    it is what the merchant gives for the others
//   NoValue    the item has no value
//   NotEmpty   there is something in it
//   TooLittle  it comes to less than one
enum class SaleRefusal : std::uint8_t { NotBought, IsGiven, NoValue, NotEmpty, TooLittle };
// What is sold: so many of an item (one that does not stack: 1). What is in a weapon's magazine goes with it, for nothing.
struct ForSale final {
    std::uint32_t definition = 0;
    std::uint32_t count = 1;
    // Whether nothing is in it: to be said each time, as what is in a container is not to go with it unseen.
    bool empty = false;
};
// How many of what it gives (MerchantBuys::gives) a merchant pays for it all together, or why it does not buy it: the value
// of all of it at the item's rate, by the value of one given, rounded down once.
using SaleAnswer = std::variant<std::uint64_t, SaleRefusal>;
[[nodiscard]] SaleAnswer SalePrice(const world::Merchant& merchant, std::span<const sim::ItemDefinition> items, const ForSale& sold);

// So many of an item as stacks of at most stack each, full ones first. nullopt: more than that many places could ever hold. An
// author's values can come to millions of stacks, so that is asked before any is made.
[[nodiscard]] std::optional<std::vector<std::uint32_t>> StacksOf(std::uint64_t amount, std::uint32_t stack, std::size_t places);

} // namespace object_fps_pvp::client
