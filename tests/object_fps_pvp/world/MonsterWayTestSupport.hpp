#pragma once

// Monsters that find their ways between boxes of the test's own, on a surface drawn over them (RouteMatch).

#include "MonsterTestSupport.hpp"

#include "object_fps_pvp/world/MonsterRoute.hpp"
#include "object_fps_pvp/world/WalkableGround.hpp"

#include "engine/base/Error.hpp"
#include "engine/navigation/NavMesh.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace object_fps_pvp::test {

// Thinks so seldom that it does what the test says (Send).
inline const std::string kPuppetBrain = R"({"version": 5, "id": "puppet", "think_seconds": 1000, "sight": {"zones": [{"degrees": 1, "from_metres": 0, "to_metres": 0.1}]}, "hearing": 0, "states": [
    {"name": "go", "do": {"action": "go", "to": "last_known"}}]})";

// Goes to its posts, and rests at each once and then again.
inline const std::string kTwiceBrain = R"({"version": 5, "id": "twice", "think_seconds": 0.1, "sight": {"zones": [{"degrees": 1, "from_metres": 0, "to_metres": 0.1}]}, "hearing": 0,
    "behaviours": {"patrol": true}, "wander": {"radius_metres": 5, "least_metres": 2, "way_metres": 10}, "states": [
    {"name": "calm", "do": {"action": "stand"}, "to": [{"state": "stroll", "when": [{"is": "has", "behaviour": "patrol"}]}, {"state": "stroll", "when": [{"is": "hurt"}]}]},
    {"name": "stroll", "do": {"action": "go", "to": "post"}, "to": [{"state": "rest", "when": [{"is": "arrived"}]}]},
    {"name": "rest", "do": {"action": "rest", "degrees": [0], "hold_seconds": 1, "seconds": 0.5}, "to": [{"state": "again", "when": [{"is": "rested"}]}]},
    {"name": "again", "do": {"action": "rest", "degrees": [0], "hold_seconds": 1, "seconds": 0.5}, "to": [{"state": "stroll", "when": [{"is": "rested"}]}]}]})";

// Searches where it lost him and nowhere else, and leaves him alone with that off: whatever the shipped ones do there.
inline const std::string kSeekerBrain = R"({"version": 5, "id": "seeker", "think_seconds": 0.1, "sight": {"zones": [{"degrees": 120, "from_metres": 0, "to_metres": 8}]}, "hearing": 1,
    "hearing_behaviour": "investigate", "behaviours": {"investigate": true, "search": true}, "states": [
    {"name": "calm", "do": {"action": "go", "to": "home"}, "to": [{"state": "chase", "when": [{"is": "sees_target"}]},
        {"state": "walk", "when": [{"is": "hurt"}, {"is": "has", "behaviour": "search"}]}, {"state": "wary", "when": [{"is": "heard"}]}, {"state": "wary", "when": [{"is": "hurt"}]}]},
    {"name": "wary", "to": [{"state": "chase", "when": [{"is": "sees_target"}]}, {"state": "walk", "when": [{"is": "hurt"}, {"is": "has", "behaviour": "search"}]}], "steps": [
        {"name": "stare", "do": {"action": "face_target"}, "to": [{"state": "check", "when": [{"is": "in_state", "seconds": 1}]}]},
        {"name": "check", "do": {"action": "go", "to": "last_known"}, "to": [{"state": "peer", "when": [{"is": "arrived"}]}]}]},
    {"name": "peer", "do": {"action": "glance", "degrees": [-70, 70], "hold_seconds": 0.6}, "to": [{"state": "chase", "when": [{"is": "sees_target"}]},
        {"state": "walk", "when": [{"is": "hurt"}, {"is": "has", "behaviour": "search"}]}, {"state": "wary", "when": [{"is": "hurt"}]},
        {"state": "calm", "when": [{"is": "in_state", "seconds": 4}]}]},
    {"name": "walk", "do": {"action": "go", "to": "last_known"}, "to": [{"state": "chase", "when": [{"is": "sees_target"}]}, {"state": "peer", "when": [{"is": "arrived"}]}]},
    {"name": "chase", "do": {"action": "go", "to": "last_known"}, "to": [
        {"state": "walk", "when": [{"is": "target_unseen", "seconds": 1}, {"is": "has", "behaviour": "search"}]}, {"state": "calm", "when": [{"is": "target_unseen", "seconds": 1}]}]}]})";

