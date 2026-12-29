// The skies an arena can name (present/Skies.hpp; pvp-map-sky declaration 3.2): what the file says and may not say, and
// which sky an arena stands under.
#include <doctest/doctest.h>

#include "object_fps_pvp/present/Skies.hpp"

#include <string>
#include <vector>

namespace {
using namespace object_fps_pvp;
using namespace object_fps_pvp::present;

std::string With(const std::string& skies) { return R"({"version": 1, "skies": [)" + skies + "]}"; }

sim::ArenaContent Arena(const std::string& id, const std::optional<std::string>& sky) {
    sim::ArenaContent arena;
    arena.id = id;
    arena.sky = sky;
    return arena;
}
} // namespace

TEST_CASE("PvP skies: a sky's picture, brightness and turn are read; without the last two it has render's brightness and no turn") {
    std::string error;
    const auto settings = ParseSkySettings(
        With(R"({"id": "mist", "image": "sky.mist", "brightness": 250, "rotation_degrees": -90}, {"id": "plain", "image": "sky.plain"})"), error);
    REQUIRE_MESSAGE(settings.has_value(), error);
    REQUIRE(settings->skies.size() == 2);
    const Sky& mist = settings->skies[0];
    CHECK_MESSAGE((mist.id == "mist" && mist.image == "sky.mist"), "[pvp-sky-read]");
    CHECK_MESSAGE(mist.brightness == std::optional<float>(250.0F), "[pvp-sky-read]");
    CHECK_MESSAGE(mist.rotationDegrees == -90.0F, "[pvp-sky-read]");
    CHECK_MESSAGE(!settings->skies[1].brightness.has_value(), "[pvp-sky-defaults]");
    CHECK_MESSAGE(settings->skies[1].rotationDegrees == 0.0F, "[pvp-sky-defaults]");
    CHECK_MESSAGE(ParseSkySettings(With(""), error).has_value(), "[pvp-sky-read] a list of none");
}

TEST_CASE("PvP skies: a sky's light is read; without its last two it has render's intensity and its colour whole; a sky without one lights nothing") {
    std::string error;
    const auto settings = ParseSkySettings(
        With(R"({"id": "a", "image": "a", "light": {"diffuse": "a.d", "specular": "a.s", "intensity": 700, "diffuse_desaturation": 0.75}},)"
             R"({"id": "b", "image": "b", "light": {"diffuse": "b.d", "specular": "b.s"}}, {"id": "c", "image": "c"})"), error);
    REQUIRE_MESSAGE(settings.has_value(), error);
    REQUIRE(settings->skies.size() == 3);
    REQUIRE((settings->skies[0].light.has_value() && settings->skies[1].light.has_value()));
    const SkyLight& whole = *settings->skies[0].light;
    CHECK_MESSAGE((whole.diffuse == "a.d" && whole.specular == "a.s"), "[pvp-light-read]");
    CHECK_MESSAGE((whole.intensity == std::optional<float>(700.0F) && whole.diffuseDesaturation == 0.75F), "[pvp-light-read]");
    CHECK_MESSAGE((!settings->skies[1].light->intensity.has_value() && settings->skies[1].light->diffuseDesaturation == 0.0F), "[pvp-light-defaults]");
    CHECK_MESSAGE(!settings->skies[2].light.has_value(), "[pvp-light-none]");
}

TEST_CASE("PvP skies: what the file may not say") {
    struct Refused {
        std::string text;
        std::string says;
    };
    for (const Refused& refused : std::vector<Refused>{
             {R"({"version": 2, "skies": []})", "version"},
             {R"({"version": 1})", "skies"},
             {R"({"version": 1, "skies": {}})", "skies"},
             {R"({"version": 1, "skies": [], "sky": 1})", "sky"},
             {With("1"), "a sky"},
             {With(R"({"image": "a"})"), "id"},
             {With(R"({"id": "", "image": "a"})"), "id"},
             {With(R"({"id": "a"})"), "image"},
             {With(R"({"id": "a", "image": ""})"), "image"},
             {With(R"({"id": "a", "image": 1})"), "image"},
             {With(R"({"id": "a", "image": "a", "tint": 1})"), "tint"},
             {With(R"({"id": "a", "image": "a"}, {"id": "a", "image": "b"})"), "twice"},
             {With(R"({"id": "a", "image": "a", "brightness": 0})"), "brightness"},
             {With(R"({"id": "a", "image": "a", "brightness": -1})"), "brightness"},
             {With(R"({"id": "a", "image": "a", "brightness": 1e39})"), "brightness"},
             {With(R"({"id": "a", "image": "a", "brightness": "1"})"), "brightness"},
             {With(R"({"id": "a", "image": "a", "rotation_degrees": 1e39})"), "rotation_degrees"},
             {With(R"({"id": "a", "image": "a", "light": 1})"), "light"},
             {With(R"({"id": "a", "image": "a", "light": {"specular": "s"}})"), "diffuse"},
             {With(R"({"id": "a", "image": "a", "light": {"diffuse": "d"}})"), "specular"},
             {With(R"({"id": "a", "image": "a", "light": {"diffuse": "", "specular": "s"}})"), "empty diffuse"},
             {With(R"({"id": "a", "image": "a", "light": {"diffuse": "d", "specular": ""}})"), "empty specular"},
             {With(R"({"id": "a", "image": "a", "light": {"diffuse": "d", "specular": "s", "tint": 1}})"), "tint"},
             {With(R"({"id": "a", "image": "a", "light": {"diffuse": "d", "specular": "s", "intensity": 0}})"), "intensity"},
             {With(R"({"id": "a", "image": "a", "light": {"diffuse": "d", "specular": "s", "intensity": 1e39}})"), "intensity"},
             {With(R"({"id": "a", "image": "a", "light": {"diffuse": "d", "specular": "s", "diffuse_desaturation": 1.1}})"), "diffuse_desaturation"},
             {With(R"({"id": "a", "image": "a", "light": {"diffuse": "d", "specular": "s", "diffuse_desaturation": -0.1}})"), "diffuse_desaturation"},
         }) {
        CAPTURE(refused.text);
        std::string error;
        CHECK_FALSE_MESSAGE(ParseSkySettings(refused.text, error).has_value(), "[pvp-sky-refused]");
        CHECK_MESSAGE(error.find(refused.says) != std::string::npos, "[pvp-sky-refused] " << error);
    }
}

TEST_CASE("PvP skies: an arena stands under the sky it names; one it names that is not there is told, and it has none") {
    const SkySettings settings{{{"first", "sky.first", std::nullopt, 0.0F}, {"second", "sky.second", std::nullopt, 0.0F}}};
    const std::vector<sim::ArenaContent> arenas{Arena("open", "second"), Arena("indoor", std::nullopt), Arena("wrong", "third")};
    REQUIRE(SkyOf(arenas[0], settings) != nullptr);
    CHECK_MESSAGE(SkyOf(arenas[0], settings)->image == "sky.second", "[pvp-sky-of]");
    CHECK_MESSAGE(SkyOf(arenas[1], settings) == nullptr, "[pvp-sky-of] an arena that names none");
    CHECK_MESSAGE(SkyOf(arenas[2], settings) == nullptr, "[pvp-sky-of] one that is not there");
    const std::vector<std::string> problems = SkyProblems(arenas, settings);
    REQUIRE_MESSAGE(problems.size() == 1, "[pvp-sky-problems] only the arena whose sky is not there");
    CHECK_MESSAGE((problems[0].find("'third'") != std::string::npos && problems[0].find("'wrong'") != std::string::npos),
                  "[pvp-sky-problems] " << problems[0]);
}
