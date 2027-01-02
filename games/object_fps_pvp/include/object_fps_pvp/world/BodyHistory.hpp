#pragma once

// Where the characters were in the last steps, for a shot judged where its shooter saw them (pvp-lag-compensation
// declaration 3): the Match keeps each living one's body of each step, and gives it back at a time between two steps.
// The rules say how far back (lag_compensation's max_rewind_ms); a World without them keeps none.

#include "object_fps_pvp/character/CharacterRig.hpp"
#include "object_fps_pvp/world/Components.hpp"
#include "object_fps_pvp/world/MonsterStrike.hpp"
#include "object_fps_pvp/world/Monsters.hpp"

#include "engine/net/Replication.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace object_fps_pvp::world {

// A living character's body in one step.
struct BodySample final {
    K::EntityId id = 0;
    // The tick its life began: two samples of other lives are not of one way walked.
    std::uint64_t lifeTick = 0;
    // The portals it has gone through in that life (PlayerBody::crossings): it did not walk between two samples of others
    // either.
    std::uint32_t crossings = 0;
    Math::Vec3 feet{};
    float yaw = 0.0F;
    // A player's hit shapes as the step's pose placed them. Empty for a monster: it is posed only when a shot comes near it, by
    // what it was (SeenMonster).
    std::vector<character::HitShape> shapes{};
    MonsterGait gait{};
    MonsterAct act{};
    std::uint64_t hurtTick = 0;
};

// The body between a and b, fraction of the way: every place and turn between the two, as the Client draws a body
// between two states; what a monster does, as a has it. b of another life or beyond a portal: a as it is, as the Client draws it. a and b are of one
// character.
[[nodiscard]] BodySample BlendBodies(const BodySample& a, const BodySample& b, float fraction);

// The time a shot of step now is judged at, in ticks with their fraction: the one its shooter saw, at most limit steps
// back. An older one is judged at the limit, not refused: a player over it still gains what the limit gives. nullopt:
// the step's own bodies (it saw now, or claims a time to come).
[[nodiscard]] std::optional<double> RewoundTo(const GYO::Engine::Net::ViewTime& seen, std::uint64_t now, double limit);

// The bodies of the last steps. The Match's alone: neither replicated, nor rolled back (a resimulated step is not judged
// again), nor in the World summary (it follows from the bodies the summary has).
class BodyHistory final {
public:
    static constexpr bool kInSummary = false;

    // limit: how many steps back a shot is judged at most (RewoundTo's).
    explicit BodyHistory(double limit);

    [[nodiscard]] double Limit() const { return limit_; }

    // Starts the step's bodies, in the place of the oldest step's. The ticks go up.
    void Begin(std::uint64_t tick);
    // One body of the step Begin started; each character once a step.
    void Add(BodySample body);
    // The time this step's shots of a player are judged at (RewoundTo's), when it is not the step's own; each player once a
    // step. SeenBy: nullopt: the step's own bodies.
    void Saw(K::EntityId player, double time);
    [[nodiscard]] std::optional<double> SeenBy(K::EntityId player) const;
    // Where the character was at time: between the two steps around it, or as the earlier one has it when the later has
    // it no longer. nullopt: not there and alive in the earlier step (not yet, or dead), or that step is not kept.
    [[nodiscard]] std::optional<BodySample> At(K::EntityId id, double time) const;

private:
    struct Step final {
        std::optional<std::uint64_t> tick;
        std::vector<BodySample> bodies;
    };
    [[nodiscard]] const BodySample* Find(std::uint64_t tick, K::EntityId id) const;

    struct Seen final {
        K::EntityId player = 0;
        double time = 0.0;
    };

    double limit_ = 0.0;
    // By tick, modulo the size: the step now, and as many before it as the limit reaches into.
    std::vector<Step> steps_;
    std::size_t current_ = 0;
    // Of the step Begin started last.
    std::vector<Seen> seen_;
};

} // namespace object_fps_pvp::world
