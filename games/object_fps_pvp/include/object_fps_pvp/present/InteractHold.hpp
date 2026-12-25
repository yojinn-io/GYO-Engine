#pragma once

// E at a container on the ground says two things (the user's 2026-12-24): tapped, it is opened and searched; held, it is
// picked up. Only the Client tells them apart; the authority is asked for one or the other. Everything else E is pressed
// at answers at the press itself: nothing to wait for.

#include <cstdint>
#include <optional>

namespace object_fps_pvp::present {

// Seconds: how long E is held to pick up, how long before the hold is shown (so a tap flashes nothing), how long the
// authority's answer is waited for, and how long what came of a hold is said.
struct InteractHoldSettings final {
    double pickUp = 0.0;
    double shownAfter = 0.0;
    double answer = 0.0;
    double result = 0.0;
};

class InteractHold final {
public:
    // What the interaction key means at the focus now.
    struct Target final {
        std::uint64_t id = 0;
        // A container on the ground: a tap and a hold are told apart. fits: it could be picked up.
        bool holds = false;
        bool fits = false;
    };
    struct Frame final {
        double seconds = 0.0;
        bool pressed = false;  // went down this frame
        bool held = false;
        // The game has the pointer and the keys (no page, no menu, the window's focus) and the own player lives.
        bool allowed = false;
        bool alive = false;
        std::optional<Target> target;
        // Whether what the hold began at (Holding) still lies there.
        bool lies = false;
        // The own player's last pickup, as the authority tells it (PickupRecord::tick).
        std::uint64_t pickedUpAt = 0;
    };
    enum class Asks : std::uint8_t { Nothing, Interact, PickUp };
    enum class Says : std::uint8_t {
        Nothing,
        Stopped,  // another focus, or something came between: neither picked up nor opened
        Gone,     // another took it meanwhile
        Failed,   // asked for, and it did not come in time
    };

    explicit InteractHold(const InteractHoldSettings& settings) noexcept : settings_(settings) {}

    // One frame. A press at a container on the ground asks nothing yet: let go, it is an Interact (however long it was
    // held, when what lies there does not fit); held to the settings, a PickUp. Another target, the target gone or
    // anything that takes the keys ends it, and asks nothing until the key is pressed anew. A press at what a pickup was
    // asked of and not yet answered asks nothing; any other leaves what came of the last hold behind.
    [[nodiscard]] Asks Step(const Frame& frame) noexcept;

    // The target of the hold under way.
    [[nodiscard]] std::optional<std::uint64_t> Holding() const noexcept { return holding_ ? std::optional(holding_->id) : std::nullopt; }
    // How far the hold has come, 0 to 1; none: no hold, not shown yet, or it does not fit (nothing to wait for).
    [[nodiscard]] std::optional<float> Progress() const noexcept { return progress_; }
    // What came of the last hold, while it is said.
    [[nodiscard]] Says Said() const noexcept { return said_; }

private:
    struct Hold final {
        std::uint64_t id = 0;
        double since = 0.0;
        bool fits = false;
    };
    struct Asked final {
        std::uint64_t id = 0;
        double at = 0.0;
        std::uint64_t pickedUpAt = 0;
    };
    void Say(Says what, double now) noexcept;

    InteractHoldSettings settings_;
    std::optional<Hold> holding_;
    std::optional<Asked> asked_;
    std::optional<float> progress_;
    Says said_ = Says::Nothing;
    double saidAt_ = 0.0;
};

} // namespace object_fps_pvp::present
