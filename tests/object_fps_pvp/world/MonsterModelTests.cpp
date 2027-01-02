// Monsters on models, as data (pvp-monster-model declaration 3, 8.2: K2 to K5, K7 but for its rays, K11, K13, K16): what the files say and
// what is refused, the pose of a moment, the stride of a walk, what is around all the poses, and the characters' digest.
#include <doctest/doctest.h>

#include "PropSupport.hpp"
#include "SmallModel.hpp"
#include "WorldTestSupport.hpp"

#include "object_fps_pvp/character/CharacterDefinition.hpp"
#include "object_fps_pvp/character/MonsterModel.hpp"
#include "object_fps_pvp/character/Stride.hpp"
#include "object_fps_pvp/world/ContentCheck.hpp"
#include "object_fps_pvp/world/ContentHash.hpp"
#include "object_fps_pvp/world/Scene.hpp"

#include "engine/model/Animation.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

namespace {
using namespace object_fps_pvp::test;
namespace C = object_fps_pvp::character;
namespace Model = GYO::Engine::Model;
namespace sim = object_fps_pvp::sim;

constexpr double kStepSeconds = 0.015625;

std::optional<PW::GameContent> Load(const SmallMonster& monster, std::string& error, const std::function<void(const ContentFolder&)>& also = {}) {
    const ContentFolder folder;
    monster.Write(folder);
    if (also) also(folder);
    return PW::LoadGameContent(folder.root.string(), error);
}
PW::GameContent Loaded(const SmallMonster& monster) {
    std::string error;
    auto content = Load(monster, error);
    REQUIRE_MESSAGE(content.has_value(), error);
    return std::move(*content);
}
const C::CharacterDefinition& Walker(const PW::GameContent& content) {
    const auto found = std::ranges::find(content.characters.kinds, "walker", &C::CharacterDefinition::name);
    REQUIRE(found != content.characters.kinds.end());
    return *found;
}
const PW::GameContent& Small() {
    static const PW::GameContent content = Loaded({});
    return content;
}

using Pose = std::vector<Model::LocalTransform>;
Pose At(const C::CharacterDefinition& kind, C::PoseMoment moment) {
    moment.stepNanoseconds = kStep;
    C::MonsterPoser poser;
    return C::PoseMonster(kind, moment, poser);
}
Pose Clip(const C::CharacterDefinition& kind, const std::uint32_t clip, const float seconds) {
    const C::MonsterModel& model = *kind.monster->model;
    Pose pose(model.body->nodes.size());
    Model::SampleClip(model.body->nodes, model.clips[clip], seconds, Model::Wrap::Clamp, pose);
    return pose;
}
std::vector<Math::Vec3> Bones(const C::CharacterDefinition& kind, const Pose& pose) {
    std::vector<Math::Matrix4> nodes;
    C::ModelSpace(*kind.monster->model, pose, nodes);
    std::vector<Math::Vec3> places;
    for (const Math::Matrix4& node : nodes) places.push_back(Math::TransformPoint(node, {}));
    return places;
}
// The farthest any bone is in one from where it is in the other.
float Apart(const C::CharacterDefinition& kind, const Pose& a, const Pose& b) {
    const std::vector<Math::Vec3> from = Bones(kind, a), to = Bones(kind, b);
    float most = 0.0F;
    for (std::size_t i = 0; i < from.size(); ++i) most = std::max(most, Math::Length(to[i] - from[i]));
    return most;
}
constexpr float kSame = 1e-4F;
constexpr std::size_t kSwipe = 1;

// A monster on the disk, asked about with files given in place of its own.
struct AskedOf final {
    ContentFolder folder;

    explicit AskedOf(const SmallMonster& monster) { monster.Write(folder); }
    [[nodiscard]] PW::ContentRead operator()(const std::vector<PW::ReplacedFile>& given) const {
        return PW::CheckGameContent(folder.root.string(), PW::SceneKinds(), given);
    }
};
std::string Waits(const PW::ContentRead& read) {
    std::string said;
    for (const PW::ContentUnread& one : read.unread) said += one.path + " < " + one.because + "; ";
    return said;
}
} // namespace

TEST_CASE("world: check: a monster is checked on the model, the clips and the events given in place of its own") {
    const SmallMonster right;
    SmallMonster broken;
    broken.body = "no model";
    const AskedOf ask(broken);
    const std::string file = "monster_models/walker.json";
    const PW::ReplacedFile body{"monsters/walker.fbx", right.body};
    REQUIRE_MESSAGE(ask({}).problems.size() == 1, "[as-replace-model] the one on the disk is wrong");

    const PW::ContentRead good = ask({body, {"monsters/clips.fbx", right.clips}, {"monsters/events.json", right.events}});
    CHECK_MESSAGE(good.problems.empty(), "[as-replace-model] " << (good.problems.empty() ? "" : good.problems.front().error));
    CHECK_MESSAGE((good.checked == std::vector<std::string>{"monsters/clips.fbx", "monsters/events.json", "monsters/walker.fbx"}), "[as-replace-checked]");
    CHECK_MESSAGE(Waits(good).empty(), "[as-replace-checked] " << Waits(good));

    // Each of them wrong: what names it is, and it was not read to its end.
    const auto wrong = [&](const PW::ReplacedFile& given, const std::string& why) {
        std::vector<PW::ReplacedFile> all{given};
        if (given.path != body.path) all.push_back(body);
        const PW::ContentRead read = ask(all);
        REQUIRE_MESSAGE(read.problems.size() == 1, "[as-replace-wrong] " << given.path);
        CHECK_MESSAGE(read.problems.front().path == file, "[as-replace-wrong] " << read.problems.front().path);
        CHECK_MESSAGE(read.problems.front().error.find(why) != std::string::npos, "[as-replace-wrong] " << read.problems.front().error);
        CHECK_MESSAGE(Waits(read).find(given.path + " < " + file) != std::string::npos, "[as-replace-wrong] " << Waits(read));
        CHECK_MESSAGE(read.unlisted.empty(), "[as-replace-wrong] " << given.path);
    };
    std::string scaled = right.body;
    const std::string place = R"(P: "Lcl Translation")";
    scaled.replace(scaled.find(place), place.size(), R"(P: "Lcl Scaling", "Lcl Scaling", "", "A",2,2,2 )" + place);
    wrong({body.path, scaled}, "scale 2");
    wrong({"monsters/clips.fbx", SmallFbx(SmallBones(), {SmallWalk()}, false)}, "no clip 'idle'");
    wrong({"monsters/events.json", SmallMonster::Events(R"({"seconds": 1, "event": "hit"})")}, "not between");

    // Those that the reading did not come to wait too, and are not of no kind.
    const PW::ReplacedFile clips{"monsters/clips.fbx", right.clips}, events{"monsters/events.json", right.events};
    for (const auto& [broke, because] : {std::pair{PW::ReplacedFile{body.path, scaled}, file}, std::pair{PW::ReplacedFile{"weapons/weapons.json", "{"}, std::string("weapons/weapons.json")}}) {
        const PW::ContentRead read = ask({broke, clips, events});
        REQUIRE_MESSAGE(read.problems.size() == 1, "[as-replace-behind] " << broke.path);
        CHECK_MESSAGE(read.unknown.empty(), "[as-replace-behind] " << broke.path);
        for (const PW::ReplacedFile& one : {clips, events}) CHECK_MESSAGE(Waits(read).find(one.path + " < " + because) != std::string::npos, "[as-replace-behind] " << Waits(read));
    }
}

