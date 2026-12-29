#include "object_fps_pvp/world/MonsterParts.hpp"

#include "object_fps_pvp/sim/CombatRules.hpp"
#include "object_fps_pvp/sim/GroundDirection.hpp"

#include "engine/base/Assert.hpp"
#include "engine/math/linear/Matrix4.hpp"

#include <algorithm>
#include <cstddef>
#include <span>

namespace object_fps_pvp::world {

namespace {

// The step its parts are placed at: the one it was cut short in stays.
std::uint64_t PlacedTick(const ActMoment& moment) { return moment.stopped ? std::min(moment.tick, *moment.stopped) : moment.tick; }

// The attack under way at a tick (nullptr: none).
const sim::MeleeAttack* AttackAt(const character::CharacterDefinition& kind, const ActMoment& moment, const std::uint64_t tick) {
    return PhaseOf(kind, moment.act, tick, moment.stepNanoseconds) == AttackPhase::None ? nullptr : &kind.attacks[moment.act.attack];
}

// The part exposed now (None: none).
sim::HitPart ExposedNow(const character::CharacterDefinition& kind, const ActMoment& moment) {
    if (moment.stopped && moment.tick >= *moment.stopped) return sim::HitPart::None;
    const sim::MeleeAttack* attack = AttackAt(kind, moment, moment.tick);
    if (attack == nullptr || !attack->exposes) return sim::HitPart::None;
    const std::uint64_t passed = moment.tick - moment.act.since;
    const std::uint64_t strike = sim::StepsOf(*attack, moment.stepNanoseconds).strike;
    const bool open = passed >= strike && passed < strike + sim::TicksFor(attack->exposes->seconds, moment.stepNanoseconds);
    return open ? attack->exposes->part : sim::HitPart::None;
}

// The middle of a part's boxes, from where the kind stands.
Math::Vec3 MiddleOf(const character::CharacterDefinition& kind, const sim::HitPart part) {
    std::optional<Math::Vec3> least, most;
    for (const character::HitShapeDefinition& shape : kind.hitShapes) {
        if (shape.part != part) continue;
        const Math::Vec3 low = shape.offset - shape.half, high = shape.offset + shape.half;
        least = least ? Math::Vec3{std::min(least->x, low.x), std::min(least->y, low.y), std::min(least->z, low.z)} : low;
        most = most ? Math::Vec3{std::max(most->x, high.x), std::max(most->y, high.y), std::max(most->z, high.z)} : high;
    }
    GYO_ASSERT(least && "every part of a kind has a shape (character::ParseHitShapes)");
    return (*least + *most) * 0.5F;
}

Math::Vec3 Turned(const Math::Vec3& offset, const float yaw) { return Math::TransformPoint(Math::MakeRotationY(yaw), offset); }

// From one place to another, slow at both ends: so many of so many steps (none to go: there).
Math::Vec3 Between(const Math::Vec3& from, const Math::Vec3& to, const std::uint64_t passed, const std::uint64_t steps) {
    if (passed >= steps) return to;
    const float share = static_cast<float>(passed) / static_cast<float>(steps);
    return Math::Lerp(from, to, share * share * (3.0F - 2.0F * share));
}

// How far a part is from its place, so many steps after its attack began.
Math::Vec3 MovedBy(const character::CharacterDefinition& kind, const Math::Vec3& feet, const float yaw, const sim::MeleeAttack& attack,
                   const sim::PartMove& move, const Math::Vec3& landing, const std::uint64_t passed, const std::uint64_t stepNanoseconds) {
    const Math::Vec3 home = feet + Turned(MiddleOf(kind, move.part), yaw);
    const Math::Vec3 down = landing + Turned(move.offset, sim::YawTo(feet, landing).value_or(yaw));
    const Math::Vec3 over = down + Math::Vec3{0.0F, move.aboveMetres, 0.0F};
    const sim::AttackSteps steps = sim::StepsOf(attack, stepNanoseconds);
    // (Neither is longer than the time it is in: sim::ParseAttacks.)
    const std::uint64_t drops = steps.strike - sim::TicksFor(move.dropSeconds, stepNanoseconds);
    const std::uint64_t returns = steps.over - sim::TicksFor(move.returnSeconds, stepNanoseconds);
    if (passed < drops) return Between(home, over, passed, drops) - home;
    if (passed < steps.strike) return Between(over, down, passed - drops, steps.strike - drops) - home;
    if (passed < returns) return down - home;
    return Between(down, home, passed - returns, steps.over - returns) - home;
}

} // namespace

ActMoment MomentOf(const MonsterAct& act, const MonsterHealth& health, const std::uint64_t tick, const std::uint64_t stepNanoseconds) {
    return {act, tick, stepNanoseconds, health.Alive() ? std::nullopt : std::optional(health.deathTick)};
}

bool PartsAway(const character::CharacterDefinition& kind, const ActMoment& moment) {
    const sim::MeleeAttack* attack = AttackAt(kind, moment, PlacedTick(moment));
    return attack != nullptr && !attack->moves.empty();
}

std::vector<PlacedPart> PlaceParts(const character::CharacterDefinition& kind, const Math::Vec3& feet, const float yaw, const ActMoment& moment) {
    std::vector<PlacedPart> parts;
    parts.reserve(kind.hitShapes.size());
    const sim::HitPart exposed = ExposedNow(kind, moment);
    for (character::HitShape& shape : character::PlaceHitShapes(kind.hitShapes, nullptr, feet, yaw)) {
        const bool guarded = std::any_of(kind.attacks.begin(), kind.attacks.end(), [&](const sim::MeleeAttack& attack) {
            return attack.exposes && attack.exposes->part == shape.part;
        });
        parts.push_back({shape, guarded && shape.part != exposed});
    }
    const std::uint64_t tick = PlacedTick(moment);
    const sim::MeleeAttack* attack = AttackAt(kind, moment, tick);
    if (attack == nullptr) return parts;
    const std::span<const Math::Vec3> landings = moment.act.Landings();
    for (const sim::PartMove& move : attack->moves) {
        if (move.landing >= landings.size()) continue;
        const Math::Vec3 by = MovedBy(kind, feet, yaw, *attack, move, landings[move.landing], tick - moment.act.since, moment.stepNanoseconds);
        for (PlacedPart& part : parts) {
            if (part.shape.part != move.part) continue;
            part.shape.a = part.shape.a + by;
            part.shape.b = part.shape.b + by;
        }
    }
    return parts;
}

} // namespace object_fps_pvp::world
