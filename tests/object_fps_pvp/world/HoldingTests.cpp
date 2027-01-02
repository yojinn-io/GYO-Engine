// How the third person holds what is in its hand (tp-holding declaration 3, 5; animation-profile declaration M4): each
// weapon's hold, a value of the character's profile's equipment, picks the profile's rules for it; a weapon's own rules
// join for it alone; and the pose the profile makes of a hold (character::ResolveBody, PoseBody), its lowered pose and
// its shot clips.
#include <doctest/doctest.h>

#include "PoseCases.hpp"
#include "WorldTestSupport.hpp"

#include "object_fps_pvp/character/CharacterRig.hpp"
#include "object_fps_pvp/world/ContentHash.hpp"

#include "engine/animation/Resolve.hpp"
#include "engine/asset/LoadContext.hpp"
#include "engine/model/Animation.hpp"
#include "engine/model/FbxLoader.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <random>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <vector>

using namespace object_fps_pvp::test;
namespace sim = object_fps_pvp::sim;
namespace C = object_fps_pvp::character;
namespace Model = GYO::Engine::Model;
namespace Anim = GYO::Engine::Animation;

namespace {

// The pose of a moment standing still: every node's local transform, the model-space matrices and the hit shapes.
struct Pose {
    std::vector<Model::LocalTransform> local;
    std::vector<Math::Matrix4> modelSpace;
    std::vector<C::HitShape> shapes;
};
Pose Compose(const C::CharacterRig& rig, const sim::AnimationInput& input) {
    C::BodyPoser poser = C::MakeBodyPoser(rig);
    Anim::LayerFades fades;
    C::ResolveBody(rig, sim::Locomotion{}, input, fades, poser);
    Pose pose;
    C::PoseBody(rig, poser, pose.modelSpace);
    pose.local = poser.local;
    pose.shapes = ShapesOn(pose.modelSpace);
    return pose;
}
// Holding a weapon (sim::AnimationInput::holding: 0 none, w + 1 weapon w) at 10 s, of a life that began lifeSeconds before (0: the idle at its first frame).
sim::AnimationInput Holding(const std::uint32_t holding, const double lifeSeconds = 0.0) {
    sim::AnimationInput input;
    input.seconds = 10.0;
    input.lifeSeconds = 10.0 - lifeSeconds;
    input.holding = holding;
    return input;
}
// Lowered by amount (0 to 1) as a weapon is taken out.
sim::AnimationInput Lowered(sim::AnimationInput input, const double amount) {
    input.drawStart = input.seconds - (1.0 - amount);
    input.drawEnd = input.drawStart.value() + 1.0;
    return input;
}
// A shot or a reload halfway through.
sim::AnimationInput Shooting(const C::CharacterRig& rig, sim::AnimationInput input) {
    input.shotSeconds = input.seconds - 0.5 * rig.rules.shotSecondsByHolding[input.holding];
    return input;
}
sim::AnimationInput Reloading(sim::AnimationInput input) {
    input.reloadStart = input.seconds - 0.5;
    input.reloadEnd = input.seconds + 0.5;
    return input;
}
// A node's weight in the profile's upper body mask.
float UpperWeight(const C::CharacterRig& rig, const std::size_t node) {
    const auto mask = std::find(rig.profile.masks.begin(), rig.profile.masks.end(), "UpperBody");
    REQUIRE(mask != rig.profile.masks.end());
    return rig.binding.masks[static_cast<std::size_t>(mask - rig.profile.masks.begin())][node];
}
// The rule a layer of the profile picks for an input (empty: none).
std::string RuleOf(const C::CharacterRig& rig, const sim::AnimationInput& input, const std::string_view layer) {
    C::BodyPoser poser = C::MakeBodyPoser(rig);
    Anim::LayerFades fades;
    C::ResolveBody(rig, sim::Locomotion{}, input, fades, poser);
    const Anim::PlaybackPlan& plan = poser.plan;
    for (std::size_t l = 0; l < rig.profile.layers.size(); ++l) {
        if (rig.profile.layers[l].name != layer) continue;
        return plan.layers[l].rule == Anim::kNone ? std::string{} : rig.profile.rules[plan.layers[l].rule].id;
    }
    FAIL("no layer " << layer);
    return {};
}
bool SameTransform(const Model::LocalTransform& a, const Model::LocalTransform& b) {
    return a.translation.x == b.translation.x && a.translation.y == b.translation.y && a.translation.z == b.translation.z &&
           a.rotation.x == b.rotation.x && a.rotation.y == b.rotation.y && a.rotation.z == b.rotation.z && a.rotation.w == b.rotation.w &&
           a.scale.x == b.scale.x && a.scale.y == b.scale.y && a.scale.z == b.scale.z;
}

// A copy of the player's character's files (and the models they name) under a temporary root, the only character there.
struct CharacterFolder {
    std::filesystem::path root;
    CharacterFolder() {
        std::random_device random;
        root = std::filesystem::temp_directory_path() / ("gyo_pvp_character_" + std::to_string(random()));
        const std::filesystem::path shipped(PVP_CONTENT_ROOT);
        for (const char* file : {"asset_catalog.json", "characters/player/character.json", "characters/player/presentation.json",
                                 "characters/player/hitbox.json", "characters/player/animation_profile.json",
                                 "characters/player/bone_masks.json", "characters/player/models/Player_V20.fbx",
                                 "characters/player/animations/boxing_guard.fbx", "animations/ual_mannequin/UAL1_Standard.fbx"}) {
            std::filesystem::create_directories((root / file).parent_path());
            std::filesystem::copy_file(shipped / file, root / file);
        }
        std::ofstream(root / "characters/characters.json", std::ios::binary) << R"({"version": 2, "player": "player", "characters": ["player/character.json"]})";
    }
    // A file of the folder replaced by another.
    void Put(const std::string& path, const std::filesystem::path& from) const {
        std::filesystem::copy_file(from, root / path, std::filesystem::copy_options::overwrite_existing);
    }
    // A text of characters/player/animation_profile.json replaced.
    void Profile(const std::string& from, const std::string& to) const { Replace("characters/player/animation_profile.json", from, to); }
    // A text of a file of the folder replaced.
    void Replace(const std::string& path, const std::string& from, const std::string& to) const {
        const std::filesystem::path file = root / path;
        std::string text;
        {
            std::ifstream in(file, std::ios::binary);
            text.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
        }
        const std::size_t at = text.find(from);
        REQUIRE(at != std::string::npos);
        text.replace(at, from.size(), to);
        std::ofstream(file, std::ios::binary | std::ios::trunc) << text;
    }
    // An animation rules document under the catalog id given (the text of the document).
    void Rules(const std::string& id, const std::string& document) const {
        const std::string path = "characters/player/" + id + ".rules.json";
        std::ofstream(root / path, std::ios::binary) << document;
        const std::filesystem::path catalog = root / "asset_catalog.json";
        std::string text;
        {
            std::ifstream in(catalog, std::ios::binary);
            text.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
        }
        const std::string list = "\"assets\": [";
        const std::size_t at = text.find(list);
        REQUIRE(at != std::string::npos);
        text.insert(at + list.size(), R"({"id": ")" + id + R"(", "type": "animation_rules", "path": ")" + path + R"("},)");
        std::ofstream(catalog, std::ios::binary | std::ios::trunc) << text;
    }
    ~CharacterFolder() {
        std::error_code ignored;
        std::filesystem::remove_all(root, ignored);
    }
    CharacterFolder(const CharacterFolder&) = delete;
    CharacterFolder& operator=(const CharacterFolder&) = delete;
};

// A weapon held as given (none: no third_person), with a magazine; each its own path.
sim::WeaponDefinition Weapon(std::optional<sim::ThirdPersonHold> hold, const std::string& path = "test/weapon.json") {
    sim::WeaponDefinition weapon;
    weapon.path = path;
    weapon.rules.hideSeconds = 0.4;
    weapon.rules.drawSeconds = 0.6;
    weapon.rules.magazine = sim::MagazineRules{12, 1.5, "nail"};
    weapon.thirdPerson = std::move(hold);
    return weapon;
}
sim::ThirdPersonHold Hold(const std::string& hold, std::optional<double> shotSeconds = std::nullopt) {
    return sim::ThirdPersonHold{hold, std::nullopt, shotSeconds};
}
// The players' model of the content under a root, as the game loads it with a weapon table.
std::optional<C::CharacterRig> LoadPlayerRig(const std::string& root, const std::vector<sim::WeaponDefinition>& weapons, std::string& error) {
    const auto characters = C::LoadCharacters(root, weapons, error);
    if (!characters) return std::nullopt;
    return *characters->Player().rig;
}
// The name of the value a dimension of the profile takes for each holding.
std::vector<std::string> ValueNames(const C::CharacterRig& rig, const C::ProfileSlots::Dimension& dimension) {
    std::vector<std::string> names;
    for (const Anim::ValueId value : dimension.values) {
        names.push_back(rig.profile.dimensions[static_cast<std::size_t>(dimension.id)].values[static_cast<std::size_t>(value)]);
    }
    return names;
}
// Whether a moment's pose is the same as with its shot and reload taken away: the action plays the idle's motion.
bool IdleLike(const C::CharacterRig& rig, const sim::AnimationInput& acting) {
    sim::AnimationInput still = acting;
    still.shotSeconds.reset();
    still.reloadStart.reset();
    still.reloadEnd.reset();
    const Pose done = Compose(rig, acting);
    const Pose idle = Compose(rig, still);
    for (std::size_t i = 0; i < idle.local.size(); ++i) {
        if (!SameTransform(done.local[i], idle.local[i])) return false;
    }
    return true;
}

} // namespace

