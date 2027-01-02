// A blow of a character's own body (sim/MeleeAttack.hpp; monster-brain declaration 10.1: B6 and the measures of B13): what
// its file may not say, its steps, and whom it reaches.
#include <doctest/doctest.h>

#include "world/CharacterFileSupport.hpp"

#include "object_fps_pvp/character/CharacterDefinition.hpp"
#include "object_fps_pvp/sim/BodyParts.hpp"
#include "object_fps_pvp/sim/MeleeAttack.hpp"

#include <cmath>
#include <cstdint>
#include <fstream>
#include <map>
#include <numbers>
#include <optional>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace {
using namespace object_fps_pvp::sim;
using GYO::Engine::Math::Vec3;

using Members = std::map<std::string, std::string>;
// An attack: a slam with own's members in place of its own (an empty value: without the member).
std::string Slam(const Members& own = {}) {
    Members members{{"name", R"("slam")"},         {"damage", "25"},          {"reach_metres", "1"},    {"arc_degrees", "60"},
                    {"windup_seconds", "0.8"}, {"recovery_seconds", "0.6"}, {"cooldown_seconds", "2"}};
    for (const auto& [name, value] : own) members[name] = value;
    std::string text;
    for (const auto& [name, value] : members) {
        if (!value.empty()) text += (text.empty() ? "\"" : ", \"") + name + "\": " + value;
    }
    return "{" + text + "}";
}
// The attacks of a character of these three parts whose file has the list given.
std::optional<std::vector<MeleeAttack>> ParseAttacks(const std::string& list, std::string& error) {
    const auto kind = object_fps_pvp::character::ParseCharacter(
        object_fps_pvp::test::CharacterWith(R"("health": {"maximum_hp": 1, "parts": [{"name": "body", "permille": 1000}, {"name": "fist", "permille": 500},
            {"name": "core", "permille": 2000}]}, "attacks": )" + list),
        false, error);
    return kind ? std::optional(kind->attacks) : std::nullopt;
}
std::string File(const std::string& attacks) { return "[" + attacks + "]"; }

MeleeAttack Read(const Members& own = {}) {
    std::string error;
    const auto attacks = ParseAttacks(File(Slam(own)), error);
    REQUIRE_MESSAGE(attacks.has_value(), error);
    return attacks->front();
}

constexpr float kDegree = std::numbers::pi_v<float> / 180.0F;
constexpr UprightBody kStriker{{0.0F, 0.0F, 0.0F}, 1.5F, 0.5F};
// A body a gap from the striker's, at an angle from +Z.
UprightBody At(const float gap, const float degrees, const float up = 0.0F) {
    const float metres = gap + 0.75F;
    return {{metres * std::sin(degrees * kDegree), up, metres * std::cos(degrees * kDegree)}, 1.8F, 0.25F};
}
} // namespace

