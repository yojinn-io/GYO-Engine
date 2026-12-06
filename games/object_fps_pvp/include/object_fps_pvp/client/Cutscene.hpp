#pragma once

// The cutscene of the own player's departure (cutscene product-deploy-shot): the names its timelines and the Client's
// code share, where it is (a state of the game screen's Frame World) and whether its skip is offered. The Systems are
// src/client/DepartureView.hpp's.

#include "engine/state_machine/StateMachine.hpp"
#include "engine/state_machine/Traits.hpp"

#include <array>
#include <cstdint>
#include <string_view>

namespace object_fps_pvp::client {

// Where the own player's departure's cutscene is. None: not set off. Waiting: set off, its gate's timeline not finished
// loading (the controls are locked from here on, J9). Playing: it plays from its start (J5-J12, J20). Ended: played to
// its end or skipped; its camera stays where it ended until the game ends. Without: set off with none to play (its gate
// names none, or its timeline failed to load, J16). Ended and Without are the same for what follows: the default
// progress bar until the Client is ready to go on (DepartureLoad).
enum class Cutscene : std::uint8_t { None, Waiting, Playing, Ended, Without };

// The names a departure's timeline binds (TimelineBindings): the cutscene's camera and the gate set off from.
inline constexpr std::string_view kCutsceneCameraBinding = "cutscene_camera";
inline constexpr std::string_view kCutsceneGateBinding = "gate";
// The kind of a timeline's segment tracks that play sounds: each segment's asset is the clip, its payload the volume
// group (audio/sfx.json's groups) it is sent in.
inline constexpr std::string_view kCutsceneSoundTrack = "sound";
// What the HUD says while the skip is offered.
inline constexpr std::string_view kSkipPrompt = "[Space] スキップ";

// Whether the skip is offered now (a Resource of the game screen's Frame World): the cutscene plays, has not reached
// its end, and the document of the screen the game goes back to is there with all it depends on (U1 A).
struct CutsceneSkip final {
    static constexpr bool kInSummary = false;
    bool offered = false;
};

// Once the cutscene is over (Ended or Without; a Resource of the game screen's Frame World; cutscene product-deploy-shot
// revision 3, section 8.5): how far what comes next (the document of the screen the game goes back to) has loaded, 0 to
// 1, and whether the Client is ready to go on -- it has, with all it depends on, loaded or failed (a failure does not
// hold the game, as the game's loading). Ready to go is what the authority's sync point waits for (multiplayer: carried
// in the input, world::kHoldReadyToGo; single player: the game ends on it).
struct DepartureLoad final {
    static constexpr bool kInSummary = false;
    double progress = 0.0;
    bool readyToGo = false;
};

} // namespace object_fps_pvp::client

template <>
struct GYO::Engine::StateMachine::StateMachineTraits<object_fps_pvp::client::Cutscene> {
    static constexpr std::string_view name = "Cutscene";
    static constexpr std::array values{ValueName<object_fps_pvp::client::Cutscene>{object_fps_pvp::client::Cutscene::None, "None"},
                                       ValueName<object_fps_pvp::client::Cutscene>{object_fps_pvp::client::Cutscene::Waiting, "Waiting"},
                                       ValueName<object_fps_pvp::client::Cutscene>{object_fps_pvp::client::Cutscene::Playing, "Playing"},
                                       ValueName<object_fps_pvp::client::Cutscene>{object_fps_pvp::client::Cutscene::Ended, "Ended"},
                                       ValueName<object_fps_pvp::client::Cutscene>{object_fps_pvp::client::Cutscene::Without, "Without"}};
    static constexpr object_fps_pvp::client::Cutscene initial = object_fps_pvp::client::Cutscene::None;
};

namespace object_fps_pvp::client {

using CutsceneState = GYO::Engine::StateMachine::StateMachine<Cutscene>;
using CutsceneRequest = GYO::Engine::StateMachine::StateMachineRequest<Cutscene>;

} // namespace object_fps_pvp::client