TEST_CASE("world: the shipped weapons hold as their files say; no weapon in hand holds none; one pool, each clip once (pvp-hold)") {
    const PW::GameContent& content = *ContentAsShipped();
    const C::CharacterRig& rig = *content.characters.Player().rig;
    // By holding: no weapon, then the weapon table's order; each as its file's third_person says.
    std::vector<std::string> holds{"none"};
    std::vector<std::string> own{"none"};
    std::vector<double> spans{rig.rules.shotSeconds};
    for (const sim::WeaponDefinition& weapon : content.weapons) {
        const sim::ThirdPersonHold held = weapon.thirdPerson.value_or(sim::ThirdPersonHold{.hold = "none", .rules = {}, .shotSeconds = {}});
        holds.push_back(held.hold);
        own.push_back(held.rules ? weapon.path : "none");
        spans.push_back(held.shotSeconds.value_or(rig.rules.shotSeconds));
    }
    CHECK_MESSAGE(ValueNames(rig, rig.slots.equipment) == holds, "[pvp-equipment-shipped] each weapon's hold");
    CHECK_MESSAGE(ValueNames(rig, rig.slots.weapon) == own, "[pvp-equipment-shipped] the weapons with rules of their own");
    // One pool for the character and every weapon: each clip once, each one the profile plays.
    const std::set<Anim::ClipName> played(rig.profile.clips.begin(), rig.profile.clips.end());
    CHECK_MESSAGE(played.size() == rig.profile.clips.size(), "[tp-pool-shared] none twice");
    CHECK_MESSAGE(rig.clips.size() == played.size(), "[tp-pool-shared] every pool clip is the profile's");
    CHECK_MESSAGE(rig.rules.shotSecondsByHolding == spans, "[tp-shot-seconds] each weapon's own, the presentation's without one");
}

