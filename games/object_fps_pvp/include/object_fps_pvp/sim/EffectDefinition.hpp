#pragma once

// The effects a body can have (pvp-effects-round1 declaration 3.2): what one does for as long as it is there, whatever
// gave it (an item, a monster's blow; later a skill).
//
//   effects/effects.json    version 1: { effects: [file...] }   plain names next to it, in order; there may be none
//   effects/<id>.json       version 1: { id, name: { line, text }, good, and at least one of
//                             every:   { seconds, hp: points, stops_at?: points }
//                             changes: { movement_speed: thousandths of the base value } }

#include "object_fps_pvp/sim/ItemDefinition.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace object_fps_pvp::sim {

// What it does to HP time and again: points (never 0) each time the seconds are full, counted from when it was got.
// stopsAt: the points it takes HP down to and no further (one that takes); none: to 0, which kills.
struct EffectBeat final {
    double seconds = 0.0;
    std::int64_t hp = 0;
    std::optional<std::uint32_t> stopsAt;
    friend bool operator==(const EffectBeat&, const EffectBeat&) = default;
};

// What it changes while it is there: each value is added to those of the body's other effects, and the sum to the base
// value's 1000 thousandths (world::FinalMovement). A new value is a member here, a row of its table and what reads it.
struct EffectChanges final {
    std::int64_t movementSpeed = 0;
    friend bool operator==(const EffectChanges&, const EffectChanges&) = default;
};

struct EffectDefinition final {
    std::string id;
    ItemLine name;
    // For the one who has it: what the HUD shows it as. No rule reads it.
    bool good = false;
    std::optional<EffectBeat> every;
    std::optional<EffectChanges> changes;
    friend bool operator==(const EffectDefinition&, const EffectDefinition&) = default;
};

// The longest between two beats, a day: a number of steps for it is always there.
inline constexpr double kMostEffectSeconds = 86'400.0;
// The most points a beat gives or takes, and the most thousandths a change adds or takes: within them no sum over a
// body's effects leaves its type.
inline constexpr std::int64_t kMostEffectPoints = 1'000'000;
inline constexpr std::int64_t kMostEffectChange = 10'000;

// Reads effects/effects.json. nullopt with error: not version 1, or not a list of plain file names.
[[nodiscard]] std::optional<std::vector<std::string>> ParseEffectList(std::string_view text, std::string& error);

// Reads an effect file. nullopt with error: the first member that is not what its fields' table says
// (EffectDefinition.cpp), which the level editor is told of.
[[nodiscard]] std::optional<EffectDefinition> ParseEffect(std::string_view text, std::string& error);
// ... with refusal saying which member.
[[nodiscard]] std::optional<EffectDefinition> ParseEffect(std::string_view text, data::Refusal& refusal);

} // namespace object_fps_pvp::sim
