#pragma once

// The third person's poses the tests look at: situations x what is held x moments, each a locomotion and an input of the
// shipped character (animation-profile declaration, batch M0 anim-baseline). The recorded baseline holds every one of
// them (AnimationBaselineTests.cpp); the hit shapes are fitted to and measured on some of them, by their names
// (pvp-hitbox-fit declaration, section 9).

#include <doctest/doctest.h>

#include "WorldTestSupport.hpp"

#include "object_fps_pvp/character/CharacterRig.hpp"
#include "object_fps_pvp/sim/PlayerAnimation.hpp"

#include "engine/animation/Resolve.hpp"
#include "engine/math/linear/Matrix4.hpp"
#include "engine/math/linear/Quaternion.hpp"
#include "engine/model/ModelData.hpp"

#include <algorithm>
#include <cstdint>
#include <iterator>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace object_fps_pvp::test {

// What a player holds, by sim::AnimationInput::holding (the case names keep the sets' names they were recorded with):
// no weapon, then the weapon table's order (weapons/weapons.json).
inline constexpr const char* kSetNames[] = {"character", "nailer_v2", "patchwood_ak", "fists"};

// The sets are found by their place: the table's first weapons are these. One added after them has no set.
inline void RequireSets() {
    const auto& weapons = ShippedContent()->weapons;
    REQUIRE(weapons.size() + 1 >= std::size(kSetNames));
    for (std::size_t set = 1; set < std::size(kSetNames); ++set) {
        REQUIRE_MESSAGE(weapons[set - 1].path == std::string(kSetNames[set]) + "/weapon.json", "weapons.json's order is not the baseline's");
    }
}

struct PoseCase final {
    std::string name;
    std::uint32_t set = 0;
    sim::Locomotion locomotion;
    sim::AnimationInput input;
};

// The shipped presentation's jump start (an airborne body left the ground this long before it was airborne).
inline double JumpStartSeconds() {
    return ShippedContent()->characters.Player().rig->rules.jumpStartSeconds;
}

// One situation at a moment (variant 0 or 1 moves the clocks, the phase and the amounts).
inline PoseCase Situation(const std::string& situation, const std::uint32_t set, const int variant) {
    PoseCase c;
    c.name = situation + "/" + kSetNames[set] + "/" + std::to_string(variant);
    c.set = set;
    const double v = variant;
    const double now = 10.0 + 0.37 * v;
    sim::Locomotion& l = c.locomotion;
    l.started = true;
    l.seconds = now;
    l.cycles = 3.3 + 0.41 * v;
    l.grounded = true;
    sim::AnimationInput& in = c.input;
    in.seconds = now;
    in.lifeSeconds = 2.0;
    in.holding = set;

    if (situation == "idle") {
    } else if (situation == "walk") {
        l.moveWeight = 1.0;
    } else if (situation == "jog") {
        l.moveWeight = 1.0;
        l.jogWeight = 1.0;
    } else if (situation == "walk_jog") {
        l.moveWeight = 1.0;
        l.jogWeight = 0.35 + 0.3 * v;
    } else if (situation == "easing_in") {
        l.moveWeight = 0.4 + 0.2 * v;
        l.jogWeight = 0.2;
    } else if (situation == "crouch_idle") {
        in.crouched = true;
    } else if (situation == "crouch_move") {
        in.crouched = true;
        l.moveWeight = 0.7 + 0.3 * v;
    } else if (situation == "jump_start") {
        l.jump = sim::JumpPhase::Start;
        l.leftGround = now - 0.04 - 0.03 * v;
        l.grounded = false;
        in.grounded = false;
    } else if (situation == "jump_airborne") {
        l.jump = sim::JumpPhase::Airborne;
        l.leftGround = now - 0.5 - 0.2 * v - JumpStartSeconds();
        l.grounded = false;
        in.grounded = false;
    } else if (situation == "jump_land") {
        l.jump = sim::JumpPhase::Land;
        l.landed = now - 0.06 + 0.03 * v;
    } else if (situation == "death") {
        in.dead = true;
        in.lifeSeconds = now - 0.6 - 0.5 * v;
    } else if (situation == "aim_up") {
        in.pitch = static_cast<float>(-1.0 - 0.6 * v);
    } else if (situation == "aim_down") {
        in.pitch = static_cast<float>(0.5 + 0.8 * v);
    } else if (situation == "hide") {
        in.hideStart = now - 0.1 - 0.15 * v;
        in.hideEnd = in.hideStart.value() + 0.4;
    } else if (situation == "draw") {
        in.drawStart = now - 0.45 + 0.2 * v;
        in.drawEnd = in.drawStart.value() + 0.6;
    } else if (situation == "shoot") {
        in.shotSeconds = now - 0.05 - 0.04 * v;
        in.shotClip = static_cast<std::uint32_t>(variant);
    } else if (situation == "reload") {
        in.reloadStart = now - 0.8 - 0.6 * v;
        in.reloadEnd = in.reloadStart.value() + 2.0;
    } else if (situation == "hit_body") {
        in.hitSeconds = now - 0.1 - 0.1 * v;
        in.hitPart = PartNamed("body");
    } else if (situation == "hit_head") {
        in.hitSeconds = now - 0.1 - 0.1 * v;
        in.hitPart = PartNamed("head");
    } else if (situation == "hit_over_reload") {
        in.hitSeconds = now - 0.05 - 0.1 * v;
        in.hitPart = PartNamed("body");
        in.reloadStart = now - 0.5;
        in.reloadEnd = now + 1.5;
    } else if (situation == "reload_over_shot") {
        in.reloadStart = now - 0.5 - 0.3 * v;
        in.reloadEnd = now + 1.5;
        in.shotSeconds = now - 0.05;
    } else if (situation == "shoot_while_hide") {
        in.shotSeconds = now - 0.06;
        in.hideStart = now - 0.2 + 0.1 * v;
        in.hideEnd = in.hideStart.value() + 0.4;
    } else if (situation == "walk_shoot_aim") {
        l.moveWeight = 1.0;
        l.jogWeight = 0.5 * v;
        in.shotSeconds = now - 0.03 - 0.05 * v;
        in.pitch = static_cast<float>(-0.6 + 1.0 * v);
    } else if (situation == "airborne_reload") {
        l.jump = sim::JumpPhase::Airborne;
        l.leftGround = now - 0.3 - JumpStartSeconds();
        l.grounded = false;
        in.grounded = false;
        in.reloadStart = now - 0.4 - 0.5 * v;
        in.reloadEnd = in.reloadStart.value() + 2.0;
    } else {
        FAIL("no situation " << situation);
    }
    return c;
}

