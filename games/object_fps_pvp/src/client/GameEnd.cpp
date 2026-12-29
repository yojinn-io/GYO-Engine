#include "client/GameEnd.hpp"

#include "client/DepartureView.hpp"
#include "client/FrameEntities.hpp"
#include "client/GameOrigin.hpp"
#include "client/GameReadiness.hpp"
#include "client/Pages.hpp"
#include "client/RoomChoices.hpp"
#include "client/RoundPage.hpp"
#include "client/ScreenBuilds.hpp"
#include "client/SystemMounts.hpp"
#include "client/WornSave.hpp"
#include "object_fps_pvp/client/ClientWorld.hpp"
#include "object_fps_pvp/client/Gateway.hpp"
#include "object_fps_pvp/client/Save.hpp"
#include "object_fps_pvp/match/AdmissionRefusal.hpp"
#include "object_fps_pvp/present/UiLines.hpp"
#include "object_fps_pvp/world/ArenaLoad.hpp"
#include "object_fps_pvp/world/CarriedWire.hpp"
#include "object_fps_pvp/world/Components.hpp"
#include "object_fps_pvp/world/Expeditions.hpp"
#include "object_fps_pvp/world/RoundEnd.hpp"

#include "engine/net/NetModule.hpp"
#include "engine/ui/UiRoot.hpp"

#include <algorithm>
#include <optional>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace object_fps_pvp::client {

namespace N = GYO::Engine::Net;
namespace Ui = GYO::Engine::Ui;

using present::Tell;
using present::UiLine;

