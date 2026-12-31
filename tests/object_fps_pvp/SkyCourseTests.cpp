// A sky that changes with the round (present/Skies.hpp's course, present/SkyCourse.hpp; v8-product-pvp-black-hole-sky
// declaration 8.1, H1 to H3): what its data says and may not say, how far the round is, and what is between two looks, or
// two fogs.
#include <doctest/doctest.h>

#include "object_fps_pvp/present/SkyCourse.hpp"
#include "object_fps_pvp/world/Config.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <fstream>
#include <iterator>
#include <numbers>
#include <optional>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace {
using namespace object_fps_pvp::present;

constexpr const char* kLight = R"("light": {"diffuse": "d", "specular": "s"})";

std::string Look(const std::string& at, const std::string& parameters = R"({"size": 1})", const std::string& more = "") {
    return R"({"at": )" + at + R"(, "parameters": )" + parameters + ", " + kLight + more + "}";
}

std::string Course(const std::string& looks, const std::string& more = "") {
    return R"({"version": 1, "skies": [{"id": "a", "material": "m")" + more + R"(, "course": )" + looks + "}]}";
}

// A list of fogs beside a course of two looks.
std::string Fog(const std::string& fogs) { return Course("[" + Look("0") + "," + Look("0.5") + "]", R"(, "fog": )" + fogs); }
std::string FogText(const std::string& at, const std::string& density = "0.01") {
    return R"({"at": )" + at + R"(, "color": [0.5, 0.25, 0], "density": )" + density + "}";
}

// A course of one look (and a fog: more), with looks after the limit (and fogs: moreAfter).
std::string AfterLimit(const std::string& looks, const std::string& seconds = "4", const std::string& moreAfter = "", const std::string& more = "") {
    return Course("[" + Look("0") + "]", more + R"(, "after_limit": {"seconds": )" + seconds + R"(, "course": )" + looks + moreAfter + "}");
}

std::string Later(const std::string& at, const std::string& parameters = R"({"size": 1})", const std::string& more = R"(, "light_scale": 1)") {
    return R"({"at": )" + at + R"(, "parameters": )" + parameters + more + "}";
}

std::string Surge(const std::string& seconds, const std::string& parameters = R"({"size": 1})") {
    return R"(, "surge": {"doubles_seconds": )" + seconds + R"(, "parameters": )" + parameters + "}";
}

std::vector<SkyLook> ThreeLooks() {
    std::vector<SkyLook> course(3);
    course[0].numbers = {{"color", {0.0, 1.0, 2.0}}, {"size", {10.0}}};
    course[1].at = 0.5F;
    course[1].numbers = {{"color", {4.0, 1.0, 0.0}}, {"size", {30.0}}};
    course[2].at = 0.75F;
    course[2].numbers = {{"color", {4.0, 1.0, 0.0}}, {"size", {50.0}}};
    return course;
}
} // namespace

TEST_CASE("PvP sky course: a sky with a material is read with its looks (their time, numbers and light) and its fog") {
    std::string error;
    const auto settings = ParseSkySettings(
        Course("[" + Look("0", R"({"size": 2, "color": [1, 0.5, 0]})") + "," +
               Look("0.8", R"({"color": [0, 0, 0], "size": 3})") + "]", R"(, "fog": [)" + FogText("0", "0") + "," + FogText("0.3") + "]"), error);
    REQUIRE_MESSAGE(settings.has_value(), error);
    const Sky& sky = settings->skies.at(0);
    CHECK_MESSAGE((sky.material == "m" && sky.image.empty() && !sky.light), "[pvp-course-read]");
    REQUIRE(sky.course.size() == 2);
    CHECK_MESSAGE((sky.course[0].at == 0.0F && sky.course[1].at == 0.8F), "[pvp-course-read]");
    REQUIRE(sky.course[0].numbers.size() == 2);
    CHECK_MESSAGE((sky.course[0].numbers[0].name == "color" && sky.course[0].numbers[0].values == std::vector<double>{1.0, 0.5, 0.0}), "[pvp-course-read]");
    CHECK_MESSAGE((sky.course[0].numbers[1].name == "size" && sky.course[0].numbers[1].values == std::vector<double>{2.0}), "[pvp-course-read]");
    CHECK_MESSAGE((sky.course[0].light.diffuse == "d" && sky.course[0].light.specular == "s"), "[pvp-course-read]");
    REQUIRE(sky.fog.size() == 2);
    CHECK_MESSAGE((sky.fog[0].at == 0.0F && sky.fog[0].density == 0.0F), "[pvp-course-read] a density of 0 is one");
    CHECK_MESSAGE((sky.fog[1].at == 0.3F && sky.fog[1].density == 0.01F), "[pvp-course-read] at a time no look has");
    CHECK_MESSAGE((sky.fog[1].color.x == 0.5F && sky.fog[1].color.y == 0.25F && sky.fog[1].color.z == 0.0F), "[pvp-course-read]");

    const auto clear = ParseSkySettings(Course("[" + Look("0") + "]"), error);
    REQUIRE_MESSAGE(clear.has_value(), error);
    CHECK_MESSAGE(clear->skies.at(0).fog.empty(), "[pvp-course-read] no fog where none is written");
}

