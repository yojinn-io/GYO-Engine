#pragma once

// effect_render (docs/architecture/target/v2/render-effects-declaration.zh-Hant.md, E.2 and E.4; Bevy's ecosystem has
// bevy_hanabi, Godot its CPUParticles3D): the effects of the render World (with extractFrom; render_world,
// camera_render and mesh_render before it). Their state lives here alone, keyed by the source entity: never written
// back, never hashed (RD-25).
//
// - ExtractEffects, in render_world's extract schedule: this frame's ExtractedEmitters from the source World's
//   ParticleEmitters that have a GlobalTransform: each one's values, world, layers and material (its entity's
//   MeshMaterial3d, else the built-in unlit one with straight alpha), as this frame draws it; a material without a
//   vertex stage of its own takes the Engine's particle one for its facing (ShaderAbi.hpp's particle vertex shaders).
//   A material that cannot be drawn this frame (not loaded yet, refused) leaves the emitter extracted and simulated,
//   not drawn; what the materials got wrong goes to EffectRenderStatus::Materials. The source's VirtualTime::delta is
//   the frame's step (the game's pause and slow motion hold the effects too).
// - SimulateParticles, in EffectRenderOptions::schedule / stage (Main / Update): each extracted emitter's particles
//   (ParticleStore) that step on (render's AdvanceParticles); an entity not extracted this frame loses its particles,
//   and a replaced source (ExtractSourceSwaps) all of them. An author's System after it may change ParticleStore.
// - QueueEffects, in the same stage after SimulateParticles and before mesh_render's Queue3dPasses: each emitter's
//   living particles as the instances of one draw (the same for every camera), and for each 3D camera whose layers it
//   shares and whose frustum its particles' sphere touches, one Queued3dDraw in the camera's slot of Queued3dDraws (its
//   instances far to near from that camera when its material is blended with Alpha); Queue3d sorts it among the
//   camera's other draws (RD-26).
//
// The source World needs transform, world_render, world_time and world_asset (as mesh_render; else R-E4).

#include <atomic>
#include <cstdint>
#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "engine/kernel/Hash.hpp"
#include "engine/math/linear/Matrix4.hpp"
#include "engine/orchestration/Module.hpp"
#include "engine/orchestration/ScheduleSkeleton.hpp"
#include "engine/orchestration/Setup.hpp"
#include "engine/render/Effects.hpp"
#include "engine/render/Pipeline3d.hpp"
#include "engine/render/RenderCommands.hpp"

namespace GYO::Engine::EffectRender {

inline constexpr std::string_view kSimulateParticles = "SimulateParticles";
inline constexpr std::string_view kQueueEffects = "QueueEffects";

// Where SimulateParticles and QueueEffects run (WorldDescription::options; none given: the default skeleton). The
// stage must be mesh_render's (QueueEffects runs before its Queue3dPasses).
struct EffectRenderOptions final {
    std::string schedule = std::string(Orchestration::DefaultSchedules::frame);
    std::string stage = std::string(Orchestration::DefaultSchedules::update);
};

// One source emitter as this frame draws it.
struct ExtractedEmitter final {
    std::uint64_t entity = 0;
    Render::ParticleEmitter emitter;
    // Its GlobalTransform.
    Math::Matrix4 world{};
    std::uint32_t layers = 1;
    // Its material, with the vertex stage it is drawn with (nullopt: not drawable this frame), and its state.
    std::optional<Render::ExtractedMaterial> material;
    Render::BlendMode blend = Render::BlendMode::Alpha;
    bool depthTest = true;
    bool depthWrite = false;
    Render::CullMode cull = Render::CullMode::None;
};

// effect_render's Resource in the render World: this frame's emitters in source entity order, and the source's step in
// seconds (its VirtualTime::delta; 0 while it is paused).
struct ExtractedEmitters final {
    float delta = 0.0F;
    std::vector<ExtractedEmitter> emitters;
};

// effect_render's Resource in the render World: each source emitter's particles, by its entity; how many times the
// source had been replaced when they were made (Orchestration::ExtractSourceSwaps::count).
struct ParticleStore final {
    std::map<std::uint64_t, Render::EmitterParticles> byEntity;
    std::uint64_t swaps = 0;
};

// Render World Resources: never hashed (no authority reads them; RD-25), as render's own.
inline void HashValue(Kernel::Hasher&, const ExtractedEmitters&) {}
inline void HashValue(Kernel::Hasher&, const ParticleStore&) {}

// What the render World's effects are doing, for the program (in the Product's buffer, as MeshRenderStatus): told,
// never prescribed. Written by the last frame's QueueEffects.
class EffectRenderStatus final {
public:
    // The particles alive after the last frame's step, over every emitter.
    [[nodiscard]] std::uint64_t ParticlesAlive() const noexcept { return alive_.load(std::memory_order_relaxed); }
    void SetParticlesAlive(const std::uint64_t alive) noexcept { alive_.store(alive, std::memory_order_relaxed); }
    // What the last extract's emitter materials got wrong in their data (as MeshRenderStatus::Materials).
    [[nodiscard]] Render::MaterialReport Materials() const {
        const std::lock_guard lock(mutex_);
        return materials_;
    }
    void SetMaterials(Render::MaterialReport report) {
        const std::lock_guard lock(mutex_);
        materials_ = std::move(report);
    }

private:
    std::atomic<std::uint64_t> alive_{0};
    mutable std::mutex mutex_;
    Render::MaterialReport materials_;
};

class EffectRenderModule final : public Orchestration::Module {
public:
    EffectRenderModule() = default;

    // Makes the EffectRenderStatus in the Product's buffer.
    void Configure(Orchestration::ProductSetup& setup) override;
    void Build(Orchestration::WorldSetup& setup) override;
};

} // namespace GYO::Engine::EffectRender
