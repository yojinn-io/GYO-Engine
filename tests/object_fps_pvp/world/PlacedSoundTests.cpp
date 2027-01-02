// The sounds a scene places (world/PlacedSounds.hpp): what one is read as, what is refused, and that a Match and a Client
// play together whatever theirs sound like.
#include <doctest/doctest.h>

#include "SceneFieldSupport.hpp"
#include "WorldTestSupport.hpp"

#include "object_fps_pvp/world/Scene.hpp"

#include <optional>
#include <string>
#include <tuple>
#include <utility>

using namespace object_fps_pvp::test;

namespace {

std::optional<PW::SceneContent> Read(const std::string& objects, std::string& error) {
    const OwnTables tables;
    return PW::ParseScene(SceneOf(objects), PW::SceneKinds(), tables.Named(), error);
}
std::string Sound(const std::string& data, const std::uint32_t id = 1201) { return ObjectOf(id, "sounds", data); }
const std::string kRadio = R"({"at": [1.5, 2, -3], "yaw": 0.5, "clip": "radio", "volume": 1.5, "near": 2, "far": 15})";
std::string Changed(const std::string& from, const std::string& to) {
    std::string text = kRadio;
    REQUIRE(text.find(from) != std::string::npos);
    return text.replace(text.find(from), from.size(), to);
}

} // namespace

TEST_CASE("world: placed sounds: one is read as it is written, and what it cannot be is refused") {
    std::string error;
    const auto scene = Read(Sound(kRadio), error);
    REQUIRE_MESSAGE(scene, "[pvp-placed-read] " << error);
    const auto& sound = scene->objects.front().data.sound;
    REQUIRE_MESSAGE(sound, "[pvp-placed-read]");
    CHECK_MESSAGE((sound->at.x == 1.5F && sound->at.y == 2.0F && sound->at.z == -3.0F && sound->clip == "radio" && sound->volume == 1.5F &&
                   sound->fullWithin == 2.0F && sound->heardWithin == 15.0F),
                  "[pvp-placed-read]");
    CHECK_MESSAGE(Read(Sound(Changed("\"near\": 2", "\"near\": 0")), error), "[pvp-placed-read] quieter from where it is: " << error);
    for (const auto& [from, to, why] : {std::tuple{R"("clip": "radio")", R"("clip": "")", "clip is empty"},
                                        std::tuple{R"("volume": 1.5)", R"("volume": 4.5)", "volume is not in [0, 4]"},
                                        std::tuple{R"("volume": 1.5)", R"("volume": -1)", "volume is not in [0, 4]"},
                                        std::tuple{R"("near": 2)", R"("near": -1)", "near is negative"},
                                        std::tuple{R"("near": 2)", R"("near": 15)", "far is not over near"},
                                        std::tuple{R"("near": 2)", R"("near": 16)", "far is not over near"},
                                        std::tuple{R"("near": 2, )", R"()", "near"},
                                        std::tuple{R"("near": 2)", R"("near": 2, "loop": true)", "loop"}}) {
        CHECK_FALSE_MESSAGE(Read(Sound(Changed(from, to)), error), "[pvp-placed-refused] " << to);
        CHECK_MESSAGE(error.find(why) != std::string::npos, "[pvp-placed-refused] " << to << ": " << error);
    }
}

TEST_CASE("world: placed sounds: what one sounds like is not compared, that there is one is") {
    const auto digest = [](const std::string& objects) {
        std::string error;
        const auto scene = Read(objects, error);
        REQUIRE_MESSAGE(scene, error);
        return PW::SceneDigest(*scene);
    };
    const std::uint64_t one = digest(Sound(kRadio));
    for (const auto& [from, to] : {std::pair{"1.5, 2", "7, 2"}, std::pair{"0.5", "0.7"}, std::pair{"radio", "fire"}, std::pair{"\"volume\": 1.5", "\"volume\": 1"},
                                   std::pair{"\"near\": 2", "\"near\": 3"}, std::pair{"\"far\": 15", "\"far\": 25"}}) {
        CHECK_MESSAGE(digest(Sound(Changed(from, to))) == one, "[pvp-placed-digest] " << to);
    }
    CHECK_MESSAGE(digest(Sound(kRadio) + "," + Sound(kRadio, 1202)) != one, "[pvp-placed-digest] another");
    CHECK_MESSAGE(digest(Sound(kRadio, 1202)) != one, "[pvp-placed-digest] of another id");
}
