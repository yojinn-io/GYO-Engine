#pragma once

// The engine's only adapter for MikkTSpace (Design Invariant MD-1 of
// docs/architecture/target/v2/model.zh-Hant.md): its header and calls appear
// only under this directory. It speaks the model's own types.

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "engine/math/linear/Vec2.hpp"
#include "engine/math/linear/Vec3.hpp"

namespace GYO::Engine::Model::Detail {

// MikkTSpace's tangent of each corner of the triangles (indices: three per
// triangle, naming positions, normals and uvs): x, y, z the unit tangent, w
// its sign (genTangSpaceDefault, fSign). One per index, in their order;
// nullopt when MikkTSpace fails (it could not allocate its work).
[[nodiscard]] std::optional<std::vector<std::array<float, 4>>> CornerTangents(std::span<const Math::Vec3> positions, std::span<const Math::Vec3> normals,
                                                               std::span<const Math::Vec2> uvs, std::span<const std::uint32_t> indices);

} // namespace GYO::Engine::Model::Detail
