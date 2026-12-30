// ResumeMatch's screen (Screen::ResumeMatch; assets/object_fps_pvp/ui/pvp_resume.json, canvases "resume" and
// "resume_cancel"; disconnect-keep-seat declaration 4.7): a game the player may still be in -- the save's entry -- is
// joined again. Entered from a game whose connection timed out or whose hand-in had no receipt (entrance 1), or when the
// Client starts with an entry (entrance 2, EnterGame). Each attempt is a MultiGame (its own Client World: net's
// reconnection is a new World), as the entry's user, handing in the entry's request; what ends it is judged there
// (ClientWorld.cpp LeaveOnEnd), and an attempt that may be tried again comes back here with the flow's time.
//
//   Main/Update  ResumeActions   pvp.resume_cancel (the confirmation), pvp.resume_abandon (the game given up),
//                                pvp.resume_wait (back to waiting)
//                ResumeAttempts  the give-up (the entry's hold_seconds from the flow's start; none without them: the
//                                game, the player's cancel or what the Match or Gateway answers ends it), an attempt at once and
//                                every reconnect.retry_seconds: a Gateway's room is read for a new connect (its answer
//                                may say the game is over), a Match's address is connected to

#include "client/ScreenBuilds.hpp"

#include "object_fps_pvp/client/Save.hpp"
#include "object_fps_pvp/data/Hex.hpp"

#include "engine/asset/AssetStore.hpp"
#include "engine/base/Assert.hpp"
#include "engine/kernel/Kernel.hpp"
#include "engine/transform/Transform.hpp"
#include "engine/ui/UiAsset.hpp"
#include "engine/ui/UiRoot.hpp"
#include "engine/world_time/TimeTypes.hpp"

#include <memory>
#include <utility>
#include <variant>

