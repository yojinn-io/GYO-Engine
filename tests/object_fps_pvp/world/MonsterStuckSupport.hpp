#pragma once

// Whether a monster gets stuck on its way (StuckMeter; pvp-monster-melee-brains declaration 6.3): how long it wants to walk
// and does not, how long it takes to set out, and how deep its body gets into what stands in the arena. And a player who
// walks along a line before it (Follows).

#include "MonsterTestSupport.hpp"
#include "WorldTestSupport.hpp"

#include "object_fps_pvp/sim/GroundDirection.hpp"
#include "object_fps_pvp/world/MonsterMind.hpp"
#include "object_fps_pvp/world/MonsterPatrol.hpp"
#include "object_fps_pvp/world/MonsterRoute.hpp"
#include "object_fps_pvp/world/Monsters.hpp"
#include "object_fps_pvp/world/Sight.hpp"
#include "object_fps_pvp/world/WalkBody.hpp"

#include "engine/physics_3d/Collider.hpp"
#include "engine/physics_3d/Queries.hpp"
#include "engine/transform/Transform.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace object_fps_pvp::test {

// It has to be held less long than this where it wants to walk, and to set out sooner than this: turning to its way, and
// picking it.
struct StuckLimits final {
    double held = 0.25;
    double setsOut = 1.0;
};
// How deep in a wall, a box or a door a body is stuck in it.
inline constexpr float kSunkMetres = 0.02F;
// How far it has to come before it has set out: as far as the game asks before it says that one came forward.
inline constexpr float kSetOutMetres = 0.05F;

// Looks at one monster after every step. Whoever has it chase switches its attacks off first: it stands still in one.
// One that goes back and forth between two places, or shakes, comes forward each time: that is not told of here. Whoever
// uses it looks at where it ends as well, or at how far it came in all.
struct StuckMeter final {
    K::World& world;
    K::EntityId monster = 0;
    // The longest of each, in steps, and the deepest; where it stood then.
    std::uint64_t held = 0;
    std::uint64_t setsOut = 0;
    float sunk = 0.0F;
    Math::Vec3 heldAt{};
    Math::Vec3 setsOutAt{};
    Math::Vec3 sunkAt{};
    // How far it has walked in all.
    float walked = 0.0F;

    // What stands in the arena now is what it may sink into: what comes or goes later is not reckoned with, so nothing may be
    // brought out or taken away while it looks.
    StuckMeter(K::World& of, const K::EntityId one) : world(of), monster(one), anchor_(Feet()), before_(Feet()), since_(TickOf(of)) {
        for (const K::EntityId id : world.Keys<GYO::Engine::Physics3d::Collider>()) {
            if (id != monster && world.Get<PW::Sensor>(id) == nullptr && world.Get<K::ChildOf>(id) == nullptr) solids_.push_back(id);
        }
    }

    const Math::Vec3& Feet() const { return world.Get<PW::MonsterBody>(monster)->feet; }

    void Look() {
        const std::uint64_t now = TickOf(world);
        const Math::Vec3 feet = Feet();
        walked += sim::OverGround(before_, feet);
        before_ = feet;
        const bool goes = Goes();
        // (Whoever turns on the spot has just come forward, as the game counts it: that is for the time to set out.)
        if (const std::uint64_t standing = now - world.Get<PW::MonsterFooting>(monster)->progressTick; goes && standing > held) {
            held = standing;
            heldAt = feet;
        }
        if (!goes || sim::OverGround(anchor_, feet) >= kSetOutMetres) {
            anchor_ = feet;
            since_ = now;
        } else if (now - since_ > setsOut) {
            setsOut = now - since_;
            setsOutAt = feet;
        }
        if (const float deep = Depth(feet); deep > sunk) {
            sunk = deep;
            sunkAt = feet;
        }
    }

