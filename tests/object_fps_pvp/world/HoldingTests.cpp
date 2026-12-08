// How the third person holds what is in its hand (tp-holding declaration 3, 5): the clip sets the character reads --
// its own and one per weapon, over one pool --, what a set's table may and may not give, and the pose the animation
// profile makes of a set (character::ResolveBody, PoseBody), its lowered pose and its shot clips.
#include <doctest/doctest.h>

#include "WorldTestSupport.hpp"

#include "object_fps_pvp/character/CharacterRig.hpp"
#include "object_fps_pvp/world/ContentHash.hpp"

#include "engine/animation/Resolve.hpp"
#include "engine/model/Animation.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <random>
#include <set>
#include <string>
#include <string_view>
#include <vector>

using namespace object_fps_pvp::test;
namespace sim = object_fps_pvp::sim;
namespace C = object_fps_pvp::character;
namespace Model = GYO::Engine::Model;
namespace Anim = GYO::Engine::Animation;

namespace {

constexpr const char* kUal1 = "object_fps_pvp.model.animation.ual1_mannequin";

std::size_t At(const C::Clip role) { return static_cast<std::size_t>(role); }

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
    pose.shapes = C::PlaceHitShapes(rig, pose.modelSpace, {0, 0, 0}, 0.0F);
    return pose;
}
// Holding a set at 10 s, of a life that began lifeSeconds before (0: the idle at its first frame).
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
    input.shotSeconds = input.seconds - 0.5 * rig.rules.setShotSeconds[input.holding];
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
    const Anim::PlaybackPlan& plan = C::ResolveBody(rig, sim::Locomotion{}, input, fades, poser);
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

// A copy of the character's files (and the models they name) under a temporary root, its animation set as given.
struct CharacterFolder {
    std::filesystem::path root;
    explicit CharacterFolder(const std::string& animationSet) {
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
        std::ofstream(root / "characters/player/animations.animset.json", std::ios::binary) << animationSet;
    }
    // character.json's animation_binding.unanimated_nodes replaced (the text of the member's value).
    void Unanimated(const std::string& nodes) const {
        const std::filesystem::path file = root / "characters/player/character.json";
        std::string text;
        {
            std::ifstream in(file, std::ios::binary);
            text.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
        }
        const std::size_t at = text.find("\"unanimated_nodes\":");
        REQUIRE(at != std::string::npos);
        text.replace(at, text.find(']', at) + 1 - at, "\"unanimated_nodes\": " + nodes);
        std::ofstream(file, std::ios::binary | std::ios::trunc) << text;
    }
    // A text of characters/player/animation_profile.json replaced.
    void Profile(const std::string& from, const std::string& to) const {
        const std::filesystem::path file = root / "characters/player/animation_profile.json";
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
    ~CharacterFolder() {
        std::error_code ignored;
        std::filesystem::remove_all(root, ignored);
    }
    CharacterFolder(const CharacterFolder&) = delete;
    CharacterFolder& operator=(const CharacterFolder&) = delete;
};

std::string ClipText(const std::string& clip, const std::string& model = kUal1) {
    return R"({"model_asset_id": ")" + model + R"(", "clip": "Armature|)" + clip + R"("})";
}
// An animation set of version 2 with the shipped roles but the ones dropped, and the ones added.
std::string SetText(const std::vector<std::string>& dropped, const std::vector<std::pair<std::string, std::string>>& added = {}) {
    const std::vector<std::pair<std::string, std::string>> shipped = {
        {"idle", ClipText("Idle_Loop")},           {"walk", ClipText("Walk_Loop")},         {"jog", ClipText("Jog_Fwd_Loop")},
        {"jump_start", ClipText("Jump_Start")},    {"jump_loop", ClipText("Jump_Loop")},    {"jump_land", ClipText("Jump_Land")},
        {"death", ClipText("Death01")},            {"aim_up", ClipText("Pistol_Aim_Up")},   {"aim_neutral", ClipText("Pistol_Aim_Neutral")},
        {"aim_down", ClipText("Pistol_Aim_Down")}, {"hit", ClipText("Hit_Chest")},          {"hit_head", ClipText("Hit_Head")},
        {"crouch_idle", ClipText("Crouch_Idle_Loop")}, {"crouch_move", ClipText("Crouch_Fwd_Loop")}, {"lowered", ClipText("Idle_Loop")}};
    std::string text = R"({"version": 2, "clips": {)";
    bool first = true;
    const auto add = [&](const std::string& role, const std::string& clip) {
        text += (first ? "\"" : ", \"") + role + "\": " + clip;
        first = false;
    };
    for (const auto& [role, clip] : shipped) {
        if (std::find(dropped.begin(), dropped.end(), role) == dropped.end()) add(role, clip);
    }
    for (const auto& [role, clip] : added) add(role, clip);
    return text + "}}";
}

// A weapon of the given table (none: no table), with or without a magazine; each weapon of a table its own path.
sim::WeaponDefinition Weapon(std::optional<sim::ThirdPersonTable> table, const bool magazine = true, const std::string& path = "test/weapon.json") {
    sim::WeaponDefinition weapon;
    weapon.path = path;
    weapon.rules.hideSeconds = 0.4;
    weapon.rules.drawSeconds = 0.6;
    if (magazine) weapon.rules.magazine = sim::MagazineRules{12, 1.5, "nail"};
    weapon.thirdPerson = std::move(table);
    return weapon;
}
sim::ThirdPersonTable Table(std::vector<sim::RoleClips> roles, std::optional<double> shotSeconds = std::nullopt) {
    return sim::ThirdPersonTable{std::move(roles), shotSeconds};
}
sim::RoleClips Role(const std::string& role, const std::string& clip, const std::string& model = kUal1) {
    return sim::RoleClips{role, {{model, "Armature|" + clip}}};
}

} // namespace

