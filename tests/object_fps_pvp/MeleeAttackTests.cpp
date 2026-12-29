// A blow of a character's own body (sim/MeleeAttack.hpp; monster-brain declaration 10.1: B6 and the measures of B13): what
// its file may not say, its steps, and whom it reaches.
#include <doctest/doctest.h>

#include "object_fps_pvp/sim/BodyParts.hpp"
#include "object_fps_pvp/sim/MeleeAttack.hpp"

#include <cmath>
#include <cstdint>
#include <fstream>
#include <map>
#include <numbers>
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
std::string File(const std::string& attacks) { return R"({"attacks": [)" + attacks + "]}"; }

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
    refused(Slam({{"name", R"("")"}}), "an attack's name is empty");
    refused(Slam() + ", " + Slam(), "another attack has the name 'slam'");
    refused(Slam({{"force", "1"}}), "attack 'slam': an attack takes no 'force'");
    for (const char* member : {"damage", "reach_metres", "arc_degrees", "windup_seconds", "recovery_seconds", "cooldown_seconds"}) {
        refused(Slam({{member, ""}}), "attack 'slam': missing member " + std::string(member));
        refused(Slam({{member, "-1"}}), "attack 'slam': " + std::string(member));
        if (std::string(member) != "damage") refused(Slam({{member, "0"}}), "attack 'slam': " + std::string(member));
    }
    refused(Slam({{"damage", "0.0005"}}), "damage is not a whole number of milli-points");
    refused(Slam({{"arc_degrees", "361"}}), "arc_degrees is above 360");
    CHECK_FALSE(ParseAttacks(R"({"attacks": {}})", error).has_value());
    CHECK_MESSAGE(error == "attacks is not an array", "[ms-refused] " << error);
    std::string many;
    for (int i = 0; i < 256; ++i) many += (i == 0 ? "" : ", ") + Slam({{"name", "\"a" + std::to_string(i) + "\""}});
    refused(many, "attacks does not have 1 to 255 attacks");
}

TEST_CASE("PvP attacks: the shipped spirit's slam reads") {
    std::ifstream file(std::string(PVP_CONTENT_ROOT) + "/characters/hooded_spirit/character.json");
    REQUIRE(file);
    std::stringstream text;
    text << file.rdbuf();
    std::string error;
    const auto attacks = ParseAttacks(text.str(), error);
    REQUIRE_MESSAGE(attacks.has_value(), error);
    CHECK(attacks->front().name == "slam");
}

TEST_CASE("PvP attacks: it strikes a windup after it began, is over a recovery later, and may begin again a cooldown after it began") {
    const AttackSteps steps = StepsOf(Read(), 15'625'000);
    CHECK_MESSAGE(steps.strike == 52U, "[ms-steps] 0.8 s: 51.2 steps");
    CHECK_MESSAGE(steps.over == 52U + 39U, "[ms-steps] 0.6 s more: 38.4 steps");
    CHECK_MESSAGE(steps.ready == 128U, "[ms-steps] 2 s from its begin");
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

TEST_CASE("PvP attacks: a part takes its share of the damage") {
    CHECK_MESSAGE(AttackDamage(Read(), BodyPart{.name = "body", .permille = 1000}) == 25'000U, "[ms-damage]");
    CHECK_MESSAGE(AttackDamage(Read(), BodyPart{.name = "leg", .permille = 750}) == 18'750U, "[ms-damage]");
}
