#pragma once

// The merchants (merchant declaration 4.2, 4.3): what each merchant says and gives, read by the Client only (a scene's
// merchants kind stands a merchant by its id, world/Fixtures.hpp MerchantStand; the scene does not check the id), and
// what giving does to the player's save: the carried list takes all of an offer or none of it. The stash is the
// player's alone: a merchant neither reads nor writes it.
//
//   merchants/merchants.json           { "version": 1, "merchants": ["outfitter/merchant.json"] }
//   merchants/outfitter/merchant.json  { "version": 1, "id": "outfitter", "name": "商人",
//                                        "greeting": { "line": "outfitter.greeting", "text": "..." },
//                                        "no_room":  { "line": "outfitter.no_room", "text": "..." },
//                                        "offers": [ { "id": "nailer_kit", "name": "...",
//                                                      "items": [ { "item": "nailer_v2", "rounds": 12 }, ... ] } ] }
//
// A line's id is the dialogue's (ink's line:<id> tag): a script that later says the line keeps it. An offered item is
// written as a pickup point's content (world::ReadItemContent): one instance each, its state checked by PlanInstance.

#include "object_fps_pvp/client/Save.hpp"
#include "object_fps_pvp/world/Carried.hpp"
#include "object_fps_pvp/world/Components.hpp"
#include "object_fps_pvp/world/ItemPlans.hpp"
#include "object_fps_pvp/world/ItemTables.hpp"
#include "object_fps_pvp/world/Pickups.hpp"

#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace object_fps_pvp::client {

// A line a merchant says: its id and its words.
struct MerchantLine final {
    std::string line;
    std::string text;
    friend bool operator==(const MerchantLine&, const MerchantLine&) = default;
};

// What a merchant gives at once: its id (one per merchant), the words of its row and the items, in the order they go
// to the player.
struct MerchantOffer final {
    std::string id;
    std::string name;
    std::vector<world::PickupContent> items;
    friend bool operator==(const MerchantOffer&, const MerchantOffer&) = default;
};

// A merchant: its id (a scene's merchant names it), its name (who speaks), what it says on meeting and when what it
// gives does not fit, and its offers. No price: an offer costs nothing and is given again each time it is asked.
struct Merchant final {
    std::string id;
    std::string name;
    MerchantLine greeting;
    MerchantLine noRoom;
    std::vector<MerchantOffer> offers;
    friend bool operator==(const Merchant&, const Merchant&) = default;
};

// The installed merchants, in the list's order.
struct MerchantContent final {
    std::vector<Merchant> merchants;
    // The merchant of this id (nullptr: none).
    [[nodiscard]] const Merchant* Find(std::string_view id) const;
};

// A merchant's file, its items checked against the item tables; nullopt with error naming what is wrong.
[[nodiscard]] std::optional<Merchant> ParseMerchant(std::string_view text, const world::ItemTables& tables, std::string& error);

// The merchants under the content root (merchants/merchants.json and the files it names, relative to it): nullopt
// with error naming the file and what is wrong, or two merchants with one id.
[[nodiscard]] std::optional<MerchantContent> LoadMerchants(const std::string& root, const world::ItemTables& tables, std::string& error);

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
