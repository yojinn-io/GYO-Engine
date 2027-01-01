#include "world/NavCheck.hpp"

#include "engine/base/Sha256.hpp"
#include "engine/json/Document.hpp"
#include "engine/navigation/NavMeshDocument.hpp"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <utility>

namespace object_fps_pvp::world {

namespace AS = GYO::Engine::Asset;
namespace Base = GYO::Engine::Base;
namespace Json = GYO::Engine::Json;
namespace Nav = GYO::Engine::Navigation;

namespace {

// The editor puts what is of no object and at this member beside the button that bakes again.
constexpr const char* kNavMember = "nav";

SceneProblem Changed() {
    return {.member = kNavMember,
            .message = Words{"マップが変わりました。モンスターが歩ける所は前のままです", "The map has changed. Where monsters can walk has not been updated"},
            .detail = "nav is not what the map bakes to now"};
}

SceneProblem NeverBaked() {
    return {.member = kNavMember,
            .message = Words{"モンスターが歩ける所をまだ計算していません。モンスターはまっすぐ進み、壁で止まります",
                             "Where monsters can walk has not been calculated yet. They go straight and stop at walls"},
            .detail = "the map has no nav for the monsters that walk on it"};
}

SceneProblem FitsNone(const NavAnswer::LeftOut& monster) {
    return {.object = monster.object,
            .member = "spawn",
            .message = Words{"このモンスターに合う大きさがありません。まっすぐ進み、壁で止まります", "No size fits this monster. It goes straight and stops at walls"},
            .detail = "spawn brings out '" + monster.character + "', which fits no body of " + kNavBodiesFile};
}

std::string Sha256(const std::string& text) { return Base::Sha256(std::as_bytes(std::span(text))); }

// Whether both say the same, however they are laid out. A number as the float it is read as.
bool Same(const Json::Value& a, const Json::Value& b) {
    if (a.GetKind() != b.GetKind()) return false;
    if (const auto number = a.AsDouble()) return static_cast<float>(*number) == static_cast<float>(*b.AsDouble());
    if (const auto text = a.AsString()) return *text == *b.AsString();
    if (const auto items = a.AsArray()) {
        const auto others = *b.AsArray();
        if (items->Size() != others.Size()) return false;
        auto other = others.begin();
        for (const Json::Value item : *items) {
            if (!Same(item, *other)) return false;
            ++other;
        }
        return true;
    }
    const auto members = a.AsObject(), others = b.AsObject();
    // (Settings have neither true, false nor null.)
    if (!members || members->Size() != others->Size()) return false;
    for (const Json::Member member : *members) {
        const auto other = others->Find(member.key);
        if (!other || !Same(member.value, *other)) return false;
    }
    return true;
}

// Whether a surface was baked from these settings (their hash) and this terrain, and the tiles registered are its own.
bool Current(ContentReading& reading, const NavGathering& gathering, const std::string& path, const std::string& settings, const std::string& map) {
    std::string why;
    const auto text = reading.Text(path, why);
    const auto index = text ? std::optional(Nav::ParseNavMesh(*text)) : std::nullopt;
    if (!index || !*index || (*index)->settingsSha256 != settings || (*index)->mapSha256 != map) return false;
    const std::string directory = path.substr(0, path.rfind('/') + 1);
    std::set<std::string> listed, registered;
    for (const Nav::NavTileEntry& tile : (*index)->tiles) listed.insert(directory + tile.file);
    for (const AS::CatalogEntry& entry : gathering.Registered()) {
        if (entry.path != path && entry.path.starts_with(directory)) registered.insert(entry.path);
    }
    return listed == registered;
}

// Whether an arena's surfaces are what its content bakes to. now: its settings, made again.
bool UpToDate(ContentReading& reading, const NavGathering& gathering, const GameContent& content, const std::size_t arena, const NavAnswer& now) {
    if (now.settings.empty()) return false;
    // One body more, and the arena has to name one surface more: baking alone does not do that.
    std::set<std::string> named;
    for (const std::string& surface : content.arenas[arena].nav->surfaces) named.insert(gathering.BodyOf(surface).value_or(std::string()));
    if (named != std::set<std::string>(now.bodies.begin(), now.bodies.end())) return false;
    std::string why;
    const auto written = reading.Text(*gathering.SettingsPath(arena), why);
    const auto bodies = reading.Text(kNavBodiesFile, why);
    const auto map = reading.Text(*gathering.PathOf(content.arenas[arena].map), why);
    if (!written || !bodies || !map) return false;
    const auto before = Json::Parse(*written), after = Json::Parse(now.settings);
    if (!before || !after || !Same(before->Root(), after->Root())) return false;
    // By the bytes too, as the bake names what it was made from: settings somebody only wrote have baked nothing.
    const std::string settingsHash = Sha256(Sha256(*written) + "\n" + Sha256(*bodies) + "\n"), mapHash = Sha256(*map);
    return std::ranges::all_of(content.arenas[arena].nav->surfaces, [&](const std::string& surface) {
        const auto path = gathering.PathOf(surface);
        return path && Current(reading, gathering, *path, settingsHash, mapHash);
    });
}

} // namespace

std::vector<ContentProblem> NavWarnings(ContentReading& reading, const GameContent& content) {
    std::vector<ContentProblem> warnings;
    const NavGathering gathering(reading, content);
    // By scene and what: the editor shows a scene's, whichever terrain it is on.
    std::set<std::pair<std::string, std::string>> said;
    for (std::size_t a = 0; a < content.arenas.size(); ++a) {
        const sim::ArenaContent& arena = content.arenas[a];
        if (!arena.scene || gathering.TerrainOwner(a)) continue;
        const auto warn = [&](SceneProblem what) {
            if (!said.emplace(*arena.scene, what.detail).second) return;
            std::string error = reading.Root() + "/" + *arena.scene + ": " + what.detail;
            warnings.push_back({.path = *arena.scene, .what = std::move(what), .error = std::move(error)});
        };
        const NavAnswer now = gathering.Gather(a);
        if (arena.nav) {
            // Whether or not a monster walks there: a chest that moved is in the way of the next one that does.
            if (!UpToDate(reading, gathering, content, a, now)) warn(Changed());
        } else if (!now.settings.empty()) {
            warn(NeverBaked());
        }
        for (const NavAnswer::LeftOut& monster : now.leftOut) warn(FitsNone(monster));
    }
    return warnings;
}

} // namespace object_fps_pvp::world
