#pragma once

#include "object_fps_pvp/data/Refusal.hpp"
#include "object_fps_pvp/present/InteractHold.hpp"

#include "engine/math/linear/Vec2.hpp"

#include <cstdint>
#include <optional>
#include <string>

namespace object_fps_pvp::present {

// The Client's controls: when the game takes the pointer, how a frame of keys and mouse becomes the player's input
// for its next step, and which press is a shot. Master's PointerCapture rules (the click that takes the pointer is
// not a shot; Escape or losing the focus gives it back), on the frame's state instead of an event list (the input
// Module keeps the state; the order inside one frame is not needed by these rules); and the game's own request for the
// pointer (RequestPointer), taken as soon as the frame lets it. Tab is not the controls': it opens the inventory, a
// page whose box has the pointer (inventory-i4-ui declaration 4.1).

// controls/controls.json (version 2): how long the holster key is held before the player holsters, and the interaction key's
// hold at a container on the ground (seconds, positive). Only the Client reads it; the rules of a step do not see it.
struct ControlsSettings final {
    double holsterHoldSeconds = 0.0;
    InteractHoldSettings interact;
};

inline constexpr const char* kControlsFile = "controls/controls.json"; // from the content's root
// Parses it; nullopt with an error otherwise.
[[nodiscard]] std::optional<ControlsSettings> ParseControlsSettings(const std::string& text, std::string& error);
// The same, saying which member is wrong.
[[nodiscard]] std::optional<ControlsSettings> ParseControlsSettings(const std::string& text, data::Refusal& refusal);

// One frame of what the player did, as the input and window Modules keep it.
struct ControlsFrame final {
    // The frame's real time (seconds; the holster key's hold is measured on it).
    double seconds = 0.0;
    bool focused = false;
    bool insideWindow = false;
    // A screen whose UI takes the input is up (a dialog over the game): the game does not have the pointer, whichever
    // way the screen came up; its clicks are the UI's.
    bool uiHasPointer = false;
    // Pressed this frame.
    bool escape = false;
    bool click = false;
    bool jump = false;
    bool reload = false;
    bool interact = false;
    bool pickUp = false;  // the interaction key held long enough (InteractHold)
    bool drop = false;  // the item in hand to the ground (inventory-i4-move declaration 4.7)
    bool quickUse = false;  // the item in the quick slot used, or the use under way ended
    // The equipment slot a number key asks for this frame (1 to 9; 0: none).
    std::uint8_t select = 0;
    // Held.
    bool forward = false;
    bool back = false;
    bool left = false;
    bool right = false;
    bool crouch = false;
    bool jumpHeld = false;
    bool fireHeld = false;
    bool holsterHeld = false;  // the holster key
    // The mouse's motion this frame, in counts (input's AccumulatedMouseMotion; only used while captured).
    GYO::Engine::Math::Vec2 motion{};
    // The player's sensitivity in force: a count turns the view by MouseRadiansPerCount times this.
    float mouseSensitivity = 1.0F;
    // The turn up and down as a multiple of the turn to the sides; negative: the other way.
    float mouseVerticalScale = 1.0F;
};

// What the step input is made of (the World's PlayerInput carries the same fields).
struct StepInput final {
    float forward = 0.0F;
    float right = 0.0F;
    float yaw = 0.0F;
    float pitch = 0.0F;
    bool present = false;
    // jump: pressed since the last step took the presses; jumpHeld: the key is down (the step's rules decide what a
    // held key does: sim::StepJumps).
    bool jump = false;
    bool jumpHeld = false;
    bool crouch = false;
    bool fire = false;
    // fireHeld: the trigger is down, from a press made while the game had the pointer (the click that takes it is not
    // a shot, held or not).
    bool fireHeld = false;
    bool reload = false;
    bool interact = false;
    bool pickUp = false;
    bool quickUse = false;
    // Not a PlayerInput's press: the Client asks the authority to drop the item in hand (an ItemRequest).
    bool drop = false;
    // The holster key was held long enough (ControlsSettings) since the last step took the presses.
    bool holster = false;
    // The slot asked for since the last step took it (the latest; 0: none).
    std::uint8_t select = 0;
    // Not the player's: the Frame World's readiness (the game loaded and drawn), carried with the controls.
    bool ready = false;
    // Not the player's: the own player has set off (its departure's cutscene follows: cutscene product-deploy-shot J9); the
    // steps take no movement and no press from these controls.
    bool locked = false;
    // Not the player's: the own player has set off and its Client is ready to go on (what comes next has loaded, its
    // cutscene is over: cutscene product-deploy-shot revision 3, section 8.5); carried to the authority as ready is.
    bool readyToGo = false;
    // Not the player's: the presses of E at a way out so far (this step's too), for the Client's own answer; not sent.
    std::uint32_t exitsAsked = 0;
    // Not the player's: how often a search was to stop so far. The step that takes a new one sends kPressStopSearch,
    // whatever else it drops (a locked player's page closes too).
    std::uint32_t stopsAsked = 0;
    // Not the player's: the presses of E at something to search so far (this step's too), for the Client's own answer; not sent.
    std::uint32_t searchesAsked = 0;

