// Ported from Godot (scene/3d/cpu_particles_3d.cpp; 94fc09c62), modified. MIT License: licenses/Godot-LICENSE.txt. Only
// the emission shapes and the spread are.
#include "engine/render/Effects.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <span>
#include <vector>

#include "engine/render/ShaderAbi.hpp"

namespace GYO::Engine::Render {

namespace {

// SplitMix64's finaliser (Steele, Lea and Flood 2014): a well-mixed 64-bit value of any 64-bit input.
std::uint64_t Mix(std::uint64_t x) noexcept {
    x += 0x9E3779B97F4A7C15ULL;
    x = (x ^ (x >> 30U)) * 0xBF58476D1CE4E5B9ULL;
    x = (x ^ (x >> 27U)) * 0x94D049BB133111EBULL;
    return x ^ (x >> 31U);
}

// A slot's random numbers in one round, each in [0, 1) (Godot seeds an RNG per particle the same way: its seed, slot and
// round, cpu_particles_3d.cpp:870-871).
class SlotRandom final {
public:
    SlotRandom(const std::uint64_t seed, const std::uint64_t round, const std::uint32_t slot) noexcept
        : state_(Mix(Mix(Mix(seed) + round) + slot)) {}
    float Next() noexcept {
        state_ = Mix(state_);
        return static_cast<float>(state_ >> 40U) * (1.0F / 16777216.0F);
    }
    float In(const FloatRange range) noexcept { return range.min + (range.max - range.min) * Next(); }

private:
    std::uint64_t state_;
};

Math::Vec3 PointOf(const ParticleShape& shape, SlotRandom& random) noexcept {
    if (const auto* sphere = std::get_if<ParticleSphere>(&shape)) {
        // Godot's EMISSION_SHAPE_SPHERE (cpu_particles_3d.cpp:927-932): a point of the sphere's surface, then a fraction
        // of the way out to it.
        const float s = 2.0F * random.Next() - 1.0F;
        const float t = Math::TwoPi * random.Next();
        const float x = random.Next();
        const float ring = sphere->radius * std::sqrt(std::max(0.0F, 1.0F - s * s));
        return Math::Vec3{ring * std::cos(t), ring * std::sin(t), sphere->radius * s} * x;
    }
    if (const auto* box = std::get_if<ParticleBox>(&shape)) {
        const float x = 2.0F * random.Next() - 1.0F;
        const float y = 2.0F * random.Next() - 1.0F;
        const float z = 2.0F * random.Next() - 1.0F;
        return Math::Vec3{x * box->halfExtents.x, y * box->halfExtents.y, z * box->halfExtents.z};
    }
    return Math::Vec3{};
}

// Godot's 3D spread (cpu_particles_3d.cpp:888-909, flatness 0): two angles up to spread each way, the spread direction
// they make turned onto direction.
Math::Vec3 SpreadDirection(const Math::Vec3 direction, const float spread, SlotRandom& random) noexcept {
    const float a1 = (random.Next() * 2.0F - 1.0F) * spread;
    const float a2 = (random.Next() * 2.0F - 1.0F) * spread;
    const Math::Vec3 local{std::sin(a1) * std::cos(a2), std::sin(a2), std::cos(a1) * std::cos(a2)};
    const Math::Vec3 forward = Math::LengthSquared(direction) > 0.0F ? Math::Normalize(direction) : Math::Vec3{0.0F, 0.0F, 1.0F};
    Math::Vec3 binormal = Math::Cross(Math::Vec3{0.0F, 1.0F, 0.0F}, forward);
    if (Math::LengthSquared(binormal) < 1e-8F) binormal = Math::Vec3{0.0F, 0.0F, 1.0F};
    binormal = Math::Normalize(binormal);
    const Math::Vec3 normal = Math::Cross(binormal, forward);
    return binormal * local.x + normal * local.y + forward * local.z;
}

float AgeFraction(const Particle& particle) noexcept {
    if (!(particle.lifetime > 0.0F)) return 1.0F;
    return std::clamp(particle.age / particle.lifetime, 0.0F, 1.0F);
}

std::uint8_t LerpByte(const std::uint8_t a, const std::uint8_t b, const float t) noexcept {
    const float value = static_cast<float>(a) + (static_cast<float>(b) - static_cast<float>(a)) * t;
    return static_cast<std::uint8_t>(std::lround(std::clamp(value, 0.0F, 255.0F)));
}

// A trail point's age over the lifetime, in [0, 1] (0 for no lifetime).
float TrailFraction(const float age, const Trail& trail) noexcept {
    return trail.lifetime > 0.0F ? std::clamp(age / trail.lifetime, 0.0F, 1.0F) : 0.0F;
}

void SetColumn(Math::Matrix4& m, const std::size_t column, const Math::Vec3 v, const float w) noexcept {
    m.values[column * 4 + 0] = v.x;
    m.values[column * 4 + 1] = v.y;
    m.values[column * 4 + 2] = v.z;
    m.values[column * 4 + 3] = w;
}

Math::Vec3 ColumnOf(const Math::Matrix4& m, const std::size_t column) noexcept {
    return Math::Vec3{m.values[column * 4 + 0], m.values[column * 4 + 1], m.values[column * 4 + 2]};
}

} // namespace

float OneShotDuration(const ParticleEmitter& emitter) noexcept { return emitter.lifetime * (2.0F - emitter.explosiveness); }

float SpawnPhase(const std::uint32_t slot, const std::uint32_t amount, const float explosiveness) noexcept {
    if (amount == 0) return 0.0F;
    return static_cast<float>(slot) / static_cast<float>(amount) * (1.0F - explosiveness);
}

std::uint64_t ParticleSeed(const ParticleEmitter& emitter, const std::uint64_t entity) noexcept {
    return emitter.seed != 0 ? emitter.seed : entity;
}

Particle SpawnParticle(const ParticleEmitter& emitter, const Math::Matrix4& emitterWorld, const std::uint64_t seed, const std::uint64_t round,
                       const std::uint32_t slot) {
    SlotRandom random(seed, round, slot);
    Particle p;
    p.position = Math::TransformPoint(emitterWorld, PointOf(emitter.shape, random));
    const Math::Vec3 local = SpreadDirection(emitter.direction, emitter.spread, random);
    p.velocity = Math::NormalizeOrZero(Math::TransformVector(emitterWorld, local)) * random.In(emitter.speed);
    p.angle = random.In(emitter.angle);
    p.angularVelocity = random.In(emitter.angularVelocity);
    p.size = random.In(emitter.size);
    p.damping = random.In(emitter.damping);
    p.lifetime = emitter.lifetime * (1.0F - random.Next() * emitter.lifetimeRandomness);
    p.alive = p.lifetime > 0.0F;
    return p;
}

void StepParticle(Particle& particle, const ParticleEmitter& emitter, const float dt) noexcept {
    if (!particle.alive) return;
    particle.position = particle.position + particle.velocity * dt + emitter.gravity * (0.5F * dt * dt);
    particle.velocity = particle.velocity + emitter.gravity * dt;
    if (particle.damping > 0.0F) {
        const float speed = Math::Length(particle.velocity);
        const float slower = std::max(0.0F, speed - particle.damping * dt);
        particle.velocity = speed > 0.0F ? particle.velocity * (slower / speed) : particle.velocity;
    }
    particle.angle += particle.angularVelocity * dt;
    particle.age += dt;
    // Past its lifetime, not at it (Godot's p.time > p.lifetime, cpu_particles_3d.cpp:1020): a slot whose next birth is
    // the instant its particle's life ends is never seen empty.
    if (particle.age > particle.lifetime) particle.alive = false;
}

void AdvanceParticles(EmitterParticles& particles, const ParticleEmitter& emitter, const Math::Matrix4& emitterWorld, const std::uint64_t seed,
                      const float dt) {
    if (particles.slots.size() != emitter.amount) {
        particles = EmitterParticles{};
        particles.slots.resize(emitter.amount);
    }
    const float lifetime = emitter.lifetime;
    if (!(dt > 0.0F) || !(lifetime > 0.0F)) return;
    // This step covers [start, end) of the emitter's time, counted from the start of its round.
    const std::uint64_t round = particles.round;
    const float start = particles.time;
    const float end = start + dt;
    for (std::uint32_t i = 0; i < emitter.amount; ++i) {
        Particle& p = particles.slots[i];
        StepParticle(p, emitter, dt);
        if (!emitter.emitting) continue;
        // The slot's last birth in [start, end): at birth + k lifetimes of this round's start (a step longer than a
        // lifetime leaves the last one alone); a one-shot emitter's first round alone.
        const float birth = SpawnPhase(i, emitter.amount, emitter.explosiveness) * lifetime;
        auto k = static_cast<std::int64_t>(std::ceil((end - birth) / lifetime)) - 1;
        if (emitter.oneShot) {
            if (round != 0) continue;
            k = 0;
        }
        const float at = birth + static_cast<float>(k) * lifetime;
        if (k < 0 || at < start || at >= end) continue;
        p = SpawnParticle(emitter, emitterWorld, seed, round + static_cast<std::uint64_t>(k), i);
        StepParticle(p, emitter, end - at);
    }
    const float rounds = std::floor(end / lifetime);
    particles.round = round + static_cast<std::uint64_t>(rounds);
    particles.time = end - rounds * lifetime;
}

float ParticleSize(const Particle& particle, const ParticleEmitter& emitter) noexcept {
    return particle.size * (1.0F + (emitter.sizeEnd - 1.0F) * AgeFraction(particle));
}

Color8 ParticleColor(const Particle& particle, const ParticleEmitter& emitter) noexcept {
    const float t = AgeFraction(particle);
    const Color8 a = emitter.color;
    const Color8 b = emitter.colorEnd;
    return Color8{LerpByte(a.r, b.r, t), LerpByte(a.g, b.g, t), LerpByte(a.b, b.b, t), LerpByte(a.a, b.a, t)};
}

Instance3D ParticleInstance(const Particle& particle, const ParticleEmitter& emitter) noexcept {
    const float size = ParticleSize(particle, emitter);
    Math::Matrix4 world = Math::Zero();
    if (emitter.facing == ParticleFacing::Velocity) {
        const float speed = Math::Length(particle.velocity);
        const Math::Vec3 along = speed > 0.0F ? particle.velocity / speed : Math::Vec3{};
        SetColumn(world, 0, Math::Vec3{size, 0.0F, 0.0F}, 0.0F);
        SetColumn(world, 1, along * (size * (1.0F + speed * emitter.velocityStretch)), 0.0F);
        SetColumn(world, 2, Math::Vec3{0.0F, 0.0F, size}, 0.0F);
    } else {
        const float c = std::cos(particle.angle) * size;
        const float s = std::sin(particle.angle) * size;
        SetColumn(world, 0, Math::Vec3{c, s, 0.0F}, 0.0F);
        SetColumn(world, 1, Math::Vec3{-s, c, 0.0F}, 0.0F);
        SetColumn(world, 2, Math::Vec3{0.0F, 0.0F, size}, 0.0F);
    }
    SetColumn(world, 3, particle.position, 1.0F);
    return Instance3D{world, ParticleColor(particle, emitter), 0};
}

EmitterInstances ParticleInstances(const EmitterParticles& particles, const ParticleEmitter& emitter) {
    EmitterInstances out;
    Math::Vec3 low{};
    Math::Vec3 high{};
    float reach = 0.0F;
    for (const Particle& p : particles.slots) {
        if (!p.alive) continue;
        const Instance3D instance = ParticleInstance(p, emitter);
        low = out.instances.empty() ? p.position : Math::Min(low, p.position);
        high = out.instances.empty() ? p.position : Math::Max(high, p.position);
        for (std::size_t c = 0; c < 3; ++c) reach = std::max(reach, Math::Length(ColumnOf(instance.world, c)));
        out.instances.push_back(instance);
    }
    if (out.instances.empty()) return out;
    out.centre = (low + high) * 0.5F;
    out.radius = Math::Length(high - low) * 0.5F + reach;
    return out;
}

void SortFarToNear(const std::span<Instance3D> instances, const Math::Matrix4& viewFromWorld) {
    const auto depth = [&viewFromWorld](const Instance3D& instance) { return Math::TransformPoint(viewFromWorld, ColumnOf(instance.world, 3)).z; };
    std::stable_sort(instances.begin(), instances.end(), [&](const Instance3D& a, const Instance3D& b) { return depth(a) > depth(b); });
}

std::vector<Vertex3D> ParticleQuadVertices() {
    const Math::Vec3 normal{0.0F, 0.0F, -1.0F};
    const Math::Vec4 tangent{1.0F, 0.0F, 0.0F, 1.0F};
    return {
        Vertex3D{{-0.5F, 0.5F, 0.0F}, normal, {0.0F, 0.0F}, tangent},
        Vertex3D{{0.5F, 0.5F, 0.0F}, normal, {1.0F, 0.0F}, tangent},
        Vertex3D{{0.5F, -0.5F, 0.0F}, normal, {1.0F, 1.0F}, tangent},
        Vertex3D{{-0.5F, -0.5F, 0.0F}, normal, {0.0F, 1.0F}, tangent},
    };
}

// Counter-clockwise on the screen seen from -Z (the front, as Bevy's; CullMode::Back keeps it).
std::vector<std::uint32_t> ParticleQuadIndices() { return {0, 3, 2, 0, 2, 1}; }

void AdvanceTrail(std::vector<TrailPoint>& points, const Trail& trail, const Math::Vec3 position, const float dt) {
    // Turned off, the line ends at the newest point (paused too: a teleport while paused draws no line either).
    if (!trail.emitting && !points.empty()) points.back().ends = true;
    if (!(dt > 0.0F)) return;
    for (TrailPoint& point : points) point.age += dt;
    std::erase_if(points, [&](const TrailPoint& point) { return point.age > trail.lifetime; });
    if (!trail.emitting) return;
    if (points.empty() || points.back().ends || Math::Distance(points.back().position, position) >= trail.minVertexDistance) {
        points.push_back(TrailPoint{position, 0.0F});
    }
}

std::vector<TrailPoint> TrailLine(const std::span<const TrailPoint> points, const Trail& trail, const Math::Vec3 position) {
    std::vector<TrailPoint> line;
    line.reserve(points.size() + 1);
    const bool joins = points.empty() || (!points.back().ends && Math::LengthSquared(points.back().position - position) > 0.0F);
    if (trail.emitting && joins) line.push_back(TrailPoint{position, 0.0F});
    line.insert(line.end(), points.rbegin(), points.rend());
    return line;
}

float TrailHalfWidth(const float age, const Trail& trail) noexcept {
    const float t = TrailFraction(age, trail);
    const float end = trail.widthEnd.value_or(trail.width);
    return (trail.width + (end - trail.width) * t) * 0.5F;
}

TrailMesh TrailVertices(const std::span<const TrailPoint> line, const Trail& trail) {
    TrailMesh mesh;
    if (line.size() < 2) return mesh;
    const std::size_t count = line.size();
    // Segment k joins line[k] to the older line[k + 1], unless that one ends its line (it was the newest when the trail
    // was turned off); its direction, head to tail (none for a segment of no length).
    std::vector<bool> joined(count - 1);
    std::vector<Math::Vec3> segments(count - 1);
    for (std::size_t k = 0; k + 1 < count; ++k) {
        joined[k] = !line[k + 1].ends;
        segments[k] = joined[k] ? Math::NormalizeOrZero(line[k + 1].position - line[k].position) : Math::Vec3{};
    }
    // A point's direction: the mean of its segments'; none (a fold back, points at one place), the nearest segment's
    // with a direction along its line (towards the tail first).
    const auto directionAt = [&](const std::size_t k) {
        const Math::Vec3 before = k > 0 && joined[k - 1] ? segments[k - 1] : Math::Vec3{};
        const Math::Vec3 after = k + 1 < count && joined[k] ? segments[k] : Math::Vec3{};
        const Math::Vec3 mean = Math::NormalizeOrZero(before + after);
        if (Math::LengthSquared(mean) > 0.0F) return mean;
        bool tailward = true;
        bool headward = true;
        for (std::size_t d = 0; tailward || headward; ++d) {
            if (tailward) {
                const std::size_t i = k + d;
                if (i + 1 >= count || !joined[i]) tailward = false;
                else if (Math::LengthSquared(segments[i]) > 0.0F) return segments[i];
            }
            if (headward) {
                if (k < d + 1 || !joined[k - d - 1]) headward = false;
                else if (Math::LengthSquared(segments[k - d - 1]) > 0.0F) return segments[k - d - 1];
            }
        }
        return Math::Vec3{};
    };
    mesh.vertices.reserve(count * 2);
    Math::Vec3 low = line[0].position;
    Math::Vec3 high = line[0].position;
    float reach = 0.0F;
    for (std::size_t k = 0; k < count; ++k) {
        const Math::Vec3 direction = directionAt(k);
        const float half = TrailHalfWidth(line[k].age, trail);
        const float u = TrailFraction(line[k].age, trail);
        mesh.vertices.push_back(ShaderAbi::TrailVertex(line[k].position, direction, half, u, 0));
        mesh.vertices.push_back(ShaderAbi::TrailVertex(line[k].position, direction, half, u, 1));
        low = Math::Min(low, line[k].position);
        high = Math::Max(high, line[k].position);
        reach = std::max(reach, half);
    }
    // The vertex stage puts side 0 at -side and side 1 at +side, side = direction x (camera - point): seen from the
    // camera, side is a quarter turn counter-clockwise from the direction, so (k, 0), (k + 1, 0), (k + 1, 1) go
    // counter-clockwise.
    for (std::uint32_t k = 0; k + 1 < count; ++k) {
        if (!joined[k]) continue;
        const std::uint32_t a = k * 2;
        for (const std::uint32_t i : {a, a + 2, a + 3, a, a + 3, a + 1}) mesh.indices.push_back(i);
    }
    mesh.centre = (low + high) * 0.5F;
    mesh.radius = Math::Length(high - low) * 0.5F + reach;
    return mesh;
}

} // namespace GYO::Engine::Render
