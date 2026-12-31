#pragma once

#include "editor/level/Level.hpp"
#include "editor/level/gui/Hand.hpp"
#include "editor/level/gui/MapView.hpp"
#include "editor/level/gui/Route.hpp"
#include "editor/level/gui/Wires.hpp"

#include <imgui.h>

#include <cstdint>
#include <optional>
#include <utility>
#include <variant>
#include <vector>

// The left button in the view: what it went down on, the things it has hold of, the frame it draws. It says what comes of
// it; the map and what is chosen are the window's to change.
namespace editor::level::gui {

class Mouse final {
public:
    using Ids = std::vector<std::uint64_t>;
    // What it went down on.
    struct Pressed final {
        ImVec2 at;
        GYO::Engine::Math::Ray ray;
        Ids things;
        std::optional<editor::gui::Handle> handle; // it is over the things
        std::optional<Wires::Grip> wire;           // as are these; only one of the three
        std::optional<RouteLines::Grip> route{};
        bool isShift = false;
    };
    // What it was dragged from there with.
    struct Taken final {
        std::optional<Ids> chosen; // instead of what was
        std::optional<Wires::Grip> wire;
        std::optional<RouteLines::Grip> route;
        std::optional<Error> refused; // a copy that cannot be made: the press is given up
    };
    // What it was let go with: nothing to do, what was held, a link or a part of a route that was clicked, or
    // what is chosen from now on.
    using Let = std::variant<std::monostate, Hand, Wires::Grip, RouteLines::Grip, Ids>;

    // With one more, or without it when it is there.
    [[nodiscard]] static Ids Toggled(Ids ids, std::uint64_t id);

    void Press(Pressed pressed) {
        pressed_ = std::move(pressed);
        draws_ = false;
    }
    // handlesAt: where the handles stand.
    [[nodiscard]] Taken Take(const Level& level, Ids chosen, const std::optional<Three>& handlesAt);
    void Hold(Hand hand) { hand_ = std::move(hand); }
    // As Hand::Follow; without a ray it is out of the view.
    bool Follow(const Level& level, const std::optional<GYO::Engine::Math::Ray>& ray, float cut, double step);
    [[nodiscard]] Let LetGo(const Level& level, const MapView::Seen& seen, float cut, const Ids& chosen, ImVec2 mouse);

    [[nodiscard]] bool IsDown() const noexcept { return pressed_.has_value(); }
    [[nodiscard]] const std::optional<Hand>& Held() const noexcept { return hand_; }
    // Where the frame around things to choose begins, while one is drawn.
    [[nodiscard]] std::optional<ImVec2> Frame() const { return pressed_ && draws_ ? std::optional(pressed_->at) : std::nullopt; }
    void GiveUpPress() { pressed_.reset(); }
    // Whether there was something in it.
    bool GiveUpHeld() { return std::exchange(hand_, std::nullopt).has_value(); }

private:
    struct Picked final {
        ImVec2 at;
        Ids things;
    };
    [[nodiscard]] Let PickAt(const Pressed& pressed, const Ids& chosen);

    std::optional<Picked> picked_;
    std::optional<Pressed> pressed_;
    bool draws_ = false;
    std::optional<Hand> hand_;
};

} // namespace editor::level::gui