TEST_CASE("PvP sky course: what the file may not say") {
    struct Refused {
        std::string text;
        std::string says;
    };
    const std::string two = "[" + Look("0") + "," + Look("0.5") + "]";
    for (const Refused& refused : std::vector<Refused>{
             {R"({"version": 1, "skies": [{"id": "a", "material": "m"}]})", "course"},
             {R"({"version": 1, "skies": [{"id": "a", "image": "i", "course": )" + two + "}]}", "course"},
             {R"({"version": 1, "skies": [{"id": "a", "material": "", "course": )" + two + "}]}", "empty material"},
             {Course(two, R"(, "image": "i")"), "image"},
             {Course(two, R"(, "brightness": 1)"), "brightness"},
             {Course(two, R"(, "rotation_degrees": 1)"), "rotation_degrees"},
             {Course(two, std::string(", ") + kLight), "light"},
             {Course("1"), "array"},
             {Course("[]"), "empty"},
             {Course("[1]"), "a look"},
             {Course("[" + Look("0.1") + "]"), "the course of the sky 'a', entry 1: at is not 0"},
             {Course("[" + Look("0") + "," + Look("0") + "]"), "the course of the sky 'a', entry 2: at is not later"},
             {Course("[" + Look("0") + "," + Look("0.5") + "," + Look("0.4") + "]"), "the course of the sky 'a', entry 3: at is not later"},
             {Course("[" + Look("0") + "," + Look("1.1") + "]"), "the course of the sky 'a', entry 2: at is not from 0 to 1"},
             {Course(R"([{"parameters": {}, "light": {"diffuse": "d", "specular": "s"}}])"), "at"},
             {Course(R"([{"at": 0, "light": {"diffuse": "d", "specular": "s"}}])"), "parameters"},
             {Course(R"([{"at": 0, "parameters": {}}])"), "light"},
             {Course("[" + Look("0", R"({"size": 1})", R"(, "tint": 1)") + "]"), "tint"},
             {Course("[" + Look("0", R"({"size": "1"})") + "]"), "size"},
             {Course("[" + Look("0", R"({"size": [1, "1"]})") + "]"), "size"},
             {Course("[" + Look("0") + "," + Look("1", R"({"width": 1})") + "]"), "same parameters"},
             {Course("[" + Look("0") + "," + Look("1", R"({"size": 1, "width": 1})") + "]"), "same parameters"},
             {Course("[" + Look("0") + "," + Look("1", R"({"size": [1, 2]})") + "]"), "same parameters"},
             {Course("[" + Look("0", "{}", R"(, "fog": [])") + "]"), "fog"},
             {R"({"version": 1, "skies": [{"id": "a", "image": "i", "fog": [)" + FogText("0") + "]}]}", "fog"},
             {Fog("1"), "the fog of the sky 'a' is not an array"},
             {Fog("[]"), "the fog of the sky 'a' is empty"},
             {Fog("[1]"), "a fog"},
             {Fog("[" + FogText("0.1") + "]"), "the fog of the sky 'a', entry 1: at is not 0"},
             {Fog("[" + FogText("0") + "," + FogText("0") + "]"), "the fog of the sky 'a', entry 2: at is not later"},
             {Fog("[" + FogText("0") + "," + FogText("1.1") + "]"), "the fog of the sky 'a', entry 2: at is not from 0 to 1"},
             {Fog("[" + FogText("0") + "," + FogText("1", "-0.1") + "]"), "the fog of the sky 'a', entry 2: density is below 0"},
             {Fog(R"([{"color": [0, 0, 0], "density": 1}])"), "at"},
             {Fog(R"([{"at": 0, "density": 1}])"), "color"},
             {Fog(R"([{"at": 0, "color": [0, 0, 2], "density": 1}])"), "color"},
             {Fog(R"([{"at": 0, "color": [0, 0, 0]}])"), "density"},
             {Fog(R"([{"at": 0, "color": [0, 0, 0], "density": 1, "far": 1}])"), "far"},
         }) {
        CAPTURE(refused.text);
        std::string error;
        CHECK_FALSE_MESSAGE(ParseSkySettings(refused.text, error).has_value(), "[pvp-course-refused]");
        CHECK_MESSAGE(error.find(refused.says) != std::string::npos, "[pvp-course-refused] " << error);
    }
}

TEST_CASE("PvP sky course: how far the round is goes by its time limit, from the leg's start") {
    CHECK_MESSAGE(CourseProgress(1000, 1000, 1600) == 0.0F, "[pvp-course-progress]");
    CHECK_MESSAGE(CourseProgress(1300, 1000, 1600) == doctest::Approx(0.5F), "[pvp-course-progress]");
    CHECK_MESSAGE(CourseProgress(1150, 1000, 1300) == doctest::Approx(0.5F), "[pvp-course-progress] half the limit: the same place in half the time");
    CHECK_MESSAGE(CourseProgress(1600, 1000, 1600) == 1.0F, "[pvp-course-progress]");
    CHECK_MESSAGE(CourseProgress(9000, 1000, 1600) == 1.0F, "[pvp-course-progress] past the limit");
    CHECK_MESSAGE(CourseProgress(900, 1000, 1600) == 0.0F, "[pvp-course-progress] before the start");
    CHECK_MESSAGE(CourseProgress(9000, 1000, std::nullopt) == 0.0F, "[pvp-course-progress] no limit");
    CHECK_MESSAGE(CourseProgress(1000, 1000, 1000) == 0.0F, "[pvp-course-progress] a limit of no time");
}

TEST_CASE("PvP sky course: a moment lies between two looks, at one look on its time, and at the last one after it") {
    const std::vector<SkyLook> course = ThreeLooks();
    CHECK_MESSAGE((PlaceIn(course, 0.0F) == CoursePlace{0, 1, 0.0F}), "[pvp-course-place]");
    CHECK_MESSAGE((PlaceIn(course, 0.25F) == CoursePlace{0, 1, 0.5F}), "[pvp-course-place]");
    CHECK_MESSAGE((PlaceIn(course, 0.5F) == CoursePlace{1, 2, 0.0F}), "[pvp-course-place]");
    CHECK_MESSAGE((PlaceIn(course, 0.75F) == CoursePlace{2, 2, 0.0F}), "[pvp-course-place]");
    CHECK_MESSAGE((PlaceIn(course, 1.0F) == CoursePlace{2, 2, 0.0F}), "[pvp-course-place]");
}

