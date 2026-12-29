#pragma once

// What the Client shows of the interaction set and its kinds (interact-door declaration section 8):
//
// Sim (or Solo):
//   Main/Update   FocusInteraction  what the own player's view would use (world::FindInteraction: the Match's rule,
//                                   at the same end that holds the colliders), into InteractionFocus
// Frame:
//   Main/Update   ShowDoors         each door's picture swings toward its state (ui/doors.json's pace)
//
// The Sim World's picture carries the doors (DoorSnapshot; ApplyDoors) and the focus with what it says of itself
// (client/FocusCardView.hpp).

#include "client/ClientExchange.hpp"
#include "object_fps_pvp/client/ClientWorld.hpp"
#include "object_fps_pvp/present/SoundCues.hpp"

#include "engine/kernel/Kernel.hpp"
#include "engine/math/linear/Vec3.hpp"
#include "engine/orchestration/Orchestration.hpp"

#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

namespace object_fps_pvp::client {

// A sound at a place in the world, for PlaySounds (a door's state that changes).
using PlacedCue = std::pair<present::SoundCue, GYO::Engine::Math::Vec3>;

// Sim and Solo Worlds: what the interaction key can use as FindInteraction's ray meets it, gathered while it is wanted (the
// developer console shows it).
struct GatheredInteractables final {
    static constexpr bool kInSummary = false;
    bool wanted = false;
    std::optional<std::vector<InteractableSnapshot>> things;  // none: not gathered
};

// Sim and Solo Worlds: the focus (InteractionFocus), GatheredInteractables, and their Systems.
void BuildInteractionFocus(O::WorldSetup& setup);
// Of the Sim (or Solo) World, for its picture: every entity with a DoorShape, by ascending id; the focus.
[[nodiscard]] std::vector<DoorSnapshot> DoorsOf(K::World& world);
[[nodiscard]] std::optional<K::EntityId> FocusOf(const K::World& world);
// A door's answer to FaceOf: the key opens or shuts it; nothing said while the Match is not sending that door.
[[nodiscard]] std::optional<ActionFace> DoorFace(K::World& world, K::EntityId id, std::uint32_t action);

// Frame World: the doors' resource (in every screen, with the other Frame types), and their System (the game screen).
void RegisterDoorViewTypes(O::WorldSetup& setup);
void BuildDoorView(O::WorldSetup& setup);
// Frame World, the exchange in: a picture's doors. A door's state that changed since the last picture is heard (its cue
// appended); a door no longer in the picture goes.
void ApplyDoors(K::World& world, const WorldSnapshot& snapshot, std::vector<PlacedCue>& cues);

// ShowDoors as an order target (the occluders are gathered after it).
struct ShowDoorsSystem final {
    static constexpr std::string_view kName = "object_fps_pvp.ShowDoors";
};

} // namespace object_fps_pvp::client
