#pragma once

// Effects the render World draws (docs/architecture/target/v2/render-effects-declaration.zh-Hant.md, E.2 and E.4): the
// source World holds an emitter's values only; its particles live in the render World (effect_render), keyed by the
// source entity, never written back and never hashed (RP-2). Everything here runs without a World.
//
// A particle emitter is a subset of Godot's CPUParticles3D (scene/3d/cpu_particles_3d.h:40-160): its names and
// defaults, gyo2's axes (+Y up, left-handed). Its particles are slots (cpu_particles_3d.cpp:759-800): the emitter's time
// runs round [0, lifetime), slot i is born again at the phase i / amount x (1 - explosiveness), a one-shot emitter runs
// the first round alone.
//
// A trail follows an entity (Unity's TrailRenderer, a subset; E.5): points recorded along its way, each aging, drawn as
// a band. Its centre line is made here once a frame; the band is turned to each camera in the vertex stage
// (ShaderAbi.hpp's trail vertex shader).

#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <variant>
#include <vector>

#include "engine/math/linear/Matrix4.hpp"
#include "engine/math/linear/Vec3.hpp"
#include "engine/asset/Handle.hpp"
#include "engine/math/scalar/Constants.hpp"
#include "engine/render/Drawables.hpp"
#include "engine/render/RenderCommands.hpp"

namespace GYO::Engine::Render {

// On an entity with a ParticleEmitter or a Trail: the material its effects are drawn with (bevy_hanabi's EffectMaterial,
// src/lib.rs:733-741: an effect's own component on the effect's entity), apart from the MeshMaterial3d its Mesh3d is
// drawn with, so one entity may carry a mesh and an effect each in its own material. As MeshMaterial3d: a material
// file's asset when file names one (drawn once it is loaded), else the value the author holds. Neither: the built-in
// unlit one, white, straight alpha.
struct EffectMaterial3d final {
    static constexpr bool kInSummary = false;
    std::shared_ptr<const Material3d> material{};
    Asset::Handle<Material3d> file{};
};

// A value picked between min and max for each particle (Godot's parameter min and max).
struct FloatRange final {
    float min = 0.0F;
    float max = 0.0F;

    friend bool operator==(const FloatRange&, const FloatRange&) = default;
};

// Where an emitter's particles are born, in its local space (under its GlobalTransform): at its origin, in a sphere,
// or in a box (Godot's EMISSION_SHAPE_POINT, _SPHERE, _BOX and their defaults).
struct ParticlePoint final {
    friend bool operator==(const ParticlePoint&, const ParticlePoint&) = default;
};
struct ParticleSphere final {
    float radius = 1.0F;

    friend bool operator==(const ParticleSphere&, const ParticleSphere&) = default;
};
struct ParticleBox final {
    Math::Vec3 halfExtents{1.0F, 1.0F, 1.0F};
};
using ParticleShape = std::variant<ParticlePoint, ParticleSphere, ParticleBox>;

// How a particle's quad turns: to the camera (Godot's BILLBOARD_PARTICLES), or its Y axis along its velocity and turned
// round it to the camera (Godot's PARTICLE_FLAG_ALIGN_Y_TO_VELOCITY with a billboard). The vertex stage turns it, for
// each camera (ShaderAbi.hpp's particle vertex shaders).
enum class ParticleFacing : std::uint8_t {
    Camera = 1,
    Velocity,
};

// A source entity's particle emitter (Godot's CPUParticles3D, its defaults): what effect_render simulates in the render
// World. Its material is its entity's EffectMaterial3d (none: the built-in unlit one, straight alpha); each particle is
// an instance of one draw, its colour the instance's.
struct ParticleEmitter final {
    // Not in the World summary: an author's value, not part of the simulation's state.
    static constexpr bool kInSummary = false;

