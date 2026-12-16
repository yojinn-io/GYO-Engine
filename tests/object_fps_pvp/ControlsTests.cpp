// The Client's controls (present/Controls.hpp): the click or Tab that takes the pointer is not a shot; Tab, Escape
// or losing the focus gives it back; the keys make the step's input only while captured; a press waits until a step
// takes it, and goes to that one step only; the holster key held long enough is a press, once a hold; the game's request
// for the pointer waits for the focus and for no dialog.
#include <doctest/doctest.h>

#include "object_fps_pvp/present/Controls.hpp"
#include "object_fps_pvp/present/HitFeedback.hpp"
#include "object_fps_pvp/sim/ViewLimits.hpp"

#include <fstream>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

using namespace object_fps_pvp::present;

namespace {
// A hold of 0.4 s before the holster (the cases that are not about the holster do not hold its key).
ControlsSettings Settings(const double holsterHoldSeconds = 0.4) { return ControlsSettings{holsterHoldSeconds}; }

ControlsFrame Focused() {
    ControlsFrame frame;
    frame.focused = true;
    frame.insideWindow = true;
    return frame;
}
} // namespace

TEST_CASE("PvP controls: the click that takes the pointer is not a shot; the next one is") {
    Controls controls{Settings()};
    ControlsFrame click = Focused();
    click.click = true;
    controls.Apply(click);
    CHECK(controls.Captured());
    CHECK_FALSE(controls.Take().fire);
    controls.Apply(click);
    CHECK(controls.Take().fire);
}

TEST_CASE("PvP controls: Tab takes and gives back the pointer; Escape and losing the focus give it back") {
    Controls controls{Settings()};
    ControlsFrame tab = Focused();
    tab.tab = true;
    controls.Apply(tab);
    CHECK(controls.Captured());
    controls.Apply(tab);
    CHECK_FALSE(controls.Captured());
    controls.Apply(tab);
    ControlsFrame escape = Focused();
    escape.escape = true;
    controls.Apply(escape);
    CHECK_FALSE(controls.Captured());
    controls.Apply(tab);
    ControlsFrame away = Focused();
    away.focused = false;
    controls.Apply(away);
    CHECK_FALSE(controls.Captured());
    // A click outside the window does not take it.
    ControlsFrame outside = Focused();
    outside.click = true;
    outside.insideWindow = false;
    controls.Apply(outside);
    CHECK_FALSE(controls.Captured());
}

TEST_CASE("PvP controls: a screen whose UI takes the input gives the pointer back, and its clicks and Tab do not take it") {
    Controls controls{Settings()};
    ControlsFrame click = Focused();
    click.click = true;
    controls.Apply(click);
    REQUIRE(controls.Captured());
    const float yaw = controls.Yaw();
    // The dialog comes up while the game has the pointer: given back in that frame, the view not turned, no shot.
    ControlsFrame dialog = Focused();
    dialog.uiHasPointer = true;
    dialog.click = true;
    dialog.fireHeld = true;
    dialog.motion = {200.0F, 0.0F};
    controls.Apply(dialog);
    CHECK_FALSE_MESSAGE(controls.Captured(), "[controls-ui-pointer] the dialog has the pointer");
    CHECK_MESSAGE(controls.Yaw() == yaw, "[controls-ui-pointer] the view did not turn under the dialog");
    CHECK_FALSE(controls.Take().fire);
    // While it is up, a click or Tab is the dialog's.
    controls.Apply(dialog);
    CHECK_FALSE_MESSAGE(controls.Captured(), "[controls-ui-pointer] a click under the dialog");
    ControlsFrame tab = Focused();
    tab.uiHasPointer = true;
    tab.tab = true;
    controls.Apply(tab);
    CHECK_FALSE_MESSAGE(controls.Captured(), "[controls-ui-pointer] Tab under the dialog");
    // Gone: a click takes the pointer again.
    controls.Apply(click);
    CHECK(controls.Captured());
}

