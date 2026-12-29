// A room of the Gateway (Screen::Room; assets/object_fps_pvp/ui/pvp_room.json, canvas "room"; game-flow declaration
// 3.4; pvp-lobby-screens declaration 2.3): its members standing side by side (ScreenFigures.hpp), who is ready under each
// name, polled every 0.75 s. The player gets ready (or not); the owner starts it once everyone is. When the room has
// started and gives this player's connect, the game follows, connected to the Match (the token is good for two minutes
// and comes fresh with each read). A room this player is no longer in (gone, its match ended, or left elsewhere) sends it
// back to the lobby.
//
// While the room starts (start-to-loading declaration 3.2), the room's page gives way to a loading page: the game's
// loading document (assets/object_fps_pvp/ui/pvp_game.json, canvas "starting": its loading without a way out), put
// when the owner presses start with everyone ready, or when a read says the room is starting. It says what is waited
// for. The game follows from it as from the room; a start that found no Match, a refused start, an unreadable connect,
// or reads of the room going wrong for kReadsGiveUp in a row bring the room's page back, with why. A room whose last start
// found no Match says so to every member (its start_error), until the next start.
//
//   Main/Update  RoomActions  pvp.ready (toggles what the player asked last), pvp.start (the owner's), pvp.copy (the room's
//                             number), pvp.leave (-> the lobby once the Gateway answers), and the keys Space (the page's
//                             main button: the owner's start, else ready) and C (the copy)
//                RoomGateway  the calls and their answers (-> the game, the loading page or back, or the lobby)
//                StandMembers a figure for each member

#include "client/RoomWords.hpp"
#include "client/ScreenBuilds.hpp"
#include "client/ScreenFigures.hpp"
#include "gyo/GameConfig.hpp"

#include "object_fps_pvp/data/Hex.hpp"

#include "engine/asset/AssetStore.hpp"
#include "engine/base/Log.hpp"
#include "engine/input/Input.hpp"
#include "engine/kernel/Kernel.hpp"
#include "engine/transform/Transform.hpp"
#include "engine/ui/UiAsset.hpp"
#include "engine/ui/UiRoot.hpp"
#include "engine/window/Window.hpp"
#include "engine/world_asset/AssetRequests.hpp"
#include "engine/world_time/TimeTypes.hpp"

#include <algorithm>
#include <array>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace object_fps_pvp::client {

namespace A = GYO::Engine::Asset;
namespace Base = GYO::Engine::Base;
namespace I = GYO::Engine::Input;
namespace N = GYO::Engine::Net;
namespace Ui = GYO::Engine::Ui;
namespace W = GYO::Engine::Window;
namespace WA = GYO::Engine::WorldAsset;
namespace WT = GYO::Engine::WorldTime;

using present::Tell;
using present::UiLine;

