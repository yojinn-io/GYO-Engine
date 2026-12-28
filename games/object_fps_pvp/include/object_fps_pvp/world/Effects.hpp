#pragma once

// The effects on a body in a match (pvp-effects-round1 declaration 4.4): which the content has (sim/EffectDefinition.hpp),
// how a body gets one, and what they do to it in a step. Whatever gives an effect gives it through GiveEffect.

#include "object_fps_pvp/sim/EffectDefinition.hpp"
#include "object_fps_pvp/world/Components.hpp"

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace object_fps_pvp::world {

// Reads effects/effects.json under root (the game's asset directory) and the effects it lists. nullopt with error naming
// the file and what was wrong: two of one id, one line id with two texts and more than BodyEffect::effect can number too.
[[nodiscard]] std::optional<std::vector<sim::EffectDefinition>> LoadEffects(const std::string& root, std::string& error);

// Gives a body an effect at a tick, until end (0: until it is cured). Only the living get one: the blow that kills
// leaves nothing. One it has already keeps its start, so its beats stay where they were, and lasts to the later end. Of
// more than BodyEffects::kMost, the new one among them, the one that ends first goes, one to be cured last of all, and of
// two that end together the one got first.
void GiveEffect(BodyEffects& body, const PlayerCombat& whose, std::uint16_t effect, std::uint64_t now, std::uint64_t end);

// What a body's effects may do to its HP: hp and its most, in milli-points; harms: whether they may take any (the
// stage's sim::HarmRules).
struct EffectsOnHp final {
    std::uint32_t hp = 0;
    std::uint32_t maximumHp = 0;
    bool harms = true;
};
// The HP a step's beats leave: each of the body's effects whose interval is full at this tick, its end's tick too; all
// that give first, then all that take, in the content's order.
[[nodiscard]] std::uint32_t HpAfterBeats(std::span<const sim::EffectDefinition> effects, const BodyEffects& body, const EffectsOnHp& on,
                                         std::uint64_t now, std::uint64_t stepNanoseconds);

// The sum of one of the changes over the effects of a body, in thousandths.
[[nodiscard]] std::int64_t SumOfChange(std::span<const sim::EffectDefinition> effects, const BodyEffects& body, std::int64_t sim::EffectChanges::* change);

} // namespace object_fps_pvp::world
