#pragma once

// Pointers and what they do (docs/architecture/target/v2/picking.zh-Hant.md; Bevy bevy_picking pointer.rs). A pointer
// is the mouse, a touch, or one the author drives (a gamepad's virtual cursor, a test); world_picking maps input's
// Messages to PointerInput, an author may write their own.

#include <compare>
#include <cstdint>

#include "engine/camera/Camera.hpp"
#include "engine/input/Input.hpp"
#include "engine/math/linear/Vec2.hpp"
#include "engine/time/MonotonicClock.hpp"

namespace GYO::Engine::Picking {

// A pointer's stable identity (Bevy's PointerId, pointer.rs:30). Ordered: StepPicking handles pointers in this order.
struct PointerId final {
    enum class Kind : std::uint8_t { Mouse, Touch, Custom };
    Kind kind = Kind::Mouse;
    std::uint64_t index = 0; // Touch: the platform's finger id; Custom: the author's number

    friend auto operator<=>(const PointerId&, const PointerId&) = default;
};

// The mouse (Bevy's PointerId::Mouse): the pointer world_picking maps input's mouse Messages to.
inline constexpr PointerId kMousePointer{PointerId::Kind::Mouse, 0};

// Bevy's PointerButton (pointer.rs:165).
enum class PointerButton : std::uint8_t { Primary, Secondary, Middle };
inline constexpr std::size_t kPointerButtonCount = 3;

// Where a pointer is (Bevy's Location, pointer.rs:216): a render target and a position in its logical pixels.
struct PointerLocation final {
    Camera::CameraTarget target{};
    Math::Vec2 position{};
};

// One thing a pointer did (Bevy's PointerInput, pointer.rs:284), in the order it happened.
//
// - Cancel: the whole pointer is cancelled (Bevy's PointerAction::Cancel): its drags end cancelled, its presses are
//   forgotten, it hovers nothing this frame and PointerCancelled goes to what it hovered.
// - CancelDrag: only its drags end, cancelled (Godot's ui_cancel, viewport.cpp:2310-2314); the press that began one
//   makes no click when released; the hover stays.
// - Leave: the pointer is no longer anywhere (a cursor left the window, a touch ended; Bevy's PointerLocation of
//   None, pointer.rs:184-189, and its touch pointer despawned, input.rs:285-303). Its drags end cancelled, its presses
//   are forgotten, it hovers nothing this frame; no PointerCancelled: a writer that means one sends Cancel (or
//   Release) before it. When it is the pointer's last input of the frame, the pointer is forgotten at the frame's end
//   (as one never seen); another input after it in the frame brings it back.
//
// A Cancel or a Leave anywhere in the frame empties the pointer's hover for that frame: its hits do not count.
struct PointerInput final {
    static constexpr bool kInSummary = false; // a local device's input, as input's Messages (IN-5)
    enum class Action : std::uint8_t { Press, Release, Move, Cancel, CancelDrag, Leave };
    PointerId pointer;
    PointerLocation location;                       // after the action; Leave: where it left
    Action action = Action::Move;
    PointerButton button = PointerButton::Primary;  // Press, Release
    Math::Vec2 delta{};                             // Move
    Input::KeyModifiers modifiers{};                // held at the action
    Time::TimePoint time{};                         // when it happened (the backend's stamp)
};

} // namespace GYO::Engine::Picking