TEST_CASE("world: check: a registered model that no character has is on no list; one of no catalog is of no kind") {
    SmallMonster alone;
    alone.listed.clear();
    alone.character = SmallMonster::Character("");
    alone.hits = SmallMonster::Hits("");
    const AskedOf ask(alone);
    const PW::ContentRead read = ask({{"monsters/clips.fbx", "{"}, {"monsters/other.fbx", "{"}});
    CHECK_MESSAGE(read.problems.empty(), "[as-replace-unused] " << (read.problems.empty() ? "" : read.problems.front().error));
    CHECK_MESSAGE(read.unlisted == std::vector<std::string>{"monsters/clips.fbx"}, "[as-replace-unused]");
    CHECK_MESSAGE(read.unknown == std::vector<std::string>{"monsters/other.fbx"}, "[as-replace-unused]");
}

TEST_CASE("world: check: the player's model and clips are checked as given; behind what is wrong before them they wait") {
    const ContentFolder folder;
    const std::string model = "characters/player/models/Player_V20.fbx", clip = "characters/player/animations/boxing_guard.fbx";
    const auto shipped = [&folder](const std::string& path) { return PW::ReplacedFile{path, ContentFolder::ReadText(folder.root / path)}; };
    const auto ask = [&folder](const std::vector<PW::ReplacedFile>& given) { return PW::CheckGameContent(folder.root.string(), PW::SceneKinds(), given); };
    const PW::ReplacedFile spare{"characters/player/animations/spare.fbx", "{"};

    // What no character has is not looked at.
    const PW::ContentRead good = ask({shipped(clip), shipped(model), spare});
    CHECK_MESSAGE(good.problems.empty(), "[as-replace-player] " << (good.problems.empty() ? "" : good.problems.front().error));
    CHECK_MESSAGE((good.checked == std::vector<std::string>{clip, model}), "[as-replace-player]");
    CHECK_MESSAGE(good.unlisted == std::vector<std::string>{spare.path}, "[as-replace-spare]");

    const PW::ContentRead bad = ask({{model, "{"}, shipped(clip), spare});
    REQUIRE_MESSAGE(bad.problems.size() == 1, "[as-replace-player-wrong] a model that does not read");
    CHECK_MESSAGE(bad.problems.front().path == "characters/player", "[as-replace-player] " << bad.problems.front().path);
    const std::string because = " < characters/player; ";
    CHECK_MESSAGE(Waits(bad) == model + because + clip + because + spare.path + because, "[as-replace-waits] " << Waits(bad));

    const PW::ContentRead behind = ask({{"weapons/weapons.json", "{"}, shipped(model)});
    CHECK_MESSAGE(Waits(behind) == model + " < weapons/weapons.json; ", "[as-replace-waits] " << Waits(behind));
    CHECK_MESSAGE(behind.unlisted.empty(), "[as-replace-waits] it has something to say, later");
}

TEST_CASE("world: check: a prop's model is checked as given where a scene has it; one no scene has is on no list") {
    ContentFolder folder;
    const std::string scene = "scenes/checked.json", crate = "props/models/crate.fbx", table = "props/models/table.fbx";
    std::string arena = ContentFolder::ReadText(std::filesystem::path(PVP_CONTENT_ROOT) / "maps/pvp_arena.json");
    const std::size_t member = arena.find("\"scene\":");
    REQUIRE(member != std::string::npos);
    arena.replace(member, arena.find(',', member) - member, "\"scene\": \"" + scene + "\"");
    folder.Arenas({{"pvp_arena.json", arena}});
    folder.Write(scene, SceneOf(PropObject(2001, kCrate, {5.0F, 0.0F, 5.0F})));
    std::filesystem::create_directories(folder.root / "props/models");
    folder.Write(crate, "{"); // the one on the disk does not read
    const auto ask = [&folder](const std::vector<PW::ReplacedFile>& given) { return PW::CheckGameContent(folder.root.string(), PW::SceneKinds(), given); };
    const PW::ReplacedFile right{crate, ContentFolder::ReadText(std::filesystem::path(PVP_CONTENT_ROOT) / crate)}, spare{table, "{"};

    const PW::ContentRead good = ask({right, spare});
    CHECK_MESSAGE(good.problems.empty(), "[as-replace-prop] " << (good.problems.empty() ? "" : good.problems.front().error));
    CHECK_MESSAGE(good.checked == std::vector<std::string>{crate}, "[as-replace-prop]");
    CHECK_MESSAGE(good.unlisted == std::vector<std::string>{table}, "[as-replace-prop-spare]");

    // What is wrong of it is said at the prop; it was not read to its end, so the editor does not write it.
    folder.Write(crate, right.text);
    const PW::ContentRead bad = ask({{crate, "{"}});
    REQUIRE_MESSAGE(bad.problems.size() == 1, "[as-replace-prop-wrong]");
    CHECK_MESSAGE(bad.problems.front().path == scene, "[as-replace-prop-wrong] " << bad.problems.front().path);
    CHECK_MESSAGE(bad.problems.front().what.object == 2001U, "[as-replace-prop-wrong] at the prop");
    CHECK_MESSAGE(bad.problems.front().what.member == "model", "[as-replace-prop-wrong] " << bad.problems.front().what.member);
    CHECK_MESSAGE(Waits(bad) == crate + " < " + scene + "; ", "[as-replace-prop-wrong] " << Waits(bad));
    CHECK_MESSAGE((bad.checked.empty() && bad.unlisted.empty()), "[as-replace-prop-wrong]");

    // Read after the characters are, and before the scenes: whether one has it is not known yet.
    const PW::ContentRead behind = ask({{"items/items.json", "{"}, right});
    CHECK_MESSAGE(Waits(behind) == crate + " < items/items.json; ", "[as-replace-prop-waits] " << Waits(behind));
}

TEST_CASE("world: check: a prop's model waits for a scene that is wrong before its props are read, and for no other fault") {
    ContentFolder folder;
    const std::string crate = "props/models/crate.fbx", table = "props/models/table.fbx", first = "scenes/first.json", second = "scenes/second.json";
    std::filesystem::create_directories(folder.root / "props/models");
    const auto shipped = [](const std::string& path) { return ContentFolder::ReadText(std::filesystem::path(PVP_CONTENT_ROOT) / path); };
    const std::string map = shipped("maps/pvp_arena.json");
    const std::size_t member = map.find("\"scene\":");
    REQUIRE(member != std::string::npos);
    const auto arenaOf = [&](const std::string& scene) { return std::string(map).replace(member, map.find(',', member) - member, "\"scene\": \"" + scene + "\""); };
    std::string another = arenaOf(second);
    const std::string id = "\"pvp_training_v1\"";
    REQUIRE(another.find(id) != std::string::npos);
    another.replace(another.find(id), id.size(), "\"other_arena\"");
    folder.Arenas({{"first.json", arenaOf(first)}, {"second.json", another}});
    const std::string crateAt = PropObject(2001, kCrate, {5.0F, 0.0F, 5.0F}), tableAt = PropObject(2002, kTable, {8.0F, 0.0F, 5.0F});
    const std::string whole = SceneOf(crateAt), none = SceneOf("");
    folder.Write(crate, shipped(crate));
    folder.Write(table, shipped(table));
    const auto ask = [&folder](const std::vector<PW::ReplacedFile>& given) { return PW::CheckGameContent(folder.root.string(), PW::SceneKinds(), given); };

    // Whether the scene has it is not known: the editor is not to write one that is wrong as if none had.
    std::string misspelt = crateAt;
    misspelt.insert(misspelt.find("\"model\""), "\"modle\": 1, ");
    for (const std::string& broken : {std::string("{"), SceneOf(PropObject(2001, kTable, {8.0F, 0.0F, 5.0F}) + "," + crateAt), SceneOf(misspelt)}) {
        folder.Write(first, none);
        folder.Write(second, broken);
        const PW::ContentRead read = ask({{crate, "{"}});
        REQUIRE_MESSAGE(read.problems.size() == 1, "[as-replace-prop-unsure] " << broken);
        CHECK_MESSAGE(Waits(read) == crate + " < " + second + "; ", "[as-replace-prop-unsure] " << Waits(read));
        CHECK_MESSAGE((read.checked.empty() && read.unlisted.empty()), "[as-replace-prop-unsure]");
        // Another scene has it: then it is known.
        folder.Write(first, whole);
        CHECK_MESSAGE(ask({{crate, shipped(crate)}}).checked == std::vector<std::string>{crate}, "[as-replace-prop-known]");
    }

    // Two of one scene that are wrong are put right one after the other: the other's fault keeps back none that is right.
    folder.Write(first, SceneOf(crateAt + "," + tableAt));
    folder.Write(second, whole);
    folder.Write(crate, "{");
    folder.Write(table, "{");
    const PW::ContentRead one = ask({{crate, shipped(crate)}});
    CHECK_MESSAGE(one.checked == std::vector<std::string>{crate}, "[as-replace-prop-one]");
    REQUIRE_MESSAGE(one.problems.size() == 1, "[as-replace-prop-one]");
    CHECK_MESSAGE(one.problems.front().what.object == 2002U, "[as-replace-prop-one] the table's");
    // Given together each is told of by itself, and both scenes say what is wrong with the one they have.
    const PW::ContentRead both = ask({{crate, "{"}, {table, shipped(table)}});
    CHECK_MESSAGE(both.checked == std::vector<std::string>{table}, "[as-replace-prop-both]");
    CHECK_MESSAGE(Waits(both) == crate + " < " + first + "; ", "[as-replace-prop-both] " << Waits(both));
    CHECK_MESSAGE(both.problems.size() == 2, "[as-replace-prop-both]");
}