namespace {

// The single player's entry (save-loadout declaration 6.2): the list it entered with (ScreenChange::carried, the save's
// carried list as the room read it), whether the Solo World's player made from it has been seen, whether the entries
// it refused are in the save's stash, and why their write failed (empty: it did not).
struct SoloEntry final {
    static constexpr bool kInSummary = false;
    std::vector<PW::CarriedItem> entered{};
    bool seen = false;
    bool stashed = false;
    std::string problem{};
};

// A status with a note after it (an empty status: the note alone).
std::string WithNote(const present::UiLines& lines, std::string status, const std::string& note) {
    if (note.empty()) return status;
    return status.empty() ? note : Tell(lines, UiLine::StatusNote, {{"status", std::move(status)}, {"note", note}});
}

// Single player: once the Solo World's player is made from the list it entered with, the entries the entry refused move
// from the save's carried list to its stash, in one write (none refused: no write). A write that fails is logged and
// not tried again here: the settlement does it in its own write when the player is taken out (EndSoloGame), and a game
// left otherwise says it on the next screen (SoloEntry::problem; they are still carried, and refused again next time).
K::SystemResult StashRefusedEntries(K::Res<GameOrigin> origin, K::Res<ClientView> sim, K::Res<InterfaceLines> lines, K::ResMut<SoloEntry> entry) {
    if (origin->screen != Screen::SoloGame || entry.Read().seen || sim->ownPlayer == 0) return {};
    entry->seen = true;
    if (sim->refused.empty()) {
        entry->stashed = true;
        return {};
    }
    const std::vector<PW::CarriedItem>& entered = entry.Read().entered;
    const auto stashed = RewriteSave(origin->savePath, [&](PlayerSave& save) { StashRefused(save, entered, sim->refused); });
    entry->stashed = stashed.has_value();
    if (!stashed) {
        LogSaveFailure("the refused entries to the stash", stashed.error());
        entry->problem = Tell(lines->lines, UiLine::RoundRefusedNotStashed, {{"why", SaveText(lines->lines, stashed.error())}});
    }
    return {};
}

// ---- Multiplayer's save (save-loadout declaration 6.3, 6.5, 6.7, 17.3) and its leaving (disconnect-keep-seat
// declaration 4.7, 4.11)

WT::Nanoseconds SecondsOf(const double seconds) { return static_cast<WT::Nanoseconds>(seconds * 1e9); }

// Leaves the multiplayer game for the lobby with why (the Sim World of the lobby has no target: the connection
// closes). The save's entry is not cleared here: a game left this way may still hold the player (the next start's
// ResumeMatch takes it up).
void LeaveGame(ScreenRequest& request, std::string why) { request.next = ScreenChange{.screen = Screen::Lobby, .status = std::move(why)}; }

// Whether the game is an attempt of a ResumeMatch that has not joined it yet (HandInState::joined): what ends its
// connection is judged by the flow (JudgeAttemptEnd), and the flow's give-up holds.
bool Attempting(const GameOrigin& origin, const HandInState& state) { return origin.resume.has_value() && !state.joined; }

// The game as the save's entry says it: its request, the Match, the user, where it is and how long it holds a seat.
SaveEntry EntryOf(const GameOrigin& origin, const std::uint64_t request, const std::uint64_t match) {
    SaveEntry entry{request, match, origin.user, EntryAddress{}, origin.holdSeconds, false};
    if (origin.room != 0) {
        entry.where = EntryRoom{origin.room, origin.gateway};
    } else if (origin.connect) {
        if (const auto* address = std::get_if<GYO::Engine::OS::SocketAddress>(&origin.connect->server)) {
            entry.where = EntryAddress{address->ToString()};
        }
    }
    return entry;
}

// The leg the game is on: the Match World sim mirrors, on the stage played.
EntryLeg LegOf(const GameOrigin& origin, const ClientView& sim) { return EntryLeg{sim.generation.value_or(0), origin.counts}; }

// The ResumeMatch this game is in, elapsed later (an attempt that has not joined: its flow goes on; else one begins with
// the game's connection, of the Match sim shows). A round settled here is over for this Match World only (settledIn).
ResumeState ResumeOf(const GameOrigin& origin, const HandInState& state, const std::uint64_t request, const ClientView& sim,
                     const WT::Nanoseconds elapsed) {
    ResumeState resume;
    if (Attempting(origin, state)) {
        resume = *origin.resume;
        resume.spent += elapsed;
    } else {
        resume = ResumeState{.entry = EntryOf(origin, request, sim.matchId), .connect = origin.connect};
    }
    if (state.settled) resume.settledIn = sim.generation;
    return resume;
}

// What goes along to the game's next screen: its entry and the deaths counted so far. Nothing of a round that was
// settled: they are in the save, and the next hand-in is another's (a new request).
void CarryOn(ScreenChange& change, std::optional<EntryCarried> entry, const MultiDeaths& deaths, const HandInState& state) {
    if (state.settled) return;
    change.entry = std::move(entry);
    change.deaths = deaths;
}

// The game goes to ResumeMatch (disconnect-keep-seat declaration 4.7, entrance 1): the connection timed out, or no
// receipt came within the give-up. Its entry and deaths go along (not written: the flow writes them when the game is
// over, or the game joined again goes on counting).
ScreenChange ResumeChange(const GameOrigin& origin, const HandInState& state, const EntryCarried& entry, const MultiDeaths& deaths,
                          const ClientView& sim, const WT::Nanoseconds elapsed, std::string why) {
    ScreenChange change{.screen = Screen::ResumeMatch, .status = std::move(why), .room = origin.room,
                        .resume = ResumeOf(origin, state, entry.request, sim, elapsed)};
    CarryOn(change, entry, deaths, state);
    return change;
}

// The attempt's game is over for this Client: EndResume (the entry cleared, the leaving counted, with the deaths; noted
// as written).
void EndAttempt(const present::UiLines& lines, const GameOrigin& origin, const EntryCarried& entry, const MultiDeaths& deaths, HandInState& state,
                ScreenRequest& request, std::string why) {
    state.deathsWritten = true;
    request.next = EndResume(lines, origin.savePath, entry, deaths.Recorded(), origin.resume->atStart, origin.afterStart, std::move(why));
}

// The kinds of items in the list, what is inside others too, in the order they come.
void CountItems(const std::vector<PW::CarriedItem>& items, std::vector<RoundItem>& into) {
    for (const PW::CarriedItem& item : items) {
        auto kind = std::ranges::find(into, item.item, &RoundItem::item);
        if (kind == into.end()) kind = into.insert(into.end(), RoundItem{item.item});
        kind->quantity += std::max<std::uint32_t>(item.count, 1);
        ++kind->pieces;
        CountItems(item.contents, into);
    }
}
std::vector<RoundItem> ItemsOf(const std::vector<PW::CarriedItem>& items) {
    std::vector<RoundItem> kinds;
    CountItems(items, kinds);
    return kinds;
}

// What of them is not among those still had: a kind by its quantity, whichever stacks it lies in.
std::vector<RoundItem> Without(std::vector<RoundItem> items, const std::vector<RoundItem>& had) {
    for (RoundItem& item : items) {
        const auto same = std::ranges::find(had, item.item, &RoundItem::item);
        if (same == had.end()) continue;
        item.quantity -= std::min(item.quantity, same->quantity);
        item.pieces = std::max<std::uint64_t>(item.pieces - std::min(item.pieces, same->pieces), 1);
    }
    std::erase_if(items, [](const RoundItem& item) { return item.quantity == 0; });
    return items;
}

// The single player's game ends (title: how). On a stage that takes the carried items, it is
// settled into the save in one write (save-loadout declaration 6.2, 6.7): the game and the deaths the Solo World counted, on
// a stage whose games are in the record; taken out, the carried list is what the player has now, and the refused entries are stashed when that was not
// written yet; failed, the carried list stays as the player entered with it (pvp-extraction-loop declaration 2.3). On a
// stage that takes nothing, nothing is written. What the player is told: what was written (or why not), and of a failed
// round only what is gone: what the save still carries is not.
RoundSummary EndSoloGame(const present::UiLines& lines, const GameOrigin& origin, const SoloEntry& entry, const ClientView& sim,
                         const PW::RoundResult result, const UiLine title) {
    RoundSummary round{.title = Tell(lines, title), .deaths = sim.deaths, .record = Tell(lines, UiLine::RoundNotRecorded)};
    if (sim.report) {
        // A failed round's: the report of one that goes on is what it would be if it failed now.
        if (result == PW::RoundResult::Failed) round.cause = sim.report->cause;
        round.seconds = sim.report->seconds;
        round.playersKilled = sim.report->playersKilled;
    }
    // A game that took nothing from the save writes nothing into it.
    if (!origin.takesCarried) return round;
    const PlayerRecord game = GameInRecord(origin.counts, sim.deaths);
    const auto settled = RewriteSave(origin.savePath, [&](PlayerSave& save) {
        if (result == PW::RoundResult::Failed) {
            FailSoloGame(save, game);
            return;
        }
        if (!entry.stashed) StashRefused(save, entry.entered, sim.refused);
        SettleSoloGame(save, sim.carried, game);
    });
    round.record = settled ? Tell(lines, UiLine::RoundRecorded) : Tell(lines, UiLine::RoundRecordFailed, {{"why", SaveText(lines, settled.error())}});
    round.recorded = settled.has_value();
    if (settled && result == PW::RoundResult::Extracted) round.items = ItemsOf(settled->body.items);
    if (settled && result == PW::RoundResult::Failed && sim.report) round.items = Without(ItemsOf(sim.report->lost), ItemsOf(settled->body.items));
    round.kept = settled && result == PW::RoundResult::Failed && !settled->body.items.empty();
    return round;
}

// The round as a screen's status line.
std::string RoundStatus(const present::UiLines& lines, const RoundSummary& round) {
    return Tell(lines, UiLine::RoundStatus, {{"title", round.title}, {"deaths", std::to_string(round.deaths)}, {"record", round.record}});
}

// The installed expedition the single player's game is a leg of (nullptr: a game entered on an arena alone).
const PW::ExpeditionContent* ExpeditionOf(const GameOrigin& origin) {
    if (!origin.game) return nullptr;
    const std::optional<std::size_t> found = origin.game->FindExpedition(origin.expedition);
    return found ? &origin.game->expeditions[*found] : nullptr;
}

// The leg an expedition that starts over begins with (its safehouse); none for one that ends after its last leg.
std::optional<std::size_t> HomeLeg(const GameOrigin& origin) {
    const PW::ExpeditionContent* expedition = ExpeditionOf(origin);
    if (expedition == nullptr || expedition->afterLast != PW::AfterLast::First) return std::nullopt;
    return 0;
}
bool AtHome(const GameOrigin& origin) { return HomeLeg(origin) == std::optional<std::size_t>{origin.leg}; }

// The leg a round that failed leads to, by the expedition (its after_failure; none: the player leaves).
std::optional<std::size_t> FailureLeg(const GameOrigin& origin) {
    const PW::ExpeditionContent* expedition = ExpeditionOf(origin);
    return expedition != nullptr ? expedition->afterFailure : std::nullopt;
}

// The leg after the game's, by the expedition (none: it was the last).
std::optional<std::size_t> NextLegOf(const GameOrigin& origin) {
    const PW::ExpeditionContent* expedition = ExpeditionOf(origin);
    return expedition != nullptr ? PW::LegAfter(*expedition, origin.leg) : std::nullopt;
}

// Whether the single player's pause leads straight back to where the game was entered from: from the leg the expedition
// starts over at, and from a stage that takes nothing (no round to give up). Else the round is given up.
bool LeavesForEntrance(const GameOrigin& origin) { return AtHome(origin) || !origin.takesCarried; }

// Back to where the game was entered from (EntranceOf): the lobby, or the single player's room on the same expedition.
ScreenChange BackToEntrance(const GameOrigin& origin, std::string status) {
    if (EntranceOf(origin) == Screen::Lobby) return ScreenChange{.screen = Screen::Lobby, .status = std::move(status)};
    return ScreenChange{.screen = Screen::SoloRoom, .status = std::move(status), .expedition = origin.expedition};
}

// The player stops being a member of the Gateway's room it played in (none: nothing). Only asked here: the call goes on in
// the next screen, which the GatewayClient is carried to.
void LeaveRoom(const GameOrigin& origin, K::ResMut<GatewayClient>& gateway) {
    if (origin.room != 0) gateway->Ask("leave", LeaveRequest(origin.room, RandomHex(16)));
}

// Where the player goes, as a single player, after a game: the leg given, its save read again when it takes the carried
// items (what the last leg wrote is what is taken along); the entrance (BackToEntrance) when there is none, or when the
// save does not read (with why). round: what the box on that leg says (none: no box); the entrance has its status line only.
ScreenChange GoOnAlone(const present::UiLines& lines, const GameOrigin& origin, const std::optional<std::size_t> leg, std::string status,
                       std::optional<RoundSummary> round) {
    const PW::ExpeditionContent* expedition = ExpeditionOf(origin);
    if (!leg || expedition == nullptr) return BackToEntrance(origin, std::move(status));
    auto entered = EnterSoloLeg(*origin.game, *expedition, *leg, origin.savePath);
    if (!entered) return BackToEntrance(origin, WithNote(lines, std::move(status), SaveText(lines, entered.error())));
    entered->afterMulti = EntranceOf(origin) == Screen::Lobby;
    entered->round = std::move(round);
    return std::move(*entered);
}

// pvp.evacuate: the game ends here. Single player (SoloWayOut's two; nothing is taken out by either): back to the
// entrance (LeavesForEntrance), or the round given up, a failure: the leg the expedition says (FailureLeg), the entrance
// without one or when it is this leg. Multiplayer, once seated at the Match (the game's entry in the save; on a stage that takes nothing, once connected): the menu's
// leave, confirmed on the Leaving page (LeaveByMenu); while its team is waited for, the wait's leave, confirmed too
// (GamePage::WaitingLeave: there is no way back to the team); before, back to the lobby at once (the Sim World of the lobby
// has no target: the connection closes; WriteDeathsOnLeave writes the game's deaths).
K::SystemResult Evacuate(K::MessageReader<Ui::UiAction> actions, K::Res<GameOrigin> origin, K::Res<ClientView> sim, K::Res<SoloEntry> entry,
                         K::Res<EntryCarried> carried, K::Res<HandInState> handIn, K::Res<LeaveState> leave, K::Res<InterfaceLines> lines,
                         K::ResMut<GatewayClient> gateway, K::ResMut<ScreenRequest> request, K::ResMut<GamePageRequest> page) {
    for (const Ui::UiAction* action : actions.Read()) {
        if (request.Read().next) continue;
        // pvp.abort (the loading screen's 中止): no game was played. Single player: back to the entrance, nothing settled;
        // multiplayer: as an evacuation.
        if (action->action == "pvp.abort" && origin->screen == Screen::SoloGame) {
            request->next = BackToEntrance(*origin, WithNote(lines->lines, Tell(lines->lines, UiLine::RoundAborted), entry->problem));
            continue;
        }
        if (action->action != "pvp.evacuate" && action->action != "pvp.abort") continue;
        if (origin->screen == Screen::MultiGame) {
            if (leave->started) continue;
            // Seated at the Match: its entry in the save, or (a stage that takes nothing seats without a hand-in) connected.
            if (carried->inSave || (!origin->takesCarried && sim->connected)) {
                page->Request(GamePage::Leaving);
                continue;
            }
            if (WaitsForTeam(*handIn, *sim)) {
                page->Request(GamePage::WaitingLeave);
                continue;
            }
            BackToLobby(*origin, gateway, request.Get(), Tell(lines->lines, UiLine::MatchWithdrawn));
            continue;
        }
        // Left, not taken out: the save's carried list stays as the player entered with it.
        const bool back = LeavesForEntrance(*origin);
        RoundSummary round = EndSoloGame(lines->lines, *origin, *entry, *sim, PW::RoundResult::Failed, back ? UiLine::RoundBack : UiLine::RoundGaveUp);
        std::string status = WithNote(lines->lines, RoundStatus(lines->lines, round), entry->problem);
        if (back) {
            request->next = BackToEntrance(*origin, std::move(status));
            continue;
        }
        // Given up while it lay dead: it died.
        if (round.cause != PW::RoundCause::Died) round.cause = PW::RoundCause::GaveUp;
        // A failure that leads to this same leg plays it again: given up, that would be a pause with no way out.
        const std::optional<std::size_t> after = FailureLeg(*origin);
        if (after == std::optional<std::size_t>{origin->leg}) {
            request->next = BackToEntrance(*origin, std::move(status));
        } else {
            request->next = GoOnAlone(lines->lines, *origin, after, std::move(status), std::move(round));
        }
    }
    return {};
}

// The single player has set off (at a deploy gate; safehouse-phase1 declaration S1-J6, cutscene product-deploy-shot J6,
// revision 3) and is ready to go on (run on DepartureReady: the room's document loaded and its cutscene over -- played,
// skipped or none): the game ends (EndSoloGame) and the player is on the expedition's next leg (pvp-extraction-loop
// declaration 2.3), or back at the entrance after the last.
K::SystemResult EndSoloLeg(K::Res<GameOrigin> origin, K::Res<ClientView> sim, K::Res<SoloEntry> entry, K::Res<InterfaceLines> lines,
                           K::ResMut<ScreenRequest> request) {
    if (origin->screen != Screen::SoloGame || request.Read().next) return {};
    std::string status = RoundStatus(lines->lines, EndSoloGame(lines->lines, *origin, *entry, *sim, PW::RoundResult::Extracted, UiLine::RoundDeparted));
    request->next = GoOnAlone(lines->lines, *origin, NextLegOf(*origin), std::move(status), std::nullopt);
    return {};
}

// The single player's round is over (the Solo World's RoundOver: extracted, or failed by a death or the time limit):
// settled into the save at once, then the next leg by the expedition (extracted: NextLegOf; failed: FailureLeg), with the
// round's box; the entrance without one.
K::SystemResult EndSoloRound(K::Res<GameOrigin> origin, K::Res<ClientView> sim, K::Res<SoloEntry> entry, K::Res<InterfaceLines> lines,
                             K::ResMut<ScreenRequest> request) {
    if (origin->screen != Screen::SoloGame || request.Read().next || !sim->roundOver) return {};
    const bool extracted = *sim->roundOver == PW::RoundResult::Extracted;
    RoundSummary round = EndSoloGame(lines->lines, *origin, *entry, *sim, *sim->roundOver, extracted ? UiLine::RoundExtracted : UiLine::RoundFailed);
    std::string status = RoundStatus(lines->lines, round);
    request->next = GoOnAlone(lines->lines, *origin, extracted ? NextLegOf(*origin) : FailureLeg(*origin), std::move(status), std::move(round));
    return {};
}

// The Leaving page (the game's leave confirmed, in the words of EnterLeaving) and the leave that follows
// (disconnect-keep-seat declaration 4.11): pvp.leave_cancel goes back (to the pause, or the loading screen); pvp.leave
// first writes the save when it has the game's entry (a game on a stage that takes nothing has none) -- the entry cleared
// and the leaving counted, with the game's deaths (AbandonEntry: a crash from here on does not join the game again); a
// write that fails is said and the player stays, nothing sent -- then asks the Sim World for a LeaveMatch, again every
// reconnect.leave_resend_seconds, until the Match's LeftMatch, the connection's end (nobody answers any more) or
// reconnect.leave_wait_seconds from the first: then the game is left (the lobby with a room, which is left too; the menu
// without), the connection closing as the screen changes (its Sim World connects to nothing: net sends its last datagrams
// at once). No other way out (the window's close, a kill) is held: they leave the entry as it is. The same
// answers of another page (GamePage::WaitingLeave) are not this System's.
K::SystemResult LeaveByMenu(K::MessageReader<Ui::UiAction> actions, K::Res<GameOrigin> origin, K::Res<ClientView> sim, K::Res<EntryCarried> entry,
                            K::Res<MultiDeaths> deaths, K::Res<WT::RealTime> real, K::Res<GameReadiness> readiness, K::Res<GamePageState> shown, K::Res<InterfaceLines> lines, K::ResMut<HandInState> handIn,
                            K::ResMut<LeaveState> leave, K::ResMut<GatewayClient> gateway, K::ResMut<ScreenRequest> request,
                            K::ResMut<GamePageRequest> page, K::Query<K::Write<Ui::UiBindings>> roots) {
    if (origin->screen != Screen::MultiGame || request.Read().next) return {};
    const WT::Nanoseconds now = real->elapsed;
    if (!leave.Read().started) {
        for (const Ui::UiAction* action : actions.Read()) {
            if (shown->Current() != GamePage::Leaving) continue;
            if (action->action == "pvp.leave_cancel") page->Request(readiness->ready && sim->started ? GamePage::Paused : GamePage::Loading);
            if (action->action != "pvp.leave" || leave.Read().started) continue;
            // Not by the stage's rules (takesCarried): an attempt of a ResumeMatch plays the first installed stage until
            // the Match says which leg it is on, and its entry is in the save all the same.
            if (entry->inSave) {
                const auto abandoned = RewriteSave(origin->savePath, [&](PlayerSave& save) { AbandonEntry(save, entry->request, deaths->Recorded()); });
                if (!abandoned) {
                    leave->problem = Tell(lines->lines, UiLine::MatchNotLeft, {{"why", SaveText(lines->lines, abandoned.error())}});
                    if (auto bindings = roots.GetMut<Ui::UiBindings>(kOverlay)) bindings->Set("leave_status", leave.Read().problem);
                    continue;
                }
            }
            handIn->deathsWritten = true;
            LeaveState& begun = leave.Get();
            begun.started = true;
            begun.firstSent = now;
            begun.lastSent = now;
            begun.sends = 1;
        }
        return {};
    }
    const LeaveState& asked = leave.Read();
    if (sim->left || sim->ended || now - asked.firstSent >= SecondsOf(origin->reconnect.leaveWait)) {
        LeaveRoom(*origin, gateway);
        request->next = ScreenChange{.screen = origin->room != 0 ? Screen::Lobby : Screen::Menu, .status = Tell(lines->lines, UiLine::MatchLeft)};
        return {};
    }
    if (now - asked.lastSent >= SecondsOf(origin->reconnect.leaveResend)) {
        leave->lastSent = now;
        ++leave->sends;
    }
    return {};
}

// Frame World, multiplayer: the own player's deaths (CountDeath on the copy the picture gives), on a stage that takes the
// carried items. On any other a death is no one's: counted, it would go on to a settlement that comes late, or into the
// next game. The first on another leg than the last one puts those of that leg with the earlier ones.
K::SystemResult CountOwnDeaths(K::Query<K::Read<PW::Owner>, K::Read<PW::PlayerCombat>> players, K::Res<PW::LocalUser> user,
                               K::Res<GameOrigin> origin, K::Res<ClientView> sim, K::ResMut<MultiDeaths> deaths) {
    if (origin->screen != Screen::MultiGame || !origin->takesCarried) return {};
    players.ForEach([&](K::EntityId, const PW::Owner& owner, const PW::PlayerCombat& combat) {
        if (owner.userId != user->userId) return;
        const MultiDeaths& before = deaths.Read();
        const EntryLeg leg = LegOf(*origin, *sim);
        const bool sameLeg = before.leg.world == leg.world;
        std::uint64_t seen = sameLeg ? before.respawnSeen : 0;
        if (!PW::CountDeath(combat, seen)) return;
        deaths.Get() = MultiDeaths{leg, before.On(leg.world) + 1, seen, sameLeg ? before.earlier : before.Recorded()};
    });
    return {};
}

// Frame World, multiplayer: once connected and the content check passed (the Sim World's FollowMatchContent found
// nothing different, the walls too), the save's entry is written (save-loadout declaration 17.3; an entry of this
// request already there -- the same Match's game built again, or the entry an attempt joins again -- is kept, and the
// Match must be the one it names: another is another game, over for an attempt), then the hand-in is asked of the Sim
// World: nothing of the save is handed in before the check (a Match of other content gets nothing). Without this
// connection's receipt it is asked again every hand_in.resend_seconds, the same request and list; none within
// hand_in.give_up_seconds of the first: ResumeMatch (the entry stays: a failure of the network, not the player's
// leaving) -- not while the leave is being confirmed (GamePage::Leaving). Nothing more is sent once the player leaves.
// On a leg that takes nothing, an entry still in the save (its settlement did not reach this Client before the Match moved
// on) is asked about the same way, for as long as it takes: the Match answers with the settlement if the round had one, and
// else the entry goes on to the next leg that takes it.
K::SystemResult HandIn(K::Res<GameOrigin> origin, K::Res<ClientView> sim, K::ResMut<EntryCarried> entry, K::Res<WT::RealTime> real,
                       K::Res<MultiDeaths> deaths, K::Res<LeaveState> leave, K::Res<GamePageState> page, K::Res<InterfaceLines> lines,
                       K::ResMut<HandInState> state, K::ResMut<ScreenRequest> request) {
    if (origin->screen != Screen::MultiGame || (!origin->takesCarried && !entry.Read().inSave) || request.Read().next || state.Read().settled ||
        state.Read().answered || leave->started) {
        return {};
    }
    const WT::Nanoseconds now = real->elapsed;
    if (!state.Read().sent) {
        if (!sim->connected || !sim->mismatch.same) return {};
        // Back in the raid its round was settled in: nothing to hand in there. Any later one takes a new entry.
        if (origin->resume && origin->resume->settledIn && origin->resume->settledIn == sim->generation && origin->resume->entry.match == sim->matchId) {
            state->settled = true;
            return {};
        }
        auto save = ReadSave(origin->savePath);
        if (!save) {
            LeaveGame(request.Get(), Tell(lines->lines, UiLine::MatchNotEntered, {{"why", SaveText(lines->lines, save.error())}}));
            return {};
        }
        if (save->body.match && save->body.match->request == entry.Read().request) {
            const bool sameMatch = save->body.match->match == sim->matchId;
            if (!sameMatch && origin->resume) {
                EndAttempt(lines->lines, *origin, entry.Read(), *deaths, state.Get(), request.Get(), Tell(lines->lines, UiLine::MatchAnotherOver));
                return {};
            }
            if (!sameMatch) {
                LeaveGame(request.Get(), Tell(lines->lines, UiLine::MatchAnother));
                return {};
            }
        } else if (origin->resume && entry.Read().inSave) {
            // The entry an attempt joins again is gone from the save (another Client of this directory ended it).
            request->next = AfterResume(origin->resume->atStart, origin->afterStart, Tell(lines->lines, UiLine::MatchOver));
            return {};
        } else if (!origin->takesCarried) {
            entry->inSave = false;  // gone the same way, in a game that goes on: there is nothing to ask about
            return {};
        } else {
            // A new entry: what is handed in is what the save carries now.
            entry->items = save->body.items;
            const SaveEntry written = EntryOf(*origin, entry.Read().request, sim->matchId);
            const auto changed = RewriteSave(origin->savePath, [&written](PlayerSave& now) {
                // Another game's, that a way in without a room (--connect) left there.
                AbandonLastMatch(now);
                now.body.match = written;
            });
            if (!changed) {
                LeaveGame(request.Get(), Tell(lines->lines, UiLine::MatchNotEntered, {{"why", SaveText(lines->lines, changed.error())}}));
                return {};
            }
            entry->inSave = true;
        }
        HandInState& asked = state.Get();
        asked.sent = true;
        asked.firstSent = now;
        asked.lastSent = now;
        ++asked.sends;
        return {};
    }
    const HandInState& asked = state.Read();
    if (origin->takesCarried && now - asked.firstSent >= SecondsOf(origin->handIn.giveUp) && page->Current() != GamePage::Leaving) {
        request->next = ResumeChange(*origin, asked, entry.Read(), *deaths, *sim, now, Tell(lines->lines, UiLine::MatchNoReceipt));
        return {};
    }
    if (now - asked.lastSent >= SecondsOf(origin->handIn.resend)) {
        state->lastSent = now;
        ++state->sends;
    }
    return {};
}

// Frame World, multiplayer: a receipt of this game's request ends the sends. The first one this game has is taken
// into the save in one write (TakeReceipt: the carried list emptied, the refused entries to the stash, the entry received, its
// leg reached); of a later one only a leg not reached yet is written (ReachLeg), and nothing of one after the player left (the
// entry is cleared, what the save carries stays). A write that fails leaves the game, the entry kept (the Match keeps the player; the next start joins
// again and takes the receipt then).
K::SystemResult WriteReceipt(K::Res<GameOrigin> origin, K::Res<ClientView> sim, K::Res<LeaveState> leave, K::Res<InterfaceLines> lines,
                            K::ResMut<EntryCarried> entry, K::ResMut<HandInState> state, K::ResMut<ScreenRequest> request) {
    if (origin->screen != Screen::MultiGame || request.Read().next || leave->started || !sim->receipt ||
        sim->receipt->request != entry.Read().request) {
        return {};
    }
    if (!state.Read().answered) {
        state->answered = true;
        state->joined = true;
    }
    const EntryCarried& entered = entry.Read();
    const EntryLeg leg = LegOf(*origin, *sim);
    if (entered.receipt && entered.leg == leg) return {};
    const auto written = RewriteSave(origin->savePath, [&](PlayerSave& save) {
        if (entered.receipt) {
            ReachLeg(save, entered.request, leg);
        } else {
            TakeReceipt(save, entered.request, entered.items, sim->receipt->refused, leg);
        }
    });
    if (!written) {
        LeaveGame(request.Get(), Tell(lines->lines, UiLine::MatchReceiptNotWritten, {{"why", SaveText(lines->lines, written.error())}}));
        return {};
    }
    entry->receipt = true;
    entry->leg = leg;
    return {};
}

// Frame World, multiplayer: the Match settled the game (CarriedOut). On a stage that takes the carried items, for this
// game's request: one write (SettleMultiGame: the receipt's step first when it was not taken; what the player carried
// out; the game's deaths; the entry cleared), then the room is left and the player is, as a single player, with the round's
// box, in the expedition's safehouse (pvp-extraction-loop declaration 2.4) or, its round failed, on the leg the expedition
// says (FailureLeg), as after a failure on a stage that takes nothing. Back to the lobby instead: a stage that takes nothing,
// not failed; an expedition without such a leg, or a Match reached by its address (it has no expedition); a write that
// failed (the room is kept: the entry stays in the save, and the next start's ResumeMatch asks the Match again).
// Where the team goes on together (declaration 2.5) the player stays instead: on a leg that waits for the others
// (ClientView::teamWait), waiting for them (HandInState::round: the Waiting page); on a leg that takes nothing, whose Match
// answered what HandIn asked about, there, wearing what it carried out. Not in a later raid than its own: the Match
// says with the settlement that it may leave. Either way the round's box is shown on that next leg.
// The settlement of an earlier Match World (it did not come before the team went on) with which the player goes on here
// (CarriedOut::goesOn): on the same connection, with a new entry.
K::SystemResult WriteOutcome(K::Res<GameOrigin> origin, K::Res<ClientView> sim, K::ResMut<EntryCarried> entry, K::ResMut<MultiDeaths> deaths,
                            K::Res<LeaveState> leave, K::Res<InterfaceLines> lines, K::ResMut<GatewayClient> gateway, K::ResMut<HandInState> state,
                            K::ResMut<WornSave> worn, K::ResMut<ReturnedRound> returned, K::ResMut<ScreenRequest> request) {
    if (origin->screen != Screen::MultiGame || request.Read().next || leave->started || state.Read().settled || !sim->outcome) return {};
    const PW::CarriedOut& out = *sim->outcome;
    const bool failed = out.result == PW::RoundResult::Failed;
    const std::optional<std::size_t> after = failed ? FailureLeg(*origin) : HomeLeg(*origin);
    // On a stage that takes nothing the Match settles the player with no request: the game is over, nothing written.
    if (!origin->takesCarried && out.request == 0) {
        if (!failed || !after) {
            LeaveGame(request.Get(), Tell(lines->lines, UiLine::RoundEndedNotRecorded));
            return {};
        }
        LeaveRoom(*origin, gateway);
        request->next = GoOnAlone(lines->lines, *origin, after, Tell(lines->lines, UiLine::RoundFailedNotRecorded),
                                  RoundSummary{.title = Tell(lines->lines, UiLine::RoundFailed), .cause = out.report.cause, .seconds = out.report.seconds,
                                               .playersKilled = out.report.playersKilled, .record = Tell(lines->lines, UiLine::RoundNotRecorded)});
        return {};
    }
    const EntryCarried& entered = entry.Read();
    if (out.request != entered.request) return {};
    const auto written = RewriteSave(origin->savePath, [&](PlayerSave& save) {
        SettleMultiGame(save, entered.receipt, entered.items, out, deaths->Recorded());
    });
    HandInState& now = state.Get();
    now.settled = true;
    now.deathsWritten = written.has_value();
    const bool stays = StaysInMatch(out, *sim, origin->takesCarried);
    if (!written || (!stays && !after)) {
        std::string said;
        if (written) {
            said = Tell(lines->lines, failed ? UiLine::RoundFailedRecorded : UiLine::RoundEndedRecorded);
        } else if (failed) {
            said = Tell(lines->lines, UiLine::RoundFailedRecordFailed, {{"why", SaveText(lines->lines, written.error())}});
        } else {
            // What was taken out is not lost yet: the entry is still in the save, so the next start asks the Match again. The
            // lobby's one line has room for what the player can do, not for why as well.
            LogSaveFailure("what was taken out", written.error());
            said = Tell(lines->lines, UiLine::RoundRecordLater);
        }
        // Let go by the Match (the whole team failed, and the expedition ends with that; or its settlement came again in a
        // later leg's World): not a member any more either.
        if (written && sim->left) LeaveRoom(*origin, gateway);
        LeaveGame(request.Get(), std::move(said));
        return {};
    }
    entry->inSave = false;
    RoundSummary round{.title = Tell(lines->lines, failed ? UiLine::RoundFailed : UiLine::RoundExtracted), .cause = out.report.cause, .seconds = out.report.seconds,
                       .playersKilled = out.report.playersKilled, .items = ItemsOf(failed ? out.report.lost : written->body.items),
                       .deaths = deaths->On(out.world), .record = Tell(lines->lines, UiLine::RoundRecorded), .recorded = true};
    if (out.goesOn) {
        entry.Get() = NewEntry();
        deaths.Get() = MultiDeaths{};
        // The sends go on counting: the Sim World sends for each new count.
        now = HandInState{.sends = now.sends, .joined = true};
        returned->round = std::move(round);
        return {};
    }
    if (stays) {
        if (origin->takesCarried) {
            now.round = std::move(round);
        } else {
            WearWritten(worn.Get(), written->body.items);
            returned->round = std::move(round);
        }
        return {};
    }
    // The call goes on there (SendGatewayCalls), which the GatewayClient is carried to.
    LeaveRoom(*origin, gateway);
    std::string status = RoundStatus(lines->lines, round);
    request->next = GoOnAlone(lines->lines, *origin, after, std::move(status), std::move(round));
    return {};
}

// Frame World, a single player come from a multiplayer game: the call that game left behind (the leave of its room) goes on:
// the GatewayClient is carried from screen to screen, but sends and hears only while a screen updates it. Nobody waits for an
// answer here: a Gateway that is slow or away changes nothing of the game. No other single player's game sends: what the
// lobby still had waiting (a room to make) would be done with nobody there to hear it.
K::SystemResult SendGatewayCalls(K::Res<GameOrigin> origin, K::Res<WT::RealTime> real, K::ResMut<GatewayClient> gateway) {
    if (origin->screen == Screen::SoloGame && origin->afterMulti) static_cast<void>(gateway->Update(real->elapsed));
    return {};
}

// Frame World, multiplayer: an attempt of a ResumeMatch with no receipt to wait for -- the leg takes nothing, or the player's
// round there is settled -- has joined the game again once its Sim World plays the Match's leg. Of another Match it is
// over (an entry of the save is compared with it by HandIn; an id the cut-off game had not learnt says nothing).
K::SystemResult JoinAgain(K::Res<GameOrigin> origin, K::Res<ClientView> sim, K::Res<EntryCarried> entry, K::Res<MultiDeaths> deaths,
                         K::Res<InterfaceLines> lines, K::ResMut<HandInState> state, K::ResMut<ScreenRequest> request) {
    if (request.Read().next || !Attempting(*origin, state.Read()) || (origin->takesCarried && !state.Read().settled)) return {};
    if (!sim->connected || !sim->mismatch.same) return {};
    if (const std::uint64_t match = origin->resume->entry.match; match != 0 && sim->matchId != match) {
        EndAttempt(lines->lines, *origin, *entry, *deaths, state.Get(), request.Get(), Tell(lines->lines, UiLine::MatchOver));
        return {};
    }
    state->joined = true;
    return {};
}

// Frame World, multiplayer: an attempt of a ResumeMatch not answered by the flow's give-up (the entry's hold_seconds from
// the flow's start; an entry without them gives up at no time): the game is over for this Client (EndResume), also while
// the leave is being confirmed (there is nothing left to leave). Not once the leave began: it wrote the game's end.
K::SystemResult GiveUpAttempt(K::Res<GameOrigin> origin, K::Res<EntryCarried> entry, K::Res<MultiDeaths> deaths, K::Res<WT::RealTime> real,
                              K::Res<LeaveState> leave, K::Res<InterfaceLines> lines, K::ResMut<HandInState> state, K::ResMut<ScreenRequest> request) {
    if (request.Read().next || leave->started || !Attempting(*origin, state.Read())) return {};
    const std::optional<double>& hold = origin->resume->entry.holdSeconds;
    if (!hold || origin->resume->spent + real->elapsed < SecondsOf(*hold)) return {};
    EndAttempt(lines->lines, *origin, *entry, *deaths, state.Get(), request.Get(), Tell(lines->lines, UiLine::MatchGivenUp));
    return {};
}

// Frame World, multiplayer, Main/Last: a game left otherwise than by its settlement or a leave that wrote them (the
// connection's end, a failure) writes its deaths that are in the record (one write, the rest as it is), also from a leg that
// takes nothing: joined again there, it may still hold those of the raid it was cut off from. A game built again
// for the same Match is not left, nor one that goes to ResumeMatch (its deaths go along). A write that fails is logged
// and said after the next screen's status; it is not tried again.
K::SystemResult WriteDeathsOnLeave(K::Res<GameOrigin> origin, K::ResMut<ScreenRequest> request, K::Res<MultiDeaths> deaths, K::Res<InterfaceLines> lines,
                                   K::ResMut<HandInState> state) {
    const std::optional<ScreenChange>& next = request.Read().next;
    if (origin->screen != Screen::MultiGame || !next || next->screen == Screen::MultiGame || next->screen == Screen::ResumeMatch) return {};
    if (state.Read().settled || state.Read().deathsWritten || deaths->Recorded() == 0) return {};
    state->deathsWritten = true;
    const std::uint64_t count = deaths->Recorded();
    const auto written = RewriteSave(origin->savePath, [count](PlayerSave& save) { save.record.deaths += count; });
    if (!written) {
        LogSaveFailure("the game's deaths", written.error());
        ScreenChange& change = *request->next;
        change.status = WithNote(lines->lines, std::move(change.status),
                                 Tell(lines->lines, UiLine::MatchDeathsNotWritten, {{"why", SaveText(lines->lines, written.error())}}));
    }
    return {};
}

// What came with the connection's end, as it is told: a refusal of the Match's admission is the one its code names
// (match::DecodeAdmissionRefusal), anything else is as it came.
std::string DetailText(const N::DisconnectReason reason, const std::string& detail) {
    const auto refusal = reason == N::DisconnectReason::Refused ? match::DecodeAdmissionRefusal(detail) : std::nullopt;
    return refusal ? std::string(match::AdmissionRefusalName(*refusal)) : detail;
}

// Why the connection ended, for the log.
std::string EndNote(const N::DisconnectReason reason, const std::string& detail) {
    const std::string said = DetailText(reason, detail);
    return N::ToString(reason) + (said.empty() ? std::string() : ": " + said);
}

// The same for the player. fromRoom: the Match was reached through a room (the player chose no address to look at again).
std::string EndText(const present::UiLines& lines, const N::DisconnectReason reason, const std::string& detail, const bool fromRoom) {
    const std::string said = DetailText(reason, detail);
    switch (reason) {
    case N::DisconnectReason::Refused:
        return said.empty() ? Tell(lines, UiLine::EndRefused) : Tell(lines, UiLine::EndRefusedWhy, {{"detail", said}});
    case N::DisconnectReason::HandshakeTimeout: return Tell(lines, fromRoom ? UiLine::EndNoAnswerRoom : UiLine::EndNoAnswer);
    case N::DisconnectReason::Timeout: return Tell(lines, UiLine::EndTimeout);
    case N::DisconnectReason::ClosedByRemote: return Tell(lines, UiLine::EndClosedByMatch);
    case N::DisconnectReason::Closed: return Tell(lines, UiLine::EndClosed);
    default:
        return said.empty() ? Tell(lines, UiLine::EndOther, {{"reason", N::ToString(reason)}})
                            : Tell(lines, UiLine::EndOtherWhy, {{"reason", N::ToString(reason)}, {"detail", said}});
    }
}

// Whether the game content has the arena, team rule and stage (all by id).
bool Installs(const PW::GameContent& game, const std::string& arena, const std::string& teamRules, const std::string& stage) {
    return game.FindArena(arena) && game.FindTeamRules(teamRules) && game.FindStage(stage);
}

// The multiplayer game again, on the same connection and room, on another arena, team rule and stage: with its entry
// (save-loadout declaration 6.3 point 1: the same request and list), its deaths and the ResumeMatch it is an attempt of; or,
// its round settled, with that round's box to show.
ScreenChange GameAgainOn(const GameOrigin& from, const std::string& arena, const std::string& teamRules, const std::string& stage,
                         std::optional<EntryCarried> entry, const MultiDeaths& deaths, const HandInState& handIn, const WT::Nanoseconds elapsed) {
    ScreenChange change{.screen = Screen::MultiGame, .connect = from.connect, .room = from.room, .arena = arena, .teamRules = teamRules,
                        .expedition = from.expedition, .stage = stage, .round = handIn.round};
    CarryOn(change, std::move(entry), deaths, handIn);
    if (Attempting(from, handIn)) {
        change.resume = *from.resume;
        change.resume->spent += elapsed;
    }
    return change;
}

// Frame World: a map did not load (this World's picture or the Sim World's walls), the Match's content differs, the
// Match moved on to its next leg, or the connection ended (the Sim World's picture says so): back to where the game came from with the reason, noted for the
// program (FrameNotes). The Match plays another arena or team rule this Client has (a Match reached by its address): the
// game again on them, as a World plays one arena and one team rule (big-map declaration 15.3; map-is-map declaration
// 2.3). The same arena and team rule with other content (walls, rules) cannot be played: back with the reason. The game
// built again keeps its entry (save-loadout declaration 6.3 point 1: the same request and list, nothing handed in yet),
// its deaths and the ResumeMatch it is an attempt of.
// Multiplayer (disconnect-keep-seat declaration 4.7): a connection that timed out once the entry is in the save, or of a team
// that stays together, goes to ResumeMatch (entrance 1; a Match that closed or refused it does not: back to the lobby, the entry kept). An attempt of a
// ResumeMatch not answered yet: other content is over (EndResume); a connection's end is judged (JudgeAttemptEnd: over, or
// ResumeMatch again); a map that did not load, ResumeMatch again.
// While the leave is being confirmed (ConfirmsLeave) the screen is the player's to change: what ended the game is still
// there once the player goes back. Not so the Match's next leg, which is followed all the same: the others there wait for
// this player. A leave that began ends the game itself (LeaveByMenu), and follows nothing.
K::SystemResult LeaveOnEnd(K::Res<ClientView> sim, K::Res<PW::MapLoad> map, K::Res<GameOrigin> origin, K::Res<EntryCarried> entry,
                           K::Res<SoloEntry> solo, K::Res<MultiDeaths> deaths, K::Res<WT::RealTime> real, K::Res<GamePageState> page,
                           K::Res<LeaveState> leave, K::Res<InterfaceLines> lines, K::ResMut<HandInState> handIn, K::ResMut<FrameNotes> notes,
                           K::ResMut<ScreenRequest> request) {
    if (request.Read().next || leave->started) return {};
    // A settlement that came with the end is written first (WriteOutcome): what ended it is still there after.
    if (sim->outcome && sim->outcome->request == entry->request && !handIn.Read().settled) return {};
    if (ConfirmsLeave(page->Current()) && !sim->movedTo) return {};
    const GameOrigin& from = *origin;
    const bool attempt = Attempting(from, handIn.Read());
    const std::string& mapFailure = !map->failure.empty() ? map->failure : sim->mapLoad.failure;
    std::string reason;
    if (!mapFailure.empty()) {
        notes->map = mapFailure;
        reason = Tell(lines->lines, UiLine::EndMap, {{"why", mapFailure}});
        if (attempt) {
            request->next = ResumeChange(from, handIn.Read(), *entry, *deaths, *sim, real->elapsed, std::move(reason));
            return {};
        }
    } else if (sim->movedTo && from.screen == Screen::MultiGame && from.connect && from.game) {
        // The Match moved on to its next leg (safehouse-phase2 declaration E2-e): the game again on it (nothing handed
        // in on a leg that takes nothing: a leg that takes the carried items hands them in then).
        const ClientView::MatchLeg& leg = *sim->movedTo;
        if (Installs(*from.game, leg.arena, leg.teamRules, leg.stage)) {
            request->next = GameAgainOn(from, leg.arena, leg.teamRules, leg.stage, *entry, *deaths, handIn.Read(), real->elapsed);
            return {};
        }
        notes->mismatch = "the Match moved on to a leg this Client does not have: " + leg.arena + ", " + leg.teamRules + ", " + leg.stage;
        reason = Tell(lines->lines, UiLine::EndNextMap, {{"arena", leg.arena}, {"stage", leg.stage}});
        if (attempt) {
            EndAttempt(lines->lines, from, *entry, *deaths, handIn.Get(), request.Get(), std::move(reason));
            return {};
        }
    } else if (const PW::ContentMismatch& mismatch = sim->mismatch; mismatch.kind != PW::MismatchKind::None) {
        // The Match's leg with other content: not played (another leg is followed above, movedTo).
        notes->mismatch = mismatch.reason;
        reason = MismatchText(lines->lines, mismatch);
        if (attempt) {
            EndAttempt(lines->lines, from, *entry, *deaths, handIn.Get(), request.Get(), std::move(reason));
            return {};
        }
    } else if (sim->endCause) {
        notes->endReason = EndNote(*sim->endCause, sim->endDetail);
        reason = EndText(lines->lines, *sim->endCause, sim->endDetail, from.room != 0);
        if (attempt) {
            if (JudgeAttemptEnd(*sim->endCause, sim->endDetail) == ResumeVerdict::Ended) {
                EndAttempt(lines->lines, from, *entry, *deaths, handIn.Get(), request.Get(), std::move(reason));
            } else {
                request->next = ResumeChange(from, handIn.Read(), *entry, *deaths, *sim, real->elapsed, std::move(reason));
            }
            return {};
        }
        if (from.screen == Screen::MultiGame && (entry->inSave || from.staysTogether) && sim->endCause == N::DisconnectReason::Timeout) {
            request->next = ResumeChange(from, handIn.Read(), *entry, *deaths, *sim, real->elapsed, std::move(reason));
            return {};
        }
    } else {
        return {};
    }
    if (from.screen == Screen::SoloGame) {
        request->next = BackToEntrance(from, WithNote(lines->lines, std::move(reason), solo->problem));
        return {};
    }
    // The room is not left: the player is still its member, and may come back to the Match (the room gives a new
    // connect while the Match is on; the disconnect rules keep the place).
    request->next = ScreenChange{.screen = Screen::Lobby, .status = std::move(reason)};
    return {};
}

// The Systems others order against.
struct StashRefusedEntriesSystem final {
    static constexpr std::string_view kName = "object_fps_pvp.StashRefusedEntries";
};
struct EndSoloRoundSystem final {
    static constexpr std::string_view kName = "object_fps_pvp.EndSoloRound";
};
struct EvacuateSystem final {
    static constexpr std::string_view kName = "object_fps_pvp.Evacuate";
};
struct CountOwnDeathsSystem final {
    static constexpr std::string_view kName = "object_fps_pvp.CountOwnDeaths";
};
struct WriteReceiptSystem final {
    static constexpr std::string_view kName = "object_fps_pvp.WriteReceipt";
};
struct HandInSystem final {
    static constexpr std::string_view kName = "object_fps_pvp.HandIn";
};

} // namespace

