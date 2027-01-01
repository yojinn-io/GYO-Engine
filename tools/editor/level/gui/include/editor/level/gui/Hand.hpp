#pragma once

#include "editor/foundation/gui/Handles.hpp"
#include "editor/level/Level.hpp"

#include "engine/math/geometry/Ray.hpp"

#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

// Things held by the mouse: a new one, or some that are moved, turned or copied. They go along the ground, or as the
// handle they are held by does, and where they are let go they are put by operations, so nothing in the document changes
// before.
namespace editor::level::gui {

class Hand final {
public:
    // What a ring turns by when it does not go freely: Godot's 15 degrees (editor/scene/3d/node_3d_editor_plugin.cpp,
    // snap_rotate_value).
    static constexpr int kTurnDegrees = 15;

    enum class Does : std::uint8_t { Add = 1, Move, Copy };
    struct Thing final {
        std::shared_ptr<const SceneObject> thing; // as it was, or as a new one is
        std::uint64_t from = 0;                   // the one in the document it is or is a copy of
        Placement was{};
        // As it would be; none while it is nowhere.
        std::shared_ptr<const SceneObject> shown{};
        Placement place{};
        bool fits = false;
    };

    // Along the ground, one thing at least. grip: where the mouse has the first of them, from its place.
    Hand(const Does does, std::vector<Thing> things, const GYO::Engine::Math::Vec3 grip) : does_(does), things_(std::move(things)), grip_(grip) {}
    // By a handle that stands at a point, taken hold of along the ray. A ring turns them about the point.
    Hand(Does does, std::vector<Thing> things, editor::gui::Handle handle, const Three& at, const GYO::Engine::Math::Ray& ray);

    // Under the ray, in steps; step 0: freely. What it is held over then is no ground, moved ones stay where they were
    // last. Whether anything changed.
    bool Follow(const Level& level, const GYO::Engine::Math::Ray& ray, float cut, double step);
    // Out of the view there is nowhere to put a new one.
    bool Leave();

    [[nodiscard]] Does What() const noexcept { return does_; }
    [[nodiscard]] const std::vector<Thing>& Things() const noexcept { return things_; }
    [[nodiscard]] std::optional<editor::gui::Handle> By() const noexcept { return by_; }
    // They are somewhere, all or none of them.
    [[nodiscard]] bool IsShown() const noexcept { return things_.front().shown != nullptr; }
    [[nodiscard]] bool Fits() const;
    // How far they are turned about their middle, all together; one alone turns where it stands.
    [[nodiscard]] double Turned() const noexcept { return turned_; }
    // Its back was put to a wall.
    [[nodiscard]] bool IsAtWall() const noexcept { return atWall_; }

private:
    // Turned about the handle's point, then moved.
    bool Go(const Level& level, const Three& way, double turn);
    bool Put(const Level& level, const std::vector<Placement>& places, double turn = 0);

    Does does_;
    std::vector<Thing> things_;
    GYO::Engine::Math::Vec3 grip_{};
    std::optional<editor::gui::Handle> by_;
    Three at_{};
    std::optional<float> from_; // along the handle
    double turned_ = 0;
    bool atWall_ = false;
};

// Those of these that can be moved, as they are.
[[nodiscard]] std::vector<Hand::Thing> ThingsOf(const Level& level, const std::vector<std::uint64_t>& ids);

} // namespace editor::level::gui
