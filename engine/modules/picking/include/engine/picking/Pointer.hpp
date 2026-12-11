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

// Bevy's PointerButton (pointer.rs:165).
enum class PointerButton : std::uint8_t { Primary, Secondary, Middle };
inline constexpr std::size_t kPointerButtonCount = 3;

// Where a pointer is (Bevy's Location, pointer.rs:216): a render target and a position in its logical pixels.
struct PointerLocation final {
    Camera::CameraTarget target{};
    Math::Vec2 position{};
};

// One thing a pointer did (Bevy's PointerInput, pointer.rs:284), in the order it happened.
struct PointerInput final {
    static constexpr bool kInSummary = false; // a local device's input, as input's Messages (IN-5)
    enum class Action : std::uint8_t { Press, Release, Move, Cancel };
    PointerId pointer;
    PointerLocation location;                       // after the action
    Action action = Action::Move;
    PointerButton button = PointerButton::Primary;  // Press, Release
    Math::Vec2 delta{};                             // Move
    Input::KeyModifiers modifiers{};                // held at the action
    Time::TimePoint time{};                         // when it happened (the backend's stamp)
};

} // namespace GYO::Engine::Picking
