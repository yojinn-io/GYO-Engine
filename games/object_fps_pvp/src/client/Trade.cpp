#include "object_fps_pvp/client/Trade.hpp"

#include "object_fps_pvp/client/TakeOrder.hpp"
#include "object_fps_pvp/sim/SplitMix64.hpp"
#include "object_fps_pvp/world/ContentHash.hpp"

#include "engine/base/Assert.hpp"

#include <algorithm>
#include <limits>
#include <string>
#include <utility>

namespace object_fps_pvp::client {

namespace PW = object_fps_pvp::world;

namespace {

constexpr std::uint64_t kWhole = PW::kWholePercent;

// A sale of the most there may be of the most valuable item stays within 64 bits.
static_assert(std::uint64_t{sim::kMostItemValue} * std::numeric_limits<std::uint32_t>::max() <= std::numeric_limits<std::uint64_t>::max() / kWhole);

bool IsThere(const PW::Merchant& merchant, const PW::MerchantOffer& offer, const std::uint64_t seed) {
    if (!offer.chance) return true;
    GYO::Kernel::Hasher h;
    HashValue(h, std::string("gyo.object_fps_pvp.merchant_stock/1"));
    HashValue(h, seed);
    HashValue(h, merchant.id);
    HashValue(h, offer.id);
    std::uint64_t state = PW::Digest64(h);
    return sim::NextRandom(state) % kWhole < *offer.chance;
}

std::uint32_t RateOf(const PW::MerchantBuys& buys, const std::uint32_t definition) {
    if (buys.other) {
        const auto own = std::ranges::find(*buys.other, definition, &PW::ItemRate::definition);
        if (own != buys.other->end()) return own->rate;
    }
    return buys.rate;
}

} // namespace

std::uint64_t StockSeedOfMatch(const std::uint64_t matchId, const std::uint64_t generation) {
    GYO::Kernel::Hasher h;
    HashValue(h, std::string("gyo.object_fps_pvp.merchant_stock.match/1"));
    HashValue(h, matchId);
    HashValue(h, generation);
    return PW::Digest64(h);
}

std::uint64_t StockSeedOfTrip(const std::uint64_t games) {
    GYO::Kernel::Hasher h;
    HashValue(h, std::string("gyo.object_fps_pvp.merchant_stock.trip/1"));
    HashValue(h, games);
    return PW::Digest64(h);
}

std::vector<std::size_t> StockOf(const PW::Merchant& merchant, const std::uint64_t seed) {
    std::vector<std::size_t> there;
    for (std::size_t index = 0; index < merchant.offers.size(); ++index) {
        if (IsThere(merchant, merchant.offers[index], seed)) there.push_back(index);
    }
    return there;
}

std::vector<const PW::HeldEntry*> PayableOf(const PW::ItemTree& own, const std::uint32_t definition) {
    std::vector<const PW::HeldEntry*> payable = own.InPlaceOrder();
    std::erase_if(payable, [&](const PW::HeldEntry* entry) { return entry->item.definition != definition || own.HeightOf(entry->id) != 1; });
    return payable;
}

std::uint64_t HeldOf(const PW::ItemTree& own, const std::uint32_t definition) {
    std::uint64_t held = 0;
    for (const PW::HeldEntry* entry : PayableOf(own, definition)) held += entry->count.value_or(1);
    return held;
}

std::vector<PaidPart> PaidWith(const PW::ItemTree& own, const PW::ItemPrice& price, const GYO::Kernel::EntityId inHand) {
    const std::vector<const PW::HeldEntry*> payable = PayableOf(own, price.definition);
    std::vector<TakePlace> places;
    for (const PW::HeldEntry* entry : payable) places.push_back({entry->count.value_or(1), entry->id == inHand});
    std::vector<PaidPart> paid;
    std::uint32_t left = price.count;
    for (const TakenFrom& taken : TakeInOrder(places, price.count)) {
        paid.push_back({payable[taken.place], taken.pieces});
        left -= taken.pieces;
    }
    GYO_ASSERT(left == 0 && "a price is paid once enough is held: WhyNotTaken says so first");
    return paid;
}

OfferTrade TradeOf(const PW::MerchantOffer& offer, const PW::ItemTree& own, const GYO::Kernel::EntityId inHand) {
    OfferTrade trade;
    for (const PW::ItemPrice& price : offer.cost.value_or(std::vector<PW::ItemPrice>{})) {
        for (const PaidPart& paid : PaidWith(own, price, inHand)) trade.parts.push_back({paid.from->id, paid.from->count ? paid.count : 0});
    }
    for (const PW::PickupContent& item : offer.items) trade.items.push_back({own.Rules().items[item.definition].id, {}, item.rounds, item.count});
    return trade;
}

bool AtLimit(const PW::MerchantOffer& offer, const std::uint32_t taken) noexcept { return offer.limit && taken >= *offer.limit; }

std::optional<OfferRefusal> WhyNotTaken(const PW::MerchantOffer& offer, const std::uint32_t taken, const PW::ItemTree& own) {
    if (AtLimit(offer, taken)) return LimitReached{};
    if (!offer.cost) return std::nullopt;
    for (std::size_t part = 0; part < offer.cost->size(); ++part) {
        const std::uint64_t held = HeldOf(own, (*offer.cost)[part].definition);
        if (held < (*offer.cost)[part].count) return CannotPay{part, held};
    }
    return std::nullopt;
}

SaleAnswer SalePrice(const PW::Merchant& merchant, const std::span<const sim::ItemDefinition> items, const ForSale& sold) {
    if (!merchant.buys) return SaleRefusal::NotBought;
    const std::uint32_t rate = RateOf(*merchant.buys, sold.definition);
    // An item the rules do not know, as a save may name.
    if (rate == 0 || sold.definition >= items.size()) return SaleRefusal::NotBought;
    if (merchant.buys->gives == sold.definition) return SaleRefusal::IsGiven;
    const std::optional<std::uint32_t> value = items[sold.definition].value;
    if (!value) return SaleRefusal::NoValue;
    if (!sold.empty) return SaleRefusal::NotEmpty;
    const std::optional<std::uint32_t> given = items[merchant.buys->gives].value;
    GYO_ASSERT(given && "what a merchant gives has a value: its file is refused otherwise");
    const std::uint64_t price = std::uint64_t{*value} * sold.count * rate / (kWhole * *given);
    if (price == 0) return SaleRefusal::TooLittle;
    return price;
}

std::optional<std::vector<std::uint32_t>> StacksOf(const std::uint64_t amount, const std::uint32_t stack, const std::size_t places) {
    GYO_ASSERT(stack > 0 && "an item that stacks holds one or more");
    const std::uint64_t full = amount / stack;
    const auto rest = static_cast<std::uint32_t>(amount % stack);
    if (full + (rest > 0 ? 1U : 0U) > places) return std::nullopt;
    std::vector<std::uint32_t> stacks(static_cast<std::size_t>(full), stack);
    if (rest > 0) stacks.push_back(rest);
    return stacks;
}

} // namespace object_fps_pvp::client
