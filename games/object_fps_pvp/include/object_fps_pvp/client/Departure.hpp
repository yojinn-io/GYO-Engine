#pragma once

// The own player's departure (cutscene product-deploy-shot) as the game screen's Frame World holds it: where it is (a
// state), what every System reads of it (a phase derived from that state and the page), whether what comes next has
// loaded, its cutscene's skip, and the names its timelines and the Client's code share. The Systems are
// src/client/DepartureView.hpp's.
//
// The names: Departure... is the departure as a whole (its state, its phase, its load); Cutscene... is the film played in
// it (its timeline's bindings and sound track, its skip; its assets, camera and player in DepartureView.hpp).

#include "engine/input/Input.hpp"
#include "engine/state_machine/StateMachine.hpp"
#include "engine/state_machine/Traits.hpp"

#include <array>
#include <cstdint>
#include <string>
#include <string_view>

namespace object_fps_pvp::client {

// Where the own player's departure is. Staying: not set off. Starting: set off, its cutscene not begun: its gate's
// timeline, or the game itself, not there yet (the controls are locked from here on, J9). InCutscene: its cutscene plays
// from its start (J5-J12, J20). AfterCutscene: played to its end or skipped; its camera stays where it ended until the
// game ends. NoCutscene: set off with none to play (its gate names none, or its timeline did not load, J16).
// AfterCutscene and NoCutscene are the same for what follows: the default progress bar until the Client is ready to go
// on (DepartureLoad).
enum class Departure : std::uint8_t { Staying, Starting, InCutscene, AfterCutscene, NoCutscene };

// The departure as the game screen's Systems read it (a Resource of its Frame World): derived every frame, before
// Main/Update, from the states Departure and GamePage, and read instead of them (Bevy's ComputedStates,
// crates/bevy_state/src/state/computed_states.rs:68: a value computed from source states).
struct DeparturePhase final {
    static constexpr bool kInSummary = false;
    // Past Staying: the controls are locked (J9); a merchant's talk and the stash do not open.
    bool setOff = false;
    // InCutscene or AfterCutscene: the HUD camera draws the cutscene's own layer (J10); the own body is drawn (J20).
    bool cutsceneShows = false;
    // AfterCutscene or NoCutscene: the loading screen shows the departure's words and bar until the game ends.
    bool over = false;
    // Set off with a page open that a departure closes (the merchant's talk and shop, the stash: client/Pages.hpp).
    bool pageToClose = false;

    [[nodiscard]] friend bool operator==(const DeparturePhase&, const DeparturePhase&) = default;
};

// The names a departure's timeline binds (TimelineBindings): the cutscene's camera and the gate set off from.
inline constexpr std::string_view kCutsceneCameraBinding = "cutscene_camera";
inline constexpr std::string_view kCutsceneGateBinding = "gate";
// The kind of a timeline's segment tracks that play sounds: each segment's asset is the clip, its payload the volume
// group (audio/sfx.json's groups) it is sent in. The sound is centred: heard where the camera is.
inline constexpr std::string_view kCutsceneSoundTrack = "sound";

// The skip's key, and its name as the HUD says it: the key the controls read and the words shown come from here.
struct CutsceneSkipKey final {
    GYO::Engine::Input::KeyCode key;
    std::string_view name;
};
inline constexpr CutsceneSkipKey kCutsceneSkipKey{GYO::Engine::Input::KeyCode::Space, "Space"};
// What the HUD says while the skip is offered.
[[nodiscard]] inline std::string CutsceneSkipPrompt() { return "[" + std::string(kCutsceneSkipKey.name) + "] スキップ"; }

// The skip (a Resource of the game screen's Frame World): offered now -- the cutscene plays, has not reached its end,
// and the document of the screen the game goes back to is there with all it depends on (U1 A) -- and asked this frame
// (its key just pressed: the controls read it with the other keys).
struct CutsceneSkip final {
    static constexpr bool kInSummary = false;
    bool offered = false;
    bool asked = false;
};

// Once the departure's cutscene is over (AfterCutscene or NoCutscene; a Resource of the game screen's Frame World;
// cutscene product-deploy-shot revision 3, section 8.5): how far what comes next (the document of the screen the game
// goes back to) has loaded, 0 to 1, and whether the Client is ready to go on -- it has, with all it depends on, loaded
// or failed (a failure does not hold the game, as the game's loading). Ready to go is what the authority's sync point
// waits for (multiplayer: carried in the input, world::kHoldReadyToGo; single player: the game ends on it).
struct DepartureLoad final {
    static constexpr bool kInSummary = false;
    double progress = 0.0;
    bool readyToGo = false;
};

} // namespace object_fps_pvp::client

template <>
struct GYO::Engine::StateMachine::StateMachineTraits<object_fps_pvp::client::Departure> {
    using Departure = object_fps_pvp::client::Departure;
    static constexpr std::string_view name = "Departure";
    static constexpr std::array values{ValueName<Departure>{Departure::Staying, "Staying"}, ValueName<Departure>{Departure::Starting, "Starting"},
                                       ValueName<Departure>{Departure::InCutscene, "InCutscene"},
                                       ValueName<Departure>{Departure::AfterCutscene, "AfterCutscene"},
                                       ValueName<Departure>{Departure::NoCutscene, "NoCutscene"}};
    static constexpr Departure initial = Departure::Staying;
};

namespace object_fps_pvp::client {

using DepartureState = GYO::Engine::StateMachine::StateMachine<Departure>;
using DepartureRequest = GYO::Engine::StateMachine::StateMachineRequest<Departure>;

} // namespace object_fps_pvp::client