inline const PW::GameContent& Walkers() {
    static const PW::GameContent content = [] {
        const ContentFolder folder;
        folder.Kind("walker", CharacterHead() + R"("body": {"height": 1.5, "radius": 0.5, "eye_height": 1.1},
            "movement": {"mode": "walk", "movement_speed": 2.5, "step_height": 0.5, "turn_degrees_per_second": 720},
            "attacks": [{"name": "slam", "damage": 25, "reach_metres": 1, "arc_degrees": 60, "windup_seconds": 0.8, "recovery_seconds": 0.6, "cooldown_seconds": 2}],
            "health": {"maximum_hp": 100, "parts": [{"name": "body", "permille": 1000}]}, "remains_seconds": 5, "blocks": {"body": [1, 1, 1]},
            "moods": ["calm", "wary", "search", "hunt"]})",
                    HitboxHead() + R"("shapes": [{"part": "body", "kind": "box", "offset": [0, 0.75, 0], "half": [0.4, 0.75, 0.4]}]})");
        folder.Write("characters/characters.json", R"({"version": 1, "player": "player", "characters": ["player", "walker"]})");
        folder.Write("brains/puppet.json", kPuppetBrain);
        folder.Write("brains/twice.json", kTwiceBrain);
        folder.Write("brains/seeker.json", kSeekerBrain);
        folder.Write("brains/brains.json", R"({"version": 1, "brains": ["stalker.json", "puppet.json", "twice.json", "seeker.json"]})");
        folder.Write("spawns/stalker.json", R"({"version": 3, "id": "stalker", "character": "walker", "brain": "stalker"})");
        folder.Write("spawns/puppet.json", R"({"version": 3, "id": "puppet", "character": "walker", "brain": "puppet"})");
        folder.Write("spawns/twice.json", R"({"version": 3, "id": "twice", "character": "walker", "brain": "twice"})");
        folder.Write("spawns/seeker.json", R"({"version": 3, "id": "seeker", "character": "walker", "brain": "seeker"})");
        folder.Write("spawns/post.json", R"({"version": 3, "id": "post", "character": "walker"})");
        folder.Write("spawns/spawns.json", R"({"version": 1, "spawns": ["stalker.json", "puppet.json", "twice.json", "seeker.json", "post.json"]})");
        folder.BareArena();
        std::string error;
        auto loaded = PW::LoadGameContent(folder.root.string(), error);
        REQUIRE_MESSAGE(loaded.has_value(), error);
        PW::GameContent copy = WithoutSurfaces(*ShippedContent());
        copy.characters = std::move(loaded->characters);
        copy.characterDigest = loaded->characterDigest;
        copy.brains = std::move(loaded->brains);
        copy.monsterSpawns = std::move(loaded->monsterSpawns);
        return copy;
    }();
    return content;
}

// The body the characters here that walk have (Walkers), with room over it.
inline const GYO::Engine::Navigation::NavBody kWalkerBody{"walker", 0.5F, 2.0625F, 0.5F};
// What a surface is drawn for: a character's own body, with as much room over it as over kWalkerBody's.
inline GYO::Engine::Navigation::NavBody BodyOf(const object_fps_pvp::character::CharacterDefinition& kind) {
    constexpr float kRoomOver = 0.5625F;
    return {kind.name, kind.bodySize.radius, kind.bodySize.height + kRoomOver, kind.movementAbility.value().stepHeight};
}

