#pragma once

// What a merchant's giving (merchant declaration 4.3; what each has is world/Merchants.hpp's) would make of what the player
// carries: it takes all of an offer or none of it. And how often the player took the offers that may be taken only so often
// (pvp-merchant-rules declaration 3.4).

#include "object_fps_pvp/client/Save.hpp"
#include "object_fps_pvp/world/Carried.hpp"
#include "object_fps_pvp/world/Components.hpp"
#include "object_fps_pvp/world/ItemPlans.hpp"
#include "object_fps_pvp/world/Merchants.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace object_fps_pvp::client {

using world::Merchant;
using world::MerchantContent;
using world::MerchantOffer;

// Where an offered item went: the slots of the carried stacks it was added to, then the slot it took (by name).
struct GivenItem final {
    std::vector<std::string> slots;
    friend bool operator==(const GivenItem&, const GivenItem&) = default;
};

// Why an offer was not given: its first item that does not fit (an index into the offer's items), and why (refusal:
// PlanPickup's; none: part of its stack is left over).
struct GiveRefusal final {
    std::size_t item = 0;
    std::optional<world::PickupRefusal> refusal;
    friend bool operator==(const GiveRefusal&, const GiveRefusal&) = default;
};

// What giving an offer makes of a carried list. Given: carried is the list with every item in it and given says where
// each went, by the offer's order. Refused: nothing is given (carried and given are empty).
struct GiveResult final {
    std::optional<GiveRefusal> refused;
    std::vector<world::CarriedItem> carried;
    std::vector<GivenItem> given;
};

// The offer given to a carried list, its items one by one in their order by the pickup's rule (world::PlanPickup: the
// stacks of the same item first, then the first free slot of its kinds), each seeing the ones before it. All of them
// fit, or none is given. An entry of the list whose item the rules do not know takes its slot (when the slot is the
// character's) and takes no stack; one whose slot the character does not have takes none. The list's entries stay as
// they are but for the stacks added to.
[[nodiscard]] GiveResult GiveOffer(const world::GameRules& rules, std::span<const world::CarriedItem> carried, const MerchantOffer& offer);

// The trip the player is on: how many games its record has, without the one on the leg it stands on (world: the Match
// World's generation; none: a single player's). A Match counts a leg as it is reached, a single player's as it ends: a
// merchant out there has the same trip in both. What was taken is of its trip; on another trip nothing was taken yet.
[[nodiscard]] std::uint64_t TripOf(const PlayerSave& save, std::optional<std::uint32_t> world);

// An offer, of those that may be taken only so often, taken on a trip.
struct LimitedTake final {
    std::string merchant;
    std::string offer;
    std::uint64_t trip = 0;
};
// How often it was taken on that trip.
[[nodiscard]] std::uint32_t TimesTaken(const PlayerSave& save, const LimitedTake& take);
// Taken once more: written before the World is asked, so that a game that stops between has taken it for nothing, not twice.
void CountTake(PlayerSave& save, const LimitedTake& take);
// It was not given after all: once less, when what the save says is still of that trip.
void UncountTake(PlayerSave& save, const LimitedTake& take);

} // namespace object_fps_pvp::client