TEST_CASE("world: the shipped character reads its own set and one per weapon over one pool, each clip retargeted once") {
    const PW::GameContent& content = *ShippedContent();
    const C::CharacterRig& rig = *content.character;
    REQUIRE_MESSAGE(rig.sets.size() == content.weapons.size() + 1, "[tp-sets-count] the character's set and one per weapon");
    const C::ClipSet& own = rig.sets[0];
    for (std::size_t i = 0; i < C::kClipCount; ++i) {
        const auto role = static_cast<C::Clip>(i);
        CAPTURE(i);
        if (role == C::Clip::Shoot || role == C::Clip::Reload) {
            CHECK_MESSAGE(own.roles[i].empty(), "[tp-own-set] the character's own set neither shoots nor reloads");
        } else {
            CHECK_MESSAGE(own.roles[i].size() == 1U, "[tp-own-set] every other role");
        }
    }
    // The Nailer's and the AK's tables (the sets 1 and 2) give the same six pistol roles: the same pool clips, read once.
    REQUIRE(rig.sets.size() == 4U);
    for (std::size_t w = 1; w <= 2; ++w) {
        CAPTURE(w);
        for (const C::Clip role : {C::Clip::Idle, C::Clip::AimUp, C::Clip::AimNeutral, C::Clip::AimDown, C::Clip::Shoot, C::Clip::Reload}) {
            CHECK_MESSAGE(rig.sets[w].roles[At(role)].size() == 1U, "[tp-weapon-set] a role its table gives");
            CHECK_MESSAGE(rig.sets[w].roles[At(role)] == rig.sets[1].roles[At(role)], "[tp-pool-shared] one clip for both weapons");
        }
        for (const C::Clip role : {C::Clip::Walk, C::Clip::Jog, C::Clip::Death, C::Clip::Hit, C::Clip::Lowered, C::Clip::CrouchIdle}) {
            CHECK_MESSAGE(rig.sets[w].roles[At(role)].empty(), "[tp-weapon-set] a role its table does not give: the character's");
        }
    }
    // The fists' table (the set 3) gives the shot alone, two punches in the file's order; every other role is the
    // character's.
    const C::ClipSet& fists = rig.sets[3];
    for (std::size_t i = 0; i < C::kClipCount; ++i) {
        CAPTURE(i);
        if (static_cast<C::Clip>(i) == C::Clip::Shoot) {
            CHECK_MESSAGE(fists.roles[i].size() == 2U, "[tp-fists-set] the shot's two punches");
        } else {
            CHECK_MESSAGE(fists.roles[i].empty(), "[tp-fists-set] a role its table does not give: the character's");
        }
    }
    CHECK_MESSAGE(fists.roles[At(C::Clip::Shoot)][0] != fists.roles[At(C::Clip::Shoot)][1], "[tp-fists-set] two clips, not one twice");
    // The character's 15 roles, the 6 pistol clips and the 2 punches: 23 clips, none twice.
    CHECK_MESSAGE(rig.clips.size() == 23U, "[tp-pool-shared]");
    std::set<std::uint32_t> named;
    for (const C::ClipSet& set : rig.sets) {
        for (const auto& role : set.roles) named.insert(role.begin(), role.end());
    }
    CHECK_MESSAGE(named.size() == rig.clips.size(), "[tp-pool-shared] every pool clip is a set's");
    // The guard and the pistol aim are other clips; the lowered pose and the guard idle too.
    CHECK(own.roles[At(C::Clip::AimNeutral)] != rig.sets[1].roles[At(C::Clip::AimNeutral)]);
    CHECK(own.roles[At(C::Clip::Lowered)] != own.roles[At(C::Clip::Idle)]);
    // Each weapon's shot span: its table's (the same value as the presentation's).
    REQUIRE(rig.rules.setShotSeconds.size() == rig.sets.size());
    CHECK_MESSAGE(rig.rules.setShotSeconds[0] == rig.rules.shotSeconds, "[tp-shot-seconds] the character's set: the presentation's");
    CHECK_MESSAGE(rig.rules.setShotSeconds[1] == 0.1666667, "[tp-shot-seconds] the Nailer's table");
    CHECK_MESSAGE(rig.rules.setShotSeconds[3] == 0.5, "[tp-shot-seconds] the fists' table, whichever punch");
}

