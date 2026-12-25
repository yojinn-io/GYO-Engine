// The single player's room (Screen::SoloRoom; the multiplayer's room document, assets/object_fps_pvp/ui/pvp_room.json,
// canvas "solo_room"; game-flow declaration 3.3): the room as the multiplayer's, with its own buttons (the game starts
// at once: no one else to be ready), the map chosen here among every installed expedition, the solo team rule (the single
// player does not choose it); the save's record (Save.hpp) shown.
//
//   Main/Update  SoloRoomActions  pvp.map (the next installed expedition), pvp.start -> the save read: the game (SoloGame,
//                                 its first leg) entered with its carried list, or, when it does not read, the room stays
//                                 and says why (save-loadout declaration 6.1, 6.2); pvp.back -> the menu

#include "client/ScreenBuilds.hpp"

#include "object_fps_pvp/client/Save.hpp"

#include "engine/kernel/Kernel.hpp"
#include "engine/ui/UiRoot.hpp"

#include <string>
#include <utility>
#include <vector>

namespace object_fps_pvp::client {

namespace Base = GYO::Engine::Base;
namespace Ui = GYO::Engine::Ui;

namespace {

constexpr std::string_view kRoomInvitation = "マップを選んで「開始」を押してください";
// The room's own state: the team rule it plays (the solo one), the installed expeditions (never none), the map chosen
// among them and the save a game is entered from.
struct SoloRoomState final {
    static constexpr bool kInSummary = false;
    TeamRulesChoice teamRules;
    std::vector<ExpeditionChoice> expeditions;
    std::size_t map = 0;
    std::string savePath;
};

std::string MapLine(const SoloRoomState& state) { return "マップ: " + state.expeditions[state.map].name; }

K::SystemResult SoloRoomActions(K::MessageReader<Ui::UiAction> actions, K::ResMut<SoloRoomState> state, K::ResMut<ScreenRequest> request,
                                K::Query<K::Write<Ui::UiBindings>> bindings) {
    for (const Ui::UiAction* action : actions.Read()) {
        SoloRoomState& room = *state;
        if (action->action == "pvp.map") {
            room.map = (room.map + 1) % room.expeditions.size();
            if (auto root = bindings.GetMut<Ui::UiBindings>(action->root)) root->Set("map", MapLine(room));
        } else if (action->action == "pvp.start") {
            const ExpeditionChoice& chosen = room.expeditions[room.map];
            auto game = EnterSoloGame({.screen = Screen::SoloGame, .arena = chosen.arena, .expedition = chosen.id, .stage = chosen.stage},
                                      chosen.soloTakesCarried, room.savePath);
            if (!game) {
                if (auto root = bindings.GetMut<Ui::UiBindings>(action->root)) root->Set("status", SaveText(game.error()));
                continue;
            }
            request->next = std::move(*game);
        } else if (action->action == "pvp.back") {
            request->next = ScreenChange{.screen = Screen::Menu};
        }
    }
    return {};
}

std::string RecordText(const Base::Result<PlayerSave, SaveFailure>& read) {
    if (!read) return SaveText(read.error());
    if (read->record.games == 0) return "記録はまだありません";
    return "出撃 " + std::to_string(read->record.games) + " 回・死亡 " + std::to_string(read->record.deaths) + " 回";
}

} // namespace

bool SoloTakesCarried(const world::GameContent& game, const std::size_t stage) {
    return game.RulesOf(world::WorldEnd::Local, game.rules.solo, stage).tables.entry.Takes();
}

Base::Result<ScreenChange, SaveFailure> EnterSoloGame(ScreenChange game, const bool takesCarried, const std::string& savePath) {
    if (!takesCarried) return game;
    auto save = ReadSave(savePath);
    if (!save) return Base::Err(std::move(save).error());
    if (Unsettled(*save)) return Base::Err(SaveFailure::Make(SaveFailureCode::Unsettled, savePath));
    game.carried = std::move(save->carried);
    return game;
}

std::string_view SoloRoomDocument() noexcept { return "object_fps_pvp.ui.room"; }

void BuildSoloRoom(O::WorldSetup& setup, const ScreenChange& change, const std::string& dataDirectory, const RoomChoices& choices) {
    K::Registrar& r = setup.Registrar();
    r.Resource<SoloRoomState>({.name = "object_fps_pvp.SoloRoomState"});
    r.AddSystem<&SoloRoomActions>(InScreenUpdate("object_fps_pvp.SoloRoomActions"));
    SoloRoomState state{choices.teamRules[choices.soloTeamRules], choices.expeditions, 0, SavePath(dataDirectory)};
    // Back from a game: the expedition it played.
    for (std::size_t i = 0; i < state.expeditions.size(); ++i) {
        if (state.expeditions[i].id == change.expedition) state.map = i;
    }
    setup.Prepare([status = change.status, state](K::World& w) -> Base::Result<void, O::OrchestrationError> {
        Ui::UiBindings bindings;
        bindings.Set("title", std::string("シングルプレイ"));
        Ui::UiList members;
        Ui::UiListItem self;
        self.fields["line"] = std::string("自分");
        members.items.push_back(std::move(self));
        bindings.Set("members", std::move(members));
        bindings.Set("team_rules", "ルール: " + state.teamRules.name);
        bindings.Set("map", MapLine(state));
        bindings.Set("record", RecordText(ReadSave(state.savePath)));
        bindings.Set("status", status.empty() ? std::string(kRoomInvitation) : status);
        w.SetResource(state);
        PlaceScreenDocument(w, SoloRoomDocument(), "solo_room", std::move(bindings), {});
        return {};
    });
}

} // namespace object_fps_pvp::client
