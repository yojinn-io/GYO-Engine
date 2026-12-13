// The Kernel's basics in one World, with no window (developer handbook, docs/handbook/04-examples.ja.md):
// Components, a Resource, a Message, Query terms (Read, Write, Without), Spawn, Commands, Despawn, Local and an
// order between Systems. Frame 0 is the World's generating frame, so the game's Systems wait for AfterGenerating();
// then one ball is spawned on each of the next three frames; each ball moves until it is tired, rests for a frame,
// and is despawned when its life runs out. Every frame prints one line with what the World holds.
//
//   gyo_example_ecs_basics   runs 8 frames; exit code 0 when 3 balls were spawned and 3 despawned, 1 otherwise
//
// What to read for (frame by frame in the output):
//   - a ball spawned in Update appears only after the next sync point (here the one that ends Update): Report (in
//     Last) sees it the same frame, MoveBalls (in Update) moves it from the next frame on;
//   - Commands' Insert of Tired is applied the same way, and Without<Tired> then stops MoveBalls from moving it: a
//     tired ball is printed twice at the same position;
//   - AgeBalls writes an Expired Message and RemoveExpired, ordered after it, reads it in the same frame.

#include "engine/base/Log.hpp"
#include "engine/kernel/Kernel.hpp"
#include "engine/orchestration/Orchestration.hpp"

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <utility>

namespace {

namespace K = GYO::Kernel;
namespace O = GYO::Engine::Orchestration;

// ---- Components: data on an entity. A HashValue next to each type lets World::Summary hash it.

struct Position {
    std::int32_t x = 0;
};
struct Velocity {
    std::int32_t dx = 0;
};
struct Lifetime {
    std::int32_t framesLeft = 0;
};
// A tag: no data, only whether an entity has it.
struct Tired {};

void HashValue(K::Hasher& h, const Position& v) { HashValue(h, v.x); }
void HashValue(K::Hasher& h, const Velocity& v) { HashValue(h, v.dx); }
void HashValue(K::Hasher& h, const Lifetime& v) { HashValue(h, v.framesLeft); }
void HashValue(K::Hasher&, const Tired&) {}

// ---- A Resource: one value per World.

struct Stats {
    std::int32_t spawned = 0;
    std::int32_t despawned = 0;
};
void HashValue(K::Hasher& h, const Stats& v) {
    HashValue(h, v.spawned);
    HashValue(h, v.despawned);
}

// ---- A Message: a record one System writes and others read later in order.

struct Expired {
    K::EntityId entity = 0;
};
void HashValue(K::Hasher& h, const Expired& v) { HashValue(h, v.entity); }

// ---- Labels: a type that names a System, so a misspelt order target does not compile. kName must be the name the
// System is registered under: an order to a name nobody registered makes no edge (FrozenRegistry::UnresolvedOrders).

struct SpawnBallSystem {
    static constexpr std::string_view kName = "ecs_basics.SpawnBall";
};
struct AgeBallsSystem {
    static constexpr std::string_view kName = "ecs_basics.AgeBalls";
};

constexpr std::int32_t kBalls = 3;
constexpr std::int32_t kLifetime = 4;

void Say(const std::string& text) { ::GYO::Engine::Base::Log(::GYO::Engine::Base::LogLevel::Info, "ecs_basics", text); }

// ---- Systems: plain functions; the parameters say what each one reads and writes.

// Spawns one ball per frame until kBalls were spawned. When to spawn is decided from Stats, a Resource in the World,
// not from a Local: a Local is outside the World (not hashed, not rolled back). The new entity exists only after the
// next sync point.
K::SystemResult SpawnBall(K::Spawn<K::Bundle<Position, Velocity, Lifetime>> spawn, K::ResMut<Stats> stats) {
    const std::int32_t index = stats.Read().spawned;
    if (index >= kBalls) return {};
    auto id = spawn.New(Position{0}, Velocity{index + 1}, Lifetime{kLifetime});
    if (!id) return GYO::Engine::Base::Err(std::move(id).error());
    ++stats->spawned;
    Say("  spawn ball " + std::to_string(*id) + " with velocity " + std::to_string(index + 1));
    return {};
}

// Moves every ball that is not tired. Write<Position> gives Mut<Position>; Read<Velocity> gives const Velocity&.
K::SystemResult MoveBalls(K::Query<K::Write<Position>, K::Read<Velocity>, K::Without<Tired>> balls) {
    balls.ForEach([](K::EntityId, K::Mut<Position> position, const Velocity& velocity) { position->x += velocity.dx; });
    return {};
}

// Counts each ball's life down. Two frames before the end it gets Tired (through Commands, applied at the sync
// point); at the end an Expired Message is written for RemoveExpired.
K::SystemResult AgeBalls(K::Query<K::Write<Lifetime>> balls, K::Commands commands, K::MessageWriter<Expired> expired) {
    balls.ForEach([&](K::EntityId id, K::Mut<Lifetime> life) {
        --life->framesLeft;
        if (life->framesLeft == 2) commands.Insert(id, Tired{});
        if (life->framesLeft == 0) expired.Send(Expired{id});
    });
    return {};
}

// Reads the Expired Messages written after its cursor (since it last read) and despawns those balls (applied at the
// next sync point).
K::SystemResult RemoveExpired(K::MessageReader<Expired> expired, K::Despawn despawn, K::ResMut<Stats> stats) {
    for (const Expired* message : expired.Read()) {
        despawn.Entity(message->entity);
        ++stats->despawned;
        Say("  despawn ball " + std::to_string(message->entity));
    }
    return {};
}

// One line per frame: every ball's position, whether it is tired, and the totals. Local<T> is this mount's own
// state, kept between frames outside the World: right for a diagnostic counter, wrong for simulation state.
K::SystemResult Report(K::Query<K::Read<Position>> balls, K::Query<K::With<Tired>> tired, K::Res<Stats> stats,
                       K::Local<std::int32_t> frame) {
    std::string line = "frame " + std::to_string((*frame)++) + ":";
    balls.ForEach([&](K::EntityId id, const Position& position) {
        line += " ball" + std::to_string(id) + "@" + std::to_string(position.x) + (tired.Contains(id) ? "(tired)" : "");
    });
    line += " | spawned " + std::to_string(stats->spawned) + ", despawned " + std::to_string(stats->despawned);
    Say(line);
    return {};
}

// A Mount puts a System into a stage of a schedule; Update and Last are stages of the default frame schedule Main.
K::Mount At(std::string_view stage) {
    K::Mount mount;
    mount.schedule = std::string(O::DefaultSchedules::frame);
    mount.stage = std::string(stage);
    return mount;
}

// The game's logic runs once the World has finished generating (handbook 02 §3.1; WorldGeneration.hpp).
K::Mount GameAt(std::string_view stage) {
    K::Mount mount = At(stage);
    mount.conditions = {O::AfterGenerating()};
    return mount;
}

K::SystemOptions System(std::string name, K::Mount mount) {
    K::SystemOptions options;
    options.name = std::move(name);
    options.mounts.push_back(std::move(mount));
    return options;
}

O::ProductDescription Describe() {
    O::WorldDescription world;
    world.name = "Main";
    world.build = [](O::WorldSetup& setup) {
        K::Registrar& r = setup.Registrar();
        r.Component<Position>({.name = "Position"});
        r.Component<Velocity>({.name = "Velocity"});
        r.Component<Lifetime>({.name = "Lifetime"});
        r.Component<Tired>({.name = "Tired"});
        r.Resource<Stats>({.name = "Stats"});
        r.Message<Expired>({.name = "Expired"});

        r.AddSystem<&SpawnBall>(System(std::string(SpawnBallSystem::kName), GameAt(O::DefaultSchedules::update)));
        r.AddSystem<&MoveBalls>(System("ecs_basics.MoveBalls", GameAt(O::DefaultSchedules::update)));
        r.AddSystem<&AgeBalls>(System(std::string(AgeBallsSystem::kName), GameAt(O::DefaultSchedules::update)));
        // RemoveExpired reads what AgeBalls wrote this frame, and writes Stats like SpawnBall: both orders are
        // stated, so the result does not hang on the order of registration.
        K::Mount afterAging = GameAt(O::DefaultSchedules::update);
        afterAging.after = {AgeBallsSystem{}, SpawnBallSystem{}};
        r.AddSystem<&RemoveExpired>(System("ecs_basics.RemoveExpired", std::move(afterAging)));
        r.AddSystem<&Report>(System("ecs_basics.Report", At(O::DefaultSchedules::last)));

        // The Resource's first value, put in when the World is made.
        setup.Prepare([](K::World& w) -> GYO::Engine::Base::Result<void, O::OrchestrationError> {
            w.SetResource(Stats{});
            return {};
        });
    };
    O::ProductDescription description;
    description.name = "ecs_basics";
    description.worlds.push_back(std::move(world));
    return description;
}

void LogError(const std::string& text) {
    ::GYO::Engine::Base::Log(::GYO::Engine::Base::LogLevel::Error, "ecs_basics", text);
}

} // namespace

