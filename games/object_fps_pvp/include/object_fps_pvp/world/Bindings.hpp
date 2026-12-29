#pragma once

// What happens to a thing of the scene, and what that has other things do (scene-binding declaration 4): an object of a
// scene file says it in its "on" (world/Scene.hpp), so a switch opens the door its author wrote and not one the switch
// knows of. The interaction key is one such event, "used"; what it does is the target's to say. Only "used" has an answer
// when nothing is written: the first of the thing's own actions.
//
//   FixedUpdate/PostUpdate RunBindings   the authority, after JudgeInteractions: each Interacted, then each SceneEvent of
//                                        the step before, as the Acts it is bound to. Each kind's System reads the Acts
//                                        at its own things, after it.
//
// A thing's own change is heard of in the next step (a switch turned in one, the door it opens in the next), and one that
// is asked the same twice in a step is asked once: things bound in a circle take a step each time round and never more of
// one, so they cannot hang a step.

#include "engine/kernel/Kernel.hpp"
#include "engine/orchestration/Orchestration.hpp"

#include <cstdint>
#include <string_view>
#include <vector>

namespace object_fps_pvp::world {

namespace K = GYO::Kernel;
namespace O = GYO::Engine::Orchestration;

// An event or an action is told by a number: 0 is "used" for every kind, whether or not it can be, and the others follow
// in its list's order (SceneKind::events); an action is its place in its kind's list, the first what using it does.
inline constexpr std::uint32_t kUsedEvent = 0;
inline constexpr std::uint32_t kFirstAction = 0;

// One thing asked to do one of its actions.
struct BoundAct final {
    K::EntityId target = 0;
    std::uint32_t action = kFirstAction;
    friend bool operator==(const BoundAct&, const BoundAct&) = default;
};
void HashValue(K::Hasher&, const BoundAct&);

// What one event asks for, in the file's order; none: it does nothing.
struct EventActs final {
    std::uint32_t event = kUsedEvent;
    std::vector<BoundAct> acts;
};

// What a thing's events are bound to, each event once and in ascending order; one not there is not written. Only on a
// thing whose object writes any. Not decision data: both ends read it from the same scene (the scene digest).
struct Bindings final {
    // Not a std::map: a component moves without throwing, and MSVC's std::map does not promise that (its move may allocate).
    std::vector<EventActs> events;
};
void HashValue(K::Hasher&, const Bindings&);

// What an event of a thing asks for (bindings: its own, nullptr: none written). The one rule of both ends: the authority
// carries it out, a Client says it before the key is pressed.
[[nodiscard]] std::vector<BoundAct> ActsOf(const Bindings* bindings, K::EntityId thing, std::uint32_t event);

// Something that happened to a thing of the scene, sent by its kind's System when it did (a decision message).
struct SceneEvent final {
    K::EntityId object = 0;
    std::uint32_t event = 0;
};

// A thing asked to do something in this step (a decision message; in the order asked for). actor: the player that used
// what asked it; 0: nobody, it follows from another thing's change.
struct Act final {
    K::EntityId actor = 0;
    K::EntityId target = 0;
    std::uint32_t action = kFirstAction;
};

// The System as an order target (a kind's System runs after it), and its registration: Bindings, SceneEvent and Act.
struct RunBindingsSystem final {
    static constexpr std::string_view kName = "RunBindings";
};
void RegisterBindings(O::WorldSetup& setup);

} // namespace object_fps_pvp::world
