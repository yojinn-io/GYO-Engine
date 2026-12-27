#include "object_fps_pvp/client/Merchants.hpp"

#include "object_fps_pvp/client/CarriedPlacer.hpp"

#include <utility>

namespace object_fps_pvp::client {

namespace Base = GYO::Engine::Base;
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

Base::Result<GiveResult, SaveFailure> GiveOfferToSave(const std::string& path, const PW::GameRules& rules, const MerchantOffer& offer) {
    GiveResult given;
    auto written = RewriteSaveIf(path, [&](PlayerSave& save) {
        given = GiveOffer(rules, save.carried, offer);
        if (given.refused) return false;
        save.carried = given.carried;
        return true;
    });
    if (!written) return Base::Err(std::move(written).error());
    return given;
}

} // namespace object_fps_pvp::client
