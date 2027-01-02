#pragma once

#include "editor/foundation/Values.hpp"

#include "engine/json/Document.hpp"
#include "engine/math/geometry/Aabb.hpp"
#include "engine/math/geometry/Ray.hpp"

#include <limits>
#include <cmath>
#include <optional>
#include <string>
#include <utility>
#include <vector>

// Where things can be in a map: the box a thing fills, the map's solid boxes, the ground, a wall to stand against.
namespace editor::level {

// A thing's box, turned about +Y: yaw 0 faces +Z and a quarter turn +X, as in the game.
struct ObjectBox final {
    GYO::Engine::Math::Vec3 center{};
    GYO::Engine::Math::Vec3 half{};
    float yaw = 0;

    [[nodiscard]] GYO::Engine::Math::Vec3 Right() const { return {std::cos(yaw), 0, -std::sin(yaw)}; }
    [[nodiscard]] GYO::Engine::Math::Vec3 Forward() const { return {std::sin(yaw), 0, std::cos(yaw)}; }
};

// Whether it can be a coordinate or an angle: no map is larger, and a float holds it.
[[nodiscard]] bool IsInReach(double number);
[[nodiscard]] GYO::Engine::Math::Vec3 ToVec3(const Three& three);
// As a file has it: to a tenth of a millimetre, and angles (-1.5707963) so that a thing turned a quarter and back is on the
// line it was.
[[nodiscard]] Three AsWritten(Three at);
[[nodiscard]] Placement AsWritten(Placement place);
[[nodiscard]] std::string TextOfPlace(const Three& at);
[[nodiscard]] std::string TextOfAngle(double angle);
// The nearest whole number of steps; as it is with a step of 0.
[[nodiscard]] double OnGrid(double value, double step);

// Where the data says the thing is; none while its position is not one.
[[nodiscard]] std::optional<Placement> PlaceOf(const Kind& kind, const GYO::Engine::Json::ObjectView& data);
// The box the description gives the data; none while a value it needs is not one.
[[nodiscard]] std::optional<ObjectBox> BoxOf(const Kind& kind, const GYO::Engine::Json::ObjectView& data);

// A map can be shown cut at a height: what is from there up is not there, a thing that stands at it is on the floor there
// and is. The height of a map shown whole.
inline constexpr float kNoCut = std::numeric_limits<float>::infinity();

// In metres: what is in another by less only touches it. Not all of that is so for the game.
inline constexpr float kTouch = 0.002F;

// What a map stops bodies with.
class Solid final {
public:
    Solid(std::vector<GYO::Engine::Math::Aabb> boxes, std::optional<float> floor) : boxes_(std::move(boxes)), floor_(floor) {}

    [[nodiscard]] const std::vector<GYO::Engine::Math::Aabb>& Boxes() const noexcept { return boxes_; }
    // The ground everywhere at one height; none where the ground is boxes.
    [[nodiscard]] const std::optional<float>& Floor() const noexcept { return floor_; }

    // Whether the box is free of the walls and the ground. Touching them is.
    [[nodiscard]] bool Fits(const ObjectBox& box) const;
    // Whether something is right under some of it.
    [[nodiscard]] bool Holds(ObjectBox box) const;

    // A ray that begins in a wall leaves it first, as one sees out of it.

    // The ground a ray meets: the first thing it hits, when it hits it from above; not what is behind a wall. The top of
    // a wall that was cut is no ground.
    [[nodiscard]] std::optional<GYO::Engine::Math::Vec3> GroundAt(const GYO::Engine::Math::Ray& ray, float cut = kNoCut) const;
    // How far along a ray the first wall, roof or ground is, in the ray's own lengths.
    [[nodiscard]] std::optional<float> SolidAt(const GYO::Engine::Math::Ray& ray, float cut = kNoCut) const;

    // Where a thing goes that is held over a point of the ground: on the step's grid along the ground, and for a kind
    // that stands against walls with its back flat on a wall near enough, along which it keeps to the grid. Its yaw is
    // the wall's then, and none otherwise.
    [[nodiscard]] Placement Settle(const Kind& kind, const GYO::Engine::Json::ObjectView& data, const Three& point,
                                   double step) const;
    // From the side of a box that stands against a wall to the nearest wall beside it; none when there is none.
    [[nodiscard]] std::optional<float> ToCorner(const ObjectBox& box) const;

private:
    struct Met final {
        float t;
        bool onTop;
    };
    [[nodiscard]] std::optional<Met> FirstMet(const GYO::Engine::Math::Ray& ray, float cut) const;

    std::vector<GYO::Engine::Math::Aabb> boxes_;
    std::optional<float> floor_;
};

} // namespace editor::level