TEST_CASE("PvP sky course: between two looks alone the numbers go straight, and a course's only look stays") {
    const std::vector<SkyLook> looks = ThreeLooks();
    const std::vector<SkyLook> course(looks.begin(), looks.begin() + 2);
    const auto at = [&](const float progress) { return NumbersAt(course, std::nullopt, progress, 60.0); };
    REQUIRE(at(0.125F).size() == 2);
    CHECK_MESSAGE((at(0.125F)[0].name == "color" && at(0.125F)[0].values == std::vector<double>{1.0, 1.0, 1.5}), "[pvp-course-mix]");
    CHECK_MESSAGE((at(0.125F)[1].name == "size" && at(0.125F)[1].values == std::vector<double>{15.0}), "[pvp-course-mix]");
    CHECK_MESSAGE(at(1.0F)[1].values == std::vector<double>{30.0}, "[pvp-course-mix] after the last: that one");
    const std::vector<SkyLook> one(looks.begin(), looks.begin() + 1);
    for (const float progress : {0.0F, 0.5F, 1.0F}) CHECK_MESSAGE(NumbersAt(one, std::nullopt, progress, 60.0)[1].values == std::vector<double>{10.0}, "[pvp-course-mix]");
}

TEST_CASE("PvP sky course: through several looks a number has each look's on its time, changes its speed nowhere at once and goes past none") {
    // It grows faster, stands, comes back and goes on again; and the time after the limit, of 4 s, goes on from there.
    const std::vector<double> sizes{0.0, 1.0, 5.0, 5.0, 2.0, 8.0};
    std::vector<SkyLook> course(sizes.size());
    for (std::size_t i = 0; i < sizes.size(); ++i) {
        course[i].at = static_cast<float>(i) / 5.0F;
        course[i].numbers = {{"size", {sizes[i]}}};
    }
    std::vector<SkyLook> looks{course.back(), course.back()};
    looks[0].at = 0.0F;
    looks[1].numbers[0].values = {20.0};
    const std::optional<SkyAfterLimit> after{{4.0F, looks, {}}};
    for (const double limit : {900.0, 10.0}) {
        CAPTURE(limit);
        const auto size = [&](const float moment) { return NumbersAt(course, after, moment, limit)[0].values[0]; };
        const auto speed = [&](const float from, const float to) {
            const auto seconds = [&](const float moment) { return moment <= 1.0F ? static_cast<double>(moment) * limit : limit + (static_cast<double>(moment) - 1.0) * 4.0; };
            return (size(to) - size(from)) / (seconds(to) - seconds(from));
        };
        for (std::size_t i = 0; i < sizes.size(); ++i) CHECK_MESSAGE(size(course[i].at) == sizes[i], "[pvp-course-smooth] look " << i);
        CHECK_MESSAGE(size(2.0F) == 20.0, "[pvp-course-smooth]");
        for (std::size_t i = 1; i < sizes.size(); ++i) {
            for (int k = 1; k < 20; ++k) {
                const double between = size(std::lerp(course[i - 1].at, course[i].at, static_cast<float>(k) / 20.0F));
                CHECK_MESSAGE((between >= std::min(sizes[i - 1], sizes[i]) && between <= std::max(sizes[i - 1], sizes[i])), "[pvp-course-smooth] past a look: " << between);
            }
        }
        for (std::size_t i = 1; i + 1 < sizes.size(); ++i) {
            const float at = course[i].at;
            CHECK_MESSAGE(speed(at - 1e-4F, at) * limit == doctest::Approx(speed(at, at + 1e-4F) * limit).epsilon(0.1).scale(1.0), "[pvp-course-smooth] on look " << i);
        }
        // Of the same time each side of the limit, on whichever of the two clocks.
        const double coming = speed(1.0F - static_cast<float>(0.01 / limit), 1.0F);
        const double leaving = speed(1.0F, 1.0F + 0.01F / 4.0F);
        CHECK_MESSAGE(coming > 0.0, "[pvp-course-smooth] " << coming);
        CHECK_MESSAGE(leaving == doctest::Approx(coming).epsilon(0.1), "[pvp-course-smooth] across the limit: " << coming << " and " << leaving);
    }
}

TEST_CASE("PvP sky course: the fog is mixed between the two of its own list, and there is none where the list is empty or the density 0") {
    // None up to half of the time, then a red one that comes, and a thicker blue one at three quarters.
    const std::vector<SkyFog> fogs{{0.0F, {1.0F, 0.0F, 0.0F}, 0.0F},
                                   {0.5F, {1.0F, 0.0F, 0.0F}, 0.0F},
                                   {0.625F, {1.0F, 0.0F, 0.0F}, 0.02F},
                                   {0.75F, {0.0F, 0.0F, 1.0F}, 0.04F}};
    for (const float none : {0.0F, 0.25F, 0.5F}) CHECK_MESSAGE(!FogAt(fogs, none), "[pvp-course-fog] " << none);
    const auto coming = FogAt(fogs, 0.5625F);
    REQUIRE(coming.has_value());
    CHECK_MESSAGE((coming->density == doctest::Approx(0.01F) && coming->color.x == 1.0F), "[pvp-course-fog]");
    const auto between = FogAt(fogs, 0.6875F);
    REQUIRE(between.has_value());
    CHECK_MESSAGE(between->density == doctest::Approx(0.03F), "[pvp-course-fog]");
    CHECK_MESSAGE((between->color.x == doctest::Approx(0.5F) && between->color.z == doctest::Approx(0.5F)), "[pvp-course-fog]");
    const auto last = FogAt(fogs, 1.0F);
    REQUIRE(last.has_value());
    CHECK_MESSAGE((last->density == 0.04F && last->color.z == 1.0F), "[pvp-course-fog] past the last: that one");
    CHECK_MESSAGE(!FogAt({}, 0.5F), "[pvp-course-fog] an empty list");
}

