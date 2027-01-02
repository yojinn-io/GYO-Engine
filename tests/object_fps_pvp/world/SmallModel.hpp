#pragma once

// A model of nine bones and clips to pose it, written as text FBX files: where every bone is at every moment is known here,
// so what the game makes of it can be told right from wrong.

#include "WorldTestSupport.hpp"

#include "engine/math/linear/Vec3.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <numbers>
#include <sstream>
#include <string>
#include <vector>

namespace object_fps_pvp::test {

struct SmallBone final {
    std::string name;
    std::string parent;
    GYO::Engine::Math::Vec3 at;
};
// One metre to its hips, an arm of three to its right, and two feet.
inline std::vector<SmallBone> SmallBones() {
    return {{"Hips", "", {0, 1, 0}},          {"Chest", "Hips", {0, 0.5F, 0}},      {"Head", "Chest", {0, 0.3F, 0}},
            {"Arm", "Chest", {-0.2F, 0, 0}},  {"Fore", "Arm", {-0.4F, 0, 0}},       {"Hand", "Fore", {-0.4F, 0, 0}},
            {"FootL", "Hips", {0.1F, -1, 0}}, {"FootR", "Hips", {-0.1F, -1, 0}},    {"Tail", "Hips", {0, 0, -0.3F}}};
}

struct SmallKey final {
    double seconds = 0.0;
    GYO::Engine::Math::Vec3 value;
};
struct SmallTrack final {
    std::string bone;
    // Degrees about X, Y and Z; else metres from its parent.
    bool turns = false;
    std::vector<SmallKey> keys;
};
struct SmallClip final {
    std::string name;
    std::vector<SmallTrack> tracks;
};

// A foot that treads for the first half of a round of a second, going back half a metre, and is lifted for the other: the
// ground goes by at a metre a round. Unevenly lifted, so that the mean of its speeds is not the ground's. Going to is where the
// body goes; offset: how much of a round behind the other foot.
inline SmallTrack SmallTread(const std::string& foot, const GYO::Engine::Math::Vec3 rest, const GYO::Engine::Math::Vec3 to, const bool behind) {
    struct Place final { double round; float forth, up; };
    const std::vector<Place> places{{0.0, 0.25F, 0}, {0.5, -0.25F, 0}, {0.6, -0.25F, 0.2F}, {0.9, 0.25F, 0.2F}, {1.0, 0.25F, 0}};
    std::vector<Place> round;
    if (!behind) round = places;
    else round = {{0.0, -0.25F, 0}, {0.1, -0.25F, 0.2F}, {0.4, 0.25F, 0.2F}, {0.5, 0.25F, 0}, {1.0, -0.25F, 0}};
    SmallTrack track{foot, false, {}};
    for (const Place& place : round) track.keys.push_back({place.round, {rest.x + to.x * place.forth, rest.y + place.up, rest.z + to.z * place.forth}});
    return track;
}
inline SmallClip SmallWalk(const std::string& name = "walk", const GYO::Engine::Math::Vec3 to = {0, 0, 1}) {
    return {name, {SmallTread("FootL", {0.1F, -1, 0}, to, false), SmallTread("FootR", {-0.1F, -1, 0}, to, true)}};
}
// Two metres a round of half a second, its hips lower and farther back than any other clip has them. otherFoot: it puts forward
// the foot that the walk has behind.
inline SmallClip SmallRun(const bool otherFoot = false) {
    SmallClip run{"run", {SmallTread("FootL", {0.1F, -1, 0}, {0, 0, 2}, otherFoot), SmallTread("FootR", {-0.1F, -1, 0}, {0, 0, 2}, !otherFoot),
                          {"Hips", false, {{0, {0, 0.7F, -0.3F}}, {1, {0, 0.7F, -0.3F}}}}}};
    for (SmallTrack& track : run.tracks) {
        for (SmallKey& key : track.keys) key.seconds *= 0.5;
    }
    return run;
}
// Its attack strikes at 0.6 s, the arm to its front.
inline std::vector<SmallClip> SmallClips() {
    return {{"idle", {{"Hips", false, {{0, {0, 1, 0}}, {1, {0, 0.95F, 0}}, {2, {0, 1, 0}}}}}},
            SmallWalk(),
            {"hurt", {{"Chest", true, {{0, {0, 0, 0}}, {0.2, {-20, 0, 0}}, {0.4, {0, 0, 0}}}}}},
            {"swipe", {{"Arm", true, {{0, {0, 0, 0}}, {0.6, {0, 80, 0}}, {1, {0, -40, 0}}}}}},
            {"fall", {{"Hips", false, {{0, {0, 1, 0}}, {1, {0, 0.2F, -0.8F}}}}, {"Hips", true, {{0, {0, 0, 0}}, {1, {-90, 0, 0}}}}}}};
}

// The FBX file: the bones with the skin that hangs on them, or (meshes false) the bones with the clips. size: how many times
// as large it is. backwards: its bones in the other order, as another program may write them.
inline std::string SmallFbx(std::vector<SmallBone> bones, const std::vector<SmallClip>& clips, const bool mesh, const float size = 1.0F, const bool backwards = false) {
    constexpr double kTicks = 46186158000.0;
    std::ostringstream objects, links;
    const auto model = [&bones](const std::string& name) {
        const auto found = std::ranges::find(bones, name, &SmallBone::name);
        REQUIRE_MESSAGE(found != bones.end(), "no bone " << name);
        return 100 + (found - bones.begin());
    };
    const auto world = [&bones](std::string name) {
        GYO::Engine::Math::Vec3 at{};
        while (!name.empty()) {
            const auto bone = std::ranges::find(bones, name, &SmallBone::name);
            at = at + bone->at;
            name = bone->parent;
        }
        return at;
    };
    if (backwards) std::ranges::reverse(bones);
    for (SmallBone& bone : bones) bone.at = bone.at * size;
    for (const SmallBone& bone : bones) {
        objects << "Model: " << model(bone.name) << ", \"Model::" << bone.name << "\", \"LimbNode\" { Version: 232 Properties70: { "
                << "P: \"Lcl Translation\", \"Lcl Translation\", \"\", \"A\"," << bone.at.x << "," << bone.at.y << "," << bone.at.z << " } }\n";
        links << "C: \"OO\"," << model(bone.name) << "," << (bone.parent.empty() ? 0 : model(bone.parent)) << "\n";
    }
    if (mesh) {
        // A small triangle at each bone, all of it that bone's.
        std::ostringstream corners, faces;
        for (std::size_t i = 0; i < bones.size(); ++i) {
            const auto at = world(bones[i].name);
            corners << (i == 0 ? "" : ",") << at.x << "," << at.y << "," << at.z << "," << at.x + 0.1F << "," << at.y << "," << at.z << "," << at.x << "," << at.y + 0.1F << "," << at.z;
            faces << (i == 0 ? "" : ",") << 3 * i << "," << 3 * i + 1 << "," << -static_cast<int>(3 * i + 2) - 1;
            const std::size_t cluster = 300 + i;
            objects << "Deformer: " << cluster << ", \"SubDeformer::" << bones[i].name << "\", \"Cluster\" { Version: 100 Indexes: *3 { a: " << 3 * i << "," << 3 * i + 1 << ","
                    << 3 * i + 2 << " } Weights: *3 { a: 1,1,1 } Transform: *16 { a: 1,0,0,0,0,1,0,0,0,0,1,0," << -at.x << "," << -at.y << "," << -at.z
                    << ",1 } TransformLink: *16 { a: 1,0,0,0,0,1,0,0,0,0,1,0," << at.x << "," << at.y << "," << at.z << ",1 } }\n";
            links << "C: \"OO\"," << cluster << ",201\nC: \"OO\"," << model(bones[i].name) << "," << cluster << "\n";
        }
        objects << "Geometry: 200, \"Geometry::Skin\", \"Mesh\" { Vertices: *" << 9 * bones.size() << " { a: " << corners.str() << " } PolygonVertexIndex: *" << 3 * bones.size()
                << " { a: " << faces.str() << " } }\n"
                << "Model: 202, \"Model::Body\", \"Mesh\" { Version: 232 }\nDeformer: 201, \"Deformer::Skin\", \"Skin\" { Version: 101 }\n";
        links << "C: \"OO\",200,202\nC: \"OO\",202,0\nC: \"OO\",201,200\n";
    }
    std::uint64_t next = 1000;
    for (const SmallClip& clip : clips) {
        double end = 0.0;
        for (const SmallTrack& track : clip.tracks) end = std::max(end, track.keys.back().seconds);
        const std::uint64_t stack = next++, layer = next++;
        objects << "AnimationStack: " << stack << ", \"AnimStack::" << clip.name << "\", \"\" { Properties70: { P: \"LocalStart\", \"KTime\", \"Time\", \"\",0 "
                << "P: \"LocalStop\", \"KTime\", \"Time\", \"\"," << static_cast<std::int64_t>(std::llround(end * kTicks)) << " } }\n"
                << "AnimationLayer: " << layer << ", \"AnimLayer::Base\", \"\" {}\n";
        links << "C: \"OO\"," << layer << "," << stack << "\n";
        for (const SmallTrack& track : clip.tracks) {
            const std::uint64_t node = next++;
            const float scale = track.turns ? 1.0F : size;
            const GYO::Engine::Math::Vec3 first = track.keys.front().value * scale;
            objects << "AnimationCurveNode: " << node << ", \"AnimCurveNode::" << (track.turns ? "R" : "T") << "\", \"\" { Properties70: { P: \"d|X\", \"Number\", \"\", \"A\"," << first.x
                    << " P: \"d|Y\", \"Number\", \"\", \"A\"," << first.y << " P: \"d|Z\", \"Number\", \"\", \"A\"," << first.z << " } }\n";
            links << "C: \"OO\"," << node << "," << layer << "\nC: \"OP\"," << node << "," << model(track.bone) << ",\"Lcl " << (track.turns ? "Rotation" : "Translation") << "\"\n";
            for (std::size_t axis = 0; axis < 3; ++axis) {
                std::ostringstream times, values;
                for (std::size_t i = 0; i < track.keys.size(); ++i) {
                    const GYO::Engine::Math::Vec3 value = track.keys[i].value * scale;
                    times << (i == 0 ? "" : ",") << static_cast<std::int64_t>(std::llround(track.keys[i].seconds * kTicks));
                    values << (i == 0 ? "" : ",") << (axis == 0 ? value.x : axis == 1 ? value.y : value.z);
                }
                const std::uint64_t curve = next++;
                const std::size_t count = track.keys.size();
                objects << "AnimationCurve: " << curve << ", \"AnimCurve::\", \"\" { Default: 0 KeyVer: 4008 KeyTime: *" << count << " { a: " << times.str() << " } KeyValueFloat: *" << count
                        << " { a: " << values.str() << " } KeyAttrFlags: *1 { a: 4 } KeyAttrDataFloat: *4 { a: 0,0,0,0 } KeyAttrRefCount: *1 { a: " << count << " } }\n";
                links << "C: \"OP\"," << curve << "," << node << ",\"d|" << "XYZ"[axis] << "\"\n";
            }
        }
    }
    // In metres, Y up, its front to +Z.
    std::ostringstream file;
    file << "; FBX 7.4.0 project file\nFBXHeaderExtension: { FBXHeaderVersion: 1003 FBXVersion: 7400 }\nGlobalSettings: { Version: 1000 Properties70: {\n";
    for (const auto& [name, value] : {std::pair{"UpAxis", 1}, {"UpAxisSign", 1}, {"FrontAxis", 2}, {"FrontAxisSign", 1}, {"CoordAxis", 0}, {"CoordAxisSign", 1}}) {
        file << "P: \"" << name << "\", \"int\", \"Integer\", \"\"," << value << "\n";
    }
    file << "P: \"UnitScaleFactor\", \"double\", \"Number\", \"\",100\n} }\nObjects: {\n" << objects.str() << "}\nConnections: {\n" << links.str() << "}\n";
    return file.str();
}

// A monster on the small model in a content folder: the kind "walker" with the attacks "swipe" and "stamp", of which the
// model plays the first. Each file's text may be changed before Write.
struct SmallMonster final {
    std::string body = SmallFbx(SmallBones(), {}, true);
    std::string clips = SmallFbx(SmallBones(), SmallClips(), false);
    std::string events = Events(R"({"seconds": 0.6, "event": "hit"}, {"seconds": 0.2, "event": "whoosh"})");
    std::string model = Model(kMoves);
    std::string character = Character(R"("model": "walker", )");
    std::string hits = Hits(kOnModel);
    // The files monster_models.json lists.
    std::string listed = R"("walker.json")";