TEST_CASE("world: the hold in hand poses the upper body; the lowered pose and a shot without a clip; the legs stay the gait's") {
    const C::CharacterRig& rig = *ShippedContent()->characters.Player().rig;
    const Pose own = Compose(rig, Holding(0));
    const Pose nailer = Compose(rig, Holding(1));
    // The head of the guard and of the pistol aim: more than 1 cm apart (the hold is used).
    INFO("head apart " << Math::Length(own.shapes[0].a - nailer.shapes[0].a));
    CHECK_MESSAGE(Math::Length(own.shapes[0].a - nailer.shapes[0].a) > 0.01F, "[tp-compose-set] the set in hand poses the head");
    // Lowered all the way: each upper node is the lowered pose's first frame plus the idle's motion (none at 0 s), the
    // first of them, which hangs on the legs' hips, facing in the body as it does there; the lower body as when not lowered.
    const Pose down = Compose(rig, Lowered(Holding(1), 1.0));
    std::vector<Model::LocalTransform> first(rig.body->nodes.size());
    const auto loweredRule = Anim::FindRule(rig.profile, "lowered.default");
    REQUIRE(loweredRule.has_value());
    const Model::AnimationClip& loweredClip = rig.clips[rig.binding.clips[rig.profile.rules[*loweredRule].source.clips.front()]];
    Model::SampleClip(rig.body->nodes, loweredClip, 0.0F, Model::Wrap::Clamp, first);
    const std::vector<Math::Quaternion> facing = TurnsInBody(rig.body->nodes, down.local), firstFacing = TurnsInBody(rig.body->nodes, first);
    for (std::size_t i = 0; i < down.local.size(); ++i) {
        CAPTURE(i);
        const std::uint32_t parent = rig.body->nodes[i].parent;
        const bool begins = parent != Model::kNoParent && UpperWeight(rig, i) != UpperWeight(rig, parent);
        if (UpperWeight(rig, i) != 0.0F) {
            CHECK_MESSAGE(Math::Length(down.local[i].translation - first[i].translation) < 1e-5F, "[tp-compose-lowered] the lowered pose");
            const float same = begins ? Math::Dot(facing[i], firstFacing[i]) : Math::Dot(down.local[i].rotation, first[i].rotation);
            CHECK_MESSAGE(std::abs(same) > 1.0F - 1e-5F, "[tp-compose-lowered] the lowered pose");
        } else {
            CHECK_MESSAGE(SameTransform(down.local[i], nailer.local[i]), "[tp-compose-lowered-legs] the legs do not lower");
        }
    }
    INFO("head lowered " << Math::Length(down.shapes[0].a - nailer.shapes[0].a) << ", chest " << Math::Length(down.shapes[1].a - nailer.shapes[1].a));
    CHECK_MESSAGE(Math::Length(down.shapes[0].a - nailer.shapes[0].a) > 0.01F, "[tp-compose-lowered] the head lowers");
    // Lowered halfway: between the two.
    const Pose half = Compose(rig, Lowered(Holding(1), 0.5));
    const float full = Math::Length(down.shapes[0].a - nailer.shapes[0].a);
    CHECK_MESSAGE(Math::Length(half.shapes[0].a - nailer.shapes[0].a) > 1e-3F, "[tp-compose-lowered-half] not the steady pose");
    CHECK_MESSAGE(Math::Length(half.shapes[0].a - down.shapes[0].a) > 1e-3F, "[tp-compose-lowered-half] not the lowered pose");
    CHECK_MESSAGE(Math::Length(half.shapes[0].a - nailer.shapes[0].a) < full, "[tp-compose-lowered-half] between the two");
    // A hit while lowered: the hit's motion adds to the lowered pose (both a second into the life: a hit of this life).
    const sim::AnimationInput halfLater = Lowered(Holding(1, 1.0), 0.5);
    sim::AnimationInput hit = halfLater;
    hit.hitSeconds = hit.seconds - 0.5 * rig.rules.hitSeconds;
    hit.hitPart = PartNamed("body");
    CHECK_MESSAGE(Math::Length(Compose(rig, hit).shapes[0].a - Compose(rig, halfLater).shapes[0].a) > 1e-3F,
                  "[tp-compose-lowered-hit] the hit still plays");
    // A shot with no weapon in hand (equipment none: a weapon just dropped) plays the idle's motion.
    const Pose unarmed = Compose(rig, Shooting(rig, Holding(0, 1.0)));
    const Pose ownLater = Compose(rig, Holding(0, 1.0));
    for (std::size_t i = 0; i < ownLater.local.size(); ++i) CHECK_MESSAGE(SameTransform(unarmed.local[i], ownLater.local[i]), "[tp-compose-no-shot]");
}

TEST_CASE("world: a shot plays the hold's shot clip the shot names, modulo their count; what a hold has no rule for is the character's") {
    // A copy of the shipped character whose pistol shoots two clips: its shoot and its reload.
    C::CharacterRig rig = *ShippedContent()->characters.Player().rig;
    const auto shootRule = Anim::FindRule(rig.profile, "action.pistol_shoot");
    const auto reloadRule = Anim::FindRule(rig.profile, "action.pistol_reload");
    REQUIRE(shootRule.has_value());
    REQUIRE(reloadRule.has_value());
    auto& shoot = rig.profile.rules[*shootRule].source.clips;
    REQUIRE(shoot.size() == 1U);
    shoot.push_back(rig.profile.rules[*reloadRule].source.clips.front());
    sim::AnimationInput actions = Shooting(rig, Holding(1, 1.0));
    const auto played = [&](const std::uint32_t pick) {
        actions.shotClip = pick;
        C::BodyPoser poser = C::MakeBodyPoser(rig);
        Anim::LayerFades fades;
        return C::ResolveBody(rig, sim::Locomotion{}, actions, fades, poser).layers.back().Entries().back().samples[0].clip;
    };
    const auto head = [&](const std::uint32_t pick) {
        actions.shotClip = pick;
        return Compose(rig, actions).shapes[0].a;
    };
    CHECK_MESSAGE(played(0) == shoot[0], "[tp-shot-clip] 0: the first");
    CHECK_MESSAGE(played(1) == shoot[1], "[tp-shot-clip] 1: the second");
    CHECK_MESSAGE(played(2) == shoot[0], "[tp-shot-clip] 2: the first again");
    CHECK_MESSAGE(Math::Length(head(0) - head(1)) > 1e-3F, "[tp-shot-clip] the pose follows the pick");
    CHECK(Math::Length(head(0) - head(2)) == 0.0F);
    // The pistol has no hit of its own: the character's.
    sim::AnimationInput hit = Holding(1, 1.0);
    hit.hitSeconds = hit.seconds - 0.1;
    hit.hitPart = PartNamed("body");
    CHECK_MESSAGE(RuleOf(rig, hit, "action") == "action.hit_body", "[tp-role-fallback]");
    CHECK_MESSAGE(RuleOf(rig, Shooting(rig, Holding(0, 1.0)), "action") == "action.idle", "[tp-role-fallback] no weapon does not shoot");
}

