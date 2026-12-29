// The Gateway's screens' common part (ScreenBuilds.hpp): the Frame World's GatewayClient, the player's words for what
// went wrong, and the addresses the Gateway and a room's connect give.

#include "client/ScreenBuilds.hpp"

#include <charconv>
#include <cstdint>
#include <utility>

namespace object_fps_pvp::client {

using present::Tell;
using present::UiLine;

std::optional<GYO::Engine::OS::SocketAddress> ParseMatchAddress(const std::string_view text) {
    const std::size_t colon = text.rfind(':');
    if (colon == std::string_view::npos) return std::nullopt;
    const std::string_view portText = text.substr(colon + 1);
    std::uint16_t port = 0;
    const auto parsed = std::from_chars(portText.data(), portText.data() + portText.size(), port);
    if (parsed.ec != std::errc{} || parsed.ptr != portText.data() + portText.size() || port == 0) return std::nullopt;
    auto address = GYO::Engine::OS::SocketAddress::Parse(text.substr(0, colon), port);
    if (!address) return std::nullopt;
    return *address;
}

std::string GatewayErrorText(const present::UiLines& lines, const GatewayResult& result, const std::string& gateway) {
    const std::string& code = result.errorCode;
    const std::string& detail = result.detail;
    if (code == "no_device") return detail.empty() ? Tell(lines, UiLine::GatewayNoDevice) : Tell(lines, UiLine::GatewayNoDeviceWhy, {{"detail", detail}});
    if (code == "unreachable") return Tell(lines, UiLine::GatewayUnreachable, {{"gateway", gateway}});
    if (code == "timeout") return Tell(lines, UiLine::GatewayTimeout, {{"gateway", gateway}});
    if (code == "room_full") return Tell(lines, UiLine::GatewayRoomFull);
    if (code == "room_started" || code == "room_starting") return Tell(lines, UiLine::GatewayRoomStarted);
    if (code == "room_not_found") return Tell(lines, UiLine::GatewayRoomNotFound);
    if (code == "not_member") return Tell(lines, UiLine::GatewayNotMember);
    if (code == "match_ended") return Tell(lines, UiLine::GatewayMatchEnded);
    if (code == "not_owner") return Tell(lines, UiLine::GatewayNotOwner);
    if (code == "not_all_ready") return Tell(lines, UiLine::GatewayNotAllReady);
    if (code == "no_match_available" || code == "allocation_failed") return Tell(lines, UiLine::GatewayNoMatch);
    if (code == "unknown_map" || code == "unknown_team_rules") return Tell(lines, UiLine::GatewayUnknownChoice);
    if (code.empty()) {
        const std::string status = std::to_string(result.status);
        return detail.empty() ? Tell(lines, UiLine::GatewayHttp, {{"status", status}})
                              : Tell(lines, UiLine::GatewayHttpWhy, {{"status", status}, {"detail", detail}});
    }
    return detail.empty() ? Tell(lines, UiLine::GatewayOther, {{"code", code}}) : Tell(lines, UiLine::GatewayOtherWhy, {{"code", code}, {"detail", detail}});
}

std::string TeamRulesText(const std::vector<TeamRulesChoice>& choices, const std::string_view id) {
    for (const TeamRulesChoice& choice : choices) {
        if (choice.id == id) return choice.name;
    }
    return std::string(id);
}

std::string ExpeditionName(const std::vector<ExpeditionChoice>& expeditions, const std::string_view expedition) {
    return ChoiceOf(expeditions, expedition).name;
}

ExpeditionChoice ChoiceOf(const std::vector<ExpeditionChoice>& expeditions, const std::string_view expedition) {
    for (const ExpeditionChoice& choice : expeditions) {
        if (choice.id == expedition) return choice;
    }
    // (none: a game entered on an arena alone; another: this Client does not have it, nor a name for it)
    return ExpeditionChoice{.id = std::string(expedition)};
}

std::string RoomNumberText(const std::uint64_t room) {
    std::string digits = std::to_string(room);
    if (digits.size() == 6) digits.insert(3, " ");
    return digits;
}

std::string PlayerLabel(const present::UiLines& lines, const std::uint64_t userId, const std::string_view name) {
    return name.empty() ? Tell(lines, UiLine::PlayerUnnamed, {{"id", std::to_string(userId)}}) : std::string(name);
}

std::string DeviceIdPath(const std::string& dataDirectory) {
    return dataDirectory.empty() ? std::string() : dataDirectory + "/device-id";
}

void PlaceGatewayClient(K::World& world, const ClientStart& start, const bool needed) {
    const GatewayClient* now = world.Resource<GatewayClient>();
    if (now != nullptr && (!now->Offline() || !needed)) return;
    if (!needed) {
        // A screen that does not call the Gateway: no device id is read or made for it.
        world.SetResource(GatewayClient(start.gateway, GatewaySignIn{}, "the Gateway is not called in this screen"));
        return;
    }
    std::string error;
    std::string device = LoadDeviceId(DeviceIdPath(start.dataDirectory), error);
    world.SetResource(GatewayClient(start.gateway, GatewaySignIn{std::move(device), start.name}, std::move(error)));
}

std::string WithNote(const present::UiLines& lines, std::string status, const std::string& note) {
    if (note.empty()) return status;
    return status.empty() ? note : Tell(lines, UiLine::StatusNote, {{"status", std::move(status)}, {"note", note}});
}

} // namespace object_fps_pvp::client
