#include "editor/level/Spawns.hpp"

#include "editor/foundation/JsonRead.hpp"

#include "engine/math/geometry/Aabb.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <limits>
#include <map>
#include <optional>
#include <utility>

namespace editor::level {
namespace {

namespace Base = GYO::Engine::Base;
namespace Json = GYO::Engine::Json;
namespace Math = GYO::Engine::Math;

// The walls by the part of the map they are in: a map of 250 m has tens of thousands, and every place is asked about.
class Parts final {
public:
    explicit Parts(const Grounds& grounds) : floor_(grounds.walls.Floor()) {
        // A body in a part may reach out of it.
        const float reach = static_cast<float>(grounds.player.radius) + 2 * kTouch;
        std::map<Key, std::vector<Math::Aabb>> boxes;
        for (const Math::Aabb& box : grounds.walls.Boxes()) {
            const Key least = KeyOf(box.minimum.x - reach, box.minimum.z - reach);
            const Key most = KeyOf(box.maximum.x + reach, box.maximum.z + reach);
            for (int x = least.first; x <= most.first; ++x) {
                for (int z = least.second; z <= most.second; ++z) boxes[{x, z}].push_back(box);
            }
        }
        for (auto& [key, some] : boxes) parts_.emplace(key, Solid(std::move(some), floor_));
    }

    [[nodiscard]] const Solid& At(const float x, const float z) const {
        const auto part = parts_.find(KeyOf(x, z));
        return part != parts_.end() ? part->second : none_;
    }

private:
    using Key = std::pair<int, int>;
    static Key KeyOf(const float x, const float z) {
        constexpr float kPart = 4; // in metres
        return {static_cast<int>(std::floor(x / kPart)), static_cast<int>(std::floor(z / kPart))};
    }

    std::optional<float> floor_;
    std::map<Key, Solid> parts_;
    Solid none_{{}, floor_};
};

double Apart(const Three& one, const Three& other) { return std::hypot(one[0] - other[0], one[1] - other[1], one[2] - other[2]); }

class Search final {
public:
    explicit Search(const Grounds& grounds) : grounds_(grounds), parts_(grounds) {}

    // taken: where the others are.
    [[nodiscard]] std::optional<Three> Nearest(const Three& from, const std::vector<Three>& taken) const {
        constexpr double kStep = 0.25;
        const double radius = grounds_.player.radius;
        const double width = grounds_.width - 2 * radius;
        const double depth = grounds_.depth - 2 * radius;
        if (width < 0 || depth < 0) return std::nullopt;
        // Around the place in the map that is nearest, ring by ring: nothing in a ring is nearer to where it was than the
        // ring is wide.
        const double x = std::clamp(from[0], radius, radius + width);
        const double z = std::clamp(from[2], radius, radius + depth);
        const int rings = static_cast<int>(std::ceil(std::max(width, depth) / kStep));
        std::optional<Three> nearest;
        double farthest = std::numeric_limits<double>::infinity();
        const auto look = [&](const int alongX, const int alongZ) {
            const Three at{x + alongX * kStep, 0, z + alongZ * kStep};
            if (at[0] < radius || at[0] > radius + width || at[2] < radius || at[2] > radius + depth) return;
            const Solid& walls = parts_.At(static_cast<float>(at[0]), static_cast<float>(at[2]));
            const auto lookAt = [&](const float height) {
                const Three foot = AsWritten(Three{at[0], height, at[2]});
                if (Apart(foot, from) >= farthest || !IsRoomAt(walls, foot) || std::ranges::any_of(taken, [&](const Three& other) { return IsInWay(foot, other); })) return;
                nearest = foot;
                farthest = Apart(foot, from);
            };
            if (walls.Floor()) lookAt(*walls.Floor());
            for (const Math::Aabb& box : walls.Boxes()) {
                const bool isUnder = box.minimum.x <= at[0] && box.maximum.x >= at[0] && box.minimum.z <= at[2] && box.maximum.z >= at[2];
                if (isUnder) lookAt(box.maximum.y);
            }
        };
        for (int ring = 0; ring <= rings && ring * kStep < farthest; ++ring) {
            for (int along = -ring; along <= ring; ++along) {
                look(along, -ring);
                if (ring > 0) look(along, ring);
                if (std::abs(along) == ring) continue; // the corners were looked at
                look(-ring, along);
                look(ring, along);
            }
        }
        return nearest;
    }

private:
    [[nodiscard]] bool IsRoomAt(const Solid& walls, const Three& foot) const {
        const Grounds here{walls, grounds_.width, grounds_.depth, grounds_.killHeight, grounds_.player};
        return WhyNoStart(here, foot) == nullptr && walls.Fits(BodyAt(grounds_.player, ToVec3(foot), kTouch));
    }

