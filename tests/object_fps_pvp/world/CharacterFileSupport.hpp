#pragma once

#include <string>

namespace object_fps_pvp::test {

// The version of character.json these tests write. One place, so that a new version is not a change of every test that
// writes a character; the ones about an older version say its number themselves.
inline std::string CharacterVersion() { return "21"; }
// How a character.json of that version begins: the caller writes the other members and the closing brace.
inline std::string CharacterHead() { return R"({"version": )" + CharacterVersion() + ","; }
// The same of hitbox.json.
inline std::string HitboxVersion() { return "4"; }
inline std::string HitboxHead() { return R"({"version": )" + HitboxVersion() + ","; }

} // namespace object_fps_pvp::test