TEST_CASE("world: the set in hand poses the upper body; the lowered pose and a shot without a clip; the legs stay the gait's") {
    const C::CharacterRig& rig = *ShippedContent()->character;
    const Pose own = Compose(rig, Holding(0));
    const Pose nailer = Compose(rig, Holding(1));
    // The head of the guard and of the pistol aim: more than 1 cm apart (the set is used).
    INFO("head apart " << Math::Length(own.shapes[0].a - nailer.shapes[0].a));
    CHECK_MESSAGE(Math::Length(own.shapes[0].a - nailer.shapes[0].a) > 0.01F, "[tp-compose-set] the set in hand poses the head");
    // Lowered all the way: each upper node is the lowered pose's first frame plus the idle's motion (none at 0 s); the
    // lower body as when not lowered.
    const Pose down = Compose(rig, Lowered(Holding(1), 1.0));
    std::vector<Model::LocalTransform> first(rig.body->nodes.size());
    Model::SampleClip(rig.body->nodes, *C::RoleClip(rig, 1, C::Clip::Lowered), 0.0F, Model::Wrap::Clamp, first);
    for (std::size_t i = 0; i < down.local.size(); ++i) {
        CAPTURE(i);
        if (UpperWeight(rig, i) != 0.0F) {
            CHECK_MESSAGE(Math::Length(down.local[i].translation - first[i].translation) < 1e-5F, "[tp-compose-lowered] the lowered pose");
            CHECK_MESSAGE(std::abs(Math::Dot(down.local[i].rotation, first[i].rotation)) > 1.0F - 1e-5F, "[tp-compose-lowered] the lowered pose");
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
    hit.hitPart = sim::HitPart::Body;
    CHECK_MESSAGE(Math::Length(Compose(rig, hit).shapes[0].a - Compose(rig, halfLater).shapes[0].a) > 1e-3F,
                  "[tp-compose-lowered-hit] the hit still plays");
    // A shot of a set without a shot clip (the character's own: a weapon just dropped) plays the idle's motion.
    const Pose unarmed = Compose(rig, Shooting(rig, Holding(0, 1.0)));
    const Pose ownLater = Compose(rig, Holding(0, 1.0));
    for (std::size_t i = 0; i < ownLater.local.size(); ++i) CHECK_MESSAGE(SameTransform(unarmed.local[i], ownLater.local[i]), "[tp-compose-no-shot]");
}

TEST_CASE("world: a shot plays the set's shot clip the shot names, modulo their count; a role a table does not give is the character's") {
    // A copy of the shipped character whose Nailer shoots two clips: its shoot and its reload.
    C::CharacterRig rig = *ShippedContent()->character;
    const auto shootRule = Anim::FindRule(rig.profile, "nailer_v2/weapon.json/action.shoot");
    const auto reloadRule = Anim::FindRule(rig.profile, "nailer_v2/weapon.json/action.reload");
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
    // The Nailer's table gives no hit: the character's.
    sim::AnimationInput hit = Holding(1, 1.0);
    hit.hitSeconds = hit.seconds - 0.1;
    hit.hitPart = sim::HitPart::Body;
    CHECK_MESSAGE(RuleOf(rig, hit, "action") == "action.hit_body", "[tp-role-fallback]");
    CHECK_MESSAGE(RuleOf(rig, Shooting(rig, Holding(0, 1.0)), "action") == "action.idle", "[tp-role-fallback] the character's own set does not shoot");
}

TEST_CASE("world: a weapon's table gives only the hands' roles; a weapon without a shot or reload clip loads, and plays the idle's motion") {
    const std::string root(PVP_CONTENT_ROOT);
    const auto refused = [&](const sim::WeaponDefinition& weapon, const std::string& named) {
        std::string error;
        CHECK_FALSE_MESSAGE(C::LoadCharacterRig(root, {weapon}, error).has_value(), "[tp-table-refused] " << named);
        CHECK_MESSAGE(error.find(named) != std::string::npos, "[tp-table-refused] " << error << " names " << named);
        CHECK_MESSAGE(error.find("weapons/test/weapon.json") != std::string::npos, "[tp-table-refused] names the weapon: " << error);
    };
    const sim::RoleClips shoot = Role("shoot", "Pistol_Shoot");
    const sim::RoleClips reload = Role("reload", "Pistol_Reload");
    for (const char* kept : {"walk", "jog", "jump_start", "jump_loop", "jump_land", "death", "crouch_idle", "crouch_move"}) {
        refused(Weapon(Table({shoot, reload, Role(kept, "Walk_Loop")})), "the role '" + std::string(kept) + "' is the character's");
    }
    refused(Weapon(Table({shoot, reload, Role("dance", "Walk_Loop")})), "no role 'dance'");
    // No shot clip in its table or the character's set, or a magazine without a reload clip: it loads, and that action
    // plays the idle's motion (as a set without a shot clip does: [tp-compose-no-shot]).
    {
        std::string error;
        const auto loose = C::LoadCharacterRig(root, {Weapon(std::nullopt, true, "test/none.json"), Weapon(Table({reload}), true, "test/reload.json"),
                                                      Weapon(Table({shoot}), true, "test/shoot.json")},
                                               error);
        REQUIRE_MESSAGE(loose.has_value(), "[tp-table-no-action-clip] " << error);
        const auto idleLike = [&](const sim::AnimationInput& acting) {
            sim::AnimationInput still = acting;
            still.shotSeconds.reset();
            still.reloadStart.reset();
            still.reloadEnd.reset();
            const Pose done = Compose(*loose, acting);
            const Pose idle = Compose(*loose, still);
            for (std::size_t i = 0; i < idle.local.size(); ++i) {
                if (!SameTransform(done.local[i], idle.local[i])) return false;
            }
            return true;
        };
        CHECK_MESSAGE(idleLike(Shooting(*loose, Holding(1, 1.0))), "[tp-table-no-action-clip] no table: the shot plays the idle's motion");
        CHECK_MESSAGE(idleLike(Shooting(*loose, Holding(2, 1.0))), "[tp-table-no-action-clip] a reload only: the shot plays the idle's motion");
        CHECK_MESSAGE(idleLike(Reloading(Holding(3, 1.0))), "[tp-table-no-action-clip] a shot only: the reload plays the idle's motion");
        CHECK_MESSAGE(!idleLike(Shooting(*loose, Holding(3, 1.0))), "[tp-table-no-action-clip] its shot clip still plays");
    }
    refused(Weapon(Table({shoot, reload, Role("idle", "No_Such_Clip")})), "has no clip 'Armature|No_Such_Clip'");
    refused(Weapon(Table({shoot, reload, Role("idle", "Idle_Loop", "no.such.model")})), "asset_catalog.json has no 'no.such.model'");
    // Every role of the hands may be given; a weapon without a magazine needs no reload clip.
    std::string error;
    const auto hands = C::LoadCharacterRig(
        root,
        {Weapon(Table({Role("idle", "Idle_Loop"), Role("aim_up", "Idle_Loop"), Role("aim_neutral", "Idle_Loop"), Role("aim_down", "Idle_Loop"),
                       Role("lowered", "Idle_Loop"), shoot, reload, Role("hit", "Hit_Head"), Role("hit_head", "Hit_Chest")}, 0.5)),
         Weapon(Table({shoot}), false, "test/fists.json")},
        error);
    REQUIRE_MESSAGE(hands.has_value(), "[tp-table-hands] " << error);
    CHECK(hands->sets.size() == 3U);
    CHECK_MESSAGE(hands->rules.setShotSeconds == (std::vector<double>{hands->rules.shotSeconds, 0.5, hands->rules.shotSeconds}),
                  "[tp-shot-seconds] a table's own, else the presentation's");
    CHECK_MESSAGE(hands->sets[1].roles[At(C::Clip::Hit)] == hands->sets[0].roles[At(C::Clip::HitHead)], "[tp-table-hands] one pool");
}

TEST_CASE("world: the character's animation set names every role but shoot and reload, of version 2, only roles it knows") {
    const auto load = [](const std::string& set, std::string& error) {
        CharacterFolder folder(set);
        return C::LoadCharacterRig(folder.root.string(), {}, error);
    };
    std::string error;
    const auto plain = load(SetText({}), error);
    REQUIRE_MESSAGE(plain.has_value(), "[tp-animset-own] " << error);
    CHECK(plain->sets.size() == 1U);
    for (const char* role : {"idle", "walk", "aim_neutral", "death", "crouch_move", "lowered"}) {
        CHECK_FALSE_MESSAGE(load(SetText({role}), error).has_value(), "[tp-animset-missing] " << role);
        CHECK_MESSAGE(error.find("the role '" + std::string(role) + "' is missing") != std::string::npos, "[tp-animset-missing] " << error);
    }
    CHECK_FALSE_MESSAGE(load(SetText({}, {{"dance", ClipText("Idle_Loop")}}), error).has_value(), "[tp-animset-unknown]");
    CHECK_MESSAGE(error.find("animations.animset.json: no role 'dance'") != std::string::npos, "[tp-animset-unknown] " << error);
    CHECK_FALSE_MESSAGE(load(R"({"version": 1, "clips": {}})", error).has_value(), "[tp-animset-version]");
    CHECK_MESSAGE(error.find("animations.animset.json: unsupported version") != std::string::npos, "[tp-animset-version] " << error);
    // Its own shoot and reload: a weapon without a table plays them.
    std::string own;
    CharacterFolder folder(SetText({}, {{"shoot", ClipText("Pistol_Shoot")}, {"reload", ClipText("Pistol_Reload")}}));
    const auto armed = C::LoadCharacterRig(folder.root.string(), {Weapon(std::nullopt)}, own);
    REQUIRE_MESSAGE(armed.has_value(), "[tp-animset-own-shot] " << own);
    CHECK(C::RoleClip(*armed, 1, C::Clip::Shoot) == C::RoleClip(*armed, 0, C::Clip::Shoot));
}

TEST_CASE("world: the character digest does not follow a model in the catalog that no set names") {
    std::string error;
    CharacterFolder plain(SetText({}));
    const auto before = C::LoadCharacterRig(plain.root.string(), {}, error);
    REQUIRE_MESSAGE(before.has_value(), error);
    CharacterFolder more(SetText({}));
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
    const auto after = C::LoadCharacterRig(more.root.string(), {}, error);
    REQUIRE_MESSAGE(after.has_value(), error);
    CHECK_MESSAGE(PW::CharacterDigest(*after) == PW::CharacterDigest(*before), "[tp-digest-unused] a model no set names");
}

TEST_CASE("world: a library that leaves a body node unanimated that the character does not name stops the load, naming it (scene 7, pvp-profile)") {
    std::string error;
    CharacterFolder folder(SetText({}));
    REQUIRE_MESSAGE(C::LoadCharacterRig(folder.root.string(), {}, error).has_value(), error);
    // The mesh's node declared, the face's left out: the face's nodes are named, the mesh's not.
    folder.Unanimated(R"(["Player_LowPoly"])");
    CHECK_FALSE_MESSAGE(C::LoadCharacterRig(folder.root.string(), {}, error).has_value(), "[pvp-profile-coverage]");
    CHECK_MESSAGE(error.find("IncompatibleSkeleton") != std::string::npos, "[pvp-profile-coverage] " << error);
    CHECK_MESSAGE(error.find("Face brow L") != std::string::npos, "[pvp-profile-coverage] names the node: " << error);
    CHECK_MESSAGE(error.find("Player_LowPoly") == std::string::npos, "[pvp-profile-coverage] not a declared one: " << error);
}

TEST_CASE("world: a profile that declares what the game does not give stops the load, naming it (pvp-profile)") {
    std::string error;
    CharacterFolder folder(SetText({}));
    // A clock more: it would stay at 0, so the load stops.
    folder.Profile(R"("shot"],)", R"("shot", "extra"],)");
    CHECK_FALSE_MESSAGE(C::LoadCharacterRig(folder.root.string(), {}, error).has_value(), "[pvp-profile-slots]");
    CHECK_MESSAGE(error.find("10 clocks, the game gives 9") != std::string::npos, "[pvp-profile-slots] " << error);
}

TEST_CASE("world: a weapon's table that gives part of the aim takes the character's clips for the rest (pvp-profile)") {
    std::string error;
    const auto rig = C::LoadCharacterRig(PVP_CONTENT_ROOT, {Weapon(Table({Role("aim_neutral", "Pistol_Aim_Neutral")}))}, error);
    REQUIRE_MESSAGE(rig.has_value(), error);
    const auto aim = Anim::FindRule(rig->profile, "test/weapon.json/aim");
    REQUIRE(aim.has_value());
    const std::vector<Anim::CompiledPoint>& points = rig->profile.rules[*aim].source.points;
    REQUIRE(points.size() == 3U);
    const auto clip = [&](const std::size_t i) { return rig->profile.clips[points[i].clip].clip; };
    CHECK_MESSAGE(clip(0) == "Armature|Boxing_Aim_Up", "[pvp-profile-aim-fallback] the character's up");
    CHECK_MESSAGE(clip(1) == "Armature|Pistol_Aim_Neutral", "[pvp-profile-aim-fallback] the table's neutral");
    CHECK_MESSAGE(clip(2) == "Armature|Boxing_Aim_Down", "[pvp-profile-aim-fallback] the character's down");
    // No idle in the table: the character's under the legs and as the action's motion.
    CHECK(!Anim::FindRule(rig->profile, "test/weapon.json/base.idle").has_value());
    CHECK(RuleOf(*rig, Holding(1), "base") == "base.idle");
}
