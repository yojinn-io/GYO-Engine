#pragma once

// The hand-in's messages (save-loadout declaration 6.3, 6.5) and the leave's (17.6), the same codecs at both ends:
//
//   HandInCarried    Client -> Match (net ClientMessage)  this entry's request and the list it carries in
//   CarriedReceived  Match -> the Client that handed in   the receipt: whether its player was made from that list, and
//                    (net ServerMessage)                  the entries it refused
//   CarriedOut       Match -> the player's Client         the settlement: how its round ended and what it carries out
//   EndRound         a World message at the Match         the game or the map's rules end a player's game (SettleRounds)
//   WearCarried      Client -> Match (net ClientMessage)  what the player wears where the stage says so (WearItems.hpp)
//   LeaveMatch       Client -> Match (net ClientMessage)  the player leaves this match (who: the connection's user)
//   LeftMatch        Match -> the Client that left        the Match let its player depart (LeaveOnRequest)
//                    (net ServerMessage)
//
// The replies carry the Peer they go to (peer), which is not on the wire: a ServerMessage's recipient sees only the
// message. Item ids and slot names go on the wire as text (a refused entry may name an id the Match's tables lack), at
// most sim::kMaxItemIdBytes and sim::kMaxSlotBytes; a list is a tree (each item with what is inside it), at most
// kMaxCarriedDepth deep and kMaxCarriedItems items in all, and a list of refusals holds at most 65535. These are the
// wire's limits, not the game's numbers.

#include "object_fps_pvp/world/Carried.hpp"
#include "object_fps_pvp/world/RoundEnd.hpp"
#include "object_fps_pvp/world/RoundReport.hpp"

#include "engine/kernel/Kernel.hpp"
#include "engine/net/Codec.hpp"
#include "engine/orchestration/Orchestration.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace object_fps_pvp::world {

// A refusal's reason on the wire is cut to this many bytes (at a code point).
inline constexpr std::size_t kMaxRefusalReasonBytes = 256;

// Client -> Match: the entry's request (drawn once by the Client for this game; a resend keeps it) and its list.
struct HandInCarried final {
    // This and the messages below: not decision data, not in the World summary (nor is net's FromPeer<M> of them).
    static constexpr bool kInSummary = false;
    std::uint64_t request = 0;
    std::vector<CarriedItem> items;
    friend bool operator==(const HandInCarried&, const HandInCarried&) = default;
};

// The whole list the player wears (pvp-safehouse-body declaration 4.2): sent again or one missed on the way, the latest is
// all there is to know. Unlike a hand-in nothing leaves the save, so there is no request and no receipt.
struct WearCarried final {
    static constexpr bool kInSummary = false;
    std::vector<CarriedItem> items;
    friend bool operator==(const WearCarried&, const WearCarried&) = default;
};

// An entry of a handed-in list the Match did not make: its place in the tree, in pre-order (0: the first; each item
// before what is inside it), and why.
struct RefusedEntry final {
    std::uint32_t index = 0;
    std::string reason;
    friend bool operator==(const RefusedEntry&, const RefusedEntry&) = default;
};

// Match -> the Client that handed in (peer). intact: the player this connection controls was made from the list of
// this request; refused: the entries of that list it refused.
struct CarriedReceived final {
    static constexpr bool kInSummary = false;
    K::EntityId peer = 0;
    std::uint64_t request = 0;
    bool intact = false;
    std::vector<RefusedEntry> refused;
    friend bool operator==(const CarriedReceived&, const CarriedReceived&) = default;
};

// Match -> the settled player's Client (peer): the request it entered with, the entries the entry refused (as its
// receipt said: a Client that missed the receipt takes them from here), what the player carries out, how its round
// ended (a failed one carries out nothing), what the page after it says of it, the Match World it was settled in (net's
// generation) and whether that leg is in the player's record (CountsInRecord), and whether the player goes on in the
// World that sends it, with a new entry (TakeHandIns; in the same message: a LeftMatch may come later than this).
struct CarriedOut final {
    static constexpr bool kInSummary = false;
    K::EntityId peer = 0;
    std::uint64_t request = 0;
    std::vector<RefusedEntry> refused{};
    std::vector<CarriedItem> items{};
    RoundResult result = RoundResult::Extracted;
    RoundReport report{};
    std::uint32_t world = 0;
    bool counted = false;
    bool goesOn = false;
    friend bool operator==(const CarriedOut&, const CarriedOut&) = default;
};

// The game of the user's player ends now (save-loadout decision G1): written by the game's or the map's rules (EndLeg,
// once the leg ended or the player's round is over: world/PvpWorld.hpp); SettleRounds settles it at the Match. Extracted:
// the player takes out what it carries (setting off from a leg too). Failed: nothing, and what it holds stays as the
// death rules say (as a player that leaves the match by itself).
struct EndRound final {
    static constexpr bool kInSummary = false;
    std::uint64_t userId = 0;
    RoundResult result = RoundResult::Extracted;
};

// Client -> Match: the player leaves this match for good (the menu's leave; disconnect-keep-seat declaration 4.11). No
// field: the connection's user is who leaves (net's FromPeer::userId), never a value the Client sends.
struct LeaveMatch final {
    static constexpr bool kInSummary = false;
    friend bool operator==(const LeaveMatch&, const LeaveMatch&) = default;
};

// Match -> the Client that left (peer): its leave is done (or was done before). Also to one whose round is settled and whose
// match goes nowhere from here (MoveOnTogether).
struct LeftMatch final {
    static constexpr bool kInSummary = false;
    K::EntityId peer = 0;
    friend bool operator==(const LeftMatch&, const LeftMatch&) = default;
};

// A tree of carried items on the wire, for every message that carries one (kMaxCarriedDepth, kMaxCarriedItems). A read
// returns false for one the wire does not carry.
void WriteCarried(GYO::Engine::Net::NetWriter& writer, const std::vector<CarriedItem>& items);
[[nodiscard]] bool ReadCarried(GYO::Engine::Net::NetReader& reader, std::vector<CarriedItem>& items);

[[nodiscard]] GYO::Engine::Net::Codec<HandInCarried> HandInCarriedCodec();
[[nodiscard]] GYO::Engine::Net::Codec<WearCarried> WearCarriedCodec();
[[nodiscard]] GYO::Engine::Net::Codec<CarriedReceived> CarriedReceivedCodec();
[[nodiscard]] GYO::Engine::Net::Codec<CarriedOut> CarriedOutCodec();
[[nodiscard]] GYO::Engine::Net::Codec<LeaveMatch> LeaveMatchCodec();
[[nodiscard]] GYO::Engine::Net::Codec<LeftMatch> LeftMatchCodec();

// (WearCarried is registered by RegisterWearItems.)
// Registers the six messages, and the five on the wire with the net Module (HandInCarried and LeaveMatch as client
// messages, the replies as server messages sent to their peer). Every networked end calls it, in the same place of its
// registrations.
void RegisterCarriedWire(GYO::Engine::Orchestration::WorldSetup& setup);

} // namespace object_fps_pvp::world
