#pragma once

#include "engine/math/geometry/Ray.hpp"
#include "engine/math/linear/Vec3.hpp"

#include <imgui.h>

#include <cstdint>
#include <functional>
#include <optional>
#include <vector>

// What moves a thing in one direction or turns it: an arrow along each of the world's axes and a ring about +Y, over
// the picture. How the mouse is followed is Bevy's (crates/bevy_gizmos/src/transform_gizmo.rs, transform_gizmo_drag).
namespace editor::gui {

enum class Handle : std::uint8_t { X = 1, Y, Z, Turn };

class Handles final {
public:
    using OnScreen = std::function<std::optional<ImVec2>(GYO::Engine::Math::Vec3)>;

    // size: an arrow's length in metres.
    Handles(GYO::Engine::Math::Vec3 at, float size, bool turns, const OnScreen& onScreen);

    // The nearest one the mouse is on.
    [[nodiscard]] std::optional<Handle> Under(ImVec2 mouse) const;
    void Draw(std::optional<Handle> lit) const;

private:
    struct Line final {
        Handle handle;
        std::vector<std::optional<ImVec2>> points; // none: behind the eye
    };
    std::vector<Line> lines_;
};

// Where along an arrow a ray is nearest to it, in metres from the point; for the ring, the direction from the point in
// which the ray meets its plane, in radians as a yaw is. None where that says nothing: along the arrow, or behind.
[[nodiscard]] std::optional<float> Reach(Handle handle, GYO::Engine::Math::Vec3 at, const GYO::Engine::Math::Ray& ray);

} // namespace editor::gui
