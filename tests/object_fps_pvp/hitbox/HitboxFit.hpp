#pragma once

// Fits capsules to a model's surface over many poses and views (pvp-hitbox-fit declaration, section 9): each is moved,
// end by end, and made thicker or thinner while it covers more of the surface it is for, where a square of it outside
// the whole model costs as much as many covered ones. The shipped hit shapes come from it (HitboxFitTests.cpp), so
// another model is fitted anew, not by hand. It climbs from where each starts to the nearest best, no farther: start one
// thin and along the middle of its limb.

#include "HitboxCoverage.hpp"
#include "ViewGrid.hpp"

#include "object_fps_pvp/character/CharacterRig.hpp"

#include "engine/math/linear/Matrix4.hpp"

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace object_fps_pvp::test {

// The model posed once: its surface, whose triangles' regions are the nodes they hang on (SkinSurface with each node its
// own region), and every node in the world.
struct FitPose final {
    PosedSurface surface;
    std::vector<GYO::Engine::Math::Matrix4> nodes;
};

// A capsule on one node: its ends in the node's space, its radius in metres.
struct FitCapsule final {
    std::uint32_t node = 0;
    std::array<double, 3> from{};
    std::array<double, 3> to{};
    double radius = 0.0;
};

struct FitTask final {
    // Where it starts.
    FitCapsule capsule;
    // The nodes whose surface it is for.
    std::vector<std::uint32_t> surface;
    // The least an end may be along its node (y). A neck held at its bone does not sink into the chest, whose hits
    // would be the head's.
    std::optional<double> leastAlong;
};

struct FitRules final {
    std::vector<ViewAngles> views;
    // The grid's squares, in metres.
    float square = 0.0F;
    // What a square outside the model costs, in covered squares: more is a tighter fit.
    double outsideCost = 0.0;
    // Each round fits every capsule once more beside the others, its first step this long in metres; a step that finds
    // nothing better is halved down to leastStep.
    std::vector<double> rounds;
    double leastStep = 0.0;
    double leastRadius = 0.0;
};

// The capsules of tasks that lie side by side, fitted together: what one covers is no gain to another. metresPerUnit:
// the length of the nodes' unit in the world.
[[nodiscard]] std::vector<FitCapsule> FitCapsules(std::span<const FitPose> poses, std::span<const FitTask> tasks, const FitRules& rules,
                                                  double metresPerUnit);

} // namespace object_fps_pvp::test
