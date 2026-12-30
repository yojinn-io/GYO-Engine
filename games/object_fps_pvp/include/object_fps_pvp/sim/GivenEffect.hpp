#pragma once

// An effect as what gives or cures it (an item, an attack) names it. What it does is sim/EffectDefinition.hpp's.

#include <cstdint>
#include <optional>
#include <string>

namespace object_fps_pvp::sim {

// Its id, and its index in the effect table once the tables are read (world::LoadGameContent; none before).
struct NamedEffect final {
    std::string id;
    std::optional<std::uint16_t> effect;
    friend bool operator==(const NamedEffect&, const NamedEffect&) = default;
};
// An effect given, for so long (none: until it is cured).
struct GivenEffect final {
    NamedEffect effect;
    std::optional<double> seconds;
    friend bool operator==(const GivenEffect&, const GivenEffect&) = default;
};

} // namespace object_fps_pvp::sim
