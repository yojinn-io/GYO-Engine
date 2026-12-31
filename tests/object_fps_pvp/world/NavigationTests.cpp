// The game's baked navigation data (navigation.zh-Hant.md): a player steered along a path of the training arena's
// arrives by the game's own movement and walls, the data is the shipped map's, and what the author wrote for the bake
// agrees with the game's own files; and which of its surfaces a body finds its way on.
#include <doctest/doctest.h>

#include "WorldTestSupport.hpp"

#include "object_fps_pvp/world/Doors.hpp"
#include "object_fps_pvp/world/Monsters.hpp"
#include "object_fps_pvp/world/WalkableGround.hpp"

#include "engine/asset/Catalog.hpp"
#include "engine/base/Error.hpp"
#include "engine/base/Sha256.hpp"
#include "engine/json/Document.hpp"
#include "engine/math/geometry/Aabb.hpp"
#include "engine/navigation/NavMesh.hpp"
#include "engine/physics_3d/Collider.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <map>
#include <set>
#include <span>
#include <sstream>
#include <string>
#include <utility>
#include <variant>
#include <vector>

using namespace object_fps_pvp::test;
namespace AS = GYO::Engine::Asset;
namespace Base = GYO::Engine::Base;
namespace Json = GYO::Engine::Json;
namespace Nav = GYO::Engine::Navigation;
namespace P = GYO::Engine::Physics3d;

namespace {

std::string FileText(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    REQUIRE_MESSAGE(in.good(), path);
    std::ostringstream text;
    text << in.rdbuf();
    return text.str();
}

// A surface as it ships: its catalog path (nav/<body>/nav.json next to its map), its index and its tiles.
struct ShippedSurface {
    std::string path;
    Nav::NavMeshDocument index;
    std::vector<Nav::NavTileDocument> tiles;

