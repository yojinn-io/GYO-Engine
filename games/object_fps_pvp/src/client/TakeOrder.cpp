#include "object_fps_pvp/client/TakeOrder.hpp"

#include <algorithm>
#include <utility>

namespace object_fps_pvp::client {

std::vector<TakenFrom> TakeInOrder(const std::span<const TakePlace> places, const std::uint32_t wanted) {
    std::vector<std::size_t> order;
    for (std::size_t place = places.size(); place > 0; --place) {
        if (places[place - 1].pieces != 0) order.push_back(place - 1);
    }
    std::ranges::stable_sort(order, {}, [&](const std::size_t place) { return std::pair(places[place].pieces, places[place].inHand); });
    std::vector<TakenFrom> taken;
    std::uint32_t left = wanted;
    for (const std::size_t place : order) {
        if (left == 0) break;
        taken.push_back({place, std::min(left, places[place].pieces)});
        left -= taken.back().pieces;
    }
    return taken;
}

} // namespace object_fps_pvp::client