    // The presses (jump, fire, reload, interact, pickUp, quickUse, drop, holster, select) each go to one step only; these are the one list of them.
    // ClearPresses: none pressed. AddPresses: the presses of a newer input added to these (a press is not lost; the
    // newer select wins, none keeps this one's).
    void ClearPresses() noexcept {
        jump = fire = reload = interact = pickUp = quickUse = drop = holster = false;
        select = 0;
    }
    void AddPresses(const StepInput& newer) noexcept {
        jump = jump || newer.jump;
        fire = fire || newer.fire;
        reload = reload || newer.reload;
        interact = interact || newer.interact;
        pickUp = pickUp || newer.pickUp;
        quickUse = quickUse || newer.quickUse;
        drop = drop || newer.drop;
        holster = holster || newer.holster;
        if (newer.select != 0) select = newer.select;
    }
};

class Controls final {
public:
    explicit Controls(const ControlsSettings& settings) noexcept : settings_(settings) {}

    // The view starts where the player looks (its spawn's yaw).
    void Face(float yaw, float pitch) noexcept;

    // The game asks for the pointer: the first frame with the focus and no dialog takes it, wherever the cursor is,
    // and as no shot (as the click that takes it). Until then the request waits; Escape, CancelPointerRequest or the
    // pointer taken another way ends it.
    void RequestPointer() noexcept { pointerRequested_ = true; }
    void CancelPointerRequest() noexcept { pointerRequested_ = false; }

    // Applies one frame of what the player did: the pointer, the view, the held keys; the presses wait in the
    // controls until a step takes them. The holster key held for the settings' seconds is a holster press, once for a
    // hold (let go and held again: again); let go sooner, it is nothing.
    void Apply(const ControlsFrame& frame) noexcept;

    // The input of the step that runs now: the held keys and the view of the last frame, and the presses made since
    // the last step took them (each goes to exactly one step, however many frames ran no step; lightyear writes the
    // input of the step itself before the step, crates/inputs/inputs/src/client.rs).
    [[nodiscard]] StepInput Take() noexcept;

    [[nodiscard]] bool Captured() const noexcept { return captured_; }
    // Whether this frame's keys are the game's: it has the pointer and nothing in the frame takes it away.
    [[nodiscard]] bool TakesKeys(const ControlsFrame& frame) const noexcept;
    [[nodiscard]] float Yaw() const noexcept { return yaw_; }
    [[nodiscard]] float Pitch() const noexcept { return pitch_; }

private:
    void Release() noexcept;

    ControlsSettings settings_;
    bool captured_ = false;
    bool pointerRequested_ = false;
    float yaw_ = 0.0F;
    float pitch_ = 0.0F;
    ControlsFrame held_{};
    // The presses made since the last step took them (StepInput's presses only).
    StepInput pending_{};
    // The trigger was pressed while captured and not let go since.
    bool fireArmed_ = false;
    // When the holster key went down (none: it is up), and whether this hold has made its press.
    std::optional<double> holsterSince_;
    bool holsterPressed_ = false;
};

} // namespace object_fps_pvp::present
