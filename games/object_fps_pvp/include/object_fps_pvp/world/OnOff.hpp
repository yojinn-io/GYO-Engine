#pragma once

// What is on or off in a scene, and several things that are so as one (linked-state declaration 4): a door is open or
// shut, a switch on or off, and a switch whose object says "state": {"of": <the door>} has the door's -- whichever of them
// is turned, the others are too. No kind is named here: a kind that says it is on or off (SceneKind::onOff) has it all.
//
//   FixedUpdate/PostUpdate SettleOnOff   the authority, after RunBindings (world/Bindings.hpp) and what writes OnOffHeld: the
//                                        step's Acts say how the thing followed is to be, and each thing that is not so
//                                        turns, in that step, unless it is held back; then it turns once it is not
//
// Two are kept: how a thing is to be (OnOffWanted, one for all that follow the same) and how it is (OnOffState, each its own).
// They differ only while something holds a thing back: the switch is on, and the door waits for who stands in its way.
// A thing is turned by an Act, never by writing its OnOffState: the next step has it be as wanted again.

#include "object_fps_pvp/world/Bindings.hpp"

#include "engine/kernel/Kernel.hpp"
#include "engine/orchestration/Orchestration.hpp"

#include <cstdint>
#include <optional>
#include <string_view>

namespace object_fps_pvp::world {

namespace K = GYO::Kernel;
namespace O = GYO::Engine::Orchestration;

// How it is: on or open (1), off or shut (0). Decision data, replicated (Codec 1).
struct OnOffState final {
    std::uint8_t on = 0;
    friend bool operator==(const OnOffState&, const OnOffState&) = default;
};
void HashValue(K::Hasher&, const OnOffState&);

// The rest is the authority's: a Client has what its scene put, and does not read it.

// How it, and all that follow it, are to be. On a thing that follows no other.
struct OnOffWanted final {
    bool on = false;
};
void HashValue(K::Hasher&, const OnOffWanted&);
// It is to be as that thing is to be (which follows no other).
struct OnOffFollows final {
    K::EntityId thing = 0;
};
void HashValue(K::Hasher&, const OnOffFollows&);
// Whether it cannot turn from how it is now: its kind's System says so in each step, before SettleOnOffSystem. A thing
// without one is never held back.
struct OnOffHeld final {
    bool held = false;
};
void HashValue(K::Hasher&, const OnOffHeld&);

// A thing's first actions, by their places (a kind may have more of its own behind them), and its first events, by their
// numbers: what the lists of a kind that is on or off begin with (MakeOnOff).
enum class OnOffAction : std::uint32_t { Toggle, TurnOn, TurnOff };
inline constexpr std::uint32_t kOnOffActions = static_cast<std::uint32_t>(OnOffAction::TurnOff) + 1;
enum class OnOffEvent : std::uint32_t { TurnedOn = kUsedEvent + 1, TurnedOff };
// How a thing asked to do its action of that place is to be (on: it is on); none: the action is its kind's own and does not
// turn it. The rule of both ends: a Client says by it what will change.
[[nodiscard]] constexpr std::optional<bool> OnAfter(const std::uint32_t action, const bool on) {
    if (action >= kOnOffActions) return std::nullopt;
    const auto asked = static_cast<OnOffAction>(action);
    return asked == OnOffAction::Toggle ? !on : asked == OnOffAction::TurnOn;
}

// How a thing starts: on or off, and the thing it follows (0: none).
struct OnOffStart final {
    bool on = false;
    K::EntityId follows = 0;
};
void PutOnOff(K::World& world, K::EntityId thing, const OnOffStart& start);

// The System as an order target (what writes OnOffHeld runs before it), and its registration with the components.
struct SettleOnOffSystem final {
    static constexpr std::string_view kName = "SettleOnOff";
};
void RegisterOnOff(O::WorldSetup& setup);

} // namespace object_fps_pvp::world
