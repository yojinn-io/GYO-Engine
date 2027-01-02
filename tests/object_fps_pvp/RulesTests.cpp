// The movement, damage, body and combat rules that need no World (sim/MovementRules.hpp, sim/MovementAbility.hpp,
// sim/DamageRules.hpp, sim/BodySize.hpp, sim/CombatRules.hpp): the jump reaches jump_speed^2 / (2 g), the fall stops at the floor, a landing's
// damage, the stance heights, the damage of each part, the steps of a duration, the view
// direction, the shot's tie rules and the spawn choice.
#include <doctest/doctest.h>

#include "world/CharacterFileSupport.hpp"

#include "object_fps_pvp/character/CharacterDefinition.hpp"
#include "object_fps_pvp/sim/Arena.hpp"
#include "object_fps_pvp/sim/BodySize.hpp"
#include "object_fps_pvp/sim/CombatRules.hpp"
#include "object_fps_pvp/sim/DamageRules.hpp"
#include "object_fps_pvp/sim/Movement.hpp"
#include "object_fps_pvp/sim/MovementAbility.hpp"
#include "object_fps_pvp/sim/MovementRules.hpp"

#include <cmath>
#include <cstdint>
#include <limits>
#include <map>
#include <optional>
#include <numbers>
#include <string>
#include <utility>
#include <vector>

namespace {
using namespace object_fps_pvp::sim;
namespace Math = GYO::Engine::Math;

ArenaContent Arena() {
    ArenaContent arena;
    arena.id = "test";
    arena.width = 20;
    arena.depth = 20;
    return arena;
}

} // namespace

namespace {
// The players' jump as shipped.
constexpr MovementAbility kShippedJump{.jumpSpeed = 4.64758F};

// How a character moves, and its body, whose file has the member given ("" : the members of CharacterWith alone).
std::optional<MovementAbility> ParseMovementAbility(const std::string& member, const bool player, std::string& error) {
    const auto kind = object_fps_pvp::character::ParseCharacter(object_fps_pvp::test::CharacterWith(member, player), player, error);
    return kind ? kind->movementAbility : std::nullopt;
}
std::optional<BodySize> ParseBodySize(const std::string& member, std::string& error) {
    const auto kind = object_fps_pvp::character::ParseCharacter(object_fps_pvp::test::CharacterWith(member), false, error);
    return kind ? std::optional(kind->bodySize) : std::nullopt;
}
} // namespace

TEST_CASE("PvP movement rules: a jump peaks at the character's jump under the world's gravity whatever the step") {
    // The shipped character under the shipped world: 0.6 m (assets.zh-Hant.md 3.2).
    const Movement movement = MovementOf(kShippedJump, MovementRules{});
    const float jumpHeight = 0.6F;
    for (const double step : {1.0 / 64, 1.0 / 60, 1.0 / 30}) {
        CAPTURE(step);
        float y = 0;
        float v = movement.jumpSpeed;
        float peak = 0;
        int steps = 0;
        do {
            const VerticalStep next = Fall(y, v, movement.gravity, step, 0.0F);
            y = next.y;
            v = next.velocity;
            peak = std::max(peak, y);
            ++steps;
        } while (y > 0 && steps < 1000);
        CHECK(y == 0.0F);
        CHECK(v == 0.0F);
        CHECK(peak <= jumpHeight + 1e-4F);
        // The analytic fall reaches the height within one step's worth of the top of the arc.
        CHECK(peak > jumpHeight - 0.5F * movement.gravity * static_cast<float>(step * step) - 1e-4F);
    }
}

TEST_CASE("PvP movement rules: the fall is the analytic constant acceleration and the floor stops it") {
    const VerticalStep step = Fall(2.0F, 1.0F, 18.0F, 0.25, 0.0F);
    CHECK(step.y == doctest::Approx(2.0 + 0.25 - 0.5 * 18 * 0.0625));
    CHECK(step.velocity == doctest::Approx(1.0 - 4.5));
    CHECK(step.impact == 0.0F);
    const VerticalStep landed = Fall(0.1F, -5.0F, 18.0F, 0.1, 0.0F);
    CHECK(landed.y == 0.0F);
    CHECK(landed.velocity == 0.0F);
    CHECK(landed.impact == doctest::Approx(5.0 + 1.8));  // the speed the step ends at, where the floor stops it
    // A floor at another height; and none at all (the map's own ground, or nothing).
    CHECK(Fall(3.1F, -5.0F, 18.0F, 0.1, 3.0F).y == 3.0F);
    const VerticalStep open = Fall(0.1F, -5.0F, 18.0F, 0.1, std::nullopt);
    CHECK(open.y == doctest::Approx(0.1 - 0.5 - 0.09));
    CHECK(open.velocity == doctest::Approx(-6.8));
    CHECK(open.impact == 0.0F);
}