    static constexpr const char* kStand = R"("stand": {"model": "test.walker.clips", "clip": "idle"})";
    static constexpr const char* kMoves = R"("events": "test.walker.events", "feet": ["FootL", "FootR"], "fade_seconds": 0.1,
        "stand": {"model": "test.walker.clips", "clip": "idle"}, "walk": {"model": "test.walker.clips", "clip": "walk"},
        "hurt": {"model": "test.walker.clips", "clip": "hurt"}, "fall": {"model": "test.walker.clips", "clip": "fall"},
        "attacks": [{"attack": "swipe", "model": "test.walker.clips", "clip": "swipe"}])";
    static constexpr const char* kOnModel = R"("model_shapes": [
        {"part": "body", "kind": "capsule", "from": "Hips", "to": "Head", "radius": 0.2},
        {"part": "hand", "kind": "sphere", "bone": "Hand", "offset": [0, 0, 0.05], "radius": 0.1}], )";

    // One that runs too.
    static SmallMonster Running(const SmallClip& run = SmallRun()) {
        SmallMonster monster;
        auto all = SmallClips();
        all.push_back(run);
        monster.clips = SmallFbx(SmallBones(), all, false);
        const std::string walk = R"("walk": {"model": "test.walker.clips", "clip": "walk"},)";
        REQUIRE(monster.model.find(walk) != std::string::npos);
        monster.model.insert(monster.model.find(walk) + walk.size(), std::string(" ") + kRun);
        return monster;
    }
    static constexpr const char* kRun = R"("run": {"model": "test.walker.clips", "clip": "run"},)";

    static std::string Model(const std::string& moves) { return R"({"version": 1, "id": "walker", "model": "test.walker", )" + moves + "}"; }
    static std::string Events(const std::string& events) {
        return R"({"schema": "gyo.anim_events", "version": 2, "clips": [{"model_asset_id": "test.walker.clips", "clip": "swipe", "events": [)" + events + "]}]}";
    }
    static std::string Hits(const std::string& onModel) {
        return HitboxHead() + onModel + R"("shapes": [{"part": "body", "kind": "box", "offset": [0, 0.9, 0], "half": [0.3, 0.9, 0.3]},
            {"part": "hand", "kind": "box", "offset": [-0.6, 1.2, 0], "half": [0.1, 0.1, 0.1]}]})";
    }
    static std::string Character(const std::string& model) {
        return CharacterHead() + model + R"("body": {"height": 1.8, "radius": 0.3, "eye_height": 1.6},
            "movement": {"mode": "walk", "movement_speed": 1, "turn_degrees_per_second": 90},
            "health": {"maximum_hp": 60, "parts": [{"name": "body", "permille": 1000}, {"name": "hand", "permille": 500}]},
            "attacks": [{"name": "stamp", "damage": 1, "reach_metres": 1, "arc_degrees": 90, "windup_seconds": 0.5, "recovery_seconds": 0.5, "cooldown_seconds": 2},
                        {"name": "swipe", "damage": 1, "reach_metres": 1, "arc_degrees": 90, "windup_seconds": 0.75, "recovery_seconds": 0.5, "cooldown_seconds": 2}],
            "remains_seconds": 3, "blocks": {"body": [0.5, 0.5, 0.5], "hand": [1, 0, 0]}})";
    }

    void Write(const ContentFolder& folder) const {
        std::filesystem::create_directories(folder.root / "monsters");
        folder.Write("monsters/walker.fbx", body);
        folder.Write("monsters/clips.fbx", clips);
        folder.Write("monsters/events.json", events);
        std::string catalog = ContentFolder::ReadText(folder.root / "asset_catalog.json");
        if (catalog.find("test.walker") == std::string::npos) {
            catalog.insert(catalog.rfind(']'), R"(,{"id": "test.walker", "type": "model", "path": "monsters/walker.fbx", "settings": {"textures": false}},
                {"id": "test.walker.clips", "type": "model", "path": "monsters/clips.fbx", "settings": {"meshes": false, "textures": false}},
                {"id": "test.walker.events", "type": "text", "path": "monsters/events.json"})");
            folder.Write("asset_catalog.json", catalog);
        }
        folder.Write("monster_models/walker.json", model);
        folder.Write("monster_models/monster_models.json", R"({"version": 1, "monster_models": [)" + listed + "]}");
        folder.Kind("walker", character, hits);
        folder.Write("characters/characters.json", R"({"version": 1, "player": "player", "characters": ["walker", "hooded_spirit", "player"]})");
        folder.Write("spawns/spawns.json", R"({"version": 1, "spawns": ["hooded_spirit.json"]})");
        folder.BareArena();
    }
};

} // namespace object_fps_pvp::test
