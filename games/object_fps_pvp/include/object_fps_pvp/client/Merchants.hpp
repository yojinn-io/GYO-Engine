#pragma once

// What a merchant's giving (merchant declaration 4.3; what each has is world/Merchants.hpp's) does to the player's save:
// the carried list takes all of an offer or none of it. The stash is the player's alone: a merchant neither reads nor
// writes it.

#include "object_fps_pvp/client/Save.hpp"
#include "object_fps_pvp/world/Carried.hpp"
#include "object_fps_pvp/world/Components.hpp"
#include "object_fps_pvp/world/ItemPlans.hpp"
#include "object_fps_pvp/world/Merchants.hpp"

#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace object_fps_pvp::client {

using world::Merchant;
using world::MerchantContent;
using world::MerchantLine;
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

// The offer given to the save at path: the save read, its carried list given the offer (GiveOffer) and the save written
// once when it was given, the rest of it as it was. Refused: the file is not written. A save that does not read, or
// whose carried list is a Match's (Unsettled), is not written (its failure); a write that fails, its failure.
[[nodiscard]] GYO::Engine::Base::Result<GiveResult, SaveFailure> GiveOfferToSave(const std::string& path, const world::GameRules& rules,
                                                                                const MerchantOffer& offer);

} // namespace object_fps_pvp::client
