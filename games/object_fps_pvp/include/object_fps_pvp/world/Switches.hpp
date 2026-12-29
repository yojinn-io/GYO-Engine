#pragma once

// The switches (scene-binding declaration 4.3): scene fixtures (world/Fixtures.hpp) that are on or off. A switch knows
// nothing of what it is for: that is what its author binds to its events (world/Bindings.hpp).
//
//   FixedUpdate/PostUpdate OperateSwitches  the authority, after RunBindings: the Acts at a switch turn it; one that is
//                                           not as it was at the step's start sends its event

#include "engine/kernel/Kernel.hpp"
#include "engine/math/linear/Vec3.hpp"
#include "engine/orchestration/Orchestration.hpp"

#include <cstdint>

namespace object_fps_pvp::world {

namespace K = GYO::Kernel;
namespace O = GYO::Engine::Orchestration;

// On (1) or off (0). Decision data, replicated (Codec 1).
struct SwitchState final {
    std::uint8_t on = 0;
    friend bool operator==(const SwitchState&, const SwitchState&) = default;
};
void HashValue(K::Hasher&, const SwitchState&);

// Its color while it is on (off: its FixtureShape's). The picture's: not in the scene digest.
struct SwitchLight final {
    GYO::Engine::Math::Vec3 on{};
};
void HashValue(K::Hasher&, const SwitchLight&);

// Its kind's actions, by their places, and events, by their numbers (world/Fixtures.cpp SwitchesKind).
enum class SwitchAction : std::uint32_t { Toggle, TurnOn, TurnOff };
enum class SwitchEvent : std::uint32_t { TurnedOn = 1, TurnedOff };
// Whether a switch asked to do it is to be on (on: it is). As OpenAfter (world/Doors.hpp), the rule of both ends.
[[nodiscard]] constexpr bool OnAfter(const SwitchAction action, const bool on) { return action == SwitchAction::Toggle ? !on : action == SwitchAction::TurnOn; }

// Registers SwitchState, SwitchLight and OperateSwitches.
void RegisterSwitches(O::WorldSetup& setup);

} // namespace object_fps_pvp::world