TEST_CASE("PvP sky course: the looks after the limit are read, and go on from the course's last one") {
    std::string error;
    const std::string looks = "[" + Later("0.5", R"({"size": 3})", R"(, "light_scale": 0.5)") + "," + Later("1", R"({"size": 9})", R"(, "light_scale": 0)") + "]";
    const std::string fog = R"(, "fog": [)" + FogText("0", "0.01") + "," + FogText("0.9", "0.02") + "]";
    const auto settings = ParseSkySettings(AfterLimit(looks, "4", R"(, "fog": [)" + FogText("0.25", "0.06") + "]", fog), error);
    REQUIRE_MESSAGE(settings.has_value(), error);
    const Sky& sky = settings->skies.at(0);
    REQUIRE_MESSAGE(sky.afterLimit.has_value(), "[pvp-after-limit-read]");
    CHECK_MESSAGE((sky.afterLimit->seconds == 4.0F && sky.course.size() == 1), "[pvp-after-limit-read]");
    const auto at = [&](const float moment) { return MomentOf(sky.course, sky.afterLimit, moment); };
    const auto size = [&](const float moment) { return NumbersAt(sky.course, sky.afterLimit, moment, 60.0).at(0).values.at(0); };
    const auto scale = [&](const float moment) { return LightScaleAt(at(moment).looks, at(moment).place); };
    const auto density = [&](const float moment) { return FogOf(sky.fog, sky.afterLimit, moment)->density; };
    CHECK_MESSAGE((size(0.5F) == 1.0 && scale(0.5F) == 1.0F), "[pvp-after-limit-mix] the round's");
    CHECK_MESSAGE((at(0.5F).looks.data() == sky.course.data() && density(0.45F) == doctest::Approx(0.015F)), "[pvp-after-limit-mix] not yet the last one's");
    CHECK_MESSAGE((size(1.0F) == 1.0 && scale(1.0F) == 1.0F && density(1.0F) == 0.02F), "[pvp-after-limit-mix] from the last look");
    CHECK_MESSAGE((size(1.25F) == doctest::Approx(1.625) && scale(1.25F) == 0.75F && density(1.125F) == doctest::Approx(0.04F)), "[pvp-after-limit-mix]");
    CHECK_MESSAGE((size(1.5F) == 3.0 && size(1.75F) == doctest::Approx(5.4375) && scale(1.75F) == 0.25F), "[pvp-after-limit-mix]");
    CHECK_MESSAGE((size(2.0F) == 9.0 && scale(2.0F) == 0.0F && density(2.0F) == 0.06F), "[pvp-after-limit-mix] and stays there");
    CHECK_MESSAGE(MomentOf(sky.course, std::nullopt, 1.5F).looks.data() == sky.course.data(), "[pvp-after-limit-mix] none: the course's last look stays");
    for (const SkyLook& look : sky.afterLimit->looks) CHECK_MESSAGE(look.light.diffuse == "d", "[pvp-after-limit-read] the last look's light");

    const auto kept = ParseSkySettings(AfterLimit(looks, "4", "", fog), error);
    REQUIRE_MESSAGE(kept.has_value(), error);
    CHECK_MESSAGE(FogOf(kept->skies.at(0).fog, kept->skies.at(0).afterLimit, 1.9F)->density == 0.02F, "[pvp-after-limit-mix] no fog written: the last one stays");
    const auto coming = ParseSkySettings(AfterLimit(looks, "4", R"(, "fog": [)" + FogText("0", "0") + "," + FogText("1", "0.02") + "]"), error);
    REQUIRE_MESSAGE(coming.has_value(), error);
    CHECK_MESSAGE(!FogOf(coming->skies.at(0).fog, coming->skies.at(0).afterLimit, 1.0F), "[pvp-after-limit-mix] none before the limit");
    CHECK_MESSAGE(FogOf(coming->skies.at(0).fog, coming->skies.at(0).afterLimit, 1.5F)->density == 0.01F, "[pvp-after-limit-mix] one that only comes then");
}

TEST_CASE("PvP sky course: a number that surges doubles its growth every so many seconds, on top of the round's, up to its last value") {
    std::string error;
    const std::string start = R"({"size": 0, "width": 3, "color": [1, 0], "zoom": 1})";
    // It grows by 1 in a round of 100 s and would go on so; what is missing at the end, 4 s after the limit, is what surges.
    const auto settings = ParseSkySettings(Course("[" + Look("0", start) + "," + Look("1", R"({"size": 1, "width": 3, "color": [1, 0], "zoom": 2})") + "]",
                                                  R"(, "after_limit": {"seconds": 8, "course": [)" + Later("0.5", R"({"width": 5})") + "]" +
                                                      Surge("2", R"({"size": 9.04, "color": [1, 8]})") + "}"), error);
    REQUIRE_MESSAGE(settings.has_value(), error);
    const Sky& sky = settings->skies.at(0);
    const auto at = [&](const double seconds, const std::size_t number, const std::size_t value = 0) {
        const double moment = seconds <= 0.0 ? 1.0 + seconds / 100.0 : 1.0 + seconds / 8.0;
        return NumbersAt(sky.course, sky.afterLimit, static_cast<float>(moment), 100.0).at(number).values.at(value);
    };
    // By name: color, size, width, zoom.
    for (const double seconds : {-12.0, -2.0, 0.0, 2.0}) {
        CAPTURE(seconds);
        const double share = std::exp2((seconds - 4.0) / 2.0);
        CHECK_MESSAGE(at(seconds, 1) == doctest::Approx(1.0 + seconds / 100.0 + 8.0 * share).epsilon(1e-5), "[pvp-course-surge]");
        CHECK_MESSAGE((at(seconds, 0, 0) == doctest::Approx(1.0) && at(seconds, 0, 1) == doctest::Approx(8.0 * share).epsilon(1e-5)), "[pvp-course-surge] each value its own");
    }
    CHECK_MESSAGE((at(4.0, 1) == doctest::Approx(9.04).epsilon(1e-6) && at(8.0, 1) == at(4.0, 1) && at(8.0, 0, 1) == 8.0), "[pvp-course-surge] there at the last look, and it stays");
    CHECK_MESSAGE((at(-2.0, 2) == 3.0 && at(4.0, 2) == 5.0), "[pvp-course-surge] another goes by the looks");
    CHECK_MESSAGE((at(0.0, 3) == 2.0 && at(4.0, 3) == 2.0), "[pvp-course-surge] one that no look after the limit has stays");
    CHECK_MESSAGE(NumbersAt(sky.course, sky.afterLimit, 0.0F, std::nullopt).at(1).values.at(0) == 0.0, "[pvp-course-surge] no limit to go up to: none of it");
}