TEST_CASE("world: a weapon's hold is an equipment of the profile; without third_person it holds none; its shot span (pvp-hold)") {
    const std::string root(PVP_CONTENT_ROOT);
    std::string error;
    CHECK_FALSE_MESSAGE(LoadPlayerRig(root, {Weapon(Hold("bow"))}, error).has_value(), "[pvp-equipment-unknown]");
    CHECK_MESSAGE(error.find("weapons/test/weapon.json: third_person hold 'bow' is no equipment of animation_profile.json") != std::string::npos,
                  "[pvp-equipment-unknown] names the weapon and the hold: " << error);
    const auto rig = LoadPlayerRig(
        root, {Weapon(std::nullopt, "test/none.json"), Weapon(Hold("pistol", 0.5), "test/pistol.json"), Weapon(Hold("unarmed"), "test/fists.json")},
        error);
    REQUIRE_MESSAGE(rig.has_value(), error);
    CHECK_MESSAGE(ValueNames(*rig, rig->slots.equipment) == (std::vector<std::string>{"none", "none", "pistol", "unarmed"}),
                  "[pvp-equipment-none] a weapon without third_person holds none");
    CHECK_MESSAGE(rig->rules.shotSecondsByHolding == (std::vector<double>{rig->rules.shotSeconds, rig->rules.shotSeconds, 0.5, rig->rules.shotSeconds}),
                  "[tp-shot-seconds] a weapon's own, else the presentation's");
    CHECK_MESSAGE(IdleLike(*rig, Shooting(*rig, Holding(1, 1.0))), "[pvp-equipment-none] its shot plays the idle's motion");
    CHECK_MESSAGE(IdleLike(*rig, Reloading(Holding(3, 1.0))), "[pvp-equipment-unarmed] the bare hands do not reload");
    CHECK_MESSAGE(!IdleLike(*rig, Shooting(*rig, Holding(2, 1.0))), "[pvp-equipment-pistol] the pistol's shot plays");
    CHECK_MESSAGE(!IdleLike(*rig, Shooting(*rig, Holding(3, 1.0))), "[pvp-equipment-unarmed] a punch plays");
}