namespace {

struct RoomActionsSystem final {
    static constexpr std::string_view kName = "object_fps_pvp.RoomActions";
};
struct RoomGatewaySystem final {
    static constexpr std::string_view kName = "object_fps_pvp.RoomGateway";
};

constexpr std::int64_t kPollEvery = 750'000'000;
// How long the loading page waits on reads of the room that go wrong in a row before it gives the room's page back (a
// Gateway gone: the page has no way out of its own).
constexpr std::int64_t kReadsGiveUp = 30'000'000'000;
// The places a member stands in, from the left (pvp_room.json: the list "members" is the plates under them, each in its
// place's middle, its max_items their number), and which of them each takes: this player the second, in front, then the others as they are listed.
constexpr std::array<FigurePlace, 4> kPlaces{{{-250.0F, 296.0F, 472.0F}, {90.0F, 363.0F, 590.0F}, {430.0F, 296.0F, 472.0F}, {770.0F, 296.0F, 472.0F}}};
constexpr std::size_t kOwnPlace = 1;
constexpr std::array<std::size_t, 3> kOthersPlaces{2, 0, 3};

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
    std::string savePath;
    GearText gear;  // what the save's player carries
    // The status line: the newest word -- on the player's last action (a refusal stays to be read: a read that goes
    // well does not clear it, unless what the room waits for has changed since), or on a read that went wrong (it takes
    // the line, and goes with the next good read); with neither, what the room waits for.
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

bool ReadyOf(const RoomState& state, const std::uint64_t self) {
    if (state.asked) return *state.asked;
    if (!state.room) return false;
    for (const RoomMember& member : state.room->members) {
        if (member.userId == self) return member.ready;
    }
    return false;
}

// Whether this player owns the room (as far as it is known: before the first read, it does not).
bool OwnerOf(const RoomState& state, const std::uint64_t self) { return state.room && state.room->owner == self; }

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
std::string StartFailureText(const present::UiLines& lines, const std::string& code, const bool owner) {
    const std::string why = code == "no_match_available" ? Tell(lines, UiLine::RoomNoServer)
                            : code == "allocation_failed" ? Tell(lines, UiLine::RoomServerFailed)
                                                          : code;
    return Tell(lines, owner ? UiLine::RoomStartFailedOwner : UiLine::RoomStartFailedMember, {{"why", why}});
}

// The loading page's words: what it waits for (a read gone wrong says why, and that it goes on).
std::string StartingText(const present::UiLines& lines, const RoomState& state, const std::int64_t now) {
    if (!state.readProblem.empty()) return Tell(lines, UiLine::RoomRetrying, {{"problem", state.readProblem}});
    if (state.startAsked) return Tell(lines, UiLine::RoomStarting);
    const std::int64_t seconds = state.starting ? (now - *state.starting) / 1'000'000'000 : 0;
    return Tell(lines, UiLine::RoomServerStarting, {{"seconds", std::to_string(seconds)}});
}

// The room's timeline in the log (the loading page's comings and goings, with how long the start took).
void Note(const std::string& text) { Base::Log(Base::LogLevel::Info, GYO_GAME_ID, "room: " + text); }

std::string SinceText(const RoomState& state, const std::int64_t now) {
    return std::to_string(state.starting ? (now - *state.starting) / 1'000'000 : 0) + " ms";
}

// Who stands in each place (none: nobody).
std::array<const RoomMember*, kPlaces.size()> Standing(const RoomState& state, const std::uint64_t self) {
    std::array<const RoomMember*, kPlaces.size()> standing{};
    if (!state.room) return standing;
    std::size_t others = 0;
    for (const RoomMember& member : state.room->members) {
        if (member.userId == self) {
            standing[kOwnPlace] = &member;
        } else if (others < kOthersPlaces.size()) {
            standing[kOthersPlaces[others++]] = &member;
        }
    }
    return standing;
}

// The tag beside a member's name (none: another member, not the owner).
std::string TagText(const present::UiLines& lines, const bool owner, const bool own) {
    if (!owner && !own) return {};
    return Tell(lines, owner && own ? UiLine::RoomTagBoth : owner ? UiLine::RoomTagOwner : UiLine::RoomTagOwn);
}

// The plates over the places, in their order.
Ui::UiList PlatesOf(const present::UiLines& lines, const RoomState& state, const std::uint64_t self) {
    Ui::UiList plates;
    const auto standing = Standing(state, self);
    // Alone, the player sees where the next one comes.
    const bool alone = state.room && state.room->members.size() == 1;
    for (std::size_t place = 0; place < standing.size(); ++place) {
        const RoomMember* member = standing[place];
        const bool own = member != nullptr && member->userId == self;
        const bool owner = member != nullptr && member->userId == state.room->owner;
        Ui::UiListItem plate;
        plate.fields["name"] = member != nullptr ? PlayerLabel(lines, member->userId, member->name) : std::string();
        plate.fields["tag"] = TagText(lines, owner, own);
        // (a name has the whole plate where no tag stands beside it)
        plate.fields["tagged"] = owner || own;
        plate.fields["untagged"] = !owner && !own;
        plate.fields["ready"] = member != nullptr && member->ready;
        plate.fields["own"] = own;
        plate.fields["other"] = member != nullptr && !own;
        plate.fields["open"] = alone && place == kOthersPlaces.front();
        plates.items.push_back(std::move(plate));
    }
    return plates;
}

// What the room waits for, in the player's words.
std::string WaitingText(const present::UiLines& lines, const RoomState& state, const std::uint64_t self) {
    if (!state.room) return Tell(lines, UiLine::RoomReading);
    if (!ReadyOf(state, self)) return Tell(lines, UiLine::RoomPressReady);
    if (!OwnerOf(state, self)) return Tell(lines, UiLine::RoomWaitOwner);
    return Tell(lines, AllReady(state) ? UiLine::RoomAllReady : UiLine::RoomWaitOthers);
}

void ShowRoom(const present::UiLines& lines, const RoomState& state, const std::uint64_t self, Ui::UiBindings& bindings) {
    if (state.room) {
        const Room& room = *state.room;
        bindings.Set("team_rules", "ルール: " + TeamRulesText(state.choices.teamRules, room.teamRules));
        ShowMap(lines, ChoiceOf(state.choices.expeditions, room.map), state.gear, bindings);
        bindings.Set("ready_count", std::to_string(std::ranges::count_if(room.members, &RoomMember::ready)));
        bindings.Set("member_count", std::to_string(room.members.size()));
        bindings.Set("capacity", std::to_string(room.capacity));
    }
    bindings.Set("number", RoomNumberText(state.id));
    bindings.Set("members", PlatesOf(lines, state, self));
    const bool owner = OwnerOf(state, self);
    const std::string ready = ReadyOf(state, self) ? "準備をやめる" : "準備する";
    bindings.Set("ready", ready);
    // Only the owner starts the room (the Gateway refuses the others: not_owner): the others have no such button.
    bindings.Set("owner", owner);
    bindings.Set("member", state.room && !owner);
    bindings.Set("can_start", AllReady(state));
    bindings.Set("main", owner ? std::string("開始") : ready);
    // The status line: the player's last word, else a read gone wrong, else the last start's failure, else what the room
    // waits for.
    std::string status = WaitingText(lines, state, self);
    if (state.said) {
        status = *state.said;
    } else if (!state.problem.empty()) {
        status = state.problem;
    } else if (state.room && !state.room->startError.empty()) {
        status = StartFailureText(lines, state.room->startError, owner);
    }
    bindings.Set("status", std::move(status));
}

Ui::UiBindings RoomBindings(const present::UiLines& lines, const RoomState& state, const std::uint64_t self) {
    Ui::UiBindings bindings;
    if (!state.room) {
        // (these come with the first read of the room)
        for (const char* id : {"team_rules", "map", "aim", "weapon", "pack"}) bindings.Set(id, std::string());
        bindings.Set("has_map", false);
        bindings.Set("no_map", true);
        for (const char* id : {"ready_count", "member_count", "capacity"}) bindings.Set(id, Tell(lines, UiLine::ValueUnknown));
    }
    ShowRoom(lines, state, self, bindings);
    return bindings;
}

Ui::UiBindings LoadingBindings(const present::UiLines& lines, const RoomState& state, const std::int64_t now) {
    Ui::UiBindings bindings;
    bindings.Set("loading", StartingText(lines, state, now));
    bindings.Set("progress", 0.0);
    ShowGameAhead(lines, state.room ? ChoiceOf(state.choices.expeditions, state.room->map) : ExpeditionChoice{}, false, bindings);
    return bindings;
}

// The loading page goes up (why: pressed start, or the room is starting): the room's page (its buttons too) goes away, and
// with it the word on the player's last action (what the room's page says when it comes back is said then).
void PutLoadingPage(const present::UiLines& lines, RoomState& state, PageRoots& roots, const std::int64_t now, const std::string_view why) {
    state.starting = now;
    state.failingSince.reset();
    state.readProblem.clear();
    state.said.reset();
    Note("loading page up (" + std::string(why) + ")");
    // The room's page goes: the loading page has nothing to press, so a start asked once is not asked again.
    TakePageRoot(roots, kScreenRoot);
    PutPageRoot(roots, kLoadingRoot, state.loadingDocument, "starting", LoadingBindings(lines, state, now));
}

// The room's page comes back (why: said by the caller).
void PutRoomPage(const present::UiLines& lines, RoomState& state, PageRoots& roots, const std::uint64_t self) {
    state.starting.reset();
    state.startAsked = false;
    state.failingSince.reset();
    state.readProblem.clear();
    TakePageRoot(roots, kLoadingRoot);
    PutPageRoot(roots, kScreenRoot, state.roomDocument, "room", RoomBindings(lines, state, self));
}

// The start failed on the loading page (code: why): the room's page, with why.
void StartFailed(const present::UiLines& lines, RoomState& state, PageRoots& roots, const std::uint64_t self, const std::int64_t now,
                 const std::string& code) {
    Note("the start failed after " + SinceText(state, now) + ": " + code);
    PutRoomPage(lines, state, roots, self);
}

// A read of the room gone wrong on the loading page: the page says why and goes on, until the reads have gone wrong for
// kReadsGiveUp in a row.
void ReadWentWrong(const present::UiLines& lines, RoomState& state, PageRoots& roots, const std::uint64_t self, const std::int64_t now,
                   const std::string& why) {
    state.readProblem = why;
    if (!state.failingSince) state.failingSince = now;
    if (now - *state.failingSince >= kReadsGiveUp) StartFailed(lines, state, roots, self, now, "the room could not be read");
}

std::uint64_t SelfOf(const GatewayClient& gateway) { return gateway.Session() ? gateway.Session()->userId : 0; }

// 準備する / 準備をやめる: the other of what the player asked last.
void AskReady(RoomState& room, GatewayClient& gateway) {
    const bool ready = !ReadyOf(room, SelfOf(gateway));
    room.asked = ready;
    ++room.readyCalls;
    room.said.reset();
    gateway.Ask("ready", ReadyRequest(room.id, ready, RandomHex(16)));
}

// The owner's 開始.
void AskStart(const present::UiLines& lines, RoomState& room, GatewayClient& gateway, PageRoots& roots, const std::int64_t now) {
    gateway.Ask("start", StartRequest(room.id, RandomHex(16)));
    room.said.reset();
    if (AllReady(room)) {
        // The loading page at once, before any answer (a start not ready everywhere waits for its refusal).
        room.startAsked = true;
        PutLoadingPage(lines, room, roots, now, "pressed start");
    } else {
        room.said = Tell(lines, UiLine::RoomStarting);
    }
}

K::SystemResult RoomActions(K::Res<WT::RealTime> time, K::MessageReader<Ui::UiAction> actions, K::Res<I::ButtonInput<I::KeyCode>> keys,
                            K::Res<InterfaceLines> lines, K::ResMut<RoomState> state, K::ResMut<GatewayClient> gateway, K::MessageWriter<W::CopyToClipboard> clipboard,
                            K::Query<K::Write<Ui::UiBindings>> bindings, PageRoots roots) {
    // What the player asked this frame, by the page's buttons and the room's own keys; nothing on the loading page.
    std::vector<std::string> asked;
    for (const Ui::UiAction* action : actions.Read()) asked.push_back(action->action);
    if (keys->JustPressed(I::KeyCode::Space)) asked.emplace_back(OwnerOf(state.Read(), SelfOf(gateway.Read())) ? "pvp.start" : "pvp.ready");
    if (keys->JustPressed(I::KeyCode::C)) asked.emplace_back("pvp.copy");
    for (const std::string& ask : asked) {
        RoomState& room = *state;
        if (room.leaving || room.starting) continue;
        if (ask == "pvp.ready") {
            AskReady(room, *gateway);
        } else if (ask == "pvp.start") {
            AskStart(lines->lines, room, *gateway, roots, time->elapsed);
        } else if (ask == "pvp.copy") {
            clipboard.Send(W::CopyToClipboard{RoomNumberText(room.id)});
            room.said = Tell(lines->lines, UiLine::RoomNumberCopied);
        } else if (ask == "pvp.leave") {
            gateway->Ask("leave", LeaveRequest(room.id, RandomHex(16)));
            room.leaving = true;
        } else {
            continue;
        }
        if (room.starting) continue;  // (the room's page is gone)
        if (auto root = bindings.GetMut<Ui::UiBindings>(kScreenRoot)) ShowRoom(lines->lines, room, SelfOf(*gateway), *root);
    }
    return {};
}

// One answer of the Gateway, judged: the room's page or the loading page as it says, the game, or the lobby. True when
// the screen changes.
bool Judge(const present::UiLines& lines, RoomState& room, const GatewayResult& result, const std::uint64_t self, const std::int64_t now,
           ScreenRequest& request, PageRoots& roots) {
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
            request.next = ScreenChange{.screen = Screen::Lobby, .status = GatewayErrorText(lines, result, room.gateway)};
            return true;
        }
        const std::string why = GatewayErrorText(lines, result, room.gateway);
        tell(why);
        if (room.starting) {
            if (result.tag == "start") {
                // The start did not get through: the room's page, with why (a later read that finds the room starting
                // puts the loading page up again).
                StartFailed(lines, room, roots, self, now, result.errorCode);
            } else if (!action) {
                ReadWentWrong(lines, room, roots, self, now, why);
            }
        }
        return false;
    }
    std::string error;
    auto read = ParseRoom(result.body, error);
    if (!read) {
        const std::string why = Tell(lines, UiLine::GatewayUnreadable, {{"why", error}});
        tell(why);
        if (room.starting && !action) ReadWentWrong(lines, room, roots, self, now, why);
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
            // Where the expedition uses what the player carries, the match the save still names is given up now. While that
            // cannot be written the room's page stays (the room has started: there is no way back into it), saying why, and
            // the next read tries again.
            if (chosen.bringsCarried) {
                if (const auto ended = AbandonLastMatchInSave(room.savePath); !ended && ended.error().code == SaveFailureCode::WriteFailed) {
                    room.problem = SaveText(lines, ended.error());
                    room.said.reset();
                    if (room.starting) StartFailed(lines, room, roots, self, now, "the last match could not be given up in the save");
                    return false;
                }
            }
            Note("started after " + SinceText(room, now));
            request.next = ScreenChange{.screen = Screen::MultiGame,
                                        .connect = N::NetConnectTarget{*server, connect.userId, *token},
                                        .room = room.id,
                                        .arena = chosen.arena,
                                        .teamRules = room.room->teamRules,
                                        .expedition = chosen.id,
                                        .stage = chosen.stage};
            return true;
        }
        room.problem = Tell(lines, UiLine::GatewayConnectUnreadable, {{"address", connect.server}});
        room.said.reset();
        if (room.starting) StartFailed(lines, room, roots, self, now, "the connect could not be read");
        return false;
    }
    if (phase == "starting" && !room.starting) {
        PutLoadingPage(lines, room, roots, now, "the room is starting");
    } else if (phase == "open" && room.starting && !room.startAsked) {
        // The start found no Match (the room says why: start_error) or never got through: the room's page.
        StartFailed(lines, room, roots, self, now, room.room->startError.empty() ? std::string("the room is open") : room.room->startError);
    }
    return false;
}

