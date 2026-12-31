#pragma once

#include "engine/image/ImageData.hpp"
#include "engine/model/ModelData.hpp"

#include <memory>

// Plain shapes a 3D view shows beside what a game has.
namespace editor::gui {

using ModelRef = std::shared_ptr<const GYO::Engine::Model::ModelData>;
using ImageRef = std::shared_ptr<const GYO::Engine::Image::ImageData>;

[[nodiscard]] ModelRef ModelOfMesh(GYO::Engine::Model::Mesh mesh);
// A metre each way about its middle; Shades gives its sides the light they are told apart by.
[[nodiscard]] ModelRef CubeModel();
// Flat on the ground, a metre long along +Z from its middle.
[[nodiscard]] ModelRef ArrowModel();
[[nodiscard]] ImageRef Shades();

} // namespace editor::gui