TEST_CASE("PvP sky course: the camera shakes after the limit no further than the file says, stands from the last on, and is steady without it") {
    std::string error;
    const std::string one = "[" + Later("1") + "]";
    const auto shaken = ParseSkySettings(AfterLimit(one, "4", R"(, "camera_shake": [{"at": 0, "degrees": 2}, {"at": 0.25, "degrees": 0}, {"at": 0.5, "degrees": 0}, {"at": 0.75, "degrees": 1}])"), error);
    REQUIRE_MESSAGE(shaken.has_value(), error);
    const SkyAfterLimit& after = *shaken->skies.at(0).afterLimit;
    const auto degrees = [&](const float gone) {
        const CameraTilt tilt = CameraTiltAt(after, gone);
        return std::max(std::abs(tilt.pitch), std::abs(tilt.roll)) * 180.0F / std::numbers::pi_v<float>;
    };
    const auto most = [&](const float from, const float to) {
        float furthest = 0.0F;
        for (float gone = from; gone < to; gone += 0.001F) furthest = std::max(furthest, degrees(gone));
        return furthest;
    };
    const float first = most(0.0F, 0.05F);
    CHECK_MESSAGE((first > 1.2F && first <= 2.0F), "[pvp-after-limit-camera] at first " << first);
    CHECK_MESSAGE(most(0.25F, 0.5F) < 1e-4F, "[pvp-after-limit-camera] none between");
    CHECK_MESSAGE((most(0.55F, 0.6F) < 0.41F && most(0.7F, 0.75F) > 0.6F && most(0.7F, 0.75F) <= 1.0F), "[pvp-after-limit-camera] more and more");
    for (const float gone : {0.8F, 0.93F, 1.0F}) {
        const CameraTilt now = CameraTiltAt(after, gone);
        const CameraTilt last = CameraTiltAt(after, 0.75F);
        CHECK_MESSAGE((now.pitch == last.pitch && now.roll == last.roll && degrees(gone) > 0.0F), "[pvp-after-limit-camera] it stands as it was last");
    }
    const auto steady = ParseSkySettings(AfterLimit(one), error);
    REQUIRE_MESSAGE(steady.has_value(), error);
    const CameraTilt none = CameraTiltAt(*steady->skies.at(0).afterLimit, 0.01F);
    CHECK_MESSAGE((none.pitch == 0.0F && none.roll == 0.0F), "[pvp-after-limit-camera] a file that does not say it");
}

TEST_CASE("PvP sky course: what the file may not say of the time after the limit") {
    struct Refused {
        std::string text;
        std::string says;
    };
    const std::string one = "[" + Later("1") + "]";
    const std::string none = "[" + Later("1", "{}") + "]";
    const std::string fog = R"(, "fog": [)" + FogText("0") + "]";
    for (const Refused& refused : std::vector<Refused>{
             {R"({"version": 1, "skies": [{"id": "a", "image": "i", "after_limit": {"seconds": 4, "course": )" + one + "}}]}", "after_limit"},
             {AfterLimit(one, "0"), "seconds"},
             {AfterLimit(one, R"(4, "skip": true)"), "skip"},
             {AfterLimit("1"), "the course of the after_limit of the sky 'a' is not an array"},
             {AfterLimit("[]"), "empty"},
             {AfterLimit("[" + Later("0") + "]"), "the course of the after_limit of the sky 'a', entry 1: at is not later"},
             {AfterLimit("[" + Later("0.5") + "," + Later("0.5") + "]"), "the course of the after_limit of the sky 'a', entry 2: at is not later"},
             {AfterLimit("[" + Later("1.1") + "]"), "at"},
             {AfterLimit("[" + Later("1", R"({"width": 1})") + "]"), "entry 1: width is not one of the course's"},
             {AfterLimit("[" + Later("1", R"({"size": [1, 2]})") + "]"), "entry 1: size is not one of the course's"},
             {AfterLimit("[" + Later("1", R"({"size": 1})", "") + "]"), "light_scale"},
             {AfterLimit(one, "4", Surge("2")), "entry 1: the surge has size already"},
             {AfterLimit(none, "4", Surge("0")), "doubles_seconds"},
             {AfterLimit(none, "4", Surge("2", R"({"width": 1})")), "width is not one of the course's"},
             {AfterLimit(none, "4", Surge("2", R"({"size": [1, 2]})")), "size is not one of the course's"},
             {AfterLimit(none, "4", Surge("2", R"({"size": 1}, "from": 1)")), "from"},
             {AfterLimit(none, "4", R"(, "surge": 2)"), "surge"},
             {AfterLimit(none, "4", R"(, "surge": {"doubles_seconds": 2})"), "parameters"},
             {AfterLimit(none, "4", R"(, "surge": {"parameters": {}})"), "doubles_seconds"},
             {AfterLimit("[" + Later("1", R"({"size": 1})", R"(, "light_scale": -0.1)") + "]"), "light_scale"},
             {AfterLimit("[" + Later("1", R"({"size": 1})", std::string(R"(, "light_scale": 1, )") + kLight) + "]"), "light"},
             {AfterLimit("[" + Later("1", R"({"size": 1})", R"(, "light_scale": 1)" + fog) + "]"), "fog"},
             {AfterLimit(one, "4", fog, fog), "the fog of the after_limit of the sky 'a', entry 1: at is not later"},
             {AfterLimit(one, "4", R"(, "fog": [)" + FogText("0.5") + "]"), "the fog of the after_limit of the sky 'a', entry 1: at is not 0"},
             {AfterLimit(one, "4", R"(, "fog": [])", fog), "the fog of the after_limit of the sky 'a' is empty"},
             {AfterLimit(one, "4", R"(, "camera_shake": 1)"), "the camera_shake of the after_limit of the sky 'a' is not an array"},
             {AfterLimit(one, "4", R"(, "camera_shake": [{"at": 0.5, "degrees": 1}])"), "the camera_shake of the after_limit of the sky 'a', entry 1: at is not 0"},
             {AfterLimit(one, "4", R"(, "camera_shake": [{"at": 0, "degrees": -1}])"), "degrees"},
             {AfterLimit(one, "4", R"(, "camera_shake": [{"at": 0, "degrees": 1, "roll": 1}])"), "roll"},
         }) {
        CAPTURE(refused.text);
        std::string error;
        CHECK_FALSE_MESSAGE(ParseSkySettings(refused.text, error).has_value(), "[pvp-after-limit-refused]");
        CHECK_MESSAGE(error.find(refused.says) != std::string::npos, "[pvp-after-limit-refused] " << error);
    }
    std::string error;
    CHECK_MESSAGE(ParseSkySettings(AfterLimit("[" + Later("1", R"({"size": 1})", R"(, "light_scale": 2)") + "]"), error).has_value(),
                  "[pvp-after-limit-read] more light: " << error);
}

