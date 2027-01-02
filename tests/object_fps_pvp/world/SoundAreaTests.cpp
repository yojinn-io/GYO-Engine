// The boxes of a map in which another ambience is heard (world/SoundAreas.hpp): what one is read as, and which one an ear hears.
#include <doctest/doctest.h>

#include "SceneFieldSupport.hpp"
#include "WorldTestSupport.hpp"

#include "object_fps_pvp/world/Scene.hpp"
#include "object_fps_pvp/world/SoundAreas.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

using namespace object_fps_pvp::test;

namespace {

std::optional<PW::SceneContent> Read(const std::string& objects, std::string& error) {
    const OwnTables tables;
    return PW::ParseScene(SceneOf(objects), PW::SceneKinds(), tables.Named(), error);
}
const std::string kHouse = R"({"at": [10, 0, 8], "yaw": 0.5, "size": [6, 3, 4], "ambience": {"clip": "wind", "volume": 0.3}})";
std::string House(const std::uint32_t id = 1301) { return ObjectOf(id, "sound_areas", kHouse); }
std::string Changed(const std::string& from, const std::string& to) {
    std::string text = House();
    REQUIRE(text.find(from) != std::string::npos);
    return text.replace(text.find(from), from.size(), to);
}

PW::SoundArea Box(const std::uint32_t id, const float x, const float width) {
    return {.id = id, .box = {.at = {x, 0, 0}, .yaw = 0.0F, .size = {width, 3, 4}}, .ambience = {"hum", 1.0F}};
}

} // namespace

TEST_CASE("world: sound areas: one is read as it is written, and what it cannot be is refused") {
    std::string error;
    const auto scene = Read(House(), error);
    REQUIRE_MESSAGE(scene, "[pvp-sound-area-read] " << error);
    const std::vector<PW::SoundArea> areas = PW::SoundAreasOf(*scene);
    REQUIRE(areas.size() == 1);
    const PW::SoundArea& house = areas.front();
    CHECK_MESSAGE((house.id == 1301 && house.box.at.x == 10.0F && house.box.at.z == 8.0F && house.box.yaw == 0.5F && house.box.size.x == 6.0F &&
                   house.box.size.y == 3.0F && house.box.size.z == 4.0F && house.ambience.clip == "wind" && house.ambience.volume == 0.3F),
                  "[pvp-sound-area-read]");
    CHECK_MESSAGE(PW::AreasOf(*scene).empty(), "[pvp-sound-area-read] it is none of the monsters'");
    CHECK_MESSAGE(Read(House() + "," + House(1302), error), "[pvp-sound-area-read] they may overlap: " << error);
    for (const auto& [from, to] : {std::pair{R"("clip": "wind")", R"("clip": "")"}, std::pair{R"("volume": 0.3)", R"("volume": 4.5)"},
                                   std::pair{"[6, 3, 4]", "[6, 0, 4]"}, std::pair{R"("yaw": 0.5, )", ""},
                                   std::pair{R"(, "ambience": {"clip": "wind", "volume": 0.3})", ""}}) {
        CHECK_FALSE_MESSAGE(Read(Changed(from, to), error), "[pvp-sound-area-refused] " << from << " to " << to);
    }
}

TEST_CASE("world: sound areas: what one sounds like is not compared, that there is one is") {
    const auto digest = [](const std::string& objects) {
        std::string error;
        const auto scene = Read(objects, error);
        REQUIRE_MESSAGE(scene, error);
        return PW::SceneDigest(*scene);
    };
    const std::uint64_t one = digest(House());
    for (const auto& [from, to] : {std::pair{"wind", "hum"}, std::pair{"0.3", "0.4"}, std::pair{"[10, 0, 8]", "[1, 0, 8]"}, std::pair{"[6, 3, 4]", "[7, 3, 4]"}}) {
        CHECK_MESSAGE(digest(Changed(from, to)) == one, "[pvp-sound-area-digest] " << to);
    }
    CHECK_MESSAGE(digest(House() + "," + House(1302)) != one, "[pvp-sound-area-digest] another");
}

TEST_CASE("world: sound areas: an ear hears the smallest it is in, and the last one still a little way out of it") {
    const std::vector<PW::SoundArea> areas{Box(1, 0, 40), Box(2, 0, 6), Box(4, 100, 6), Box(3, 100, 6)};
    std::optional<std::uint32_t> last;
    const auto at = [&](const float x, const float y = 1.7F) {
        const PW::SoundArea* const area = PW::SoundAreaAt(areas, {x, y, 0}, last);
        last = area != nullptr ? std::optional(area->id) : std::nullopt;
        return last.value_or(0);
    };
    CHECK_MESSAGE(at(10) == 1, "[pvp-sound-area-smallest] the forest");
    CHECK_MESSAGE(at(0) == 2, "[pvp-sound-area-smallest] the house in it");
    CHECK_MESSAGE(at(100) == 3, "[pvp-sound-area-smallest] of two as large, the lower id's");
    CHECK_MESSAGE(at(60) == 0, "[pvp-sound-area-none]");
    // The house's side is at 3.
    CHECK_MESSAGE(at(3.3F) == 1, "[pvp-sound-area-door] not in yet");
    CHECK(at(2.9F) == 2);
    for (int step = 0; step < 4; ++step) CHECK_MESSAGE(at(step % 2 == 0 ? 3.2F : 2.9F) == 2, "[pvp-sound-area-door] to and fro");
    CHECK_MESSAGE(at(3.6F) == 1, "[pvp-sound-area-door] out");
    CHECK_MESSAGE(at(19) == 1, "[pvp-sound-area-door]");
    CHECK_MESSAGE(at(20.4F) == 1, "[pvp-sound-area-door] the same at the forest's edge");
    CHECK_MESSAGE(at(20.6F) == 0, "[pvp-sound-area-door] out of all");
    CHECK(at(0) == 2);
    CHECK_MESSAGE((at(0, 3.4F) == 2 && at(0, 3.6F) == 0), "[pvp-sound-area-door] over its roof");
}
