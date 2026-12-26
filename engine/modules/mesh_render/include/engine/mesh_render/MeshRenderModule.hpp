#pragma once

// mesh_render (docs/architecture/target/v2/render.zh-Hant.md, section 8; batch r2b-3d): the 3D items of the render
// World (with extractFrom; render_world and camera_render before it).
//
// - ExtractMeshes3d, in render_world's extract schedule: rebuilds render's Extracted3dItems from the source World's
//   Mesh3ds that have a GlobalTransform and whose model is there (an asset loaded in the source's AssetView, or a model
//   the author holds, Render::ModelRef; the source still carries world_asset); at its end the meshes of held models no
//   Mesh3d drew this frame are let go (RenderModelMeshes::EndFrame). A mesh
//   without a skin becomes its retained mesh (RenderModelMeshes, made on RenderMeshes the first time) placed at its
//   node (the entity's SkinPose, else the rest pose); a skinned mesh is skinned on the CPU with the entity's SkinPose
//   (else the rest pose) into this frame's vertices. Each mesh's material (its entity's MeshMaterial3d, else its own
//   unlit one, Render::MaterialOf) as this frame draws it: its images through render_world's RenderImages, as
//   sprite_render (one not ready: the mesh waits), its shaders' names through RenderShaders, the materials of the same
//   value one (Extracted3dItems::materials).
//   A handed model (Render::HandedModel) has its vertices taken once every mesh of it without a skin is made.
//   MeshRenderOptions::meshBytesPerFrame limits the bytes of new meshes a frame makes (RenderModelMeshes); how many
//   wait goes to the Product's MeshRenderStatus.
// - QueueShadowPasses, in the same stage before Queue3dPasses: cuts each 3D camera's shadowed directional lights into
//   cascades, takes the frame's shadow array from render_world's RenderTargetCache (render's ShadowMaps) and puts one
//   depth-only pass per cascade in the camera's Prepass (C declaration 2.3 point 5).
// - Queue3dPasses, in MeshRenderOptions::schedule / stage (Main / Update): puts each extracted 3D camera's Queue3d
//   pass in the Opaque phase of its slot of CameraPasses (its blended draws after its opaque ones, in the one pass) and,
//   for a camera with a prepass, its prepass and SSAO passes in its Prepass phase after the shadows (render's
//   Prepass.hpp: the 3D pass keeps the prepass's depth and reads the occlusion), the
//   draws other Modules made for the camera (render's Queued3dDraws, written before it; effect_render's) sorted among
//   its own, and empties Queued3dDraws; camera_render composes them.
//
// The source World needs transform, camera, world_render and world_asset (else R-E4).

#include <atomic>
#include <cstdint>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "engine/orchestration/Module.hpp"
#include "engine/orchestration/ScheduleSkeleton.hpp"
#include "engine/orchestration/Setup.hpp"
#include "engine/render/Pipeline3d.hpp"