TEST_CASE("PvP sky course: the show of the time limit is the sky's, whose after_limit says how long it goes on") {
    const std::string later = "[" + Later("1") + "]";
    std::string error;
    const auto read = ParseSkySettings(AfterLimit(later, "4", "", R"(, "time_up_show": "a.show")"), error);
    REQUIRE_MESSAGE(read.has_value(), error);
    CHECK_MESSAGE(read->skies[0].timeUpShow == "a.show", "[show-sky-read]");
    const auto none = ParseSkySettings(AfterLimit(later), error);
    REQUIRE_MESSAGE(none.has_value(), error);
    CHECK_MESSAGE(none->skies[0].timeUpShow.empty(), "[show-sky-read] none");
    for (const auto& [text, says] : std::vector<std::pair<std::string, std::string>>{
             {AfterLimit(later, "4", "", R"(, "time_up_show": "")"), "the sky 'a' has an empty time_up_show"},
             {Course("[" + Look("0") + "]", R"(, "time_up_show": "a.show")"), "the sky 'a' has a time_up_show without an after_limit"},
             {R"({"version": 1, "skies": [{"id": "a", "image": "i", "time_up_show": "a.show"}]})", "time_up_show"}}) {
        CAPTURE(text);
        CHECK_FALSE_MESSAGE(ParseSkySettings(text, error).has_value(), "[show-sky-refused]");
        CHECK_MESSAGE(error.find(says) != std::string::npos, "[show-sky-refused] " << error);
    }
}

// The user's words (2026-12-29): the hole goes on in one piece, faster and faster if it likes, but does not change at once.
static std::vector<Sky> ShippedSkies() {
    std::ifstream file(std::string(PVP_CONTENT_ROOT) + "/skies/skies.json");
    REQUIRE(file);
    std::stringstream text;
    text << file.rdbuf();
    std::string error;
    const auto settings = ParseSkySettings(text.str(), error);
    REQUIRE_MESSAGE(settings.has_value(), error);
    return settings->skies;
}

