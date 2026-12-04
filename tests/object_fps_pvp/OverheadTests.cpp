#include <doctest/doctest.h>

#include "object_fps_pvp/present/Overhead.hpp"

#include <fstream>
#include <sstream>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

namespace {
using namespace object_fps_pvp::present;

std::string ProductSettingsText() {
    std::ifstream file(std::string(PVP_CONTENT_ROOT) + "/ui/overhead.json");
    REQUIRE(file);
    std::stringstream text;
    text << file.rdbuf();
    return text.str();
}

OverheadSettings ProductSettings() {
    std::string error;
    const auto settings = ParseOverheadSettings(ProductSettingsText(), error);
    REQUIRE_MESSAGE(settings, error);
    return *settings;
}
} // namespace

TEST_CASE("Overhead settings come from the product file and reject invalid values, naming the member") {
    const OverheadSettings settings = ProductSettings();
    CHECK(*settings.headClearanceMetres == doctest::Approx(0.35));
    CHECK(settings.name->textPixels == doctest::Approx(18));
    CHECK(settings.engaged->lowHealth == doctest::Approx(0.3));
    CHECK(settings.engaged->holdSeconds == doctest::Approx(3.0));
    CHECK(settings.engaged->fadeSeconds == doctest::Approx(1.0));
    CHECK(settings.bar->fillColor != settings.bar->lowColor);
    CHECK(settings.name->aimLingerSeconds == doctest::Approx(0.3));
    CHECK(settings.name->aimFadeSeconds == doctest::Approx(0.2));
    CHECK(settings.name->scaleFullMetres == doctest::Approx(10.0));
    CHECK(settings.name->scaleMinimum == doctest::Approx(0.6));
    const std::string text = ProductSettingsText();
    for (const auto& [from, to, named] : std::vector<std::tuple<std::string, std::string, std::string>>{
             {"\"version\": 2", "\"version\": 1", "version"},
             {"\"head_clearance_metres\": 0.35", "\"head_clearance_metres\": -0.1", "head_clearance_metres"},
             {"\"text_pixels\": 18", "\"text_pixels\": 0", "text_pixels"},
             {"\"color\": [1.0, 1.0, 1.0]", "\"color\": [1.0, 1.0]", "name.color"},
             {"\"width_pixels\": 72", "\"width_pixels\": -72", "width_pixels"},
             {"\"back_alpha\": 0.55", "\"back_alpha\": 1.5", "back_alpha"},
             {"\"low_color\": [0.95, 0.25, 0.2]", "\"low_color\": [1.95, 0.25, 0.2]", "bar.low_color"},
             {"\"low_health\": 0.3", "\"low_health\": 1", "low_health"},
             {"\"low_health\": 0.3", "\"low_health\": 0", "low_health"},
             {"\"hold_seconds\": 3.0", "\"hold_seconds\": -1", "hold_seconds"},
             {"\"fade_seconds\": 1.0", "\"fade\": 1.0", "fade_seconds"},
             {"\"engaged\"", "\"engagement\"", "engagement"},
             {"\"aim\"", "\"aiming\"", "aim"},
             {"\"linger_seconds\": 0.3", "\"linger_seconds\": -0.3", "linger_seconds"},
             {"\"fade_seconds\": 0.2", "\"fade_seconds\": -1", "fade_seconds"},
             {"\"scale\"", "\"scaling\"", "scale"},
             {"\"full_metres\": 10.0", "\"full_metres\": 0", "full_metres"},
             {"\"min_scale\": 0.6", "\"min_scale\": 0", "min_scale"},
             {"\"min_scale\": 0.6", "\"min_scale\": 1.5", "min_scale"}}) {
        std::string changed = text;
        const auto at = changed.find(from);
        REQUIRE_MESSAGE(at != std::string::npos, from);
        changed.replace(at, from.size(), to);
        std::string error;
        CHECK_MESSAGE(!ParseOverheadSettings(changed, error).has_value(), "[pvp-overhead-settings] refused: " << to);
        CHECK_MESSAGE(error.find(named) != std::string::npos, "[pvp-overhead-settings-named] " << error << " names " << named);
    }
}

