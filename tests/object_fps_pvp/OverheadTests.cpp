#include <doctest/doctest.h>

#include "object_fps_pvp/present/Overhead.hpp"

#include <cstddef>
#include <fstream>
#include <sstream>
#include <string>
#include <string_view>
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
    REQUIRE(settings.label.has_value());
    const OverheadSettings::Label& label = *settings.label;
    CHECK(label.headClearanceMetres == doctest::Approx(0.35));
    CHECK(label.name->textPixels == doctest::Approx(20));
    CHECK(settings.engaged->lowHealth == doctest::Approx(0.3));
    CHECK(settings.engaged->holdSeconds == doctest::Approx(3.0));
    CHECK(settings.engaged->fadeSeconds == doctest::Approx(1.0));
    CHECK(label.bar->fillColor != label.bar->lowColor);
    CHECK(label.name->aimLingerSeconds == doctest::Approx(0.3));
    CHECK(label.name->aimFadeSeconds == doctest::Approx(0.2));
    CHECK(label.name->scaleFullMetres == doctest::Approx(10.0));
    CHECK(label.name->scaleMinimum == doctest::Approx(0.6));
    const std::string text = ProductSettingsText();
    for (const auto& [from, to, named] : std::vector<std::tuple<std::string, std::string, std::string>>{
             {"\"version\": 3", "\"version\": 2", "version"},
             {"\"head_clearance_metres\": 0.35", "\"head_clearance_metres\": -0.1", "head_clearance_metres"},
             {"\"text_pixels\": 20", "\"text_pixels\": 0", "text_pixels"},
             {"\"max_width_pixels\": 240", "\"max_width_pixels\": 0", "max_width_pixels"},
             {"\"alpha\": 0.75", "\"alpha\": 0", "alpha"},
             {"\"pad_side_pixels\": 12, ", "", "pad_side_pixels"},
             {"\"plate\"", "\"board\"", "board"},
             {"240, \"color\": [0.949, 0.953, 0.961]", "240, \"color\": [0.949, 0.953]", "name.color"},
             {"\"width_pixels\": 116", "\"width_pixels\": -116", "width_pixels"},
             {"\"back_alpha\": 0.22", "\"back_alpha\": 1.5", "back_alpha"},
             {"\"low_color\": [1.0,", "\"low_color\": [1.95,", "bar.low_color"},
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
    CHECK_MESSAGE(AimedNameAlpha(std::nullopt, aimed, *s.label->name) == 0.0F, "[pvp-overhead-name-unaimed] never aimed at: no name");
    CHECK_MESSAGE(AimedNameAlpha(aimed, aimed, *s.label->name) == 1.0F, "[pvp-overhead-name-aimed] resting on it");
    CHECK_MESSAGE(AimedNameAlpha(aimed, aimed + s.label->name->aimLingerSeconds / 2, *s.label->name) == 1.0F, "[pvp-overhead-name-linger] half way");
    CHECK_MESSAGE(AimedNameAlpha(aimed, aimed + s.label->name->aimLingerSeconds, *s.label->name) == 1.0F, "[pvp-overhead-name-linger]");
    CHECK_MESSAGE(AimedNameAlpha(aimed, aimed + s.label->name->aimLingerSeconds + s.label->name->aimFadeSeconds / 2, *s.label->name) == doctest::Approx(0.5),
                  "[pvp-overhead-name-fade]");
    CHECK(AimedNameAlpha(aimed, aimed + s.label->name->aimLingerSeconds + s.label->name->aimFadeSeconds, *s.label->name) == 0.0F);
    CHECK_MESSAGE(AimedNameAlpha(aimed, aimed + 60.0, *s.label->name) == 0.0F, "[pvp-overhead-name-gone] long after");
    // Aimed at again: shown again.
    CHECK(AimedNameAlpha(aimed + 60.0, aimed + 60.0, *s.label->name) == 1.0F);
}

TEST_CASE("A name is smaller with distance, as a thing in the world would be, never below the minimum") {
    const OverheadSettings s = ProductSettings();
    CHECK_MESSAGE(NameScale(0.0F, *s.label->name) == 1.0F, "[pvp-overhead-name-scale] at the eye");
    CHECK(NameScale(s.label->name->scaleFullMetres, *s.label->name) == 1.0F);
    // Beyond the full distance: full / distance (here above the minimum).
    const float d = s.label->name->scaleFullMetres / (0.5F * (1.0F + s.label->name->scaleMinimum));
    CHECK_MESSAGE(NameScale(d, *s.label->name) == doctest::Approx(s.label->name->scaleFullMetres / d), "[pvp-overhead-name-scale-far]");
    CHECK(NameScale(d, *s.label->name) < 1.0F);
    CHECK_MESSAGE(NameScale(s.label->name->scaleFullMetres * 100.0F, *s.label->name) == doctest::Approx(s.label->name->scaleMinimum), "[pvp-overhead-name-scale-floor]");
    // Nearer is never smaller.
    CHECK(NameScale(d, *s.label->name) > NameScale(2.0F * d, *s.label->name));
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
    // A part kept is read whole: a missing member inside it still refuses, naming it.
    CHECK_FALSE_MESSAGE(ParseOverheadSettings(without("\"hold_seconds\": 3.0, ", ""), error).has_value(), "[pvp-overhead-part-whole]");
    CHECK(error.find("hold_seconds") != std::string::npos);
    // A member it does not know is still refused, at the top and inside a part.
    CHECK_FALSE_MESSAGE(ParseOverheadSettings(without("\"version\": 3,", "\"version\": 3, \"glow\": 1,"), error).has_value(),
                        "[pvp-overhead-unknown-member]");
    CHECK(error.find("glow") != std::string::npos);
    CHECK_FALSE(ParseOverheadSettings(without("\"gap_pixels\": 3,", "\"gap_pixels\": 3, \"gap\": 4,"), error).has_value());
    CHECK(error.find("'gap'") != std::string::npos);
}

namespace {

// How many of the lines name the part.
std::size_t Naming(const std::vector<std::string>& lines, const std::string& part) {
    std::size_t times = 0;
    for (const std::string& line : lines) times += line.find("the " + part + " section") != std::string::npos ? 1 : 0;
    return times;
}

TEST_CASE("Overhead settings with none of the parts: each is left out and told, the head clearance needs no word") {
    std::string error;
    const auto settings = ParseOverheadSettings(R"({"version": 3})", error);
    REQUIRE_MESSAGE(settings, error);
    const std::vector<std::string> told = LeftOut(*settings);
    for (const char* part : {"name", "bar", "engaged"}) CHECK_MESSAGE(Naming(told, part) == 1, "[pvp-overhead-omitted] " << part);
    for (const std::string& line : told) CHECK(line.find("head_clearance") == std::string::npos);
    CHECK_FALSE_MESSAGE(settings->label.has_value(), "[pvp-overhead-part-optional]");
    CHECK_FALSE(settings->engaged.has_value());
}

constexpr std::string_view kName = R"("name": { "text_pixels": 18, "max_width_pixels": 240, "color": [1, 1, 1], "aim": { "linger_seconds": 0.3, "fade_seconds": 0.2 },
    "scale": { "full_metres": 10, "min_scale": 0.6 } })";
