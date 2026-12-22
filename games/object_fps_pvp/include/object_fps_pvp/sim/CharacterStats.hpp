#pragma once

#include <cstdint>

namespace object_fps_pvp::sim {

// A character's base values (character.json's "health"; inventory-i1 declaration 2.5): its most HP, in milli-points. The
// rules act with the final values (world/FinalStats.hpp). What a hit on each part of its body means: sim/BodyParts.hpp.
struct CharacterStats final {
    std::uint32_t maximumHp = 0;
    friend bool operator==(const CharacterStats&, const CharacterStats&) = default;
};

} // namespace object_fps_pvp::sim