inline std::vector<PoseCase> Cases() {
    const char* situations[] = {"idle",          "walk",          "jog",         "walk_jog",        "easing_in",       "crouch_idle",
                                "crouch_move",   "jump_start",    "jump_airborne", "jump_land",     "death",           "aim_up",
                                "aim_down",      "hide",          "draw",        "shoot",           "reload",          "hit_body",
                                "hit_head",      "hit_over_reload", "reload_over_shot", "shoot_while_hide", "walk_shoot_aim", "airborne_reload"};
    std::vector<PoseCase> cases;
    for (const char* situation : situations) {
        for (std::uint32_t set = 0; set < std::size(kSetNames); ++set) {
            // Only what a match can reach: the fists have no magazine and never reload (PvpWorld.cpp UseWeapons: "a
            // weapon without a magazine fires on its cooldown alone and does not reload"), and a change of weapons
            // stops the reload of the one put away (Wielding.hpp BeginChange, StopReload), so no reload carries over.
            if (std::string_view(kSetNames[set]) == "fists" && std::string_view(situation).find("reload") != std::string_view::npos) continue;
            // A second moment where it moves more than the clocks (the file stays under 1 MB: declaration M0).
            const std::string_view name = situation;
            const bool clocksOnly = name == "crouch_idle" || name == "jump_land" || name == "death" || name == "hide" || name == "draw";
            for (int variant = 0; variant < (clocksOnly ? 1 : 2); ++variant) cases.push_back(Situation(situation, set, variant));
        }
    }
    return cases;
}

// The cases of these names, in their order.
inline std::vector<PoseCase> CasesNamed(const std::span<const char* const> names) {
    const std::vector<PoseCase> all = Cases();
    std::vector<PoseCase> named;
    for (const char* const name : names) {
        const auto found = std::find_if(all.begin(), all.end(), [&](const PoseCase& c) { return c.name == name; });
        REQUIRE_MESSAGE(found != all.end(), "no pose case " << name);
        named.push_back(*found);
    }
    return named;
}

// Each node's rotation in the body's space: its own after all its parents'.
inline std::vector<Math::Quaternion> TurnsInBody(const std::vector<GYO::Engine::Model::Node>& nodes,
                                                 const std::vector<GYO::Engine::Model::LocalTransform>& local) {
    std::vector<Math::Quaternion> turned;
    for (std::size_t i = 0; i < local.size(); ++i) {
        const std::uint32_t parent = nodes[i].parent;
        turned.push_back(parent == GYO::Engine::Model::kNoParent ? local[i].rotation : Math::Multiply(turned[parent], local[i].rotation));
    }
    return turned;
}

// Every node of the body in the model's space in a case, with nothing of an earlier pose fading out.
inline std::vector<Math::Matrix4> PoseOf(const character::CharacterRig& rig, const PoseCase& c) {
    character::BodyPoser poser = character::MakeBodyPoser(rig);
    GYO::Engine::Animation::LayerFades fades;
    character::ResolveBody(rig, c.locomotion, c.input, fades, poser);
    std::vector<Math::Matrix4> modelSpace;
    character::PoseBody(rig, poser, modelSpace);
    return modelSpace;
}

} // namespace object_fps_pvp::test