constexpr std::string_view kBar = R"("bar": { "width_pixels": 72, "height_pixels": 6, "gap_pixels": 4, "back_color": [0, 0, 0],
    "back_alpha": 0.5, "fill_color": [1, 1, 1], "low_color": [1, 0, 0] })";

constexpr std::string_view kPlate = R"("plate": { "color": [0, 0, 0], "alpha": 0.5, "pad_top_pixels": 4, "pad_side_pixels": 12, "pad_bottom_pixels": 5,
    "radius_pixels": 8, "bar_pad_pixels": 4, "bar_radius_pixels": 5 })";

// A settings file of version 3 with these members.
std::string SettingsWith(const std::vector<std::string_view>& members) {
    std::string text = R"({"version": 3)";
    for (const std::string_view member : members) text += ", " + std::string(member);
    return text + "}";
}

} // namespace

TEST_CASE("Overhead settings: the head clearance places a name or a bar; without either there is no label") {
    std::string error;
    // A name or a bar without it cannot be placed: an error naming it.
    for (const std::string_view part : {kName, kBar}) {
        CAPTURE(part);
        CHECK_FALSE_MESSAGE(ParseOverheadSettings(SettingsWith({part}), error).has_value(), "[pvp-overhead-clearance-needed]");
        CHECK(error.find("head_clearance_metres") != std::string::npos);
    }
    // With it, one part is enough; the other is left out and told.
    const auto withName = ParseOverheadSettings(SettingsWith({R"("head_clearance_metres": 0.35)", kPlate, kName}), error);
    REQUIRE_MESSAGE(withName, error);
    REQUIRE_MESSAGE(withName->label.has_value(), "[pvp-overhead-label-with-one-part]");
    CHECK(withName->label->headClearanceMetres == doctest::Approx(0.35));
    CHECK(withName->label->name.has_value());
    CHECK_FALSE(withName->label->bar.has_value());
    CHECK(Naming(LeftOut(*withName), "bar") == 1);
    const auto withBar = ParseOverheadSettings(SettingsWith({R"("head_clearance_metres": 0.35)", kPlate, kBar}), error);
    REQUIRE_MESSAGE(withBar, error);
    REQUIRE_MESSAGE(withBar->label.has_value(), "[pvp-overhead-label-with-one-part]");
    CHECK(withBar->label->bar.has_value());
    CHECK(Naming(LeftOut(*withBar), "name") == 1);
    // Alone it places nothing: no label (no player and no target is tagged), and the name and the bar are told.
    const auto alone = ParseOverheadSettings(SettingsWith({R"("head_clearance_metres": 0.35)"}), error);
    REQUIRE_MESSAGE(alone, error);
    CHECK_FALSE_MESSAGE(alone->label.has_value(), "[pvp-overhead-clearance-alone-no-label]");
    CHECK(Naming(LeftOut(*alone), "name") == 1);
    CHECK(Naming(LeftOut(*alone), "bar") == 1);
    // A misspelt key is named, not taken for the missing clearance.
    CHECK_FALSE(ParseOverheadSettings(SettingsWith({R"("head_clearance_meters": 0.35)", kName}), error).has_value());
    CHECK_MESSAGE(error.find("head_clearance_meters") != std::string::npos, "[pvp-overhead-unknown-before-needed] " << error);
}
