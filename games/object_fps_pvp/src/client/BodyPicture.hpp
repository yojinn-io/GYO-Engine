#pragma once

// A model's meshes as drawables of the Frame World: what every picture of a character or a weapon is made with.

#include "engine/asset/Handle.hpp"
#include "engine/math/linear/Matrix4.hpp"
#include "engine/model/ModelData.hpp"
#include "engine/render/Drawables.hpp"
#include "engine/transform/Transform.hpp"
#include "engine/world_asset/AssetRequests.hpp"

#include <cstdint>

namespace object_fps_pvp::client {

// A similarity matrix (rotation, uniform scale, translation) as a Transform.
[[nodiscard]] GYO::Engine::Transform::Transform FromSimilarity(const GYO::Engine::Math::Matrix4& m);

// A mesh of a model drawn with its own material: the material's texture when the catalog has it (the image the
// model's file names), else its base colour. With a texture the colour stays white: Blender writes its Base Color
// socket's own value beside a texture linked to that socket, a value it does not draw with.
[[nodiscard]] GYO::Engine::Render::Mesh3d MeshOf(const GYO::Engine::Asset::Handle<GYO::Engine::Model::ModelData>& handle,
                                                  const GYO::Engine::Model::ModelData& model, std::uint32_t m,
                                                  const GYO::Engine::WorldAsset::AssetRequests& requests);

} // namespace object_fps_pvp::client
