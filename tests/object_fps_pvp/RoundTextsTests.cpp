// What the HUD says of a round (present/RoundTexts.hpp; pvp-extraction-loop declaration Q3-A): the time left in minutes
// and seconds, and what a dead player waits for.
#include <doctest/doctest.h>

#include "object_fps_pvp/present/RoundTexts.hpp"

#include <chrono>

using namespace object_fps_pvp::present;
namespace sim = object_fps_pvp::sim;

TEST_CASE("round texts: the time left is minutes and two digits of seconds, a part of a second counted as one") {
    using namespace std::chrono_literals;
    CHECK_MESSAGE(TimeLeftText(15min) == "残り 15:00", "[pvp-extract-time-text] " << TimeLeftText(15min));
    CHECK_MESSAGE(TimeLeftText(15min - 1ns) == "残り 15:00", "[pvp-extract-time-text] rounded up");
    CHECK_MESSAGE(TimeLeftText(14min + 59s) == "残り 14:59", "[pvp-extract-time-text] " << TimeLeftText(14min + 59s));
    CHECK_MESSAGE(TimeLeftText(1min + 5s) == "残り 1:05", "[pvp-extract-time-text] " << TimeLeftText(1min + 5s));
    CHECK_MESSAGE(TimeLeftText(1ns) == "残り 0:01", "[pvp-extract-time-text] not over yet");
    CHECK_MESSAGE(TimeLeftText(0ns) == "残り 0:00", "[pvp-extract-time-text] over");
}

TEST_CASE("round texts: how long a round was played is two digits of minutes and of seconds, an hour sixty minutes") {
    CHECK_MESSAGE(PlayedText(0) == "00:00", "[pvp-result-time-text] " << PlayedText(0));
    CHECK_MESSAGE(PlayedText(136) == "02:16", "[pvp-result-time-text] " << PlayedText(136));
    CHECK_MESSAGE(PlayedText(610) == "10:10", "[pvp-result-time-text] ten has its two digits already: " << PlayedText(610));
    CHECK_MESSAGE(PlayedText(3'600) == "60:00", "[pvp-result-time-text] " << PlayedText(3'600));
}

TEST_CASE("round texts: a dead player waits to respawn, or its round is over, by the death rules") {
    sim::DeathRules rules;
    rules.after = sim::AfterDeath::Respawn;
    CHECK_MESSAGE(DeadText(rules) == "倒されました。まもなく復活します", "[pvp-extract-dead-text] " << DeadText(rules));
    rules.after = sim::AfterDeath::End;
    CHECK_MESSAGE(DeadText(rules) == "倒されました。この出撃は終わりです", "[pvp-extract-dead-text] " << DeadText(rules));
}