    std::string Directory() const { return path.substr(0, path.rfind('/') + 1); }
    // maps/<map>/
    std::string MapDirectory() const { return path.substr(0, path.find("/nav/") + 1); }
    Nav::NavMesh Mesh() const {
        std::vector<const Nav::NavTileDocument*> all;
        for (const Nav::NavTileDocument& tile : tiles) all.push_back(&tile);
        auto mesh = Nav::NavMesh::Build(index, all);
        REQUIRE_MESSAGE(mesh.has_value(), (mesh ? std::string() : Base::Describe(mesh.error())));
        return std::move(*mesh);
    }
};

const AS::Catalog& ShippedCatalog() {
    static const AS::Catalog catalog = [] {
        auto read = AS::ParseCatalog(FileText(PVP_SHIPPED_ROOT "/asset_catalog.json"));
        REQUIRE(read.has_value());
        return std::move(*read);
    }();
    return catalog;
}

ShippedSurface Surface(const std::string& id) {
    const auto& assets = ShippedCatalog().assets;
    const auto entry = std::ranges::find_if(assets, [&](const AS::CatalogEntry& each) { return each.id == AS::AssetId(id); });
    REQUIRE_MESSAGE(entry != assets.end(), id);
    CHECK(entry->type == "nav_mesh");
    ShippedSurface surface{entry->path, {}, {}};
    auto index = Nav::ParseNavMesh(FileText(PVP_SHIPPED_ROOT "/" + entry->path));
    REQUIRE_MESSAGE(index.has_value(), (index ? std::string() : Base::Describe(index.error())));
    surface.index = std::move(*index);
    for (const Nav::NavTileEntry& each : surface.index.tiles) {
        auto tile = Nav::ParseNavTile(FileText(PVP_SHIPPED_ROOT "/" + surface.Directory() + each.file));
        REQUIRE_MESSAGE(tile.has_value(), (tile ? std::string() : Base::Describe(tile.error())));
        surface.tiles.push_back(std::move(*tile));
    }
    return surface;
}

// Every surface an arena ships with, and the arena.
std::vector<std::pair<const object_fps_pvp::sim::ArenaContent*, ShippedSurface>> ShippedSurfaces() {
    std::vector<std::pair<const object_fps_pvp::sim::ArenaContent*, ShippedSurface>> all;
    for (const auto& arena : ContentAsShipped()->arenas) {
        if (!arena.nav) continue;
        for (const std::string& id : arena.nav->surfaces) all.emplace_back(&arena, Surface(id));
    }
    REQUIRE_FALSE(all.empty());
    return all;
}

// What the author wrote for a map's bake (maps-src/<map>.nav.json).
struct BakeSettings {
    std::string file;
    std::vector<Math::Aabb> solids;
    float size = 0.0F;
    float height = 0.0F;
};
BakeSettings SettingsOf(const ShippedSurface& surface) {
    const std::string map = surface.MapDirectory();
    BakeSettings settings;
    settings.file = map.substr(5, map.size() - 6) + ".nav.json";
    const auto read = Json::Parse(FileText(PVP_MAPS_SOURCE "/" + settings.file));
    REQUIRE(read.has_value());
    const auto root = read->Root().AsObject();
    const auto voxel = root->Find("voxel")->AsObject();
    settings.size = static_cast<float>(voxel->Find("size")->AsDouble().value());
    settings.height = static_cast<float>(voxel->Find("height")->AsDouble().value());
    const auto corner = [](const Json::Value& value) {
        std::vector<float> axes;
        const auto written = value.AsArray();
        for (const Json::Value axis : *written) axes.push_back(static_cast<float>(axis.AsDouble().value()));
        REQUIRE(axes.size() == 3U);
        return Math::Vec3{axes[0], axes[1], axes[2]};
    };
    const auto solids = root->Find("solids")->AsArray();
    for (const Json::Value solid : *solids) settings.solids.push_back({corner(*solid.AsObject()->Find("min")), corner(*solid.AsObject()->Find("max"))});
    return settings;
}

std::size_t TrainingArena() {
    const auto arena = ShippedContent()->FindArena("pvp_training_v1");
    REQUIRE(arena.has_value());
    return *arena;
}

// The box round a collider where it stands.
Math::Aabb BoxAround(const P::Collider& collider, const GYO::Engine::Transform::Transform& at) {
    const P::Cuboid* cuboid = std::get_if<P::Cuboid>(&collider.shape);
    REQUIRE_MESSAGE(cuboid != nullptr, "a scene's object that is no box (a prop: the bake does not know props yet, so a map a monster finds its way on has none)");
    Math::Aabb box{at.translation, at.translation};
    for (int corner = 0; corner < 8; ++corner) {
        const Math::Vec3& half = cuboid->halfExtents;
        const Math::Vec3 to = at.translation + Math::Rotate(at.rotation, {(corner & 1) != 0 ? half.x : -half.x, (corner & 2) != 0 ? half.y : -half.y,
                                                                          (corner & 4) != 0 ? half.z : -half.z});
        box = Math::Merge(box, {to, to});
    }
    return box;
}

// A turned box's corners are off by the rounding of the turn.
constexpr float kRounding = 1e-3F;
bool Holds(const Math::Aabb& solid, const Math::Aabb& box) {
    const Math::Vec3 slack{kRounding, kRounding, kRounding};
    return Math::Contains(solid, box.minimum + slack) && Math::Contains(solid, box.maximum - slack);
}

// The line to add to the settings: the box out to the bake's voxels.
std::string SolidLine(const Math::Aabb& box, const BakeSettings& settings) {
    const auto down = [](const float at, const float unit) { return std::floor((at + kRounding) / unit) * unit; };
    const auto up = [](const float at, const float unit) { return std::ceil((at - kRounding) / unit) * unit; };
    const auto point = [](const Math::Vec3& at) {
        std::ostringstream text;
        text << "[" << at.x << ", " << at.y << ", " << at.z << "]";
        return text.str();
    };
    return R"({ "min": )" + point({down(box.minimum.x, settings.size), down(box.minimum.y, settings.height), down(box.minimum.z, settings.size)}) +
           R"(, "max": )" + point({up(box.maximum.x, settings.size), up(box.maximum.y, settings.height), up(box.maximum.z, settings.size)}) + " }";
}

// What stands in a World besides its map and stops a body.
std::vector<std::pair<K::EntityId, Math::Aabb>> Standing(K::World& world) {
    std::vector<std::pair<K::EntityId, Math::Aabb>> boxes;
    for (const K::EntityId id : world.Entities()) {
        const auto* collider = world.Get<P::Collider>(id);
        const auto* at = world.Get<GYO::Engine::Transform::Transform>(id);
        if (id == PW::kArenaEntity || collider == nullptr || at == nullptr || world.Get<PW::Sensor>(id) != nullptr) continue;
        boxes.emplace_back(id, BoxAround(*collider, *at));
    }
    return boxes;
}

std::size_t IndexOf(const std::string& arena) {
    const auto index = ContentAsShipped()->FindArena(arena);
    REQUIRE(index.has_value());
    return *index;
}

} // namespace

