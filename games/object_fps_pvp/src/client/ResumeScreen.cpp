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

namespace {

struct ResumeActionsSystem final {
    static constexpr std::string_view kName = "object_fps_pvp.ResumeActions";
};

// The cancel's confirmation, on its own root while it is asked (the waiting's root is taken away meanwhile).
constexpr K::EntityId kCancelRoot = 3'000'033;

std::int64_t Nanoseconds(const double seconds) { return static_cast<std::int64_t>(seconds * 1e9); }

// The flow as this screen follows it: the ResumeMatch (its entry the save's), the entry's request and list as the game
// had them (or as the save has them, at the start), the game's deaths so far, the save, the reconnection's seconds,
// where the Client would have started; the entry's Gateway (a room's entry), whether a read of the room is going,
// whether the cancel is being confirmed, the status line, why there is nothing to join (the save does not read, its
// entry is gone or another game's: the screen goes on without writing), and why the entry can never be joined (where it
// says the game is cannot be read: the game is over).
struct ResumeFlow final {
    ResumeState state;
    EntryCarried carried;
    std::uint64_t deaths = 0;
    std::uint64_t deathSeen = 0;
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
void HashValue(K::Hasher&, const ResumeFlow&) {}

std::string StatusOf(const ResumeFlow& flow) {
    std::string status = "対戦に戻ろうとしています（" + std::to_string(flow.state.attempts) + " 回目）";
    return flow.said.empty() ? status : status + "　" + flow.said;
}

// The game is over for this Client (EndResume: the entry cleared, the leaving counted, before the screen is left).
ScreenChange End(const ResumeFlow& flow, std::string why) {
    return EndResume(flow.savePath, flow.carried.request, flow.deaths, flow.state.atStart, flow.afterStart, std::move(why));
}

// An attempt: the game, connected to target as the entry's user, with the entry's request and list (ScreenChange::entry:
// nothing is read from the save for a new one), the game's deaths, and the flow (its time now).
ScreenChange Attempt(const ResumeFlow& flow, N::NetConnectTarget target, const std::int64_t now) {
    target.userId = flow.state.entry.user;
    ResumeState resume = flow.state;
    resume.spent = now;
    return ScreenChange{.screen = Screen::MultiGame, .connect = std::move(target), .room = flow.room, .entry = flow.carried,
                        .deaths = flow.deaths, .deathSeen = flow.deathSeen, .resume = std::move(resume)};
}

// The room's answer to a read (a Gateway's entry): its connect for this user, an attempt; the room gone, its match ended,
// this user not in it or not the entry's user, the game over; any other trouble, tried again later.
std::optional<ScreenChange> JudgeRoom(ResumeFlow& flow, const GatewayResult& result, const std::string& gateway, const std::int64_t now) {
    if (!result.Ok()) {
        if (result.status == 410 || result.status == 404 || result.errorCode == "not_member") return End(flow, GatewayErrorText(result, gateway));
        flow.said = GatewayErrorText(result, gateway);
        return std::nullopt;
    }
    std::string error;
    const auto room = ParseRoom(result.body, error);
    if (!room) {
        flow.said = "Gateway の答えを読めません: " + error;
        return std::nullopt;
    }
    if (!room->connect) return End(flow, "この部屋の対戦に戻れません（メンバーではありません）");
    if (room->connect->userId != flow.state.entry.user) return End(flow, "このプロファイルでは対戦に戻れません（ユーザーが違います）");
    const auto server = ParseMatchAddress(room->connect->server);
    const auto token = data::DecodeHex(room->connect->token);
    if (!server || !token) {
        flow.said = "Gateway の接続先を読めません: " + room->connect->server;
        return std::nullopt;
    }
    return Attempt(flow, N::NetConnectTarget{*server, room->connect->userId, *token}, now);
}

K::SystemResult ResumeAttempts(K::Res<WT::RealTime> real, K::ResMut<ResumeFlow> state, K::ResMut<ScreenRequest> request,
                               K::Query<K::Write<Ui::UiBindings>> roots) {
    if (request.Read().next) return {};
    if (state.Read().over) {
        request->next = AfterResume(state.Read().state.atStart, state.Read().afterStart, *state.Read().over);
        return {};
    }
    if (state.Read().broken) {
        request->next = End(state.Read(), *state.Read().broken);
        return {};
    }
    ResumeFlow& flow = state.Get();
    const std::int64_t now = flow.state.spent + real->elapsed;
    if (flow.state.entry.holdSeconds && now >= Nanoseconds(*flow.state.entry.holdSeconds)) {
        request->next = End(flow, "待ち時間を過ぎたため、対戦に戻れませんでした");
        return {};
    }
    const auto show = [&] {
        if (auto bindings = roots.GetMut<Ui::UiBindings>(kScreenRoot)) {
            const std::string status = StatusOf(flow);
            const auto* shown = bindings->Find("status");
            if (shown == nullptr || std::get<std::string>(*shown) != status) bindings->Set("status", status);
        }
    };
    if (flow.gateway) {
        if (const auto result = flow.gateway->Update(real->elapsed)) {
            flow.asking = false;
            // While the cancel is confirmed nothing is joined: the answer is dropped (the next attempt asks again).
            if (!flow.confirming) {
                if (auto next = JudgeRoom(flow, *result, std::get<EntryRoom>(flow.state.entry.where).gateway, now)) {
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
        request->next = End(flow, "記録の接続先を読めません");
        return {};
    }
    request->next = Attempt(flow, N::NetConnectTarget{*server, flow.state.entry.user, {}}, now);
    return {};
}

using CancelRoots = K::CommandsFor<K::Inserts<Ui::UiRoot, Ui::UiRootState, Ui::UiBindings>, K::Removes<Ui::UiRoot, Ui::UiRootState, Ui::UiBindings>>;

void PutRoot(CancelRoots& roots, const ResumeFlow& flow, const K::EntityId id, std::string canvas, Ui::UiBindings bindings) {
    Ui::UiRoot root;
    root.document = flow.document;
    root.canvas = std::move(canvas);
    root.camera = kScreenCamera;
    roots.Insert(id, std::move(root));
    roots.Insert(id, Ui::UiRootState{});
    roots.Insert(id, std::move(bindings));
}

void TakeRoot(CancelRoots& roots, const K::EntityId id) {
    roots.Remove<Ui::UiRoot>(id);
    roots.Remove<Ui::UiRootState>(id);
    roots.Remove<Ui::UiBindings>(id);
}

// キャンセル asks once ("対戦を放棄します。持ち物は戻りません"); 放棄する gives the game up (EndResume); 待つ goes back.
K::SystemResult ResumeActions(K::MessageReader<Ui::UiAction> actions, K::ResMut<ResumeFlow> state, K::ResMut<ScreenRequest> request,
                              CancelRoots roots) {
    for (const Ui::UiAction* action : actions.Read()) {
        if (request.Read().next) continue;
        const std::string& id = action->action;
        if (id == "pvp.resume_cancel" && !state.Read().confirming) {
            state->confirming = true;
            TakeRoot(roots, kScreenRoot);
            PutRoot(roots, state.Read(), kCancelRoot, "resume_cancel", {});
        } else if (id == "pvp.resume_wait" && state.Read().confirming) {
            state->confirming = false;
            TakeRoot(roots, kCancelRoot);
            Ui::UiBindings bindings;
            bindings.Set("status", StatusOf(state.Read()));
            PutRoot(roots, state.Read(), kScreenRoot, "resume", std::move(bindings));
        } else if (id == "pvp.resume_abandon" && state.Read().confirming) {
            request->next = End(state.Read(), "対戦を放棄しました");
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

ScreenChange EndResume(const std::string& savePath, const std::uint64_t request, const std::uint64_t deaths, const bool atStart,
                       const ScreenChange& afterStart, std::string why) {
    const auto written = RewriteSave(savePath, [&](PlayerSave& save) { AbandonEntry(save, request, deaths); });
    if (!written) why += "（記録を書けません: " + SaveText(written.error()) + "）";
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
        ResumeFlow flow;
        flow.state = change.resume.value_or(ResumeState{});
        flow.deaths = change.deaths;
        flow.deathSeen = change.deathSeen;
        flow.savePath = SavePath(dataDirectory);
        flow.seconds = start.config.reconnect;
        flow.afterStart = start.afterSplash;
        flow.said = change.status;
        // The entry joined again is the save's as it is now (another Client of this directory may have ended it).
        auto save = ReadSave(flow.savePath);
        if (!save) {
            flow.over = "対戦に戻れません: " + SaveText(save.error());
        } else if (!save->entry || (change.entry && change.entry->request != save->entry->request)) {
            flow.over = "対戦は終わっています";
        } else {
            flow.state.entry = *save->entry;
            // At the start the list is the save's: still the carried list before the receipt was written, in the Match
            // after.
            flow.carried = change.entry.value_or(
                EntryCarried{save->entry->request, save->entry->received ? std::vector<world::CarriedItem>{} : save->carried, save->entry->received});
            if (const auto* room = std::get_if<EntryRoom>(&save->entry->where)) {
                flow.room = room->room;
                // The entry's Gateway (the one the game came through, not --gateway's), signed in with this player's
                // device id.
                if (const auto gateway = ParseMatchAddress(room->gateway)) {
                    std::string error;
                    std::string device = LoadDeviceId(DeviceIdPath(dataDirectory), error);
                    flow.gateway = std::make_shared<GatewayClient>(*gateway, GatewaySignIn{std::move(device), start.name}, std::move(error));
                } else {
                    flow.broken = "記録の Gateway を読めません: " + room->gateway;
                }
            }
        }
        Ui::UiBindings bindings;
        bindings.Set("status", StatusOf(flow));
        PlaceScreenDocument(w, "object_fps_pvp.ui.resume", "resume", std::move(bindings), {});
        if (const auto* document = std::get_if<A::Handle<Ui::UiAsset>>(&w.Get<Ui::UiRoot>(kScreenRoot)->document)) flow.document = *document;
        w.Insert(kCancelRoot, GYO::Engine::Transform::Transform{});
        w.SetResource(std::move(flow));
        return {};
    });
}

} // namespace object_fps_pvp::client