TEST_CASE("world: monster models: the file's moves are on the model, as large as it is made, its front to +Z") {
    const C::CharacterDefinition& kind = Walker(Small());
    REQUIRE_MESSAGE(kind.monster != nullptr, "[mm-loaded]");
    const C::MonsterModel& model = *kind.monster->model;
    CHECK(model.clips.size() == 5);
    CHECK(model.fadeSeconds == 0.1F);
    CHECK(model.clips[model.stand].name == "idle");
    CHECK(model.clips[*model.walk].name == "walk");
    CHECK(model.clips[*model.hurt].name == "hurt");
    CHECK(model.clips[*model.fall].name == "fall");
    const auto at = [&](const std::string_view bone) { return Math::TransformPoint(C::RestNodes(*model.body)[*model.body->FindNode(bone)], {}); };
    CHECK_MESSAGE(at("Head").y == doctest::Approx(1.8F), "[mm-real-size]");
    CHECK_MESSAGE(at("Tail").z == doctest::Approx(-0.3F), "[mm-front]");
    // The attacks in the character's order: it has no clip of the first.
    REQUIRE(kind.monster->attacks.size() == 2);
    CHECK_MESSAGE(!kind.monster->attacks[0].has_value(), "[mm-no-attack]");
    REQUIRE(kind.monster->attacks[kSwipe].has_value());
    CHECK_MESSAGE(model.attacks[*kind.monster->attacks[kSwipe]].strike == 0.6F, "[mm-strike] the hit, not the other event");
    // Struck on model_shapes when it has a model.
    REQUIRE(kind.monster->shapes.size() == 2);
    CHECK(kind.monster->shapes[1].bones->from == *model.body->FindNode("Hand"));
    // The blocks stay the kind's own.
    CHECK_MESSAGE(kind.hitShapes.size() == 2, "[mm-blocks-stay]");
    CHECK(kind.hitShapes[0].kind == C::HitShapeDefinition::Kind::Box);
    CHECK_MESSAGE(Small().characters.Player().monster == nullptr, "[mm-player]");
}

TEST_CASE("world: monster models: what the file leaves out is taken, and falls back") {
    SmallMonster bare;
    bare.model = SmallMonster::Model(std::string(R"("fade_seconds": 0.1, )") + SmallMonster::kStand);
    bare.hits = SmallMonster::Hits("");
    const PW::GameContent content = Loaded(bare);
    const C::CharacterDefinition& kind = Walker(content);
    REQUIRE(kind.monster != nullptr);
    REQUIRE(kind.monster->shapes.size() == 2);
    CHECK_MESSAGE(kind.monster->shapes[0].kind == C::HitShapeDefinition::Kind::Box, "[mm-no-shapes]");
    // Whatever it does, it stands.
    const Pose stands = At(kind, {.step = 100});
    CHECK_MESSAGE(Apart(kind, stands, At(kind, {.step = 100, .round = 0.3F, .walking = 1.0F, .act = C::PoseMoment::Act{kSwipe, 70}, .hurt = 95, .died = 100})) < kSame, "[mm-fallback]");
    CHECK_MESSAGE(Apart(kind, stands, At(kind, {.step = 164, .died = 100})) < kSame, "[mm-no-fall] it stops as it stood");
    // Without feet the walk has no stride; the clip is taken all the same.
    SmallMonster legless;
    legless.model.replace(legless.model.find(R"("feet": ["FootL", "FootR"], )"), std::string_view(R"("feet": ["FootL", "FootR"], )").size(), "");
    const PW::GameContent floats = Loaded(legless);
    CHECK(Walker(floats).monster->model->walk.has_value());
    CHECK_MESSAGE(!Walker(floats).monster->model->stride.has_value(), "[mm-no-feet]");
    // Without a walk nothing asks for its feet.
    SmallMonster still;
    still.model = SmallMonster::Model(std::string(R"("fade_seconds": 0.1, "feet": ["FootL", "Paw"], )") + SmallMonster::kStand);
    std::string error;
    CHECK_MESSAGE(Load(still, error).has_value(), "[mm-feet-no-walk] " << error);
    // Without a hit in its clip an attack has it from its beginning at its own speed, and holds its end.
    SmallMonster unmarked;
    unmarked.events = SmallMonster::Events(R"({"seconds": 0.2, "event": "whoosh"})");
    const PW::GameContent plain = Loaded(unmarked);
    const C::CharacterDefinition& other = Walker(plain);
    const std::uint32_t swipe = other.monster->model->attacks[0].clip;
    CHECK(!other.monster->model->attacks[0].strike.has_value());
    CHECK_MESSAGE(Apart(other, At(other, {.step = 132, .act = C::PoseMoment::Act{kSwipe, 100}}), Clip(other, swipe, 0.5F)) < kSame, "[mm-unmarked]");
    CHECK_MESSAGE(Apart(other, At(other, {.step = 170, .act = C::PoseMoment::Act{kSwipe, 100}}), Clip(other, swipe, 1.0F)) < kSame, "[mm-unmarked-end]");
}