TEST_CASE("PvP damage rules: a landing hurts by the metres beyond the safe height; below the kill height is out") {
    MovementRules movement;
    movement.gravity = 20.0F;
    DamageRules damage;
    ArenaContent arena = Arena();
    arena.killHeight = -5.0F;
    CHECK(LandingDamage(movement.gravity, damage, 100.0F) == 0U);  // no fall damage in the rules
    damage.fall = FallDamage{4.0F, 15'000U};
    // v^2 / 2g: 20 m/s falls 10 m, 6 beyond the safe height.
    CHECK(LandingDamage(movement.gravity, damage, 20.0F) == 90'000U);
    // Exactly the safe height (v = sqrt(2 g 4)), and a little below: nothing.
    CHECK(LandingDamage(movement.gravity, damage, std::sqrt(2.0F * 20.0F * 4.0F)) == 0U);
    CHECK(LandingDamage(movement.gravity, damage, 12.0F) == 0U);
    CHECK(LandingDamage(movement.gravity, damage, 0.0F) == 0U);
    // The height is the movement rules' gravity's: under 10 m/s^2 the same landing falls 20 m.
    movement.gravity = 10.0F;
    CHECK_MESSAGE(LandingDamage(movement.gravity, damage, 20.0F) == 240'000U, "[pvp-landing-gravity]");
    // A very fast landing does not wrap around.
    CHECK(LandingDamage(movement.gravity, damage, 1.0e6F) == std::numeric_limits<std::uint32_t>::max());
    CHECK(BelowKillHeight(arena, -5.01F));
    CHECK_FALSE(BelowKillHeight(arena, -5.0F));
    CHECK_FALSE(BelowKillHeight(arena, 0.0F));
}

TEST_CASE("PvP movement rules: a step jumps on a press; with hold_jump also while the key is held") {
    MovementRules rules;
    CHECK_FALSE(rules.holdJump);
    CHECK(StepJumps(true, false, rules));
    CHECK(StepJumps(true, true, rules));
    CHECK_FALSE(StepJumps(false, true, rules));
    CHECK_FALSE(StepJumps(false, false, rules));
    rules.holdJump = true;
    CHECK(StepJumps(false, true, rules));
    CHECK(StepJumps(true, false, rules));
    CHECK_FALSE(StepJumps(false, false, rules));
}

TEST_CASE("PvP movement rules: the stance heights are the body's, the speeds and the jump the character's, the gravity the world's") {
    BodySize body;
    body.height = 2.0F;
    body.eyeHeight = 1.7F;
    body.crouchHeight = 1.3F;
    body.crouchEyeHeight = 1.1F;
    body.crouchWalkEyeHeight = 1.5F;
    CHECK(BodyHeight(body, false) == 2.0F);
    CHECK(BodyHeight(body, true) == 1.3F);
    CHECK(EyeHeight(body, false, 0.0F) == 1.7F);
    CHECK(EyeHeight(body, false, 1.0F) == 1.7F);
    CHECK(EyeHeight(body, true, 0.0F) == 1.1F);
    CHECK_MESSAGE(EyeHeight(body, true, 0.5F) == doctest::Approx(1.3F), "[pvp-body-crouch-walk]");
    CHECK_MESSAGE(EyeHeight(body, true, 1.0F) == doctest::Approx(1.5F), "[pvp-body-crouch-walk]");
    MovementAbility ability;
    ability.movementSpeed = 4.0F;
    ability.crouchSpeedScale = 0.25F;
    ability.jumpSpeed = 5.0F;
    MovementRules world;
    world.gravity = 8.0F;
    const Movement movement = MovementOf(ability, world);
    CHECK(MoveSpeed(movement, false) == 4.0F);
    CHECK(MoveSpeed(movement, true) == 1.0F);
    CHECK_MESSAGE(movement.jumpSpeed == 5.0F, "[pvp-final-movement] the jump is the character's");
    CHECK_MESSAGE(movement.gravity == 8.0F, "[pvp-final-movement] the gravity is the world's");
}

TEST_CASE("PvP movement rules: what a movement rules file says and what it refuses") {
    std::string error;
    const auto bare = ParseMovementRules(R"({"version": 4, "hold_jump": true})", error);
    REQUIRE_MESSAGE(bare.has_value(), error);
    // The gravity is optional: the default.
    CHECK(bare->gravity == MovementRules{}.gravity);
    CHECK(bare->holdJump);
    const auto named = ParseMovementRules(R"({"version": 4, "gravity": 9.5, "hold_jump": false})", error);
    REQUIRE_MESSAGE(named.has_value(), error);
    CHECK_MESSAGE(named->gravity == 9.5F, "[pvp-movement-gravity-read]");
    CHECK_FALSE(named->holdJump);
    for (const std::string bad : {R"({"version": 4, "gravity": 0, "hold_jump": true})", R"({"version": 4, "gravity": -18, "hold_jump": true})",
                                  R"({"version": 4, "gravity": "18", "hold_jump": true})", R"({"version": 4, "gravity": 1e39, "hold_jump": true})"}) {
        CAPTURE(bad);
        CHECK_FALSE(ParseMovementRules(bad, error).has_value());
    }
    // hold_jump is required and a boolean.
    CHECK_FALSE(ParseMovementRules(R"({"version": 4})", error).has_value());
    CHECK_FALSE(ParseMovementRules(R"({"version": 4, "hold_jump": 1})", error).has_value());
    // What a character can do is not the world's: the speeds, the jump and the scales are refused here.
    for (const char* member : {"movement_speed", "jump_height", "jump_speed", "crouch_speed_scale", "sprint_speed_scale"}) {
        CAPTURE(member);
        CHECK_FALSE_MESSAGE(ParseMovementRules(std::string(R"({"version": 4, "hold_jump": true, ")") + member + R"(": 1})", error).has_value(),
                            "[pvp-movement-rules-v4] a character's value in the world's rules was read");
        CHECK_MESSAGE(error == std::string("the movement rules takes no '") + member + "'", "[pvp-movement-rules-v4] " << error);
    }
    // Version 3 carried the character's speeds and jump (now character.json's movement): not read as version 4.
    CHECK_FALSE(ParseMovementRules(R"({"version": 3, "movement_speed": 3, "jump_height": 0.6, "gravity": 18, "crouch_speed_scale": 0.5,)"
                                   R"( "sprint_speed_scale": 1.0, "hold_jump": true})",
                                   error)
                    .has_value());
    CHECK_MESSAGE(error == "unsupported version", "[pvp-movement-rules-v4] " << error);
}

TEST_CASE("PvP movement ability: what a character's movement says and what it refuses") {
    const auto character = [](const std::string& movement) { return R"("movement": )" + movement; };
    std::string error;
    // What it leaves out it cannot do. (A character without a movement does not move: whoever reads the file asks first.)
    const auto walks = ParseMovementAbility(character(R"({"mode": "walk", "movement_speed": 2})"), true, error);
    REQUIRE_MESSAGE(walks.has_value(), error);
    CHECK_MESSAGE(*walks == MovementAbility{.movementSpeed = 2.0F}, "[mm-movement-absent]");
    CHECK_MESSAGE(walks->jumpSpeed == 0.0F, "[mm-movement-absent] no jump: " << walks->jumpSpeed);
    CHECK_MESSAGE(walks->crouchSpeedScale == 0.0F, "[mm-movement-absent] no crouch: " << walks->crouchSpeedScale);
    CHECK_MESSAGE(walks->sprintSpeedScale == 1.0F, "[mm-movement-absent] the sprint is the walk: " << walks->sprintSpeedScale);
    CHECK_MESSAGE(walks->stepHeight == 0.0F, "[mm-movement-absent] no step: " << walks->stepHeight);
    for (const auto& [text, why] : std::vector<std::pair<std::string, std::string>>{
             {character("{}"), "missing member mode in movement"},
             {character(R"({"mode": "fly"})"), "movement.mode is not 'walk'"},
             {character(R"({"mode": "walk"})"), "missing member movement_speed in movement"}}) {
        CAPTURE(text);
        CHECK_FALSE_MESSAGE(ParseMovementAbility(text, true, error).has_value(), "[mb-movement-mode] " << text);
        CHECK_MESSAGE(error == why, "[mb-movement-mode] " << error);
    }
    CHECK_FALSE_MESSAGE(object_fps_pvp::character::ParseCharacter(object_fps_pvp::test::CharacterWithout("movement", true), true, error).has_value(), "[mb-movement-mode] none");
    CHECK_MESSAGE(error == "missing member movement", "[mb-movement-mode] " << error);
    const auto walk = [&](const std::string& members) { return character(R"({"mode": "walk", )" + members + "}"); };
    const auto named = ParseMovementAbility(
        walk(R"("movement_speed": 5, "crouch_speed_scale": 0.25, "jump_speed": 6, "sprint_speed_scale": 1.5)"), true, error);
    REQUIRE_MESSAGE(named.has_value(), error);
    CHECK_MESSAGE(named->movementSpeed == 5.0F, "[pvp-movement-ability-read] movement_speed");
    CHECK_MESSAGE(named->crouchSpeedScale == 0.25F, "[pvp-movement-ability-read] crouch_speed_scale");
    CHECK_MESSAGE(named->jumpSpeed == 6.0F, "[pvp-movement-ability-read] jump_speed");
    CHECK_MESSAGE(named->sprintSpeedScale == 1.5F, "[pvp-movement-ability-read] sprint_speed_scale");
    // The shipped jump: 0.6 m under the default gravity, to the float.
    CHECK(kShippedJump.jumpSpeed == std::sqrt(2 * MovementRules{}.gravity * 0.6F));
    const auto refused = [&](const std::string& members, const bool player = true) {
        return !ParseMovementAbility(walk(members), player, error).has_value();
    };
    CHECK_MESSAGE(refused(R"("movement_speed": 0)"), "[pvp-movement-ability-read] no speed");
    for (const std::string bad : {R"("movement_speed": -1)", R"("movement_speed": 3, "jump_speed": 0)", R"("movement_speed": 3, "jump_speed": "4")",
                                  R"("movement_speed": 3, "jump_speed": 1e39)", R"("movement_speed": 3, "crouch_speed_scale": 0)",
                                  R"("movement_speed": 3, "sprint_speed_scale": -1)"}) {
        CAPTURE(bad);
        CHECK_MESSAGE(refused(bad), "[pvp-movement-ability-read] " << bad);
    }
    CHECK_FALSE_MESSAGE(ParseMovementAbility(character("[]"), true, error).has_value(), "[pvp-movement-ability-read] not an object");
    // The scales: crouching in (0, 1], sprinting in (0, 3].
    CHECK(refused(R"("movement_speed": 3, "crouch_speed_scale": 1.5)"));
    CHECK(error == "movement.crouch_speed_scale is not above 0 and at most 1");
    CHECK(refused(R"("movement_speed": 3, "sprint_speed_scale": 3.5)"));
    CHECK_MESSAGE(error == "movement.sprint_speed_scale is not above 0 and at most 3", "[pvp-movement-ability-sprint-range] " << error);
    CHECK_FALSE(refused(R"("movement_speed": 3, "crouch_speed_scale": 1, "sprint_speed_scale": 3)"));
    // A member it does not know: the world's gravity, the old jump height.
    for (const char* member : {"gravity", "jump_height", "hold_jump"}) {
        CAPTURE(member);
        CHECK(refused("\"" + std::string(member) + "\": 1"));
        CHECK_MESSAGE(error == std::string("movement takes no '") + member + "'", "[pvp-movement-ability-only] " << error);
    }
}

TEST_CASE("PvP movement ability: anyone may have a step height; a turn is another character's, not the players'") {
    std::string error;
    const auto read = [&](const std::string& members, const bool player) {
        return ParseMovementAbility(R"("movement": {"mode": "walk", "movement_speed": 2.5)" + members + "}", player, error);
    };
    const auto monster = read(R"(, "step_height": 0.5, "turn_degrees_per_second": 240)", false);
    REQUIRE_MESSAGE(monster.has_value(), error);
    CHECK_MESSAGE(monster->stepHeight == 0.5F, "[mm-movement-step]");
    CHECK_MESSAGE(monster->turnDegreesPerSecond == 240.0F, "[mm-movement-turn]");
    CHECK_FALSE_MESSAGE(read("", false).has_value(), "[mm-movement-turn] it must say how fast it turns");
    CHECK_MESSAGE(error == "missing member turn_degrees_per_second in movement", "[mm-movement-turn] " << error);
    CHECK_MESSAGE(read(R"(, "turn_degrees_per_second": 240)", false).has_value(), "[mm-movement-step] it need not step: " << error);
    for (const std::string value : {"1", "0"}) {
        CHECK_FALSE_MESSAGE(read(", \"turn_degrees_per_second\": " + value, true).has_value(), "[mm-movement-players] " << value);
        // (A 0 no character may have is told as that.)
        const std::string why = value == "0" ? " is not a finite positive number" : " of the players' character";
        CHECK_MESSAGE(error == "movement.turn_degrees_per_second" + why, "[mm-movement-players] " << error);
    }
    const auto player = read(R"(, "step_height": 0.25)", true);
    REQUIRE_MESSAGE(player.has_value(), "[mm-movement-players] " << error);
    CHECK_MESSAGE(player->stepHeight == 0.25F, "[mm-movement-players]");
    CHECK_FALSE_MESSAGE(read(R"(, "step_height": 0)", true).has_value(), "[mm-movement-players] no step is not said");
    MovementRules world;
    CHECK_MESSAGE(MovementOf(*monster, world).stepHeight == 0.5F, "[mm-movement-step] the body moves with it");
}

TEST_CASE("PvP damage rules: what a damage rules file says and what it refuses") {
    std::string error;
    const auto none = ParseDamageRules(R"({"version": 1})", error);
    REQUIRE_MESSAGE(none.has_value(), error);
    CHECK_FALSE(none->fall.has_value());
    const auto hurt = ParseDamageRules(R"({"version": 1, "fall_damage": {"safe_height": 3.5, "points_per_metre": 12.5}})", error);
    REQUIRE_MESSAGE(hurt.has_value(), error);
    REQUIRE(hurt->fall.has_value());
    CHECK(hurt->fall->safeHeight == 3.5F);
    CHECK(hurt->fall->milliPointsPerMetre == 12'500U);
    for (const std::string bad : {R"("fall_damage": {"points_per_metre": 10})", R"("fall_damage": {"safe_height": 0, "points_per_metre": 10})",
                                  R"("fall_damage": {"safe_height": 4, "points_per_metre": -1})",
                                  R"("fall_damage": {"safe_height": 4, "points_per_metre": 5000000})",
                                  R"("fall_damage": {"safe_height": 4, "points_per_metre": 0.0001})", R"("fall_damage": 4)"}) {
        CAPTURE(bad);
        CHECK_FALSE(ParseDamageRules(R"({"version": 1, )" + bad + "}", error).has_value());
    }
    CHECK_FALSE(ParseDamageRules(R"({"version": 2})", error).has_value());
}

TEST_CASE("PvP body: what a character file says of its body and what it refuses") {
    std::string error;
    const auto named = ParseBodySize(
        R"("body": {"height": 2, "radius": 0.3, "eye_height": 1.8, "crouch_height": 1.4, "crouch_eye_height": 1.2})", error);
    REQUIRE_MESSAGE(named.has_value(), error);
    CHECK(named->height == 2.0F);
    CHECK(named->radius == 0.3F);
    CHECK(named->eyeHeight == 1.8F);
    CHECK(named->crouchHeight == 1.4F);
    CHECK(named->crouchEyeHeight == 1.2F);
    CHECK_MESSAGE(named->crouchWalkEyeHeight == 1.2F, "[pvp-body-crouch-walk] not written: where it is still");
    // One that does not crouch: as tall crouched.
    const auto upright = ParseBodySize(R"("body": {"height": 0.8, "radius": 0.4, "eye_height": 0.6})", error);
    REQUIRE_MESSAGE(upright.has_value(), error);
    CHECK_MESSAGE(upright->crouchHeight == 0.8F, "[mb-body-upright]");
    CHECK_MESSAGE(upright->crouchEyeHeight == 0.6F, "[mb-body-upright]");
    CHECK_MESSAGE(upright->crouchWalkEyeHeight == 0.6F, "[mb-body-upright]");
    // The shipped body with members of its own instead (an empty value: without the member).
    using Members = std::map<std::string, std::string>;
    const auto body = [](const Members& own) {
        Members members{{"height", "1.8"}, {"radius", "0.25"}, {"eye_height", "1.6"}, {"crouch_height", "1.2"}, {"crouch_eye_height", "1.0"}};
        for (const auto& [name, value] : own) members[name] = value;
        std::string text;
        for (const auto& [name, value] : members) {
            if (!value.empty()) text += (text.empty() ? "\"" : ", \"") + name + "\": " + value;
        }
        return R"("body": {)" + text + "}";
    };
    REQUIRE(ParseBodySize(body({}), error).has_value());
    const auto bad = [&](const Members& own, const std::string& why) {
        CAPTURE(body(own));
        CHECK_MESSAGE(!ParseBodySize(body(own), error).has_value(), "[pvp-body-refused] " << body(own));
        CHECK_MESSAGE(error.find(why) != std::string::npos, "[pvp-body-refused] " << error);
    };
    // Nothing of it has a value of its own when the file does not write it.
    for (const std::string member : {"height", "radius", "eye_height", "crouch_height", "crouch_eye_height"}) bad({{member, ""}}, "missing member " + member);
    CHECK_FALSE_MESSAGE(object_fps_pvp::character::ParseCharacter(object_fps_pvp::test::CharacterWithout("body"), false, error).has_value(), "[pvp-body-refused] no body");
    CHECK(error == "missing member body");
    bad({{"crouch_hieght", "1.2"}}, "body takes no 'crouch_hieght'");
    bad({{"height", "0"}}, "height");
    bad({{"radius", "-0.25"}}, "radius");
    bad({{"eye_height", "1.9"}}, "an eye is above the top of its body");
    bad({{"crouch_eye_height", "1.3"}}, "an eye is above the top of its body");
    bad({{"crouch_height", "1.8"}}, "the crouched body is not shorter");
    bad({{"crouch_height", "0.4"}, {"crouch_eye_height", "0.3"}}, "a body is shorter than its two caps");
    bad({{"radius", "0.7"}}, "a body is shorter than its two caps");                                          // the crouched body is shorter than its two caps
    CHECK_MESSAGE(!ParseBodySize(R"("body": 1.8)", error).has_value(), "[pvp-body-refused] not an object");
    CHECK(ParseBodySize(body({{"crouch_height", "0.5"}, {"crouch_eye_height", "0.3"}}), error).has_value());  // exactly its caps
    CHECK(ParseBodySize(body({{"eye_height", "1.8"}}), error).has_value());                                   // exactly its top
    // The crouched walk's eye: from the crouched one to the standing one, over the crouched body's top or not.
    for (const auto& [text, height] : {std::pair{"1.0", 1.0F}, std::pair{"1.25", 1.25F}, std::pair{"1.6", 1.6F}}) {
        const auto walks = ParseBodySize(body({{"crouch_walk_eye_height", text}}), error);
        REQUIRE_MESSAGE(walks.has_value(), error);
        CHECK_MESSAGE(walks->crouchWalkEyeHeight == height, "[pvp-body-crouch-walk]");
    }
    bad({{"crouch_walk_eye_height", "0.9"}}, "the crouched walk's eye is not between");
    bad({{"crouch_walk_eye_height", "1.7"}}, "the crouched walk's eye is not between");
    bad({{"crouch_walk_eye_height", "0"}}, "crouch_walk_eye_height");
    bad({{"crouch_walk_eye_height", "1.25"}, {"crouch_height", ""}, {"crouch_eye_height", ""}}, "missing member crouch_height");
}

TEST_CASE("PvP combat rules: the damage of each part") {
    // The shipped Nailer and character (weapon.json, character.json's health).
    WeaponRules rules;
    rules.shotDamage = 25'000;
    rules.maximumShotDamage = 50'000;
    const BodyPart body{.name = "body", .permille = 1000};
    const BodyPart head{.name = "head", .permille = 2000};
    const BodyPart leg{.name = "leg", .permille = 750};
    CHECK(ShotDamage(rules, body) == 25'000);
    CHECK(ShotDamage(rules, head) == 50'000);
    CHECK(ShotDamage(rules, leg) == 18'750);
    // At most maximumShotDamage, and at most what the target has left.
    BodyPart soft = head;
    soft.permille = 5000;
    CHECK(ShotDamage(rules, soft) == rules.maximumShotDamage);
    CHECK((Hurt({.hp = 10'000}, &head, ShotDamage(rules, head)).damage == 10'000));
    // The part's share is the target's: another target's permille changes the damage, the weapon the same.
    BodyPart armoured = body;
    armoured.permille = 500;
    CHECK_MESSAGE(ShotDamage(rules, armoured) == 12'500, "[pvp-damage-target-permille]");
    // Without parts (a target of the scene): the shot damage, at most the maximum and what is left.
    CHECK_MESSAGE(ShotDamage(rules, 100'000) == 25'000, "[pvp-damage-partless]");
    WeaponRules heavy = rules;
    heavy.shotDamage = 80'000;
    CHECK_MESSAGE(ShotDamage(heavy, 100'000) == 50'000, "[pvp-damage-partless] at most the maximum");
    CHECK_MESSAGE(ShotDamage(rules, 10'000) == 10'000, "[pvp-damage-partless] at most what is left");
    CHECK(DisplayPoints(1) == 1);
    CHECK(DisplayPoints(100'000) == 100);
    CHECK(DisplayPoints(75'001) == 76);
}

TEST_CASE("PvP combat rules: a hurt takes from the HP and from the struck part's own; a lethal part's end takes the rest") {
    const BodyPart plain{.name = "body", .permille = 1000};
    const BodyPart tail{.name = "tail", .permille = 1000, .maximumHp = 30'000};
    BodyPart core = tail;
    core.lethal = true;
    // No part (a fall), and a part without HP of its own: the HP alone, never below 0.
    CHECK_MESSAGE((Hurt({100'000, 0}, nullptr, 40'000).left == HitPoints{60'000, 0}), "[lt-hurt-whole]");
    CHECK_MESSAGE((Hurt({100'000, 0}, &plain, 40'000).left == HitPoints{60'000, 0}), "[lt-hurt-whole]");
    CHECK_MESSAGE((Hurt({30'000, 0}, nullptr, 40'000).left == HitPoints{0, 0}), "[lt-hurt-whole] at most what is left");
    CHECK_MESSAGE((Hurt({30'000, 0}, nullptr, 40'000).damage == 30'000), "[lt-hurt-whole] at most what is left");
    // A part with its own: both lose the amount.
    CHECK_MESSAGE((Hurt({100'000, 30'000}, &tail, 20'000).left == HitPoints{80'000, 10'000}), "[lt-hurt-both]");
    // The part's end: it stays at 0, the character lives on, and later hits there still hurt it.
    CHECK_MESSAGE((Hurt({80'000, 10'000}, &tail, 20'000).left == HitPoints{60'000, 0}), "[lt-hurt-part-end]");
    CHECK_MESSAGE((Hurt({60'000, 0}, &tail, 20'000).left == HitPoints{40'000, 0}), "[lt-hurt-part-end]");
    // A lethal part: the same until its end, which takes the rest; the damage recorded is the amount's alone.
    CHECK_MESSAGE((Hurt({100'000, 30'000}, &core, 20'000).left == HitPoints{80'000, 10'000}), "[lt-hurt-lethal] not yet");
    const Hurting last = Hurt({80'000, 10'000}, &core, 20'000);
    CHECK_MESSAGE((last.left == HitPoints{0, 0}), "[lt-hurt-lethal]");
    CHECK_MESSAGE(last.damage == 20'000, "[lt-hurt-lethal] the damage recorded");
}

TEST_CASE("PvP combat rules: a duration in steps rounds up and is at least one") {
    constexpr std::uint64_t step64 = 15'625'000;  // 1/64 s
    CHECK(TicksFor(1.5, step64) == 96);
    CHECK(TicksFor(1.0 / 6.0, step64) == 11);  // 10.67 steps
    CHECK(TicksFor(3.0, step64) == 192);
    CHECK(TicksFor(0.0, step64) == 1);
    CHECK(TicksFor(1.0, 1'000'000'000 / 60) == 60);
}

TEST_CASE("PvP combat rules: the view looks at +Z at yaw 0, turns toward +X, and a positive pitch looks down") {
    const Math::Vec3 ahead = ViewDirection(0, 0);
    CHECK(ahead.z == doctest::Approx(1));
    const Math::Vec3 right = ViewDirection(std::numbers::pi_v<float> / 2, 0);
    CHECK(right.x == doctest::Approx(1));
    CHECK(right.z == doctest::Approx(0).epsilon(1e-6));
    const Math::Vec3 down = ViewDirection(0, 0.5F);
    CHECK(down.y < 0);
    CHECK(Math::Length(down) == doctest::Approx(1));
}

TEST_CASE("PvP combat rules: the shot's outcome and its ties") {
    const float range = 100;
    // Nothing within range: a miss at the range.
    ShotOutcome miss = ChooseShotOutcome(std::nullopt, {}, range);
    CHECK(miss.kind == ShotHitKind::Miss);
    CHECK(miss.distance == range);
    // The nearest wins.
    const std::vector<BodyHitCandidate> two{{7, 5.0F, HitPart{1}}, {3, 4.0F, HitPart{3}}};
    ShotOutcome nearest = ChooseShotOutcome(WorldHitCandidate{10.0F, 0}, two, range);
    CHECK(nearest.kind == ShotHitKind::Body);
    CHECK(nearest.target == 3);
    CHECK(nearest.part == HitPart{3});
    // A wall nearer than the players stops the shot.
    CHECK(ChooseShotOutcome(WorldHitCandidate{3.0F, 0}, two, range).kind == ShotHitKind::World);
    // A wall at the same distance as a player wins.
    CHECK(ChooseShotOutcome(WorldHitCandidate{4.0F, 0}, two, range).kind == ShotHitKind::World);
    // The world's entity the candidate names is the outcome's target (overhead-ui declaration 3.5, O8 (a')), also when
    // it wins the tie; it is not a player's hit, so no part.
    const ShotOutcome named = ChooseShotOutcome(WorldHitCandidate{4.0F, 3'100'101}, two, range);
    CHECK_MESSAGE(named.kind == ShotHitKind::World, "[pvp-target-outcome]");
    CHECK_MESSAGE(named.target == 3'100'101, "[pvp-target-outcome]");
    CHECK(named.distance == 4.0F);
    CHECK(named.part == HitPart::None);
    CHECK(ChooseShotOutcome(WorldHitCandidate{3.0F, 0}, two, range).target == 0);
    // A named world entity beyond the range is not hit.
    CHECK(ChooseShotOutcome(WorldHitCandidate{150.0F, 3'100'101}, {}, range).kind == ShotHitKind::Miss);
    CHECK(ChooseShotOutcome(WorldHitCandidate{150.0F, 3'100'101}, {}, range).target == 0);
    // Players at one distance: the lowest id, whatever the order.
    const std::vector<BodyHitCandidate> tied{{9, 6.0F, HitPart{1}}, {4, 6.0F, HitPart{1}}, {6, 6.0F, HitPart{1}}};
    CHECK(ChooseShotOutcome(std::nullopt, tied, range).target == 4);
    // Beyond the range: not hit.
    const std::vector<BodyHitCandidate> far{{1, 150.0F, HitPart{1}}};
    CHECK(ChooseShotOutcome(std::nullopt, far, range).kind == ShotHitKind::Miss);
}

TEST_CASE("PvP combat rules: the spawn farthest from the nearest enemy, ties in content order") {
    const std::vector<SpawnPoint> spawns{{{1, 0, 1}, 0}, {{19, 0, 19}, 0}, {{1, 0, 19}, 0}, {{19, 0, 1}, 0}};
    const auto all = [](const SpawnPoint&) { return true; };
    // No enemy: the first.
    CHECK(ChooseSpawn(spawns, {}, all) == std::optional<std::size_t>{0});
    // An enemy near the first: the opposite corner.
    const std::vector<Math::Vec3> enemy{{2, 0, 2}};
    CHECK(ChooseSpawn(spawns, enemy, all) == std::optional<std::size_t>{1});
    // An enemy in the middle: every corner at one distance, the first in content order.
    const std::vector<Math::Vec3> middle{{10, 0, 10}};
    CHECK(ChooseSpawn(spawns, middle, all) == std::optional<std::size_t>{0});
    // The farthest is taken: the next farthest.
    const auto notSecond = [&](const SpawnPoint& s) { return &s != &spawns[1]; };
    CHECK(ChooseSpawn(spawns, enemy, notSecond) == std::optional<std::size_t>{2});
    // None free.
    CHECK_FALSE(ChooseSpawn(spawns, enemy, [](const SpawnPoint&) { return false; }).has_value());
}