TEST_CASE("PvP controls: a request for the pointer is taken by the first frame with the focus and no dialog, wherever the cursor is, and is no shot") {
    Controls controls{Settings()};
    controls.RequestPointer();
    ControlsFrame frame = Focused();
    frame.insideWindow = false;
    frame.uiHasPointer = true;
    controls.Apply(frame);
    CHECK_FALSE_MESSAGE(controls.Captured(), "[controls-take] a dialog's pointer is not taken");
    frame.uiHasPointer = false;
    frame.focused = false;
    controls.Apply(frame);
    CHECK_FALSE_MESSAGE(controls.Captured(), "[controls-take-focus] a window without the focus does not take it");
    frame.focused = true;
    frame.click = true;
    frame.fireHeld = true;
    controls.Apply(frame);
    CHECK_MESSAGE(controls.Captured(), "[controls-take] taken with the cursor outside the window, once the frame lets it");
    const StepInput input = controls.Take();
    CHECK_FALSE_MESSAGE(input.fire, "[controls-take] the take is not a shot");
    CHECK_FALSE_MESSAGE(input.fireHeld, "[controls-take] nor a held trigger");
}

TEST_CASE("PvP controls: a request for the pointer ends with Escape, with its cancel, or once the pointer is taken") {
    Controls controls{Settings()};
    ControlsFrame escape = Focused();
    escape.escape = true;
    // Escape before the request is taken: the player keeps the pointer.
    controls.RequestPointer();
    controls.Apply(escape);
    controls.Apply(Focused());
    CHECK_FALSE_MESSAGE(controls.Captured(), "[controls-take-escape] Escape drops the request");
    // Cancelled: nothing is taken.
    controls.RequestPointer();
    controls.CancelPointerRequest();
    controls.Apply(Focused());
    CHECK_FALSE_MESSAGE(controls.Captured(), "[controls-take-cancel] a cancelled request is not taken");
    // Asked while the game has the pointer: spent, not taken again after Tab gives the pointer back.
    ControlsFrame tab = Focused();
    tab.tab = true;
    controls.Apply(tab);
    REQUIRE(controls.Captured());
    controls.RequestPointer();
    controls.Apply(Focused());
    controls.Apply(tab);
    REQUIRE_FALSE(controls.Captured());
    controls.Apply(Focused());
    CHECK_FALSE_MESSAGE(controls.Captured(), "[controls-take-spent] the pointer held, the request is spent");
}

TEST_CASE("PvP controls: keys move and the mouse turns only while captured") {
    Controls controls{Settings()};
    controls.Face(1.0F, 0.0F);
    ControlsFrame keys = Focused();
    keys.forward = true;
    keys.right = true;
    keys.crouch = true;
    keys.motion = {100.0F, 40.0F};
    controls.Apply(keys);
    StepInput input = controls.Take();
    CHECK(input.present);
    CHECK(input.forward == 0.0F);
    CHECK(input.yaw == 1.0F);
    CHECK_FALSE(input.crouch);
    ControlsFrame tab = Focused();
    tab.tab = true;
    controls.Apply(tab);
    controls.Apply(keys);
    input = controls.Take();
    CHECK(input.forward == 1.0F);
    CHECK(input.right == 1.0F);
    CHECK(input.crouch);
    CHECK(input.yaw == doctest::Approx(1.0F + 100.0F * MouseRadiansPerCount));
    CHECK(input.pitch == doctest::Approx(40.0F * MouseRadiansPerCount));
    // The pitch stops short of straight down.
    ControlsFrame down = keys;
    down.motion = {0.0F, 100000.0F};
    controls.Apply(down);
    input = controls.Take();
    CHECK(input.pitch == object_fps_pvp::sim::MaximumPitchRadians);
}

TEST_CASE("PvP controls: the mouse sensitivity scales the turn, yaw and pitch alike; the pitch still stops at its limit") {
    Controls controls{Settings()};
    ControlsFrame tab = Focused();
    tab.tab = true;
    controls.Apply(tab);
    ControlsFrame turn = Focused();
    turn.motion = {100.0F, 40.0F};
    turn.mouseSensitivity = 2.0F;
    controls.Apply(turn);
    StepInput input = controls.Take();
    CHECK_MESSAGE(input.yaw == doctest::Approx(200.0F * MouseRadiansPerCount), "[controls-sensitivity-yaw]");
    CHECK_MESSAGE(input.pitch == doctest::Approx(80.0F * MouseRadiansPerCount), "[controls-sensitivity-pitch]");
    turn.motion = {0.0F, 100000.0F};
    controls.Apply(turn);
    CHECK(controls.Take().pitch == object_fps_pvp::sim::MaximumPitchRadians);
}