K::SystemResult RoomGateway(K::Res<WT::RealTime> time, K::Res<InterfaceLines> interfaceLines, K::ResMut<RoomState> state,
                            K::ResMut<GatewayClient> gateway, K::ResMut<ScreenRequest> request, K::Query<K::Write<Ui::UiBindings>> bindings,
                            PageRoots roots) {
    const present::UiLines& lines = interfaceLines->lines;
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
            const std::string text = StartingText(lines, room, now);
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
    const bool known = room.room.has_value();
    const std::string waited = WaitingText(lines, room, self);
    if (Judge(lines, room, *result, self, now, request.Get(), roots) || room.starting) return {};
    // Someone got ready, or came: the word on the player's last action gives way to what the room waits for now.
    if (known && result->tag == "room" && WaitingText(lines, room, self) != waited) room.said.reset();
    if (auto shown = bindings.GetMut<Ui::UiBindings>(kScreenRoot)) ShowRoom(lines, room, self, *shown);
    return {};
}

K::SystemResult StandMembers(K::Res<RoomState> room, K::Res<GatewayClient> gateway, K::ResMut<ScreenFigures> figures) {
    std::vector<std::optional<FigurePlace>> places(kPlaces.size());
    const auto standing = Standing(*room, SelfOf(*gateway));
    for (std::size_t place = 0; place < standing.size(); ++place) {
        if (standing[place] != nullptr) places[place] = kPlaces[place];
    }
    if (figures.Read().places != places) figures->places = std::move(places);
    return {};
}

} // namespace

