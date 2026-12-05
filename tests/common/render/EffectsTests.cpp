// render's particle functions (render-effects declaration E.4.2 points 2 to 4, E.4.3 P1): an emitter's defaults, its
// slots' phases, a particle's step, an emitter's rounds and its instances, without a World. Tags "[fx-...]" are the
// mutants' expectations.
#include <doctest/doctest.h>

#include <cmath>
#include <cstdint>
#include <vector>

#include "engine/kernel/Hash.hpp"
#include "engine/math/linear/Matrix4.hpp"
#include "engine/render/Effects.hpp"
#include "engine/render/RenderCommands.hpp"

namespace M = GYO::Engine::Math;
namespace R = GYO::Engine::Render;

namespace {

bool Near(const float a, const float b, const float tolerance = 1e-4F) { return std::fabs(a - b) <= tolerance; }
bool Same(const M::Vec3 a, const M::Vec3 b) { return a.x == b.x && a.y == b.y && a.z == b.z; }
bool Same(const M::Vec2 a, const M::Vec2 b) { return a.x == b.x && a.y == b.y; }
bool Same(const M::Vec4 a, const M::Vec4 b) { return a.x == b.x && a.y == b.y && a.z == b.z && a.w == b.w; }
bool Near(const M::Vec3 a, const M::Vec3 b, const float tolerance = 1e-4F) {
    return Near(a.x, b.x, tolerance) && Near(a.y, b.y, tolerance) && Near(a.z, b.z, tolerance);
}
M::Vec3 Column(const M::Matrix4& m, const int c) { return M::Vec3{m.values[c * 4 + 0], m.values[c * 4 + 1], m.values[c * 4 + 2]}; }

std::size_t Alive(const R::EmitterParticles& particles) {
    std::size_t n = 0;
    for (const R::Particle& p : particles.slots) n += p.alive ? 1 : 0;
    return n;
}

void Run(R::EmitterParticles& particles, const R::ParticleEmitter& emitter, const int frames, const float dt, const std::uint64_t seed = 1) {
    for (int i = 0; i < frames; ++i) R::AdvanceParticles(particles, emitter, M::Matrix4{}, seed, dt);
}

} // namespace

TEST_CASE("render: a particle emitter's defaults are Godot's CPUParticles3D's, +Y up; it is not in the World summary") {
    const R::ParticleEmitter e;
    CHECK(e.emitting);
    CHECK(e.amount == 8);
    CHECK(e.lifetime == 1.0F);
    CHECK_FALSE(e.oneShot);
    CHECK(e.explosiveness == 0.0F);
    CHECK(e.lifetimeRandomness == 0.0F);
    CHECK(e.seed == 0);
    CHECK(std::holds_alternative<R::ParticlePoint>(e.shape));
    CHECK(Same(e.direction, M::Vec3{0.0F, 1.0F, 0.0F}));
    CHECK(Near(e.spread, 0.7853982F));
    CHECK(e.speed == R::FloatRange{0.0F, 0.0F});
    CHECK(Same(e.gravity, M::Vec3{0.0F, -9.8F, 0.0F}));
    CHECK(e.size == R::FloatRange{1.0F, 1.0F});
    CHECK(e.sizeEnd == 1.0F);
    CHECK(e.facing == R::ParticleFacing::Camera);
    // An author's value, declared out of the summary (kernel DI-KS 27): no hash function, so no authority digest either.
    static_assert(GYO::Kernel::ExcludedFromSummary<R::ParticleEmitter> && !GYO::Kernel::Hashable<R::ParticleEmitter>);
}

