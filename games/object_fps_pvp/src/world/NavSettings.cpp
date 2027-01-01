#include "object_fps_pvp/world/NavSettings.hpp"

#include "data/JsonFields.hpp"
#include "object_fps_pvp/world/ContentCheck.hpp"
#include "object_fps_pvp/world/Props.hpp"
#include "object_fps_pvp/world/WalkableGround.hpp"
#include "world/NavCheck.hpp"
#include "world/RouteCheck.hpp"

#include "engine/base/Assert.hpp"
#include "engine/json/Writer.hpp"
#include "engine/navigation/NavMeshDocument.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <iterator>
#include <set>
#include <stdexcept>
#include <string_view>
#include <utility>

namespace object_fps_pvp::world {

namespace AS = GYO::Engine::Asset;
namespace Json = GYO::Engine::Json;
namespace Nav = GYO::Engine::Navigation;

namespace {

constexpr std::int64_t kSettingsVersion = 2;
constexpr std::int64_t kBodiesVersion = 1;

// The cells the bake works in: the author's own when the settings say one already. These divide every terrain's blocks.
struct Voxel final {
    float size = 0.125F;
    float height = 0.0625F;
};

// "maps/pvp_arena/map.json": "pvp_arena".
std::string FolderOf(const std::string& path) {
    const std::string directory = path.substr(0, std::min(path.rfind('/'), path.size()));
    return directory.substr(directory.rfind('/') + 1);
}

std::vector<Nav::NavBody> ParseBodies(const std::string_view text) {
    const auto document = data::ParseDocument(text);
    const auto json = data::AsObject(document.Root(), "the body table");
    if (data::Integer(data::Member(json, "version"), "version") != kBodiesVersion) throw std::runtime_error("version is not 1");
    const auto list = data::Member(json, "bodies").AsArray();
    if (!list) throw std::runtime_error("bodies is not an array");
    std::vector<Nav::NavBody> bodies;
    for (const auto item : *list) {
        const auto body = data::AsObject(item, "a body");
        bodies.push_back({.name = data::String(data::Member(body, "name"), "name"),
                          .radius = data::Positive(data::Member(body, "radius"), "radius"),
                          .height = data::Positive(data::Member(body, "height"), "height"),
                          .maxStep = data::NonNegative(data::Member(body, "max_step"), "max_step")});
    }
    return bodies;
}

Voxel VoxelOf(const std::string_view settings) {
    try {
        const auto document = data::ParseDocument(settings);
        const auto voxel = data::AsObject(data::Member(data::AsObject(document.Root(), "the settings"), "voxel"), "voxel");
        return {data::Positive(data::Member(voxel, "size"), "size"), data::Positive(data::Member(voxel, "height"), "height")};
    } catch (const std::runtime_error&) {
        // Whatever else is wrong with it, it is written anew.
        return {};
    }
}

// The shortest text that reads back as this float: 2.1, not the double nearest to it (2.0999999046325684).
void WriteFloat(Json::Writer& writer, const float value) {
    char text[32];
    // (Without the sign of a negative zero.)
    const auto written = std::to_chars(std::begin(text), std::end(text), value == 0.0F ? 0.0F : value);
    const auto number = Json::Parse(std::string_view(text, static_cast<std::size_t>(written.ptr - text)));
    GYO_ASSERT(number && "a finite float's text is a number");
    WriteValue(writer, number->Root());
}

template <typename Items, typename Write>
void WriteArray(Json::Writer& writer, const std::string_view key, const Items& items, const Write& write) {
    writer.Key(key);
    writer.BeginArray();
    for (const auto& item : items) write(item);
    writer.EndArray();
}

void WritePoint(Json::Writer& writer, const std::string_view key, const Math::Vec3& point) {
    WriteArray(writer, key, std::array{point.x, point.y, point.z}, [&](const float value) { WriteFloat(writer, value); });
}

void WriteSolid(Json::Writer& writer, const NavSolid& one) {
    writer.BeginObject();
    if (one.object) {
        writer.Key("object");
        writer.Uint(*one.object);
    }
    WriteArray(writer, "poses", one.solid.poses, [&](const SceneSolid::Pose& pose) {
        writer.BeginObject();
        WritePoint(writer, "at", pose.at);
        writer.Key("yaw");
        WriteFloat(writer, pose.yaw);
        writer.EndObject();
    });
    WriteArray(writer, "boxes", one.solid.boxes, [&](const Math::Aabb& box) {
        writer.BeginObject();
        WritePoint(writer, "min", box.minimum);
        WritePoint(writer, "max", box.maximum);
        writer.EndObject();
    });
    writer.EndObject();
}

std::string Finished(Json::Writer& writer, std::string& text) {
    const bool written = writer.Finish().has_value();
    GYO_ASSERT(written && "what the game writes is JSON");
    return std::move(text) + '\n';
}

std::string SettingsText(const std::vector<std::string>& bodies, const Voxel& voxel, const std::vector<NavSolid>& solids) {
    std::string text;
    // A line for each solid, for whoever reads what changed.
    Json::Writer writer(text, {.indent = 2, .lines = 2});
    writer.BeginObject();
    writer.Key("version");
    writer.Int(kSettingsVersion);
    WriteArray(writer, "bodies", bodies, [&](const std::string& body) { writer.String(body); });
    writer.Key("voxel");
    writer.BeginObject();
    writer.Key("size");
    WriteFloat(writer, voxel.size);
    writer.Key("height");
    WriteFloat(writer, voxel.height);
    writer.EndObject();
    WriteArray(writer, "solids", solids, [&](const NavSolid& one) { WriteSolid(writer, one); });
    writer.EndObject();
    return Finished(writer, text);
}

NavAnswer Refused(std::string ja, std::string en) { return {.settings = {}, .refused = Words{std::move(ja), std::move(en)}}; }

} // namespace

std::vector<NavSolid> NavSolidsOf(const sim::ArenaContent& arena, const SceneContent& scene) {
    std::vector<NavSolid> solids;
    for (const SceneObject& object : scene.objects) {
        if (object.data.solid) solids.push_back({object.id, *object.data.solid});
    }
    std::ranges::sort(solids, {}, &NavSolid::object);
    if (arena.floor) {
        // A metre thick: it stops bodies from above alone, and a bake needs a box.
        const Math::Vec3 under{0.0F, *arena.floor - 1.0F, 0.0F}, over{arena.width, *arena.floor, arena.depth};
        solids.insert(solids.begin(), NavSolid{std::nullopt, SceneSolid{{SceneSolid::Pose{}}, {{under, over}}}});
    }
    return solids;
}

NavGathering::NavGathering(ContentReading& reading, const GameContent& content) : reading_(reading), content_(content) {
    std::string why;
    const auto text = reading.Text("asset_catalog.json", why);
    if (!text) return;
    if (auto catalog = AS::ParseCatalog(*text)) registered_ = std::move(catalog->assets);
}

std::optional<std::string> NavGathering::PathOf(const std::string& asset) const {
    const auto entry = std::ranges::find_if(registered_, [&](const AS::CatalogEntry& each) { return each.id.Text() == asset; });
    return entry == registered_.end() ? std::nullopt : std::optional(entry->path);
}

std::optional<std::string> NavGathering::SettingsPath(const std::size_t arena) const {
    const auto map = PathOf(content_.arenas[arena].map);
    return map ? std::optional("maps-src/" + FolderOf(*map) + ".nav.json") : std::nullopt;
}

std::optional<std::string> NavGathering::BodyOf(const std::string& surface) const {
    const auto path = PathOf(surface);
    return path ? std::optional(FolderOf(*path)) : std::nullopt;
}

std::optional<std::size_t> NavGathering::TerrainOwner(const std::size_t arena) const {
    const auto own = PathOf(content_.arenas[arena].map);
    for (std::size_t before = 0; own && before < arena; ++before) {
        if (content_.arenas[before].scene && PathOf(content_.arenas[before].map) == own) return before;
    }
    return std::nullopt;
}

NavAnswer NavGathering::Gather(const std::size_t index) const {
    const sim::ArenaContent& arena = content_.arenas[index];
    if (!arena.scene) {
        return {.settings = {}, .notNeeded = Words{"このマップには何も置かれていないので、計算はいりません", "Nothing is placed on this map, so there is nothing to calculate"}};
    }
    if (const auto owner = TerrainOwner(index)) {
        const std::string& id = content_.arenas[*owner].id;
        return Refused("「" + id + "」と同じ地形を使っています。先に地形をコピーしてください", "It uses the same terrain as '" + id + "'. Copy the terrain first");
    }
    const auto path = SettingsPath(index);
    if (!path) return Refused("地形が登録されていません：" + arena.map, "Its terrain is not registered: " + arena.map);
    std::vector<Nav::NavBody> bodies;
    std::string why;
    try {
        const auto text = reading_.Text(kNavBodiesFile, why);
        if (!text) throw std::runtime_error(why);
        bodies = ParseBodies(*text);
    } catch (const std::runtime_error& failure) {
        return Refused(std::string(kNavBodiesFile) + " を読めません：" + failure.what(), std::string(kNavBodiesFile) + " does not read: " + failure.what());
    }

    NavAnswer answer;
    std::set<std::size_t> picked;
    std::set<std::uint8_t> met;
    for (const PatrolOf& point : PatrolsOf(content_.scenes[index])) {
        const MonsterSpawn& spawn = content_.monsterSpawns[point.spawn];
        const character::CharacterDefinition& kind = content_.characters.kinds[spawn.character];
        // One without a brain stands where it was put, whatever its legs can do.
        if (!kind.movementAbility || !spawn.brain || !met.insert(spawn.character).second) continue;
        const auto body = BodyFor(bodies, {sim::BodyHeight(kind.bodySize, false), kind.bodySize.radius}, kind.movementAbility->stepHeight);
        if (body) {
            picked.insert(*body);
        } else {
            answer.leftOut.push_back({point.object, kind.name});
        }
    }
    // Nobody to choose by: the surfaces the map has are kept as they are.
    if (picked.empty() && arena.nav) {
        for (const std::string& surface : arena.nav->surfaces) {
            const auto body = std::ranges::find(bodies, BodyOf(surface).value_or(std::string()), &Nav::NavBody::name);
            if (body == bodies.end()) return Refused(surface + " の大きさが " + kNavBodiesFile + " にありません", std::string(kNavBodiesFile) + " has no body for " + surface);
            picked.insert(static_cast<std::size_t>(body - bodies.begin()));
        }
    }
    if (picked.empty()) {
        answer.notNeeded = Words{"歩ける所を使うモンスターがいないので、計算はいりません", "No monster here would use it, so there is nothing to calculate"};
        return answer;
    }
    for (const std::size_t body : picked) answer.bodies.push_back(bodies[body].name);
    // What is calculated knows no props yet. Settings without them would say that monsters walk where they stand.
    if (const auto prop = std::ranges::find(content_.scenes[index].objects, kPropsKind, &SceneObject::kind); prop != content_.scenes[index].objects.end()) {
        const std::string id = std::to_string(prop->id);
        answer.refused = Words{"小道具（" + id + " など）を避ける計算は、まだできません", "It cannot be calculated round props yet (" + id + " is one)"};
        return answer;
    }
    const auto written = reading_.Text(*path, why);
    answer.settings = SettingsText(answer.bodies, written ? VoxelOf(*written) : Voxel{}, NavSolidsOf(arena, content_.scenes[index]));
    return answer;
}

std::optional<NavAnswer> AskNavSettings(const std::string& root, const std::vector<SceneKind>& kinds, const std::string& arenaFile) {
    ContentRead read = CheckGameContent(root, kinds, {});
    if (!read.content) return NavAnswer{.settings = {}, .problems = std::move(read.problems)};
    ContentReading reading(root);
    std::string why;
    const auto list = reading.Text("maps/arenas.json", why);
    const auto files = list ? sim::ParseArenaList(*list, why) : std::nullopt;
    if (!files) return std::nullopt;
    const auto file = std::ranges::find_if(*files, [&](const std::string& name) { return "maps/" + name == arenaFile; });
    if (file == files->end()) return std::nullopt;
    return NavGathering(reading, *read.content).Gather(static_cast<std::size_t>(file - files->begin()));
}

std::string NavAnswerText(const NavAnswer& answer) {
    std::string text;
    Json::Writer writer(text, {.indent = 2, .lines = 3});
    writer.BeginObject();
    if (!answer.problems.empty()) {
        WriteProblems(writer, "problems", answer.problems);
    } else if (answer.refused) {
        WriteWords(writer, "refused", *answer.refused);
    } else if (answer.notNeeded) {
        WriteWords(writer, "not_needed", *answer.notNeeded);
    } else {
        const auto settings = Json::Parse(answer.settings);
        GYO_ASSERT(settings && "SettingsText wrote it");
        writer.Key("settings");
        WriteValue(writer, settings->Root());
    }
    if (!answer.leftOut.empty()) {
        WriteArray(writer, "left_out", answer.leftOut, [&](const NavAnswer::LeftOut& one) {
            writer.BeginObject();
            writer.Key("object");
            writer.Uint(one.object);
            writer.Key("character");
            writer.String(one.character);
            writer.EndObject();
        });
    }
    writer.EndObject();
    return Finished(writer, text);
}

} // namespace object_fps_pvp::world
