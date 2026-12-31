#pragma once

// A triangle mesh as boxes, for whoever has only the mesh and needs a static collider: BoxSet::Build takes them.

#include <cstdint>
#include <span>
#include <vector>

#include "engine/base/Result.hpp"
#include "engine/math/geometry/Aabb.hpp"
#include "engine/math/linear/Vec3.hpp"
#include "engine/physics_3d/Physics3dError.hpp"

namespace GYO::Engine::Physics3d {

struct MeshBoxesConfig final {
    // The size of the steps a slope or a curve becomes, in metres. It does not limit how thin a flat part can be.
    float cell = 0.125F;
    // The thickness given to a surface with nothing behind it, in metres.
    float shell = 0.02F;
};

// The space a mesh takes, as boxes that do not overlap: every surface of it is in one, and so is everything it closes in.
//
// - Where the surfaces are square to the axes the boxes are the mesh, to an eighth of a millimetre: a table is its top and
//   its legs, and the hole of a door frame stays open. A slope or a curve is covered by steps of at most config.cell, on
//   each side of a gap: one narrower than two cells may close, whole or in places, by where it lies among the cells. A gap
//   along an axis between two parts that share no corner (the round bars of a railing) stays open.
// - A surface with nothing behind it, which is one of a mesh that is open there (a crate without a bottom), gets
//   config.shell of thickness towards the middle of the mesh, so that the whole does not grow. A part away from the middle
//   does, by that much: a table leg without its bottom, on the side the other legs are on. A mesh that is all in one plane
//   gets half of it to each side.
// - The winding of the triangles says nothing here, and one without an area is passed over.
// - More than 128 different flat heights and ends of parts along one axis, or a side of more than 128 cells, is cut more
//   coarsely: the boxes still cover the mesh, but a gap narrower than 1/64 of that side may be closed.
//
// The same mesh gives the same boxes, in the same order, on every platform: positions are rounded to 1/4096 m first, and
// everything after that is counted in whole numbers.
//
// triangles: three indices into vertices each. InvalidMesh: an index that names no vertex, a number of them that is not a
// multiple of three, a position that is not finite or is over 2048 m from the origin, or a mesh over 256 m along an axis.
// A mesh without triangles is no boxes. Both numbers of config are finite and at least 1/4096 (GYO_ASSERT).
[[nodiscard]] Base::Result<std::vector<Math::Aabb>, Physics3dError> BoxesOfMesh(std::span<const Math::Vec3> vertices,
                                                                                std::span<const std::uint32_t> triangles,
                                                                                const MeshBoxesConfig& config = {});

} // namespace GYO::Engine::Physics3d