std::string_view RoomDocument() noexcept { return "object_fps_pvp.ui.room"; }

void BuildRoom(O::WorldSetup& setup, const ScreenChange& change, const GatewayContext& context,
               const std::shared_ptr<const world::GameContent>& game) {
    K::Registrar& r = setup.Registrar();
    r.Resource<RoomState>({.name = "object_fps_pvp.RoomState"});
    r.AddSystem<&RoomActions>(InScreenUpdate(std::string(RoomActionsSystem::kName)));
    r.AddSystem<&RoomGateway>(InScreenUpdate(std::string(RoomGatewaySystem::kName), {RoomActionsSystem{}}));
    r.AddSystem<&StandMembers>(InScreenUpdate("object_fps_pvp.StandMembers", {RoomGatewaySystem{}}));
    setup.Prepare([change, context, game](K::World& w) -> Base::Result<void, O::OrchestrationError> {
        const present::UiLines& lines = w.Resource<InterfaceLines>()->lines;
        RoomState state;
        state.id = change.room;
        state.gateway = context.gateway.ToString();
        state.choices = context.choices;
        state.savePath = SavePath(context.dataDirectory);
        const auto save = ReadSave(state.savePath);
        state.gear = GearOf(lines, save, *game);
        std::string told = change.status;
        if (!save) {  // why the page cannot say the gear
            const std::string why = SaveText(lines, save.error());
            told = told.empty() ? why : Tell(lines, UiLine::StatusNote, {{"status", told}, {"note", why}});
        }
        if (!told.empty()) state.said = std::move(told);
        const auto* gateway = w.Resource<GatewayClient>();
        state.roomDocument = PlaceScreenDocument(w, RoomDocument(), "room", RoomBindings(lines, state, gateway != nullptr ? SelfOf(*gateway) : 0), {});
        // The loading page's document, asked for now: the page goes up at once when the room starts.
        state.loadingDocument = w.ResourceMut<WA::AssetRequests>()->Load<Ui::UiAsset>(A::AssetId("object_fps_pvp.ui.game"));
        w.Insert(kLoadingRoot, GYO::Engine::Transform::Transform{});
        w.SetResource(std::move(state));
        return {};
    });
    BuildScreenFigures(setup, game->characters.Player(), {});
}

} // namespace object_fps_pvp::client
