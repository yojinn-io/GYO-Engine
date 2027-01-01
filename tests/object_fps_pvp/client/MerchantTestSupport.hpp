#pragma once

// A merchant of the tests' own, for what is given and what is shown: the shipped one's offers, prices and words are its
// author's to change, so no test counts on them (only that they read: MerchantTests.cpp).

#include <doctest/doctest.h>

#include "../world/WorldTestSupport.hpp"

#include "object_fps_pvp/client/Merchants.hpp"
#include "object_fps_pvp/world/PvpWorld.hpp"
#include "object_fps_pvp/world/Quests.hpp"

#include <memory>
#include <string>
#include <utility>

namespace object_fps_pvp::test {

// "outfitter" (the merchant the shipped safehouse stands): a kit of the Nailer and two boxes of nails, and a backpack.
inline client::MerchantContent OwnMerchants(const world::ItemTables& tables) {
    std::string error;
    auto merchant = world::ParseMerchant(R"({"version": 1, "id": "outfitter", "name": "店の人",
        "greeting": {"line": "own.greeting", "text": "いらっしゃい。"}, "no_room": {"line": "own.no_room", "text": "もう持てません。"},
        "offers": [{"id": "kit", "name": "Kit", "items": [{"item": "nailer_v2", "rounds": 12}, {"item": "nail_ammo", "count": 60}, {"item": "nail_ammo", "count": 60}]},
                   {"id": "backpack", "name": "Backpack", "items": [{"item": "pack_basic"}]}]})",
                                          tables, error);
    REQUIRE_MESSAGE(merchant.has_value(), error);
    return client::MerchantContent{{std::move(*merchant)}};
}
inline std::shared_ptr<const client::MerchantContent> OwnMerchantsOf(const world::GameContent& game) {
    return std::make_shared<const client::MerchantContent>(OwnMerchants(world::ItemTables{game.weapons, game.items}));
}

// The quests as the Client loads them: their items are ids, so any game's content will do.
inline std::shared_ptr<const world::QuestContent> ShippedQuests() {
    static const auto quests = [] {
        std::string error;
        const auto game = ShippedContent();
        const auto merchants = world::LoadMerchants(PVP_CONTENT_ROOT, *game, error);
        REQUIRE_MESSAGE(merchants.has_value(), error);
        auto loaded = world::LoadQuests(PVP_CONTENT_ROOT, *game, *merchants, error);
        REQUIRE_MESSAGE(loaded.has_value(), error);
        return std::make_shared<const world::QuestContent>(std::move(*loaded));
    }();
    return quests;
}

} // namespace object_fps_pvp::test