    void Check(const StuckLimits& limits, const std::string& marker) const {
        CHECK_MESSAGE(held < Ticks(limits.held), marker << " held for " << held << " steps at " << At(heldAt));
        CHECK_MESSAGE(setsOut < Ticks(limits.setsOut), marker << " it set out only after " << setsOut << " steps at " << At(setsOutAt));
        CHECK_MESSAGE(sunk < kSunkMetres, marker << " " << sunk << " m into something at " << At(sunkAt));
    }

private:
    // Whether it is to go somewhere and is not there: on its way, or standing until it has picked where to.
    bool Goes() const {
        const PW::MonsterIntent& wants = *world.Get<PW::MonsterIntent>(monster);
        if (wants.aim == PW::MonsterAim::Go) return !PW::HasArrived(*world.Get<PW::MonsterRoute>(monster), Feet(), Shape().height, wants.place);
        const auto& pick = world.Get<PW::MonsterPatrol>(monster)->pick;
        return wants.aim == PW::MonsterAim::Stand && pick && pick->setOut && !pick->at;
    }
    PW::WalkShape Shape() const {
        const auto& size = PW::KindOf(*world.Resource<PW::GameRules>(), *world.Get<PW::CharacterKindId>(monster)).bodySize;
        return {size.height, size.radius};
    }
    float Depth(const Math::Vec3& feet) const {
        namespace P = GYO::Engine::Physics3d;
        float deepest = 0.0F;
        for (const K::EntityId id : solids_) {
            const auto& stands = *world.Get<GYO::Engine::Transform::Transform>(id);
            const auto contact = P::FindContact(PW::ShapeOf(Shape()), PW::PoseAt(feet, Shape()), world.Get<P::Collider>(id)->shape,
                                                P::Pose{stands.translation, stands.rotation}, 0.0F);
            REQUIRE(contact.has_value());
            if (*contact) deepest = std::max(deepest, -(*contact)->distance);
        }
        return deepest;
    }

    std::vector<K::EntityId> solids_;
    // Since when it has been no farther than that from anchor_ though it is to go; and where it stood a step ago.
    Math::Vec3 anchor_{};
    Math::Vec3 before_{};
    std::uint64_t since_ = 0;
};

// Once round the training arena's block, its door and each of its targets, a metre from it at least.
inline const std::vector<Math::Vec3> kTrainingRound{{10.0F, 0.0F, 7.9F}, {7.9F, 0.0F, 7.9F},   {7.9F, 0.0F, 12.1F},  {12.1F, 0.0F, 12.1F}, {12.1F, 0.0F, 7.9F},  {12.8F, 0.0F, 6.3F},
    {17.6F, 0.0F, 6.3F}, {17.6F, 0.0F, 1.8F},  {12.8F, 0.0F, 1.8F},  {12.8F, 0.0F, 6.3F},  {13.2F, 0.0F, 14.5F}, {16.8F, 0.0F, 14.5F},
    {16.8F, 0.0F, 17.5F}, {13.2F, 0.0F, 17.5F}, {6.4F, 0.0F, 17.5F}, {6.4F, 0.0F, 14.5F},  {9.6F, 0.0F, 14.5F}};
// The place so far along a line, or its end.
inline Math::Vec3 Along(const std::vector<Math::Vec3>& line, float metres) {
    for (std::size_t i = 1; i < line.size(); ++i) {
        const float stretch = sim::OverGround(line[i - 1], line[i]);
        if (metres <= stretch) return line[i - 1] + (line[i] - line[i - 1]) * (metres / stretch);
        metres -= stretch;
    }
    return line.back();
}
// The player walks along a line (one place: he stands there), and stands at its end for so long: the monster after him is
// looked at in every step.
inline void Follows(MonsterMatch& match, StuckMeter& meter, const std::vector<Math::Vec3>& line, const float metresPerSecond, const double stands) {
    float length = 0.0F;
    for (std::size_t i = 1; i < line.size(); ++i) length += sim::OverGround(line[i - 1], line[i]);
    const std::uint64_t walks = Ticks(static_cast<double>(length / metresPerSecond));
    for (std::uint64_t step = 1; step <= walks + Ticks(stands); ++step) {
        const float metres = step < walks ? length * static_cast<float>(step) / static_cast<float>(walks) : length;
        match.World().GetMut<PW::PlayerBody>(match.shooter)->feet = Along(line, metres);
        match.Run(1);
        meter.Look();
    }
}

} // namespace object_fps_pvp::test
