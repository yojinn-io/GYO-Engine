#pragma once

// What the Client shows of the interaction set and its kinds (interact-door declaration section 8):
//
// Sim (or Solo):
//   Main/Update   FocusInteraction  what the own player's view would use (world::FindInteraction: the Match's rule,
//                                   at the same end that holds the colliders), into InteractionFocus
// Frame:
//   Main/Update   ShowDoors         each door's picture swings toward its state (ui/doors.json's pace)
//                 PromptDoors       the focus card when the focus is a door (FocusPromptSet: before ShowFocusCard)
//
// The Sim World's picture carries the doors (DoorSnapshot) and the focus; the Frame World applies them (ApplyDoors).

#include "client/ClientExchange.hpp"
#include "object_fps_pvp/client/ClientWorld.hpp"
#include "object_fps_pvp/present/SoundCues.hpp"

#include "engine/kernel/Kernel.hpp"
#include "engine/math/linear/Vec3.hpp"
#include "engine/orchestration/Orchestration.hpp"

#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace object_fps_pvp::client {

// A sound at a place in the world, for PlaySounds (a door's state that changes).
using PlacedCue = std::pair<present::SoundCue, GYO::Engine::Math::Vec3>;

// Sim and Solo Worlds: the focus (InteractionFocus) and its System.
void BuildInteractionFocus(O::WorldSetup& setup);
// Of the Sim (or Solo) World, for its picture: every entity with a DoorShape, by ascending id; the focus.
[[nodiscard]] std::vector<DoorSnapshot> DoorsOf(K::World& world);
[[nodiscard]] std::optional<K::EntityId> FocusOf(const K::World& world);

// Frame World: the resources (in every screen, with the other Frame types; the focus card and the interface's texts
// too), and the Systems (the game screen).
void RegisterDoorViewTypes(O::WorldSetup& setup);
// BuildDoorView also declares FocusPromptSet: before the other kinds' Build*View, which join it.
void BuildDoorView(O::WorldSetup& setup);
// Frame World, the exchange in: a picture's doors and focus. A door's state that changed since the last picture is
// heard (its cue appended); a door no longer in the picture goes.
void ApplyDoors(K::World& world, const WorldSnapshot& snapshot, std::vector<PlacedCue>& cues);

// The focus card's action and info lines as the focus's kind says them (each written only when it changed; info: at most
// present::kFocusCardInfoLines).
void WriteCard(K::ResMut<FocusCard>& card, std::string action, std::vector<std::string> info);
// The focus card at a holder that stands there and is searched (a corpse, a loot chest; world::InteractKindOf): the
// interaction key searches it; the one the own player searches: nothing, and the card says it is being searched. No info
// line: what one would say is not decided (inventory-i4-corpse-search declaration 4.5).
void WriteSearchCard(K::ResMut<FocusCard>& card, const present::UiLines& lines, bool searching);

// The Systems that say what the interaction key does at the focus, one a kind of thing the focus can be: each writes the
// focus card when the focus is of its kind. The focus is one target, so at most one of them writes and their order does
// not matter; ShowFocusCard runs after them all. A new kind's System joins it.
struct FocusPromptSet final : K::SetLabel {
    static constexpr std::string_view kName = "object_fps_pvp.FocusPrompts";
};
// Such a System's options (Frame World, Main/Update, in the set).
[[nodiscard]] K::SystemOptions FocusPrompt(std::string name);
// ShowDoors as an order target (the occluders are gathered after it).
struct ShowDoorsSystem final {
    static constexpr std::string_view kName = "object_fps_pvp.ShowDoors";
};

} // namespace object_fps_pvp::client