    // false: no particle is born; the living ones run their course.
    bool emitting = true;
    // The slots: how many particles live at most. Another amount starts the emitter again.
    std::uint32_t amount = 8;
    // Seconds a particle lives (a round of the emitter's time).
    float lifetime = 1.0F;
    // The first round alone (OneShotDuration says when the last particle is gone).
    bool oneShot = false;
    // 0: the slots are born evenly over a lifetime; 1: all at once.
    float explosiveness = 0.0F;
    // A particle's lifetime is lifetime x (1 - random x lifetimeRandomness).
    float lifetimeRandomness = 0.0F;
    // The particles' random numbers' seed; 0: the source entity's id.
    std::uint64_t seed = 0;
    ParticleShape shape = ParticlePoint{};
    // The direction a particle sets off in (the emitter's local axes), spread by up to spread radians round it.
    Math::Vec3 direction{0.0F, 1.0F, 0.0F};
    float spread = Math::Pi / 4.0F;
    // Metres a second it sets off at.
    FloatRange speed;
    // Metres a second a second, in the world.
    Math::Vec3 gravity{0.0F, -9.8F, 0.0F};
    // Metres a second its speed loses each second (not below 0).
    FloatRange damping;
    // Radians its quad is turned by round the facing axis, and radians a second it turns. Positive turns as
    // Math::MakeRotationZ does round the camera's forward axis: counter-clockwise on the picture (x right, y up). Godot's
    // positive angle turns the other way (scene/resources/material.cpp:1297-1300): a value taken from Godot turns back.
    FloatRange angle;
    FloatRange angularVelocity;
    // Metres across its quad, and the factor it ends its life at (linearly between).
    FloatRange size{1.0F, 1.0F};
    float sizeEnd = 1.0F;
    // Its colour at birth and at the end of its life, linearly between on the bytes (Godot's default in sRGB).
    Color8 color{255, 255, 255, 255};
    Color8 colorEnd{255, 255, 255, 255};
    ParticleFacing facing = ParticleFacing::Camera;
    // Velocity facing: the quad's length is its size x (1 + speed x velocityStretch).
    float velocityStretch = 0.0F;
};

// One slot's particle, in the world (Godot's local_coords false: moving the emitter does not carry it).
struct Particle final {
    bool alive = false;
    Math::Vec3 position{};
    Math::Vec3 velocity{};
    // Seconds since it was born, and seconds it lives.
    float age = 0.0F;
    float lifetime = 0.0F;
    float angle = 0.0F;
    float angularVelocity = 0.0F;
    // Its size at birth, and its speed's loss a second.
    float size = 1.0F;
    float damping = 0.0F;
};

// One emitter's particles: its time in the round, its rounds so far, and a particle per slot.
struct EmitterParticles final {
    float time = 0.0F;
    std::uint64_t round = 0;
    std::vector<Particle> slots;
};

// Seconds from a one-shot emitter's start by which its last particle is gone, at most: the last is born before
// lifetime x (1 - explosiveness) and lives lifetime at most (less with lifetimeRandomness). A game removes its entity
// then (the render World writes nothing back, so there is no "finished" signal as Godot's).
[[nodiscard]] float OneShotDuration(const ParticleEmitter& emitter) noexcept;

// The fraction of a lifetime into a round at which slot i of amount is born: i / amount x (1 - explosiveness).
[[nodiscard]] float SpawnPhase(std::uint32_t slot, std::uint32_t amount, float explosiveness) noexcept;

// The seed of an emitter's random numbers: its seed, else the source entity's id.
[[nodiscard]] std::uint64_t ParticleSeed(const ParticleEmitter& emitter, std::uint64_t entity) noexcept;

// A slot's particle born in round round (its random numbers from seed, round and slot alone): at a point of the
// emitter's shape under its world, setting off along its direction spread round it (Godot's way,
// cpu_particles_3d.cpp:888-910) at a speed of its range, its angle, angular velocity, size, damping and lifetime picked
// from their ranges.
[[nodiscard]] Particle SpawnParticle(const ParticleEmitter& emitter, const Math::Matrix4& emitterWorld, std::uint64_t seed,
                                     std::uint64_t round, std::uint32_t slot);

// A particle dt seconds on: gravity at a constant acceleration within the step (position by v dt + g dt^2 / 2, exact
// for any step), then its speed less damping x dt (not below 0), its angle by its angular velocity, its age by dt; dead
// once its age is past its lifetime.
void StepParticle(Particle& particle, const ParticleEmitter& emitter, float dt) noexcept;

// An emitter's particles dt seconds on (Godot's _particles_process): the living ones stepped; each slot whose birth
// falls in [time, time + dt) of the round is born there (if the emitter is emitting, and in the first round alone for a
// one-shot one) and stepped from then; another amount than its slots starts it again. dt 0 (paused) changes nothing.
void AdvanceParticles(EmitterParticles& particles, const ParticleEmitter& emitter, const Math::Matrix4& emitterWorld, std::uint64_t seed,
                      float dt);

// A particle's size and colour this moment: by its age over its lifetime, from its size at birth to that x sizeEnd,
// from color to colorEnd on the bytes.
[[nodiscard]] float ParticleSize(const Particle& particle, const ParticleEmitter& emitter) noexcept;
[[nodiscard]] Color8 ParticleColor(const Particle& particle, const ParticleEmitter& emitter) noexcept;

// A living particle's instance (ShaderAbi.hpp's particle vertex shaders read it): its world's fourth column its
// position; Camera facing: its 3x3 its angle's turn round Z times its size (in the camera's axes); Velocity facing: its
// second column along its velocity, its size x (1 + speed x velocityStretch) long, its first and third columns its size
// across. Its colour this moment.
[[nodiscard]] Instance3D ParticleInstance(const Particle& particle, const ParticleEmitter& emitter) noexcept;

// The living particles' instances, slot by slot, and the sphere round them (the box round their positions, its
// centre, and half its diagonal plus the largest of their quads' columns). Nothing alive: no instance, radius 0.
struct EmitterInstances final {
    std::vector<Instance3D> instances;
    Math::Vec3 centre{};
    float radius = 0.0F;
};
[[nodiscard]] EmitterInstances ParticleInstances(const EmitterParticles& particles, const ParticleEmitter& emitter);

// Instances far to near from one camera (view space z of their positions, larger first; ties keep their order): the
// order straight-alpha particles are drawn in (Godot's DRAW_ORDER_VIEW_DEPTH, for each camera).
void SortFarToNear(std::span<Instance3D> instances, const Math::Matrix4& viewFromWorld);

// The quad each particle is drawn as: the XY plane, centred, 1 across, its normal along -Z, uv (0, 0) at its top left,
// with tangents; two triangles.
[[nodiscard]] std::vector<Vertex3D> ParticleQuadVertices();
[[nodiscard]] std::vector<std::uint32_t> ParticleQuadIndices();

// A source entity's trail (a subset of Unity's TrailRenderer: its minVertexDistance's default is Unity's, the lifetime
// and width are gyo2's): what effect_render records in the render World from the entity's GlobalTransform. Its
// material is its entity's EffectMaterial3d (none: the built-in unlit one, straight alpha); the band is one draw of one
// instance, the instance's colour its colour. Along the band the colour changes by the material's texture at u (0 at
// the head, 1 at the tail): the vertices carry no colour.
struct Trail final {
    // Not in the World summary: an author's value, not part of the simulation's state.
    static constexpr bool kInSummary = false;

