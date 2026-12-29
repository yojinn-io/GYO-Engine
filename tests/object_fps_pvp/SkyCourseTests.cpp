// A sky that changes with the round (present/Skies.hpp's course, present/SkyCourse.hpp; v8-product-pvp-black-hole-sky
// declaration 8.1, H1 to H3): what its data says and may not say, how far the round is, and what is between two looks.
#include <doctest/doctest.h>

#include "object_fps_pvp/present/SkyCourse.hpp"

#include <optional>
#include <string>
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

// A course of one look (its fog: more), with looks after the limit.
std::string AfterLimit(const std::string& looks, const std::string& more = "", const std::string& seconds = "4") {
    return R"({"version": 1, "skies": [{"id": "a", "material": "m", "course": [)" + Look("0", R"({"size": 1})", more) +
           R"(], "after_limit": {"seconds": )" + seconds + R"(, "course": )" + looks + "}}]}";
}

std::string Later(const std::string& at, const std::string& parameters = R"({"size": 1})", const std::string& more = R"(, "light_scale": 1)") {
    return R"({"at": )" + at + R"(, "parameters": )" + parameters + more + "}";
}

// Clear at the start, a thin red fog at half of the time, a thicker blue one at three quarters.
std::vector<SkyLook> ThreeLooks() {
    std::vector<SkyLook> course(3);
    course[0].numbers = {{"color", {0.0, 1.0, 2.0}}, {"size", {10.0}}};
    course[1].at = 0.5F;
    course[1].numbers = {{"color", {4.0, 1.0, 0.0}}, {"size", {30.0}}};
    course[1].fog = SkyFog{{1.0F, 0.0F, 0.0F}, 0.02F};
    course[2].at = 0.75F;
    course[2].numbers = {{"color", {4.0, 1.0, 0.0}}, {"size", {50.0}}};
    course[2].fog = SkyFog{{0.0F, 0.0F, 1.0F}, 0.04F};
    return course;
}
} // namespace