TEST_CASE("world: monster models: what does not fit is refused, by the file and the member") {
    struct Wrong final {
        std::string what;
        std::function<void(SmallMonster&)> make;
        std::vector<std::string> said;
    };
    const auto swap = [](std::string& text, const std::string& from, const std::string& to) {
        REQUIRE_MESSAGE(text.find(from) != std::string::npos, from);
        text.replace(text.find(from), from.size(), to);
    };
    const std::string file = "monster_models/walker.json";
    const auto clips = [](const std::function<void(std::vector<SmallClip>&)>& change, const float size = 1.0F) {
        auto all = SmallClips();
        change(all);
        return SmallFbx(SmallBones(), all, false, size);
    };
    const std::vector<Wrong> wrongs{
        {"another version", [&](SmallMonster& m) { swap(m.model, R"("version": 1)", R"("version": 2)"); }, {file, "version"}},
        {"no stand", [&](SmallMonster& m) { m.model = SmallMonster::Model(R"("fade_seconds": 0.1)"); }, {file, "stand"}},
        {"an unknown member", [&](SmallMonster& m) { swap(m.model, R"("fade_seconds")", R"("scale": 2, "fade_seconds")"); }, {file, "scale"}},
        {"no such model", [&](SmallMonster& m) { swap(m.model, R"("model": "test.walker")", R"("model": "test.runner")"); }, {file, "test.runner"}},
        {"no such clip", [&](SmallMonster& m) { swap(m.model, R"("clip": "hurt")", R"("clip": "ouch")"); }, {file, "hurt: ", "ouch"}},
        {"a bone the clips lack",
         [&](SmallMonster& m) {
             auto bones = SmallBones();
             bones.erase(bones.begin() + 2);
             m.clips = SmallFbx(bones, SmallClips(), false);
         },
         {file, "stand: ", "Head"}},
        {"a skeleton of another size", [&](SmallMonster& m) { m.clips = clips([](auto&) {}, 0.5F); }, {file, "stand: ", "2 times"}},
        {"a skeleton as high to the hips, of a longer neck",
         [&](SmallMonster& m) {
             auto bones = SmallBones();
             bones[2].at.y = 0.4F;
             m.clips = SmallFbx(bones, SmallClips(), false);
         },
         {file, "stand: ", "its bone 'Head'"}},
        {"a model that is scaled", [&](SmallMonster& m) { swap(m.body, R"(P: "Lcl Translation")", R"(P: "Lcl Scaling", "Lcl Scaling", "", "A",2,2,2 P: "Lcl Translation")"); }, {file, "model: ", "scale 2"}},
        {"a model without bones", [&](SmallMonster& m) { m.body = SmallFbx(SmallBones(), {}, false); }, {file, "model: ", "no bone"}},
        {"a walk that goes away",
         [&](SmallMonster& m) { m.clips = clips([](auto& all) { all[1].tracks.push_back({"Hips", false, {{0, {0, 1, 0}}, {1, {0, 1, 0.02F}}}}); }); },
         {file, "walk: ", "ends"}},
        {"one foot", [&](SmallMonster& m) { swap(m.model, R"(["FootL", "FootR"])", R"(["FootL"])"); }, {file, "feet"}},
        {"one foot twice", [&](SmallMonster& m) { swap(m.model, R"(["FootL", "FootR"])", R"(["FootL", "FootL"])"); }, {file, "feet: ", "FootL"}},
        {"a foot that is no bone", [&](SmallMonster& m) { swap(m.model, R"(["FootL", "FootR"])", R"(["FootL", "Paw"])"); }, {file, "feet: ", "Paw"}},
        {"a walk that stands", [&](SmallMonster& m) { swap(m.model, R"("clip": "walk")", R"("clip": "idle")"); }, {file, "walk: ", "do not tread"}},
        {"no such events", [&](SmallMonster& m) { swap(m.model, "test.walker.events", "test.walker.marks"); }, {file, "events: ", "test.walker.marks"}},
        {"events that are no JSON", [&](SmallMonster& m) { m.events = "hit"; }, {file, "events: test.walker.events: ", "JSON"}},
        {"events that are no JSON, and no attack",
         [&](SmallMonster& m) {
             m.model = SmallMonster::Model(std::string(R"("fade_seconds": 0.1, "events": "test.walker.events", )") + SmallMonster::kStand);
             m.events = "hit";
         },
         {file, "events: test.walker.events: ", "JSON"}},
        // Told of the events, not of the attack that asked for them.
        {"an event without its second", [&](SmallMonster& m) { swap(m.events, R"("seconds": 0.6, )", ""); }, {file + std::string(": events: test.walker.events: "), "seconds"}},
        {"events without a version", [&](SmallMonster& m) { swap(m.events, R"("version": 2, )", ""); }, {file, "events: test.walker.events: ", "version"}},
        {"two hits", [&](SmallMonster& m) { m.events = SmallMonster::Events(R"({"seconds": 0.6, "event": "hit"}, {"seconds": 0.7, "event": "hit"})"); }, {file, "attacks[0]", "more than one hit"}},
        {"a hit at the beginning", [&](SmallMonster& m) { m.events = SmallMonster::Events(R"({"seconds": 0, "event": "hit"})"); }, {file, "attacks[0]", "not between"}},
        {"a hit at the end", [&](SmallMonster& m) { m.events = SmallMonster::Events(R"({"seconds": 1, "event": "hit"})"); }, {file, "attacks[0]", "not between"}},
        {"an attack nobody has", [&](SmallMonster& m) { swap(m.model, R"("attack": "swipe")", R"("attack": "swpie")"); }, {file, "attacks[0]", "swpie"}},
        {"an attack twice",
         [&](SmallMonster& m) { swap(m.model, R"("attacks": [)", R"("attacks": [{"attack": "swipe", "model": "test.walker.clips", "clip": "hurt"}, )"); },
         {file, "attacks", "two are named 'swipe'"}},
        {"a model twice", [&](SmallMonster& m) { m.listed = R"("walker.json", "walker.json")"; }, {"monster_models", "walker.json"}},
        {"a list that is none", [&](SmallMonster& m) { m.listed = "7"; }, {"monster_models/monster_models.json"}},
        {"a list of a file that is not there", [&](SmallMonster& m) { m.listed = R"("walker.json", "runner.json")"; }, {"monster_models/runner.json"}},
        {"a model that is not listed", [&](SmallMonster& m) { m.character = SmallMonster::Character(R"("model": "runner", )"); }, {"characters/walker", "model", "runner"}},
        {"both models", [&](SmallMonster& m) { swap(m.character, R"("model": "walker", )", R"("model": "walker", "model_asset_id": "test.walker", )"); }, {"characters/walker", "model"}},
        {"a part that is moved",
         [&](SmallMonster& m) {
             swap(m.character, R"({"name": "stamp", "damage": 1, "reach_metres": 1, "arc_degrees": 90, "windup_seconds": 0.5, "recovery_seconds": 0.5, "cooldown_seconds": 2})",
                  R"({"name": "stamp", "shape": "circle", "aim": "target", "damage": 1, "reach_metres": 1, "radius_metres": 1, "height_metres": 1, "windup_seconds": 0.5,
                      "recovery_seconds": 0.5, "cooldown_seconds": 2, "moves": [{"part": "hand", "landing": 1, "offset": [0, 0, 0], "above_metres": 1, "drop_seconds": 0.1, "return_seconds": 0.1}]})");
         },
         {"characters/walker", "stamp", "moves a part"}},
        {"a part that is exposed", [&](SmallMonster& m) { swap(m.character, R"("cooldown_seconds": 2})", R"("cooldown_seconds": 2, "exposes": {"part": "hand", "seconds": 0.2}})"); }, {"characters/walker", "stamp", "exposes a part"}},
        {"a solid part", [&](SmallMonster& m) { swap(m.character, R"("remains_seconds")", R"("solid_part": "body", "remains_seconds")"); }, {"characters/walker", "solid_part"}},
        {"a shape of no bone", [&](SmallMonster& m) { swap(m.hits, R"("bone": "Hand")", R"("bone": "Claw")"); }, {"characters/walker", "Claw"}},
        {"a box on the model",
         [&](SmallMonster& m) { swap(m.hits, R"({"part": "hand", "kind": "sphere", "bone": "Hand", "offset": [0, 0, 0.05], "radius": 0.1})", R"({"part": "hand", "kind": "box", "offset": [0, 1, 0], "half": [0.1, 0.1, 0.1]})"); },
         {"characters/walker", "model_shapes", "box"}},
        {"a shape of no part", [&](SmallMonster& m) { swap(m.hits, R"("part": "hand", "kind": "sphere")", R"("part": "tail", "kind": "sphere")"); }, {"characters/walker", "no part 'tail'"}},
        {"a part with no shape", [&](SmallMonster& m) { swap(m.hits, R"("part": "hand", "kind": "sphere")", R"("part": "body", "kind": "sphere")"); }, {"characters/walker", "model_shapes", "hand"}},
    };
    for (const Wrong& wrong : wrongs) {
        CAPTURE(wrong.what);
        SmallMonster monster;
        wrong.make(monster);
        std::string error;
        CHECK_FALSE_MESSAGE(Load(monster, error).has_value(), "[mm-refused]");
        for (const std::string& said : wrong.said) CHECK_MESSAGE(error.find(said) != std::string::npos, "[mm-refused-said] " << said << " in: " << error);
    }
    std::string error;
    SmallMonster again;
    again.listed = R"("walker.json", "again.json")";
    CHECK_FALSE_MESSAGE(Load(again, error, [&](const ContentFolder& folder) { folder.Write("monster_models/again.json", again.model); }).has_value(), "[mm-refused-id]");
    CHECK_MESSAGE(error.find("monster_models/again.json: another monster model has the id 'walker'") != std::string::npos, "[mm-refused-id] " << error);
    // The players' character has its own.
    const auto change = [](const std::string& path, const std::string& from, const std::string& to) {
        return [=](const ContentFolder& folder) {
            std::string text = ContentFolder::ReadText(folder.root / path);
            REQUIRE(text.find(from) != std::string::npos);
            folder.Write(path, text.replace(text.find(from), from.size(), to));
        };
    };
    CHECK_FALSE_MESSAGE(Load({}, error, change("characters/player/character.json", R"("model_asset_id")", R"("model": "walker", "model_asset_id")")).has_value(), "[mm-refused-player]");
    CHECK_MESSAGE(error.find("players' character") != std::string::npos, error);
    CHECK_FALSE_MESSAGE(Load({}, error, change("characters/player/hitbox.json", R"("shapes")", R"("model_shapes": [{"part": "head", "kind": "sphere", "offset": [0, 1, 0], "radius": 1}], "shapes")")).has_value(),
                        "[mm-refused-player]");
    CHECK_MESSAGE(error.find("model_shapes") != std::string::npos, error);
    // A file no character names yet is read, and its attacks held against nothing.
    SmallMonster unused;
    unused.character = SmallMonster::Character("");
    unused.hits = SmallMonster::Hits("");
    swap(unused.model, R"("attack": "swipe")", R"("attack": "anything")");
    CHECK_MESSAGE(Load(unused, error).has_value(), "[mm-unused] " << error);
    swap(unused.model, R"("clip": "hurt")", R"("clip": "ouch")");
    CHECK_FALSE_MESSAGE(Load(unused, error).has_value(), "[mm-unused-read]");
}

