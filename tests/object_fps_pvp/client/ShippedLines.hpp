#pragma once

// The interface's texts as the game ships them (ui/lines.json), for the tests of what the Client says.
#include <doctest/doctest.h>

#include "object_fps_pvp/present/UiLines.hpp"

#include <fstream>
#include <sstream>
#include <string>

namespace object_fps_pvp::test {

inline present::UiLines ShippedLines() {
    std::ifstream file(std::string(PVP_CONTENT_ROOT) + "/ui/lines.json", std::ios::binary);
    REQUIRE(file);
    std::stringstream text;
    text << file.rdbuf();
    std::string error;
    auto lines = present::ParseUiLines(text.str(), error);
    REQUIRE_MESSAGE(lines.has_value(), error);
    return *lines;
}

} // namespace object_fps_pvp::test
