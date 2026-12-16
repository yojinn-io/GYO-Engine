// A room of the Gateway (Screen::Room; assets/object_fps_pvp/ui/pvp_room.json, canvas "room"; game-flow declaration
// 3.4): its members and who is ready, polled every 0.75 s. The player gets ready (or not); the owner starts it once
// everyone is. When the room has started and gives this player's connect, the game follows, connected to the Match
// (the token is good for two minutes and comes fresh with each read). A room this player is no longer in (gone, its
// match ended, or left elsewhere) sends it back to the lobby.
//
// While the room starts (start-to-loading declaration 3.2), the room's page gives way to a loading page: the game's
// loading document (assets/object_fps_pvp/ui/pvp_game.json, canvas "starting": its loading without a way out), put
// when the owner presses start with everyone ready, or when a read says the room is starting. It says what is waited
// for. The game follows from it as from the room; a start that found no Match, a refused start, an unreadable connect,
// or reads of the room going wrong for kReadsGiveUp in a row bring the room's page back, with why. A room whose last start
// found no Match says so to every member (its start_error), until the next start.
//
//   Main/Update  RoomActions  pvp.ready (toggles what the player asked last), pvp.start, pvp.leave (-> the lobby once the
//                             Gateway answers)
//                RoomGateway  the calls and their answers (-> the game, the loading page or back, or the lobby)

#include "client/ScreenBuilds.hpp"

#include "object_fps_pvp/data/Hex.hpp"

#include "engine/asset/AssetStore.hpp"
#include "engine/kernel/Kernel.hpp"
#include "engine/transform/Transform.hpp"
#include "engine/ui/UiAsset.hpp"
#include "engine/ui/UiRoot.hpp"
#include "engine/world_asset/AssetRequests.hpp"
#include "engine/world_time/TimeTypes.hpp"

#include <utility>

