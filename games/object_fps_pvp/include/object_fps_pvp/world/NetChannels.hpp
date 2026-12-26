#pragma once

// The game's net channels (the net Module's product channels, NetProductOptions::channels): the Match and the Client
// list the same ones in the same order (the protocol hash compares them). Each message goes on one; messages on one
// channel keep their order, messages on two do not wait for each other.
//
//   kMatchFlowChannel     HandInCarried, CarriedReceived, CarriedOut, LeaveMatch, LeftMatch, WearCarried (CarriedWire.hpp),
//                         WorldLeg (PvpWorld.hpp; connection-scoped): a hand-in is read before a later leave of the same
//                         Client.
//   kItemRequestsChannel  ItemRequest, ItemRequestResult (ItemRequests.hpp): a lost piece of the flow above does
//                         not hold them, nor they it. A leave may be read before an earlier item request; the request
//                         then finds no player and is answered so.

#include "engine/net/NetService.hpp"

#include <string_view>
#include <vector>

namespace object_fps_pvp::world {

inline constexpr std::string_view kMatchFlowChannel = "object_fps_pvp.MatchFlow";
inline constexpr std::string_view kItemRequestsChannel = "object_fps_pvp.ItemRequests";

// Both ways, Ordered Reliable.
inline std::vector<GYO::Engine::Net::NetChannel> NetChannels() {
    namespace N = GYO::Engine::Net;
    return {N::NetChannel{std::string(kMatchFlowChannel), N::ChannelKind::OrderedReliable, N::ChannelDirection::Both},
            N::NetChannel{std::string(kItemRequestsChannel), N::ChannelKind::OrderedReliable, N::ChannelDirection::Both}};
}

} // namespace object_fps_pvp::world
