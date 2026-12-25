// The game's baked navigation data (navigation.zh-Hant.md): a player steered along a path of the training arena's
// arrives by the game's own movement and walls, the data is the shipped map's, and what the author wrote for the bake
// agrees with the game's own files. The data is the test's (world/fixtures/nav); the game carries none yet.
#include <doctest/doctest.h>

#include "WorldTestSupport.hpp"

#include "engine/base/Error.hpp"
#include "engine/base/Sha256.hpp"
#include "engine/json/Document.hpp"
#include "engine/navigation/NavMesh.hpp"

#include <cmath>
#include <span>
#include <string>
#include <utility>
#include <vector>

using namespace object_fps_pvp::test;
namespace Base = GYO::Engine::Base;
namespace Json = GYO::Engine::Json;
namespace Nav = GYO::Engine::Navigation;

namespace {

std::string FileText(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    REQUIRE_MESSAGE(in.good(), path);
    std::ostringstream text;
    text << in.rdbuf();
    return text.str();
}

Nav::NavMesh ArenaNav() {
    const std::string directory = PVP_NAV_FIXTURE "/human/";
    const auto index = Nav::ParseNavMesh(FileText(directory + "nav.json"));
    REQUIRE_MESSAGE(index.has_value(), (index ? std::string() : Base::Describe(index.error())));
    const auto tile = Nav::ParseNavTile(FileText(directory + index->tiles.front().file));
    REQUIRE_MESSAGE(tile.has_value(), (tile ? std::string() : Base::Describe(tile.error())));
    const Nav::NavTileDocument* const tiles[] = {&*tile};
    auto mesh = Nav::NavMesh::Build(*index, tiles);
    REQUIRE_MESSAGE(mesh.has_value(), (mesh ? std::string() : Base::Describe(mesh.error())));
    return std::move(*mesh);
}

std::size_t TrainingArena() {
    const auto arena = ShippedContent()->FindArena("pvp_training_v1");
    REQUIRE(arena.has_value());
    return *arena;
}

} // namespace

TEST_CASE("world: navigation: a player steered along a path goes from one side of the arena to the other") {
    const Nav::NavMesh mesh = ArenaNav();
    Nav::PathSearch search;
    const Math::Vec3 goal{15, 0, 10};
    const auto path = Nav::FindPath(mesh, search, {5, 0, 10}, goal, {});
    REQUIRE(path.has_value());
    REQUIRE(path->end == Nav::PathEnd::Goal);
    // There is a wall between them: the straight line would not do.
    REQUIRE(path->points.size() > 2);

    PlayedMatch match(ShippedContent(), 0, TrainingArena());
    const K::EntityId player = match.AddPlayer({5, 0, 10});
    const auto feet = [&] { return match.World().Get<PW::PlayerBody>(player)->feet; };
    // Within the distance of one step: the next point.
    constexpr float kArrived = 0.15F;
    std::size_t next = 1;
    int frames = 0;
    for (; next < path->points.size() && frames < 1500; ++frames) {
        const Math::Vec3 to = path->points[next] - feet();
        if (std::hypot(to.x, to.z) < kArrived) {
            ++next;
            continue;
        }
        PW::PlayerInput input;
        input.present = 1;
        input.forward = 1.0F;
        input.yaw = std::atan2(to.x, to.z);
        match.Steer(player, input);
        match.Run(1);
    }
    CAPTURE(frames);
    CHECK(next == path->points.size());
    CHECK(std::hypot(feet().x - goal.x, feet().z - goal.z) < 2 * kArrived);
}

TEST_CASE("world: navigation: the data was baked from the shipped map") {
    const std::string map = FileText(PVP_CONTENT_ROOT "/maps/pvp_arena/map.json");
    // Out of date: bake it again with voxel_map_editor bake-nav (navigation.zh-Hant.md, "The tool").
    CHECK(ArenaNav().MapSha256() == Base::Sha256(std::as_bytes(std::span(map))));
}

TEST_CASE("world: navigation: the baked body is no smaller than the player's") {
    const Nav::NavBody baked = ArenaNav().Body();
    const auto rules = MatchRules(*ShippedContent(), TrainingArena());
    CHECK(baked.name == "human");
    CHECK(rules.characters.Player().bodySize.radius <= baked.radius);
    CHECK(rules.characters.Player().bodySize.height <= baked.height);
}

TEST_CASE("world: navigation: the ground in the bake's settings is the arena's floor") {
    // The map has no floor voxels; the author wrote the floor for the bake a second time.
    const auto settings = Json::Parse(FileText(PVP_MAPS_SOURCE "/pvp_arena.nav.json"));
    const auto arena = Json::Parse(FileText(PVP_CONTENT_ROOT "/maps/pvp_arena.json"));
    REQUIRE(settings.has_value());
    REQUIRE(arena.has_value());
    const auto number = [&](const char* key) { return arena->Root().AsObject()->Find(key)->AsDouble().value(); };
    const auto solids = settings->Root().AsObject()->Find("solids")->AsArray();
    REQUIRE(solids.has_value());
    REQUIRE(solids->Size() == 1);
    const auto corner = [&](const char* key) {
        std::vector<double> values;
        for (const Json::Value solid : *solids) {
            const auto axes = solid.AsObject()->Find(key)->AsArray();
            for (const Json::Value axis : *axes) values.push_back(axis.AsDouble().value());
        }
        return values;
    };
    CHECK(corner("min") == std::vector<double>{0.0, number("floor") - 1.0, 0.0});
    CHECK(corner("max") == std::vector<double>{number("width"), number("floor"), number("depth")});
}
