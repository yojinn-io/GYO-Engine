#pragma once

#include <string>

namespace object_fps_pvp::world {

// What the level editor is told of the game (gyo.game_description, version 1: tools/editor/docs/game-contract.zh-Hant.md
// section 2): where its content and its maps are, and the kinds an author places, from the tables that read them
// (world/FieldTable.hpp). It needs no content, and is the same text on every machine: editor/description.json, which
// gyo_object_fps_pvp-inspect describe writes.
[[nodiscard]] std::string DescribeGame();

} // namespace object_fps_pvp::world
