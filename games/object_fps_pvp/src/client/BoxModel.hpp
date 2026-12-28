#pragma once

// A box's model for the Client's things that are boxes (a door's leaf; the overhead UI card's targets use it too,
// interact-door declaration section 8): one mesh, its six faces with their own normals, no material (Mesh3d's color
// paints it). A picture of one pixel a face, in a row in present::BoxFace's order, paints each face on its own.

#include "engine/image/ImageData.hpp"
#include "engine/math/geometry/Aabb.hpp"
#include "engine/math/linear/Vec3.hpp"
#include "engine/model/ModelData.hpp"
#include "engine/render/Drawables.hpp"

#include <memory>
#include <span>

namespace object_fps_pvp::client {

// A box of `size`, its local origin at `origin` inside it as a share of each side (0.5, 0.5, 0.5: the centre;
// 0, 0, 0.5: a door's leaf at its hinge, on the floor, mid-thickness).
[[nodiscard]] std::shared_ptr<const GYO::Engine::Model::ModelData> BoxModel(GYO::Engine::Math::Vec3 size, GYO::Engine::Math::Vec3 origin);

// Colours (each component 0 to 1) as a picture, a pixel each in one row. Drawn with TextureFilter::Nearest: the colours of
// two pixels are not mixed.
[[nodiscard]] std::shared_ptr<const GYO::Engine::Image::ImageData> PixelRow(std::span<const GYO::Engine::Math::Vec3> colors);

// Several boxes, each of one colour, drawn as one mesh with its picture.
struct PaintedBox final {
    GYO::Engine::Math::Aabb box;
    GYO::Engine::Math::Vec3 color;
};
[[nodiscard]] GYO::Engine::Render::Mesh3d PaintedBoxes(std::span<const PaintedBox> boxes);

} // namespace object_fps_pvp::client