int main() {
    constexpr int kFrames = 8;

    // MakeRegisteredUnits: the default Modules (entity_ids gives the World its entity ids).
    auto built = O::Product::Build(Describe(), O::MakeRegisteredUnits());
    if (!built) {
        const O::ProductStartupReport& report = built.error();
        LogError("the Product did not start: " + report.message + (report.detail.empty() ? "" : "\n" + report.detail));
        return 1;
    }
    Stats stats;
    {
        std::unique_ptr<O::Product> product = std::move(built).value();
        // Product::Run calls the runner once, and the default runner runs one frame, so this holder calls RunFrame
        // itself (Product.hpp). A product that loops installs a runner (ProductSetup::InstallRunner) and calls Run.
        for (int frame = 0; frame < kFrames; ++frame) {
            if (auto ran = product->RunFrame(); !ran) {
                const O::OrchestrationError& error = ran.error();
                LogError("frame " + std::to_string(frame) + " failed: " + error.message +
                         (error.detail.empty() ? "" : ": " + error.detail) +
                         (error.failure ? "\n" + error.failure->Text() : ""));
                return 1;
            }
        }
        if (const Stats* last = product->World("Main").GetWorld().Resource<Stats>()) stats = *last;
    }
    if (stats.spawned != kBalls || stats.despawned != kBalls) {
        LogError("expected " + std::to_string(kBalls) + " spawned and despawned, got " + std::to_string(stats.spawned) +
                 " and " + std::to_string(stats.despawned));
        return 1;
    }
    return 0;
}
