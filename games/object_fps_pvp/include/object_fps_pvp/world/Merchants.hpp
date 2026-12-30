#pragma once

// The merchants (merchant declaration 4.2): what each merchant says and gives. A scene's merchants kind stands a merchant
// by its id (Fixtures.hpp MerchantStand; the scene does not check the id). The game's Client alone loads them; what giving
// does is client/Merchants.hpp's.
//
//   merchants/merchants.json           { "version": 1, "merchants": ["outfitter/merchant.json"] }
//   merchants/outfitter/merchant.json  { "version": 1, "id": "outfitter", "name": "商人",
//                                        "greeting": { "line": "outfitter.greeting", "text": "..." },
//                                        "no_room":  { "line": "outfitter.no_room", "text": "..." },
//                                        "offers": [ { "id": "nailer_kit", "name": "...", "chance": 30, "limit": 1,
//                                                      "items": [ { "item": "nailer_v2", "rounds": 12 }, ... ],
//                                                      "cost": [ { "item": "cash", "count": 500 } ] } ],
//                                        "buys": { "rate": 50, "gives": "cash",
//                                                  "line": { "line": "outfitter.buys", "text": "..." },
//                                                  "other": [ { "item": "nailer_v2", "rate": 20 } ] } }
//
// chance, limit, cost and buys may each be left out (pvp-merchant-rules declaration 3.1): the offer is always there,
// taken any number of times, free; the merchant buys nothing.
//
// A line's id is the dialogue's (ink's line:<id> tag): a script that later says the line keeps it. An offered item is
// written as a pickup point's content: one instance each, its state checked by PlanInstance.

#include "object_fps_pvp/sim/ItemDefinition.hpp"
#include "object_fps_pvp/world/ItemTables.hpp"
#include "object_fps_pvp/world/Pickups.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace object_fps_pvp::world {

struct GameContent;

// A line a merchant says: its id and its words.
struct MerchantLine final {
    std::string line;
    std::string text;
    friend bool operator==(const MerchantLine&, const MerchantLine&) = default;
};

// So many of one item, as a price says it: any number, whatever a stack of it holds (a weapon's: how many).
struct ItemPrice final {
    std::uint32_t definition = 0;
    std::uint32_t count = 0;
    friend bool operator==(const ItemPrice&, const ItemPrice&) = default;
};

// What a merchant gives at once: its id (one per merchant), the words of its row and the items, in the order they go
// to the player.
struct MerchantOffer final {
    std::string id;
    std::string name;
    std::vector<PickupContent> items;
    // The chance in a hundred that it is there in a game (none: always).
    std::optional<std::uint32_t> chance{};
    // How many times one player may take it until it plays a game (none: any number).
    std::optional<std::uint32_t> limit{};
    // What the player hands over for it, all of them (none: it is free); no item twice.
    std::optional<std::vector<ItemPrice>> cost{};
    friend bool operator==(const MerchantOffer&, const MerchantOffer&) = default;
};

// All of a hundred: a chance that always comes, a rate of the whole value.
inline constexpr std::uint32_t kWholePercent = 100;

// What a merchant pays for one kind of item: so many hundredths of its value (0: it does not buy it).
struct ItemRate final {
    std::uint32_t definition = 0;
    std::uint32_t rate = 0;
    friend bool operator==(const ItemRate&, const ItemRate&) = default;
};

// What a merchant buys for: so many hundredths of an item's value (sim::ItemDefinition::value), other for the items it
// pays another rate for (no item twice); and what it says there.
struct MerchantBuys final {
    std::uint32_t rate = 0;
    // The item it gives for them, one that stacks and has a value: as many as come to what it pays. That it is what players
    // call money is nothing the game knows: a trade is items for items.
    std::uint32_t gives = 0;
    sim::ItemLine line;
    std::optional<std::vector<ItemRate>> other{};
    friend bool operator==(const MerchantBuys&, const MerchantBuys&) = default;
};

// A merchant: its id (a scene's merchant names it), its name (who speaks), what it says on meeting and when what it
// gives does not fit, and its offers.
struct Merchant final {
    std::string id;
    std::string name;
    MerchantLine greeting;
    MerchantLine noRoom;
    std::vector<MerchantOffer> offers;
    // None: it buys nothing.
    std::optional<MerchantBuys> buys{};
    friend bool operator==(const Merchant&, const Merchant&) = default;
};

// The installed merchants, in the list's order.
struct MerchantContent final {
    std::vector<Merchant> merchants;
    // The merchant of this id (nullptr: none).
    [[nodiscard]] const Merchant* Find(std::string_view id) const;
};

// A merchant's file, its items checked against the item tables; nullopt with error naming what is wrong.
[[nodiscard]] std::optional<Merchant> ParseMerchant(std::string_view text, const ItemTables& tables, std::string& error);

// The merchants under the content root (merchants/merchants.json and the files it names, relative to it): nullopt
// with error naming the file and what is wrong; also two merchants with one id, and a line id whose text is another one
// in the game's content (an effect, an item) or in another merchant.
[[nodiscard]] std::optional<MerchantContent> LoadMerchants(const std::string& root, const GameContent& content, std::string& error);

} // namespace object_fps_pvp::world