TEST_CASE("world: monster models: the check without playing says what is wrong of one, and of which") {
    const ContentFolder folder;
    const SmallMonster small;
    small.Write(folder);
    const auto check = [&](const std::string& path, const std::string& text) { return PW::CheckGameContent(folder.root.string(), PW::SceneKinds(), {{path, text}}); };
    const std::string path = "monster_models/walker.json";
    const PW::ContentRead right = check(path, small.model);
    CHECK_MESSAGE(right.problems.empty(), "[mm-check]");
    CHECK_MESSAGE(right.checked == std::vector<std::string>{path}, "[mm-check]");
    // A second one is only its data: the list and its file.
    SmallMonster second;
    second.model.replace(second.model.find(R"("walker")"), 8, R"("strider")");
    folder.Write("monster_models/strider.json", second.model);
    CHECK_MESSAGE(check("monster_models/monster_models.json", R"({"version": 1, "monster_models": ["walker.json", "strider.json"]})").content.has_value(), "[mm-check-second]");
    // The first of the two names a clip that is not there: what the second names was not looked at, and nothing says it was.
    folder.Write("monster_models/monster_models.json", R"({"version": 1, "monster_models": ["walker.json", "strider.json"]})");
    std::string broken = small.model;
    broken.replace(broken.find(R"("clip": "hurt")"), std::string_view(R"("clip": "hurt")").size(), R"("clip": "ouch")");
    folder.Write(path, broken);
    const PW::ContentRead behind = check("monster_models/strider.json", second.model);
    CHECK_MESSAGE(behind.checked.empty(), "[mm-check-unread]");
    REQUIRE_MESSAGE(behind.unread.size() == 1, "[mm-check-unread]");
    CHECK_MESSAGE(behind.unread[0].path == "monster_models/strider.json", "[mm-check-unread]");
    CHECK_MESSAGE(behind.unread[0].because == path, "[mm-check-unread] " << behind.unread[0].because);
    small.Write(folder);
    // One that does not read, and one that reads and names a clip that is not there.
    for (const auto& [from, to, member] : {std::tuple{R"("fade_seconds": 0.1)", R"("fade_seconds": 0)", "fade_seconds"}, {R"("clip": "hurt")", R"("clip": "ouch")", "hurt"}}) {
        std::string text = small.model;
        text.replace(text.find(from), std::string_view(from).size(), to);
        const PW::ContentRead wrong = check(path, text);
        REQUIRE_MESSAGE(wrong.problems.size() == 1, "[mm-check-wrong] " << member);
        CHECK_MESSAGE(wrong.problems[0].path == path, "[mm-check-wrong] " << wrong.problems[0].path);
        CHECK_MESSAGE(wrong.problems[0].what.member == member, "[mm-check-wrong] " << wrong.problems[0].what.member);
    }
}

TEST_CASE("world: monster models: a monster on a model is put in no spawn yet") {
    std::string error;
    const auto spawned = Load({}, error, [](const ContentFolder& folder) {
        folder.Write("spawns/walker.json", R"({"version": 3, "id": "walker", "character": "walker"})");
        folder.Write("spawns/spawns.json", R"({"version": 1, "spawns": ["walker.json"]})");
    });
    CHECK_FALSE_MESSAGE(spawned.has_value(), "[mm-no-spawn]");
    CHECK_MESSAGE(error.find("spawns/walker.json") != std::string::npos, error);
    CHECK_MESSAGE(error.find("has a model") != std::string::npos, "[mm-no-spawn] " << error);
}

TEST_CASE("world: monster models: private clips are not asked for where they are not") {
    SmallMonster hidden;
    hidden.model.insert(hidden.model.find(R"("fade_seconds")"), R"("private": true, )");
    hidden.clips = "not a model";
    std::string error;
    const auto without = Load(hidden, error);
    REQUIRE_MESSAGE(without.has_value(), "[mm-private-none] " << error);
    const C::CharacterDefinition& kind = Walker(*without);
    CHECK_MESSAGE(kind.monster == nullptr, "[mm-private-none] it is blocks");
    CHECK(kind.model == "walker");
    SmallMonster blocks;
    blocks.character = SmallMonster::Character("");
    CHECK_MESSAGE(without->characterDigest == Loaded(blocks).characterDigest, "[mm-private-digest] as one that names no model");
    const auto pack = [](const ContentFolder& folder) { folder.Write("private_assets.json", R"({"version": 1, "code": "3f9a1c27"})"); };
    CHECK_FALSE_MESSAGE(Load(hidden, error, pack).has_value(), "[mm-private-read]");
    hidden.clips = SmallMonster{}.clips;
    const auto with = Load(hidden, error, pack);
    REQUIRE_MESSAGE(with.has_value(), error);
    CHECK_MESSAGE(Walker(*with).monster != nullptr, "[mm-private-with]");
    CHECK_MESSAGE(with->characterDigest != without->characterDigest, "[mm-private-digest]");
}