std::string MismatchText(const present::UiLines& lines, const PW::ContentMismatch& mismatch) {
    switch (mismatch.kind) {
    case PW::MismatchKind::Rules: return Tell(lines, UiLine::EndContentRules, {{"rules", mismatch.matchTeamRules}});
    case PW::MismatchKind::Character: return Tell(lines, UiLine::EndContentCharacter);
    case PW::MismatchKind::ArenaData: return Tell(lines, UiLine::EndContentArena, {{"arena", mismatch.matchArena}});
    case PW::MismatchKind::Scene: return Tell(lines, UiLine::EndContentScene, {{"arena", mismatch.matchArena}});
    case PW::MismatchKind::Walls: return Tell(lines, UiLine::EndContentWalls, {{"arena", mismatch.matchArena}});
    case PW::MismatchKind::None: break;
    }
    return {};
}

std::string SoloWayOut(const GameOrigin& origin) {
    if (!LeavesForEntrance(origin)) return "撤離せずに戻る";
    return EntranceOf(origin) == Screen::Lobby ? "ロビーに戻る" : "部屋に戻る";
}

void RegisterGameEndTypes(O::WorldSetup& setup) { setup.Registrar().Resource<SoloEntry>({.name = "object_fps_pvp.SoloEntry"}); }

void BuildGameEnd(O::WorldSetup& setup) {
    K::Registrar& r = setup.Registrar();
    r.AddSystem<&LeaveOnEnd>(InUpdate("object_fps_pvp.LeaveOnEnd"));
    r.AddSystem<&StashRefusedEntries>(InUpdate(std::string(StashRefusedEntriesSystem::kName)));
    r.AddSystem<&Evacuate>(InUpdate(std::string(EvacuateSystem::kName), {StashRefusedEntriesSystem{}}));
    r.AddSystem<&EndSoloRound>(InUpdate(std::string(EndSoloRoundSystem::kName), {EvacuateSystem{}}));
    // After EndSoloRound: a round that is over goes before a departure, as at the Match (EndLeg).
    r.AddSystem<&EndSoloLeg>(InUpdate("object_fps_pvp.EndSoloLeg", {EvacuateSystem{}, TrackDepartureSystem{}, EndSoloRoundSystem{}}, {DepartureReady()}));
    r.Resource<EntryCarried>({.name = "object_fps_pvp.EntryCarried"});
    r.Resource<HandInState>({.name = "object_fps_pvp.HandInState"});
    r.Resource<MultiDeaths>({.name = "object_fps_pvp.MultiDeaths"});
    r.Resource<LeaveState>({.name = "object_fps_pvp.LeaveState"});
    r.AddSystem<&LeaveByMenu>(InUpdate("object_fps_pvp.LeaveByMenu", {EvacuateSystem{}, CountOwnDeathsSystem{}}));
    r.AddSystem<&CountOwnDeaths>(InUpdate(std::string(CountOwnDeathsSystem::kName)));
    r.AddSystem<&GiveUpAttempt>(InUpdate("object_fps_pvp.GiveUpAttempt", {WriteReceiptSystem{}}));
    r.AddSystem<&HandIn>(InUpdate(std::string(HandInSystem::kName)));
    r.AddSystem<&WriteReceipt>(InUpdate(std::string(WriteReceiptSystem::kName), {HandInSystem{}}));
    r.AddSystem<&SendGatewayCalls>(InUpdate("object_fps_pvp.SendGatewayCalls"));
    r.AddSystem<&WriteOutcome>(InUpdate(std::string(WriteOutcomeSystem::kName), {WriteReceiptSystem{}, CountOwnDeathsSystem{}}));
    r.AddSystem<&JoinAgain>(InUpdate("object_fps_pvp.JoinAgain", {WriteOutcomeSystem{}}));
    {
        K::SystemOptions deaths;
        deaths.name = "object_fps_pvp.WriteDeathsOnLeave";
        Mount(deaths, O::DefaultSchedules::frame, O::DefaultSchedules::last);
        r.AddSystem<&WriteDeathsOnLeave>(std::move(deaths));
    }
}

void BackToLobby(const GameOrigin& origin, K::ResMut<GatewayClient>& gateway, ScreenRequest& request, std::string status) {
    LeaveRoom(origin, gateway);
    request.next = ScreenChange{.screen = Screen::Lobby, .status = std::move(status)};
}

void PrepareGameEnd(K::World& world, const ScreenChange& change) {
    world.SetResource(SoloEntry{change.carried});
    world.SetResource(change.entry.value_or(EntryCarried{}));
    world.SetResource(HandInState{});
    world.SetResource(change.deaths);
    world.SetResource(LeaveState{});
}

} // namespace object_fps_pvp::client
