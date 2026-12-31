#include <doctest/doctest.h>

#include "object_fps_pvp/present/SegmentSound.hpp"

#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace {
using namespace object_fps_pvp::present;

SoundSettings TwoGroups() {
    SoundSettings settings;
    settings.groups = std::vector<SoundSettings::Group>{{"effects", 1.0F}, {"music", 0.5F}};
    return settings;
}
} // namespace

TEST_CASE("PvP segment sound: the group alone is heard as the file is; what is written after it, in any order, is taken") {
    std::string error;
    const auto alone = ParseSegmentSound("music", TwoGroups(), error);
    REQUIRE_MESSAGE(alone, error);
    CHECK_MESSAGE(alone->group == 1U, "[show-payload-group]");
    CHECK_MESSAGE(alone->volume == 1.0F, "[show-payload-group]");
    CHECK_MESSAGE((!alone->fadeIn && !alone->fadeOut), "[show-payload-group] no fade is asked for");
    const auto all = ParseSegmentSound("effects out=1.5  volume=0.25 in=0", TwoGroups(), error);
    REQUIRE_MESSAGE(all, error);
    CHECK_MESSAGE(all->group == 0U, "[show-payload-all]");
    CHECK_MESSAGE(all->volume == 0.25F, "[show-payload-all]");
    CHECK_MESSAGE(all->fadeIn == 0.0F, "[show-payload-all] written as 0, it is asked for");
    CHECK_MESSAGE(all->fadeOut == 1.5F, "[show-payload-all]");
    CHECK_MESSAGE(ParseSegmentSound("effects volume=4", TwoGroups(), error), "[show-payload-all] the loudest: " << error);
}

TEST_CASE("PvP segment sound: what is wrong in a payload is refused, saying what") {
    const std::vector<std::pair<std::string, std::string>> wrong{
        {"", "no sound group"},
        {"   ", "no sound group"},
        {"voices", "'voices'"},
        {"volume=1", "'volume=1'"},
        {"effects loud=2", "'loud=2'"},
        {"effects 0.5", "'0.5'"},
        {"effects in", "'in'"},
        {"effects in=1 in=2", "in is written twice"},
        {"effects volume=4.1", "volume is over 4"},
        {"effects volume=-1", "volume is below 0"},
        {"effects out=-0.1", "out is below 0"},
        {"effects in=", "not JSON"},
        {"effects in=fast", "not JSON"},
        {"effects in=1e99", "in is not finite"},
    };
    for (const auto& [payload, says] : wrong) {
        CAPTURE(payload);
        std::string error;
        CHECK_MESSAGE(!ParseSegmentSound(payload, TwoGroups(), error), "[show-payload-refused]");
        CHECK_MESSAGE(error.find(says) != std::string::npos, "[show-payload-refused] " << error);
    }
    std::string error;
    CHECK_MESSAGE(!ParseSegmentSound("effects", SoundSettings{}, error), "[show-payload-refused] settings without groups");
}