TEST_CASE("PvP controls: the jump key held is carried with every step while captured, unlike the press") {
    Controls controls{Settings()};
    ControlsFrame held = Focused();
    held.jumpHeld = true;
    // Not captured: not the player's.
    controls.Apply(held);
    CHECK_FALSE(controls.Take().jumpHeld);
    ControlsFrame tab = Focused();
    tab.tab = true;
    controls.Apply(tab);
    controls.Apply(held);
    // Held: every step gets it, however many steps a frame runs.
    CHECK(controls.Take().jumpHeld);
    CHECK(controls.Take().jumpHeld);
    controls.Apply(Focused());
    CHECK_FALSE(controls.Take().jumpHeld);
}

TEST_CASE("PvP controls: a press waits for a step and goes to that one step only") {
    Controls controls{Settings()};
    ControlsFrame tab = Focused();
    tab.tab = true;
    controls.Apply(tab);
    ControlsFrame jump = Focused();
    jump.jump = true;
    jump.reload = true;
    // Pressed in a frame that runs no step, then two more frames without a step: the press is still there.
    controls.Apply(jump);
    controls.Apply(Focused());
    controls.Apply(Focused());
    const StepInput taken = controls.Take();
    CHECK(taken.jump);
    CHECK(taken.reload);
    // The next step (in the same frame or a later one) does not get it again.
    CHECK_FALSE(controls.Take().jump);
    controls.Apply(Focused());
    CHECK_FALSE(controls.Take().reload);
}

TEST_CASE("PvP controls: a number key asks for its slot in the next step only; the latest one before a step counts") {
    Controls controls{Settings()};
    ControlsFrame tab = Focused();
    tab.tab = true;
    controls.Apply(tab);
    ControlsFrame two = Focused();
    two.select = 2;
    controls.Apply(two);
    controls.Apply(Focused());
    CHECK_MESSAGE(controls.Take().select == 2U, "[ws-controls-select] it waits for the step");
    CHECK_MESSAGE(controls.Take().select == 0U, "[ws-controls-select] one step only");
    ControlsFrame three = Focused();
    three.select = 3;
    controls.Apply(two);
    controls.Apply(three);
    CHECK_MESSAGE(controls.Take().select == 3U, "[ws-controls-select] the latest");
    // Not while the pointer is given back.
    controls.Apply(tab);
    controls.Apply(two);
    CHECK(controls.Take().select == 0U);
}

TEST_CASE("PvP controls: the trigger held counts from a press made while captured, until it is let go; the click that takes the pointer does not") {
    Controls controls{Settings()};
    ControlsFrame click = Focused();
    click.click = true;
    click.fireHeld = true;
    ControlsFrame held = Focused();
    held.fireHeld = true;
    // The click that takes the pointer, still held: no shot, not held.
    controls.Apply(click);
    controls.Apply(held);
    StepInput step = controls.Take();
    CHECK_FALSE(step.fire);
    CHECK_MESSAGE(!step.fireHeld, "[ws-controls-held] the capturing click");
    // Let go, then a press while captured, held over several steps.
    controls.Apply(Focused());
    controls.Apply(click);
    step = controls.Take();
    CHECK(step.fire);
    CHECK_MESSAGE(step.fireHeld, "[ws-controls-held]");
    controls.Apply(held);
    step = controls.Take();
    CHECK_FALSE(step.fire);
    CHECK_MESSAGE(step.fireHeld, "[ws-controls-held] held on");
    controls.Apply(Focused());
    CHECK_MESSAGE(!controls.Take().fireHeld, "[ws-controls-held] let go");
}

// ---- The holster key (unarmed-punch declaration 4.9.1)

namespace {
std::string ShippedControlsText() {
    std::ifstream file(std::string(PVP_CONTENT_ROOT) + "/controls/controls.json");
    REQUIRE(file);
    std::stringstream text;
    text << file.rdbuf();
    return text.str();
}

// Captured controls with the given settings.
Controls Captured(const ControlsSettings& settings) {
    Controls controls{settings};
    ControlsFrame tab = Focused();
    tab.tab = true;
    controls.Apply(tab);
    REQUIRE(controls.Captured());
    return controls;
}

// A frame at seconds, the holster key down or up.
ControlsFrame At(const double seconds, const bool holster) {
    ControlsFrame frame = Focused();
    frame.seconds = seconds;
    frame.holsterHeld = holster;
    return frame;
}
} // namespace