TEST_CASE("PvP attacks: an attack reads as it is written, in the file's order; what it may not say is refused, naming it") {
    std::string error;
    const auto two = ParseAttacks(File(Slam() + ", " + Slam({{"name", R"("poke")"}, {"damage", "0.5"}, {"arc_degrees", "360"}})), error);
    REQUIRE_MESSAGE(two.has_value(), error);
    REQUIRE(two->size() == 2U);
    CHECK_MESSAGE(two->at(0) == (MeleeAttack{"slam", 25'000, 1.0F, 60.0F, 0.8, 0.6, 2.0}), "[ms-read]");
    CHECK_MESSAGE((two->at(1).name == "poke" && two->at(1).damage == 500U && two->at(1).arcDegrees == 360.0F), "[ms-read]");

    const auto refused = [&error](const std::string& attacks, const std::string& why) {
        CAPTURE(attacks);
        CHECK_FALSE_MESSAGE(ParseAttacks(File(attacks), error).has_value(), "[ms-refused]");
        CHECK_MESSAGE(error.find(why) != std::string::npos, "[ms-refused] expected '" << why << "', read: " << error);
    };
    refused("", "attacks does not have 1 to 255 attacks");
    refused(Slam({{"name", ""}}), "missing member name");
    refused(Slam({{"name", R"("")"}}), "attacks[0].name is empty");
    refused(Slam() + ", " + Slam(), "attacks: two are named 'slam'");
    refused(Slam({{"force", "1"}}), "attacks[0] takes no 'force'");
    for (const char* member : {"damage", "reach_metres", "arc_degrees", "windup_seconds", "recovery_seconds", "cooldown_seconds"}) {
        // An arc is one by its angle: without it, it is of no shape.
        refused(Slam({{member, ""}}), std::string(member) == "arc_degrees" ? "attacks[0] names 0 of arc_degrees, radius_metres, width_metres and flies"
                                                                          : "missing member " + std::string(member) + " in attacks[0]");
        refused(Slam({{member, "-1"}}), "attacks[0]." + std::string(member));
        if (std::string(member) != "damage") refused(Slam({{member, "0"}}), "attacks[0]." + std::string(member));
    }
    refused(Slam({{"damage", "0.0005"}}), "damage is not a whole number of milli-points");
    refused(Slam({{"arc_degrees", "361"}}), "arc_degrees is not above 0 and at most 360");
    // The effects it gives, as an item's.
    const MeleeAttack gives = Read({{"gives", R"([{"effect": "bleeding"}, {"effect": "lame", "seconds": 1.5}])"}});
    REQUIRE_MESSAGE(gives.gives.size() == 2U, "[mg-read]");
    CHECK_MESSAGE((gives.gives[0].effect.id == "bleeding" && !gives.gives[0].seconds), "[mg-read]");
    CHECK_MESSAGE((gives.gives[1].effect.id == "lame" && gives.gives[1].seconds == 1.5), "[mg-read]");
    CHECK_MESSAGE(Read().gives.empty(), "[mg-read] none written");
    for (const auto& [text, why] : std::vector<std::pair<std::string, std::string>>{
             {"[]", "gives"},
             {R"({"effect": "bleeding"})", "gives"},
             {R"([{"effect": "bleeding"}, {"effect": "bleeding"}])", "gives the effect 'bleeding' twice"},
             {R"([{"seconds": 1}])", "effect"},
             {R"([{"effect": "bleeding", "seconds": 0}])", "gives[0].seconds is not above 0 and at most a day"},
             {R"([{"effect": "bleeding", "seconds": 86401}])", "gives[0].seconds is not above 0 and at most a day"},
             {R"([{"effect": "bleeding", "chance": 1}])", "chance"}}) {
        refused(Slam() + ", " + Slam({{"name", R"("bite")"}, {"gives", text}}), "attacks[1]");
        CHECK_MESSAGE(error.find(why) != std::string::npos, "[mg-refused] expected '" << why << "', read: " << error);
    }
    CHECK_FALSE(ParseAttacks("{}", error).has_value());
    CHECK_MESSAGE(error == "attacks is not an array", "[ms-refused] " << error);
    std::string many;
    for (int i = 0; i < 256; ++i) many += (i == 0 ? "" : ", ") + Slam({{"name", "\"a" + std::to_string(i) + "\""}});
    refused(many, "attacks does not have 1 to 255 attacks");
}

TEST_CASE("PvP attacks: a bolt reads as it is written, its way chosen before it strikes; each shape takes its own members alone") {
    const auto flies = [](const std::string& member = "", const std::string& value = "") {
        Members members{{"metres", "12"}, {"metres_per_second", "10"}, {"radius_metres", "0.2"}, {"from_height_metres", "1.15"}};
        if (!member.empty()) members[member] = value;
        std::string text;
        for (const auto& [name, said] : members) {
            if (!said.empty()) text += (text.empty() ? "\"" : ", \"") + name + "\": " + said;
        }
        return "{" + text + "}";
    };
    const auto hex = [&](const Members& own = {}) {
        Members members{{"arc_degrees", ""}, {"lock_seconds", "0.3"}, {"lead", "0.5"}, {"flies", flies()}};
        for (const auto& [name, value] : own) members[name] = value;
        return members;
    };
    const MeleeAttack read = Read(hex());
    CHECK_MESSAGE(read.shape == AttackShape::Bolt, "[pbolt-read]");
    REQUIRE_MESSAGE(read.bolt.has_value(), "[pbolt-read]");
    CHECK_MESSAGE(*read.bolt == (BoltThrow{0.3, 0.5F, {12.0F, 10.0F, 0.2F, 1.15F}}), "[pbolt-read]");
    const AttackSteps steps = StepsOf(read, 15'625'000);
    CHECK_MESSAGE(steps.locks == 52U - 20U, "[pbolt-read] 0.3 s before it strikes: 19.2 steps");
    const AttackSteps early = StepsOf(Read(hex({{"lock_seconds", "0.799"}})), 15'625'000);
    CHECK_MESSAGE((early.strike == 52U && early.locks == 1U), "[pbolt-lock-early] 0.799 s are 52 steps too: not as it begins");
    for (const char* lead : {"0", "1"}) CHECK_MESSAGE(Read(hex({{"lead", lead}})).bolt.has_value(), "[pbolt-read] " << lead);
    CHECK_MESSAGE(!Read().bolt.has_value(), "[pbolt-read] a blow throws nothing");

    const auto refused = [](const Members& own, const std::string& why) {
        std::string error;
        CHECK_FALSE_MESSAGE(ParseAttacks(File(Slam(own)), error).has_value(), "[pbolt-refused] " << why);
        CHECK_MESSAGE(error.find(why) != std::string::npos, "[pbolt-refused] expected '" << why << "', read: " << error);
    };
    for (const char* member : {"lock_seconds", "lead"}) refused(hex({{member, ""}}), "missing member " + std::string(member) + " in attacks[0]");
    // A bolt is one by how it flies: without it, it is of no shape.
    refused(hex({{"flies", ""}}), "attacks[0] names 0 of arc_degrees, radius_metres, width_metres and flies");
    for (const char* member : {"metres", "metres_per_second", "radius_metres", "from_height_metres"}) {
        refused(hex({{"flies", flies(member)}}), "missing member " + std::string(member) + " in attacks[0].flies");
        for (const char* value : {"0", "-1"}) refused(hex({{"flies", flies(member, value)}}), "attacks[0].flies." + std::string(member) + " is not a finite positive number");
    }
    refused(hex({{"flies", flies("gravity", "1")}}), "attacks[0].flies takes no 'gravity'");
    refused(hex({{"lock_seconds", "0"}}), "lock_seconds is not a finite positive number");
    refused(hex({{"lock_seconds", "0.8"}}), "lock_seconds is not shorter than windup_seconds");
    refused(hex({{"lead", "1.1"}}), "lead is not from 0 to 1");
    refused(hex({{"lead", "-0.1"}}), "lead is not from 0 to 1");
    for (const auto& [member, value] : Members{{"arc_degrees", "60"}, {"radius_metres", "1"}, {"width_metres", "1"}}) {
        refused(hex({{member, value}}), "names 2 of arc_degrees, radius_metres, width_metres and flies: exactly one");
    }
    for (const auto& [member, value] : Members{{"height_metres", "1"}, {"aim", R"("target")"}, {"landings", "1"}, {"moves", "[]"}, {"facing_degrees", "60"}}) {
        refused(hex({{member, value}}), member + " goes with radius_metres, not with flies");
    }
    refused(hex({{"exposes", R"({"part": "core", "seconds": 0.5})"}}), "exposes goes with arc_degrees, radius_metres and width_metres, not with flies");
    const Members circle{{"arc_degrees", ""}, {"radius_metres", "1"}, {"height_metres", "2"}};
    const Members box{{"arc_degrees", ""}, {"width_metres", "1"}, {"height_metres", "2"}};
    for (const auto& [by, shape] : std::map<std::string, Members>{{"arc_degrees", {}}, {"radius_metres", circle}, {"width_metres", box}}) {
        for (const auto& [member, value] : Members{{"lock_seconds", "0.3"}, {"lead", "1"}, {"flies", flies()}}) {
            Members own = shape;
            own[member] = value;
            refused(own, member == "flies" ? "names 2 of arc_degrees, radius_metres, width_metres and flies: exactly one" : member + " goes with flies, not with " + by);
        }
    }
}

TEST_CASE("PvP attacks: the shipped spirit's slam reads") {
    std::ifstream file(std::string(PVP_CONTENT_ROOT) + "/characters/hooded_spirit/character.json");
    REQUIRE(file);
    std::stringstream text;
    text << file.rdbuf();
    std::string error;
    const auto spirit = object_fps_pvp::character::ParseCharacter(text.str(), false, error);
    REQUIRE_MESSAGE(spirit.has_value(), error);
    CHECK(spirit->attacks.front().name == "slam");
}

TEST_CASE("PvP attacks: it strikes a windup after it began, is over a recovery later, and may begin again a cooldown after it began") {
    const AttackSteps steps = StepsOf(Read(), 15'625'000);
    CHECK_MESSAGE(steps.strike == 52U, "[ms-steps] 0.8 s: 51.2 steps");
    CHECK_MESSAGE(steps.over == 52U + 39U, "[ms-steps] 0.6 s more: 38.4 steps");
    CHECK_MESSAGE(steps.ready == 128U, "[ms-steps] 2 s from its begin");
    CHECK_MESSAGE(steps.covers == steps.strike, "[ms-steps-covers] it exposes nothing");
    const AttackSteps exposing = StepsOf(Read({{"exposes", R"({"part": "core", "seconds": 0.5})"}}), 15'625'000);
    CHECK_MESSAGE(exposing.strike == 52U, "[ms-steps-covers]");
    CHECK_MESSAGE(exposing.covers == 52U + 32U, "[ms-steps-covers] 0.5 s after it strikes");
}

TEST_CASE("PvP attacks: it reaches a body near enough, in its arc and at its height, measured between their surfaces") {
    const MeleeAttack slam = Read();
    CHECK_MESSAGE(GapBetween(kStriker, At(0.4F, 90.0F)) == doctest::Approx(0.4F), "[ms-gap]");
    CHECK_MESSAGE(GapBetween(kStriker, At(-0.3F, 0.0F)) == 0.0F, "[ms-gap] into one another");
    CHECK_MESSAGE(GapBetween(kStriker, At(0.4F, 0.0F, 5.0F)) == doctest::Approx(0.4F), "[ms-gap] over the ground");
    const auto reaches = [&](const UprightBody& body, const float yaw = 0.0F) { return Reaches(slam, kStriker, yaw, body); };
    CHECK_MESSAGE(reaches(At(0.99F, 0.0F)), "[ms-reach]");
    CHECK_MESSAGE(!reaches(At(1.01F, 0.0F)), "[ms-reach]");
    CHECK_MESSAGE(Aimed(slam, kStriker, 0.0F, At(5.0F, 0.0F)), "[ms-aimed] however far");
    for (const float side : {1.0F, -1.0F}) {
        CHECK_MESSAGE(reaches(At(0.5F, side * 29.0F)), "[ms-arc]");
        CHECK_MESSAGE(!reaches(At(0.5F, side * 31.0F)), "[ms-arc]");
        CHECK_MESSAGE(!Aimed(slam, kStriker, 0.0F, At(0.5F, side * 31.0F)), "[ms-aimed]");
        // As it is turned: also over the back, where the angles come round.
        CHECK_MESSAGE(reaches(At(0.5F, side * 170.0F), side * -170.0F * kDegree), "[ms-arc] 20 degrees apart");
        CHECK_MESSAGE(!reaches(At(0.5F, side * 160.0F), side * -160.0F * kDegree), "[ms-arc] 40 degrees apart");
    }
    CHECK_MESSAGE(!reaches(At(0.5F, 180.0F)), "[ms-arc] behind it");
    CHECK_MESSAGE(Reaches(Read({{"arc_degrees", "360"}}), kStriker, 0.0F, At(0.5F, 180.0F)), "[ms-arc] all round");
    CHECK_MESSAGE(reaches({{0.0F, 0.0F, 0.0F}, 1.8F, 0.25F}, 2.0F), "[ms-arc] in one place: at any side");
    // Their heights must meet: 1.5 m of it, 1.8 m of the other.
    CHECK_MESSAGE(reaches(At(0.5F, 0.0F, 1.49F)), "[ms-height]");
    CHECK_MESSAGE(!reaches(At(0.5F, 0.0F, 1.5F)), "[ms-height] over it");
    CHECK_MESSAGE(reaches(At(0.5F, 0.0F, -1.79F)), "[ms-height]");
    CHECK_MESSAGE(!reaches(At(0.5F, 0.0F, -1.8F)), "[ms-height] under it");
}

namespace {
const std::string kMove = R"({"part": "fist", "landing": 1, "offset": [0, 1, 0.5], "above_metres": 3, "drop_seconds": 0.2, "return_seconds": 0.4})";
// The slam as a circle, or as a box, with own's members over that.
Members Landing(const std::string& shape, const Members& own = {}) {
    Members members{{"arc_degrees", ""}, {"height_metres", "2"}, {"reach_metres", "6"}};
    members[shape == "circle" ? "radius_metres" : "width_metres"] = "3";
    for (const auto& [name, value] : own) members[name] = value;
    return members;
}
} // namespace

TEST_CASE("PvP attacks: one with landings reads as it is written, its shape told by its measure") {
    const MeleeAttack arc = Read();
    CHECK_MESSAGE((arc.shape == AttackShape::Arc && arc.landings == 0 && arc.moves.empty() && !arc.exposes), "[pb-read]");
    const MeleeAttack circle = Read(Landing("circle", {{"aim", R"("turns")"}, {"landings", "2"}, {"moves", "[" + kMove + "]"},
                                                       {"exposes", R"({"part": "core", "seconds": 0.6})"}}));
    CHECK_MESSAGE((circle.shape == AttackShape::Circle && circle.radiusMetres == 3.0F && circle.heightMetres == 2.0F), "[pb-read]");
    CHECK_MESSAGE((circle.aim == AttackAim::Turns && circle.landings == 2), "[pb-read]");
    REQUIRE(circle.moves.size() == 1U);
    CHECK_MESSAGE(circle.moves.front() == (PartMove{HitPart{2}, 0, {0.0F, 1.0F, 0.5F}, 3.0F, 0.2, 0.4}), "[pb-read] the first landing is 1 in the file");
    CHECK_MESSAGE(circle.exposes == (Exposure{HitPart{3}, 0.6}), "[pb-read]");
    // As long as the time it is in, at most.
    const MeleeAttack longest = Read(Landing("circle", {{"moves", R"([{"part": "fist", "landing": 1, "offset": [0, 1, 0.5], "above_metres": 3,
        "drop_seconds": 0.8, "return_seconds": 0.6}])"}}));
    REQUIRE(longest.moves.size() == 1U);
    CHECK_MESSAGE((longest.moves.front().dropSeconds == 0.8 && longest.moves.front().returnSeconds == 0.6), "[pb-read-longest]");
    const MeleeAttack box = Read(Landing("box"));
    CHECK_MESSAGE((box.shape == AttackShape::Box && box.widthMetres == 3.0F && box.aim == AttackAim::Target && box.landings == 1), "[pb-read] one, at its target");
    CHECK_MESSAGE(Read({{"exposes", R"({"part": "core", "seconds": 0.6})"}}).exposes.has_value(), "[pb-read] an arc may too");
    for (const char* shape : {"circle", "box"}) {
        CAPTURE(shape);
        CHECK_MESSAGE(!Read(Landing(shape)).facingDegrees.has_value(), "[mb-facing-read] unsaid");
        CHECK_MESSAGE(Read(Landing(shape, {{"facing_degrees", "360"}})).facingDegrees == 360.0F, "[mb-facing-read]");
    }
}

TEST_CASE("PvP attacks: one with landings may be aimed at any side, or if it says so only to its front") {
    // So far to either side of the way it is turned, also where that is across the half turn.
    for (const char* shape : {"circle", "box"}) {
        CAPTURE(shape);
        const MeleeAttack anywhere = Read(Landing(shape)), front = Read(Landing(shape, {{"facing_degrees", "60"}}));
        for (const float yaw : {0.0F, 170.0F, -100.0F}) {
            CAPTURE(yaw);
            const auto aimed = [&](const MeleeAttack& attack, const float aside) { return Aimed(attack, kStriker, yaw * kDegree, At(1.0F, yaw + aside)); };
            for (const float aside : {0.0F, 29.0F, -29.0F}) CHECK_MESSAGE((aimed(anywhere, aside) && aimed(front, aside)), "[mb-facing] " << aside);
            for (const float aside : {31.0F, -31.0F, 180.0F}) CHECK_MESSAGE((aimed(anywhere, aside) && !aimed(front, aside)), "[mb-facing] " << aside);
        }
        CHECK_MESSAGE(Aimed(front, kStriker, 1.0F, {kStriker.feet, 1.8F, 0.25F}), "[mb-facing] one right under or over it is at any side");
        CHECK_MESSAGE(!Aimed(front, kStriker, 0.0F, At(6.0F, 0.0F)), "[mb-facing] and it reaches no farther");
    }
}

TEST_CASE("PvP attacks: what one with landings may not say is refused, naming it") {
    std::string error;
    const auto refused = [&error](const Members& own, const std::string& why) {
        CAPTURE(why);
        CHECK_FALSE_MESSAGE(ParseAttacks(File(Slam(own)), error).has_value(), "[pb-refused]");
        CHECK_MESSAGE((error.find("attacks[0]") != std::string::npos && error.find(why) != std::string::npos), "[pb-refused] read: " << error);
    };
    // The shape was a member of its own (version 17).
    refused({{"shape", R"("arc")"}}, "attacks[0] takes no 'shape'");
    // It is of one shape,
    for (const char* member : {"radius_metres", "width_metres"}) refused({{member, "1"}}, "names 2 of arc_degrees, radius_metres, width_metres and flies: exactly one");
    refused(Landing("circle", {{"arc_degrees", "60"}}), "names 2 of");
    refused(Landing("circle", {{"width_metres", "1"}}), "names 2 of");
    refused(Landing("box", {{"radius_metres", "1"}}), "names 2 of");
    refused(Landing("circle", {{"radius_metres", ""}}), "names 0 of");
    refused(Landing("box", {{"width_metres", ""}}), "names 0 of");
    // and says nothing that is only of others.
    refused({{"height_metres", "1"}}, "height_metres goes with radius_metres, not with arc_degrees");
    refused({{"landings", "1"}}, "landings goes with radius_metres, not with arc_degrees");
    refused({{"aim", R"("target")"}}, "aim goes with radius_metres, not with arc_degrees");
    refused({{"moves", "[" + kMove + "]"}}, "moves goes with radius_metres, not with arc_degrees");
    for (const auto& [shape, member] : std::vector<std::pair<std::string, std::string>>{
             {"circle", "radius_metres"}, {"circle", "height_metres"}, {"box", "width_metres"}, {"box", "height_metres"}}) {
        if (member == "height_metres") refused(Landing(shape, {{member, ""}}), "missing member " + member);
        refused(Landing(shape, {{member, "0"}}), member);
    }
    refused({{"facing_degrees", "60"}}, "facing_degrees goes with radius_metres, not with arc_degrees");
    for (const char* shape : {"circle", "box"}) {
        for (const char* degrees : {"0", "-60", "361"}) refused(Landing(shape, {{"facing_degrees", degrees}}), "facing_degrees is not above 0 and at most 360");
    }
    refused(Landing("circle", {{"aim", R"("all")"}}), "aim is not 'target' or 'turns'");
    refused(Landing("circle", {{"aim", R"("turns")"}, {"landings", "0"}}), "landings is not a whole number from 1 to 4");
    refused(Landing("circle", {{"aim", R"("turns")"}, {"landings", "5"}}), "landings is not a whole number from 1 to 4");
    refused(Landing("circle", {{"aim", R"("turns")"}, {"landings", "1.5"}}), "landings");
    refused(Landing("circle", {{"landings", "2"}}), "several landings at one target");
    // A move.
    const auto moving = [&](const std::string& from, const std::string& to, const std::string& why) {
        std::string move = kMove;
        const auto at = move.find(from);
        REQUIRE(at != std::string::npos);
        refused(Landing("circle", {{"moves", "[" + move.replace(at, from.size(), to) + "]"}}), why);
    };
    moving(R"("fist")", R"("tail")", "moves[0].part: the character has no part 'tail'");
    moving(R"("landing": 1)", R"("landing": 2)", "moves the part 'fist' for a landing it does not have");
    moving(R"("landing": 1)", R"("landing": 0)", "landing is not a whole number from 1 to 4");
    moving(R"("landing": 1)", R"("landing": 1.5)", "landing");
    moving(R"([0, 1, 0.5])", "[0, 1]", "offset is three numbers");
    moving(R"([0, 1, 0.5])", R"([0, 1, "far"])", "offset");
    moving(R"("above_metres": 3)", R"("above_metres": -1)", "above_metres");
    for (const std::string seconds : {"0", "-0.1"}) {
        moving(R"("drop_seconds": 0.2)", R"("drop_seconds": )" + seconds, "drop_seconds is not a finite positive number");
        moving(R"("return_seconds": 0.4)", R"("return_seconds": )" + seconds, "return_seconds is not a finite positive number");
    }
    for (const auto& [written, member] : std::vector<std::pair<std::string, std::string>>{{R"("part": "fist", )", "part"},
                                                                                          {R"("landing": 1, )", "landing"},
                                                                                          {R"("offset": [0, 1, 0.5], )", "offset"},
                                                                                          {R"("above_metres": 3, )", "above_metres"},
                                                                                          {R"("drop_seconds": 0.2, )", "drop_seconds"},
                                                                                          {R"(, "return_seconds": 0.4)", "return_seconds"}}) {
        moving(written, "", "missing member " + member);
    }
    moving(R"("drop_seconds": 0.2)", R"("drop_seconds": 0.9)", "drop_seconds is longer than windup_seconds");
    moving(R"("return_seconds": 0.4)", R"("return_seconds": 0.7)", "return_seconds is longer than recovery_seconds");
    moving(R"("part")", R"("speed": 1, "part")", "moves[0] takes no 'speed'");
    refused(Landing("circle", {{"moves", "[" + kMove + ", " + kMove + "]"}}), "moves: two are named 'fist'");
    refused(Landing("circle", {{"moves", "{}"}}), "moves is not an array");
    // What it exposes, of any shape.
    refused({{"exposes", R"({"part": "tail", "seconds": 0.5})"}}, "exposes.part: the character has no part 'tail'");
    refused({{"exposes", R"({"part": "core", "seconds": 0.7})"}}, "exposes a part for longer than recovery_seconds");
    refused({{"exposes", R"({"part": "core", "seconds": 0})"}}, "exposes.seconds is not a finite positive number");
    refused({{"exposes", R"({"part": "core"})"}}, "missing member seconds");
    refused({{"exposes", R"({"seconds": 0.5})"}}, "missing member part");
    refused({{"exposes", R"({"part": "core", "seconds": 0.5, "most": 1})"}}, "exposes takes no 'most'");
}

TEST_CASE("PvP attacks: a circle covers whose feet are within it, at its height, whoever deals it") {
    const MeleeAttack circle = Read(Landing("circle"));
    const Vec3 landing{4.0F, 1.0F, 4.0F};
    const auto covers = [&](const Vec3& feet) { return Covers(circle, kStriker, landing, {feet, 1.8F, 0.25F}); };
    for (const float side : {1.0F, -1.0F}) {
        CHECK_MESSAGE(covers({4.0F + side * 2.99F, 1.0F, 4.0F}), "[pb-circle]");
        CHECK_MESSAGE(!covers({4.0F + side * 3.01F, 1.0F, 4.0F}), "[pb-circle] its feet, not its side");
        CHECK_MESSAGE(covers({4.0F, 1.0F, 4.0F + side * 2.99F}), "[pb-circle]");
        CHECK_MESSAGE(!covers({4.0F, 1.0F, 4.0F + side * 3.01F}), "[pb-circle]");
    }
    CHECK_MESSAGE(covers({4.0F, 2.99F, 4.0F}), "[pb-circle-height]");
    CHECK_MESSAGE(!covers({4.0F, 3.01F, 4.0F}), "[pb-circle-height] over it");
    CHECK_MESSAGE(covers({4.0F, -0.79F, 4.0F}), "[pb-circle-height]");
    CHECK_MESSAGE(!covers({4.0F, -0.81F, 4.0F}), "[pb-circle-height] under it");
    CHECK_MESSAGE(Aimed(circle, kStriker, 0.0F, {{6.49F, 9.0F, 0.0F}, 1.8F, 0.25F}), "[pb-within] from its surface to the other's middle, at any height");
    CHECK_MESSAGE(!Aimed(circle, kStriker, 0.0F, {{6.51F, 0.0F, 0.0F}, 1.8F, 0.25F}), "[pb-within]");
    const Vec3 ground{1.0F, 0.5F, 2.0F};
    const Vec3 lands = LandingFor(circle, kStriker, 0.0F, ground);
    CHECK_MESSAGE((lands.x == ground.x && lands.y == ground.y && lands.z == ground.z), "[pb-circle] where it is aimed");
}

TEST_CASE("PvP attacks: a box goes from the striker's feet toward whom it is aimed at, as far as it reaches") {
    const MeleeAttack box = Read(Landing("box"));
    // On a floor of its own, aimed over a floor under it: it stays at its own height.
    const UprightBody striker{{1.0F, 2.0F, -1.0F}, 1.5F, 0.5F};
    for (const float degrees : {0.0F, 37.0F, 90.0F, 200.0F, -75.0F}) {
        CAPTURE(degrees);
        const float sine = std::sin(degrees * kDegree), cosine = std::cos(degrees * kDegree);
        const auto place = [&](const float along, const float across, const float up = 0.0F) {
            return Vec3{1.0F + along * sine + across * cosine, 2.0F + up, -1.0F + along * cosine - across * sine};
        };
        const Vec3 landing = LandingFor(box, striker, 1.0F, place(2.0F, 0.0F, -5.0F));
        CHECK_MESSAGE(landing.x == doctest::Approx(place(6.5F, 0.0F).x), "[pb-box-end]");
        CHECK_MESSAGE(landing.y == 2.0F, "[pb-box-end]");
        CHECK_MESSAGE(landing.z == doctest::Approx(place(6.5F, 0.0F).z), "[pb-box-end]");
        const auto covers = [&](const Vec3& feet) { return Covers(box, striker, landing, {feet, 1.8F, 0.25F}); };
        for (const float side : {1.0F, -1.0F}) {
            CHECK_MESSAGE(covers(place(3.0F, side * 1.49F)), "[pb-box-width]");
            CHECK_MESSAGE(!covers(place(3.0F, side * 1.51F)), "[pb-box-width]");
        }
        CHECK_MESSAGE(covers(place(6.49F, 0.0F)), "[pb-box-length]");
        CHECK_MESSAGE(!covers(place(6.51F, 0.0F)), "[pb-box-length]");
        CHECK_MESSAGE(covers(place(0.01F, 0.0F)), "[pb-box-length]");
        CHECK_MESSAGE(!covers(place(-0.01F, 0.0F)), "[pb-box-length] behind it");
        CHECK_MESSAGE(covers(place(3.0F, 0.0F, 1.99F)), "[pb-box-height]");
        CHECK_MESSAGE(!covers(place(3.0F, 0.0F, 2.01F)), "[pb-box-height] over it");
        CHECK_MESSAGE(!covers(place(3.0F, 0.0F, -1.81F)), "[pb-box-height] under it");
        // Whoever may be aimed at and stays is struck: also from as far as it may be.
        const UprightBody farthest{place(6.499F, 0.0F), 1.8F, 0.25F};
        CHECK_MESSAGE(Aimed(box, striker, 0.0F, farthest), "[pb-box-farthest]");
        CHECK_MESSAGE(Covers(box, striker, LandingFor(box, striker, 0.0F, farthest.feet), farthest), "[pb-box-farthest]");
        CHECK_MESSAGE(!Aimed(box, striker, 0.0F, {place(6.501F, 0.0F), 1.8F, 0.25F}), "[pb-box-farthest]");
        CHECK_MESSAGE(!Aimed(box, striker, 0.0F, {place(3.0F, 0.0F, 2.01F), 1.8F, 0.25F}), "[pb-box-height] nor aimed at");
    }
    const Vec3 turned = LandingFor(box, striker, 90.0F * kDegree, striker.feet);
    CHECK_MESSAGE(turned.x == doctest::Approx(7.5F), "[pb-box-over] in one place: the way it is turned");
    CHECK_MESSAGE(turned.z == doctest::Approx(-1.0F), "[pb-box-over]");
}

TEST_CASE("PvP attacks: the edge of the ground an attack covers is in it; a box that goes nowhere covers none") {
    const auto circle = GroundCovered(Read(Landing("circle")), kStriker.feet, {4.0F, 0.0F, 4.0F});
    REQUIRE(circle.has_value());
    CHECK_MESSAGE(circle->Holds({7.0F, 0.0F, 4.0F}), "[pb-ground-edge]");
    CHECK_MESSAGE(circle->Holds({4.0F, 0.0F, 1.0F}), "[pb-ground-edge]");
    const MeleeAttack box = Read(Landing("box"));
    const auto ground = GroundCovered(box, kStriker.feet, {0.0F, 0.0F, 6.5F});
    REQUIRE(ground.has_value());
    for (const Vec3& place : {Vec3{0.0F, 0.0F, 6.5F}, Vec3{0.0F, 0.0F, 0.0F}, Vec3{1.5F, 0.0F, 3.0F}, Vec3{-1.5F, 0.0F, 3.0F}}) {
        CAPTURE(place.x);
        CAPTURE(place.z);
        CHECK_MESSAGE(ground->Holds(place), "[pb-ground-edge]");
    }
    CHECK_MESSAGE(!GroundCovered(box, kStriker.feet, kStriker.feet).has_value(), "[pb-ground-none]");
}

TEST_CASE("PvP attacks: a part takes its share of the damage") {
    CHECK_MESSAGE(AttackDamage(Read(), BodyPart{.name = "body", .permille = 1000}) == 25'000U, "[ms-damage]");
    CHECK_MESSAGE(AttackDamage(Read(), BodyPart{.name = "leg", .permille = 750}) == 18'750U, "[ms-damage]");
}
