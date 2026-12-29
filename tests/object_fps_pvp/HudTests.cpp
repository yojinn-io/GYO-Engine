// The HUD's own numbers (present/Hud.hpp; ui/hud.json): the file, what was just lost of the HP, how the rounds read.
#include <doctest/doctest.h>

#include "object_fps_pvp/present/Hud.hpp"

#include <fstream>
#include <optional>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

using namespace object_fps_pvp::present;

namespace {

std::string ShippedText() {
    std::ifstream file(std::string(PVP_CONTENT_ROOT) + "/ui/hud.json", std::ios::binary);
    REQUIRE(file);
    std::stringstream text;
    text << file.rdbuf();
    return text.str();
}

} // namespace

TEST_CASE("hud: the shipped settings give every section; a wrong one is an error, a section not there is left out and told") {
    std::string error;
    const auto shipped = ParseHudSettings(ShippedText(), error);
    REQUIRE_MESSAGE(shipped.has_value(), error);
    CHECK_MESSAGE(LeftOut(*shipped).empty(), "[pvp-hud-settings-shipped]");
    CHECK(shipped->time->shortSeconds == doctest::Approx(60));
    CHECK(shipped->health->lowShare == doctest::Approx(0.3));
    CHECK(shipped->health->lostSeconds == doctest::Approx(0.6));
    CHECK(shipped->weapons->lowShare == doctest::Approx(0.25));
    CHECK(shipped->weapons->heldRow == doctest::Approx(76));
    CHECK(shipped->weapons->otherRow == doctest::Approx(44));
    CHECK(shipped->weapons->mostReserve == 999);
    for (const auto& [from, to] : std::vector<std::pair<std::string, std::string>>{
             {"\"version\": 2", "\"version\": 1"}, {"\"dry_seconds\": 1", "\"dry_seconds\": 0"}, {"\"low_share\": 0.3", "\"low_share\": 1.5"}, {"\"low_share\": 0.25", "\"low_share\": 0"},
             {"\"short_seconds\": 60", "\"short_seconds\": -1"}, {"\"held_row\": 76", "\"held_row\": 0"}, {"\"most_reserve\": 999", "\"most_reserve\": 0"}, {"\"most_reserve\": 999", "\"most_reserve\": 1000000"}, {"\"lost_seconds\"", "\"lost\""},
             {"\"weapons\"", "\"guns\""}}) {
        CAPTURE(to);
        std::string changed = ShippedText();
        const auto at = changed.find(from);
        REQUIRE(at != std::string::npos);
        changed.replace(at, from.size(), to);
        CHECK_FALSE_MESSAGE(ParseHudSettings(changed, error).has_value(), "[pvp-hud-settings-wrong]");
        CHECK_FALSE(error.empty());
    }
    CHECK_MESSAGE(ParseHudSettings(R"({"version": 2, "health": {"low_share": 1, "lost_seconds": 1}})", error).has_value(), "[pvp-hud-settings-share] the whole is a share: " << error);
    const auto bare = ParseHudSettings(R"({"version": 2, "time": {"short_seconds": 30}})", error);
    REQUIRE_MESSAGE(bare.has_value(), error);
    CHECK_MESSAGE((bare->time && !bare->health && !bare->weapons), "[pvp-hud-settings-left-out]");
    CHECK_MESSAGE(LeftOut(*bare).size() == 2, "[pvp-hud-settings-left-out] told");
}

TEST_CASE("hud: what was just lost of the HP: for a while after a fall, from what there was; not at a join, a new life or past a heal") {
    using Before = std::optional<std::uint32_t>;
    HealthLoss loss;
    loss.Observe(1, 60'000, 10.0, 0.6);
    CHECK_MESSAGE(loss.Before() == Before{}, "[pvp-hud-lost-join] the first seen lost nothing");
    loss.Observe(1, 50'000, 11.0, 0.6);
    CHECK_MESSAGE(loss.Before() == Before{60'000}, "[pvp-hud-lost]");
    // Another fall meanwhile: from what there was before the first, the while anew.
    loss.Observe(1, 40'000, 11.5, 0.6);
    CHECK_MESSAGE(loss.Before() == Before{60'000}, "[pvp-hud-lost-again]");
    loss.Observe(1, 40'000, 12.0, 0.6);
    CHECK_MESSAGE(loss.Before() == Before{60'000}, "[pvp-hud-lost-again] 0.5 s after the second");
    loss.Observe(1, 40'000, 12.11, 0.6);
    CHECK_MESSAGE(loss.Before() == Before{}, "[pvp-hud-lost-over]");
    // A fall after the while is over is from what there was then.
    loss.Observe(1, 30'000, 13.0, 0.6);
    CHECK_MESSAGE(loss.Before() == Before{40'000}, "[pvp-hud-lost-anew]");
    loss.Observe(1, 35'000, 13.1, 0.6);
    CHECK_MESSAGE(loss.Before() == Before{40'000}, "[pvp-hud-lost-heal] healed part of it");
    loss.Observe(1, 45'000, 13.2, 0.6);
    CHECK_MESSAGE(loss.Before() == Before{}, "[pvp-hud-lost-heal] past it");
    // A new life, with less than the last one had: nothing lost.
    loss.Observe(2, 20'000, 13.3, 0.6);
    CHECK_MESSAGE(loss.Before() == Before{}, "[pvp-hud-lost-life]");
}

TEST_CASE("hud: the rounds read as low from a share of the magazine down, empty at none, and as reloading whatever they are") {
    CHECK_MESSAGE(AmmoOf(4, 12, false, 0.25F) == Ammo::Enough, "[pvp-hud-ammo-low]");
    CHECK_MESSAGE(AmmoOf(3, 12, false, 0.25F) == Ammo::Low, "[pvp-hud-ammo-low] the share itself is low");
    CHECK_MESSAGE(AmmoOf(1, 12, false, 0.25F) == Ammo::Low, "[pvp-hud-ammo-low]");
    CHECK_MESSAGE(AmmoOf(0, 12, false, 0.25F) == Ammo::Empty, "[pvp-hud-ammo-empty]");
    CHECK_MESSAGE(AmmoOf(0, 12, true, 0.25F) == Ammo::Reloading, "[pvp-hud-ammo-reloading]");
    CHECK_MESSAGE(AmmoOf(12, 12, true, 0.25F) == Ammo::Reloading, "[pvp-hud-ammo-reloading]");
}