// The surface over the ground (20 m x 20 m) and the tops of the boxes for a body, the walker's if none is said, in squares
// of edge m: what is its radius from every box that stands or hangs in its way (each square whole, by its middle). Two
// heights are never joined: there are no steps.
inline GYO::Engine::Navigation::NavMesh DrawnOver(const std::vector<Math::Aabb>& boxes, const float edge = 0.25F,
                                                  const GYO::Engine::Navigation::NavBody& body = kWalkerBody) {
    namespace Nav = GYO::Engine::Navigation;
    const float radius = body.radius, room = body.height;
    Nav::NavMeshDocument index;
    index.body = body;
    index.horizontalUnit = edge;
    index.verticalUnit = edge;
    index.tiles.push_back({});
    Nav::NavTileDocument tile;
    std::map<std::vector<std::int32_t>, std::uint32_t> known;
    const auto draw = [&](const float height, const Math::Aabb& within) {
        const auto cell = [edge](const float at) { return static_cast<std::int32_t>(std::lround(at / edge)); };
        for (std::int32_t x = cell(within.minimum.x + radius); x < cell(within.maximum.x - radius); ++x) {
            for (std::int32_t z = cell(within.minimum.z + radius); z < cell(within.maximum.z - radius); ++z) {
                const float middleX = (static_cast<float>(x) + 0.5F) * edge, middleZ = (static_cast<float>(z) + 0.5F) * edge;
                const bool blocked = std::ranges::any_of(boxes, [&](const Math::Aabb& box) {
                    return box.maximum.y > height && box.minimum.y < height + room && middleX > box.minimum.x - radius && middleX < box.maximum.x + radius &&
                           middleZ > box.minimum.z - radius && middleZ < box.maximum.z + radius;
                });
                if (blocked) continue;
                Nav::NavPolygon polygon;
                for (const auto& [cornerX, cornerZ] : {std::pair{x, z}, {x + 1, z}, {x + 1, z + 1}, {x, z + 1}}) {
                    const auto found = known.try_emplace({cornerX, cell(height), cornerZ}, static_cast<std::uint32_t>(tile.vertices.size()));
                    if (found.second) tile.vertices.push_back({cornerX, cell(height), cornerZ});
                    polygon.push_back(found.first->second);
                }
                tile.polygonFloors.push_back({static_cast<std::uint32_t>(tile.floors.size())});
                tile.floors.push_back(polygon);
                tile.polygons.push_back(polygon);
            }
        }
    };
    draw(0.0F, {{0.0F, 0.0F, 0.0F}, {20.0F, 0.0F, 20.0F}});
    for (const Math::Aabb& box : boxes) draw(box.maximum.y, box);
    const Nav::NavTileDocument* const tiles[] = {&tile};
    auto mesh = Nav::NavMesh::Build(index, tiles);
    REQUIRE_MESSAGE(mesh.has_value(), (mesh ? std::string() : GYO::Engine::Base::Describe(mesh.error())));
    return std::move(*mesh);
}

struct RouteMatch : MindMatch {
    // drawn: what the surface knows of, when that is not what stands there.
    RouteMatch(const std::string& objects, const std::vector<Math::Aabb>& boxes, const std::vector<Math::Aabb>& drawn, const Math::Vec3& from = kAway,
               const object_fps_pvp::sim::ArenaNav& limits = {})
        : MindMatch(Furnished(Walkers(), objects), boxes, from) {
        World().ResourceMut<PW::WalkableGround>()->surfaces.push_back(DrawnOver(drawn));
        World().ResourceMut<PW::GameRules>()->arena.nav = limits;
    }
    RouteMatch(const std::string& objects, const std::vector<Math::Aabb>& boxes) : RouteMatch(objects, boxes, boxes) {}
    void Send(const K::EntityId monster, const Math::Vec3& place) {
        *World().GetMut<PW::MonsterIntent>(monster) = PW::MonsterIntent{.aim = PW::MonsterAim::Go, .place = place};
    }
    const PW::MonsterRoute& Route(const K::EntityId monster) { return *World().Get<PW::MonsterRoute>(monster); }
    bool Arrived(const K::EntityId monster) {
        return PW::HasArrived(Route(monster), Stood(monster).feet, 1.5F, World().Get<PW::MonsterIntent>(monster)->place);
    }
    // How often it found a way while it ran for so long.
    int Searches(const K::EntityId monster, const double seconds) {
        int searches = 0;
        for (std::uint64_t step = 0; step < Ticks(seconds); ++step) {
            const std::uint64_t before = Route(monster).foundTick;
            Run(1);
            if (Route(monster).foundTick != before) ++searches;
        }
        return searches;
    }
};
inline std::string Puppet(const int id, const Math::Vec3& at) { return Point(id, "puppet", at, 0.0F); }

} // namespace object_fps_pvp::test
