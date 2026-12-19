#pragma once

#include "engine/model/ModelData.hpp"

// The tangent space of normal mapping (docs/architecture/target/v2/model.zh-Hant.md;
// render-pipeline declaration 19.3 point 8). A normal map is baked against
// MikkTSpace's tangents, so they are generated with MikkTSpace too (as Bevy's
// Mesh::generate_tangents, bevy_mesh/src/mesh.rs:2195, and Godot's importer).

namespace GYO::Engine::Model {

// Gives the mesh its tangents (Mesh::tangents), MikkTSpace's for each corner
// of its triangles. A vertex whose corners get tangents that differ (a mirrored
// uv seam) is split: a copy of it, with all its values, for each other tangent
// (MikkTSpace's results are per corner and must not be averaged over a shared
// vertex: mikktspace.h's m_setTSpaceBasic; Godot splits the same way,
// SurfaceTool::generate_tangents(true)). The indices name the copies; the
// mesh's other vertices and their order stay. With the mesh's left-handed
// model space and its top-left uv origin, MikkTSpace's sign is the tangent's
// w as it is: w * cross(normal, tangent) points where v falls (up in the
// texture). A vertex no triangle names gets the tangent (1, 0, 0, 1). false,
// the mesh unchanged: no uv, a normal, uv, joint or weight count other than
// one per position (none for the joints and weights), indices not three per
// triangle or naming no vertex, or MikkTSpace failing.
[[nodiscard]] bool GenerateTangents(Mesh& mesh);

} // namespace GYO::Engine::Model