TEST_CASE("render: a one-shot emitter lasts its lifetime x (2 - explosiveness); slot i is born at i / amount x (1 - explosiveness)") {
    R::ParticleEmitter e;
    e.lifetime = 2.0F;
    e.explosiveness = 0.0F;
    CHECK(R::OneShotDuration(e) == 4.0F);
    e.explosiveness = 0.5F;
    CHECK(R::OneShotDuration(e) == 3.0F);
    e.explosiveness = 1.0F;
    CHECK(R::OneShotDuration(e) == 2.0F);
    CHECK(R::SpawnPhase(0, 4, 0.0F) == 0.0F);
    CHECK(R::SpawnPhase(1, 4, 0.0F) == 0.25F);
    CHECK_MESSAGE(R::SpawnPhase(2, 4, 0.5F) == 0.25F, "[fx-phase-explosiveness] the phase is scaled by 1 - explosiveness");
    CHECK(R::SpawnPhase(3, 4, 1.0F) == 0.0F);
    CHECK(R::SpawnPhase(0, 0, 0.0F) == 0.0F);
}

TEST_CASE("render: a particle steps by constant acceleration; damping slows it, not below 0; its angle turns; it dies at its lifetime") {
    R::ParticleEmitter e;
    e.gravity = {0.0F, -10.0F, 0.0F};
    R::Particle p;
    p.alive = true;
    p.lifetime = 1.0F;
    p.velocity = {2.0F, 0.0F, 0.0F};
    p.angularVelocity = 3.0F;
    // One step of 0.5 s and five of 0.1 s land at the same place: the step is exact for constant acceleration.
    R::Particle once = p;
    R::StepParticle(once, e, 0.5F);
    R::Particle often = p;
    for (int i = 0; i < 5; ++i) R::StepParticle(often, e, 0.1F);
    CHECK(Near(once.position, M::Vec3{1.0F, -1.25F, 0.0F}));
    CHECK(Near(often.position, once.position));
    CHECK(Near(once.velocity, M::Vec3{2.0F, -5.0F, 0.0F}));
    CHECK(Near(once.angle, 1.5F));
    CHECK(once.alive);
    R::StepParticle(once, e, 0.5F);
    CHECK_MESSAGE(once.alive, "[fx-death-past] at its lifetime it still lives (its slot's next birth takes it then)");
    R::StepParticle(once, e, 0.1F);
    CHECK_FALSE(once.alive);

    R::ParticleEmitter still;
    still.gravity = {};
    R::Particle slow;
    slow.alive = true;
    slow.lifetime = 10.0F;
    slow.velocity = {0.0F, 0.0F, 4.0F};
    slow.damping = 2.0F;
    R::StepParticle(slow, still, 1.0F);
    CHECK(Near(slow.velocity, M::Vec3{0.0F, 0.0F, 2.0F}));
    R::StepParticle(slow, still, 5.0F);
    CHECK(Near(slow.velocity, M::Vec3{}));
}

TEST_CASE("render: a particle's size and colour go linearly from birth to sizeEnd and colorEnd over its life") {
    R::ParticleEmitter e;
    e.sizeEnd = 3.0F;
    e.color = {0, 100, 200, 255};
    e.colorEnd = {200, 100, 0, 55};
    R::Particle p;
    p.alive = true;
    p.lifetime = 2.0F;
    p.size = 2.0F;
    CHECK(R::ParticleSize(p, e) == 2.0F);
    CHECK(R::ParticleColor(p, e) == R::Color8{0, 100, 200, 255});
    p.age = 1.0F;
    CHECK(Near(R::ParticleSize(p, e), 4.0F));
    CHECK(R::ParticleColor(p, e) == R::Color8{100, 100, 100, 155});
    p.age = 2.0F;
    CHECK(Near(R::ParticleSize(p, e), 6.0F));
    CHECK(R::ParticleColor(p, e) == R::Color8{200, 100, 0, 55});
}