namespace GYO::Engine::MeshRender {

// The System that queues the 3D passes, as an order target: a Module that writes Queued3dDraws mounts its System
// before it.
struct Queue3dPassesSystem final {
    static constexpr std::string_view kName = "Queue3dPasses";
};

// Where Queue3dPasses runs (WorldDescription::options; none given: the default skeleton).
struct MeshRenderOptions final {
    std::string schedule = std::string(Orchestration::DefaultSchedules::frame);
    std::string stage = std::string(Orchestration::DefaultSchedules::update);
    // The bytes of new retained meshes one frame makes, a soft limit (Bevy's RenderAssetBytesPerFrame; none: no limit,
    // Bevy's default). A mesh past it is made in a later frame, and is not drawn until then.
    std::optional<std::uint64_t> meshBytesPerFrame;
};

// What the render World's 3D meshes are doing, for the program (in the Product's buffer, as sdl_gpu's SDLGPUStatus):
// a program that waits for its picture to be complete (a loading screen) waits for no mesh to be waiting as well as
// for no draw to be skipped. Written by the last extract (one render World per Product; another one overwrites it).
class MeshRenderStatus final {
public:
    // The new meshes the last extract did not make for MeshRenderOptions::meshBytesPerFrame (they are not drawn yet).
    [[nodiscard]] std::uint64_t MeshesWaiting() const noexcept { return waiting_.load(std::memory_order_relaxed); }
    void SetMeshesWaiting(const std::uint64_t waiting) noexcept { waiting_.store(waiting, std::memory_order_relaxed); }
    // What the last extract's materials got wrong in their data (render's MaterialReport, render-pipeline declaration
    // 18.3 points 6 and 7): named parameters not used (the meshes drawn) and materials not drawn, with the last of each.
    [[nodiscard]] Render::MaterialReport Materials() const {
        const std::lock_guard lock(mutex_);
        return materials_;
    }
    void SetMaterials(Render::MaterialReport report) {
        const std::lock_guard lock(mutex_);
        materials_ = std::move(report);
    }
    // The lights the last frame's 3D cameras left out, past a view's limits (ShaderAbi.hpp's kMaxDirectionalLights,
    // kMaxPointLights; render-pipeline declaration 19.3 point 3), summed over the cameras: a light left out is not
    // drawn, the picture is darker than the scene says.
    [[nodiscard]] std::uint64_t LightsDropped() const noexcept { return dropped_.load(std::memory_order_relaxed); }
    void SetLightsDropped(const std::uint64_t dropped) noexcept { dropped_.store(dropped, std::memory_order_relaxed); }
    // The shadow cascades the last frame's 3D cameras could not cut (render's CameraShadows::cascadesDropped), summed
    // over the cameras: those distances have no shadow.
    [[nodiscard]] std::uint64_t ShadowCascadesDropped() const noexcept { return cascadesDropped_.load(std::memory_order_relaxed); }
    void SetShadowCascadesDropped(const std::uint64_t dropped) noexcept { cascadesDropped_.store(dropped, std::memory_order_relaxed); }
    // The point and spot lights whose shadow maps are enabled that the last frame drew no shadow for, past its room
    // (render's PunctualShadowPlan::dropped: kMaxPointLightShadows cubes, the shadow array's kMaxTargetLayers layers
    // after the cameras' cascades): they light the scene without a shadow.
    [[nodiscard]] std::uint64_t ShadowMapsDropped() const noexcept { return shadowMapsDropped_.load(std::memory_order_relaxed); }
    void SetShadowMapsDropped(const std::uint64_t dropped) noexcept { shadowMapsDropped_.store(dropped, std::memory_order_relaxed); }
    // The last frame's 3D cameras with ScreenSpaceAmbientOcclusion that did not draw it: a camera with Msaa above Off
    // (render's SsaoSkipped; C declaration 5.3 point 6; Bevy asks for Msaa::Off) or of an empty viewport. Their lit
    // materials take no occlusion.
    [[nodiscard]] std::uint64_t SsaoSkipped() const noexcept { return ssaoSkipped_.load(std::memory_order_relaxed); }
    void SetSsaoSkipped(const std::uint64_t skipped) noexcept { ssaoSkipped_.store(skipped, std::memory_order_relaxed); }
    // The last frame's 3D cameras with TemporalAntiAliasing that did not draw it: a camera with Msaa above Off (render's
    // IsMultisampled; D declaration 2.3 point 5; Bevy asks for Msaa::Off). Their pictures are not anti-aliased by it.
    [[nodiscard]] std::uint64_t TaaSkipped() const noexcept { return taaSkipped_.load(std::memory_order_relaxed); }
    void SetTaaSkipped(const std::uint64_t skipped) noexcept { taaSkipped_.store(skipped, std::memory_order_relaxed); }
    // The last frame's 3D cameras with DepthOfField that did not draw it: a camera with Msaa above Off (render's
    // IsMultisampled; G declaration 1.2 point 2: SDL samples no multisampled depth) or a slanted nearClipPlane. Their pictures are not blurred.
    [[nodiscard]] std::uint64_t DepthOfFieldSkipped() const noexcept { return depthOfFieldSkipped_.load(std::memory_order_relaxed); }
    void SetDepthOfFieldSkipped(const std::uint64_t skipped) noexcept { depthOfFieldSkipped_.store(skipped, std::memory_order_relaxed); }
    // The last frame's 3D cameras with MotionBlur that did not draw it: a camera with Msaa above Off (render's
    // IsMultisampled; G declaration 2.3 point 1: its motion target is single-sampled). Their pictures are not blurred.
    [[nodiscard]] std::uint64_t MotionBlurSkipped() const noexcept { return motionBlurSkipped_.load(std::memory_order_relaxed); }
    void SetMotionBlurSkipped(const std::uint64_t skipped) noexcept { motionBlurSkipped_.store(skipped, std::memory_order_relaxed); }

private:
    std::atomic<std::uint64_t> waiting_{0};
    std::atomic<std::uint64_t> dropped_{0};
    std::atomic<std::uint64_t> cascadesDropped_{0};
    std::atomic<std::uint64_t> shadowMapsDropped_{0};
    std::atomic<std::uint64_t> ssaoSkipped_{0};
    std::atomic<std::uint64_t> taaSkipped_{0};
    std::atomic<std::uint64_t> depthOfFieldSkipped_{0};
    std::atomic<std::uint64_t> motionBlurSkipped_{0};
    mutable std::mutex mutex_;
    Render::MaterialReport materials_;
};

class MeshRenderModule final : public Orchestration::Module {
public:
    MeshRenderModule() = default;

    // Makes the MeshRenderStatus in the Product's buffer.
    void Configure(Orchestration::ProductSetup& setup) override;
    void Build(Orchestration::WorldSetup& setup) override;
};

} // namespace GYO::Engine::MeshRender
