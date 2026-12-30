#pragma once

// How a game ends in the game screen's Frame World, and what the player's save is written then: the single player's
// settlement, multiplayer's entry, hand-in, receipt, outcome and leave, and the way back to the screen the game came from.
// What each System does and when: ClientWorld.hpp (LeaveOnEnd, StashRefusedEntries .. WriteDeathsOnLeave).

#include "client/GameOrigin.hpp"
#include "object_fps_pvp/client/ClientWorld.hpp"
#include "object_fps_pvp/client/Screens.hpp"
#include "object_fps_pvp/world/PvpWorld.hpp"

#include "engine/kernel/Kernel.hpp"
#include "engine/orchestration/Orchestration.hpp"
#include "engine/world_time/TimeTypes.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace object_fps_pvp::client {

namespace K = GYO::Kernel;
namespace O = GYO::Engine::Orchestration;
namespace PW = object_fps_pvp::world;
namespace WT = GYO::Engine::WorldTime;

// The hand-in of a multiplayer game, as the Frame World follows it: whether the first send was asked (the save's entry
// written before it), when the first and the last were asked (RealTime), how many were asked (the Sim World sends one
// for each), whether this connection's receipt came (no more sends), whether an attempt of a ResumeMatch has joined the
// game again (its receipt came, or it has nothing to hand in: JoinAgain), whether the game was settled or its deaths
// written (once), and the round settled here while the others are waited for (WriteOutcome).
struct HandInState final {
    static constexpr bool kInSummary = false;
    bool sent = false;
    WT::Nanoseconds firstSent = 0;
    WT::Nanoseconds lastSent = 0;
    std::uint64_t sends = 0;
    bool answered = false;
    bool joined = false;
    bool settled = false;
    bool deathsWritten = false;
    std::optional<RoundSummary> round{};
};

// The player's round is settled and its team's is not: it waits for them, on the Waiting page or, joined again with no
// picture of the game to come, on the loading screen.
[[nodiscard]] inline bool WaitsForTeam(const HandInState& handIn, const ClientView& sim) noexcept { return handIn.settled && sim.teamWait.has_value(); }

// Whether the player stays in the match once its settlement came: the Match says that it goes on here (which it may say
// before it is known here who is waited for: the two come apart), the others are waited for, or nothing is carried on this stage.
[[nodiscard]] inline bool StaysInMatch(const PW::CarriedOut& out, const ClientView& sim, const bool takesCarried) noexcept {
    return out.goesOn || (sim.teamWait && !sim.left) || !takesCarried;
}

// The menu's leave of a multiplayer game (disconnect-keep-seat declaration 4.11): whether it began (the save written),
// when its first and last LeaveMatch were asked (RealTime) and how many, and why the save could not be written (the
// player stays in the game then).
struct LeaveState final {
    static constexpr bool kInSummary = false;
    bool started = false;
    WT::Nanoseconds firstSent = 0;
    WT::Nanoseconds lastSent = 0;
    std::uint64_t sends = 0;
    std::string problem;
};

// Orders against the settlement's write.
struct WriteOutcomeSystem final {
    static constexpr std::string_view kName = "object_fps_pvp.WriteOutcome";
};

// What the player reads for a content mismatch (world::ContentMismatch says what differs; the words are the Client's).
[[nodiscard]] std::string MismatchText(const present::UiLines& lines, const PW::ContentMismatch& mismatch);

// The pause's way out, as Evacuate takes it and as the document's way_out names it (which has the words of each).
// Multiplayer: the leave. Single player: back to the room (the lobby, come from a multiplayer game) from the leg the
// expedition starts over at (a safehouse) or a stage that takes nothing; the round given up otherwise.
[[nodiscard]] std::string WayOutName(const GameOrigin& origin);

// A multiplayer game with nothing in the save is left for the lobby. The player leaves the room too (it gives no connect any
// more: a later game is a new room); the call goes on in the lobby, which the GatewayClient is carried to.
void BackToLobby(const GameOrigin& origin, K::ResMut<GatewayClient>& gateway, ScreenRequest& request, std::string status);

// Frame World: the types (in every screen, with the other Frame types); the Systems (the game screen); and what its
// prepare function puts (what the game was entered with, change's: the list, the entry and the deaths so far).
void RegisterGameEndTypes(O::WorldSetup& setup);
void BuildGameEnd(O::WorldSetup& setup);
void PrepareGameEnd(K::World& world, const ScreenChange& change);

} // namespace object_fps_pvp::client
