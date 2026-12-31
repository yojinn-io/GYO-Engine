#pragma once

#include "editor/foundation/gui/FlyView.hpp"

#include <cstdint>
#include <functional>

// The mouse on a 3D view, the same in every workspace: the right button looks round, and W, A, S, D, Q and E fly while it
// is held; the middle one, or Alt with the left, turns about what is looked at; Shift with the middle one moves aside.
namespace editor::gui {

// What is left of the way to what is looked at after a notch of the wheel nearer. A notch back is the inverse, so that as
// many of them end where they began.
inline constexpr float kZoomPerNotch = 0.9F;

class EyeHand final {
public:
    enum class Hold : std::uint8_t { None, Look, Orbit, Pan };

    // After the view's item, which takes all three buttons. lookedAt is asked when one is pressed; height is the view's.
    Hold Move(FlyView& eye, float height, const std::function<GYO::Engine::Math::Vec3()>& lookedAt);
    [[nodiscard]] Hold Held() const noexcept { return hold_; }

private:
    Hold hold_ = Hold::None;
    GYO::Engine::Math::Vec3 around_{};
};

} // namespace editor::gui
