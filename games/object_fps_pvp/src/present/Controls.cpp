#include "object_fps_pvp/present/Controls.hpp"

#include "object_fps_pvp/present/HitFeedback.hpp"
#include "object_fps_pvp/sim/ViewLimits.hpp"

#include "data/FieldTable.hpp"
#include "data/JsonFields.hpp"
#include "present/Records.hpp"
#include "engine/math/scalar/Angle.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <utility>

namespace object_fps_pvp::present {

namespace {

using data::Words;

struct FileFields final {
    double holster = 0.0;
    double pickUp = 0.0;
    double shownAfter = 0.0;
    double answer = 0.0;
    double result = 0.0;
};

data::NumberSpec Seconds(const double initial, Words help) {
    return {.range = {.above = 0.0}, .initial = initial, .unit = "s", .refusal = "is not a finite positive number", .help = std::move(help)};
}

const data::FieldTable<FileFields, data::NoTables>& FileTable() {
    static const auto table =
        data::FieldTable<FileFields, data::NoTables>()
            .Version(2)
            .Number("holster_hold_seconds", &FileFields::holster, {"銃をしまう：押し続ける時間", "Put the gun away: hold for"},
                    Seconds(0.4, {"銃をしまうキーを、これだけ押し続けるとしまいます", "The gun is put away once its key has been held this long"}))
            .Number("pick_up_hold_seconds", &FileFields::pickUp, {"バッグを拾う：押し続ける時間", "Pick a bag up: hold for"},
                    Seconds(0.4, {"地面のバッグは、キーを短く押すと開き、これだけ押し続けると拾います", "A bag on the ground is opened by a tap of the key, and picked up once it has been held this long"}))
            .Number("pick_up_shown_after_seconds", &FileFields::shownAfter, {"バッグを拾う：輪が出るまで", "Pick a bag up: ring appears after"},
                    Seconds(0.1, {"押し始めてから、進み具合の輪が出るまで。上の「押し続ける時間」より短くします",
                                  "From the press until the ring that shows how far it is. Shorter than the hold above"}))
            .Number("pick_up_answer_seconds", &FileFields::answer, {"バッグを拾う：返事を待つ時間", "Pick a bag up: wait for the answer"},
                    Seconds(1.0, {"押し終わってから、拾えたかどうかをサーバーに聞いて待つ時間。過ぎると、拾えなかったことにします",
                                  "How long the server is waited for, to say whether it was picked up. After that it was not"}))
            .Number("pick_up_result_seconds", &FileFields::result, {"バッグを拾う：結果を見せる時間", "Pick a bag up: result shown for"},
                    Seconds(1.0, {"拾えなかったときや、途中で目をそらしたとき、その知らせを出しておく時間",
                                  "How long it says that it was not picked up, or that you looked away"}))
            .Rule("pick_up_shown_after_seconds",
                  {"「バッグを拾う：押し続ける時間」より短くしてください", "Make it shorter than the hold that picks a bag up"},
                  [](const FileFields& read, const data::NoTables&) {
                      return read.shownAfter < read.pickUp ? std::nullopt : std::optional<std::string>("pick_up_shown_after_seconds is not under pick_up_hold_seconds");
                  });
    return table;
}

} // namespace

data::RecordNote ControlsRecord() {
    return {.files = {"controls", {"操作", "Controls"}, data::OneFile{kControlsFile}}, .fields = FileTable().Notes()};
}

std::optional<ControlsSettings> ParseControlsSettings(const std::string& text, data::Refusal& refusal) {
    return data::ReadOrRefuse(refusal, [&] {
        const auto document = data::ParseDocument(text);
        const FileFields read = FileTable().Read(data::AsObject(document.Root(), "the controls"), {}, "the controls");
        return ControlsSettings{.holsterHoldSeconds = read.holster,
                                .interact = {.pickUp = read.pickUp, .shownAfter = read.shownAfter, .answer = read.answer, .result = read.result}};
    });
}

std::optional<ControlsSettings> ParseControlsSettings(const std::string& text, std::string& error) {
    data::Refusal refusal;
    auto settings = ParseControlsSettings(text, refusal);
    error = settings ? std::string() : "controls: " + refusal.detail;
    return settings;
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
