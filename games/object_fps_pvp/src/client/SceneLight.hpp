#pragma once

// The light of the arena a game screen plays (pvp-map-sky declaration 4.4): an arena whose sky has a light is lit by
// it, its things drawn with materials that take light; any other arena's things show their own colours, as they are.
// Every leg builds the Frame World anew, so the light is the new arena's without a switch of its own.
//
//   prepare       PrepareSceneLight  the sky's two light pictures asked for, each look's of a sky that changes with the
//                                    round, with the game's other assets
//                 LitCamera          on each camera that draws the arena's things
//   Main/Update   LightCameras       once the pictures are there, the sky's light on every LitCamera (one made later
//                                    too), and as the round goes on, the mix of the two looks it is between; one that did
//                                    not load: an even light instead, told once
//   spawning      MaterialOf         the material of each thing of the arena's

#include "object_fps_pvp/present/BlockBodies.hpp"
#include "object_fps_pvp/present/Skies.hpp"
#include "object_fps_pvp/present/Surfaces.hpp"
#include "object_fps_pvp/sim/Arena.hpp"

#include "engine/asset/Handle.hpp"
#include "engine/image/ImageData.hpp"
#include "engine/kernel/Kernel.hpp"
#include "engine/math/linear/Quaternion.hpp"
#include "engine/model/ModelData.hpp"
#include "engine/orchestration/Orchestration.hpp"
#include "engine/render/Drawables.hpp"
#include "engine/voxel_map/VoxelMap.hpp"

#include <vector>

namespace object_fps_pvp::client {

// On a 3D camera of an arena with a light: it draws the arena's lit things, so it has the arena's light. A camera without
// it sees them black or by render's own dim light. What such a camera draws is lit or the sky: its brightness is applied
// in their shaders (FollowPicture), so an unlit thing of the world (a muzzle flash) would not follow the setting, nor does
// the clear colour where the sky did not load.
struct LitCamera final {
    static constexpr bool kInSummary = false;
};

// What a camera that draws the whole of a lit arena has, through insert (a World's or a System's commands): the world
// camera's, and so a doorway's, or what is seen in the doorway would not look as what is around it.
template <typename Insert>
void LightWholeView(const Insert& insert) {
    insert(LitCamera{});
    // Lighting a pixel costs much more than writing its depth, and much of the arena stands behind something: the depth
    // first, so that only what is seen is lit. Without a light the pass would cost more than it saves.
    insert(GYO::Engine::Render::DepthPrepass{});
}

// The two pictures of one look's light.
struct LightPictures final {
    GYO::Engine::Asset::Handle<GYO::Engine::Image::ImageData> diffuse;
    GYO::Engine::Asset::Handle<GYO::Engine::Image::ImageData> specular;
};

// The arena's light (a Resource). What waits for the game's assets waits for its pictures.
struct SceneLight final {
    static constexpr bool kInSummary = false;
    // The looks of its sky (one: a sky that does not change; empty: the arena is not lit), and each one's pictures.
    std::vector<present::SkyLook> looks;
    std::vector<LightPictures> pictures;
    // The sky's: the light comes from where the sky shows it.
    GYO::Engine::Math::Quaternion rotation{};
    present::SurfaceSettings surfaces;
};

// The types (in every screen, with the other Frame types); and the game screen's System.
void RegisterSceneLightTypes(GYO::Engine::Orchestration::WorldSetup& setup);
void BuildSceneLight(GYO::Engine::Orchestration::WorldSetup& setup);

// In the game screen's prepare: puts SceneLight, and gives whether the arena is lit (rotation: its sky's).
[[nodiscard]] bool PrepareSceneLight(GYO::Kernel::World& world, const sim::ArenaContent& arena, const present::SkySettings& skies,
                                     const present::SurfaceSettings& surfaces, const GYO::Engine::Math::Quaternion& rotation);

// The material a thing of the arena is drawn with, its picture and colour the Mesh3d's own (empty where the arena is not
// lit: the Mesh3d's own unlit one), its blend, depth, cull and filter too. Of a model's mesh: the surface surfaces.json gives its material; else what is not
// listed there.
[[nodiscard]] GYO::Engine::Render::MeshMaterial3d MaterialOf(const SceneLight& light, const GYO::Engine::Render::Mesh3d& mesh);
[[nodiscard]] GYO::Engine::Render::MeshMaterial3d MaterialOf(const SceneLight& light, const GYO::Engine::Render::Mesh3d& mesh,
                                                             const GYO::Engine::Model::ModelData& model);
// ... tinted. In a lit arena the colour tinted to is light the surface gives off, so that a dark one is seen to be hit too.
// Where nothing is lit a material can only multiply its picture: by as much as the tint makes of a middle grey.
[[nodiscard]] GYO::Engine::Render::MeshMaterial3d MaterialOf(const SceneLight& light, const GYO::Engine::Render::Mesh3d& mesh,
                                                             const GYO::Engine::Model::ModelData& model, const present::LookTint& tint);

// A map's colours come with their shade painted in, each face darker by the way it looks (the top is the colour itself):
// in a lit arena every face takes the top's, or it would be shaded twice.
void TakeOutPaintedShade(GYO::Engine::VoxelMap::VoxelPaletteImage& palette);

} // namespace object_fps_pvp::client
