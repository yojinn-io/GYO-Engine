// What a merchant has, asks and pays (client/Trade.hpp; pvp-merchant-rules declaration 3.2, 3.6). The numbers are the
// tests' own merchant's and items': the shipped ones are their authors' to change. And the order it is paid in
// (client/TakeOrder.hpp).
#include <doctest/doctest.h>

#include "WorldTestSupport.hpp"

#include "object_fps_pvp/client/TakeOrder.hpp"
#include "object_fps_pvp/client/Trade.hpp"

#include <algorithm>
#include <cstdint>
#include <limits>
#include <optional>
#include <string>
#include <utility>
#include <variant>
#include <vector>

using namespace object_fps_pvp::test;
namespace PC = object_fps_pvp::client;
namespace sim = object_fps_pvp::sim;

namespace {

constexpr K::EntityId kPlayer = 1;

PW::MerchantOffer Offer(const std::string& id, const std::optional<std::uint32_t> chance) {
    PW::MerchantOffer offer;
    offer.id = id;
    offer.chance = chance;
    return offer;
}

// The items the tests play with, by their ids.
struct Items final {
    PW::GameRules rules = PW::GameRulesOf(*ShippedContent(), PW::RuleTables{}, 0);
    std::uint32_t nails = Of("nail_ammo");
    std::uint32_t gun = Of("nailer_v2");
    std::uint32_t pack = Of("pack_basic");
    std::uint32_t given = Of("rifle_ammo");

    std::uint32_t Of(const std::string& id) const { return PW::FindItem(rules, id).value(); }
    // A player's slot by its name, from 1.
    std::uint32_t Slot(const std::string& name) const {
        const auto& slots = rules.characters.Player().equipmentSlots;
        const auto found = std::ranges::find(slots, name, &sim::EquipmentSlot::name);
        REQUIRE(found != slots.end());
        return static_cast<std::uint32_t>(found - slots.begin()) + 1;
    }
    PW::ItemTree Carrying(std::vector<PW::HeldEntry> entries) const {
        return PW::ItemTree(rules, kPlayer, rules.characters.Player().equipmentSlots, 0, std::move(entries));
    }
};

} // namespace

TEST_CASE("client: trade: a merchant's stock: the same for the same game, about as often as the chance says, each offer on its own") {
    PW::Merchant merchant;
    merchant.id = "outfitter";
    merchant.offers = {Offer("always", std::nullopt), Offer("hundred", 100), Offer("thirty", 30), Offer("other", 30)};
    std::size_t thirty = 0;
    std::size_t both = 0;
    constexpr std::uint64_t kGames = 1000;
    for (std::uint64_t game = 0; game < kGames; ++game) {
        const std::vector<std::size_t> there = PC::StockOf(merchant, PC::StockSeedOfTrip(game));
        REQUIRE_MESSAGE(there == PC::StockOf(merchant, PC::StockSeedOfTrip(game)), "[pvp-merchant-stock] asked again");
        REQUIRE_MESSAGE(there.size() >= 2, "[pvp-merchant-stock] what is always there");
        CHECK_MESSAGE((there[0] == 0 && there[1] == 1), "[pvp-merchant-stock] in the merchant's order");
        const bool has = std::ranges::find(there, std::size_t{2}) != there.end();
        const bool hasOther = std::ranges::find(there, std::size_t{3}) != there.end();
        thirty += has ? 1 : 0;
        both += has && hasOther ? 1 : 0;

        // Another offer's chance, and its place, are nothing to it.
        PW::Merchant changed = merchant;
        changed.offers = {Offer("other", 90), Offer("thirty", 30)};
        const std::vector<std::size_t> after = PC::StockOf(changed, PC::StockSeedOfTrip(game));
        CHECK_MESSAGE((std::ranges::find(after, std::size_t{1}) != after.end()) == has, "[pvp-merchant-stock] game " << game);
    }
    CHECK_MESSAGE((thirty >= 250 && thirty <= 350), "[pvp-merchant-stock] 30 in a hundred: " << thirty << " of " << kGames);
    CHECK_MESSAGE((both >= 50 && both <= 130), "[pvp-merchant-stock] two of 30 together, 9 in a hundred: " << both);
}

