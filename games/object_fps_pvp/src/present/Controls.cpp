#include "object_fps_pvp/present/Controls.hpp"

#include "object_fps_pvp/present/HitFeedback.hpp"
#include "object_fps_pvp/sim/ViewLimits.hpp"

#include "data/JsonFields.hpp"
#include "engine/math/scalar/Angle.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <stdexcept>

namespace object_fps_pvp::present {

namespace {

constexpr std::int64_t kControlsVersion = 2;

} // namespace

std::optional<ControlsSettings> ParseControlsSettings(const std::string& text, std::string& error) {
    error.clear();
    try {
        const auto document = data::ParseDocument(text);
        const auto json = data::AsObject(document.Root(), "the controls");
        if (data::Integer(data::Member(json, "version"), "version") != kControlsVersion) throw std::runtime_error("unsupported version");
        ControlsSettings settings;
        const auto seconds = [&](const char* key) {
            const double value = data::Number(data::Member(json, key), key);
            if (!std::isfinite(value) || value <= 0) throw std::runtime_error(std::string(key) + " is positive seconds");
            return value;
        };
        settings.holsterHoldSeconds = seconds("holster_hold_seconds");
        settings.interact.pickUp = seconds("pick_up_hold_seconds");
        settings.interact.shownAfter = seconds("pick_up_shown_after_seconds");
        settings.interact.answer = seconds("pick_up_answer_seconds");
        settings.interact.result = seconds("pick_up_result_seconds");
        if (settings.interact.shownAfter >= settings.interact.pickUp)
            throw std::runtime_error("pick_up_shown_after_seconds is under pick_up_hold_seconds");
        return settings;
    } catch (const std::exception& failure) {
        error = std::string("controls: ") + failure.what();
        return std::nullopt;
    }
}

void Controls::Face(const float yaw, const float pitch) noexcept {
    yaw_ = GYO::Engine::Math::WrapRadians(yaw);
    pitch_ = std::clamp(pitch, -sim::MaximumPitchRadians, sim::MaximumPitchRadians);
}

void Controls::Release() noexcept {
    captured_ = false;
    pending_.ClearPresses();
    fireArmed_ = false;
}

bool Controls::TakesKeys(const ControlsFrame& frame) const noexcept { return captured_ && frame.focused && !frame.uiHasPointer && !frame.escape; }

void Controls::Apply(const ControlsFrame& frame) noexcept {
    // The holster key's hold is followed whether or not the game has the pointer: a hold makes one press at most.
    bool holster = false;
    if (!frame.holsterHeld) {
        holsterSince_.reset();
        holsterPressed_ = false;
    } else {
        if (!holsterSince_) holsterSince_ = frame.seconds;
        if (!holsterPressed_ && frame.seconds - *holsterSince_ >= settings_.holsterHoldSeconds) {
            holsterPressed_ = true;
            holster = true;
        }
    }
    // A dialog over the game has the pointer, whichever way it came up (Bevy's free camera checks every frame and
    // gives the cursor back while it is disabled, bevy_camera_controller free_camera.rs).
    // A request for the pointer waits for the focus and for no dialog.
    if (!frame.focused || frame.uiHasPointer) {
        Release();
    } else if (frame.escape) {
        Release();
        pointerRequested_ = false;
    } else if (pointerRequested_ && !captured_) {
        captured_ = true;
    } else if (frame.click && frame.insideWindow && !captured_) {
        // The click that takes the pointer is not a shot.
        captured_ = true;
    } else if (TakesKeys(frame)) {
        StepInput pressed;
        pressed.fire = frame.click;
        pressed.jump = frame.jump;
        pressed.reload = frame.reload;
        pressed.interact = frame.interact;
        pressed.pickUp = frame.pickUp;
        pressed.quickUse = frame.quickUse;
        pressed.drop = frame.drop;
        pressed.holster = holster;
        pressed.select = frame.select;
        pending_.AddPresses(pressed);
        fireArmed_ = fireArmed_ || frame.click;
    }
    if (!frame.fireHeld) fireArmed_ = false;
    if (captured_) {
        pointerRequested_ = false;
        const float radiansPerCount = MouseRadiansPerCount * frame.mouseSensitivity;
        yaw_ = GYO::Engine::Math::WrapRadians(yaw_ + frame.motion.x * radiansPerCount);
        pitch_ = std::clamp(pitch_ + frame.motion.y * radiansPerCount * frame.mouseVerticalScale, -sim::MaximumPitchRadians, sim::MaximumPitchRadians);
    }
    held_ = frame;
}

StepInput Controls::Take() noexcept {
    StepInput input;
    input.present = true;
    input.yaw = yaw_;
    input.pitch = pitch_;
    if (captured_) {
        input.forward = (held_.forward ? 1.0F : 0.0F) - (held_.back ? 1.0F : 0.0F);
        input.right = (held_.right ? 1.0F : 0.0F) - (held_.left ? 1.0F : 0.0F);
        input.crouch = held_.crouch;
        input.jumpHeld = held_.jumpHeld;
        input.AddPresses(pending_);
        input.fireHeld = fireArmed_;
    }
    pending_.ClearPresses();
    return input;
}

} // namespace object_fps_pvp::present