TEST_CASE("render: an emitter's slots are born over a lifetime; as many live as its amount; explosiveness 1 at once") {
    R::ParticleEmitter e;
    e.amount = 4;
    e.lifetime = 1.0F;
    e.gravity = {};
    R::EmitterParticles particles;
    // Births at 0, 0.25, 0.5, 0.75 of each second.
    Run(particles, e, 1, 0.1F);
    CHECK(Alive(particles) == 1);
    Run(particles, e, 2, 0.1F);
    CHECK(Alive(particles) == 2);
    Run(particles, e, 6, 0.1F);
    CHECK(Alive(particles) == 4);
    Run(particles, e, 30, 0.1F);
    CHECK(Alive(particles) == 4);

    R::ParticleEmitter burst = e;
    burst.explosiveness = 1.0F;
    R::EmitterParticles at;
    Run(at, burst, 1, 0.01F);
    CHECK(Alive(at) == 4);
}

TEST_CASE("render: a one-shot emitter runs its first round alone; not emitting, none is born and the living run out") {
    R::ParticleEmitter e;
    e.amount = 4;
    e.lifetime = 1.0F;
    e.oneShot = true;
    R::EmitterParticles particles;
    Run(particles, e, 9, 0.1F);
    CHECK(Alive(particles) == 4);
    Run(particles, e, 10, 0.1F);
    CHECK_MESSAGE(Alive(particles) == 0, "[fx-one-shot] a one-shot emitter's particles are gone after OneShotDuration");
    Run(particles, e, 30, 0.1F);
    CHECK(Alive(particles) == 0);

    R::ParticleEmitter on;
    on.amount = 4;
    R::EmitterParticles living;
    Run(living, on, 9, 0.1F);
    REQUIRE(Alive(living) == 4);
    R::ParticleEmitter off = on;
    off.emitting = false;
    Run(living, off, 3, 0.1F);
    CHECK(Alive(living) > 0);
    Run(living, off, 10, 0.1F);
    CHECK(Alive(living) == 0);
}

TEST_CASE("render: one long step and many short ones give the same particles: each born at its time, stepped from then") {
    // Steps exact in binary (1/8 s), births at 0, 0.25, 0.5, 0.75 of each second; gravity and speed, no damping.
    R::ParticleEmitter e;
    e.amount = 4;
    e.lifetime = 1.0F;
    e.speed = {2.0F, 2.0F};
    const auto near = [](const M::Vec3 a, const M::Vec3 b) {
        return std::fabs(a.x - b.x) <= 1e-4F && std::fabs(a.y - b.y) <= 1e-4F && std::fabs(a.z - b.z) <= 1e-4F;
    };
    const auto same = [&](const R::EmitterParticles& a, const R::EmitterParticles& b) {
        if (a.slots.size() != b.slots.size() || a.round != b.round) return false;
        for (std::size_t i = 0; i < a.slots.size(); ++i) {
            if (a.slots[i].alive != b.slots[i].alive || !near(a.slots[i].position, b.slots[i].position) ||
                std::fabs(a.slots[i].age - b.slots[i].age) > 1e-5F)
                return false;
        }
        return true;
    };
    R::EmitterParticles once;
    R::EmitterParticles eighths;
    Run(once, e, 1, 0.5F);
    Run(eighths, e, 4, 0.125F);
    CHECK_MESSAGE(same(once, eighths), "[fx-born-substep] a particle born within a step is stepped from its birth");
    // A step longer than a lifetime: each slot's last birth in it alone, aged from then.
    R::EmitterParticles long1;
    R::EmitterParticles long8;
    Run(long1, e, 1, 2.5F);
    Run(long8, e, 20, 0.125F);
    CHECK_MESSAGE(same(long1, long8), "[fx-born-long-step] a step past a lifetime leaves each slot's last birth, aged from then");
}

