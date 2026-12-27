#pragma once

// sprite_picking (docs/architecture/target/v2/picking.zh-Hant.md, section backends; Bevy's bevy_sprite
// picking_backend.rs): picking's backend for render's Sprite. It mounts PickSprites with WorldPicking::BackendMount:
// for each ray of WorldPicking::PointerRays whose camera is a Camera2d (the cameras render draws sprites with, whatever
// their projection), the sprites the ray meets within its length (from the near to the far plane), on the rectangle they are drawn on (Render::SpriteBounds; left
// and bottom edges in, right and top out), whose RenderLayers share a bit with the camera's (none: layer 0) and whose
// picture is drawn (an image asset not loaded yet is not; no image is a 1 x 1 picture; a camera's picture is as large as
// its target, hit from the time that target has a size). Each hit's depth is its
// distance from the near plane along the ray, its position the point in the world, its normal the sprite's +Z in the
// world. One PointerHits per pointer and camera that hit something, PickOrder{camera's order, 0, 0}, its hits in draw
// order from the top: the larger z first, then the larger entity id (render's Queue2d draws the smaller first). It
// reads Pickable not, and does not stop at a sprite that blocks: StepPicking does (picking PK-3).
//
// The World needs world_picking, world_render, camera, transform and world_asset.

#include "engine/orchestration/Module.hpp"
#include "engine/orchestration/Setup.hpp"

namespace GYO::Engine::SpritePicking {

class SpritePickingModule final : public Orchestration::Module {
public:
    SpritePickingModule() = default;

    void Build(Orchestration::WorldSetup& setup) override;
};

} // namespace GYO::Engine::SpritePicking
