// The lobby (Screen::Lobby; assets/object_fps_pvp/ui/pvp_lobby.json, canvas "lobby"; game-flow declaration 3.4): the
// Gateway's open rooms, polled every second; a room is made (team rule and map) or joined, and the room's screen follows. The
// player's record is the local save's (Save.hpp), read once when the lobby is entered (save-loadout declaration 6.7).
//
//   Main/Update  LobbyActions  pvp.prev / pvp.next (the room picked, kept by its id), pvp.team_rules / pvp.map (what a new
//                              room is), pvp.join, pvp.create (asked of the Gateway), pvp.back (the menu)
//                LobbyGateway  the calls: the list, the join or the creation (-> the room's screen)

#include "client/ScreenBuilds.hpp"

#include "object_fps_pvp/client/Save.hpp"

#include "engine/kernel/Kernel.hpp"
#include "engine/ui/UiRoot.hpp"
#include "engine/world_time/TimeTypes.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <utility>

namespace object_fps_pvp::client {

namespace Base = GYO::Engine::Base;
namespace Ui = GYO::Engine::Ui;
namespace WT = GYO::Engine::WorldTime;

namespace {

struct LobbyActionsSystem final {
    static constexpr std::string_view kName = "object_fps_pvp.LobbyActions";
};

constexpr std::int64_t kListEvery = 1'000'000'000;
// The rows the document's list shows (pvp_lobby.json: room_list's max_items).
constexpr std::size_t kRows = 6;

// The lobby's own state.
struct LobbyState final {
    static constexpr bool kInSummary = false;
    std::vector<Room> rooms;
    std::uint64_t picked = 0;  // the room picked, by id (0: none); found again in each new list
    // The new room's team rule (an index into choices.teamRules) and map (an index into choices.expeditions: any team rule
    // plays any of them).
    std::size_t teamRules = 0;
    std::size_t map = 0;
    RoomChoices choices;
    std::optional<std::int64_t> listed;  // when the list was last asked for
    bool asking = false;                 // a join or a creation is going
    std::string gateway;                 // its address, for the player's words
};

// The rows shown, and where the picked room is among them.
std::size_t Shown(const LobbyState& state) { return std::min(state.rooms.size(), kRows); }
std::optional<std::size_t> PickedRow(const LobbyState& state) {
    for (std::size_t i = 0; i < Shown(state); ++i) {
        if (state.rooms[i].id == state.picked) return i;
    }
    return std::nullopt;
}

Ui::UiList RoomRows(const LobbyState& state) {
    Ui::UiList list;
    for (std::size_t i = 0; i < Shown(state); ++i) {
        const Room& room = state.rooms[i];
        Ui::UiListItem item;
        item.fields["line"] = std::string(room.id == state.picked ? "▶ " : "　 ") + "#" + std::to_string(room.id) + "  " + TeamRulesText(state.choices.teamRules, room.teamRules) +
                              "  " + ExpeditionName(state.choices.expeditions, room.map) + "  " + std::to_string(room.players) + "/" + std::to_string(room.capacity);
        list.items.push_back(std::move(item));
    }
    return list;
}

void ShowState(const LobbyState& state, Ui::UiBindings& bindings) {
    bindings.Set("rooms", RoomRows(state));
    bindings.Set("team_rules", "ルール: " + state.choices.teamRules[state.teamRules].name);
    bindings.Set("map", "マップ: " + state.choices.expeditions[state.map].name);
    bindings.Set("empty", std::string(state.rooms.empty() ? "開いている部屋はありません" : ""));
}

std::string RecordText(const Base::Result<PlayerSave, SaveFailure>& read) {
    if (!read) return SaveText(read.error());
    if (read->record.games == 0) return "戦績：まだありません";
    return "戦績：出撃 " + std::to_string(read->record.games) + " 回・死亡 " + std::to_string(read->record.deaths) + " 回";
}

K::SystemResult LobbyActions(K::MessageReader<Ui::UiAction> actions, K::ResMut<LobbyState> state, K::ResMut<GatewayClient> gateway,
                             K::ResMut<ScreenRequest> request, K::Query<K::Write<Ui::UiBindings>> bindings) {
    for (const Ui::UiAction* action : actions.Read()) {
        LobbyState& lobby = *state;
        const std::string& id = action->action;
        if (id == "pvp.back") {
            request->next = ScreenChange{.screen = Screen::Menu};
        } else if (id == "pvp.prev" || id == "pvp.next") {
            const std::size_t count = Shown(lobby);
            if (count > 0) {
                const std::size_t at = PickedRow(lobby).value_or(id == "pvp.next" ? count - 1 : 0);
                lobby.picked = lobby.rooms[(at + (id == "pvp.next" ? 1 : count - 1)) % count].id;
            }
        } else if (id == "pvp.team_rules") {
            lobby.teamRules = (lobby.teamRules + 1) % lobby.choices.teamRules.size();
        } else if (id == "pvp.map") {
            lobby.map = (lobby.map + 1) % lobby.choices.expeditions.size();
        } else if ((id == "pvp.join" || id == "pvp.create") && !lobby.asking) {
            if (id == "pvp.join") {
                if (!PickedRow(lobby)) continue;
                gateway->Ask("enter", JoinRequest(lobby.picked, RandomHex(16)));
            } else {
                gateway->Ask("enter", CreateRoomRequest(lobby.choices.teamRules[lobby.teamRules].id, lobby.choices.expeditions[lobby.map].id, RandomHex(16)));
            }
            lobby.asking = true;
            if (auto root = bindings.GetMut<Ui::UiBindings>(action->root)) root->Set("status", std::string("Gateway に問い合わせています…"));
        }
        if (auto root = bindings.GetMut<Ui::UiBindings>(action->root)) ShowState(lobby, *root);
    }
    return {};
}

K::SystemResult LobbyGateway(K::Res<WT::RealTime> time, K::ResMut<LobbyState> state, K::ResMut<GatewayClient> gateway,
                             K::ResMut<ScreenRequest> request, K::Query<K::Write<Ui::UiBindings>> bindings) {
    const std::int64_t now = time->elapsed;
    LobbyState& lobby = *state;
    if (!gateway.Read().Busy() && (!lobby.listed || now - *lobby.listed >= kListEvery)) {
        gateway->Ask("list", ListRoomsRequest());
        lobby.listed = now;
    }
    const auto result = gateway->Update(now);
    if (!result || request.Read().next) return {};
    // status: what the player asked (or why the lobby came back); notice: the Gateway's state, from the polls. A call
    // another screen asked (the evacuation's leave) ends here without a word.
    std::optional<std::string> status;
    std::optional<std::string> notice;
    if (result->tag == "enter") {
        lobby.asking = false;
        std::string error;
        const auto room = result->Ok() ? ParseRoom(result->body, error) : std::nullopt;
        if (room) {
            request->next = ScreenChange{.screen = Screen::Room, .room = room->id};
            return {};
        }
        status = result->Ok() ? "Gateway の答えを読めません: " + error : GatewayErrorText(*result, lobby.gateway);
    } else if (result->tag == "list") {
        std::string error;
        if (!result->Ok()) {
            notice = GatewayErrorText(*result, lobby.gateway);
        } else if (auto rooms = ParseRooms(result->body, error)) {
            lobby.rooms = std::move(*rooms);
            // The picked room where it is now; the first one when it is gone.
            if (!PickedRow(lobby)) lobby.picked = Shown(lobby) > 0 ? lobby.rooms.front().id : 0;
            notice = std::string();
        } else {
            notice = "Gateway の答えを読めません: " + error;
        }
    }
    for (const K::EntityId id : bindings.Entities()) {
        auto root = bindings.GetMut<Ui::UiBindings>(id);
        ShowState(lobby, *root);
        if (status) root->Set("status", *status);
        if (notice) root->Set("notice", *notice);
    }
    return {};
}

} // namespace

std::string_view LobbyDocument() noexcept { return "object_fps_pvp.ui.lobby"; }

void BuildLobby(O::WorldSetup& setup, const ScreenChange& change, const GatewayContext& context) {
    K::Registrar& r = setup.Registrar();
    r.Resource<LobbyState>({.name = "object_fps_pvp.LobbyState"});
    r.AddSystem<&LobbyActions>(InScreenUpdate(std::string(LobbyActionsSystem::kName)));
    r.AddSystem<&LobbyGateway>(InScreenUpdate("object_fps_pvp.LobbyGateway", {LobbyActionsSystem{}}));
    setup.Prepare([change, context, savePath = SavePath(context.dataDirectory)](K::World& w) -> Base::Result<void, O::OrchestrationError> {
        LobbyState state;
        state.choices = context.choices;
        state.gateway = context.gateway.ToString();
        Ui::UiBindings bindings;
        ShowState(state, bindings);
        bindings.Set("record", RecordText(ReadSave(savePath)));
        bindings.Set("status", change.status.empty() ? std::string("部屋を選ぶか、作ってください") : change.status);
        bindings.Set("notice", "Gateway: " + state.gateway);
        w.SetResource(std::move(state));
        PlaceScreenDocument(w, LobbyDocument(), "lobby", std::move(bindings), {});
        return {};
    });
}

} // namespace object_fps_pvp::client
