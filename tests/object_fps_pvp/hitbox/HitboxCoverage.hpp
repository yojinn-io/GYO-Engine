#pragma once

// How well a character's hit shapes fit its drawn model (pvp-hitbox-fit declaration, section 9). A shot that meets a
// shape beside the model strikes a player it was not seen to touch; one that meets the model beside every shape goes
// through what was seen. Both are measured as areas on a grid (ViewGrid.hpp): a square counts for what its ray meets.
//
// Nothing here knows a character: the caller poses the model, places the shapes and names the regions.

#include "ViewGrid.hpp"

#include "object_fps_pvp/character/CharacterRig.hpp"

#include "engine/math/linear/Matrix4.hpp"
#include "engine/math/linear/Vec3.hpp"
#include "engine/model/ModelData.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

namespace object_fps_pvp::test {

// At most this many regions, and parts of a kind: a square keeps those it met as bits.
inline constexpr std::size_t kMostRegions = 32;
inline constexpr std::size_t kMostParts = 64;

// A model in the world, as a triangle list; region: which region of the model each triangle belongs to.
struct PosedSurface final {
    std::vector<GYO::Engine::Math::Vec3> positions;
    std::vector<std::array<std::uint32_t, 3>> triangles;
    std::vector<std::size_t> regions;

    [[nodiscard]] std::array<GYO::Engine::Math::Vec3, 3> Corners(const std::size_t triangle) const {
        const auto& t = triangles[triangle];
        return {positions[t[0]], positions[t[1]], positions[t[2]]};
    }
};

// The first node on the way from a node to its root that a name stands for gives the region of what hangs on it.
struct RegionRoot final {
    std::string_view node;
    std::size_t region = 0;
};
// The region of each node of the model; other: of the nodes under none of the roots.
[[nodiscard]] std::vector<std::size_t> RegionsOfNodes(const GYO::Engine::Model::ModelData& model, std::span<const RegionRoot> roots,
                                                      std::size_t other);

// Every mesh of the model at a pose, skinned as it is drawn (ModelData.hpp, Skin). toWorld: the model's space to the world. A
// triangle's region is that of the node its corners weigh on most.
[[nodiscard]] PosedSurface SkinSurface(const GYO::Engine::Model::ModelData& model, std::span<const GYO::Engine::Math::Matrix4> modelSpace,
                                       const GYO::Engine::Math::Matrix4& toWorld, std::span<const std::size_t> regionsOfNodes);

// A surface of a known area: the box from -half to half, one region (0).
[[nodiscard]] PosedSurface BoxSurface(const GYO::Engine::Math::Vec3& half);

// An area in squares, and how much of it lacks its counterpart.
struct AreaCount final {
    std::uint64_t all = 0;
    std::uint64_t missed = 0;

    [[nodiscard]] double Share() const noexcept { return all == 0 ? 0.0 : static_cast<double>(missed) / static_cast<double>(all); }
    AreaCount& operator+=(const AreaCount& other) noexcept;
};

struct Coverage final {
    // Of all the shapes together: missed is what lies outside the model.
    AreaCount shapes;
    // Of the model: missed is what no shape covers.
    AreaCount model;
    // The same of each part's shapes, by the part's number, and of each region of the model.
    std::map<std::size_t, AreaCount> parts;
    std::map<std::size_t, AreaCount> regions;
    // What is seen against what is struck: the squares by the region of the nearest surface, and the part of the nearest
    // shape (as StrikeBody has it while every part blocks). Only squares with both.
    std::map<std::pair<std::size_t, std::size_t>, std::uint64_t> struck;

    // Of what is seen of a region and strikes: missed is what strikes another part than this.
    [[nodiscard]] AreaCount StruckOtherThan(std::size_t part, std::size_t region) const;

    Coverage& operator+=(const Coverage& other);
};

// square: the side of the grid's squares, in metres.
[[nodiscard]] Coverage MeasureCoverage(const PosedSurface& surface, std::span<const character::HitShape> shapes, ViewAngles view, float square);

} // namespace object_fps_pvp::test