TEST_CASE("PvP sky course: the shipped black hole grows from the start until it covers the sky, without a stop or a jump, and its fog goes on") {
    const std::vector<Sky> skies = ShippedSkies();
    const auto sky = std::ranges::find(skies, "kiriyu_black_hole", &Sky::id);
    REQUIRE(sky != skies.end());
    REQUIRE(sky->afterLimit.has_value());
    const auto& numbers = sky->course.front().numbers;
    const auto radius = static_cast<std::size_t>(std::distance(numbers.begin(), std::ranges::find(numbers, "radius", &SkyNumbers::name)));
    REQUIRE(radius < numbers.size());
    // A frame is a 60th of a second. In it the speed (degrees per second) grows by no more than the factor, but for what no
    // one sees: 0.5 degrees per second are 0.13 pixels a frame, of 1080 over the game's view, 69 degrees high. Next to a hole that
    // hardly moves any speed is many times as fast.
    constexpr double kFrame = 1.0 / 60.0;
    constexpr double kFactor = 1.3;
    constexpr double kUnseen = 0.5;
    // What is seen as sudden: every frame can keep to its factor, and a second still be 170 times as fast as the one before. So
    // half a second is held against the half second before it, too, with nothing left out as unseen: that adds up in it. The
    // surge the user chose (it doubles every 2 s) makes 1.19 of it.
    constexpr double kSuddenly = 1.2;
    constexpr std::size_t kHalfSecond = 30;
    // Never slower (but for the last bits of a float). And of its own size it grows by as much every second, or more: where
    // that falls back, it is seen as fast and then slow (the user, 2026-12-30). A smaller one than a degree is a dot.
    constexpr double kSlowest = 0.99;
    constexpr double kShareKept = 0.9;
    constexpr double kDot = 1.0;
    const double after = sky->afterLimit->seconds;
    for (const double limit : {900.0, 600.0, 120.0, 30.0}) {
        CAPTURE(limit);
        const auto momentAt = [&](const double seconds) { return static_cast<float>(seconds <= limit ? seconds / limit : 1.0 + (seconds - limit) / after); };
        const double covered = limit + after * static_cast<double>(sky->afterLimit->looks.back().at);
        double size = NumbersAt(sky->course, sky->afterLimit, 0.0F, limit)[radius].values[0];
        CHECK_MESSAGE((size >= 0.0 && size < 0.01), "[pvp-course-shipped-hole] none at the start: " << size);
        std::optional<double> speed;
        std::vector<double> sizes{size};
        double sudden = -1e9;
        double least = 1e9;
        double jump = -1e9;
        double slowest = 1.0;
        double fastest = 0.0;
        for (int frame = 1; frame * kFrame < covered; ++frame) {
            const double now = NumbersAt(sky->course, sky->afterLimit, momentAt(frame * kFrame), limit)[radius].values[0];
            const double grows = (now - size) / kFrame;
            least = std::min(least, grows);
            if (speed) jump = std::max(jump, grows - kFactor * *speed);
            fastest = std::max(fastest, grows);
            slowest = std::min(slowest, grows / fastest);
            size = now;
            speed = grows;
            sizes.push_back(now);
            if (sizes.size() <= 2 * kHalfSecond) continue;
            const double middle = sizes[sizes.size() - 1 - kHalfSecond];
            const double before = middle - sizes[sizes.size() - 1 - 2 * kHalfSecond];
            sudden = std::max(sudden, (now - middle) / before);
        }
        CHECK_MESSAGE(least > 0.0, "[pvp-course-shipped-hole] it stops: " << least);
        CHECK_MESSAGE(jump <= kUnseen, "[pvp-course-shipped-hole] it is suddenly faster by " << jump);
        CHECK_MESSAGE(sudden <= kSuddenly, "[pvp-course-shipped-hole] in half a second it is faster by " << sudden << " times");
        CHECK_MESSAGE(slowest >= kSlowest, "[pvp-course-shipped-hole] it slows down to " << slowest);
        double share = 0.0;
        double kept = 1.0;
        for (std::size_t frame = 0; frame + (2 * kHalfSecond) < sizes.size(); frame += kHalfSecond) {
            if (sizes[frame] < kDot) continue;
            const double now = std::log(sizes[frame + (2 * kHalfSecond)] / sizes[frame]);
            share = std::max(share, now);
            kept = std::min(kept, now / share);
        }
        CHECK_MESSAGE(kept >= kShareKept, "[pvp-course-shipped-hole] of its size it grows by " << kept << " of what it did");
        // The whole sky is taken 3.6 s after the limit: from then on there are only the eyes.
        if (limit == 900.0) CHECK_MESSAGE(sizes[(900 * 60) + 216] == doctest::Approx(180.0).epsilon(0.001), "[pvp-course-shipped-hole] the whole sky");
        // At the limit: how much of the surge is seen before it, about 12 s of it. A time to double of 1.9 or 2.1 s is not this.
        if (limit == 900.0) CHECK_MESSAGE(sizes[54000] == doctest::Approx(75.1).epsilon(0.02), "[pvp-course-shipped-hole] at the limit");
        // Black, all three of them: what is left of any is seen in the last of it.
        const std::vector<SkyNumbers> last = NumbersAt(sky->course, sky->afterLimit, 2.0F, limit);
        const auto of = [&](const std::string& name) { return std::ranges::find(last, name, &SkyNumbers::name)->values; };
        const SkyFog dark = FogOf(sky->fog, sky->afterLimit, 2.0F).value();
        CHECK_MESSAGE((of("haze") == std::vector<double>{0.0} && of("haze_color") == std::vector<double>(3, 0.0)), "[pvp-course-shipped-black] the sky");
        CHECK_MESSAGE(sky->afterLimit->looks.back().lightScale == 0.0F, "[pvp-course-shipped-black] the light");
        CHECK_MESSAGE((dark.color.x == 0.0F && dark.color.y == 0.0F && dark.color.z == 0.0F), "[pvp-course-shipped-black] the fog");
        // As the hole does: the same curve to a later end, were the time after the limit another.
        const double doubled = std::exp2((covered - limit - 3.92) / 2.0);
        CHECK_MESSAGE((of("edge")[0] == doctest::Approx(0.15 + 0.726 * doubled).epsilon(0.02) && of("ring_width")[0] == doctest::Approx(0.35 + 1.397 * doubled).epsilon(0.02)),
                      "[pvp-course-shipped-hole] its rim grows with it: " << of("edge")[0] << ", " << of("ring_width")[0]);

        // The fog about the limit, and to the end: no thinner than it was, and no other colour at once.
        std::optional<SkyFog> fog = FogOf(sky->fog, sky->afterLimit, momentAt(limit - 1.0));
        REQUIRE(fog.has_value());
        for (double seconds = limit - 1.0 + kFrame; seconds < limit + after; seconds += kFrame) {
            const std::optional<SkyFog> next = FogOf(sky->fog, sky->afterLimit, momentAt(seconds));
            REQUIRE(next.has_value());
            CHECK_MESSAGE(next->density >= fog->density - 1e-6F, "[pvp-course-shipped-fog] thinner at " << seconds - limit);
            CHECK_MESSAGE(GYO::Engine::Math::Length(next->color - fog->color) < 0.02F, "[pvp-course-shipped-fog] another colour at " << seconds - limit);
            fog = next;
        }
    }
}

