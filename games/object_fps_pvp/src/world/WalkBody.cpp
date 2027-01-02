#include "object_fps_pvp/world/WalkBody.hpp"

#include "object_fps_pvp/sim/MovementRules.hpp"

#include "engine/physics_3d/MoveAndSlide.hpp"
#include "engine/physics_3d/SpatialQuery.hpp"

#include <algorithm>
#include <cmath>
#include <optional>
#include <utility>

namespace object_fps_pvp::world {

namespace Base = GYO::Engine::Base;
namespace P = GYO::Engine::Physics3d;

P::Shape ShapeOf(const WalkShape& shape) { return P::CapsuleY(0.5F * shape.height - shape.radius, shape.radius); }
P::Pose PoseAt(const Math::Vec3& feet, const WalkShape& shape) { return P::Pose{feet + Math::Vec3{0.0F, 0.5F * shape.height, 0.0F}, {}}; }

namespace {

template <class T>
using Queried = Base::Result<T, P::Physics3dError>;

// The ground probe: a body is on the ground when it stands on the arena's floor plane (a rule of the game, when the
// arena has one) or a short sweep down meets a face that faces up (normal y > 0.5).
constexpr float kGroundProbe = 0.002F;
constexpr float kGroundNormalY = 0.5F;

constexpr Math::Vec3 kUp{0.0F, 1.0F, 0.0F};
constexpr Math::Vec3 kDown{0.0F, -1.0F, 0.0F};

// How wide the middle of a body is (a radius) that says which floor it is over: wider than the skin it is held off a
// riser by, narrower than any tread.
constexpr float kMiddle = 0.03F;
// What a step of exactly the step height, or of none, may be off by.
constexpr float kStepSlack = 0.001F;
// A try that gets no farther than the slide did by this is not taken.
constexpr float kLeastGain = 0.0001F;
// How far the first try of a climb goes at least (Jolt's mWalkStairsMinStepForward): a slower body would come down in
// front of the edge again, step after step.
constexpr float kLeastFirstForward = 0.03F;
// The least a contact faces up for the foot to lean on it: under this it is a wall's side. A climb that comes down on
// less is not taken either: the next step would find the body standing on nothing, high over the edge it grazed.
constexpr float kLeanNormalY = 0.1F;

P::MoveAndSlideConfig MoveConfig() { return P::MoveAndSlideConfig{}; }
float SkinWidth() { return MoveConfig().depenetration.skinWidth; }
// How far from the foot what it leans on may be: the skin it is held off at, and as much again for the push off an edge.
float LeanReach() { return 2.0F * SkinWidth(); }

Queried<bool> StandsOnGround(const Walls& walls, const sim::ArenaContent& arena, const Math::Vec3& feet, const WalkShape& shape) {
    if (arena.floor && feet.y <= *arena.floor + kGroundProbe) return true;
    auto hit = P::CastMove(walls, ShapeOf(shape), PoseAt(feet, shape), Math::Vec3{0.0F, -kGroundProbe, 0.0F}, SkinWidth());
    if (!hit) return Base::Err(std::move(hit).error());
    return hit->has_value() && (*hit)->normal.y > kGroundNormalY;
}

// The arena's invisible wall: the feet stay within [radius, width - radius] x [radius, depth - radius] (a move into it
// keeps its other axis: the body slides along it). A step begun in a portal's room is kept in that room instead: it
// stands outside the arena's bounds.
Math::Vec3 InsideBounds(const WalkGround& on, const float radius, const Math::Vec3& start, Math::Vec3 feet) {
    if (const PortalPair* in = on.rooms.At(start)) return in->room.Kept(feet, radius);
    const sim::ArenaContent& arena = on.arena;
    feet.x = std::clamp(feet.x, radius, arena.width - radius);
    feet.z = std::clamp(feet.z, radius, arena.depth - radius);
    return feet;
}

// The height of the floor under the body's middle, or nothing when there is none within a step (it hangs over a drop).
// The middle is a small ball swept down, not a line: a wide body between two risers stands on its tread with the middle a
// skin short of the edge, and a line would find the tread below.
Queried<std::optional<float>> FloorUnderMiddle(const Walls& walls, const sim::ArenaContent& arena, const Math::Vec3& feet, const WalkShape& shape,
                                               const float stepHeight) {
    const Math::Vec3 from = feet + Math::Vec3{0.0F, shape.radius, 0.0F};
    // A climbing foot may be pushed off its edge by a little more than the skin.
    const float lowest = feet.y - stepHeight - 4.0F * SkinWidth();
    auto hit = P::CastMove(walls, P::Ball{kMiddle}, P::Pose{from, {}}, Math::Vec3{0.0F, lowest + kMiddle - from.y, 0.0F}, SkinWidth());
    if (!hit) return Base::Err(std::move(hit).error());
    std::optional<float> floor;
    if (*hit) floor = (*hit)->point.y;
    if (arena.floor && lowest <= *arena.floor) floor = std::max(floor.value_or(*arena.floor), *arena.floor);
    return floor;
}

// The highest a step over that floor may be.
float HighestStep(const float floor, const float stepHeight) { return floor + stepHeight + kStepSlack; }

// Whether the foot touches the edge of a step it may walk up.
Queried<bool> LeansOnStep(const Walls& walls, const sim::ArenaContent& arena, const Math::Vec3& feet, const WalkShape& shape, const float stepHeight) {
    if (!(stepHeight > 0.0F)) return false;
    auto floor = FloorUnderMiddle(walls, arena, feet, shape, stepHeight);
    if (!floor) return Base::Err(std::move(floor).error());
    if (!*floor) return false;
    const float highest = HighestStep(**floor, stepHeight);
    bool leans = false;
    auto visited = P::ForEachContact(walls, ShapeOf(shape), PoseAt(feet, shape), LeanReach(), P::AcceptAll{},
                                     [&](K::EntityId, std::uint32_t, const P::Contact& contact) {
                                         leans = contact.normal2.y > kLeanNormalY && contact.point2.y <= highest;
                                         return !leans;
                                     });
    if (!visited) return Base::Err(std::move(visited).error());
    return leans;
}

Queried<bool> Stands(const Walls& walls, const sim::ArenaContent& arena, const Math::Vec3& feet, const WalkShape& shape, const float stepHeight) {
    auto ground = StandsOnGround(walls, arena, feet, shape);
    if (!ground || *ground) return ground;
    return LeansOnStep(walls, arena, feet, shape, stepHeight);
}

// Up, forward and down from start, where the body stands: where it comes down, or nothing when it does not get farther
// than slid along its way or what it comes down on is no step up for it.
Queried<std::optional<Math::Vec3>> StepUp(const Walls& walls, const WalkGround& on, const WalkShape& shape, const Math::Vec3& start,
                                          const Walk& walk, const Math::Vec3& slid, const float seconds) {
    const std::optional<Math::Vec3> held;
    const Math::Vec3 wanted{walk.displacement.x, 0.0F, walk.displacement.z};
    const float distance = Math::Length(wanted);
    if (!(distance > 0.0F)) return held;
    const Math::Vec3 along = wanted * (1.0F / distance);
    const auto gained = [&](const Math::Vec3& to) { return Math::Dot(to - start, along); };
    if (gained(slid) >= distance - kLeastGain) return held;

    auto floor = FloorUnderMiddle(walls, on.arena, start, shape, walk.stepHeight);
    if (!floor) return Base::Err(std::move(floor).error());
    if (!*floor) return held;
    const float highest = HighestStep(**floor, walk.stepHeight);
    // The foot keeps the skin over what it stands on.
    float lift = highest + SkinWidth() - start.y;
    if (!(lift > kStepSlack)) return held;
    const P::Shape body = ShapeOf(shape);
    auto ceiling = P::CastMove(walls, body, PoseAt(start, shape), Math::Vec3{0.0F, lift, 0.0F}, SkinWidth());
    if (!ceiling) return Base::Err(std::move(ceiling).error());
    if (*ceiling) lift = std::min(lift, (*ceiling)->distance);
    if (!(lift > kStepSlack)) return held;

    const bool atFoot = start.y <= **floor + SkinWidth() + kStepSlack;
    const float forward = atFoot ? std::max(distance, kLeastFirstForward) : distance;
    P::MoveAndSlideConfig level = MoveConfig();
    level.planes = {kUp, kDown};
    auto moved = P::MoveAndSlide(walls, body, PoseAt(start + Math::Vec3{0.0F, lift, 0.0F}, shape), along * (forward / seconds), seconds, level);
    if (!moved) return Base::Err(std::move(moved).error());
    Math::Vec3 end = InsideBounds(on, shape.radius, start, moved->position - Math::Vec3{0.0F, 0.5F * shape.height, 0.0F});
    if (gained(end) <= gained(slid) + kLeastGain) return held;

    auto landing = P::CastMove(walls, body, PoseAt(end, shape), Math::Vec3{0.0F, -lift, 0.0F}, SkinWidth());
    if (!landing) return Base::Err(std::move(landing).error());
    if (!*landing) return held;
    const P::MoveHit& step = **landing;
    if (!(step.normal.y > kLeanNormalY) || step.point.y > highest) return held;
    end.y -= step.distance;
    // What is no higher is no step: a body held back by a wall beside it would else take the longer first try as its pace.
    if (!(end.y > start.y + kStepSlack)) return held;
    return std::optional<Math::Vec3>(end);
}

} // namespace

// (A body with a step height leans on the flat of a floor too: a fall may end as soon as it is that near.)
float StandingGap() { return std::max(SkinWidth() + kGroundProbe, LeanReach()); }

Queried<float> WalkBody(const Walls& walls, const WalkGround& on, const WalkShape& shape, Walker& walker, const Walk& walk,
                        const double seconds) {
    const sim::ArenaContent& arena = on.arena;
    const Math::Vec3 start = walker.feet;
    if (walker.grounded) {
        auto ground = Stands(walls, arena, start, shape, walk.stepHeight);
        if (!ground) return Base::Err(std::move(ground).error());
        walker.grounded = *ground;
    }
    if (walk.jumpSpeed > 0.0F && walker.grounded) {
        walker.verticalVelocity = walk.jumpSpeed;
        walker.grounded = false;
    }
    float desiredY = start.y;
    // The downward speed the fall reaches in this step: what it lands at, if it lands.
    float descent = 0.0F;
    const bool airborne = !walker.grounded;
    if (airborne) {
        const sim::VerticalStep fall = sim::Fall(start.y, walker.verticalVelocity, walk.gravity, seconds, arena.floor);
        desiredY = fall.y;
        walker.verticalVelocity = fall.velocity;
        descent = std::max(fall.impact, -fall.velocity);
    }
    const Math::Vec3 displacement{walk.displacement.x, desiredY - start.y, walk.displacement.z};
    Math::Vec3 end = start;
    if (Math::LengthSquared(displacement) > 0.0F) {
        P::MoveAndSlideConfig config = MoveConfig();
        if (walker.grounded) config.planes.push_back(kUp);
        const float invSeconds = static_cast<float>(1.0 / seconds);
        auto moved = P::MoveAndSlide(walls, ShapeOf(shape), PoseAt(start, shape), displacement * invSeconds, static_cast<float>(seconds), config);
        if (!moved) return Base::Err(std::move(moved).error());
        end = InsideBounds(on, shape.radius, start, moved->position - Math::Vec3{0.0F, 0.5F * shape.height, 0.0F});
        if (arena.floor && end.y < *arena.floor) end.y = *arena.floor;
    }
    if (walker.grounded && walk.stepHeight > 0.0F) {
        auto stepped = StepUp(walls, on, shape, start, walk, end, static_cast<float>(seconds));
        if (!stepped) return Base::Err(std::move(stepped).error());
        if (*stepped) {
            walker.feet = **stepped;
            return 0.0F;
        }
    }
    walker.feet = end;
    if (std::abs(end.y - desiredY) > 0.0001F) walker.verticalVelocity = 0.0F;
    if (walker.verticalVelocity <= 0.0F) {
        auto ground = Stands(walls, arena, end, shape, walk.stepHeight);
        if (!ground) return Base::Err(std::move(ground).error());
        walker.grounded = *ground;
    } else {
        walker.grounded = false;
    }
    if (walker.grounded) walker.verticalVelocity = 0.0F;
    return airborne && walker.grounded ? descent : 0.0F;
}

} // namespace object_fps_pvp::world
