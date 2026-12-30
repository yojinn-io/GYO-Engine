#pragma once

// Where the parts of a monster are, and which of them can be struck, while it attacks (pvp-boss declaration 5.3): a part
// an attack moves goes to its landing and back, and one an attack exposes is covered at every other time. All of it is
// told by what is replicated already (MonsterAct) and the tick, so whoever asks for one tick has the Match's answer, one
// who came in the middle too.

#include "object_fps_pvp/character/CharacterRig.hpp"
#include "object_fps_pvp/world/Components.hpp"
#include "object_fps_pvp/world/MonsterStrike.hpp"

#include <cstdint>
#include <optional>
#include <vector>

namespace object_fps_pvp::world {

// What a monster does, looked at in a step. By itself: a monster that does nothing.
struct ActMoment final {
    MonsterAct act{};
    std::uint64_t tick = 0;
    std::uint64_t stepNanoseconds = 0;
    // The step it was cut short in (nullopt: it was not): from then on what had left its place stays where it was, and
    // nothing is exposed.
    std::optional<std::uint64_t> stopped{};
    // Whether it was, by a step.
    [[nodiscard]] bool CutShortBy(const std::uint64_t step) const noexcept { return stopped && step >= *stopped; }
};
// ... of a monster of this health: its death cuts it short.
[[nodiscard]] ActMoment MomentOf(const MonsterAct& act, const MonsterHealth& health, std::uint64_t tick, std::uint64_t stepNanoseconds);

struct PlacedPart final {
    character::HitShape shape;
    // A shot goes through it, to what is behind.
    bool covered = false;
};
// The hit shapes of a kind without a skeleton, in the kind's order, of one standing at feet and facing yaw. Of one that
// does nothing: as character::PlaceHitShapes places them.
[[nodiscard]] std::vector<PlacedPart> PlaceParts(const character::CharacterDefinition& kind, const Math::Vec3& feet, float yaw, const ActMoment& moment);

// Whether some part may be away from its place: the capsule around the shapes (CharacterDefinition::enclosing) does not
// hold them then.
[[nodiscard]] bool PartsAway(const character::CharacterDefinition& kind, const ActMoment& moment);

} // namespace object_fps_pvp::world