TEST_CASE("world: monster models: an attack's clip strikes as the attack does, whatever the attack's times") {
    for (const std::string windup : {"0.75", "0.05", "2"}) {
        CAPTURE(windup);
        SmallMonster monster;
        const std::string was = R"("windup_seconds": 0.75)";
        monster.character.replace(monster.character.find(was), was.size(), R"("windup_seconds": )" + windup);
        const PW::GameContent content = Loaded(monster);
        const C::CharacterDefinition& kind = Walker(content);
        const C::MonsterModel::Attack& attack = kind.monster->model->attacks[0];
        const sim::AttackSteps steps = sim::StepsOf(kind.attacks[kSwipe], kStep);
        const C::PoseMoment under{.step = 0, .round = 0.4F, .walking = 0.7F};
        const auto pose = [&](const double step, const bool acts = true) {
            C::PoseMoment moment = under;
            moment.step = 1000 + step;
            if (acts) moment.act = C::PoseMoment::Act{kSwipe, 1000};
            return At(kind, moment);
        };
        CHECK_MESSAGE(Apart(kind, pose(static_cast<double>(steps.strike)), Clip(kind, attack.clip, *attack.strike)) < kSame, "[mm-attack-strikes]");
        CHECK_MESSAGE(Apart(kind, pose(0), pose(0, false)) < kSame, "[mm-attack-begins] from what is under it");
        CHECK_MESSAGE(Apart(kind, pose(static_cast<double>(steps.over)), pose(static_cast<double>(steps.over), false)) < kSame, "[mm-attack-ends] in what is under it");
        CHECK_MESSAGE(Apart(kind, pose(static_cast<double>(steps.over) - 0.01), pose(static_cast<double>(steps.over) - 0.01, false)) < 0.01F, "[mm-attack-ends] without a jump");
        CHECK_MESSAGE(Apart(kind, pose(-1), pose(-1, false)) < kSame, "[mm-not-begun]");
        // Half of the way to the strike is half of the clip's: the clip is played at one speed.
        if (windup == "0.75") {
            CHECK_MESSAGE(Apart(kind, pose(static_cast<double>(steps.strike) / 2), Clip(kind, attack.clip, *attack.strike / 2)) < kSame, "[mm-attack-speed]");
            const double middle = static_cast<double>(steps.strike + steps.over) / 2;
            CHECK_MESSAGE(Apart(kind, pose(middle), Clip(kind, attack.clip, (*attack.strike + 1.0F) / 2)) < kSame, "[mm-attack-speed]");
        }
    }
}

TEST_CASE("world: monster models: whatever begins or ends, no bone jumps from one step to the next") {
    const C::CharacterDefinition& kind = Walker(Small());
    const sim::AttackSteps steps = sim::StepsOf(kind.attacks[kSwipe], kStep);
    // The hand, 0.8 m from its shoulder: 80 degrees in the 0.75 s of the windup and in the fade of 0.1 s.
    constexpr float kMost = 0.25F;
    struct Course final {
        std::string what;
        std::function<C::PoseMoment(std::uint64_t)> at;
    };
    const auto walks = [](const std::uint64_t step) {
        return C::PoseMoment{.step = static_cast<double>(step), .round = static_cast<float>(std::fmod(static_cast<double>(step) * 0.01, 1.0)), .walking = 0.8F};
    };
    const std::vector<Course> courses{
        {"one attack behind another",
         [&](const std::uint64_t step) {
             auto moment = walks(step);
             moment.act = C::PoseMoment::Act{kSwipe, step < 20 + steps.over ? 20 : 20 + steps.over};
             return moment;
         }},
        {"hurt, then attacks",
         [&](const std::uint64_t step) {
             auto moment = walks(step);
             moment.hurt = 20;
             moment.act = C::PoseMoment::Act{kSwipe, 28};
             return moment;
         }},
        {"dies as it attacks",
         [&](const std::uint64_t step) {
             auto moment = walks(std::min<std::uint64_t>(step, 50));
             moment.step = static_cast<double>(step);
             moment.act = C::PoseMoment::Act{kSwipe, 20};
             moment.died = 50;
             return moment;
         }},
    };
    for (const Course& course : courses) {
        CAPTURE(course.what);
        float most = 0.0F;
        for (std::uint64_t step = 1; step < 260; ++step) most = std::max(most, Apart(kind, At(kind, course.at(step - 1)), At(kind, course.at(step))));
        CHECK_MESSAGE(most < kMost, "[mm-no-jump] " << most);
        CHECK(most > 0.0F);
    }
}

TEST_CASE("world: monster models: it is hurt for its clip, and falls from where it died to the fall's end") {
    const C::CharacterDefinition& kind = Walker(Small());
    const C::MonsterModel& model = *kind.monster->model;
    const auto hurt = [&](const double step, const bool is = true) { return At(kind, {.step = step, .hurt = is ? std::optional<std::uint64_t>(100) : std::nullopt}); };
    CHECK_MESSAGE(Apart(kind, hurt(100), hurt(100, false)) < kSame, "[mm-hurt-begins]");
    // At 0.2 of its 0.4 s it is over the rest.
    CHECK_MESSAGE(Apart(kind, hurt(112.8), Clip(kind, *model.hurt, 0.2F)) < kSame, "[mm-hurt]");
    CHECK_MESSAGE(Apart(kind, hurt(125.59), hurt(125.59, false)) < 0.001F, "[mm-hurt-ends]");
    CHECK_MESSAGE(Apart(kind, hurt(130), hurt(130, false)) < kSame, "[mm-hurt-ends]");
    const C::PoseMoment dying{.step = 100, .round = 0.3F, .walking = 1.0F, .act = C::PoseMoment::Act{kSwipe, 60}};
    C::PoseMoment dead = dying;
    dead.died = 100;
    CHECK_MESSAGE(Apart(kind, At(kind, dead), At(kind, dying)) < kSame, "[mm-dies] as it was");
    dead.step = 100 + 0.05 / kStepSeconds;
    Pose half = At(kind, dying);
    Model::Blend(half, Clip(kind, *model.fall, 0.05F), 0.5F, half);
    CHECK_MESSAGE(Apart(kind, At(kind, dead), half) < kSame, "[mm-falls] half of the fade");
    dead.step = 1000;
    CHECK_MESSAGE(Apart(kind, At(kind, dead), Clip(kind, *model.fall, 1.0F)) < kSame, "[mm-lies]");
    dead.step = 99;
    CHECK_MESSAGE(Apart(kind, At(kind, dead), At(kind, [&] { auto alive = dying; alive.step = 99; return alive; }())) < kSame, "[mm-not-dead-yet]");
}

