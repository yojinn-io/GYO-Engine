#pragma once

// The Client's part of a stage where the player wears the save's carried items (sim::CarriedEntry::Worn;
// world/WearItems.hpp; pvp-safehouse-body declaration 4.4). The save is the one place the items are; whenever the Client
// wrote its carried list, it says the whole list to the World that plays the game (WearCarried), and says it again
// while what the player carries there is not that list (a message the net did not take is not sent again by itself).
//
//   Frame World   Main/Update   SayWornSave   the save read once the World is there, its list said; said again as needed
//   Sim, Solo     Main/Update   SendWornList  one WearCarried for each count of sends asked through the exchange

#include "client/ClientExchange.hpp"
#include "client/GameOrigin.hpp"

#include "engine/kernel/Kernel.hpp"
#include "engine/orchestration/Orchestration.hpp"
#include "engine/world_time/TimeTypes.hpp"

#include <cstdint>
#include <optional>
#include <vector>

namespace object_fps_pvp::client {

namespace O = GYO::Engine::Orchestration;

// Frame World: the carried list as this Client last read or wrote it (none: not read yet, or it did not read), and how
// many times it was asked to be sent.
struct WornSave final {
    static constexpr bool kInSummary = false;
    bool read = false;
    bool changed = false;  // since the last send
    std::optional<std::vector<world::CarriedItem>> list;
    std::vector<world::CarriedItem> expected;  // what the player carries once it wears the list (world::WornList)
    std::uint64_t sends = 0;
    GYO::Engine::WorldTime::Nanoseconds lastSent = 0;
};

// The save's carried list as this Client just wrote or read it: said to the World this frame or the next when it is
// another than the last, where the stage's players wear the save's items.
void WearWritten(WornSave& worn, const std::vector<world::CarriedItem>& carried);

// The game screen's Frame World.
void BuildWornSave(O::WorldSetup& setup);
// Its exchange out: the list for the World that plays the game, when a send was asked.
void AskWornSave(ClientExchange& exchange, const GYO::Kernel::World& world);

// The Sim or Solo World, and its exchange in.
void BuildWornSends(O::WorldSetup& setup);
void TakeWornSave(ClientExchange& exchange, GYO::Kernel::World& world);

} // namespace object_fps_pvp::client