TEST_CASE("PvP controls: the controls' settings read the shipped file; a wrong version, no hold or a hold not above 0 is an error") {
    std::string error;
    const auto shipped = ParseControlsSettings(ShippedControlsText(), error);
    REQUIRE_MESSAGE(shipped, error);
    CHECK_MESSAGE(shipped->holsterHoldSeconds == 0.4, "[pvp-controls-read]");
    for (const auto& [what, text] : std::vector<std::pair<std::string, std::string>>{
             {"version 2", R"({"version": 2, "holster_hold_seconds": 0.4})"},
             {"no hold", R"({"version": 1})"},
             {"a hold of 0", R"({"version": 1, "holster_hold_seconds": 0})"},
             {"a negative hold", R"({"version": 1, "holster_hold_seconds": -0.4})"},
             {"a hold not a number", R"({"version": 1, "holster_hold_seconds": "0.4"})"}}) {
        CAPTURE(what);
        CHECK_MESSAGE(!ParseControlsSettings(text, error), "[pvp-controls-refused]");
        CHECK_FALSE(error.empty());
    }
}

TEST_CASE("PvP controls: the holster key held to its seconds is a holster press for one step, once a hold; let go sooner, nothing") {
    Controls controls = Captured(Settings(0.4));
    // Held 0.3 s, let go: nothing.
    controls.Apply(At(10.0, true));
    CHECK_MESSAGE(!controls.Take().holster, "[pvp-holster-short] just down: nothing");
    controls.Apply(At(10.3, true));
    CHECK_MESSAGE(!controls.Take().holster, "[pvp-holster-short] held 0.3 s: nothing");
    controls.Apply(At(10.35, false));
    CHECK_MESSAGE(!controls.Take().holster, "[pvp-holster-short] let go before its seconds: nothing");
    // Held again: the frame at its seconds makes the press, for that step only.
    controls.Apply(At(11.0, true));
    CHECK_FALSE(controls.Take().holster);
    controls.Apply(At(11.4, true));
    CHECK_MESSAGE(controls.Take().holster, "[pvp-holster-held] held to its seconds");
    CHECK_MESSAGE(!controls.Take().holster, "[pvp-holster-held] one step only");
    // Held on: no second press.
    for (const double seconds : {11.5, 12.0, 15.0}) {
        controls.Apply(At(seconds, true));
        CHECK_MESSAGE(!controls.Take().holster, "[pvp-holster-once] held on: once a hold");
    }
    // Let go and held again: again.
    controls.Apply(At(15.1, false));
    controls.Apply(At(15.2, true));
    controls.Apply(At(15.7, true));
    CHECK_MESSAGE(controls.Take().holster, "[pvp-holster-again] a new hold");
}

TEST_CASE("PvP controls: a hold that reaches its seconds in frames that run no step is the next step's; the seconds are the settings'") {
    Controls controls = Captured(Settings(0.4));
    controls.Apply(At(1.0, true));
    controls.Apply(At(1.2, true));
    controls.Apply(At(1.5, true));
    controls.Apply(At(1.6, false));
    CHECK_MESSAGE(controls.Take().holster, "[pvp-holster-waits] the press waits for the step, though the key is up");
    // A hold of 1.0 s: 0.5 s is not enough; 1.0 s is.
    Controls slow = Captured(Settings(1.0));
    slow.Apply(At(1.0, true));
    slow.Apply(At(1.5, true));
    CHECK_MESSAGE(!slow.Take().holster, "[pvp-holster-settings] the settings' seconds, not another's");
    slow.Apply(At(2.0, true));
    CHECK(slow.Take().holster);
}

TEST_CASE("PvP controls: the holster key held is nothing without the pointer, and a short press of it is no other press") {
    Controls controls{Settings(0.4)};
    controls.Apply(At(1.0, true));
    controls.Apply(At(2.0, true));
    // The pointer is taken with the key still held, and no step is taken between: the hold made no press to keep.
    ControlsFrame tab = At(2.1, true);
    tab.tab = true;
    controls.Apply(tab);
    controls.Apply(At(2.2, true));
    REQUIRE(controls.Captured());
    CHECK_MESSAGE(!controls.Take().holster, "[pvp-holster-captured] not the player's while the pointer is not taken");
    Controls captured = Captured(Settings(0.4));
    captured.Apply(At(3.0, true));
    captured.Apply(At(3.1, false));
    const StepInput step = captured.Take();
    CHECK_MESSAGE(!step.holster, "[pvp-holster-short]");
    CHECK_MESSAGE(!step.interact, "[pvp-holster-short] not the interaction");
    CHECK(step.select == 0U);
}