TEST_CASE("render: a step of 0 changes nothing; another amount starts the emitter again") {
    R::ParticleEmitter e;
    e.amount = 4;
    e.speed = {1.0F, 1.0F};
    R::EmitterParticles particles;
    Run(particles, e, 5, 0.1F);
    const R::EmitterParticles before = particles;
    Run(particles, e, 3, 0.0F);
    REQUIRE(particles.slots.size() == before.slots.size());
    for (std::size_t i = 0; i < particles.slots.size(); ++i) CHECK(Same(particles.slots[i].position, before.slots[i].position));
    CHECK(particles.time == before.time);
    R::ParticleEmitter more = e;
    more.amount = 6;
    Run(particles, more, 1, 0.01F);
    CHECK(particles.slots.size() == 6);
    CHECK(particles.round == 0);
    CHECK(Alive(particles) == 1);
}

TEST_CASE("render: the same seed gives the same particles; another seed, another round give others") {
    R::ParticleEmitter e;
    e.amount = 2;
    e.speed = {1.0F, 5.0F};
    e.spread = 1.0F;
    e.shape = R::ParticleSphere{2.0F};
    const R::Particle a = R::SpawnParticle(e, M::Matrix4{}, 7, 0, 1);
    const R::Particle same = R::SpawnParticle(e, M::Matrix4{}, 7, 0, 1);
    const R::Particle seed = R::SpawnParticle(e, M::Matrix4{}, 8, 0, 1);
    const R::Particle round = R::SpawnParticle(e, M::Matrix4{}, 7, 1, 1);
    const R::Particle slot = R::SpawnParticle(e, M::Matrix4{}, 7, 0, 0);
    CHECK(Same(a.position, same.position));
    CHECK(Same(a.velocity, same.velocity));
    CHECK_FALSE(Same(a.position, seed.position));
    CHECK_MESSAGE(!Same(a.position, round.position), "[fx-seed-round] each round's particle is another");
    CHECK_FALSE(Same(a.position, slot.position));
    CHECK(R::ParticleSeed(e, 42) == 42);
    R::ParticleEmitter seeded = e;
    seeded.seed = 5;
    CHECK(R::ParticleSeed(seeded, 42) == 5);
}

TEST_CASE("render: a particle is born in its shape under the emitter's world, along its direction within its spread, at its speed") {
    R::ParticleEmitter e;
    e.speed = {3.0F, 3.0F};
    e.spread = 0.0F;
    e.direction = {0.0F, 0.0F, 1.0F};
    M::Matrix4 world{};
    world.values[12] = 10.0F;
    // The emitter turned a quarter round Y: its +Z is the world's +X.
    world.values[0] = 0.0F;
    world.values[2] = -1.0F;
    world.values[8] = 1.0F;
    world.values[10] = 0.0F;
    const R::Particle p = R::SpawnParticle(e, world, 3, 0, 0);
    CHECK(Near(p.position, M::Vec3{10.0F, 0.0F, 0.0F}));
    CHECK(Near(p.velocity, M::Vec3{3.0F, 0.0F, 0.0F}));
    R::ParticleEmitter wide = e;
    wide.spread = 0.5F;
    wide.shape = R::ParticleBox{{1.0F, 2.0F, 3.0F}};
    for (std::uint32_t slot = 0; slot < 50; ++slot) {
        const R::Particle q = R::SpawnParticle(wide, M::Matrix4{}, 9, 0, slot);
        CHECK(Near(M::Length(q.velocity), 3.0F));
        CHECK(M::Dot(M::Normalize(q.velocity), M::Vec3{0.0F, 0.0F, 1.0F}) >= std::cos(0.5F * std::sqrt(2.0F)) - 1e-4F);
        CHECK(std::fabs(q.position.x) <= 1.0F);
        CHECK(std::fabs(q.position.y) <= 2.0F);
        CHECK(std::fabs(q.position.z) <= 3.0F);
    }
}