TEST_CASE("PvP sky course: a team's next leg waits for what is carried through the end of every shipped sky, and 15 s more to load") {
    std::string error;
    const auto match = object_fps_pvp::world::ReadMatchConfig(PVP_CONTENT_ROOT, error);
    REQUIRE_MESSAGE(match.has_value(), error);
    for (const Sky& sky : ShippedSkies()) {
        if (sky.afterLimit) CHECK_MESSAGE(match->handInTimeoutSeconds >= 15.0 + sky.afterLimit->seconds, "[pvp-eyes-hand-in] " << sky.id << ": " << match->handInTimeoutSeconds);
    }
}

TEST_CASE("PvP sky course: the shipped eyes: the first about 12 s before the limit, all of them at the viewer only after it, and shut in the end") {
    const std::vector<Sky> skies = ShippedSkies();
    const auto sky = std::ranges::find(skies, "kiriyu_black_hole", &Sky::id);
    REQUIRE(sky != skies.end());
    REQUIRE(sky->afterLimit.has_value());
    const auto at = [&](const std::string& name, const float moment, const std::optional<double> limit) {
        const std::vector<SkyNumbers> numbers = NumbersAt(sky->course, sky->afterLimit, moment, limit);
        const auto found = std::ranges::find(numbers, name, &SkyNumbers::name);
        REQUIRE(found != numbers.end());
        return found->values.at(0);
    };
    CHECK_MESSAGE(at("eyes", 0.0F, std::nullopt) == 0.0, "[pvp-eyes-clock] a round without a limit has none");
    for (const double limit : {900.0, 120.0, 30.0}) {
        CAPTURE(limit);
        const auto before = [&](const double seconds) { return static_cast<float>(1.0 - seconds / limit); };
        const double all = sky->afterLimit->seconds;
        const auto after = [&](const double seconds) { return static_cast<float>(1.0 + seconds / all); };
        // How often the number has still to double is when each opens (black_hole_eyes.py): the first at 8.16.
        CHECK_MESSAGE(-std::log2(at("eyes", before(14.0), limit)) > 8.5, "[pvp-eyes-clock] none 14 s before");
        CHECK_MESSAGE(-std::log2(at("eyes", before(12.0), limit)) == doctest::Approx(7.96).epsilon(0.005), "[pvp-eyes-clock] the first 12 s before");
        CHECK_MESSAGE(-std::log2(at("eyes", 1.0F, limit)) == doctest::Approx(1.96).epsilon(0.005), "[pvp-eyes-clock] at the limit");
        CHECK_MESSAGE((at("eyes_stare", before(0.1), limit) == 0.0 && at("eyes_stare", 1.0F, limit) == 0.0), "[pvp-eyes-stare] not before the limit");
        double stare = 0.0;
        for (int frame = 1; frame <= std::lround(60.0 * all); ++frame) {
            const double now = at("eyes_stare", after(frame / 60.0), limit);
            CHECK_MESSAGE((now >= stare && now <= 1.0), "[pvp-eyes-stare] frame " << frame << ": " << now << " after " << stare);
            if (frame >= 73) CHECK_MESSAGE(now == 1.0, "[pvp-eyes-stare] held from 1.2 s on: frame " << frame);
            stare = now;
        }
        CHECK_MESSAGE((at("eyes_shut", after(all - 0.9), limit) == 0.0 && at("eyes_shut", 2.0F, limit) == 1.0), "[pvp-eyes-shut] at the end, and all of them");
        // The street is black as the hole has the whole sky, and goes dark evenly until then (the user's wish: not at once):
        // as much less to the eye in every part of the time, which is about the light's root of 2.2.
        constexpr double kBlack = 3.6;
        for (double seconds = 0.0; seconds < all; seconds += 0.1) {
            const SkyMoment now = MomentOf(sky->course, sky->afterLimit, after(seconds));
            const float light = LightScaleAt(now.looks, now.place);
            CHECK_MESSAGE(std::pow(static_cast<double>(light), 1.0 / 2.2) == doctest::Approx(std::max(0.0, 1.0 - seconds / kBlack)).epsilon(0.03), "[pvp-eyes-street] " << light << " at " << seconds);
        }
        // Then nothing moves for a second, and they shake, more and more, the camera with them, until all of it stands.
        CHECK_MESSAGE((at("eyes_still", after(all - 4.4), limit) == 1.0 && at("eyes_still", after(all - 3.6), limit) == 1.0), "[pvp-eyes-shake] still before it");
        CHECK_MESSAGE((at("eyes_still", after(all - 2.0), limit) == 0.0 && at("eyes_still", after(all - 0.99), limit) == 1.0), "[pvp-eyes-shake] and after it");
        double shake = 0.0;
        for (double seconds = 0.0; seconds < all; seconds += 0.05) {
            const double now = at("eyes_shake", after(seconds), limit);
            CHECK_MESSAGE((now >= shake && now <= 1.0 && (now > 0.0) == (seconds > all - 3.499)), "[pvp-eyes-shake] " << now << " at " << seconds);
            const CameraTilt tilt = CameraTiltAt(*sky->afterLimit, static_cast<float>(seconds / all));
            if (seconds > 0.3 && now == 0.0) CHECK_MESSAGE((std::abs(tilt.pitch) + std::abs(tilt.roll)) < 1e-6F, "[pvp-eyes-shake] the camera is steady at " << seconds);
            shake = now;
        }
        CHECK_MESSAGE(shake == 1.0, "[pvp-eyes-shake] all of it");
        const CameraTilt stands = CameraTiltAt(*sky->afterLimit, static_cast<float>((all - 1.0) / all));
        const CameraTilt last = CameraTiltAt(*sky->afterLimit, 1.0F);
        CHECK_MESSAGE((stands.pitch == doctest::Approx(last.pitch) && stands.roll == doctest::Approx(last.roll)), "[pvp-eyes-shake] the camera stands with them");
    }
}