TEST_CASE("world: a weapon of a new hold plays rules of its own or the profile's, from data alone (scene 8, pvp-hold)") {
    CharacterFolder folder;
    // The bow's own rules: its aim, and its shot; the hit and the rest stay the character's.
    folder.Rules("test.bow_rules", R"({"schema": "gyo.animation_rules", "version": 1, "rules": [
        {"id": "aim", "layer": "aim", "when": {},
         "source": {"clip": {"library": "object_fps_pvp.model.animation.ual1_mannequin", "clip": "Armature|Idle_Loop"}, "time": {"mode": "still", "at": 0}}},
        {"id": "action.shoot", "layer": "action", "when": {"firing": "yes"}, "priority": 10, "reference": {"same_clip_at": 0},
         "source": {"clip": {"library": "object_fps_pvp.model.animation.ual1_mannequin", "clip": "Armature|Hit_Chest"}, "time": {"mode": "progress", "clock": "shot"}}}]})");
    std::string error;
    auto bow = sim::ParseWeapon(R"({"version": 3,
        "rules": {"shot_damage": 10, "maximum_shot_damage": 20, "shot_range": 30, "noise_metres": 5, "cooldown_seconds": 0.5, "hide_seconds": 0.2,
                  "draw_seconds": 0.2, "automatic": false},
        "third_person": {"hold": "bow", "rules": "test.bow_rules"},
        "viewmodel": "viewmodel/bow.json"})",
                                error);
    REQUIRE_MESSAGE(bow.has_value(), error);
    bow->path = "test/bow.json";
    const auto rig = LoadPlayerRig(folder.root.string(),
                                         {*bow, Weapon(Hold("pistol"), "test/pistol.json"), Weapon(Hold("bow"), "test/plain_bow.json")}, error);
    REQUIRE_MESSAGE(rig.has_value(), "[pvp-equipment-own-rules] " << error);
    CHECK_MESSAGE(ValueNames(*rig, rig->slots.equipment) == (std::vector<std::string>{"none", "bow", "pistol", "bow"}),
                  "[pvp-equipment-own-rules] the bow's rules add its hold");
    CHECK_MESSAGE(ValueNames(*rig, rig->slots.weapon) == (std::vector<std::string>{"none", "test/bow.json", "none", "none"}),
                  "[pvp-equipment-own-rules]");
    CHECK_MESSAGE(RuleOf(*rig, Holding(1), "aim") == "test/bow.json/aim", "[pvp-equipment-own-rules] its own aim");
    CHECK_MESSAGE(RuleOf(*rig, Shooting(*rig, Holding(1, 1.0)), "action") == "test/bow.json/action.shoot", "[pvp-equipment-own-rules] its own shot");
    CHECK_MESSAGE(RuleOf(*rig, Holding(1), "base") == "base.idle", "[pvp-equipment-own-rules] what it has no rule for: the character's");
    sim::AnimationInput hit = Holding(1, 1.0);
    hit.hitSeconds = hit.seconds - 0.1;
    hit.hitPart = PartNamed("body");
    CHECK(RuleOf(*rig, hit, "action") == "action.hit_body");
    // Its rules are its alone: the pistol and no weapon play as before.
    CHECK_MESSAGE(RuleOf(*rig, Holding(2), "aim") == "aim.pistol", "[pvp-equipment-own-rules] another weapon's rules untouched");
    CHECK_MESSAGE(RuleOf(*rig, Holding(3), "aim") == "aim.default", "[pvp-equipment-own-rules] another weapon of its hold: not its rules");
    CHECK(RuleOf(*rig, Holding(0), "aim") == "aim.default");
    // A weapon of a hold the profile has rules for, with rules of its own: its own over the hold's, the hold's for the
    // rest; another weapon of that hold plays the hold's.
    const auto ownPistol = LoadPlayerRig(
        folder.root.string(),
        {Weapon(sim::ThirdPersonHold{"pistol", "test.bow_rules", std::nullopt}, "test/own_pistol.json"), Weapon(Hold("pistol"), "test/pistol.json")},
        error);
    REQUIRE_MESSAGE(ownPistol.has_value(), "[pvp-equipment-own-over-hold] " << error);
    CHECK_MESSAGE(RuleOf(*ownPistol, Holding(1), "aim") == "test/own_pistol.json/aim", "[pvp-equipment-own-over-hold] its own aim");
    CHECK_MESSAGE(RuleOf(*ownPistol, Shooting(*ownPistol, Holding(1, 1.0)), "action") == "test/own_pistol.json/action.shoot",
                  "[pvp-equipment-own-over-hold] its own shot");
    CHECK_MESSAGE(RuleOf(*ownPistol, Reloading(Holding(1, 1.0)), "action") == "action.pistol_reload",
                  "[pvp-equipment-own-over-hold] the hold's reload");
    CHECK_MESSAGE(RuleOf(*ownPistol, Holding(2), "aim") == "aim.pistol", "[pvp-equipment-own-over-hold] the other pistol's aim");
    CHECK_MESSAGE(RuleOf(*ownPistol, Shooting(*ownPistol, Holding(2, 1.0)), "action") == "action.pistol_shoot",
                  "[pvp-equipment-own-over-hold] the other pistol's shot");
    // A hold the profile itself gains, with no rules of the weapon's: the profile's defaults.
    CharacterFolder plain;
    plain.Profile(R"("pistol", "rifle"])", R"("pistol", "rifle", "bow"])");
    const auto known = LoadPlayerRig(plain.root.string(), {Weapon(Hold("bow"), "test/bow.json")}, error);
    REQUIRE_MESSAGE(known.has_value(), "[pvp-equipment-new-value] " << error);
    CHECK_MESSAGE(ValueNames(*known, known->slots.equipment) == (std::vector<std::string>{"none", "bow"}), "[pvp-equipment-new-value]");
    CHECK(RuleOf(*known, Holding(1), "aim") == "aim.default");
    // Its rules not in the catalog, or not a rules document: the load stops, naming the weapon.
    sim::WeaponDefinition missing = *bow;
    missing.thirdPerson->rules = "no.such.rules";
    CHECK_FALSE_MESSAGE(LoadPlayerRig(folder.root.string(), {missing}, error).has_value(), "[pvp-equipment-rules-refused]");
    CHECK_MESSAGE(error.find("weapons/test/bow.json: third_person rules 'no.such.rules': asset_catalog.json has no 'no.such.rules'") != std::string::npos,
                  "[pvp-equipment-rules-refused] " << error);
    folder.Rules("test.broken_rules", R"({"schema": "gyo.animation_profile", "version": 1, "rules": []})");
    sim::WeaponDefinition broken = *bow;
    broken.thirdPerson->rules = "test.broken_rules";
    CHECK_FALSE_MESSAGE(LoadPlayerRig(folder.root.string(), {broken}, error).has_value(), "[pvp-equipment-rules-refused]");
    CHECK_MESSAGE(error.find("weapons/test/bow.json: third_person rules 'test.broken_rules': BadVersion") != std::string::npos,
                  "[pvp-equipment-rules-refused] " << error);
    // A clip of a library the catalog does not name, though another library's clip of that name is in the pool already
    // (the presentation's walk): refused.
    folder.Rules("test.stray_rules", R"({"schema": "gyo.animation_rules", "version": 1, "rules": [
        {"id": "aim", "layer": "aim", "when": {},
         "source": {"clip": {"library": "no.such.model", "clip": "Armature|Walk_Loop"}, "time": {"mode": "still", "at": 0}}}]})");
    sim::WeaponDefinition stray = *bow;
    stray.thirdPerson->rules = "test.stray_rules";
    CHECK_FALSE_MESSAGE(LoadPlayerRig(folder.root.string(), {stray}, error).has_value(), "[tp-pool-key]");
    CHECK_MESSAGE((error.find("weapons/test/bow.json: third_person rules 'test.stray_rules': ") != std::string::npos &&
                   error.find("asset_catalog.json has no 'no.such.model'") != std::string::npos),
                  "[tp-pool-key] names the weapon and the library: " << error);
    // A clip its library does not have: refused, naming the weapon and the clip.
    folder.Rules("test.clipless_rules", R"({"schema": "gyo.animation_rules", "version": 1, "rules": [
        {"id": "aim", "layer": "aim", "when": {},
         "source": {"clip": {"library": "object_fps_pvp.model.animation.ual1_mannequin", "clip": "Armature|No_Such_Clip"}, "time": {"mode": "still", "at": 0}}}]})");
    sim::WeaponDefinition clipless = *bow;
    clipless.thirdPerson->rules = "test.clipless_rules";
    CHECK_FALSE_MESSAGE(LoadPlayerRig(folder.root.string(), {clipless}, error).has_value(), "[pvp-equipment-clip-unnamed]");
    CHECK_MESSAGE((error.find("weapons/test/bow.json: third_person rules 'test.clipless_rules': ") != std::string::npos &&
                   error.find("has no clip 'Armature|No_Such_Clip'") != std::string::npos),
                  "[pvp-equipment-clip-unnamed] names the weapon and the clip: " << error);
}

