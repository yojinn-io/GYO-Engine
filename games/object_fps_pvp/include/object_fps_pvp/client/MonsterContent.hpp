#pragma once

// Where the Client's content and the game's monsters do not fit: told as the game starts, one line each.

#include "object_fps_pvp/character/CharacterDefinition.hpp"
#include "object_fps_pvp/client/ClientWorld.hpp"
#include "object_fps_pvp/present/UiLines.hpp"

#include <string>
#include <vector>

namespace object_fps_pvp::client {

// Of the kinds whose health shows on the screen (character::HealthBar), those whose monster.<name> line the lines do not
// write (present::LeftOutMonsters).
[[nodiscard]] std::vector<std::string> LeftOutMonsterLines(const character::CharacterTable& characters, const present::UiLines& lines);
// The sounds of attacks and moods their character has not, the character's file first in each line.
[[nodiscard]] std::vector<std::string> MonsterSoundProblems(const character::CharacterTable& characters, const PresentationContent& presentation);

} // namespace object_fps_pvp::client
