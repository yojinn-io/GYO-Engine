#pragma once

// StepPicking (docs/architecture/target/v2/picking.zh-Hant.md): one frame of Bevy's generate_hovermap followed by
// pointer_events (hover.rs:141-170; events.rs:816-1312), as a pure function: no World, no clock, no file (Design
// Invariant PK-1). The same state and input give the same events in the same order.

#include <functional>
#include <optional>
#include <span>
#include <vector>

#include "engine/picking/Events.hpp"
#include "engine/picking/Hits.hpp"
#include "engine/picking/PickingState.hpp"
#include "engine/picking/Pointer.hpp"

namespace GYO::Engine::Picking {

// The values StepPicking uses. Filled only from data (Design Invariant PK-5): world_picking reads the Engine's default
// file and the author's into PickingSettings, whose gesture part this is. No default values here.
struct GestureSettings final {
    float dragThreshold;               // logical pixels; a press becomes a drag once it moves further than this
    Time::Duration multiClickInterval; // presses closer than this count up
};

// What StepPicking reads of the World; world_picking fills it from Query<ChildOf> and Query<Pickable>.
struct EntityLookup final {
    std::function<std::optional<Kernel::EntityId>(Kernel::EntityId)> parentOf; // nullopt: no parent, or gone
    std::function<std::optional<Pickable>(Kernel::EntityId)> pickableOf;       // nullopt: no Pickable
};

struct StepInput final {
    std::span<const PointerInput> inputs; // this frame's, in the order they happened
    std::span<const PointerHits> hits;    // this frame's, from every backend
    const EntityLookup& lookup;
    const GestureSettings& settings;
};

// One frame: updates state and returns the events in the order they are to be delivered.
[[nodiscard]] std::vector<PickingEvent> StepPicking(PickingState& state, const StepInput& input);

// Every pointer that is somewhere cancelled at its place, in PointerId order, as by a frame of one Cancel each and no
// hits: its drags end cancelled, its presses are forgotten, its hover is left and PointerCancelled goes to what it
// hovered (world_picking's frame that picking stops).
[[nodiscard]] std::vector<PickingEvent> CancelPointers(PickingState& state, const EntityLookup& lookup);

} // namespace GYO::Engine::Picking
