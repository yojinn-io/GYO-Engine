#pragma once

// The merchants (merchant declaration 4.2): what each merchant says and gives. A scene's merchants kind stands a merchant
// by its id (Fixtures.hpp MerchantStand; the scene does not check the id). The game's Client alone loads them; what giving
// does is client/Merchants.hpp's.
//
//   merchants/merchants.json           { "version": 1, "merchants": ["outfitter/merchant.json"] }
//   merchants/outfitter/merchant.json  { "version": 1, "id": "outfitter", "name": "商人",
//                                        "greeting": { "line": "outfitter.greeting", "text": "..." },
//                                        "no_room":  { "line": "outfitter.no_room", "text": "..." },
//                                        "offers": [ { "id": "nailer_kit", "name": "...",
//                                                      "items": [ { "item": "nailer_v2", "rounds": 12 }, ... ] } ] }
//
// A line's id is the dialogue's (ink's line:<id> tag): a script that later says the line keeps it. An offered item is
// written as a pickup point's content: one instance each, its state checked by PlanInstance.

#include "object_fps_pvp/world/ItemTables.hpp"
#include "object_fps_pvp/world/Pickups.hpp"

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

// What a merchant gives at once: its id (one per merchant), the words of its row and the items, in the order they go
// to the player.
struct MerchantOffer final {
    std::string id;
    std::string name;
    std::vector<PickupContent> items;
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
[[nodiscard]] std::optional<Merchant> ParseMerchant(std::string_view text, const ItemTables& tables, std::string& error);

// The merchants under the content root (merchants/merchants.json and the files it names, relative to it): nullopt
// with error naming the file and what is wrong; also two merchants with one id, and a line id whose text is another one
// in the game's content (an effect, an item) or in another merchant.
[[nodiscard]] std::optional<MerchantContent> LoadMerchants(const std::string& root, const GameContent& content, std::string& error);

} // namespace object_fps_pvp::world
