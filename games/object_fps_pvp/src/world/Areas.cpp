#include "object_fps_pvp/world/Areas.hpp"

#include "object_fps_pvp/world/ContentHash.hpp"
#include "world/AreaFields.hpp"
#include "world/Placeables.hpp"

#include <algorithm>
#include <any>
#include <array>
#include <cmath>
#include <cstddef>
#include <optional>
#include <string>

namespace object_fps_pvp::world {

namespace {

// Its own sides over the ground, across and along it (a turn takes +Z toward +X).
std::array<Math::Vec3, 2> SidesOf(const Area& area) {
    const float s = std::sin(area.yaw), c = std::cos(area.yaw);
    return {Math::Vec3{c, 0.0F, -s}, Math::Vec3{s, 0.0F, c}};
}
float Along(const Math::Vec3& way, const Math::Vec3& by) { return way.x * by.x + way.z * by.z; }
// How far it reaches from its middle along a way over the ground.
float ReachAlong(const Area& area, const Math::Vec3& way) {
    const std::array<Math::Vec3, 2> sides = SidesOf(area);
    return 0.5F * (area.size.x * std::abs(Along(way, sides[0])) + area.size.z * std::abs(Along(way, sides[1])));
}

} // namespace

bool Area::Holds(const Math::Vec3& place, const float past) const noexcept {
    const Math::Vec3 by = place - at;
    const std::array<Math::Vec3, 2> sides = SidesOf(*this);
    return by.y >= -past && by.y <= size.y + past && std::abs(Along(sides[0], by)) <= 0.5F * size.x + past &&
           std::abs(Along(sides[1], by)) <= 0.5F * size.z + past;
}

bool Overlap(const Area& a, const Area& b) noexcept {
    // More than what rounding puts two that touch into one another, less than anybody's width.
    constexpr float kTouch = 0.001F;
    if (a.at.y + a.size.y <= b.at.y + kTouch || b.at.y + b.size.y <= a.at.y + kTouch) return false;
    // Two boxes are apart if they are along a side of either.
    for (const Area* of : {&a, &b}) {
        for (const Math::Vec3& way : SidesOf(*of)) {
            if (std::abs(Along(way, b.at - a.at)) >= ReachAlong(a, way) + ReachAlong(b, way) - kTouch) return false;
        }
    }
    return true;
}

void HashValue(K::Hasher& h, const Area& v) {
    for (const float value : {v.at.x, v.at.y, v.at.z, v.yaw, v.size.x, v.size.y, v.size.z}) HashValue(h, value);
}

const Area* AreaAt(const Areas& areas, const Math::Vec3& place) {
    for (const K::EntityId id : areas.Entities()) {
        const Area* const area = areas.Get<Area>(id);
        if (area->Holds(place)) return area;
    }
    return nullptr;
}

const Area* AreaAt(const K::World& world, const Math::Vec3& place) {
    for (const K::EntityId id : world.Keys<Area>()) {
        const Area* const area = world.Get<Area>(id);
        if (area->Holds(place)) return area;
    }
    return nullptr;
}

const FieldTable<Area>& AreaTable() {
    static const FieldTable<Area> table = FieldTable<Area>()
                                              .Position("at", &Area::at, {"位置", "Position"})
                                              .Angle("yaw", &Area::yaw, {"向き", "Direction"}, {.initial = 0.0, .step = kYawStep})
                                              .Size("size", &Area::size, {"大きさ", "Size"}, {10.0, 5.0, 10.0});
    return table;
}

namespace {

std::optional<SceneData> ReadArea(const Json::ObjectView& data, const SceneTables& tables, SceneProblem& problem) {
    return ReadObject(AreaTable(), data, tables, "an area", problem, [](const Area& area) {
        K::Hasher h;
        HashValue(h, std::string("gyo.object_fps_pvp.area/1"));
        HashValue(h, area);
        return SceneData{.digest = Digest64(h), .put = [area](K::World& world, const K::EntityId entity) { world.Insert(entity, area); }, .read = area};
    });
}

const Area* AreaOf(const SceneObject& object) { return object.kind == kAreasKind ? std::any_cast<Area>(&object.data.read) : nullptr; }

std::optional<SceneFault> LinkAreas(SceneContent& scene, const SceneSite&) {
    for (std::size_t i = 0; i < scene.objects.size(); ++i) {
        const Area* const area = AreaOf(scene.objects[i]);
        if (area == nullptr) continue;
        const auto before = std::find_if(scene.objects.begin(), scene.objects.begin() + static_cast<std::ptrdiff_t>(i), [&](const SceneObject& other) {
            const Area* const one = AreaOf(other);
            return one != nullptr && Overlap(*one, *area);
        });
        if (before == scene.objects.begin() + static_cast<std::ptrdiff_t>(i)) continue;
        return SceneFault{.object = i,
                          .what = "it overlaps the area " + std::to_string(before->id),
                          .member = "size",
                          .message = Words{"ほかのエリアと重なっています", "It overlaps another area"}};
    }
    return std::nullopt;
}

} // namespace

std::vector<Area> AreasOf(const SceneContent& scene) {
    std::vector<Area> areas;
    for (const SceneObject& object : scene.objects) {
        if (const Area* const area = AreaOf(object)) areas.push_back(*area);
    }
    return areas;
}

Placeable PlaceableArea() {
    return {.label = {"エリア", "Area"},
            .icon = "condition",
            .firstId = 1101,
            .at = "at",
            .yaw = "yaw",
            .box = {.size = std::string("size"), .pivot = {0.5, 0.0, 0.5}, .color = std::array<double, 3>{0.35, 0.6, 0.85}},
            .fields = AreaTable().Notes()};
}

SceneKind AreasKind() {
    SceneKind kind;
    kind.name = kAreasKind;
    kind.build = [](O::WorldSetup&) {};
    kind.readScene = &ReadArea;
    kind.link = &LinkAreas;
    return kind;
}

} // namespace object_fps_pvp::world