TEST_CASE("world: the presentation's gait clips set the cycle distances; one the models lack or another version stops the load") {
    std::string error;
    CharacterFolder plain;
    const auto shipped = LoadPlayerRig(plain.root.string(), {}, error);
    REQUIRE_MESSAGE(shipped.has_value(), error);
    // The walk's clip the jog's: the walk's cycle is the jog's clip at the walk's speed.
    CharacterFolder jogging;
    jogging.Replace("characters/player/presentation.json", "Armature|Walk_Loop", "Armature|Jog_Fwd_Loop");
    const auto walkAsJog = LoadPlayerRig(jogging.root.string(), {}, error);
    REQUIRE_MESSAGE(walkAsJog.has_value(), error);
    CHECK_MESSAGE(walkAsJog->rules.walkCycleDistance != doctest::Approx(shipped->rules.walkCycleDistance), "[pvp-presentation-gait-clip]");
    CHECK_MESSAGE(walkAsJog->rules.walkCycleDistance ==
                      doctest::Approx(shipped->rules.jogCycleDistance / shipped->rules.jogNativeSpeed * shipped->rules.walkNativeSpeed),
                  "[pvp-presentation-gait-clip] the clip's length at the walk's speed");
    CharacterFolder missing;
    missing.Replace("characters/player/presentation.json", "Armature|Walk_Loop", "Armature|No_Such_Walk");
    CHECK_FALSE_MESSAGE(LoadPlayerRig(missing.root.string(), {}, error).has_value(), "[pvp-presentation-gait-missing]");
    CHECK_MESSAGE((error.find("presentation.json: locomotion.walk: ") != std::string::npos &&
                   error.find("has no clip 'Armature|No_Such_Walk'") != std::string::npos),
                  "[pvp-presentation-gait-missing] " << error);
    CharacterFolder old;
    old.Replace("characters/player/presentation.json", R"("version": 3)", R"("version": 2)");
    CHECK_FALSE_MESSAGE(LoadPlayerRig(old.root.string(), {}, error).has_value(), "[pvp-presentation-version]");
    CHECK_MESSAGE(error.find("presentation.json: unsupported version") != std::string::npos, "[pvp-presentation-version] " << error);
}

TEST_CASE("world: the character digest does not follow a model in the catalog that nothing names") {
    std::string error;
    CharacterFolder plain;
    const auto before = C::LoadCharacters(plain.root.string(), {}, error);
    REQUIRE_MESSAGE(before.has_value(), error);
    CharacterFolder more;
    const std::filesystem::path catalog = more.root / "asset_catalog.json";
    std::string text;
    {
        std::ifstream in(catalog, std::ios::binary);
        text.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    }
    const std::string list = "\"assets\": [";
    const auto at = text.find(list);
    REQUIRE(at != std::string::npos);
    text.insert(at + list.size(), R"({"id": "test.unused", "type": "model", "path": "characters/player/animations/boxing_guard.fbx", "settings": {"meshes": false, "textures": false}},)");
    std::ofstream(catalog, std::ios::binary | std::ios::trunc) << text;
    const auto after = C::LoadCharacters(more.root.string(), {}, error);
    REQUIRE_MESSAGE(after.has_value(), error);
    CHECK_MESSAGE(PW::CharacterDigest(*after) == PW::CharacterDigest(*before), "[tp-digest-unused] a model nothing names");
}

TEST_CASE("world: a library of another skeleton stops the load, naming its file and a bone it does not move (scene 7, pvp-profile)") {
    std::string error;
    CharacterFolder folder;
    folder.Put("characters/player/animations/boxing_guard.fbx",
               std::filesystem::path(PVP_CONTENT_ROOT) / "weapons/nailer_v2/viewmodel/animations/Nailer_FPS_Idle.fbx");
    CHECK_FALSE_MESSAGE(LoadPlayerRig(folder.root.string(), {}, error).has_value(), "[pvp-profile-coverage]");
    CHECK_MESSAGE(error.find("IncompatibleSkeleton") != std::string::npos, "[pvp-profile-coverage] " << error);
    CHECK_MESSAGE(error.find("boxing_guard.fbx") != std::string::npos, "[pvp-profile-coverage] names the file: " << error);
    CHECK_MESSAGE(error.find("pelvis") != std::string::npos, "[pvp-profile-coverage] names a bone: " << error);
    CHECK_MESSAGE(error.find("Player_LowPoly") == std::string::npos, "[pvp-profile-coverage] not a node no skin moves: " << error);
}

TEST_CASE("world: a scaled model is refused, naming the node and how to export it") {
    std::string error;
    // As Blender exports by default: the objects a hundred times.
    CharacterFolder folder;
    folder.Put("characters/player/models/Player_V20.fbx", PVP_TEST_DATA_DIR "/../../common/model/contract/skinned_bar.fbx");
    CHECK_FALSE_MESSAGE(LoadPlayerRig(folder.root.string(), {}, error).has_value(), "[rs-scaled]");
    for (const char* told : {"Player_V20.fbx: ", "node \"Bar\" has scale 100, it must be 1", "4 nodes are scaled", "Apply Scalings \"FBX All\""}) {
        CHECK_MESSAGE(error.find(told) != std::string::npos, "[rs-scaled] " << error << " says " << told);
    }
    Model::ModelData model;
    model.nodes.resize(2);
    model.nodes[1].name = "hand";
    CHECK_FALSE_MESSAGE(C::ScaleRefusal(model).has_value(), "[rs-scaled] none");
    model.nodes[1].rest.scale = {1.0F, 0.5F, 1.00001F};
    CHECK_MESSAGE(C::ScaleRefusal(model).value_or("").find("node \"hand\" has scale 0.5,") != std::string::npos, "[rs-scaled] one axis of one node");
    model.nodes[1].rest.scale = {1.00001F, 1.0F, 1.0F};
    CHECK_FALSE_MESSAGE(C::ScaleRefusal(model).has_value(), "[rs-scaled] what an exporter rounds off");
    Model::AnimationClip& clip = model.clips.emplace_back();
    clip.name = "swell";
    clip.nodeCount = 2;
    Model::Track& track = clip.tracks.emplace_back();
    track.node = 1;
    track.scale.times = {0.0F, 1.0F};
    track.scale.values = {{1, 1, 1}, {1, 1, 1.2F}};
    CHECK_MESSAGE(C::ScaleRefusal(model).value_or("").find("the clip \"swell\" scales the node \"hand\" to 1.2,") != std::string::npos, "[rs-scaled-clip]");
}