TEST_CASE("A health bar's fraction is the whole points a player reads: any health left is never an empty bar") {
    CHECK(HealthFraction(100'000, 100'000) == doctest::Approx(1.0));
    CHECK(HealthFraction(50'000, 100'000) == doctest::Approx(0.5));
    // 1 milli-point reads as 1 of 100 points, not 0 (sim::DisplayPoints rounds up).
    CHECK_MESSAGE(HealthFraction(1, 100'000) == doctest::Approx(0.01), "[pvp-overhead-fraction-points]");
    CHECK(HealthFraction(0, 100'000) == 0.0F);
    CHECK(HealthFraction(99'001, 100'000) == doctest::Approx(1.0));
    CHECK(HealthFraction(5, 0) == 0.0F);
}

TEST_CASE("A health bar shows always, or while engaged: a recent own hit holds it, then it fades; low health keeps it") {
    const OverheadSettings s = ProductSettings();
    const double hit = 10.0;
    CHECK_MESSAGE(OverheadBarAlpha(OverheadPolicy::Always, 1.0F, std::nullopt, 0.0, s.engaged) == 1.0F, "[pvp-overhead-always]");
    CHECK_MESSAGE(OverheadBarAlpha(OverheadPolicy::Engaged, 1.0F, std::nullopt, 50.0, s.engaged) == 0.0F, "[pvp-overhead-engaged-unhit]");
    CHECK_MESSAGE(OverheadBarAlpha(OverheadPolicy::Engaged, 0.8F, hit, hit, s.engaged) == 1.0F, "[pvp-overhead-hold] at the hit");
    CHECK_MESSAGE(OverheadBarAlpha(OverheadPolicy::Engaged, 0.8F, hit, hit + s.engaged->holdSeconds, s.engaged) == 1.0F, "[pvp-overhead-hold]");
    CHECK_MESSAGE(OverheadBarAlpha(OverheadPolicy::Engaged, 0.8F, hit, hit + s.engaged->holdSeconds + s.engaged->fadeSeconds / 2, s.engaged) ==
                      doctest::Approx(0.5),
                  "[pvp-overhead-fade]");
    CHECK(OverheadBarAlpha(OverheadPolicy::Engaged, 0.8F, hit, hit + s.engaged->holdSeconds + s.engaged->fadeSeconds, s.engaged) == 0.0F);
    CHECK(OverheadBarAlpha(OverheadPolicy::Engaged, 0.8F, hit, hit + 100.0, s.engaged) == 0.0F);
    // Hit again: shown again.
    CHECK(OverheadBarAlpha(OverheadPolicy::Engaged, 0.8F, hit + 100.0, hit + 100.0, s.engaged) == 1.0F);
    // At or below the low mark it shows, hit or not; just above it does not.
    CHECK_MESSAGE(OverheadBarAlpha(OverheadPolicy::Engaged, s.engaged->lowHealth, std::nullopt, 0.0, s.engaged) == 1.0F, "[pvp-overhead-low]");
    CHECK(OverheadBarAlpha(OverheadPolicy::Engaged, 0.2F, std::nullopt, 0.0, s.engaged) == 1.0F);
    CHECK(OverheadBarAlpha(OverheadPolicy::Engaged, s.engaged->lowHealth + 0.01F, std::nullopt, 0.0, s.engaged) == 0.0F);
    // No bar (a player's label): never.
    CHECK_MESSAGE(OverheadBarAlpha(OverheadPolicy::Always, std::nullopt, hit, hit, s.engaged) == 0.0F, "[pvp-overhead-no-bar]");
}

TEST_CASE("A name shows while the crosshair rests on its thing; after it leaves the name lingers, then fades") {
    const OverheadSettings s = ProductSettings();
    const double aimed = 20.0;
    CHECK_MESSAGE(AimedNameAlpha(std::nullopt, aimed, *s.name) == 0.0F, "[pvp-overhead-name-unaimed] never aimed at: no name");
    CHECK_MESSAGE(AimedNameAlpha(aimed, aimed, *s.name) == 1.0F, "[pvp-overhead-name-aimed] resting on it");
    CHECK_MESSAGE(AimedNameAlpha(aimed, aimed + s.name->aimLingerSeconds / 2, *s.name) == 1.0F, "[pvp-overhead-name-linger] half way");
    CHECK_MESSAGE(AimedNameAlpha(aimed, aimed + s.name->aimLingerSeconds, *s.name) == 1.0F, "[pvp-overhead-name-linger]");
    CHECK_MESSAGE(AimedNameAlpha(aimed, aimed + s.name->aimLingerSeconds + s.name->aimFadeSeconds / 2, *s.name) == doctest::Approx(0.5),
                  "[pvp-overhead-name-fade]");
    CHECK(AimedNameAlpha(aimed, aimed + s.name->aimLingerSeconds + s.name->aimFadeSeconds, *s.name) == 0.0F);
    CHECK_MESSAGE(AimedNameAlpha(aimed, aimed + 60.0, *s.name) == 0.0F, "[pvp-overhead-name-gone] long after");
    // Aimed at again: shown again.
    CHECK(AimedNameAlpha(aimed + 60.0, aimed + 60.0, *s.name) == 1.0F);
}

TEST_CASE("A name is smaller with distance, as a thing in the world would be, never below the minimum") {
    const OverheadSettings s = ProductSettings();
    CHECK_MESSAGE(NameScale(0.0F, *s.name) == 1.0F, "[pvp-overhead-name-scale] at the eye");
    CHECK(NameScale(s.name->scaleFullMetres, *s.name) == 1.0F);
    // Beyond the full distance: full / distance (here above the minimum).
    const float d = s.name->scaleFullMetres / (0.5F * (1.0F + s.name->scaleMinimum));
    CHECK_MESSAGE(NameScale(d, *s.name) == doctest::Approx(s.name->scaleFullMetres / d), "[pvp-overhead-name-scale-far]");
    CHECK(NameScale(d, *s.name) < 1.0F);
    CHECK_MESSAGE(NameScale(s.name->scaleFullMetres * 100.0F, *s.name) == doctest::Approx(s.name->scaleMinimum), "[pvp-overhead-name-scale-floor]");
    // Nearer is never smaller.
    CHECK(NameScale(d, *s.name) > NameScale(2.0F * d, *s.name));
}

TEST_CASE("Overhead settings: a part left out does not show and is told; a part kept is read whole") {
    const std::string text = ProductSettingsText();
    const auto without = [&](const std::string& from, const std::string& to) {
        std::string changed = text;
        const auto at = changed.find(from);
        REQUIRE_MESSAGE(at != std::string::npos, from);
        changed.replace(at, from.size(), to);
        return changed;
    };
    std::string error;
    // No engaged part: a bar shows only where it always does; told once.
    const auto noEngaged = ParseOverheadSettings(
        without(",\n  \"engaged\": { \"low_health\": 0.3, \"hold_seconds\": 3.0, \"fade_seconds\": 1.0 }", ""), error);
    REQUIRE_MESSAGE(noEngaged, error);
    CHECK_MESSAGE(LeftOut(*noEngaged).size() == 1, "[pvp-overhead-omitted]");
    CHECK(LeftOut(*noEngaged).front().find("engaged") != std::string::npos);
    CHECK_FALSE(noEngaged->engaged.has_value());
    CHECK_MESSAGE(OverheadBarAlpha(OverheadPolicy::Always, 1.0F, std::nullopt, 0.0, noEngaged->engaged) == 1.0F, "[pvp-overhead-part-optional]");
    CHECK_MESSAGE(OverheadBarAlpha(OverheadPolicy::Engaged, 0.1F, 0.0, 0.0, noEngaged->engaged) == 0.0F, "[pvp-overhead-part-optional]");
    // No head clearance with a name and a bar written: they cannot be placed, an error naming it.
    CHECK_FALSE_MESSAGE(ParseOverheadSettings(without("\"head_clearance_metres\": 0.35,", ""), error).has_value(),
                        "[pvp-overhead-clearance-needed]");
    CHECK(error.find("head_clearance_metres") != std::string::npos);
    // With only a bar it is needed too; with neither it may be left out, and is not told (no label to place).
    CHECK_FALSE_MESSAGE(ParseOverheadSettings(R"({"version": 2, "bar": { "width_pixels": 72, "height_pixels": 6, "gap_pixels": 4,
        "back_color": [0, 0, 0], "back_alpha": 0.5, "fill_color": [1, 1, 1], "low_color": [1, 0, 0] }})", error).has_value(),
                        "[pvp-overhead-clearance-needed] with a bar");
    CHECK(error.find("head_clearance_metres") != std::string::npos);
    // A part kept is read whole: a missing member inside it still refuses, naming it.
    CHECK_FALSE_MESSAGE(ParseOverheadSettings(without("\"hold_seconds\": 3.0, ", ""), error).has_value(), "[pvp-overhead-part-whole]");
    CHECK(error.find("hold_seconds") != std::string::npos);
    // A member it does not know is still refused, at the top and inside a part.
    CHECK_FALSE_MESSAGE(ParseOverheadSettings(without("\"version\": 2,", "\"version\": 2, \"glow\": 1,"), error).has_value(),
                        "[pvp-overhead-unknown-member]");
    CHECK(error.find("glow") != std::string::npos);
    CHECK_FALSE(ParseOverheadSettings(without("\"gap_pixels\": 4,", "\"gap_pixels\": 4, \"gap\": 4,"), error).has_value());
    CHECK(error.find("'gap'") != std::string::npos);
}

TEST_CASE("Overhead settings with none of the parts: each is left out and told, the head clearance needs no word") {
    std::string error;
    const auto settings = ParseOverheadSettings(R"({"version": 2})", error);
    REQUIRE_MESSAGE(settings, error);
    CHECK_MESSAGE(LeftOut(*settings).size() == 3, "[pvp-overhead-omitted] name, bar, engaged");
    for (const std::string& line : LeftOut(*settings)) CHECK(line.find("head_clearance") == std::string::npos);
    CHECK_FALSE_MESSAGE(settings->headClearanceMetres.has_value(), "[pvp-overhead-part-optional]");
    CHECK_FALSE(settings->name.has_value());
    CHECK_FALSE(settings->bar.has_value());
    CHECK_FALSE(settings->engaged.has_value());
}
