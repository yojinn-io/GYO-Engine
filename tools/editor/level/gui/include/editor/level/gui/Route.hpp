#pragma once

#include "editor/foundation/gui/Look.hpp"
#include "editor/level/Level.hpp"
#include "editor/level/Routes.hpp"
#include "editor/level/gui/MapView.hpp"

#include <imgui.h>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

// The routes of what is chosen over a map's picture, each of its points a circle with its number, and the point that is
// pulled. Only that of one thing alone can be changed. Walls do not hide them, as they do not hide the links.
namespace editor::level::gui {

class RouteLines final {
public:
    enum class Part : std::uint8_t {
        Dot = 1, // the next point begins there
        Point,
        Line, // the one that leads to the point; one more than there are points: from the last to the start
    };
    struct Grip final {
        Part part;
        std::size_t index = 0;
        float apart = 0; // from the mouse, in pixels
    };
    // What the mouse has: a point there is, or a new one that goes before the one with that index.
    struct Pull final {
        std::size_t index = 0;
        bool isNew = true;
        bool isHeld = true; // by the button; else each click makes one, until it is stopped
        std::optional<Three> ground{}; // none: nothing it could be put on is there
        // The thing itself: the route leads round to it. Another one, whose route it gets.
        std::optional<std::uint64_t> over{};
    };
    using Objects = std::vector<std::shared_ptr<const SceneObject>>;

    // The things as they are, or where they are held. canChange: it is one, and nothing holds it. ways: what the game says of
    // the ways between the points; points: what the editor says of these.
    void Follow(const Level& level, const Objects& things, bool canChange, const Problems& ways, const Problems& points);
    // The scene is another one: what the button holds was a point of the one before.
    void LetGoHeld() {
        if (pull_ && pull_->isHeld) pull_.reset();
    }

    // Of the one that can be changed; none: it has none.
    [[nodiscard]] const Route* Changed() const noexcept { return canChange_ ? &shown_.front().route : nullptr; }
    [[nodiscard]] bool IsFull() const noexcept { return most_ && !shown_.empty() && shown_.front().route.points.size() >= *most_; }

    // A point, or, with the index after the last, all of the route.
    [[nodiscard]] const std::optional<std::size_t>& Chosen() const noexcept { return chosen_; }
    [[nodiscard]] bool IsPointChosen() const noexcept { return chosen_ && *chosen_ < shown_.front().route.points.size(); }
    void Choose(const Grip& grip);
    void Unchoose() { chosen_.reset(); }

    // Of what was last drawn.
    [[nodiscard]] std::optional<Grip> Under(ImVec2 mouse) const;

    // False where there is no room for one more.
    bool Take(const Grip& grip, bool isHeld = true);
    [[nodiscard]] const std::optional<Pull>& Pulled() const noexcept { return pull_; }
    // things: under the mouse, the nearest first. ground: under it too, on the grid.
    void Over(const Level& level, const std::vector<std::uint64_t>& things, const std::optional<Three>& ground);
    // What it does where it is; none: nothing. One that no button holds goes on after a point.
    [[nodiscard]] std::optional<RouteEdit> LetGo();
    void Stop() { pull_.reset(); }

    // dot: where the one of a thing without points is, beside its name.
    void Draw(const editor::gui::Speech& speech, const MapView::Seen& seen, std::optional<ImVec2> dot, ImVec2 mouse);

private:
    struct Shown final {
        std::uint64_t id = 0;
        GYO::Engine::Math::Vec3 start{};
        Route route;
        std::vector<bool> brokenWays{};  // to each point, and from the last to the start
        std::vector<bool> wrongPoints{}; // each
        std::vector<GYO::Engine::Math::Vec3> around{}; // on the ground, when it only goes about its start
    };
    struct DrawnLine final {
        std::size_t index;
        ImVec2 from;
        ImVec2 to;
    };
    struct DrawnPoint final {
        std::size_t index;
        ImVec2 at;
    };

    // As it would be let go.
    [[nodiscard]] Shown Pulling() const;
    void DrawOne(const MapView::Seen& seen, const Shown& one, bool canTake);
    void DrawAround(const MapView::Seen& seen, const Shown& one) const;

    std::vector<Shown> shown_;
    bool canChange_ = false;
    std::optional<std::size_t> most_;
    std::optional<std::size_t> chosen_;
    std::optional<Pull> pull_;
    std::vector<Three> theirs_; // the points of the one it is over
    bool theirsLoops_ = false;
    std::vector<DrawnLine> lines_;
    std::vector<DrawnPoint> points_;
    std::optional<ImVec2> dot_;
};

} // namespace editor::level::gui
