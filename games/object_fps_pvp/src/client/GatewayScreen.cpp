// The Gateway's screens' common part (ScreenBuilds.hpp): the Frame World's GatewayClient, the player's words for what
// went wrong, and the addresses the Gateway and a room's connect give.

#include "client/ScreenBuilds.hpp"

#include <charconv>
#include <cstdint>
#include <utility>

namespace object_fps_pvp::client {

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

std::string GatewayErrorText(const GatewayResult& result, const std::string& gateway) {
    const std::string& code = result.errorCode;
    if (code == "no_device") return "この端末の ID を用意できません" + (result.detail.empty() ? std::string() : "（" + result.detail + "）");
    if (code == "unreachable") return "Gateway（" + gateway + "）に接続できません";
    if (code == "timeout") return "Gateway（" + gateway + "）から応答がありません";
    if (code == "room_full") return "部屋が満員です";
    if (code == "room_started" || code == "room_starting") return "その部屋はもう始まっています";
    if (code == "room_not_found") return "部屋がありません";
    if (code == "not_member") return "この部屋のメンバーではありません";
    if (code == "match_ended") return "対戦は終わりました";
    if (code == "not_owner") return "開始できるのは部屋主だけです";
    if (code == "not_all_ready") return "全員の準備がまだです";
    if (code == "no_match_available" || code == "allocation_failed") return "対戦を始められませんでした。もう一度開始してください";
    if (code == "unknown_map" || code == "unknown_mode") return "Gateway がこのマップかモードを知りません";
    if (code.empty()) return "Gateway が答えられませんでした（HTTP " + std::to_string(result.status) + "）" + (result.detail.empty() ? "" : ": " + result.detail);
    return "Gateway: " + code + (result.detail.empty() ? "" : "（" + result.detail + "）");
}

std::string ModeText(const std::vector<ModeChoice>& modes, const std::string_view mode) {
    for (const ModeChoice& choice : modes) {
        if (choice.id == mode) return choice.name;
    }
    return std::string(mode);
}

namespace {

const ExpeditionChoice* FindChoice(const std::vector<ModeChoice>& modes, const std::string_view mode, const std::string_view expedition) {
    for (const ModeChoice& choice : modes) {
        if (choice.id != mode) continue;
        for (const ExpeditionChoice& offered : choice.expeditions) {
            if (offered.id == expedition) return &offered;
        }
    }
    return nullptr;
}

} // namespace

std::string ExpeditionName(const std::vector<ModeChoice>& modes, const std::string_view expedition) {
    for (const ModeChoice& choice : modes) {
        for (const ExpeditionChoice& offered : choice.expeditions) {
            if (offered.id == expedition) return offered.name;
        }
    }
    return std::string(expedition);
}

ExpeditionChoice ChoiceOf(const std::vector<ModeChoice>& modes, const std::string_view mode, const std::string_view expedition) {
    if (const ExpeditionChoice* offered = FindChoice(modes, mode, expedition)) return *offered;
    return ExpeditionChoice{std::string(expedition), std::string(expedition), {}, std::string(mode)};
}

std::string PlayerLabel(const std::uint64_t userId, const std::string_view name) {
    return name.empty() ? "Player " + std::to_string(userId) : std::string(name);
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

} // namespace object_fps_pvp::client
