// What the interface says of a round's time (present/RoundTexts.hpp; pvp-extraction-loop declaration Q3-A).
#include <doctest/doctest.h>

#include "object_fps_pvp/present/RoundTexts.hpp"

#include <chrono>

using namespace object_fps_pvp::present;

TEST_CASE("round texts: the time left is minutes and two digits of seconds, a part of a second counted as one") {
    using namespace std::chrono_literals;
    CHECK_MESSAGE(TimeLeftText(15min) == "残り 15:00", "[pvp-extract-time-text] " << TimeLeftText(15min));
    CHECK_MESSAGE(TimeLeftText(15min - 1ns) == "残り 15:00", "[pvp-extract-time-text] rounded up");
    CHECK_MESSAGE(TimeLeftText(14min + 59s) == "残り 14:59", "[pvp-extract-time-text] " << TimeLeftText(14min + 59s));
    CHECK_MESSAGE(TimeLeftText(1min + 5s) == "残り 1:05", "[pvp-extract-time-text] " << TimeLeftText(1min + 5s));
    CHECK_MESSAGE(TimeLeftText(1ns) == "残り 0:01", "[pvp-extract-time-text] not over yet");
    CHECK_MESSAGE(TimeLeftText(0ns) == "残り 0:00", "[pvp-extract-time-text] over");
    CHECK_MESSAGE(ClockText(14min + 59s) == "14:59", "[pvp-hud-time-text] the HUD's own, its word beside it: " << ClockText(14min + 59s));
}

TEST_CASE("round texts: how long a round was played is two digits of minutes and of seconds, an hour sixty minutes") {
    CHECK_MESSAGE(PlayedText(0) == "00:00", "[pvp-result-time-text] " << PlayedText(0));
    CHECK_MESSAGE(PlayedText(136) == "02:16", "[pvp-result-time-text] " << PlayedText(136));
    CHECK_MESSAGE(PlayedText(610) == "10:10", "[pvp-result-time-text] ten has its two digits already: " << PlayedText(610));
    CHECK_MESSAGE(PlayedText(3'600) == "60:00", "[pvp-result-time-text] " << PlayedText(3'600));
}
