#include "editor/level/Placing.hpp"

#include "editor/foundation/JsonRead.hpp"

#include "engine/base/Assert.hpp"
#include "engine/json/Writer.hpp"
#include "engine/math/geometry/Intersection.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <utility>

namespace editor::level {
namespace {

namespace Json = GYO::Engine::Json;
namespace Math = GYO::Engine::Math;

// How deep two boxes may be in each other and still only touch: positions are written to a tenth of a millimetre.
constexpr float kTouch = 0.002F;
// How far over what is under it a thing still stands on it.
constexpr float kHeld = 0.1F;
// How near a wall a thing's back is drawn to it, in metres.
constexpr double kWallReach = 0.3;
constexpr double kPlaces = 1e4;
constexpr double kAnglePlaces = 1e7;

double Rounded(const double value, const double places) {
    return std::round(value * places) / places + 0.0; // no -0.0
}

std::optional<double> NumberIn(const Json::ObjectView& data, const std::string& member) {
    const auto value = data.Find(member);
    return value && value->AsDouble() ? std::optional(*value->AsDouble()) : std::nullopt;
}

std::optional<Three> ThreeIn(const Json::ObjectView& data, const std::string& member) {
    const auto value = data.Find(member);
    return value ? detail::ThreeNumbers(*value) : std::nullopt;
}

std::optional<Three> SizeOf(const Kind& kind, const Json::ObjectView& data) {
    if (const auto* fixed = std::get_if<Three>(&kind.box.size)) return *fixed;
    if (const auto* field = std::get_if<std::string>(&kind.box.size)) return ThreeIn(data, *field);
    Three size{};
    const auto& sides = std::get<std::array<std::string, 3>>(kind.box.size);
    for (std::size_t side = 0; side < size.size(); ++side) {
        const auto number = NumberIn(data, sides[side]);
        if (!number) return std::nullopt;
        size[side] = *number;
    }
    return size;
}

// How far the boxes are apart along an axis; less than 0: how deep they are in each other.
float Apart(const ObjectBox& box, const Math::Vec3 right, const Math::Vec3 forward, const Math::Aabb& other, const Math::Vec3 axis) {
    const Math::Vec3 half = Math::Extents(other);
    const float reach = box.half.x * std::abs(Math::Dot(right, axis)) + box.half.y * std::abs(axis.y) +
                        box.half.z * std::abs(Math::Dot(forward, axis)) + half.x * std::abs(axis.x) +
                        half.y * std::abs(axis.y) + half.z * std::abs(axis.z);
    return std::abs(Math::Dot(Math::Center(other) - box.center, axis)) - reach;
}

} // namespace

Math::Vec3 ToVec3(const Three& three) {
    return {static_cast<float>(three[0]), static_cast<float>(three[1]), static_cast<float>(three[2])};
}

Three AsWritten(Three at) {
    for (double& number : at) number = Rounded(number, kPlaces);
    return at;
}

Placement AsWritten(Placement place) {
    place.at = AsWritten(place.at);
    if (place.yaw) place.yaw = Rounded(*place.yaw, kAnglePlaces);
    return place;
}

std::string TextOfPlace(const Three& at) {
    std::string text;
    Json::Writer writer(text);
    writer.BeginArray();
    for (const double number : at) writer.Double(number);
    writer.EndArray();
    GYO_ASSERT(writer.Finish().has_value());
    return text;
}

double OnGrid(const double value, const double step) {
    return step > 0 ? std::round(value / step) * step : value;
}

bool IsInReach(const double number) {
    return std::abs(number) < 1e6;
}

std::optional<Placement> PlaceOf(const Kind& kind, const Json::ObjectView& data) {
    const auto at = ThreeIn(data, kind.at);
    return at ? std::optional(Placement{*at, NumberIn(data, kind.yaw)}) : std::nullopt;
}

std::optional<ObjectBox> BoxOf(const Kind& kind, const Json::ObjectView& data) {
    const auto place = PlaceOf(kind, data);
    const auto size = SizeOf(kind, data);
    if (!place || !place->yaw || !size || !std::ranges::all_of(place->at, IsInReach) || !std::ranges::all_of(*size, IsInReach)) return std::nullopt;
    const Three& at = place->at;
    const double sine = std::sin(*place->yaw);
    const double cosine = std::cos(*place->yaw);
    // From the position to the middle, in the thing's own directions: +X turns to (cos, 0, -sin), +Z to (sin, 0, cos).
    const Three& pivot = kind.box.pivot;
    const double x = (0.5 - pivot[0]) * (*size)[0];
    const double z = (0.5 - pivot[2]) * (*size)[2];
    const Three center{at[0] + x * cosine + z * sine, at[1] + (0.5 - pivot[1]) * (*size)[1], at[2] - x * sine + z * cosine};
    return ObjectBox{ToVec3(center), ToVec3(*size) * 0.5F, static_cast<float>(*place->yaw)};
}

std::vector<std::optional<float>> RingsOf(const Kind& kind, const Json::ObjectView& data) {
    std::vector<std::optional<float>> rings;
    for (const std::string& name : kind.rings) {
        const auto radius = NumberIn(data, name);
        rings.push_back(radius && *radius > 0 && IsInReach(*radius) ? std::optional(static_cast<float>(*radius)) : std::nullopt);
    }
    return rings;
}

bool Solid::Fits(const ObjectBox& box) const {
    if (floor_ && box.center.y - box.half.y < *floor_ - kTouch) return false;
    const Math::Vec3 right = box.Right();
    const Math::Vec3 forward = box.Forward();
    const std::array axes{Math::Vec3{1, 0, 0}, Math::Vec3{0, 1, 0}, Math::Vec3{0, 0, 1}, right, forward};
    // Two boxes are in each other when no axis of either separates them.
    return std::ranges::none_of(boxes_, [&](const Math::Aabb& other) {
        return std::ranges::all_of(axes, [&](const Math::Vec3 axis) { return Apart(box, right, forward, other, axis) < -kTouch; });
    });
}

bool Solid::Holds(ObjectBox box) const {
    box.center.y -= kHeld;
    return !Fits(box);
}

std::optional<Solid::Met> Solid::FirstMet(const Math::Ray& ray, const float cut) const {
    std::optional<Met> first;
    for (const Math::Aabb& box : boxes_) {
        if (box.minimum.y >= cut) continue;
        Math::Aabb shown = box;
        shown.maximum.y = std::min(box.maximum.y, cut);
        const auto t = Math::Intersect(ray, shown);
        if (!t || *t <= 0 || (first && *t >= first->t)) continue;
        // On the box's own top: where it is cut there is nothing to stand on.
        first = Met{*t, ray.origin.y >= box.maximum.y && std::abs(Math::PointAt(ray, *t).y - box.maximum.y) <= kTouch};
    }
    if (floor_ && *floor_ <= cut && ray.direction.y < 0 && ray.origin.y > *floor_) {
        const float t = (*floor_ - ray.origin.y) / ray.direction.y;
        if (!first || t < first->t) first = Met{t, true};
    }
    return first;
}

std::optional<float> Solid::SolidAt(const Math::Ray& ray, const float cut) const {
    const auto first = FirstMet(ray, cut);
    return first ? std::optional(first->t) : std::nullopt;
}

std::optional<Math::Vec3> Solid::GroundAt(const Math::Ray& ray, const float cut) const {
    const auto first = FirstMet(ray, cut);
    return first && first->onTop ? std::optional(Math::PointAt(ray, first->t)) : std::nullopt;
}

Placement Solid::Settle(const Kind& kind, const Json::ObjectView& data, const Three& point, const double step) const {
    const auto size = SizeOf(kind, data);
    // Its foot is on the ground, wherever in its box the position is.
    const double height = point[1] + (size ? kind.box.pivot[1] * (*size)[1] : 0);
    Placement place{{OnGrid(point[0], step), height, OnGrid(point[2], step)}, std::nullopt};
    if (!kind.againstWall || !size) return place;
    struct Side final {
        std::size_t axis;
        double sign; // the wall is this way along the axis
        double yaw;  // facing away from it
    };
    constexpr double kQuarter = std::numbers::pi / 2;
    const double behind = kind.box.pivot[2] * (*size)[2];
    const float middle = static_cast<float>(point[1] + (*size)[1] / 2);
    double nearest = behind + kWallReach;
    for (const Side side : {Side{0, 1, -kQuarter}, Side{0, -1, kQuarter}, Side{2, 1, std::numbers::pi}, Side{2, -1, 0}}) {
        for (const Math::Aabb& box : boxes_) {
            if (box.minimum.y >= middle || box.maximum.y <= middle) continue;
            const bool alongX = side.axis == 0;
            const double along = point[alongX ? 2 : 0];
            if (along < (alongX ? box.minimum.z : box.minimum.x) || along > (alongX ? box.maximum.z : box.maximum.x)) continue;
            const float face = side.sign > 0 ? (alongX ? box.minimum.x : box.minimum.z) : (alongX ? box.maximum.x : box.maximum.z);
            const double distance = (face - point[side.axis]) * side.sign;
            if (distance < 0 || distance > nearest) continue;
            nearest = distance;
            place = {{OnGrid(point[0], step), height, OnGrid(point[2], step)}, side.yaw};
            place.at[side.axis] = face - side.sign * behind;
        }
    }
    return place;
}

std::optional<float> Solid::ToCorner(const ObjectBox& box) const {
    const Math::Vec3 right = box.Right();
    std::optional<float> nearest;
    for (const float side : {1.0F, -1.0F}) {
        const auto wall = SolidAt({box.center, right * side});
        if (wall && (!nearest || *wall < *nearest)) nearest = wall;
    }
    return nearest ? std::optional(std::max(*nearest - box.half.x, 0.0F)) : std::nullopt;
}

} // namespace editor::level