TEST_CASE("world: monster models: it stands and walks by what it is told, and two of them do not breathe as one") {
    const C::CharacterDefinition& kind = Walker(Small());
    const C::MonsterModel& model = *kind.monster->model;
    CHECK_MESSAGE(Apart(kind, At(kind, {.step = 64}), Clip(kind, model.stand, 1.0F)) < kSame, "[mm-stands]");
    CHECK_MESSAGE(Apart(kind, At(kind, {.step = 64 + 128}), Clip(kind, model.stand, 1.0F)) < kSame, "[mm-stands] round again");
    CHECK_MESSAGE(Apart(kind, At(kind, {.step = 64.5}), Clip(kind, model.stand, 1.0078125F)) < kSame, "[mm-between-steps]");
    CHECK_MESSAGE(Apart(kind, At(kind, {.step = 0, .number = 1}), At(kind, {.step = 0})) > 0.01F, "[mm-apart]");
    // Days in, a step still moves it as at first.
    CHECK_MESSAGE(Apart(kind, At(kind, {.step = 128.0 * 1'000'000 + 64}), Clip(kind, model.stand, 1.0F)) < kSame, "[mm-late]");
    CHECK_MESSAGE(Apart(kind, At(kind, {.step = 7, .round = 0.25F, .walking = 1.0F}), Clip(kind, *model.walk, 0.25F)) < kSame, "[mm-walks]");
    Pose half = At(kind, {.step = 7});
    Model::Blend(half, Clip(kind, *model.walk, 0.25F), 0.5F, half);
    CHECK_MESSAGE(Apart(kind, At(kind, {.step = 7, .round = 0.25F, .walking = 0.5F}), half) < kSame, "[mm-walks-half]");
    // The poser is a place to write: what was in it does not show.
    C::MonsterPoser poser;
    C::PoseMoment moment{.step = 90, .stepNanoseconds = kStep, .act = C::PoseMoment::Act{kSwipe, 70}};
    static_cast<void>(C::PoseMonster(kind, moment, poser));
    moment = {.step = 64, .stepNanoseconds = kStep};
    CHECK_MESSAGE(Apart(kind, C::PoseMonster(kind, moment, poser), Clip(kind, model.stand, 1.0F)) < kSame, "[mm-poser]");
}

TEST_CASE("world: monster models: the stride is what goes by under the feet, whichever way it walks") {
    CHECK_MESSAGE(*Walker(Small()).monster->model->stride == doctest::Approx(1.0F).epsilon(0.001), "[mm-stride]");
    // To a side and backwards; and from a file whose bones are in another order than the model's.
    for (const Math::Vec3 to : {Math::Vec3{1, 0, 0}, Math::Vec3{0, 0, -1}}) {
        SmallMonster monster;
        auto clips = SmallClips();
        clips[1] = SmallWalk("walk", to);
        monster.clips = SmallFbx(SmallBones(), clips, false);
        CHECK_MESSAGE(*Walker(Loaded(monster)).monster->model->stride == doctest::Approx(1.0F).epsilon(0.001), "[mm-stride-way]");
    }
    SmallMonster turned;
    turned.clips = SmallFbx(SmallBones(), SmallClips(), false, 1.0F, true);
    const PW::GameContent content = Loaded(turned);
    CHECK_MESSAGE(*Walker(content).monster->model->stride == doctest::Approx(1.0F).epsilon(0.001), "[mm-stride-order]");
    CHECK_MESSAGE(Apart(Walker(content), Clip(Walker(content), 1, 0.7F), Clip(Walker(Small()), 1, 0.7F)) < kSame, "[mm-order]");
}

TEST_CASE("world: monster models: the shipped walk and jog go as fast as their feet tread") {
    const C::CharacterRig& rig = *ShippedContent()->characters.Player().rig;
    const std::vector<std::uint32_t> feet{*rig.body->FindNode("ball_l"), *rig.body->FindNode("ball_r")};
    for (const auto& [name, speed] : {std::pair{std::string("Walk_Loop"), 0.98F}, {std::string("Jog_Fwd_Loop"), 6.0F}}) {
        CAPTURE(name);
        const auto clip = std::ranges::find_if(rig.clips, [&](const Model::AnimationClip& one) { return one.name.ends_with(name); });
        REQUIRE(clip != rig.clips.end());
        std::string error;
        const auto stride = C::StrideMetres(rig.body->nodes, *clip, feet, error);
        REQUIRE_MESSAGE(stride.has_value(), error);
        CHECK_MESSAGE(*stride / clip->duration == doctest::Approx(speed).epsilon(0.01), "[mm-stride-shipped]");
    }
    std::string error;
    const std::vector<std::uint32_t> none{static_cast<std::uint32_t>(rig.body->nodes.size())};
    CHECK_FALSE_MESSAGE(C::StrideMetres(rig.body->nodes, rig.clips.front(), none, error).has_value(), "[mm-stride-foot]");
}

TEST_CASE("world: monster models: what is around it holds its shapes in every pose and every mix of them") {
    // An elbow that turns either way: half of the way between the two the arm is straight, longer than in either.
    SmallMonster monster;
    auto clips = SmallClips();
    const auto bend = [](const std::string& name, const float degrees) {
        return SmallClip{name, {{"Fore", true, {{0, {0, degrees, 0}}, {0.5, {0, degrees, 0}}, {1, {0, degrees, 0}}}}}};
    };
    clips[2] = bend("hurt", 100);
    clips[3] = bend("swipe", -100);
    monster.clips = SmallFbx(SmallBones(), clips, false);
    monster.events = SmallMonster::Events("");
    const PW::GameContent bent = Loaded(monster);
    // Its hips, the bone that moves above all the others, pushed back and down in one of its clips: as it stands, walks, is
    // hurt and attacks.
    const auto pushedIn = [](const std::size_t clip) {
        SmallMonster shoved;
        const std::string feet = R"("feet": ["FootL", "FootR"], )";
        shoved.model.replace(shoved.model.find(feet), feet.size(), "");
        auto all = SmallClips();
        std::erase_if(all[clip].tracks, [](const SmallTrack& track) { return track.bone == "Hips" && !track.turns; });
        all[clip].tracks.push_back({"Hips", false, {{0, {0, 1, 0}}, {0.5, {0, 0.7F, -0.3F}}, {1, {0, 1, 0}}}});
        shoved.clips = SmallFbx(SmallBones(), all, false);
        return Loaded(shoved);
    };
    const std::array<PW::GameContent, 4> pushed{pushedIn(0), pushedIn(1), pushedIn(2), pushedIn(3)};
    // Hurt by the clip it also falls by: 0.8 m away, and down to 0.2.
    SmallMonster fallen;
    fallen.model.replace(fallen.model.find(R"("clip": "hurt")"), std::string_view(R"("clip": "hurt")").size(), R"("clip": "fall")");
    const PW::GameContent knocked = Loaded(fallen);
    struct Case final {
        const PW::GameContent& content;
        // Where its hips go: the farthest from its axis, and the lowest.
        float away, lowest;
    };
    for (const Case& one : {Case{Small(), 0.0F, 0.95F}, {bent, 0.0F, 0.95F}, {pushed[0], 0.3F, 0.7F}, {pushed[1], 0.3F, 0.7F}, {pushed[2], 0.3F, 0.7F},
                            {pushed[3], 0.3F, 0.7F}, {knocked, 0.8F, 0.2F}}) {
        const C::CharacterDefinition* const kind = &Walker(one.content);
        const C::MonsterRig& rig = *kind->monster;
        // The dead stop no shot.
        const auto dead = [&model = *rig.model](const std::uint32_t clip) { return clip == model.fall && model.hurt != model.fall; };
        const C::UprightCapsule around = rig.enclosing;
        // How far out of it the most of a ball is; under 0: inside.
        const auto out = [&](const Math::Vec3& middle, const float radius) {
            const float along = std::clamp(middle.y, around.bottom, around.top);
            return std::hypot(middle.x, middle.y - along, middle.z) + radius - around.radius;
        };
        float most = -around.radius;
        const auto hold = [&](const Pose& pose) {
            std::vector<Math::Matrix4> nodes;
            C::ModelSpace(*rig.model, pose, nodes);
            for (const C::HitShapeDefinition& shape : rig.shapes) {
                most = std::max(most, out(Math::TransformPoint(nodes[shape.bones->from], shape.offset), shape.radius));
                if (shape.kind == C::HitShapeDefinition::Kind::Capsule) most = std::max(most, out(Math::TransformPoint(nodes[shape.bones->to], shape.offsetTo), shape.radius));
            }
        };
        for (std::uint32_t a = 0; a < rig.model->clips.size(); ++a) {
            for (std::uint32_t b = 0; b < rig.model->clips.size(); ++b) {
                if (dead(a) || dead(b)) continue;
                for (const float at : {0.0F, 0.33F, 0.6F, 1.0F}) {
                    for (const float share : {0.0F, 0.25F, 0.5F, 0.75F}) {
                        Pose mix = Clip(*kind, a, at);
                        Model::Blend(mix, Clip(*kind, b, at), share, mix);
                        hold(mix);
                    }
                }
            }
        }
        CHECK_MESSAGE(most <= 0.0F, "[mm-around] out by " << most);
        // And is no larger than it says: where the hips go, every bone from there to the hand, the ball on it, and 2 cm.
        CHECK_MESSAGE(around.radius == doctest::Approx(one.away + (0.5F + 0.2F + 0.4F + 0.4F) + (0.05F + 0.1F) + 0.02F).epsilon(0.0001), "[mm-around-close] " << around.radius);
        CHECK_MESSAGE(around.bottom == doctest::Approx(one.lowest).epsilon(0.001), "[mm-around-moves] " << around.bottom);
        CHECK(around.top == doctest::Approx(1.0F).epsilon(0.001));
    }
    // Without shapes for the model, those of the blocks, which no pose moves.
    SmallMonster boxes;
    boxes.hits = SmallMonster::Hits("");
    const PW::GameContent content = Loaded(boxes);
    CHECK_MESSAGE(Walker(content).monster->enclosing.radius == Walker(content).enclosing->radius, "[mm-around-boxes]");
    // A shape of no bone hangs on the monster: no pose moves it.
    SmallMonster hung;
    hung.hits = SmallMonster::Hits(R"("model_shapes": [{"part": "body", "kind": "sphere", "offset": [0, 3, 0], "radius": 0.2},
        {"part": "hand", "kind": "sphere", "offset": [2, 1, 0], "radius": 0.1}], )");
    const PW::GameContent holds = Loaded(hung);
    const C::UprightCapsule around = Walker(holds).monster->enclosing;
    CHECK_MESSAGE(around.radius == doctest::Approx(2.12F), "[mm-around-hung] " << around.radius);
    CHECK_MESSAGE(around.bottom == doctest::Approx(1.0F), "[mm-around-hung] " << around.bottom);
    CHECK_MESSAGE(around.top == doctest::Approx(3.0F), "[mm-around-hung] " << around.top);
}