namespace object_fps_pvp::client {

namespace A = GYO::Engine::Asset;
namespace Base = GYO::Engine::Base;
namespace N = GYO::Engine::Net;
namespace Ui = GYO::Engine::Ui;
namespace WA = GYO::Engine::WorldAsset;
namespace WT = GYO::Engine::WorldTime;

namespace {

struct RoomActionsSystem final {
    static constexpr std::string_view kName = "object_fps_pvp.RoomActions";
};

constexpr std::int64_t kPollEvery = 750'000'000;
// How long the loading page waits on reads of the room that go wrong in a row before it gives the room's page back (a
// Gateway gone: the page has no way out of its own).
constexpr std::int64_t kReadsGiveUp = 30'000'000'000;
constexpr std::string_view kRoomInvitation = "全員が準備したら、部屋主が開始します";

// The loading page's root (the room's is kScreenRoot; one of the two is there at a time).
constexpr K::EntityId kLoadingRoot = 3'000'034;

struct RoomState final {
    static constexpr bool kInSummary = false;
    std::uint64_t id = 0;
    std::optional<Room> room;
    // The readiness the player asked for, until the Gateway answered every ready call (a read of the room asked before
    // them shows the room as it was: it does not count).
    std::optional<bool> asked;
    int readyCalls = 0;  // ready calls asked and not answered
    std::optional<std::int64_t> polled;
    bool leaving = false;
    std::string gateway;
    RoomChoices choices;  // the installed team rules and expeditions (the room's team rule and map are shown by their names)
    // The status line: the newest word -- on the player's last action (a refusal stays to be read: a read that goes
    // well does not clear it), or on a read that went wrong (it takes the line, and goes with the next good read);
    // with neither, the invitation.
    std::optional<std::string> said;
    std::string problem;
    // The loading page: since when it is up (RealTime; none: the room's page), whether this player's start is not
    // answered yet, since when the reads of the room have gone wrong in a row, and why the last one did.
    std::optional<std::int64_t> starting;
    bool startAsked = false;
    std::optional<std::int64_t> failingSince;
    std::string readProblem;
    A::Handle<Ui::UiAsset> roomDocument;
    A::Handle<Ui::UiAsset> loadingDocument;
};

using PageRoots = K::CommandsFor<K::Inserts<Ui::UiRoot, Ui::UiRootState, Ui::UiBindings>, K::Removes<Ui::UiRoot, Ui::UiRootState, Ui::UiBindings>>;

bool ReadyOf(const RoomState& state, const std::uint64_t self) {
    if (state.asked) return *state.asked;
    if (!state.room) return false;
    for (const RoomMember& member : state.room->members) {
        if (member.userId == self) return member.ready;
    }
    return false;
}

// Whether this player owns the room (as far as it is known: before the first read, it may).
bool OwnerOf(const RoomState& state, const std::uint64_t self) { return !state.room || state.room->owner == self; }

// Whether the last read has every member ready (what the Gateway asks of a start).
bool AllReady(const RoomState& state) {
    if (!state.room || state.room->members.empty()) return false;
    for (const RoomMember& member : state.room->members) {
        if (!member.ready) return false;
    }
    return true;
}

// The player's words for a start that found no Match (the room's start_error): the owner may start again, the others
// wait for the owner.
std::string StartFailureText(const std::string& code, const bool owner) {
    const std::string why = code == "no_match_available" ? "対戦サーバーを用意できません"
                            : code == "allocation_failed" ? "対戦サーバーから応答がありません"
                                                          : code;
    return "対戦を始められませんでした（" + why + "）。" + (owner ? "もう一度開始してください" : "部屋主がもう一度開始できます");
}

// The loading page's words: what it waits for (a read gone wrong says why, and that it goes on).
std::string StartingText(const RoomState& state, const std::int64_t now) {
    if (!state.readProblem.empty()) return state.readProblem + "（再試行しています）";
    if (state.startAsked) return "開始しています…";
    const std::int64_t seconds = state.starting ? (now - *state.starting) / 1'000'000'000 : 0;
    return "対戦サーバーを起動しています…（" + std::to_string(seconds) + " 秒）";
}

void PutRoot(PageRoots& roots, const K::EntityId id, A::Handle<Ui::UiAsset> document, std::string canvas, Ui::UiBindings bindings) {
    Ui::UiRoot root;
    root.document = std::move(document);
    root.canvas = std::move(canvas);
    root.camera = kScreenCamera;
    roots.Insert(id, std::move(root));
    roots.Insert(id, Ui::UiRootState{});
    roots.Insert(id, std::move(bindings));
}

void TakeRoot(PageRoots& roots, const K::EntityId id) {
    roots.Remove<Ui::UiRoot>(id);
    roots.Remove<Ui::UiRootState>(id);
    roots.Remove<Ui::UiBindings>(id);
}

void ShowRoom(const RoomState& state, const std::uint64_t self, Ui::UiBindings& bindings) {
    Ui::UiList members;
    if (state.room) {
        bindings.Set("team_rules", "ルール: " + TeamRulesText(state.choices.teamRules, state.room->teamRules));
        bindings.Set("map", "マップ: " + ExpeditionName(state.choices.expeditions, state.room->map));
        for (const RoomMember& member : state.room->members) {
            Ui::UiListItem item;
            item.fields["line"] = PlayerLabel(member.userId, member.name) + (member.userId == state.room->owner ? "（部屋主）" : "") +
                                  (member.userId == self ? "（自分）" : "") + "  " + (member.ready ? "準備完了" : "準備中");
            members.items.push_back(std::move(item));
        }
    }
    bindings.Set("title", "部屋 #" + std::to_string(state.id));
    bindings.Set("members", std::move(members));
    bindings.Set("ready", std::string(ReadyOf(state, self) ? "準備をやめる" : "準備する"));
    // Only the owner starts the room (the Gateway refuses the others: not_owner).
    bindings.Set("start", std::string(OwnerOf(state, self) ? "開始" : "開始（部屋主のみ）"));
    // The status line: the player's last word, else a read gone wrong, else the last start's failure, else the invitation.
    std::string status = std::string(kRoomInvitation);
    if (state.said) {
        status = *state.said;
    } else if (!state.problem.empty()) {
        status = state.problem;
    } else if (state.room && !state.room->startError.empty()) {
        status = StartFailureText(state.room->startError, OwnerOf(state, self));
    }
    bindings.Set("status", std::move(status));
}

Ui::UiBindings RoomBindings(const RoomState& state, const std::uint64_t self) {
    Ui::UiBindings bindings;
    if (!state.room) {
        // (the team rule and the map come with the first read of the room)
        bindings.Set("team_rules", std::string("ルール: —"));
        bindings.Set("map", std::string("マップ: —"));
    }
    ShowRoom(state, self, bindings);
    return bindings;
}

Ui::UiBindings LoadingBindings(const RoomState& state, const std::int64_t now) {
    Ui::UiBindings bindings;
    bindings.Set("loading", StartingText(state, now));
    bindings.Set("progress", 0.0);
    return bindings;
}

// The loading page goes up: the room's page (its buttons too) goes away.
void PutLoadingPage(RoomState& state, PageRoots& roots, const std::int64_t now) {
    state.starting = now;
    state.failingSince.reset();
    state.readProblem.clear();
    // The room's page goes: the loading page has nothing to press, so a start asked once is not asked again.
    TakeRoot(roots, kScreenRoot);
    PutRoot(roots, kLoadingRoot, state.loadingDocument, "starting", LoadingBindings(state, now));
}

// The room's page comes back (why: said by the caller).
void PutRoomPage(RoomState& state, PageRoots& roots, const std::uint64_t self) {
    state.starting.reset();
    state.startAsked = false;
    state.failingSince.reset();
    state.readProblem.clear();
    TakeRoot(roots, kLoadingRoot);
    PutRoot(roots, kScreenRoot, state.roomDocument, "room", RoomBindings(state, self));
}

std::uint64_t SelfOf(const GatewayClient& gateway) { return gateway.Session() ? gateway.Session()->userId : 0; }

K::SystemResult RoomActions(K::Res<WT::RealTime> time, K::MessageReader<Ui::UiAction> actions, K::ResMut<RoomState> state,
                            K::ResMut<GatewayClient> gateway, K::Query<K::Write<Ui::UiBindings>> bindings, PageRoots roots) {
    for (const Ui::UiAction* action : actions.Read()) {
        RoomState& room = *state;
        if (room.leaving) continue;
        if (action->action == "pvp.ready") {
            const bool ready = !ReadyOf(room, SelfOf(*gateway));
            room.asked = ready;
            ++room.readyCalls;
            room.said.reset();
            gateway->Ask("ready", ReadyRequest(room.id, ready, RandomHex(16)));
        } else if (action->action == "pvp.start") {
            if (OwnerOf(room, SelfOf(*gateway))) {
                gateway->Ask("start", StartRequest(room.id, RandomHex(16)));
                room.said.reset();
                if (AllReady(room)) {
                    // The loading page at once, before any answer (a start not ready everywhere waits for its refusal).
                    room.startAsked = true;
                    PutLoadingPage(room, roots, time->elapsed);
                    continue;
                }
                room.said = "開始しています…";
            } else {
                room.said = GatewayErrorText(GatewayResult{"start", 0, {}, "not_owner", {}}, room.gateway);
            }
        } else if (action->action == "pvp.leave") {
            gateway->Ask("leave", LeaveRequest(room.id, RandomHex(16)));
            room.leaving = true;
        }
        if (auto root = bindings.GetMut<Ui::UiBindings>(action->root)) ShowRoom(room, SelfOf(*gateway), *root);
    }
    return {};
}

// One answer of the Gateway, judged: the room's page or the loading page as it says, the game, or the lobby. True when
// the screen changes.
bool Judge(RoomState& room, const GatewayResult& result, const std::uint64_t self, const std::int64_t now, ScreenRequest& request,
           PageRoots& roots) {
    // The last ready call answered (done or refused): the room's own word on the readiness from now on.
    if (result.tag == "ready" && --room.readyCalls == 0) room.asked.reset();
    if (result.tag == "start") room.startAsked = false;
    // A word on the player's action stays; one on a read lasts until the next read.
    const bool action = result.tag == "ready" || result.tag == "start";
    const auto tell = [&](std::string text) {
        if (action) {
            room.said = std::move(text);
        } else {
            room.problem = std::move(text);
            room.said.reset();
        }
    };
    if (!result.Ok()) {
        // This player is no longer in the room (it is gone, its match ended, or it was left elsewhere): the lobby.
        const bool out = result.status == 404 || result.status == 410 || result.errorCode == "not_member";
        if (out) {
            request.next = ScreenChange{.screen = Screen::Lobby, .status = GatewayErrorText(result, room.gateway)};
            return true;
        }
        tell(GatewayErrorText(result, room.gateway));
        if (room.starting) {
            if (result.tag == "start") {
                // The start did not get through: the room's page, with why (a later read that finds the room starting
                // puts the loading page up again).
                PutRoomPage(room, roots, self);
            } else if (!action) {
                // A read gone wrong: the page says why and goes on, until the reads have gone wrong for kReadsGiveUp.
                room.readProblem = room.problem;
                if (!room.failingSince) room.failingSince = now;
                if (now - *room.failingSince >= kReadsGiveUp) PutRoomPage(room, roots, self);
            }
        }
        return false;
    }
    std::string error;
    auto read = ParseRoom(result.body, error);
    if (!read) {
        tell("Gateway の答えを読めません: " + error);
        return false;
    }
    room.room = std::move(*read);
    if (!action) room.problem.clear();
    room.failingSince.reset();
    room.readProblem.clear();
    const std::string& phase = room.room->state;
    // Started, with this player's connect: the game, connected to the Match.
    if (phase == "started" && room.room->connect) {
        const RoomConnect& connect = *room.room->connect;
        const auto server = ParseMatchAddress(connect.server);
        const auto token = data::DecodeHex(connect.token);
        if (server && token) {
            // The room's map is an expedition: the game starts on its first leg with the room's team rule (the Match
            // says what it plays).
            const ExpeditionChoice chosen = ChoiceOf(room.choices.expeditions, room.room->map);
            request.next = ScreenChange{.screen = Screen::MultiGame,
                                        .connect = N::NetConnectTarget{*server, connect.userId, *token},
                                        .room = room.id,
                                        .arena = chosen.arena,
                                        .teamRules = room.room->teamRules,
                                        .expedition = chosen.id,
                                        .stage = chosen.stage};
            return true;
        }
        room.problem = "Gateway の接続先を読めません: " + connect.server;
        room.said.reset();
        if (room.starting) PutRoomPage(room, roots, self);
        return false;
    }
    if (phase == "starting" && !room.starting) {
        PutLoadingPage(room, roots, now);
    } else if (phase == "open" && room.starting && !room.startAsked) {
        // The start found no Match (the room says why: start_error) or never got through: the room's page.
        PutRoomPage(room, roots, self);
    }
    return false;
}

K::SystemResult RoomGateway(K::Res<WT::RealTime> time, K::ResMut<RoomState> state, K::ResMut<GatewayClient> gateway,
                            K::ResMut<ScreenRequest> request, K::Query<K::Write<Ui::UiBindings>> bindings, PageRoots roots) {
    const std::int64_t now = time->elapsed;
    RoomState& room = *state;
    const std::uint64_t self = SelfOf(*gateway);
    if (!gateway.Read().Busy() && !room.leaving && (!room.polled || now - *room.polled >= kPollEvery)) {
        gateway->Ask("room", RoomRequest(room.id));
        room.polled = now;
    }
    const auto result = gateway->Update(now);
    // The loading page's words follow the time (its seconds) as well as the answers.
    if (room.starting) {
        if (auto shown = bindings.GetMut<Ui::UiBindings>(kLoadingRoot)) {
            const std::string text = StartingText(room, now);
            const auto* words = shown->Find("loading");
            if (words == nullptr || std::get<std::string>(*words) != text) shown->Set("loading", text);
        }
    }
    if (!result || request.Read().next) return {};
    if (room.leaving) {
        // Leaving: only the leave's end counts (gone either way: an error says the room is gone already).
        if (result->tag == "leave") request->next = ScreenChange{.screen = Screen::Lobby};
        return {};
    }
    if (Judge(room, *result, self, now, request.Get(), roots) || room.starting) return {};
    if (auto shown = bindings.GetMut<Ui::UiBindings>(kScreenRoot)) ShowRoom(room, self, *shown);
    return {};
}
} // namespace

std::string_view RoomDocument() noexcept { return "object_fps_pvp.ui.room"; }

void BuildRoom(O::WorldSetup& setup, const ScreenChange& change, const GatewayContext& context) {
    K::Registrar& r = setup.Registrar();
    r.Resource<RoomState>({.name = "object_fps_pvp.RoomState"});
    r.AddSystem<&RoomActions>(InScreenUpdate(std::string(RoomActionsSystem::kName)));
    r.AddSystem<&RoomGateway>(InScreenUpdate("object_fps_pvp.RoomGateway", {RoomActionsSystem{}}));
    setup.Prepare([change, context](K::World& w) -> Base::Result<void, O::OrchestrationError> {
        RoomState state;
        state.id = change.room;
        state.gateway = context.gateway.ToString();
        state.choices = context.choices;
        if (!change.status.empty()) state.said = change.status;
        const auto* gateway = w.Resource<GatewayClient>();
        PlaceScreenDocument(w, RoomDocument(), "room", RoomBindings(state, gateway != nullptr ? SelfOf(*gateway) : 0), {});
        if (const auto* document = std::get_if<A::Handle<Ui::UiAsset>>(&w.Get<Ui::UiRoot>(kScreenRoot)->document)) state.roomDocument = *document;
        // The loading page's document, asked for now: the page goes up at once when the room starts.
        state.loadingDocument = w.ResourceMut<WA::AssetRequests>()->Load<Ui::UiAsset>(A::AssetId("object_fps_pvp.ui.game"));
        w.Insert(kLoadingRoot, GYO::Engine::Transform::Transform{});
        w.SetResource(std::move(state));
        return {};
    });
}

} // namespace object_fps_pvp::client
