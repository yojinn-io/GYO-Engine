#include "object_fps_pvp/client/Merchants.hpp"

#include "object_fps_pvp/client/CarriedPlacer.hpp"

#include <algorithm>
#include <utility>

namespace object_fps_pvp::client {

namespace PW = object_fps_pvp::world;

GiveResult GiveOffer(const PW::GameRules& rules, const std::span<const PW::CarriedItem> carried, const MerchantOffer& offer) {
    CarriedPlacer placer(rules, carried);
    GiveResult result;
    for (std::size_t index = 0; index < offer.items.size(); ++index) {
        PlacedItem placed = placer.Place(offer.items[index]);
        if (placed.refused || placed.left != 0) return GiveResult{GiveRefusal{index, placed.refused}, {}, {}};
        result.given.push_back(GivenItem{std::move(placed.slots)});
    }
    result.carried = placer.Carried();
    return result;
}

namespace {

std::vector<TakenOffer>::iterator FindTaken(SaveMerchants& merchants, const LimitedTake& take) {
    return std::ranges::find_if(merchants.taken, [&](const TakenOffer& each) { return each.merchant == take.merchant && each.offer == take.offer; });
}

} // namespace

std::uint64_t TripOf(const PlayerSave& save, const std::optional<std::uint32_t> world) {
    const bool counted = world && save.body.match && save.body.match->leg == EntryLeg{*world, true};
    return save.record.games - (counted ? 1 : 0);
}

std::uint32_t TimesTaken(const PlayerSave& save, const LimitedTake& take) {
    if (save.merchants.games != take.trip) return 0;
    for (const TakenOffer& each : save.merchants.taken) {
        if (each.merchant == take.merchant && each.offer == take.offer) return each.count;
    }
    return 0;
}

void CountTake(PlayerSave& save, const LimitedTake& take) {
    if (save.merchants.games != take.trip) save.merchants = {take.trip, {}};
    const auto taken = FindTaken(save.merchants, take);
    if (taken == save.merchants.taken.end()) {
        save.merchants.taken.push_back({take.merchant, take.offer, 1});
    } else {
        ++taken->count;
    }
}

void UncountTake(PlayerSave& save, const LimitedTake& take) {
    if (save.merchants.games != take.trip) return;
    const auto taken = FindTaken(save.merchants, take);
    if (taken == save.merchants.taken.end()) return;
    if (--taken->count == 0) save.merchants.taken.erase(taken);
    if (save.merchants.taken.empty()) save.merchants = {};
}

} // namespace object_fps_pvp::client
