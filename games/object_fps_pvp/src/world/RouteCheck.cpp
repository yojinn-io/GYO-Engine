#include "world/RouteCheck.hpp"

#include "object_fps_pvp/world/MonsterRoute.hpp"
#include "object_fps_pvp/world/WalkableGround.hpp"

#include "engine/asset/Catalog.hpp"
#include "engine/navigation/NavMesh.hpp"
#include "engine/navigation/NavMeshDocument.hpp"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>

namespace object_fps_pvp::world {

namespace AS = GYO::Engine::Asset;
namespace Nav = GYO::Engine::Navigation;

namespace {

std::optional<Nav::NavMesh> ReadSurfaceAt(ContentReading& reading, const std::string& path) {
    std::string why;
    const auto text = reading.Text(path, why);
    if (!text) return std::nullopt;
    const auto index = Nav::ParseNavMesh(*text);
    if (!index) return std::nullopt;
    const std::string directory = path.substr(0, path.rfind('/') + 1);
    std::vector<Nav::NavTileDocument> tiles;
    for (const Nav::NavTileEntry& entry : index->tiles) {
        const auto tileText = reading.Text(directory + entry.file, why);
        auto tile = tileText ? std::optional(Nav::ParseNavTile(*tileText)) : std::nullopt;
        if (!tile || !*tile) return std::nullopt;
        tiles.push_back(std::move(**tile));
    }
    std::vector<const Nav::NavTileDocument*> all;
    for (const Nav::NavTileDocument& tile : tiles) all.push_back(&tile);
    auto surface = Nav::NavMesh::Build(*index, all);
    if (!surface) return std::nullopt;
    return std::move(*surface);
}

// The surfaces an arena names; nullopt: one does not read.
std::optional<WalkableGround> GroundOf(ContentReading& reading, const sim::ArenaContent& arena) {
    WalkableGround ground;
    if (!arena.nav) return ground;
    std::string why;
    const auto text = reading.Text("asset_catalog.json", why);
    if (!text) return std::nullopt;
    const auto catalog = AS::ParseCatalog(*text);
    if (!catalog) return std::nullopt;
    for (const std::string& id : arena.nav->surfaces) {
        const auto entry = std::ranges::find_if(catalog->assets, [&](const AS::CatalogEntry& each) { return each.id.Text() == id; });
        auto surface = entry == catalog->assets.end() ? std::nullopt : ReadSurfaceAt(reading, entry->path);
        if (!surface) return std::nullopt;
        ground.surfaces.push_back(std::move(*surface));
    }
    return ground;
}

// The stretches of a route: to each of its points, and home again where it goes round.
class Stretches final {
public:
    Stretches(const Nav::NavMesh& surface, const float height, const PatrolOf& of) : surface_(surface), height_(height), of_(of) {}

    // Gives say (the stretch's end: a place in points, their number for home) each that cannot be walked.
    template <typename Say>
    void Check(const Say& say) {
        const std::vector<PatrolPoint>& points = of_.habits.route->points;
        Math::Vec3 from = StandsAt(of_.at);
        const auto walk = [&](const std::size_t end, const Math::Vec3& to) {
            const auto way = Nav::FindPath(surface_, search_, from, to, ReachOfEnds(surface_));
            if (!way || way->end != Nav::PathEnd::Goal) say(end);
            from = StandsAt(to);
        };
        for (std::size_t i = 0; i < points.size(); ++i) walk(i, points[i].at);
        if (of_.habits.route->atEnd == PatrolEnd::Loop) walk(points.size(), of_.at);
    }

private:
    // Where it is on its way from a place: as near as it can stand to it, so that one place nobody can stand at is said once
    // and not as the beginning of the next stretch too.
    Math::Vec3 StandsAt(const Math::Vec3& place) const {
        const auto stands = Nav::NearestPoint(surface_, place, {kNearPlace, height_});
        return stands && *stands ? **stands : place;
    }

    const Nav::NavMesh& surface_;
    float height_;
    const PatrolOf& of_;
    Nav::PathSearch search_;
};

SceneProblem CannotWalk(const PatrolOf& of, const std::size_t end) {
    const std::size_t count = of.habits.route->points.size();
    const bool home = end == count;
    const std::string to = std::to_string(end + 1), before = std::to_string(end);
    Words words{"地点 " + before + " から " + to + " へは歩いて行けません", "It cannot walk from point " + before + " to " + to};
    if (home) {
        words = {"地点 " + before + " から出現地点へは歩いて行けません", "It cannot walk from point " + before + " back to where it comes out"};
    } else if (end == 0) {
        words = {"出現地点から 1 へは歩いて行けません", "It cannot walk from where it comes out to point 1"};
    }
    // (Home by the member that sends it there: its at is where it stands, and says nothing of a stretch.)
    const std::string member = home ? std::string("route.at_end") : "route.points[" + before + "].at";
    return {.object = of.object, .member = member, .message = std::move(words), .detail = member + " cannot be walked to from the stop before it"};
}

SceneProblem NoSurface() {
    return {.message = Words{"この地図には歩ける面がありません。経路はまっすぐ歩き、経路のないモンスターはその場で見回します",
                             "This map has no surface to walk on: a route is walked straight, and a monster without one looks about where it is"},
            .detail = "the map has no surface for a monster that patrols"};
}

} // namespace

std::vector<ContentProblem> RouteWarnings(ContentReading reading, const GameContent& content) {
    std::vector<ContentProblem> warnings;
    const std::size_t patrol = *sim::BehaviourNamed("patrol");
    // Two arenas of one scene: the first's map is asked.
    std::set<std::string> met;
    for (std::size_t a = 0; a < content.arenas.size(); ++a) {
        const sim::ArenaContent& arena = content.arenas[a];
        if (!arena.scene || !met.insert(*arena.scene).second) continue;
        std::vector<PatrolOf> patrols = PatrolsOf(content.scenes[a]);
        std::erase_if(patrols, [&](const PatrolOf& one) {
            const std::optional<std::uint32_t> brain = content.monsterSpawns[one.spawn].brain;
            const bool has = brain && content.brains[*brain].behaviours.test(patrol);
            // One without legs never goes, whatever its brain says it has.
            const bool walks = content.characters.kinds[content.monsterSpawns[one.spawn].character].movementAbility.has_value();
            return !has || !walks || (!one.habits.route && !one.habits.behaviours.test(patrol));
        });
        if (patrols.empty()) continue;
        const std::optional<WalkableGround> ground = GroundOf(reading, arena);
        if (!ground) continue;
        const auto warn = [&](SceneProblem what) {
            std::string said = reading.Root() + "/" + *arena.scene + ": " + what.detail;
            warnings.push_back({.path = *arena.scene, .what = std::move(what), .error = std::move(said)});
        };
        bool bare = false;
        for (const PatrolOf& one : patrols) {
            const character::CharacterDefinition& kind = content.characters.kinds[content.monsterSpawns[one.spawn].character];
            const float height = sim::BodyHeight(kind.bodySize, false);
            const Nav::NavMesh* const surface = SurfaceFor(*ground, {height, kind.bodySize.radius}, kind.movementAbility->stepHeight);
            if (surface == nullptr) {
                bare = bare || one.habits.behaviours.test(patrol);
            } else if (one.habits.route) {
                // Off too: it says so before it is turned on.
                Stretches(*surface, height, one).Check([&](const std::size_t end) { warn(CannotWalk(one, end)); });
            }
        }
        if (bare) warn(NoSurface());
    }
    return warnings;
}

} // namespace object_fps_pvp::world