TEST_CASE("world: navigation: a player steered along a path goes from one side of the arena to the other") {
    const Nav::NavMesh mesh = Surface(ShippedContent()->arenas.at(TrainingArena()).nav->surfaces.front()).Mesh();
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

TEST_CASE("world: navigation: each surface an arena ships with was baked from its map, and the catalog lists its tiles") {
    for (const auto& shipped : ShippedSurfaces()) {
        const ShippedSurface& surface = shipped.second;
        CAPTURE(surface.path);
        const std::string map = FileText(PVP_SHIPPED_ROOT "/" + surface.MapDirectory() + "map.json");
        CHECK_MESSAGE(surface.index.mapSha256 == Base::Sha256(std::as_bytes(std::span(map))),
                      "[mp-nav-fresh] out of date: bake it again with voxel_map_editor bake-nav (navigation.zh-Hant.md, \"The tool\")");
        std::set<std::string> baked;
        for (const Nav::NavTileEntry& tile : surface.index.tiles) baked.insert(surface.Directory() + tile.file);
        std::set<std::string> listed;
        for (const AS::CatalogEntry& entry : ShippedCatalog().assets) {
            if (entry.type == "nav_tile" && entry.path.starts_with(surface.Directory())) listed.insert(entry.path);
        }
        // A tile's name changes with what is in it.
        CHECK_MESSAGE(listed == baked, "[mp-nav-listed] asset_catalog.json lists other tiles than the index: register it again (asset_builder)");
    }
}

TEST_CASE("world: navigation: the training arena's surface is for a body no smaller than the player's") {
    const Nav::NavBody baked = Surface(ShippedContent()->arenas.at(TrainingArena()).nav->surfaces.front()).index.body;
    const auto rules = MatchRules(*ShippedContent(), TrainingArena());
    CHECK(baked.name == "medium");
    CHECK(rules.characters.Player().bodySize.radius <= baked.radius);
    CHECK(rules.characters.Player().bodySize.height <= baked.height);
}

TEST_CASE("world: navigation: the bake's settings say the arena's floor and everything of its scene that stops a body") {
    for (const auto& shipped : ShippedSurfaces()) {
        const ShippedSurface& surface = shipped.second;
        const object_fps_pvp::sim::ArenaContent* const arena = shipped.first;
        CAPTURE(arena->id);
        const BakeSettings settings = SettingsOf(surface);
        // The map has no floor voxels; the author wrote the floor for the bake a second time.
        const auto isFloor = [&](const Math::Aabb& solid) {
            if (!arena->floor) return false;
            const Math::Aabb floor{{0.0F, *arena->floor - 1.0F, 0.0F}, {arena->width, *arena->floor, arena->depth}};
            return Holds(solid, floor) && Holds(floor, solid);
        };
        CHECK_MESSAGE((!arena->floor || std::ranges::any_of(settings.solids, isFloor)), "[mp-nav-floor] " << settings.file);
        PlayedMatch match(ContentAsShipped(), 0, IndexOf(arena->id));
        // What each solid but the floor is for.
        std::vector<bool> used(settings.solids.size(), false);
        std::map<K::EntityId, std::vector<Math::Aabb>> poses;
        // A door takes room where it stands shut and where it stands open.
        for (const std::uint8_t open : {std::uint8_t{0}, std::uint8_t{1}}) {
            for (const K::EntityId id : match.World().Entities()) {
                if (match.World().Get<PW::DoorShape>(id) != nullptr) SetOnOff(match.World(), id, open);
            }
            match.Run(2);
            for (const auto& standing : Standing(match.World())) {
                const Math::Aabb& box = standing.second;
                poses[standing.first].push_back(box);
                bool held = false;
                for (std::size_t solid = 0; solid < used.size(); ++solid) {
                    if (!Holds(settings.solids[solid], box)) continue;
                    held = true;
                    used[solid] = true;
                }
                CHECK_MESSAGE(held, "[mp-nav-solids] scene object " << standing.first - PW::kSceneEntityBase << " is in no solid of " << settings.file
                                                                    << ": add this one and bake again: " << SolidLine(box, settings));
            }
        }
        CHECK_FALSE(poses.empty());
        for (const auto& [id, stood] : poses) {
            if (match.World().Get<PW::DoorShape>(id) == nullptr) continue;
            REQUIRE(stood.size() == 2U);
            CHECK_MESSAGE(!(Holds(stood[0], stood[1]) && Holds(stood[1], stood[0])), "the door was asked for both ways it stands");
        }
        for (std::size_t solid = 0; solid < used.size(); ++solid) {
            const Math::Aabb& box = settings.solids[solid];
            CHECK_MESSAGE((isFloor(box) || used[solid]), "[mp-nav-solids-used] nothing of the scene is in this solid of " << settings.file
                                                       << ": take it out and bake again: " << SolidLine(box, settings));
        }
    }
}

TEST_CASE("world: navigation: wherever a monster that walks ships, it has a surface it fits") {
    // Arenas whose monsters go straight on purpose, each with its reason. None.
    const std::set<std::string> straight{};
    const auto content = ContentAsShipped();
    std::size_t walkers = 0;
    for (std::size_t arena = 0; arena < content->arenas.size(); ++arena) {
        const auto& objects = content->scenes.at(arena).objects;
        const bool monsters = std::ranges::any_of(objects, [](const PW::SceneObject& object) { return object.kind == PW::kMonstersKind; });
        if (!monsters || straight.contains(content->arenas[arena].id)) continue;
        CAPTURE(content->arenas[arena].id);
        PlayedMatch match(content, 0, arena);
        const PW::WalkableGround& ground = *match.World().Resource<PW::WalkableGround>();
        for (const PW::SceneObject& object : objects) {
            const auto* point = match.World().Get<PW::MonsterPoint>(PW::SceneEntity(object.id));
            if (point == nullptr) continue;
            const auto& kind = content->characters.kinds.at(content->monsterSpawns.at(point->spawn).character);
            if (!kind.movementAbility) continue;
            ++walkers;
            CHECK_MESSAGE(PW::SurfaceFor(ground, {kind.bodySize.height, kind.bodySize.radius}, kind.movementAbility->stepHeight) != nullptr,
                          "[mp-nav-fits] " << kind.name << " (" << object.id << ") fits no surface of the arena: bake one for a body as wide, and higher "
                                           << "than its height and step together");
        }
    }
    CHECK(walkers > 0);
}

TEST_CASE("world: navigation: a body finds its way on the narrowest surface it fits, or on none") {
    const ShippedSurface shipped = Surface(ShippedContent()->arenas.at(TrainingArena()).nav->surfaces.front());
    PW::WalkableGround ground;
    const auto baked = [&](const std::string& name, const float radius, const float height, const float maxStep) {
        ShippedSurface surface = shipped;
        surface.index.body = {name, radius, height, maxStep};
        ground.surfaces.push_back(surface.Mesh());
    };
    const auto chosen = [&](const PW::WalkShape& body, const float step) {
        const Nav::NavMesh* surface = PW::SurfaceFor(ground, body, step);
        return surface == nullptr ? std::string("none") : surface->Body().name;
    };
    CHECK_MESSAGE(chosen({1.5F, 0.5F}, 0.5F) == "none", "[mp-nav-choice] an arena without surfaces");
    // Neither the first nor the last that fits is the one.
    baked("huge", 2.0F, 4.0625F, 0.5F);
    baked("low steps", 0.5F, 2.0625F, 0.25F);
    baked("medium", 0.5F, 2.0625F, 0.5F);
    baked("low steps too", 0.5F, 2.0625F, 0.25F);
    baked("thin", 0.25F, 1.8F, 0.5F);
    baked("tall", 0.5F, 3.0625F, 0.5F);
    CHECK_MESSAGE(chosen({1.5F, 0.5F}, 0.5F) == "medium", "[mp-nav-choice] the narrowest, then the lowest, then the highest steps");
    CHECK_MESSAGE(chosen({1.0F, 0.25F}, 0.5F) == "thin", "[mp-nav-choice] as wide as it");
    CHECK_MESSAGE(chosen({1.0F, 0.3F}, 0.5F) == "medium", "[mp-nav-choice] wider than the narrowest");
    // Its height and its step together: as high as the surface's room is one too high.
    CHECK_MESSAGE(chosen({1.5625F, 0.5F}, 0.5F) == "tall", "[mp-nav-choice] no room to go up a step");
    CHECK_MESSAGE(chosen({1.5F, 0.6F}, 0.5F) == "huge", "[mp-nav-choice] only the widest");
    CHECK_MESSAGE(chosen({1.5F, 2.5F}, 0.5F) == "none", "[mp-nav-choice] wider than any");
    // One that takes lower steps than the surface has.
    CHECK_MESSAGE(chosen({1.5F, 0.5F}, 0.25F).starts_with("low steps"), "[mp-nav-choice] steps it cannot take");
    CHECK_MESSAGE(chosen({1.5F, 0.5F}, 0.125F) == "none", "[mp-nav-choice] steps it cannot take, on any");
}
