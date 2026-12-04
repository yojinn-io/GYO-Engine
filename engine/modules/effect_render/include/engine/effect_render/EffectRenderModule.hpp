#pragma once

// effect_render (docs/architecture/target/v2/render-effects-declaration.zh-Hant.md, E.2, E.4 and E.5; Bevy's ecosystem
// has bevy_hanabi, Godot its CPUParticles3D, Unity its TrailRenderer): the effects of the render World (with
// extractFrom; render_world, camera_render and mesh_render before it). Their state lives here alone, keyed by the source
// entity: never written back, never hashed (RD-25).
//
// - ExtractEffects, in render_world's extract schedule: this frame's ExtractedEffects from the source World's
//   ParticleEmitters and Trails that have a GlobalTransform: each one's values, world (a trail: its position), layers and
//   material (its entity's MeshMaterial3d, else the built-in unlit one with straight alpha), as this frame draws it; a
//   material without a vertex stage of its own takes the Engine's (ShaderAbi.hpp's particle vertex shader for the
//   emitter's facing, the trail vertex shader). A material that cannot be drawn this frame (not loaded yet, refused)
//   leaves the effect extracted and simulated, not drawn; what the materials got wrong goes to
//   EffectRenderStatus::Materials. The source's VirtualTime::delta is the frame's step (the game's pause and slow motion
//   hold the effects too).
// - SimulateParticles and SimulateTrails, in EffectRenderOptions::schedule / stage (Main / Update): each extracted
//   emitter's particles (ParticleStore) step on (render's AdvanceParticles), each extracted trail's points (TrailStore)
//   age and are recorded (render's AdvanceTrail); an entity not extracted this frame loses its state, and a replaced
//   source (ExtractSourceSwaps) all of it. An author's System after them may change the stores.
// - QueueEffects, in the same stage after both and before mesh_render's Queue3dPasses: each emitter's living particles
//   as the instances of one draw, each trail's band as the vertices of one draw of one instance (both the same for every
//   camera); for each 3D camera whose layers it shares and whose frustum its sphere touches, one Queued3dDraw in the
//   camera's slot of Queued3dDraws (particles far to near from that camera when their material is blended with Alpha);
//   Queue3d sorts it among the camera's other draws (RD-26).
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
inline constexpr std::string_view kSimulateTrails = "SimulateTrails";
inline constexpr std::string_view kQueueEffects = "QueueEffects";

// Where SimulateParticles, SimulateTrails and QueueEffects run (WorldDescription::options; none given: the default
// skeleton). The stage must be mesh_render's (QueueEffects runs before its Queue3dPasses).
struct EffectRenderOptions final {
    std::string schedule = std::string(Orchestration::DefaultSchedules::frame);
    std::string stage = std::string(Orchestration::DefaultSchedules::update);
};

// An effect's material as this frame draws it: the material with the vertex stage it is drawn with (nullopt: not
// drawable this frame), and its state.
struct EffectMaterial final {
    std::optional<Render::ExtractedMaterial> extracted;
    Render::BlendMode blend = Render::BlendMode::Alpha;
    bool depthTest = true;
    bool depthWrite = false;
    Render::CullMode cull = Render::CullMode::None;
};

// One source emitter as this frame draws it.
struct ExtractedEmitter final {
    std::uint64_t entity = 0;
    Render::ParticleEmitter emitter;
    // Its GlobalTransform.
    Math::Matrix4 world{};
    std::uint32_t layers = 1;
    EffectMaterial material;
};

// One source trail as this frame draws it.
struct ExtractedTrail final {
    std::uint64_t entity = 0;
    Render::Trail trail;
    // Its GlobalTransform's position.
    Math::Vec3 position{};
    std::uint32_t layers = 1;
    EffectMaterial material;
};

// effect_render's Resource in the render World: this frame's emitters and trails, each in source entity order, and the
// source's step in seconds (its VirtualTime::delta; 0 while it is paused).
struct ExtractedEffects final {
    float delta = 0.0F;
    std::vector<ExtractedEmitter> emitters;
    std::vector<ExtractedTrail> trails;
};

// effect_render's Resource in the render World: each source emitter's particles, by its entity; how many times the
// source had been replaced when they were made (Orchestration::ExtractSourceSwaps::count).
struct ParticleStore final {
    std::map<std::uint64_t, Render::EmitterParticles> byEntity;
    std::uint64_t swaps = 0;
};

// effect_render's Resource in the render World: each source trail's points (oldest first), by its entity; how many
// times the source had been replaced when they were recorded.
struct TrailStore final {
    std::map<std::uint64_t, std::vector<Render::TrailPoint>> byEntity;
    std::uint64_t swaps = 0;
};

// Render World Resources: never hashed (no authority reads them; RD-25), as render's own.
inline void HashValue(Kernel::Hasher&, const ExtractedEffects&) {}
inline void HashValue(Kernel::Hasher&, const ParticleStore&) {}
inline void HashValue(Kernel::Hasher&, const TrailStore&) {}

// What the render World's effects are doing, for the program (in the Product's buffer, as MeshRenderStatus): told,
// never prescribed. Written by the last frame's QueueEffects.
class EffectRenderStatus final {
public:
    // The particles alive after the last frame's step, over every emitter.
    [[nodiscard]] std::uint64_t ParticlesAlive() const noexcept { return alive_.load(std::memory_order_relaxed); }
    void SetParticlesAlive(const std::uint64_t alive) noexcept { alive_.store(alive, std::memory_order_relaxed); }
    // The points the trails keep after the last frame's step, over every trail.
    [[nodiscard]] std::uint64_t TrailPoints() const noexcept { return trailPoints_.load(std::memory_order_relaxed); }
    void SetTrailPoints(const std::uint64_t points) noexcept { trailPoints_.store(points, std::memory_order_relaxed); }
    // What the last extract's effect materials (the emitters' and the trails') got wrong in their data (as
    // MeshRenderStatus::Materials).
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
    std::atomic<std::uint64_t> trailPoints_{0};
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
