#include "editor/level/Placing.hpp"

#include "editor/foundation/Files.hpp"
#include "editor/foundation/JsonRead.hpp"

#include "engine/asset/ContentPath.hpp"
#include "engine/math/geometry/Intersection.hpp"
#include "engine/voxel_map/VoxelMap.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <utility>

namespace editor::level {
namespace {

namespace Asset = GYO::Engine::Asset;
namespace Base = GYO::Engine::Base;
namespace Json = GYO::Engine::Json;
namespace Math = GYO::Engine::Math;
namespace VoxelMap = GYO::Engine::VoxelMap;

// How deep two boxes may be in each other and still only touch: positions are written to a tenth of a millimetre.
constexpr float kTouch = 0.002F;
// How far over what is under it a thing still stands on it.
constexpr float kHeld = 0.1F;
// How near a wall a thing's back is drawn to it, in metres.
constexpr double kWallReach = 0.3;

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

Math::Vec3 ToVec3(const Three& three) {
    return {static_cast<float>(three[0]), static_cast<float>(three[1]), static_cast<float>(three[2])};
}

// How far the boxes are apart along an axis; less than 0: how deep they are in each other.
float Apart(const ObjectBox& box, const Math::Vec3 right, const Math::Vec3 forward, const Math::Aabb& other, const Math::Vec3 axis) {
    const Math::Vec3 half = Math::Extents(other);
    const float reach = box.half.x * std::abs(Math::Dot(right, axis)) + box.half.y * std::abs(axis.y) +
                        box.half.z * std::abs(Math::Dot(forward, axis)) + half.x * std::abs(axis.x) +
                        half.y * std::abs(axis.y) + half.z * std::abs(axis.z);
    return std::abs(Math::Dot(Math::Center(other) - box.center, axis)) - reach;
}

double OnGrid(const double value, const double step) {
    return step > 0 ? std::round(value / step) * step : value;
}

} // namespace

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

bool Solid::Fits(const ObjectBox& box) const {
    if (floor_ && box.center.y - box.half.y < *floor_ - kTouch) return false;
    const Math::Vec3 right{std::cos(box.yaw), 0, -std::sin(box.yaw)};
    const Math::Vec3 forward{std::sin(box.yaw), 0, std::cos(box.yaw)};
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

std::optional<Math::Vec3> Solid::GroundAt(const Math::Ray& ray) const {
    std::optional<float> nearest;
    bool above = false;
    for (const Math::Aabb& box : boxes_) {
        const auto t = Math::Intersect(ray, box);
        if (!t || (nearest && *t >= *nearest)) continue;
        nearest = t;
        above = ray.origin.y >= box.maximum.y && std::abs(Math::PointAt(ray, *t).y - box.maximum.y) <= kTouch;
    }
    if (floor_ && ray.direction.y < 0 && ray.origin.y >= *floor_) {
        const float t = (*floor_ - ray.origin.y) / ray.direction.y;
        if (!nearest || t < *nearest) {
            nearest = t;
            above = true;
        }
    }
    return nearest && above ? std::optional(Math::PointAt(ray, *nearest)) : std::nullopt;
}

Placement Solid::Settle(const Kind& kind, const Json::ObjectView& data, const Three& point, const double step) const {
    Placement place{{OnGrid(point[0], step), point[1], OnGrid(point[2], step)}, std::nullopt};
    const auto size = SizeOf(kind, data);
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
            place = {{OnGrid(point[0], step), point[1], OnGrid(point[2], step)}, side.yaw};
            place.at[side.axis] = face - side.sign * behind;
        }
    }
    return place;
}

Result<Solid> ReadSolid(const Project& project, const MapEntry& map) {
    const Asset::CatalogEntry* found = nullptr;
    if (project.catalogs) {
        for (const Asset::Catalog& catalog : project.catalogs->catalogs) {
            for (const Asset::CatalogEntry& entry : catalog.assets) {
                if (entry.id.Text() == map.map) found = &entry;
            }
        }
    }
    if (found == nullptr) return Base::Err(Error::Make(ErrorCode::Unknown, "the catalogs have no such map", map.map));
    const auto text = ReadText(project.PathOf(found->path));
    if (!text) return Base::Err(text.error());
    const auto index = VoxelMap::ParseVoxelMap(*text);
    if (!index) return Base::Err(detail::Invalid("not a map", Base::CauseDetail(index.error(), found->path)));
    VoxelMap::VoxelGeometry geometry;
    for (const VoxelMap::VoxelMapRegion& region : index->regions) {
        const auto path = Asset::ResolveReferencePath(found->path, region.file);
        if (!path) return Base::Err(detail::Invalid("not the name of a file", region.file));
        const auto regionText = ReadText(project.PathOf(*path));
        if (!regionText) return Base::Err(regionText.error());
        auto read = VoxelMap::ParseVoxelRegion(*regionText, *index, region.at);
        if (!read) return Base::Err(detail::Invalid("not a part of the map", Base::CauseDetail(read.error(), *path)));
        for (VoxelMap::VoxelChunkDocument& chunk : read->chunks) {
            chunk.quads.clear(); // the boxes alone
            VoxelMap::AppendVoxelChunk(geometry, chunk, *index);
        }
    }
    return Solid(std::move(geometry.colliders), map.floor ? std::optional(static_cast<float>(*map.floor)) : std::nullopt);
}

} // namespace editor::level
