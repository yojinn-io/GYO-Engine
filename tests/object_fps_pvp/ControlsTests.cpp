// The Client's controls (present/Controls.hpp): the click that takes the pointer is not a shot; Escape or losing the
// focus gives it back (Tab is not the controls': it opens the inventory, inventory-i4-ui declaration 4.1); the keys
// make the step's input only while captured; a press waits until a step takes it, and goes to that one step only; the
// holster key held long enough is a press, once a hold; the game's request for the pointer waits for the focus and for
// no dialog.
#include <doctest/doctest.h>

#include "object_fps_pvp/present/Controls.hpp"
#include "object_fps_pvp/present/HitFeedback.hpp"
#include "object_fps_pvp/sim/ViewLimits.hpp"

#include <fstream>
#include <sstream>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

using namespace object_fps_pvp::present;

namespace {
// A hold of 0.4 s before the holster (the cases that are not about the holster do not hold its key).
ControlsSettings Settings(const double holsterHoldSeconds = 0.4) { return ControlsSettings{holsterHoldSeconds, {}}; }

ControlsFrame Focused() {
    ControlsFrame frame;
    frame.focused = true;
    frame.insideWindow = true;
    return frame;
}

// A click inside the window: it takes the pointer when the game does not have it (and is then no shot).
ControlsFrame Click() {
    ControlsFrame frame = Focused();
    frame.click = true;
    return frame;
}

// The window without the focus: the pointer is given back, a request for it kept.
ControlsFrame Away() {
    ControlsFrame frame = Focused();
    frame.focused = false;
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

TEST_CASE("PvP controls: Escape and losing the focus give the pointer back") {
    Controls controls{Settings()};
    controls.Apply(Click());
    CHECK(controls.Captured());
    ControlsFrame escape = Focused();
    escape.escape = true;
    controls.Apply(escape);
    CHECK_FALSE(controls.Captured());
    controls.Apply(Click());
    REQUIRE(controls.Captured());
    controls.Apply(Away());
    CHECK_FALSE(controls.Captured());
    // A click outside the window does not take it.
    ControlsFrame outside = Focused();
    outside.click = true;
    outside.insideWindow = false;
    controls.Apply(outside);
    CHECK_FALSE(controls.Captured());
}

TEST_CASE("PvP controls: a screen whose UI takes the input gives the pointer back, and its clicks do not take it") {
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
    // While it is up, a click is the dialog's.
    controls.Apply(dialog);
    CHECK_FALSE_MESSAGE(controls.Captured(), "[controls-ui-pointer] a click under the dialog");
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
    // Asked while the game has the pointer: spent, not taken again after the pointer is given back (the focus lost,
    // which keeps a request that is there).
    controls.Apply(Click());
    REQUIRE(controls.Captured());
    controls.RequestPointer();
    controls.Apply(Focused());
    controls.Apply(Away());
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
    controls.Apply(Click());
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
    controls.Apply(Click());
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

TEST_CASE("PvP controls: the vertical scale is the turn up and down's alone, on top of the sensitivity; negative, the other way") {
    Controls controls{Settings()};
    controls.Apply(Click());
    ControlsFrame turn = Focused();
    turn.motion = {100.0F, 40.0F};
    turn.mouseSensitivity = 2.0F;
    turn.mouseVerticalScale = -0.5F;
    controls.Apply(turn);
    const StepInput input = controls.Take();
    CHECK_MESSAGE(input.yaw == doctest::Approx(200.0F * MouseRadiansPerCount), "[controls-vertical-yaw]");
    CHECK_MESSAGE(input.pitch == doctest::Approx(-40.0F * MouseRadiansPerCount), "[controls-vertical-pitch]");
}

TEST_CASE("PvP controls: the jump key held is carried with every step while captured, unlike the press") {
    Controls controls{Settings()};
    ControlsFrame held = Focused();
    held.jumpHeld = true;
    // Not captured: not the player's.
    controls.Apply(held);
    CHECK_FALSE(controls.Take().jumpHeld);
    controls.Apply(Click());
    controls.Apply(held);
    // Held: every step gets it, however many steps a frame runs.
    CHECK(controls.Take().jumpHeld);
    CHECK(controls.Take().jumpHeld);
    controls.Apply(Focused());
    CHECK_FALSE(controls.Take().jumpHeld);
}

TEST_CASE("PvP controls: a press waits for a step and goes to that one step only") {
    Controls controls{Settings()};
    controls.Apply(Click());
    ControlsFrame jump = Focused();
    jump.jump = true;
    jump.reload = true;
    jump.quickUse = true;
    // Pressed in a frame that runs no step, then two more frames without a step: the press is still there.
    controls.Apply(jump);
    controls.Apply(Focused());
    controls.Apply(Focused());
    const StepInput taken = controls.Take();
    CHECK(taken.jump);
    CHECK(taken.reload);
    CHECK_MESSAGE(taken.quickUse, "[pvp-quick-key]");
    // The next step (in the same frame or a later one) does not get it again.
    CHECK_FALSE(controls.Take().jump);
    controls.Apply(Focused());
    const StepInput after = controls.Take();
    CHECK_FALSE(after.reload);
    CHECK_FALSE_MESSAGE(after.quickUse, "[pvp-quick-key] one step only");
}

TEST_CASE("PvP controls: a number key asks for its slot in the next step only; the latest one before a step counts") {
    Controls controls{Settings()};
    controls.Apply(Click());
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
    controls.Apply(Away());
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
    controls.Apply(Click());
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
    CHECK_MESSAGE((shipped->interact.pickUp == 0.4 && shipped->interact.shownAfter == 0.1 && shipped->interact.answer == 1.0 && shipped->interact.result == 1.0), "[pvp-controls-read] the pickup's hold");
    const auto text = [](const std::string& holster, const std::string& pickUp, const std::string& shown, const std::string& result, const std::string& answer = "1") {
        return R"({"version": 2, "holster_hold_seconds": )" + holster + R"(, "pick_up_hold_seconds": )" + pickUp +
               R"(, "pick_up_shown_after_seconds": )" + shown + R"(, "pick_up_answer_seconds": )" + answer + R"(, "pick_up_result_seconds": )" + result + "}";
    };
    REQUIRE_MESSAGE(ParseControlsSettings(text("0.4", "0.4", "0.1", "1"), error).has_value(), error);
    for (const auto& [what, refused] : std::vector<std::pair<std::string, std::string>>{
             {"version 1", R"({"version": 1, "holster_hold_seconds": 0.4})"},
             {"no hold", R"({"version": 2})"},
             {"a hold of 0", text("0", "0.4", "0.1", "1")},
             {"a negative hold", text("-0.4", "0.4", "0.1", "1")},
             {"a hold not a number", text(R"("0.4")", "0.4", "0.1", "1")},
             {"a pickup's hold of 0", text("0.4", "0", "0.1", "1")},
             {"shown after 0", text("0.4", "0.4", "0", "1")},
             {"shown no sooner than it picks up", text("0.4", "0.4", "0.4", "1")},
             {"an answer not waited for", text("0.4", "0.4", "0.1", "1", "0")},
             {"a result of 0", text("0.4", "0.4", "0.1", "0")}}) {
        CAPTURE(what);
        CHECK_MESSAGE(!ParseControlsSettings(refused, error), "[pvp-controls-refused]");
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
    ControlsFrame take = At(2.1, true);
    take.click = true;
    controls.Apply(take);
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

// ---- The interaction key at a container on the ground (InteractHold; the user's 2026-12-24): tapped it opens, held it
// picks up.
namespace {
using Asks = InteractHold::Asks;
using Says = InteractHold::Says;
constexpr std::uint64_t kPack = 7;

InteractHold::Frame AtPack(const double seconds, const bool held, const bool fits = true) {
    InteractHold::Frame frame;
    frame.seconds = seconds;
    frame.held = held;
    frame.allowed = true;
    frame.alive = true;
    frame.target = InteractHold::Target{kPack, true, fits};
    frame.lies = true;
    return frame;
}
InteractHold::Frame PressedAtPack(const double seconds, const bool fits = true) {
    InteractHold::Frame frame = AtPack(seconds, true, fits);
    frame.pressed = true;
    return frame;
}
InteractHold Hold() { return InteractHold{{.pickUp = 0.4, .shownAfter = 0.1, .answer = 0.8, .result = 1.0}}; }
} // namespace

TEST_CASE("PvP controls: E at a container on the ground: let go before its seconds it opens, held it picks up once, never both") {
    InteractHold hold = Hold();
    CHECK_MESSAGE(hold.Step(PressedAtPack(10.0)) == Asks::Nothing, "[pvp-open-hold] the press alone says nothing yet");
    CHECK(hold.Holding() == std::optional<std::uint64_t>{kPack});
    CHECK_MESSAGE(hold.Step(AtPack(10.05, true)) == Asks::Nothing, "[pvp-open-hold]");
    CHECK_MESSAGE(!hold.Progress(), "[pvp-open-ring] a tap flashes no ring");
    CHECK(hold.Step(AtPack(10.2, true)) == Asks::Nothing);
    REQUIRE_MESSAGE(hold.Progress(), "[pvp-open-ring]");
    CHECK_MESSAGE(*hold.Progress() == doctest::Approx(0.5F), "[pvp-open-ring] half the seconds");
    CHECK_MESSAGE(hold.Step(AtPack(10.39, false)) == Asks::Interact, "[pvp-open-tap] let go before the seconds: it opens");
    CHECK_MESSAGE(!hold.Progress(), "[pvp-open-ring] gone");
    CHECK_MESSAGE(hold.Said() == Says::Nothing, "a tap is no pickup stopped");

    CHECK(hold.Step(PressedAtPack(20.0)) == Asks::Nothing);
    CHECK(hold.Step(AtPack(20.39, true)) == Asks::Nothing);
    CHECK_MESSAGE(hold.Step(AtPack(20.41, true)) == Asks::PickUp, "[pvp-open-hold] held to the seconds");
    CHECK_MESSAGE(hold.Step(AtPack(20.9, true)) == Asks::Nothing, "[pvp-open-once] held on: once");
    CHECK_MESSAGE(hold.Step(AtPack(20.95, false)) == Asks::Nothing, "[pvp-open-once] let go after it: does not open too");
    InteractHold exact = Hold();
    CHECK(exact.Step(PressedAtPack(0.0)) == Asks::Nothing);
    CHECK_MESSAGE(exact.Step(AtPack(0.4, true)) == Asks::PickUp, "[pvp-open-hold] at the seconds themselves");

    // Pressed and let go in one frame.
    InteractHold::Frame quick = PressedAtPack(30.0);
    quick.held = false;
    CHECK_MESSAGE(hold.Step(quick) == Asks::Interact, "[pvp-open-tap] within one frame");
}

TEST_CASE("PvP controls: E at a container that does not fit opens it however long it is held; at anything else E answers at the press") {
    InteractHold hold = Hold();
    CHECK(hold.Step(PressedAtPack(10.0, false)) == Asks::Nothing);
    CHECK_MESSAGE(hold.Step(AtPack(11.0, true, false)) == Asks::Nothing, "[pvp-open-no-room] no pickup is asked for");
    CHECK_MESSAGE(!hold.Progress(), "[pvp-open-no-room] and no ring");
    CHECK_MESSAGE(hold.Step(AtPack(11.1, true, true)) == Asks::Nothing, "[pvp-open-no-room] room since: not this hold's");
    CHECK_MESSAGE(hold.Step(AtPack(11.2, false, true)) == Asks::Interact, "[pvp-open-no-room] let go: it opens");
    // Room as it was pressed, none any more.
    CHECK(hold.Step(PressedAtPack(12.0)) == Asks::Nothing);
    CHECK_MESSAGE(hold.Step(AtPack(12.5, true, false)) == Asks::Nothing, "[pvp-open-no-room] none any more");
    CHECK(hold.Step(AtPack(12.6, false, false)) == Asks::Interact);

    InteractHold::Frame door = PressedAtPack(20.0);
    door.target->holds = false;
    CHECK_MESSAGE(hold.Step(door) == Asks::Interact, "[pvp-open-at-press] a door, a gun, a corpse, a chest");
    door.pressed = false;
    door.seconds = 21.0;
    CHECK_MESSAGE(hold.Step(door) == Asks::Nothing, "[pvp-open-at-press] once");
    InteractHold::Frame nothing = PressedAtPack(22.0);
    nothing.target.reset();
    CHECK_MESSAGE(hold.Step(nothing) == Asks::Interact, "[pvp-open-at-press] nothing in focus");
    nothing.allowed = false;
    CHECK_MESSAGE(hold.Step(nothing) == Asks::Nothing, "[pvp-open-not-allowed] a page has the keys");
}

TEST_CASE("PvP controls: a hold ends when its target or its keys are gone, says why, and asks nothing until E is pressed anew") {
    InteractHold::Frame another = AtPack(10.3, true);
    another.target->id = 8;
    InteractHold::Frame away = AtPack(10.3, true);
    away.target.reset();
    InteractHold::Frame taken = away;
    taken.lies = false;
    InteractHold::Frame page = AtPack(10.3, true);
    page.allowed = false;
    InteractHold::Frame dead = page;
    dead.alive = false;
    for (const auto& [what, ends, says] : std::vector<std::tuple<std::string, InteractHold::Frame, Says>>{{"another in focus", another, Says::Stopped},
                                                                                                         {"looked away, or walked off", away, Says::Stopped},
                                                                                                         {"another took it", taken, Says::Gone},
                                                                                                         {"a page, a menu, the focus lost", page, Says::Stopped},
                                                                                                         {"dead", dead, Says::Nothing}}) {
        CAPTURE(what);
        InteractHold hold = Hold();
        REQUIRE(hold.Step(PressedAtPack(10.0)) == Asks::Nothing);
        REQUIRE(hold.Step(AtPack(10.2, true)) == Asks::Nothing);
        CHECK_MESSAGE(hold.Step(ends) == Asks::Nothing, "[pvp-open-ends]");
        CHECK_MESSAGE((!hold.Holding() && !hold.Progress()), "[pvp-open-ends]");
        CHECK_MESSAGE(hold.Said() == says, "[pvp-open-says]");
        CHECK_MESSAGE(hold.Step(AtPack(10.8, true)) == Asks::Nothing, "[pvp-open-anew] still held, back at it: nothing");
        CHECK_MESSAGE(hold.Step(AtPack(10.9, false)) == Asks::Nothing, "[pvp-open-anew] let go: does not open");
        CHECK_MESSAGE(hold.Step(AtPack(11.31, false)) == Asks::Nothing, "[pvp-open-says] said for its seconds");
        CHECK_MESSAGE(hold.Said() == Says::Nothing, "[pvp-open-says] then no more");
        CHECK(hold.Step(PressedAtPack(12.0)) == Asks::Nothing);
        CHECK_MESSAGE(hold.Step(AtPack(12.1, false)) == Asks::Interact, "[pvp-open-anew] pressed anew");
    }
}

TEST_CASE("PvP controls: a pickup asked for that does not come in time is told; one that comes, or a new hold, not") {
    const auto ask = [](InteractHold& hold) {
        REQUIRE(hold.Step(PressedAtPack(10.0)) == Asks::Nothing);
        REQUIRE(hold.Step(AtPack(10.4, true)) == Asks::PickUp);
    };
    InteractHold late = Hold();
    ask(late);
    CHECK(late.Step(AtPack(11.1, false)) == Asks::Nothing);
    CHECK_MESSAGE(late.Said() == Says::Nothing, "[pvp-open-failed] still awaited");
    CHECK(late.Step(AtPack(11.21, false)) == Asks::Nothing);
    CHECK_MESSAGE(late.Said() == Says::Failed, "[pvp-open-failed]");
    CHECK(late.Step(PressedAtPack(11.5)) == Asks::Nothing);
    CHECK_MESSAGE(late.Said() == Says::Nothing, "[pvp-open-says] a new hold: the last one's is said no more");

    InteractHold came = Hold();
    ask(came);
    InteractHold::Frame got = AtPack(10.6, false);
    got.target.reset();
    got.lies = false;
    got.pickedUpAt = 640;
    CHECK(came.Step(got) == Asks::Nothing);
    got.seconds = 12.0;
    CHECK(came.Step(got) == Asks::Nothing);
    CHECK_MESSAGE(came.Said() == Says::Nothing, "[pvp-open-failed] it came");

    // Pressed again at the pack before the answer (the round trip): it is not another's when it goes.
    InteractHold again = Hold();
    ask(again);
    CHECK(again.Step(AtPack(10.45, false)) == Asks::Nothing);
    CHECK(again.Step(PressedAtPack(10.5)) == Asks::Nothing);
    CHECK_MESSAGE(!again.Holding(), "[pvp-open-asked-again] nothing more to ask of it");
    got.seconds = 10.6;
    got.held = true;
    CHECK(again.Step(got) == Asks::Nothing);
    CHECK_MESSAGE(again.Said() == Says::Nothing, "[pvp-open-asked-again] picked up, not taken by another");

    // Something else pressed at: what came of the last hold is neither awaited nor said over it.
    InteractHold::Frame door = PressedAtPack(10.6);
    door.target = InteractHold::Target{8, false, false};
    InteractHold awaited = Hold();
    ask(awaited);
    CHECK(awaited.Step(door) == Asks::Interact);
    door.pressed = false;
    door.seconds = 11.5;
    CHECK(awaited.Step(door) == Asks::Nothing);
    CHECK_MESSAGE(awaited.Said() == Says::Nothing, "[pvp-open-left-behind] awaited no more");
    InteractHold told = Hold();
    ask(told);
    CHECK(told.Step(AtPack(11.21, false)) == Asks::Nothing);
    REQUIRE(told.Said() == Says::Failed);
    door.pressed = true;
    CHECK(told.Step(door) == Asks::Interact);
    CHECK_MESSAGE(told.Said() == Says::Nothing, "[pvp-open-left-behind] said no more");
}

TEST_CASE("PvP controls: a pickup is a press for one step, as an interaction is; the two are told apart") {
    Controls controls = Captured(Settings());
    ControlsFrame frame = Focused();
    frame.pickUp = true;
    controls.Apply(frame);
    controls.Apply(Focused());
    const StepInput step = controls.Take();
    CHECK_MESSAGE((step.pickUp && !step.interact), "[pvp-open-press] kept until a step takes it");
    CHECK_MESSAGE(!controls.Take().pickUp, "[pvp-open-press] and goes to that step only");
}