TEST_CASE("world: monster models: another model, clip, move or shape is another digest; what is worked out from them is not in it") {
    const auto digest = [](const std::function<void(SmallMonster&)>& change) {
        SmallMonster monster;
        change(monster);
        return Loaded(monster).characterDigest;
    };
    const auto swap = [](std::string SmallMonster::*file, const std::string& from, const std::string& to) {
        return [=](SmallMonster& monster) {
            std::string& text = monster.*file;
            REQUIRE_MESSAGE(text.find(from) != std::string::npos, from);
            text.replace(text.find(from), from.size(), to);
        };
    };
    const auto base = Small().characterDigest;
    CHECK(digest([](auto&) {}) == base);
    const auto clips = [](const std::function<void(std::vector<SmallClip>&)>& change) {
        return [=](SmallMonster& monster) {
            auto all = SmallClips();
            change(all);
            monster.clips = SmallFbx(SmallBones(), all, false);
        };
    };
    const std::map<std::string, std::function<void(SmallMonster&)>> others{
        {"no model", [](SmallMonster& m) { m.character = SmallMonster::Character(""); }},
        {"a bone elsewhere",
         [](SmallMonster& m) {
             auto bones = SmallBones();
             bones[8].at.z = -0.31F;
             m.body = SmallFbx(bones, {}, true);
             m.clips = SmallFbx(bones, SmallClips(), false);
         }},
        {"a key elsewhere", clips([](auto& all) { all[3].tracks[0].keys[1].value.y = 81; })},
        {"stand", swap(&SmallMonster::model, R"("clip": "idle")", R"("clip": "fall")")},
        {"walk", swap(&SmallMonster::model, R"("walk": {"model": "test.walker.clips", "clip": "walk"},)", "")},
        {"hurt", swap(&SmallMonster::model, R"("clip": "hurt")", R"("clip": "fall")")},
        {"fall", swap(&SmallMonster::model, R"("clip": "fall")", R"("clip": "hurt")")},
        {"attacks", swap(&SmallMonster::model, R"("attack": "swipe")", R"("attack": "stamp")")},
        {"an attack's clip", swap(&SmallMonster::model, R"("clip": "swipe")", R"("clip": "fall")")},
        {"feet", swap(&SmallMonster::model, R"(["FootL", "FootR"])", R"(["FootR", "FootL"])")},
        {"fade_seconds", swap(&SmallMonster::model, R"("fade_seconds": 0.1)", R"("fade_seconds": 0.11)")},
        {"the hit", swap(&SmallMonster::events, R"("seconds": 0.6)", R"("seconds": 0.61)")},
        {"a shape's bone", swap(&SmallMonster::hits, R"("to": "Head")", R"("to": "Chest")")},
        {"a shape's size", swap(&SmallMonster::hits, R"("radius": 0.1)", R"("radius": 0.11)")},
    };
    std::map<std::string, decltype(base)> digests;
    for (const auto& [what, change] : others) {
        const auto changed = digest(change);
        CHECK_MESSAGE(changed != base, "[mm-digest] " << what);
        digests.emplace(what, changed);
    }
    // Each move is in it for itself: two that differ in it alone, and have the same clips.
    const std::string walks = R"("walk": {"model": "test.walker.clips", "clip": "walk"},)", hurts = R"("hurt": {"model": "test.walker.clips", "clip": "hurt"},)",
                      falls = R"("fall": {"model": "test.walker.clips", "clip": "fall"},)", feet = R"("feet": ["FootL", "FootR"],)";
    const auto idles = [](std::string move) { return move.replace(move.find(R"("clip": ")"), std::string::npos, R"("clip": "idle"},)"); };
    for (const std::string& move : {walks, hurts, falls}) {
        const auto with = [&](const std::string& to) {
            return digest([&](SmallMonster& monster) {
                swap(&SmallMonster::model, feet, "")(monster);
                swap(&SmallMonster::model, move, to)(monster);
            });
        };
        CHECK_MESSAGE(with("") != with(idles(move)), "[mm-digest-move] " << move);
    }
    CHECK_MESSAGE(digest(swap(&SmallMonster::model, R"("clip": "swipe")", R"("clip": "idle")")) != digest(swap(&SmallMonster::model, R"("clip": "swipe")", R"("clip": "fall")")),
                  "[mm-digest-move] an attack's");
    CHECK_MESSAGE(digest(swap(&SmallMonster::events, "whoosh", "swoosh")) == base, "[mm-digest-same] an event the play does not read");
    // The stride and what is around it are the machine's own.
    PW::GameContent content = Small();
    for (C::CharacterDefinition& kind : content.characters.kinds) {
        if (!kind.monster) continue;
        C::MonsterModel model = *kind.monster->model;
        model.stride = 7.0F;
        C::MonsterRig rig = *kind.monster;
        rig.model = std::make_shared<const C::MonsterModel>(std::move(model));
        rig.enclosing.radius += 1.0F;
        kind.monster = std::make_shared<const C::MonsterRig>(std::move(rig));
    }
    CHECK_MESSAGE(PW::CharacterDigest(content.characters) == base, "[mm-digest-worked-out]");
}