// Every model of the shipped catalog, whichever are added.
TEST_CASE("world: no shipped model is scaled, and no shipped file makes up for one") {
    const std::filesystem::path shipped(PVP_SHIPPED_ROOT);
    std::size_t models = 0;
    for (const auto& entry : std::filesystem::recursive_directory_iterator(shipped)) {
        const std::string name = entry.path().filename().string();
        CAPTURE(name);
        if (entry.path().extension() == ".fbx") {
            std::ifstream in(entry.path(), std::ios::binary);
            const std::string raw((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
            Model::FbxSettings settings;
            settings.textures = false;
            settings.meshes = false;
            GYO::Engine::Asset::LoadContext context(GYO::Engine::Asset::AssetId("test.model"), name, raw.size());
            const auto model = Model::FbxLoader{}.Load(std::as_bytes(std::span(raw)), settings, context);
            REQUIRE(model.has_value());
            CHECK_MESSAGE(!C::ScaleRefusal(*model).has_value(), "[rs-shipped] " << C::ScaleRefusal(*model).value_or(""));
            ++models;
        }
        if (name == "character.json" || name == "presentation.json" || name.ends_with("_viewmodel.json")) {
            std::ifstream in(entry.path(), std::ios::binary);
            const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
            for (const char* old : {"\"scale\"", "\"translation_scale\"", "\"anchor_node\"", "\"sockets\"", "\"socket\"", "\"unanimated_nodes\"", "\"ignored_source_nodes\"", "\"muzzle\""}) {
                CHECK_MESSAGE(text.find(old) == std::string::npos, "[rs-shipped] " << old);
            }
        }
    }
    CHECK_MESSAGE(models > 0, "[rs-shipped]");
}

// A root on the ground, the hips and a hand off it, moved by a skin; between the hips and the hand a node with no vertex of
// its own; a hat no skin moves, and where the hand holds a weapon.
Model::ModelData SmallSkeleton(const float size, const std::string& hips) {
    Model::ModelData model;
    const auto node = [&model](std::string name, const std::uint32_t parent, const Math::Vec3& at) {
        Model::Node made;
        made.name = std::move(name);
        made.parent = parent;
        made.rest.translation = at;
        model.nodes.push_back(std::move(made));
    };
    node("root", Model::kNoParent, {0, 0.005F * size, 0});
    node(hips, 0, {0, 0.9F * size, 0});
    node("arm", 1, {0.2F * size, 0.4F * size, 0});
    node("hand", 2, {0.3F * size, 0, 0});
    node("hat", 1, {0, 5.0F, 0});
    node("weapon_r", 3, {0, 0.1F * size, 0});
    model.skins.emplace_back().joints = {0, 1, 3};
    return model;
}

TEST_CASE("world: how much larger a body is than its clips' skeleton is told from the two skeletons") {
    std::string error;
    const auto scale = [&error](const Model::ModelData& library, const Model::ModelData& body) -> std::optional<float> {
        const auto bound = C::BindLibrary(library, body, error);
        if (!bound) return std::nullopt;
        return bound->settings.translationScale;
    };
    const Model::ModelData clips = SmallSkeleton(1.0F, "mixamorig:Hips");
    CHECK_MESSAGE(scale(clips, clips) == std::optional<float>{1.0F}, "[rs-scale] the same skeleton");
    const auto twice = scale(clips, SmallSkeleton(2.0F, "mixamorig:Hips"));
    REQUIRE_MESSAGE(twice.has_value(), error);
    CHECK_MESSAGE(*twice == doctest::Approx(2.0F), "[rs-scale] the body over the clips, whatever the hips are called");
    // A rounding apart is the same; a bone moved is not.
    Model::ModelData rounded = clips;
    rounded.nodes[1].rest.translation.y += 0.00005F;
    CHECK_MESSAGE(scale(clips, rounded) == std::optional<float>{1.0F}, "[rs-scale] what an exporter rounds off");
    rounded.nodes[1].rest.translation.y += 0.09F;
    const auto taller = scale(clips, rounded);
    REQUIRE(taller.has_value());
    CHECK_MESSAGE(*taller == doctest::Approx(0.99505F / 0.905F), "[rs-scale] another proportion");
    // No bone off the ground in both: a body whose every bone is on it.
    Model::ModelData flat = SmallSkeleton(2.0F, "mixamorig:Hips");
    for (Model::Node& node : flat.nodes) node.rest.translation.y = 0.0F;
    CHECK_FALSE_MESSAGE(scale(clips, flat).has_value(), "[rs-scale-untold]");
    CHECK_MESSAGE(error.find("no bone off the ground") != std::string::npos, "[rs-scale-untold] " << error);
}

TEST_CASE("world: a clip file of a skeleton half as large moves the body as the file of its own size does") {
    std::string error;
    CharacterFolder same;
    const auto own = LoadPlayerRig(same.root.string(), {}, error);
    REQUIRE_MESSAGE(own.has_value(), error);
    // The file's unit, halved: every bone and every key half as far.
    const auto unit = [](const double centimetres) {
        static constexpr char kBefore[] = "UnitScaleFactorS\6\0\0\0doubleS\6\0\0\0NumberS\0\0\0\0D";
        std::string text(kBefore, sizeof kBefore - 1);
        text.append(reinterpret_cast<const char*>(&centimetres), sizeof centimetres);
        return text;
    };
    CharacterFolder half;
    half.Replace("characters/player/animations/boxing_guard.fbx", unit(100.0), unit(50.0));
    const auto small = LoadPlayerRig(half.root.string(), {}, error);
    REQUIRE_MESSAGE(small.has_value(), error);
    REQUIRE((!own->clips.empty() && small->clips.size() == own->clips.size()));
    float farthest = 0.0F;
    std::vector<Model::LocalTransform> local(own->body->nodes.size());
    std::vector<Math::Matrix4> a, b;
    for (std::size_t c = 0; c < own->clips.size(); ++c) {
        const float t = own->clips[c].duration * 0.5F;
        Model::SampleClip(own->body->nodes, own->clips[c], t, Model::Wrap::Clamp, local);
        C::ModelSpace(*own, local, a);
        Model::SampleClip(small->body->nodes, small->clips[c], t, Model::Wrap::Clamp, local);
        C::ModelSpace(*small, local, b);
        for (std::size_t n = 0; n < a.size(); ++n) {
            farthest = std::max(farthest, Math::Length(Math::TransformPoint(a[n], Math::Vec3{}) - Math::TransformPoint(b[n], Math::Vec3{})));
        }
    }
    CHECK_MESSAGE(farthest < 1e-3F, "[rs-scale-told] " << farthest);
}

TEST_CASE("world: a clip carries what the hand holds, and may leave still only what is no bone") {
    std::string error;
    const Model::ModelData body = SmallSkeleton(1.0F, "hips");
    // The library's own hold of the weapon: a node no skin moves.
    Model::ModelData library = body;
    library.skins.clear();
    Model::AnimationClip clip;
    clip.name = "aim";
    clip.duration = 1.0F;
    clip.nodeCount = static_cast<std::uint32_t>(library.nodes.size());
    Model::Track& hold = clip.tracks.emplace_back();
    hold.node = 5;
    hold.translation.times = {0.0F};
    hold.translation.values = {{0, 0.3F, 0}};
    const auto bound = C::BindLibrary(library, body, error);
    REQUIRE_MESSAGE(bound.has_value(), error);
    const auto carried = Model::Retarget(library.nodes, body.nodes, clip, bound->bindings, bound->settings);
    REQUIRE(carried.has_value());
    std::vector<Model::LocalTransform> local(body.nodes.size());
    Model::SampleClip(body.nodes, *carried, 0.5F, Model::Wrap::Clamp, local);
    CHECK_MESSAGE(local[5].translation.y == doctest::Approx(0.3F), "[rs-weapon-track] the clip's own hold reaches the body");
    // The hat and the hold may be missing from a library; a bone may not, though it moves no vertex itself.
    const auto without = [&](const std::string& name) {
        Model::ModelData other = library;
        for (Model::Node& node : other.nodes) {
            if (node.name == name) node.name = "another";
        }
        return C::BindLibrary(other, body, error).has_value();
    };
    CHECK_MESSAGE(without("hat"), "[rs-coverage] " << error);
    CHECK_MESSAGE(without("weapon_r"), "[rs-coverage] " << error);
    CHECK_FALSE_MESSAGE(without("hand"), "[rs-coverage] a bone of the skin");
    CHECK_FALSE_MESSAGE(without("arm"), "[rs-coverage-between] the hand would hang from a still arm");
    CHECK_MESSAGE(error.find("arm") != std::string::npos, "[rs-coverage-between] " << error);
}

TEST_CASE("world: a weapon hangs from the hand's own node where the pose has it") {
    std::string error;
    CharacterFolder folder;
    auto rig = LoadPlayerRig(folder.root.string(), {}, error);
    REQUIRE_MESSAGE(rig.has_value(), error);
    const auto node = rig->weaponNode;
    REQUIRE_MESSAGE(node.has_value(), "[rs-weapon-node]");
    const Model::ModelData* const body = rig->body.get();
    CHECK_MESSAGE(body->nodes[*node].name == "weapon_r", "[rs-weapon-node]");
    std::vector<Model::LocalTransform> local(body->nodes.size());
    Model::RestPose(body->nodes, local);
    std::vector<Math::Matrix4> pose;
    const auto weaponAt = [&] {
        C::ModelSpace(*rig, local, pose);
        const Math::Matrix4 world = C::WeaponToWorld(pose, {}, 0.0F, *node, C::GripMatrix(sim::WeaponGrip{}));
        return Math::TransformPoint(world, Math::Vec3{});
    };
    const Math::Vec3 before = weaponAt();
    // A clip of its own moves it in the hand.
    local[*node].translation.y += 0.2F;
    CHECK_MESSAGE(Math::Length(weaponAt() - before) == doctest::Approx(0.2F), "[rs-weapon-node-posed]");
}

TEST_CASE("world: a profile that declares what the game does not give stops the load, naming it (pvp-profile)") {
    std::string error;
    CharacterFolder folder;
    // A clock more: it would stay at 0, so the load stops.
    folder.Profile(R"("shot"],)", R"("shot", "extra"],)");
    CHECK_FALSE_MESSAGE(LoadPlayerRig(folder.root.string(), {}, error).has_value(), "[pvp-profile-slots]");
    CHECK_MESSAGE(error.find("clock 'extra' the game does not give") != std::string::npos, "[pvp-profile-slots] " << error);
}

TEST_CASE("world: a character whose parts and profile disagree on a name does not load") {
    std::string error;
    {
        // The head's hit misspelt: a hit on the head would play any part's.
        CharacterFolder folder;
        folder.Profile(R"("values": ["none", "any", "head"])", R"("values": ["none", "any", "haed"])");
        folder.Profile(R"("when": { "hit": "head" })", R"("when": { "hit": "haed" })");
        CHECK_FALSE_MESSAGE(LoadPlayerRig(folder.root.string(), {}, error).has_value(), "[lt-hit-value]");
        CHECK_MESSAGE(error.find("hit 'haed' the game does not give") != std::string::npos, "[lt-hit-value] " << error);
    }
    {
        // A part named as the profile names no hit: a hit on it would play nothing.
        CharacterFolder folder;
        folder.Replace("characters/player/character.json", R"({ "name": "leg", )", R"({ "name": "none", "permille": 1 }, { "name": "leg", )");
        folder.Replace("characters/player/hitbox.json", R"("shapes": [)", R"("shapes": [{"part": "none", "kind": "sphere", "offset": [0, 0, 0], "radius": 1}, )");
        CHECK_FALSE_MESSAGE(LoadPlayerRig(folder.root.string(), {}, error).has_value(), "[lt-hit-value]");
        CHECK_MESSAGE(error.find("a part is named 'none'") != std::string::npos, "[lt-hit-value] " << error);
    }
}
