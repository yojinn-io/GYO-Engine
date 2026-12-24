#pragma once

// What the players wear of the save (pvp-safehouse-body declaration 4.3): on a stage whose entry rules say worn
// (sim::CarriedEntry::Worn) the save stays the one place the items are, and a player wears a copy of its carried list.
// Each list its Client says (WearCarried) makes what the player carries the same as the list; nothing else there moves
// an item or a round, and nothing worn is ever written back, so what goes wrong here is only seen, never lost or
// doubled.
//
//   TakeWornLists       the Match, Main/Update       each WearCarried of a connection that controls a player (PvpWorld.cpp)
//   TakeLocalWornLists  a Local World, Main/PostUpdate  each its own Client sent
//   WearItems           the authority, FixedUpdate/PostUpdate in ItemMoveSet, after MoveItems

#include "object_fps_pvp/world/Carried.hpp"
#include "object_fps_pvp/world/ItemTree.hpp"

#include "engine/kernel/Kernel.hpp"
#include "engine/orchestration/Orchestration.hpp"

#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

namespace object_fps_pvp::world {

// Each user's latest list not worn yet (it waits for the user's player). As a Resource, never decision data.
struct WornLists final {
    static constexpr bool kInSummary = false;
    std::map<std::uint64_t, std::vector<CarriedItem>> byUser;
};

// An item a player carries, with its magazine's rounds (none: it has none).
struct WornItem final {
    HeldEntry entry;
    std::optional<std::uint32_t> rounds;
};

// How the items a player carries become a plan's: which of them each planned item is (0: none, it is made), and those
// that are none of them (they go).
struct WearPlan final {
    std::vector<K::EntityId> stays;
    std::vector<K::EntityId> gone;
};
// The same items stay the same entities, so the weapon in hand is not drawn anew for a box of nails bought. In turn:
// what is in its place with the same rounds and count; the same item with the same rounds and count from another place
// (rounds first: two weapons of a kind that changed places are told apart by them, or the hand would stay with the
// slot); a stack in its place whose count changed. Two alike in all of it cannot be told apart: they stay where they are.
[[nodiscard]] WearPlan PlanWear(const CarriedPlan& plan, K::EntityId player, std::span<const WornItem> worn);

// What a player that wears the list carries (its CarriedOf): the list without the entries PlanCarried refuses, each level
// in its slots' order. A Client tells by it whether its list was worn.
[[nodiscard]] std::vector<CarriedItem> WornList(const GameRules& rules, std::uint64_t userId, std::span<const CarriedItem> list);

struct WearItemsSystem final {
    static constexpr std::string_view kName = "WearItems";
};

// Registers WearCarried (on the wire a client message on the match flow's channel), WornLists, WearItems and, at a Local
// World, TakeLocalWornLists.
void RegisterWearItems(GYO::Engine::Orchestration::WorldSetup& setup);

} // namespace object_fps_pvp::world
