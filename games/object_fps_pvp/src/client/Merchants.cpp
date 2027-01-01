#include "object_fps_pvp/client/Merchants.hpp"

#include "object_fps_pvp/client/CarriedPlacer.hpp"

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

} // namespace object_fps_pvp::client