TEST_CASE("client: trade: a stock's seed: another for each game, World and trip; the same on every machine") {
    CHECK_MESSAGE(PC::StockSeedOfMatch(7, 1) == PC::StockSeedOfMatch(7, 1), "[pvp-merchant-stock] each Client of a game");
    const std::vector<std::uint64_t> seeds{PC::StockSeedOfMatch(7, 1), PC::StockSeedOfMatch(7, 2), PC::StockSeedOfMatch(8, 1), PC::StockSeedOfTrip(7), PC::StockSeedOfTrip(8)};
    for (std::size_t a = 0; a < seeds.size(); ++a) {
        for (std::size_t b = a + 1; b < seeds.size(); ++b) CHECK_MESSAGE(seeds[a] != seeds[b], "[pvp-merchant-stock] " << a << " and " << b);
    }

    // Another program's (the declaration's draw written again in Python), not this one's output.
    CHECK_MESSAGE(PC::StockSeedOfMatch(7, 1) == 0xd270'3974'10fa'941bULL, "[pvp-merchant-stock-fixed] a World's");
    CHECK_MESSAGE(PC::StockSeedOfTrip(7) == 0x2184'fffa'5340'a121ULL, "[pvp-merchant-stock-fixed] a trip's");
    PW::Merchant merchant;
    merchant.id = "outfitter";
    merchant.offers = {Offer("a", 10), Offer("b", 30), Offer("c", 50), Offer("d", 70), Offer("e", 90)};
    using Places = std::vector<std::size_t>;
    CHECK_MESSAGE((PC::StockOf(merchant, 0xd270'3974'10fa'941bULL) == Places{4}), "[pvp-merchant-stock-fixed]");
    CHECK_MESSAGE((PC::StockOf(merchant, 0x757f'e458'f02c'b5b8ULL) == Places{2, 3, 4}), "[pvp-merchant-stock-fixed]");
    CHECK_MESSAGE((PC::StockOf(merchant, 0x0984'3e79'9bb2'8694ULL) == Places{1, 4}), "[pvp-merchant-stock-fixed]");
    CHECK_MESSAGE((PC::StockOf(merchant, 0x2184'fffa'5340'a121ULL) == Places{2, 3}), "[pvp-merchant-stock-fixed]");
}

TEST_CASE("client: trade: what is held to pay with, and why an offer is not to be had") {
    const Items items;
    PW::ItemTree own = items.Carrying({{10, items.Slot("backpack"), PW::Item{items.pack}, std::nullopt, kPlayer},
                                       {11, items.Slot("pocket_1"), PW::Item{items.nails}, 40, kPlayer},
                                       {12, items.Slot("pocket_2"), PW::Item{items.pack}, std::nullopt, kPlayer},
                                       {13, items.Slot("primary"), PW::Item{items.gun}, std::nullopt, kPlayer},
                                       {14, 1, PW::Item{items.nails}, 60, 10},
                                       {15, 2, PW::Item{items.gun}, std::nullopt, 10}});
    const std::vector<const PW::HeldEntry*> nails = PC::PayableOf(own, items.nails);
    REQUIRE_MESSAGE(nails.size() == 2, "[pvp-merchant-pay] which they are");
    CHECK_MESSAGE((std::minmax({nails[0]->id, nails[1]->id}) == std::pair<K::EntityId, K::EntityId>(11, 14)), "[pvp-merchant-pay] which they are");
    CHECK_MESSAGE(PC::HeldOf(own, items.nails) == 100U, "[pvp-merchant-pay] in the slots and in the pack on the back");
    CHECK_MESSAGE(PC::HeldOf(own, items.gun) == 2U, "[pvp-merchant-pay] each that does not stack is one");
    CHECK_MESSAGE(PC::HeldOf(own, items.pack) == 1U, "[pvp-merchant-pay] not a pack with something in it");
    CHECK_MESSAGE(PC::HeldOf(own, items.given) == 0U, "[pvp-merchant-pay]");
    // Put in the pack in the pocket, which is shut there: neither is to be paid with.
    own.Move(11, 12, 1);
    CHECK_MESSAGE((PC::HeldOf(own, items.nails) == 60U && PC::HeldOf(own, items.pack) == 0U), "[pvp-merchant-pay] nor what is in a shut one");

    PW::MerchantOffer offer = Offer("kit", std::nullopt);
    CHECK_MESSAGE(!PC::WhyNotTaken(offer, 1000, own), "[pvp-merchant-refusal] free, any number of times");
    offer.cost = std::vector<PW::ItemPrice>{{items.gun, 2}, {items.nails, 60}};
    CHECK_MESSAGE(!PC::WhyNotTaken(offer, 0, own), "[pvp-merchant-refusal] exactly enough");
    offer.cost->back().count = 61;
    CHECK_MESSAGE(PC::WhyNotTaken(offer, 0, own) == PC::OfferRefusal(PC::CannotPay{1, 60}), "[pvp-merchant-refusal] which part is short, and what is held");
    offer.limit = 2;
    CHECK_MESSAGE(PC::WhyNotTaken(offer, 1, own) == PC::OfferRefusal(PC::CannotPay{1, 60}), "[pvp-merchant-refusal] once more");
    CHECK_MESSAGE(PC::WhyNotTaken(offer, 2, own) == PC::OfferRefusal(PC::LimitReached{}), "[pvp-merchant-refusal] taken as often as it may be comes first");
}

TEST_CASE("client: trade: what a price is paid from: the smallest stacks first; of those as large the last place first, the one in hand last") {
    const Items items;
    using Paid = std::vector<std::pair<K::EntityId, std::uint32_t>>;
    const auto paid = [](const PW::ItemTree& own, const PW::ItemPrice& price, const K::EntityId inHand = 0) {
        Paid parts;
        for (const PC::PaidPart& part : PC::PaidWith(own, price, inHand)) parts.emplace_back(part.from->id, part.count);
        return parts;
    };
    // 1000, 300 and 50 held, 200 to pay: 1000 and 150 are left. The largest is in the pack: how many comes before where.
    const PW::ItemTree coins = items.Carrying({{10, items.Slot("backpack"), PW::Item{items.pack}, std::nullopt, kPlayer},
                                               {11, items.Slot("pocket_1"), PW::Item{items.nails}, 50, kPlayer},
                                               {12, items.Slot("pocket_2"), PW::Item{items.nails}, 300, kPlayer},
                                               {13, 1, PW::Item{items.nails}, 1000, 10}});
    CHECK_MESSAGE((paid(coins, {items.nails, 200}) == Paid{{11, 50}, {12, 150}}), "[pvp-merchant-pay-order] the smallest first");
    CHECK_MESSAGE((paid(coins, {items.nails, 50}) == Paid{{11, 50}}), "[pvp-merchant-pay-order] nothing of the next once it is paid");
    CHECK_MESSAGE((paid(coins, {items.nails, 1350}) == Paid{{11, 50}, {12, 300}, {13, 1000}}), "[pvp-merchant-pay-order] all there is");

    const PW::ItemTree same = items.Carrying({{10, items.Slot("backpack"), PW::Item{items.pack}, std::nullopt, kPlayer},
                                              {11, items.Slot("pocket_1"), PW::Item{items.nails}, 60, kPlayer},
                                              {12, items.Slot("pocket_6"), PW::Item{items.nails}, 60, kPlayer},
                                              {13, 1, PW::Item{items.nails}, 60, 10},
                                              {14, 2, PW::Item{items.nails}, 60, 10},
                                              {15, items.Slot("primary"), PW::Item{items.gun}, std::nullopt, kPlayer},
                                              {16, items.Slot("secondary"), PW::Item{items.gun}, std::nullopt, kPlayer},
                                              {17, 3, PW::Item{items.gun}, std::nullopt, 10}});
    CHECK_MESSAGE((paid(same, {items.nails, 200}) == Paid{{14, 60}, {13, 60}, {12, 60}, {11, 20}}), "[pvp-merchant-pay-order] as large: the pack's first, the last place first");
    CHECK_MESSAGE((paid(same, {items.gun, 3}) == Paid{{17, 1}, {16, 1}, {15, 1}}), "[pvp-merchant-pay-order] what does not stack");
    CHECK_MESSAGE((paid(same, {items.gun, 3}, 16) == Paid{{17, 1}, {15, 1}, {16, 1}}), "[pvp-merchant-pay-order] the one in hand last");
}

TEST_CASE("client: take order: the smallest first, of those as large the last place first, the one in hand after them; fewer than wanted: all there are") {
    using Taken = std::vector<PC::TakenFrom>;
    const std::vector<PC::TakePlace> places{{60}, {0}, {45}, {60, true}, {60}};
    CHECK_MESSAGE((PC::TakeInOrder(places, 60) == Taken{{2, 45}, {4, 15}}), "[pvp-take-order]");
    CHECK_MESSAGE((PC::TakeInOrder(places, 225) == Taken{{2, 45}, {4, 60}, {0, 60}, {3, 60}}), "[pvp-take-order] all of them, nothing of the empty place");
    CHECK_MESSAGE((PC::TakeInOrder(places, 1000) == Taken{{2, 45}, {4, 60}, {0, 60}, {3, 60}}), "[pvp-take-order] fewer than wanted: the caller sees by the sum");
    CHECK_MESSAGE((PC::TakeInOrder(places, 0).empty() && PC::TakeInOrder({}, 5).empty()), "[pvp-take-order] nothing");
}

TEST_CASE("client: trade: what a merchant pays: the value at its rate, all together rounded down once; what it does not buy") {
    Items items;
    items.rules.items[items.nails].value = 1;
    items.rules.items[items.gun].value = 100;
    items.rules.items[items.pack].value = 100;
    items.rules.items[items.given].value = 1;
    PW::Merchant merchant;
    const auto price = [&](const std::uint32_t definition, const std::uint32_t count = 1, const bool empty = true) {
        return PC::SalePrice(merchant, items.rules.items, {definition, count, empty});
    };
    const auto refused = [](const PC::SaleAnswer& answer, const PC::SaleRefusal why) { return answer == PC::SaleAnswer(why); };
    const auto pays = [](const PC::SaleAnswer& answer, const std::uint64_t much) { return answer == PC::SaleAnswer(much); };
    CHECK_MESSAGE(refused(price(items.gun), PC::SaleRefusal::NotBought), "[pvp-merchant-sale] it buys nothing");

    merchant.buys = PW::MerchantBuys{50, items.given, {}, std::vector<PW::ItemRate>{{items.gun, 20}, {items.pack, 0}}};
    CHECK_MESSAGE(pays(price(items.nails, 45), 22U), "[pvp-merchant-sale] 45 at half of 1: rounded down once, not for each");
    CHECK_MESSAGE(pays(price(items.gun), 20U), "[pvp-merchant-sale] at its own rate");
    CHECK_MESSAGE(refused(price(items.pack), PC::SaleRefusal::NotBought), "[pvp-merchant-sale] a rate of 0");
    CHECK_MESSAGE(refused(price(items.given, 60), PC::SaleRefusal::IsGiven), "[pvp-merchant-sale] what it gives itself, whatever that is worth");
    CHECK_MESSAGE(refused(price(items.nails, 1), PC::SaleRefusal::TooLittle), "[pvp-merchant-sale] less than one");
    CHECK_MESSAGE(refused(price(static_cast<std::uint32_t>(items.rules.items.size())), PC::SaleRefusal::NotBought), "[pvp-merchant-sale] an item the rules do not know");
    merchant.buys->other.reset();
    CHECK_MESSAGE(pays(price(items.pack), 50U), "[pvp-merchant-sale]");
    CHECK_MESSAGE(refused(price(items.pack, 1, false), PC::SaleRefusal::NotEmpty), "[pvp-merchant-sale] with something in it");
    items.rules.items[items.pack].value.reset();
    CHECK_MESSAGE(refused(price(items.pack), PC::SaleRefusal::NoValue), "[pvp-merchant-sale] no value");

    // Given another item, as many as come to the same: by its value, and rounded down once with the rest.
    items.rules.items[items.given].value = 3;
    CHECK_MESSAGE(pays(price(items.nails, 45), 7U), "[pvp-merchant-sale] 45 at half of 1 in items of 3 each");
    CHECK_MESSAGE(refused(price(items.nails, 5), PC::SaleRefusal::TooLittle), "[pvp-merchant-sale] not one of 3");
    items.rules.items[items.given].value = 1;

    // The most there can be.
    items.rules.items[items.nails].value = sim::kMostItemValue;
    merchant.buys->rate = 100;
    CHECK_MESSAGE(pays(price(items.nails, std::numeric_limits<std::uint32_t>::max()), 4'294'967'295'000'000ULL), "[pvp-merchant-sale] does not wrap");
}

TEST_CASE("client: trade: what an offer asks of the World: of each stack how many, all of it too; of a gun the gun; what it gives") {
    const Items items;
    PW::MerchantOffer offer = Offer("deal", std::nullopt);
    offer.cost = std::vector<PW::ItemPrice>{{items.nails, 50}, {items.gun, 1}};
    offer.items = {{items.given, 0, 10}};
    const PW::ItemTree own = items.Carrying({{11, items.Slot("pocket_1"), {items.nails}, 30, kPlayer},
                                             {12, items.Slot("pocket_2"), {items.nails}, 60, kPlayer},
                                             {13, items.Slot("primary"), {items.gun}, std::nullopt, kPlayer}});
    const PC::OfferTrade trade = PC::TradeOf(offer, own, 0);
    CHECK_MESSAGE((trade.parts == std::vector<PW::ItemPart>{{11, 30}, {12, 20}, {13, 0}}), "[pvp-trade-whole]");
    CHECK_MESSAGE((trade.items == std::vector<PW::CarriedItem>{{"rifle_ammo", "", 0, 10}}), "[pvp-trade-whole]");
    offer.cost.reset();
    CHECK_MESSAGE(PC::TradeOf(offer, own, 0).parts.empty(), "[pvp-trade-whole] free");
}

TEST_CASE("client: trade: what is given in stacks: full ones, then the rest; more than the places hold is not made") {
    using Stacks = std::vector<std::uint32_t>;
    CHECK_MESSAGE((PC::StacksOf(270, 1000, 24) == Stacks{270}), "[pvp-merchant-stacks]");
    CHECK_MESSAGE((PC::StacksOf(2500, 1000, 3) == Stacks{1000, 1000, 500}), "[pvp-merchant-stacks]");
    CHECK_MESSAGE((PC::StacksOf(2000, 1000, 2) == Stacks{1000, 1000}), "[pvp-merchant-stacks] no empty one behind full ones");
    CHECK_MESSAGE(!PC::StacksOf(2001, 1000, 2).has_value(), "[pvp-merchant-stacks] one more than fits");
    CHECK_MESSAGE(!PC::StacksOf(4'294'967'295'000'000ULL, 1, 24).has_value(), "[pvp-merchant-stacks] the most there can be");
}
