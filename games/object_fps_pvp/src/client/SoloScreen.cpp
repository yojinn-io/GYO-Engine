// The single player's room (Screen::SoloRoom; the multiplayer's room document, assets/object_fps_pvp/ui/pvp_room.json,
// canvas "solo_room"; game-flow declaration 3.3): the room as the multiplayer's, the player alone in it, with its own buttons (the game starts
// at once: no one else to be ready), the map chosen here among every installed expedition, the solo team rule (the single
// player does not choose it); the save's record (Save.hpp) shown.
//
//   Main/Update  SoloRoomActions  pvp.map_next and pvp.map_prev, or the keys right and left (the next installed expedition, the
//                                 one before), pvp.start or the key Space -> the game (SoloGame, its first
//                                 leg) entered from the save (EnterSoloGame), or, when it cannot be, the room stays
//                                 and says why (save-loadout declaration 6.1, 6.2); pvp.back -> the menu

#include "client/ListRows.hpp"
#include "client/RoomChoices.hpp"
#include "client/RoomWords.hpp"
#include "client/ScreenBuilds.hpp"
#include "client/ScreenFigures.hpp"

#include "object_fps_pvp/client/Save.hpp"

#include "engine/input/Input.hpp"
#include "engine/kernel/Kernel.hpp"
#include "engine/ui/UiRoot.hpp"

#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace object_fps_pvp::client {

namespace Base = GYO::Engine::Base;
namespace I = GYO::Engine::Input;
namespace Ui = GYO::Engine::Ui;

namespace {

// Where the player stands.
constexpr FigurePlace kOwnPlace{259.0F, 363.0F, 590.0F};
// The room's own state: the team rule it plays (the solo one), the installed expeditions (never none), the map chosen
// among them and the save a game is entered from.
struct SoloRoomState final {
    static constexpr bool kInSummary = false;
    TeamRulesChoice teamRules;
    std::vector<ExpeditionChoice> expeditions;
    std::size_t map = 0;
    std::string savePath;
    GearText gear;  // what the save's player carries
};

void ShowChosen(const present::UiLines& lines, const SoloRoomState& state, Ui::UiBindings& bindings) {
    ShowMap(lines, state.expeditions[state.map], state.gear, bindings);
    bindings.Set("map", PickedMapText(lines, state.expeditions, state.map));
}

K::SystemResult SoloRoomActions(K::MessageReader<Ui::UiAction> actions, K::Res<I::ButtonInput<I::KeyCode>> keys, K::Res<InterfaceLines> lines,
                                K::ResMut<SoloRoomState> state, K::ResMut<ScreenRequest> request, K::Query<K::Write<Ui::UiBindings>> bindings) {
    // What the player asked this frame, by the page's buttons and the room's own keys.
    std::vector<std::string> asked;
    for (const Ui::UiAction* action : actions.Read()) asked.push_back(action->action);
    if (keys->JustPressed(I::KeyCode::ArrowRight)) asked.emplace_back("pvp.map_next");
    if (keys->JustPressed(I::KeyCode::ArrowLeft)) asked.emplace_back("pvp.map_prev");
    if (keys->JustPressed(I::KeyCode::Space)) asked.emplace_back("pvp.start");
    for (const std::string& ask : asked) {
        SoloRoomState& room = *state;
        if (ask == "pvp.map_next" || ask == "pvp.map_prev") {
            room.map = Turned(room.map, room.expeditions.size(), ask == "pvp.map_next");
            if (auto root = bindings.GetMut<Ui::UiBindings>(kScreenRoot)) ShowChosen(lines->lines, room, *root);
        } else if (ask == "pvp.start") {
            const ExpeditionChoice& chosen = room.expeditions[room.map];
            auto game = EnterSoloGame({.screen = Screen::SoloGame, .arena = chosen.arena, .expedition = chosen.id, .stage = chosen.stage},
                                      chosen.soloEntry, room.savePath);
            if (!game) {
                if (auto root = bindings.GetMut<Ui::UiBindings>(kScreenRoot)) root->Set("status", SaveText(lines->lines, game.error()));
                continue;
            }
            request->next = std::move(*game);
        } else if (ask == "pvp.back") {
            request->next = ScreenChange{.screen = Screen::Menu};
        }
    }
    return {};
}

} // namespace

Base::Result<ScreenChange, SaveFailure> EnterSoloGame(ScreenChange game, const sim::EntryRules& rules, const std::string& savePath) {
    if (!rules.Takes() && !rules.Wears()) return game;
    auto save = AbandonLastMatchInSave(savePath);
    if (!save && (rules.Takes() || save.error().code == SaveFailureCode::WriteFailed)) return Base::Err(std::move(save).error());
    if (rules.Takes()) game.carried = std::move(save->body.items);
    return game;
}

Base::Result<ScreenChange, SaveFailure> EnterSoloLeg(const world::GameContent& game, const world::ExpeditionContent& expedition,
                                                     const std::size_t leg, const std::string& savePath) {
    const world::ExpeditionContent::Leg& played = expedition.legs[leg];
    return EnterSoloGame({.screen = Screen::SoloGame, .arena = game.arenas[played.arena].id, .expedition = expedition.id,
                          .stage = game.rules.stages[played.stage].id, .leg = leg},
                         SoloEntryRules(game, played.stage), savePath);
}

std::string_view SoloRoomDocument() noexcept { return "object_fps_pvp.ui.room"; }

void BuildSoloRoom(O::WorldSetup& setup, const ScreenChange& change, const std::string& dataDirectory, const RoomChoices& choices,
                   const std::shared_ptr<const world::GameContent>& game, const present::UiLines& lines) {
    K::Registrar& r = setup.Registrar();
    r.Resource<SoloRoomState>({.name = "object_fps_pvp.SoloRoomState"});
    r.AddSystem<&SoloRoomActions>(InScreenUpdate("object_fps_pvp.SoloRoomActions"));
    const auto save = ReadSave(SavePath(dataDirectory));
    SoloRoomState state{choices.teamRules[choices.soloTeamRules], choices.expeditions, 0, SavePath(dataDirectory), GearOf(lines, save, *game)};
    // Back from a game: the expedition it played.
    for (std::size_t i = 0; i < state.expeditions.size(); ++i) {
        if (state.expeditions[i].id == change.expedition) state.map = i;
    }
    setup.Prepare([status = change.status, state, record = RecordText(lines, save), lines](K::World& w) -> Base::Result<void, O::OrchestrationError> {
        Ui::UiBindings bindings;
        bindings.Set("team_rules", present::Tell(lines, present::UiLine::RoomRules, {{"rules", state.teamRules.name}}));
        ShowChosen(lines, state, bindings);
        bindings.Set("record", record);
        bindings.Set("status", status.empty() ? present::Tell(lines, present::UiLine::SoloPick) : status);
        w.SetResource(state);
        PlaceScreenDocument(w, SoloRoomDocument(), "solo_room", std::move(bindings), {});
        return {};
    });
    BuildScreenFigures(setup, game->characters.Player(), {kOwnPlace});
}

} // namespace object_fps_pvp::client
