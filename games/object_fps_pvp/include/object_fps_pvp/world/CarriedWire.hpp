#pragma once

// The hand-in's messages (save-loadout declaration 6.3, 6.5), the same codecs at both ends:
//
//   HandInCarried    Client -> Match (net ClientMessage)  this entry's request and the list it carries in
//   CarriedReceived  Match -> the Client that handed in   the receipt: whether its player was made from that list, and
//                    (net ServerMessage)                  the entries it refused
//   CarriedOut       Match -> the player's Client         the settlement: what the player carries out
//   EndRound         a World message at the Match         the game or the map's rules end a player's game (SettleRounds)
//
// The two replies carry the Peer they go to (peer), which is not on the wire: a ServerMessage's recipient sees only the
// message. Item ids and slot names go on the wire as text (a refused entry may name an id the Match's tables lack), at
// most sim::kMaxItemIdBytes and sim::kMaxSlotBytes; a list holds at most 65535 entries. These are the wire's limits,
// not the game's numbers.

#include "object_fps_pvp/world/Carried.hpp"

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
    std::uint64_t request = 0;
    std::vector<CarriedItem> items;
    friend bool operator==(const HandInCarried&, const HandInCarried&) = default;
};

// An entry of a handed-in list the Match did not make: its place in the list (0: the first) and why.
struct RefusedEntry final {
    std::uint32_t index = 0;
    std::string reason;
    friend bool operator==(const RefusedEntry&, const RefusedEntry&) = default;
};

// Match -> the Client that handed in (peer). intact: the player this connection controls was made from the list of
// this request; refused: the entries of that list it refused.
struct CarriedReceived final {
    K::EntityId peer = 0;
    std::uint64_t request = 0;
    bool intact = false;
    std::vector<RefusedEntry> refused;
    friend bool operator==(const CarriedReceived&, const CarriedReceived&) = default;
};

// Match -> the settled player's Client (peer): the request it entered with, the entries the entry refused (as its
// receipt said: a Client that missed the receipt takes them from here), and what the player carries out.
struct CarriedOut final {
    K::EntityId peer = 0;
    std::uint64_t request = 0;
    std::vector<RefusedEntry> refused;
    std::vector<CarriedItem> items;
    friend bool operator==(const CarriedOut&, const CarriedOut&) = default;
};

// The game of the user's player ends now (save-loadout decision G1): written by the game's or the map's rules (nobody
// in the shipped game yet: the tests write it); SettleRounds settles it at the Match.
struct EndRound final {
    std::uint64_t userId = 0;
};

// Messages, not decision data: nothing of them is hashed (net's FromPeer<M> asks M's HashValue).
inline void HashValue(K::Hasher&, const HandInCarried&) {}
inline void HashValue(K::Hasher&, const CarriedReceived&) {}
inline void HashValue(K::Hasher&, const CarriedOut&) {}
inline void HashValue(K::Hasher&, const EndRound&) {}

[[nodiscard]] GYO::Engine::Net::Codec<HandInCarried> HandInCarriedCodec();
[[nodiscard]] GYO::Engine::Net::Codec<CarriedReceived> CarriedReceivedCodec();
[[nodiscard]] GYO::Engine::Net::Codec<CarriedOut> CarriedOutCodec();

// Registers the four messages, and the three on the wire with the net Module (HandInCarried as a client message, the
// two replies as server messages sent to their peer). Every networked end calls it, in the same place of its
// registrations.
void RegisterCarriedWire(GYO::Engine::Orchestration::WorldSetup& setup);

} // namespace object_fps_pvp::world