TEST_CASE("render: a particle's instance: its position the fourth column; Camera facing its angle's turn times its size; Velocity facing along its velocity, stretched") {
    R::ParticleEmitter e;
    R::Particle p;
    p.alive = true;
    p.lifetime = 1.0F;
    p.position = {1.0F, 2.0F, 3.0F};
    p.size = 2.0F;
    p.angle = 0.5F;
    p.velocity = {0.0F, 0.0F, 4.0F};
    e.color = {10, 20, 30, 40};
    const R::Instance3D camera = R::ParticleInstance(p, e);
    CHECK(Near(Column(camera.world, 3), p.position));
    CHECK(camera.world.values[15] == 1.0F);
    CHECK(Near(Column(camera.world, 0), M::Vec3{2.0F * std::cos(0.5F), 2.0F * std::sin(0.5F), 0.0F}));
    CHECK(Near(Column(camera.world, 1), M::Vec3{-2.0F * std::sin(0.5F), 2.0F * std::cos(0.5F), 0.0F}));
    CHECK(Near(Column(camera.world, 2), M::Vec3{0.0F, 0.0F, 2.0F}));
    CHECK(camera.color == R::Color8{10, 20, 30, 40});
    CHECK(camera.flags == 0);
    e.facing = R::ParticleFacing::Velocity;
    e.velocityStretch = 0.25F;
    const R::Instance3D velocity = R::ParticleInstance(p, e);
    CHECK(Near(Column(velocity.world, 3), p.position));
    CHECK_MESSAGE(Near(Column(velocity.world, 1), M::Vec3{0.0F, 0.0F, 4.0F}), "[fx-velocity-column] y along the velocity, size x (1 + speed x stretch)");
    CHECK(Near(M::Length(Column(velocity.world, 0)), 2.0F));
}

TEST_CASE("render: an emitter's instances are its living particles in slot order, in a sphere round them; far to near from a camera") {
    R::ParticleEmitter e;
    R::EmitterParticles particles;
    particles.slots.resize(3);
    particles.slots[0].alive = true;
    particles.slots[0].lifetime = 1.0F;
    particles.slots[0].position = {0.0F, 0.0F, 1.0F};
    particles.slots[2].alive = true;
    particles.slots[2].lifetime = 1.0F;
    particles.slots[2].position = {2.0F, 0.0F, 5.0F};
    const R::EmitterInstances out = R::ParticleInstances(particles, e);
    REQUIRE(out.instances.size() == 2);
    CHECK(Near(Column(out.instances[0].world, 3), M::Vec3{0.0F, 0.0F, 1.0F}));
    CHECK(Near(out.centre, M::Vec3{1.0F, 0.0F, 3.0F}));
    CHECK(Near(out.radius, std::sqrt(20.0F) * 0.5F + 1.0F));
    std::vector<R::Instance3D> sorted = out.instances;
    // View space z of the identity view: the world's z; far (5) first.
    R::SortFarToNear(sorted, M::Matrix4{});
    CHECK(Near(Column(sorted[0].world, 3), M::Vec3{2.0F, 0.0F, 5.0F}));
    CHECK(R::ParticleInstances(R::EmitterParticles{}, e).instances.empty());
}

TEST_CASE("render: the particle quad is the XY plane, centred, 1 across, its normal along -Z, uv (0, 0) top left; two triangles") {
    const std::vector<R::Vertex3D> v = R::ParticleQuadVertices();
    const std::vector<std::uint32_t> i = R::ParticleQuadIndices();
    REQUIRE(v.size() == 4);
    REQUIRE(i.size() == 6);
    CHECK(Same(v[0].position, M::Vec3{-0.5F, 0.5F, 0.0F}));
    CHECK(Same(v[0].uv, M::Vec2{0.0F, 0.0F}));
    CHECK(Same(v[2].position, M::Vec3{0.5F, -0.5F, 0.0F}));
    CHECK(Same(v[2].uv, M::Vec2{1.0F, 1.0F}));
    for (const R::Vertex3D& vertex : v) CHECK(Same(vertex.normal, M::Vec3{0.0F, 0.0F, -1.0F}));
    for (const R::Vertex3D& vertex : v) CHECK(Same(vertex.tangent, M::Vec4{1.0F, 0.0F, 0.0F, 1.0F}));
}
