// How a body drawn as blocks looks (present/BlockBodies.hpp; monster-body declaration 4.6, K12): the shipped settings,
// what the file may not say, and the colours of a block's faces.
#include <doctest/doctest.h>

#include "object_fps_pvp/present/BlockBodies.hpp"

#include <array>
#include <fstream>
#include <optional>
#include <sstream>
#include <string>

namespace {
using namespace object_fps_pvp::present;
using GYO::Engine::Math::Vec3;

constexpr Vec3 kColor{0.2F, 0.4F, 0.8F};
const BlockBodySettings kSettings{BlockBodySettings::Faces{1.5F, 1.0F, 0.5F, 0.25F}, BlockBodySettings::Hit{0.5F, 0.1},
                                  BlockBodySettings::Windup{{1.0F, 0.0F, 0.0F}, 0.75F}, BlockBodySettings::Covered{0.5F},
                                  std::nullopt, BlockBodySettings::Dead{0.25F}};
} // namespace

TEST_CASE("PvP block bodies: the shipped settings read and write every part; what is out of its range or unknown does not") {
    std::ifstream file(std::string(PVP_CONTENT_ROOT) + "/ui/block_bodies.json");
    REQUIRE(file);
    std::stringstream text;
    text << file.rdbuf();
    std::string error;
    const auto shipped = ParseBlockBodySettings(text.str(), error);
    REQUIRE_MESSAGE(shipped.has_value(), error);
    CHECK(LeftOut(*shipped).empty());
    const auto refused = [&error](const std::string& json, const std::string& why) {
        CHECK_FALSE_MESSAGE(ParseBlockBodySettings(json, error).has_value(), "[mb-look-refused] " << json);
        CHECK_MESSAGE(error.find(why) != std::string::npos, "[mb-look-refused] " << error);
    };
    refused(R"({"version": 1})", "unsupported version");
    refused(R"({"version": 2, "glow": 1})", "glow");
    refused(R"({"version": 2, "faces": {"top": 1, "side": 1, "front": 1}})", "bottom");
    refused(R"({"version": 2, "faces": {"top": -1, "side": 1, "front": 1, "bottom": 1}})", "top");
    refused(R"({"version": 2, "hit": {"lighten": 1.5, "seconds": 0.1}})", "lighten");
    refused(R"({"version": 2, "hit": {"lighten": 0.5, "seconds": -1}})", "seconds");
    refused(R"({"version": 2, "hit": {"lighten": 0.5, "seconds": 0}})", "seconds is positive");
    refused(R"({"version": 2, "windup": {"color": [1, 0, 0]}})", "share");
    refused(R"({"version": 2, "windup": {"color": [1, 0, 0], "share": 1.5}})", "share");
    refused(R"({"version": 2, "windup": {"color": [1, 2, 0], "share": 0.5}})", "windup.color");
    refused(R"({"version": 2, "windup": {"color": [1, 0, 0], "share": 0.5, "seconds": 1}})", "seconds");
    refused(R"({"version": 2, "dead": {"shade": 2}})", "shade");
    refused(R"({"version": 2, "covered": {"shade": -1}})", "shade");
    refused(R"({"version": 2, "covered": {"shade": 0.5, "color": [1, 0, 0]}})", "color");
    const std::string paint = R"({"color": [1, 0, 0], "opacity": 0.5})";
    const auto marks = [](const std::string& whole, const std::string& filling, const std::string& lift) {
        return R"({"version": 2, "marks": {"whole": )" + whole + R"(, "filling": )" + filling + R"(, "lift_metres": )" + lift + "}}";
    };
    CHECK_MESSAGE(ParseBlockBodySettings(marks(paint, paint, "0.02"), error).has_value(), error);
    refused(marks(R"({"color": [1, 0, 0]})", paint, "0.02"), "opacity");
    refused(marks(paint, R"({"color": [1, 0, 0], "opacity": 1.5})", "0.02"), "opacity");
    refused(marks(paint, R"({"color": [1, 0, 2], "opacity": 1})", "0.02"), "marks.filling.color");
    refused(marks(paint, paint, "0"), "marks.lift_metres");
    refused(R"({"version": 2, "marks": {"whole": {"color": [1, 0, 0], "opacity": 1}, "lift_metres": 0.02}})", "filling");
}