    // false: no point is recorded, the band does not reach the entity and its line ends at the newest point; the points
    // recorded run their course. Turned on again, the trail starts a new line where the entity is, not joined to the
    // old one: an author turns it off for a frame the render World sees before a teleport or a respawn, so no long line
    // is drawn.
    bool emitting = true;
    // Seconds a point lives.
    float lifetime = 0.5F;
    // Metres the entity moves from the newest point before another is recorded.
    float minVertexDistance = 0.1F;
    // Metres across the band at the head, and at a point's lifetime's end (linearly between); none: width.
    float width = 0.1F;
    std::optional<float> widthEnd;
    Color8 color{255, 255, 255, 255};
};

// A point of a trail, in the world, and seconds since it was recorded; ends: the last point of a line (the trail was
// turned off after it), no segment to a newer point.
struct TrailPoint final {
    Math::Vec3 position{};
    float age = 0.0F;
    bool ends = false;
};

// A trail's points (oldest first) dt seconds on, the entity at position. Not emitting: the newest point ends its line
// (at any dt). Then, dt above 0: each point dt older and those past the lifetime dropped; emitting, one recorded at
// position (age 0) when there is none, the newest ends a line, or the newest is minVertexDistance away or more.
void AdvanceTrail(std::vector<TrailPoint>& points, const Trail& trail, Math::Vec3 position, float dt);

// The line a trail is drawn along, head first: while emitting, the entity's position this frame (age 0; the band never
// lags behind it) unless the newest point is there or ends a line; then the points, newest first.
[[nodiscard]] std::vector<TrailPoint> TrailLine(std::span<const TrailPoint> points, const Trail& trail, Math::Vec3 position);

// The band's half width at an age: from width / 2 at 0 to widthEnd / 2 at the lifetime, linearly.
[[nodiscard]] float TrailHalfWidth(float age, const Trail& trail) noexcept;

// A trail's line (head first) as the vertices the trail vertex stage turns to each camera (ShaderAbi::TrailVertex):
// two a point, both at the point; its direction there (head to tail: the mean of its segments' directions, one
// segment's at an end; a point with none, the nearest direction along its line) and its half width; u its age /
// lifetime. Two triangles a segment, none from a point that ends a line to the newer one; counter-clockwise on the
// screen (the front) as the vertex stage turns them. The sphere round it: the box round the points, its centre, and
// half its diagonal plus the largest half width. No segment: no indices.
struct TrailMesh final {
    std::vector<Vertex3D> vertices;
    std::vector<std::uint32_t> indices;
    Math::Vec3 centre{};
    float radius = 0.0F;
};
[[nodiscard]] TrailMesh TrailVertices(std::span<const TrailPoint> line, const Trail& trail);

} // namespace GYO::Engine::Render