    // On another floor it is not.
    [[nodiscard]] bool IsInWay(const Three& foot, const Three& other) const {
        const bool isBeside = std::hypot(foot[0] - other[0], foot[2] - other[2]) >= 2 * grounds_.player.radius;
        return !isBeside && std::abs(foot[1] - other[1]) < grounds_.player.height;
    }

    const Grounds& grounds_;
    Parts parts_;
};

} // namespace

Result<std::string> WithPlace(std::string row, const Placement& place) {
    const auto read = Json::Parse(row);
    const auto was = read ? read->Root().AsObject() : Json::JsonResult<Json::ObjectView>(Base::Err(read.error()));
    if (!was) return Base::Err(detail::Invalid("not a place to start at", row));
    const auto at = was->Find(kSpawnAt);
    const auto yaw = was->Find(kSpawnYaw);
    const auto before = at ? detail::ThreeNumbers(*at) : std::nullopt;
    const Placement now{before.value_or(Three{}), yaw && yaw->AsDouble() ? std::optional(*yaw->AsDouble()) : std::nullopt};
    const Placement next = AsWritten(place);
    Result<std::string> text = std::move(row);
    if (!before || AsWritten(now).at != next.at) text = detail::WithMember(*text, kSpawnAt, TextOfPlace(next.at));
    if (text && next.yaw && AsWritten(now).yaw.value_or(0) != *next.yaw) text = detail::WithMember(*text, kSpawnYaw, TextOfAngle(*next.yaw));
    return text;
}

ObjectBox BodyAt(const PlayerSize& player, const Math::Vec3 feet, const float more) {
    const Math::Vec3 half{static_cast<float>(player.radius) + more, static_cast<float>(player.height) / 2, static_cast<float>(player.radius) + more};
    return {feet + Math::Vec3{0, half.y, 0}, half, 0};
}

ObjectBox StarterAt(const PlayerSize& player, const Math::Vec3 feet) {
    constexpr float kTouchInGame = 0.0001F; // what it lets pass
    constexpr float kMore = kTouch - kTouchInGame;
    ObjectBox body = BodyAt(player, feet, kMore);
    body.center.y -= kMore;
    return body;
}

const char* WhyNoStart(const Grounds& grounds, const Three& at) {
    const Math::Vec3 feet = ToVec3(at);
    const auto radius = static_cast<float>(grounds.player.radius);
    if (!(feet.x >= radius && feet.x <= grounds.width - radius && feet.z >= radius && feet.z <= grounds.depth - radius)) return "spawn.off_map";
    if (!(feet.y > grounds.killHeight)) return "spawn.too_low";
    const ObjectBox body = StarterAt(grounds.player, feet);
    if (!grounds.walls.Fits(body)) return "spawn.in_wall";
    return grounds.walls.Holds(body) ? nullptr : "spawn.in_air";
}

std::optional<std::vector<Three>> OnGround(const Grounds& grounds, std::vector<Three> spawns) {
    std::vector<std::size_t> astray;
    std::vector<Three> taken;
    for (std::size_t at = 0; at < spawns.size(); ++at) {
        if (WhyNoStart(grounds, spawns[at]) != nullptr) astray.push_back(at);
        else taken.push_back(spawns[at]);
    }
    if (astray.empty()) return spawns;
    const Search search(grounds);
    for (const std::size_t at : astray) {
        const auto found = search.Nearest(spawns[at], taken);
        if (!found) return std::nullopt;
        spawns[at] = *found;
        taken.push_back(*found);
    }
    return spawns;
}

} // namespace editor::level
