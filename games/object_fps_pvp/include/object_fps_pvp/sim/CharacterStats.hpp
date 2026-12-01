#pragma once

#include <cstdint>

namespace object_fps_pvp::sim {

// A character's base values (character.json's "health"; inventory-i1 declaration 2.5): its most HP and how much of a
// shot's damage each part of its body takes. HP in milli-points; the rules act with the final values
// (world/FinalStats.hpp).
struct CharacterStats final {
    std::uint32_t maximumHp = 0;
    std::uint32_t headPermille = 0;
    std::uint32_t bodyPermille = 0;
    std::uint32_t legPermille = 0;
    friend bool operator==(const CharacterStats&, const CharacterStats&) = default;
};

} // namespace object_fps_pvp::sim