TEST_CASE("PvP sky course: a sky with a material is read with its looks: their time, numbers, light and fog") {
    std::string error;
    const auto settings = ParseSkySettings(
        Course("[" + Look("0", R"({"size": 2, "color": [1, 0.5, 0]})") + "," +
               Look("0.8", R"({"color": [0, 0, 0], "size": 3})", R"(, "fog": {"color": [0.5, 0.25, 0], "density": 0.01})") + "]"), error);
    REQUIRE_MESSAGE(settings.has_value(), error);
    const Sky& sky = settings->skies.at(0);
    CHECK_MESSAGE((sky.material == "m" && sky.image.empty() && !sky.light), "[pvp-course-read]");
    REQUIRE(sky.course.size() == 2);
    CHECK_MESSAGE((sky.course[0].at == 0.0F && sky.course[1].at == 0.8F), "[pvp-course-read]");
    REQUIRE(sky.course[0].numbers.size() == 2);
    CHECK_MESSAGE((sky.course[0].numbers[0].name == "color" && sky.course[0].numbers[0].values == std::vector<double>{1.0, 0.5, 0.0}), "[pvp-course-read]");
    CHECK_MESSAGE((sky.course[0].numbers[1].name == "size" && sky.course[0].numbers[1].values == std::vector<double>{2.0}), "[pvp-course-read]");
    CHECK_MESSAGE((sky.course[0].light.diffuse == "d" && sky.course[0].light.specular == "s"), "[pvp-course-read]");
    CHECK_MESSAGE(!sky.course[0].fog, "[pvp-course-read] no fog where none is written");
    REQUIRE(sky.course[1].fog.has_value());
    CHECK_MESSAGE((sky.course[1].fog->color.x == 0.5F && sky.course[1].fog->color.y == 0.25F && sky.course[1].fog->density == 0.01F), "[pvp-course-read]");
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
             {Course("[" + Look("0.1") + "]"), "forward"},
             {Course("[" + Look("0") + "," + Look("0") + "]"), "forward"},
             {Course("[" + Look("0") + "," + Look("0.5") + "," + Look("0.4") + "]"), "forward"},
             {Course("[" + Look("0") + "," + Look("1.1") + "]"), "at"},
             {Course(R"([{"parameters": {}, "light": {"diffuse": "d", "specular": "s"}}])"), "at"},
             {Course(R"([{"at": 0, "light": {"diffuse": "d", "specular": "s"}}])"), "parameters"},
             {Course(R"([{"at": 0, "parameters": {}}])"), "light"},
             {Course("[" + Look("0", R"({"size": 1})", R"(, "tint": 1)") + "]"), "tint"},
             {Course("[" + Look("0", R"({"size": "1"})") + "]"), "size"},
             {Course("[" + Look("0", R"({"size": [1, "1"]})") + "]"), "size"},
             {Course("[" + Look("0") + "," + Look("1", R"({"width": 1})") + "]"), "same parameters"},
             {Course("[" + Look("0") + "," + Look("1", R"({"size": 1, "width": 1})") + "]"), "same parameters"},
             {Course("[" + Look("0") + "," + Look("1", R"({"size": [1, 2]})") + "]"), "same parameters"},
             {Course("[" + Look("0", "{}", R"(, "fog": {"density": 1})") + "]"), "color"},
             {Course("[" + Look("0", "{}", R"(, "fog": {"color": [0, 0, 0]})") + "]"), "density"},
             {Course("[" + Look("0", "{}", R"(, "fog": {"color": [0, 0, 0], "density": 0})") + "]"), "density"},
             {Course("[" + Look("0", "{}", R"(, "fog": {"color": [0, 0, 0], "density": 1, "far": 1})") + "]"), "far"},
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

TEST_CASE("PvP sky course: the numbers and the fog are mixed by the share of the later look") {
    const std::vector<SkyLook> course = ThreeLooks();
    const auto at = [&](const float progress) { return NumbersAt(course, PlaceIn(course, progress)); };
    REQUIRE(at(0.125F).size() == 2);
    CHECK_MESSAGE((at(0.125F)[0].name == "color" && at(0.125F)[0].values == std::vector<double>{1.0, 1.0, 1.5}), "[pvp-course-mix]");
    CHECK_MESSAGE((at(0.125F)[1].name == "size" && at(0.125F)[1].values == std::vector<double>{15.0}), "[pvp-course-mix]");
    CHECK_MESSAGE(at(0.5F)[1].values == std::vector<double>{30.0}, "[pvp-course-mix] on a look: that look");
    CHECK_MESSAGE(at(1.0F)[1].values == std::vector<double>{50.0}, "[pvp-course-mix]");

    const auto fog = [&](const float progress) { return FogAt(course, PlaceIn(course, progress)); };
    CHECK_MESSAGE(!fog(0.0F), "[pvp-course-fog] none at a look without one");
    REQUIRE(fog(0.25F).has_value());
    CHECK_MESSAGE(fog(0.25F)->density == doctest::Approx(0.01F), "[pvp-course-fog]");
    CHECK_MESSAGE((fog(0.25F)->color.x == 1.0F && fog(0.25F)->color.z == 0.0F), "[pvp-course-fog] coming from none, its colour is whole");
    REQUIRE(fog(0.625F).has_value());
    CHECK_MESSAGE(fog(0.625F)->density == doctest::Approx(0.03F), "[pvp-course-fog]");
    CHECK_MESSAGE((fog(0.625F)->color.x == doctest::Approx(0.5F) && fog(0.625F)->color.z == doctest::Approx(0.5F)), "[pvp-course-fog]");

    std::vector<SkyLook> clearing = course;
    clearing[2].fog.reset();
    const auto thinner = FogAt(clearing, PlaceIn(clearing, 0.625F));
    REQUIRE(thinner.has_value());
    CHECK_MESSAGE((thinner->density == doctest::Approx(0.01F) && thinner->color.x == 1.0F), "[pvp-course-fog] going to none too");
    CHECK_MESSAGE(!FogAt(clearing, PlaceIn(clearing, 0.75F)), "[pvp-course-fog]");
}

TEST_CASE("PvP sky course: the looks after the limit are read, and go on from the course's last one") {
    std::string error;
    const std::string fog = R"(, "fog": {"color": [0.5, 0, 0], "density": 0.02})";
    const auto settings = ParseSkySettings(
        AfterLimit("[" + Later("0.5", R"({"size": 3})", R"(, "light_scale": 0.5, "fog": {"color": [0, 0, 0], "density": 0.06})") + "," +
                       Later("1", R"({"size": 9})", R"(, "light_scale": 0, "fog": {"color": [0, 0, 0], "density": 0.06})") + "]", fog), error);
    REQUIRE_MESSAGE(settings.has_value(), error);
    const Sky& sky = settings->skies.at(0);
    REQUIRE_MESSAGE(sky.afterLimit.has_value(), "[pvp-after-limit-read]");
    CHECK_MESSAGE((sky.afterLimit->seconds == 4.0F && sky.course.size() == 1), "[pvp-after-limit-read]");
    const auto at = [&](const float moment) { return MomentOf(sky.course, sky.afterLimit, moment); };
    const auto size = [&](const float moment) { return NumbersAt(at(moment).looks, at(moment).place).at(0).values.at(0); };
    const auto scale = [&](const float moment) { return LightScaleAt(at(moment).looks, at(moment).place); };
    const auto density = [&](const float moment) { return FogAt(at(moment).looks, at(moment).place)->density; };
    CHECK_MESSAGE((size(0.5F) == 1.0 && scale(0.5F) == 1.0F), "[pvp-after-limit-mix] the round's");
    CHECK_MESSAGE((size(1.0F) == 1.0 && scale(1.0F) == 1.0F && density(1.0F) == 0.02F), "[pvp-after-limit-mix] from the last look");
    CHECK_MESSAGE((size(1.25F) == 2.0 && scale(1.25F) == 0.75F && density(1.25F) == doctest::Approx(0.04F)), "[pvp-after-limit-mix]");
    CHECK_MESSAGE((size(1.75F) == 6.0 && scale(1.75F) == 0.25F), "[pvp-after-limit-mix]");
    CHECK_MESSAGE((size(2.0F) == 9.0 && scale(2.0F) == 0.0F), "[pvp-after-limit-mix] and stays there");
    CHECK_MESSAGE(MomentOf(sky.course, std::nullopt, 1.5F).looks.data() == sky.course.data(), "[pvp-after-limit-mix] none: the course's last look stays");
    for (const SkyLook& look : sky.afterLimit->looks) CHECK_MESSAGE(look.light.diffuse == "d", "[pvp-after-limit-read] the last look's light");
}

TEST_CASE("PvP sky course: what the file may not say of the time after the limit") {
    struct Refused {
        std::string text;
        std::string says;
    };
    const std::string one = "[" + Later("1") + "]";
    const std::string fog = R"(, "fog": {"color": [0, 0, 0], "density": 1})";
    for (const Refused& refused : std::vector<Refused>{
             {R"({"version": 1, "skies": [{"id": "a", "image": "i", "after_limit": {"seconds": 4, "course": )" + one + "}}]}", "after_limit"},
             {AfterLimit(one, "", "0"), "seconds"},
             {AfterLimit(one, "", R"(4, "skip": true)"), "skip"},
             {AfterLimit("1"), "array"},
             {AfterLimit("[]"), "empty"},
             {AfterLimit("[" + Later("0") + "]"), "forward"},
             {AfterLimit("[" + Later("0.5") + "," + Later("0.5") + "]"), "forward"},
             {AfterLimit("[" + Later("1.1") + "]"), "at"},
             {AfterLimit("[" + Later("1", R"({"width": 1})") + "]"), "same parameters"},
             {AfterLimit("[" + Later("1", R"({"size": [1, 2]})") + "]"), "same parameters"},
             {AfterLimit("[" + Later("1", R"({"size": 1})", "") + "]"), "light_scale"},
             {AfterLimit("[" + Later("1", R"({"size": 1})", R"(, "light_scale": -0.1)") + "]"), "light_scale"},
             {AfterLimit("[" + Later("1", R"({"size": 1})", std::string(R"(, "light_scale": 1, )") + kLight) + "]"), "light"},
             {AfterLimit(one, fog), "no fog"},
         }) {
        CAPTURE(refused.text);
        std::string error;
        CHECK_FALSE_MESSAGE(ParseSkySettings(refused.text, error).has_value(), "[pvp-after-limit-refused]");
        CHECK_MESSAGE(error.find(refused.says) != std::string::npos, "[pvp-after-limit-refused] " << error);
    }
    std::string error;
    CHECK_MESSAGE(ParseSkySettings(AfterLimit("[" + Later("1", R"({"size": 1})", R"(, "light_scale": 2)" + fog) + "]"), error).has_value(),
                  "[pvp-after-limit-read] a fog that only comes then, and more light: " << error);
}
