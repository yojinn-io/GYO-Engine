// How the models' surfaces take the light (present/Surfaces.hpp; pvp-map-sky declaration 4.3): what the file says and may
// not say, and what a material that is not listed is.
#include <doctest/doctest.h>

#include "object_fps_pvp/present/Surfaces.hpp"

#include <string>
#include <vector>

namespace {
using namespace object_fps_pvp::present;

std::string With(const std::string& models) { return R"({"version": 1, "roughness": 0.9, "models": [)" + models + "]}"; }
} // namespace

TEST_CASE("PvP surfaces: a model's listed material is as written, everything else is no metal and as rough as the file says") {
    std::string error;
    const auto settings = ParseSurfaceSettings(
        With(R"({"model": "gun", "materials": [{"name": "steel", "roughness": 0.4, "metallic": 1}, {"name": "tape", "roughness": 0, "metallic": 0}]},)"
             R"({"model": "saw", "materials": [{"name": "steel", "roughness": 0.25, "metallic": 0.5}]})"), error);
    REQUIRE_MESSAGE(settings.has_value(), error);
    CHECK_MESSAGE((SurfaceOf(*settings, "gun", "steel") == Surface{0.4F, 1.0F}), "[pvp-surface-of]");
    CHECK_MESSAGE((SurfaceOf(*settings, "gun", "tape") == Surface{0.0F, 0.0F}), "[pvp-surface-of]");
    CHECK_MESSAGE((SurfaceOf(*settings, "saw", "steel") == Surface{0.25F, 0.5F}), "[pvp-surface-of] the same name, another model's");
    for (const auto& [model, material] : std::vector<std::pair<std::string, std::string>>{{"gun", "wood"}, {"saw", "tape"}, {"door", "steel"}}) {
        CAPTURE(model);
        CHECK_MESSAGE((SurfaceOf(*settings, model, material) == Surface{0.9F, 0.0F}), "[pvp-surface-other]");
    }
    CHECK_MESSAGE((SurfaceOf(SurfaceSettings{}, "gun", "steel") == Surface{0.5F, 0.0F}), "[pvp-surface-other] without the file, render's own");
}

TEST_CASE("PvP surfaces: what the file may not say") {
    struct Refused {
        std::string text;
        std::string says;
    };
    const auto material = [](const std::string& text) { return With(R"({"model": "a", "materials": [)" + text + "]}"); };
    for (const Refused& refused : std::vector<Refused>{
             {R"({"version": 2, "roughness": 1, "models": []})", "version"},
             {R"({"version": 1, "models": []})", "roughness"},
             {R"({"version": 1, "roughness": 1.5, "models": []})", "roughness"},
             {R"({"version": 1, "roughness": 1})", "models"},
             {R"({"version": 1, "roughness": 1, "models": {}})", "models"},
             {R"({"version": 1, "roughness": 1, "models": [], "metallic": 0})", "metallic"},
             {With(R"({"materials": []})"), "model"},
             {With(R"({"model": "", "materials": []})"), "empty"},
             {With(R"({"model": "a"})"), "materials"},
             {With(R"({"model": "a", "materials": 1})"), "materials"},
             {With(R"({"model": "a", "materials": [], "tint": 1})"), "tint"},
             {With(R"({"model": "a", "materials": []}, {"model": "a", "materials": []})"), "twice"},
             {material(R"({"roughness": 1, "metallic": 1})"), "name"},
             {material(R"({"name": "", "roughness": 1, "metallic": 1})"), "empty"},
             {material(R"({"name": "b", "metallic": 1})"), "roughness"},
             {material(R"({"name": "b", "roughness": 1})"), "metallic"},
             {material(R"({"name": "b", "roughness": -0.1, "metallic": 1})"), "roughness"},
             {material(R"({"name": "b", "roughness": 1, "metallic": 2})"), "metallic"},
             {material(R"({"name": "b", "roughness": 1, "metallic": 1, "tint": 1})"), "tint"},
             {material(R"({"name": "b", "roughness": 1, "metallic": 1}, {"name": "b", "roughness": 0, "metallic": 0})"), "twice"},
         }) {
        CAPTURE(refused.text);
        std::string error;
        CHECK_FALSE_MESSAGE(ParseSurfaceSettings(refused.text, error).has_value(), "[pvp-surface-refused]");
        CHECK_MESSAGE(error.find(refused.says) != std::string::npos, "[pvp-surface-refused] " << error);
    }
}