TEST_CASE("PvP block bodies: a part the file does not write is told and does not show") {
    std::string error;
    const auto settings = ParseBlockBodySettings(R"({"version": 2})", error);
    REQUIRE_MESSAGE(settings.has_value(), error);
    CHECK_MESSAGE(LeftOut(*settings).size() == 6, "[mb-look-omitted]");
    CHECK(BlockLookAt({.covered = true, .windup = true, .lastHurt = 1.0}, 1.0, *settings) == BlockLook::Whole);
    for (const BlockLook look : kBlockLooks) {
        for (const Vec3& face : BlockFaceColors(kColor, look, *settings)) CHECK_MESSAGE(face.x == doctest::Approx(kColor.x), "[mb-look-omitted]");
    }
}

TEST_CASE("PvP block bodies: each face has its shade; a hit lightens all of them, death darkens them") {
    const auto whole = BlockFaceColors(kColor, BlockLook::Whole, kSettings);
    const std::array<float, 6> shades{1.0F, 1.0F, 1.5F, 0.25F, 0.5F, 0.5F};
    for (std::size_t i = 0; i < shades.size(); ++i) CHECK_MESSAGE(whole[i].y == doctest::Approx(0.4F * shades[i]), "[mb-look-faces] face " << i);
    CHECK_MESSAGE(whole[2].z == 1.0F, "[mb-look-faces] no lighter than white");
    CHECK_MESSAGE(BlockFaceColors(kColor, BlockLook::Hit, kSettings)[0].x == doctest::Approx(0.6F), "[mb-look-hit] half of the way to white");
    const Vec3 windup = BlockFaceColors(kColor, BlockLook::Windup, kSettings)[0];
    CHECK_MESSAGE((windup.x == doctest::Approx(0.8F) && windup.y == doctest::Approx(0.1F) && windup.z == doctest::Approx(0.2F)),
                  "[ms-look-windup] three quarters of the way to red");
    CHECK_MESSAGE(BlockFaceColors(kColor, BlockLook::Dead, kSettings)[0].y == doctest::Approx(0.1F), "[mb-look-dead]");
    CHECK_MESSAGE(BlockFaceColors(kColor, BlockLook::Covered, kSettings)[0].y == doctest::Approx(0.2F), "[boss-look-covered]");
}

TEST_CASE("PvP block bodies: a body looks hit for its seconds after it lost health; a dead one looks dead") {
    CHECK(BlockLookAt({}, 5.0, kSettings) == BlockLook::Whole);
    CHECK_MESSAGE(BlockLookAt({.lastHurt = 5.0}, 5.05, kSettings) == BlockLook::Hit, "[mb-look-hit-seconds]");
    CHECK_MESSAGE(BlockLookAt({.lastHurt = 5.0}, 5.2, kSettings) == BlockLook::Whole, "[mb-look-hit-seconds] over");
    CHECK_MESSAGE(BlockLookAt({.alive = false, .lastHurt = 5.0}, 5.05, kSettings) == BlockLook::Dead, "[mb-look-dead-over-hit]");
    CHECK_MESSAGE(BlockLookAt({.windup = true}, 5.0, kSettings) == BlockLook::Windup, "[ms-look-windup]");
    CHECK_MESSAGE(BlockLookAt({.windup = true, .lastHurt = 5.0}, 5.05, kSettings) == BlockLook::Windup, "[ms-look-windup-over-hit]");
    CHECK_MESSAGE(BlockLookAt({.alive = false, .windup = true, .lastHurt = 5.0}, 5.05, kSettings) == BlockLook::Dead, "[ms-look-dead-over-windup]");
    CHECK_MESSAGE(BlockLookAt({.covered = true, .windup = true, .lastHurt = 5.0}, 5.05, kSettings) == BlockLook::Covered, "[boss-look-covered]");
    CHECK_MESSAGE(BlockLookAt({.alive = false, .covered = true}, 5.05, kSettings) == BlockLook::Dead, "[boss-look-dead-over-covered]");
}