namespace object_fps_pvp::client {

namespace A = GYO::Engine::Asset;
namespace Base = GYO::Engine::Base;
namespace N = GYO::Engine::Net;
namespace Ui = GYO::Engine::Ui;
namespace WT = GYO::Engine::WorldTime;

using present::Tell;
using present::UiLine;

namespace {

struct ResumeActionsSystem final {
    static constexpr std::string_view kName = "object_fps_pvp.ResumeActions";
};

std::int64_t Nanoseconds(const double seconds) { return static_cast<std::int64_t>(seconds * 1e9); }

// The flow as this screen follows it: the ResumeMatch (its entry the save's), the entry's request and list as the game
// had them (or as the save has them, at the start), the game's deaths so far, the save, the reconnection's seconds,
// where the Client would have started; the entry's Gateway (a room's entry), whether a read of the room is going,
// whether the cancel is being confirmed, the status line, why there is nothing to join (the save does not read, its
// entry is gone or another game's: the screen goes on without writing), and why the entry can never be joined (where it
// says the game is cannot be read: the game is over).
struct ResumeFlow final {
    static constexpr bool kInSummary = false;
    ResumeState state;
    EntryCarried carried;
    MultiDeaths deaths;
    std::uint64_t room = 0;
    std::string savePath;
    world::ReconnectSeconds seconds;
    ScreenChange afterStart;
    std::shared_ptr<GatewayClient> gateway;
    bool asking = false;
    bool confirming = false;
    std::string said;
    std::optional<std::string> over;
    std::optional<std::string> broken;
    A::Handle<Ui::UiAsset> document;
};

// The page's two lines: the attempts so far, and what the last one was told (empty: nothing yet). A line of its own, as
// the reason alone may fill the box.
std::string AttemptsText(const present::UiLines& lines, const ResumeFlow& flow) {
    return Tell(lines, UiLine::ResumeAttempts, {{"attempts", std::to_string(flow.state.attempts)}});
}
void ShowStatus(const present::UiLines& lines, const ResumeFlow& flow, Ui::UiBindings& bindings) {
    bindings.Set("status", AttemptsText(lines, flow));
    bindings.Set("reason", flow.said);
}

// The game is over for this Client (EndResume: the entry cleared, the leaving counted, before the screen is left).
ScreenChange End(const present::UiLines& lines, const ResumeFlow& flow, std::string why) {
    return EndResume(lines, flow.savePath, flow.carried, flow.deaths.Recorded(), flow.state.atStart, flow.afterStart, std::move(why));
}

// An attempt: the game, connected to target as the entry's user, with the entry's request and list (ScreenChange::entry:
// nothing is read from the save for a new one), the game's deaths, and the flow (its time now).
ScreenChange Attempt(const ResumeFlow& flow, N::NetConnectTarget target, const std::int64_t now) {
    target.userId = flow.state.entry.user;
    ResumeState resume = flow.state;
    resume.spent = now;
    // Nothing in the save: a new entry is made if the leg it comes to takes one.
    std::optional<EntryCarried> entry;
    if (flow.carried.inSave) entry = flow.carried;
    return ScreenChange{.screen = Screen::MultiGame, .connect = std::move(target), .room = flow.room, .entry = std::move(entry),
                        .deaths = flow.deaths, .resume = std::move(resume)};
}

// The room's answer to a read (a Gateway's entry): its connect for this user, an attempt; the room gone, its match ended,
// this user not in it or not the entry's user, the game over; any other trouble, tried again later.
std::optional<ScreenChange> JudgeRoom(const present::UiLines& lines, ResumeFlow& flow, const GatewayResult& result, const std::string& gateway,
                                      const std::int64_t now) {
    if (!result.Ok()) {
        if (result.status == 410 || result.status == 404 || result.errorCode == "not_member") return End(lines, flow, GatewayErrorText(lines, result, gateway));
        flow.said = GatewayErrorText(lines, result, gateway);
        return std::nullopt;
    }
    std::string error;
    const auto room = ParseRoom(result.body, error);
    if (!room) {
        flow.said = Tell(lines, UiLine::GatewayUnreadable, {{"why", error}});
        return std::nullopt;
    }
    if (!room->connect) return End(lines, flow, Tell(lines, UiLine::ResumeNotMember));
    if (room->connect->userId != flow.state.entry.user) return End(lines, flow, Tell(lines, UiLine::ResumeAnotherUser));
    const auto server = ParseMatchAddress(room->connect->server);
    const auto token = data::DecodeHex(room->connect->token);
    if (!server || !token) {
        flow.said = Tell(lines, UiLine::GatewayConnectUnreadable, {{"address", room->connect->server}});
        return std::nullopt;
    }
    // The room's expedition: what the loading page tells (the Match says what is played), and where the player goes once
    // the game is settled (its safehouse).
    ScreenChange attempt = Attempt(flow, N::NetConnectTarget{*server, room->connect->userId, *token}, now);
    attempt.expedition = room->map;
    return attempt;
}

K::SystemResult ResumeAttempts(K::Res<WT::RealTime> real, K::Res<InterfaceLines> interfaceLines, K::ResMut<ResumeFlow> state, K::ResMut<ScreenRequest> request,
                               K::Query<K::Write<Ui::UiBindings>> roots) {
    if (request.Read().next) return {};
    const present::UiLines& lines = interfaceLines->lines;
    if (state.Read().over) {
        request->next = AfterResume(state.Read().state.atStart, state.Read().afterStart, *state.Read().over);
        return {};
    }
    if (state.Read().broken) {
        request->next = End(lines, state.Read(), *state.Read().broken);
        return {};
    }
    ResumeFlow& flow = state.Get();
    const std::int64_t now = flow.state.spent + real->elapsed;
    if (flow.state.entry.holdSeconds && now >= Nanoseconds(*flow.state.entry.holdSeconds)) {
        request->next = End(lines, flow, Tell(lines, UiLine::MatchGivenUp));
        return {};
    }
    const auto show = [&] {
        if (auto bindings = roots.GetMut<Ui::UiBindings>(kScreenRoot)) {
            const auto differs = [&](const std::string_view id, const std::string& text) {
                const auto* shown = bindings->Find(id);
                return shown == nullptr || std::get<std::string>(*shown) != text;
            };
            if (differs("status", AttemptsText(lines, flow)) || differs("reason", flow.said)) ShowStatus(lines, flow, *bindings);
        }
    };
    if (flow.gateway) {
        if (const auto result = flow.gateway->Update(real->elapsed)) {
            flow.asking = false;
            // While the cancel is confirmed nothing is joined: the answer is dropped (the next attempt asks again).
            if (!flow.confirming) {
                if (auto next = JudgeRoom(lines, flow, *result, std::get<EntryRoom>(flow.state.entry.where).gateway, now)) {
                    request->next = std::move(*next);
                    return {};
                }
            }
        }
    }
    if (flow.confirming || flow.asking || (flow.state.lastAttempt && now - *flow.state.lastAttempt < Nanoseconds(flow.seconds.retry))) {
        show();
        return {};
    }
    flow.state.lastAttempt = now;
    ++flow.state.attempts;
    if (const auto* room = std::get_if<EntryRoom>(&flow.state.entry.where)) {
        flow.gateway->Ask("room", RoomRequest(room->room));
        flow.asking = true;
        show();
        return {};
    }
    // A Match's address: the game's own connection when the flow began in it, else the entry's address.
    if (flow.state.connect) {
        request->next = Attempt(flow, *flow.state.connect, now);
        return {};
    }
    const auto server = ParseMatchAddress(std::get<EntryAddress>(flow.state.entry.where).address);
    if (!server) {
        request->next = End(lines, flow, Tell(lines, UiLine::ResumeEntryUnreadable));
        return {};
    }
    request->next = Attempt(flow, N::NetConnectTarget{*server, flow.state.entry.user, {}}, now);
    return {};
}

// キャンセル asks once ("対戦を放棄します。持ち物は戻りません"); 放棄する gives the game up (EndResume); 待つ goes back.
K::SystemResult ResumeActions(K::MessageReader<Ui::UiAction> actions, K::Res<InterfaceLines> lines, K::ResMut<ResumeFlow> state,
                              K::ResMut<ScreenRequest> request, PageRoots roots) {
    for (const Ui::UiAction* action : actions.Read()) {
        if (request.Read().next) continue;
        const std::string& id = action->action;
        if (id == "pvp.resume_cancel" && !state.Read().confirming) {
            state->confirming = true;
            // The cancel's confirmation, on its own root while it is asked (the waiting's root is taken away meanwhile).
            TakePageRoot(roots, kScreenRoot);
            Ui::UiBindings bindings;
            bindings.Set("at_stake", state.Read().carried.inSave);
            PutPageRoot(roots, kCancelRoot, state.Read().document, "resume_cancel", std::move(bindings));
        } else if (id == "pvp.resume_wait" && state.Read().confirming) {
            state->confirming = false;
            TakePageRoot(roots, kCancelRoot);
            Ui::UiBindings bindings;
            ShowStatus(lines->lines, state.Read(), bindings);
            PutPageRoot(roots, kScreenRoot, state.Read().document, "resume", std::move(bindings));
        } else if (id == "pvp.resume_abandon" && state.Read().confirming) {
            request->next = End(lines->lines, state.Read(), Tell(lines->lines, UiLine::ResumeAbandoned));
        }
    }
    return {};
}

} // namespace

ScreenChange AfterResume(const bool atStart, const ScreenChange& afterStart, std::string status) {
    if (!atStart) return ScreenChange{.screen = Screen::Lobby, .status = std::move(status)};
    ScreenChange next = afterStart;
    next.status = std::move(status);
    return next;
}

ScreenChange EndResume(const present::UiLines& lines, const std::string& savePath, const EntryCarried& entry, const std::uint64_t deaths,
                       const bool atStart, const ScreenChange& afterStart, std::string why) {
    if (entry.inSave) {
        const auto written = RewriteSave(savePath, [&](PlayerSave& save) { AbandonEntry(save, entry.request, deaths); });
        if (!written) why = Tell(lines, UiLine::ResumeRecordNotWritten, {{"status", why}, {"why", SaveText(lines, written.error())}});
    }
    return AfterResume(atStart, afterStart, std::move(why));
}

void BuildResume(O::WorldSetup& setup, const ScreenChange& change, const std::string& dataDirectory) {
    K::Registrar& r = setup.Registrar();
    r.Resource<ResumeFlow>({.name = "object_fps_pvp.ResumeFlow"});
    r.AddSystem<&ResumeActions>(InScreenUpdate(std::string(ResumeActionsSystem::kName)));
    r.AddSystem<&ResumeAttempts>(InScreenUpdate("object_fps_pvp.ResumeAttempts", {ResumeActionsSystem{}}));
    const auto* start = setup.ProductBuffer().Find<ClientStart>();
    GYO_ASSERT(start != nullptr && "the Client's Product needs ConfigureClient (it keeps its ClientStart)");
    setup.Prepare([change, dataDirectory, start = *start](K::World& w) -> Base::Result<void, O::OrchestrationError> {
        const present::UiLines& lines = w.Resource<InterfaceLines>()->lines;
        ResumeFlow flow;
        flow.state = change.resume.value_or(ResumeState{});
        flow.deaths = change.deaths;
        flow.savePath = SavePath(dataDirectory);
        flow.seconds = start.config.reconnect;
        flow.afterStart = start.afterSplash;
        flow.said = change.status;
        // The entry joined again is the save's as it is now (another Client of this directory may have ended it). A player
        // cut off with nothing in the save: the game it was in is known by the flow alone, and the save is not read.
        const bool fromSave = flow.state.atStart || (change.entry && change.entry->inSave);
        if (!fromSave) {
            flow.carried = change.entry.value_or(EntryCarried{});
        } else if (const auto save = ReadSave(flow.savePath); !save) {
            flow.over = Tell(lines, UiLine::ResumeNotJoined, {{"why", SaveText(lines, save.error())}});
        } else if (!save->body.match || (change.entry && change.entry->request != save->body.match->request)) {
            flow.over = Tell(lines, UiLine::MatchOver);
        } else {
            flow.state.entry = *save->body.match;
            // At the start the list is the save's: still the carried list before the receipt was written, in the Match
            // after.
            flow.carried = change.entry.value_or(
                EntryCarried{save->body.match->request, save->body.match->received ? std::vector<world::CarriedItem>{} : save->body.items, save->body.match->received, true, save->body.match->leg});
        }
        if (!flow.over) {
            if (const auto* room = std::get_if<EntryRoom>(&flow.state.entry.where)) {
                flow.room = room->room;
                // The entry's Gateway (the one the game came through, not --gateway's), signed in with this player's
                // device id.
                if (const auto gateway = ParseMatchAddress(room->gateway)) {
                    std::string error;
                    std::string device = LoadDeviceId(DeviceIdPath(dataDirectory), error);
                    flow.gateway = std::make_shared<GatewayClient>(*gateway, GatewaySignIn{std::move(device), start.name}, std::move(error));
                } else {
                    flow.broken = Tell(lines, UiLine::ResumeGatewayUnreadable, {{"gateway", room->gateway}});
                }
            }
        }
        Ui::UiBindings bindings;
        ShowStatus(lines, flow, bindings);
        flow.document = PlaceScreenDocument(w, "object_fps_pvp.ui.resume", "resume", std::move(bindings), {});
        w.Insert(kCancelRoot, GYO::Engine::Transform::Transform{});
        w.SetResource(std::move(flow));
        return {};
    });
}

} // namespace object_fps_pvp::client
