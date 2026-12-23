#include "object_fps_pvp/present/InteractHold.hpp"

#include <algorithm>

namespace object_fps_pvp::present {

void InteractHold::Say(const Says what, const double now) noexcept {
    said_ = what;
    saidAt_ = now;
}

InteractHold::Asks InteractHold::Step(const Frame& frame) noexcept {
    const double now = frame.seconds;
    if (said_ != Says::Nothing && now - saidAt_ >= settings_.result) said_ = Says::Nothing;
    if (asked_) {
        if (frame.pickedUpAt != asked_->pickedUpAt || !frame.alive) {
            asked_.reset();
        } else if (now - asked_->at >= settings_.answer) {
            asked_.reset();
            Say(Says::Failed, now);
        }
    }
    progress_.reset();
    if (frame.pressed && frame.allowed && !holding_) {
        // It comes in a moment, and is gone from the ground then: no other took it.
        if (asked_ && frame.target && frame.target->id == asked_->id) return Asks::Nothing;
        said_ = Says::Nothing;
        asked_.reset();
        // At nothing the Client sees too: the authority's view may still find something.
        if (!frame.target || !frame.target->holds) return Asks::Interact;
        holding_ = Hold{frame.target->id, now, frame.target->fits};
    }
    if (!holding_) return Asks::Nothing;

    // Why it ends, the plainest first: a dead player's screen says enough.
    if (!frame.allowed) {
        holding_.reset();
        if (frame.alive) Say(Says::Stopped, now);
        return Asks::Nothing;
    }
    if (!frame.target || frame.target->id != holding_->id || !frame.target->holds) {
        const bool lies = frame.lies;
        holding_.reset();
        Say(lies ? Says::Stopped : Says::Gone, now);
        return Asks::Nothing;
    }
    // A hold that did not fit at some time asks for no pickup later on: the player saw no ring.
    holding_->fits = holding_->fits && frame.target->fits;
    if (!frame.held) {
        holding_.reset();
        return Asks::Interact;
    }
    const double held = now - holding_->since;
    if (!holding_->fits) return Asks::Nothing;
    if (held >= settings_.pickUp) {
        asked_ = Asked{holding_->id, now, frame.pickedUpAt};
        holding_.reset();
        return Asks::PickUp;
    }
    if (held >= settings_.shownAfter) progress_ = static_cast<float>(std::clamp(held / settings_.pickUp, 0.0, 1.0));
    return Asks::Nothing;
}

} // namespace object_fps_pvp::present
