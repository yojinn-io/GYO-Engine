// The net result of one application of records (target/kernel DI-KS 9; declaration
// docs/architecture/target/v2/kernel-net-result-declaration.zh-Hant.md section 7.1):
// each entity's records and each cell's are walked in (planPos, recSeq) order,
// then applied by stage. A cell keeps what its last record says; an entity spawned
// and despawned in one application never exists; a record before a despawn never
// lands on an entity spawned after it with the same id.
//
// Every judging check carries its case in brackets ("[net-...]"): the mutants of
// the batch expect it (docs/architecture/plans/kernel/scripts/mutations.json).

#include "WorldTestSupport.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace {

using namespace GYO::Test::Kernel;

struct Hp { std::int32_t v; };      // OnAdd and OnRemove hooks and Add and Remove observers log it
struct Shield { std::int32_t v; };  // the initial value of Hp
struct Label { std::int32_t l; };   // OnAdd and OnRemove hooks log it
struct Phase { std::int32_t p; };   // no hook
void HashValue(Hasher& h, const Hp& v) { HashValue(h, v.v); }
void HashValue(Hasher& h, const Shield& v) { HashValue(h, v.v); }
void HashValue(Hasher& h, const Label& v) { HashValue(h, v.l); }
void HashValue(Hasher& h, const Phase& v) { HashValue(h, v.p); }

Shield ShieldFromHp(const Hp& hp) { return Shield{hp.v * 10}; }

std::string Joined() {
    std::string out;
    for (const std::string& line : Log()) out += (out.empty() ? "" : " | ") + line;
    return out;
}

// ---- Hooks and observers

SystemResult LogHpAdd(HookCtx ctx, Query<Read<Hp>> hp) {
    const Hp* value = hp.Get<Hp>(ctx.Entity());
    Log().push_back("add Hp " + std::to_string(ctx.Entity()) + " v" + (value != nullptr ? std::to_string(value->v) : "-"));
    return Ok();
}
SystemResult LogHpRemove(HookCtx ctx, Query<Read<Hp>> hp) {
    const Hp* value = hp.Get<Hp>(ctx.Entity());
    Log().push_back("remove Hp " + std::to_string(ctx.Entity()) + " v" + (value != nullptr ? std::to_string(value->v) : "-"));
    return Ok();
}
SystemResult LogLabelAdd(HookCtx ctx) {
    Log().push_back("add Label " + std::to_string(ctx.Entity()));
    return Ok();
}
SystemResult LogLabelRemove(HookCtx ctx) {
    Log().push_back("remove Label " + std::to_string(ctx.Entity()));
    return Ok();
}
SystemResult ObserveHpAdded(On<Add<Hp>> on) {
    Log().push_back("obs+Hp " + std::to_string(*on.Target()));
    return Ok();
}
SystemResult ObserveHpRemoved(On<Remove<Hp>> on) {
    Log().push_back("obs-Hp " + std::to_string(*on.Target()));
    return Ok();
}

// ---- The scripted Systems: Play<W> records the steps of Script(W) whose Run of Tick this is

enum class Do : std::uint8_t {
    Spawn,       // SpawnWithId(id, Label{id}, Hp{v})
    SpawnChild,  // SpawnWithId(id, Label{id}, ChildOf{v})
    Despawn,
    InsertHp,
    InsertLabel,
    InsertPhase,
    InsertChild,  // ChildOf{v}
    RemoveHp,
    RemoveLabel,
    RemovePhase,
    RemoveChild,
};
struct Step {
    Do what;
    EntityId id;
    std::int32_t v = 0;
    // The Run of Tick that records it.
    std::uint64_t tick = 1;
};
std::vector<Step>& Script(int which) {
    static std::array<std::vector<Step>, 2> scripts;
    return scripts[static_cast<std::size_t>(which)];
}

template <int W>
SystemResult Play(CommandsFor<Inserts<Hp, Label, Phase, ChildOf>, Removes<Hp, Label, Phase, ChildOf>> commands,
                  Despawn despawn, SpawnWithId<Bundle<Label, Hp>> spawn, SpawnWithId<Bundle<Label, ChildOf>> spawnChild,
                  Res<TickCount> tick) {
    for (const Step& step : Script(W)) {
        if (step.tick != tick->value) continue;
        const EntityId parent = static_cast<EntityId>(step.v);
        switch (step.what) {
        case Do::Spawn: spawn.New(step.id, Label{static_cast<std::int32_t>(step.id)}, Hp{step.v}); break;
        case Do::SpawnChild: spawnChild.New(step.id, Label{static_cast<std::int32_t>(step.id)}, ChildOf{parent}); break;
        case Do::Despawn: despawn.Entity(step.id); break;
        case Do::InsertHp: commands.Insert(step.id, Hp{step.v}); break;
        case Do::InsertLabel: commands.Insert(step.id, Label{step.v}); break;
        case Do::InsertPhase: commands.Insert(step.id, Phase{step.v}); break;
        case Do::InsertChild: commands.Insert(step.id, ChildOf{parent}); break;
        case Do::RemoveHp: commands.Remove<Hp>(step.id); break;
        case Do::RemoveLabel: commands.Remove<Label>(step.id); break;
        case Do::RemovePhase: commands.Remove<Phase>(step.id); break;
        case Do::RemoveChild: commands.Remove<ChildOf>(step.id); break;
        }
    }
    return Ok();
}

SystemOptions In(std::string name, std::string stage, std::vector<OrderTarget> after = {}) {
    return Sys(std::move(name), {At("Tick", std::move(stage), {}, std::move(after))});
}

struct Options {
    bool observers = true;
    bool play = true;             // Play<0>
    std::string stage = "A";      // Play<0>'s stage
    bool second = false;          // Play<1> too
    bool secondOrdered = true;    // Play<1> after Play<0>; otherwise no order (a tie)
    bool secondFirst = false;     // Play<1> registered before Play<0>
};

void Net(Registrar& r, const Options& options) {
    r.Component<Hp>({.name = "Hp"});
    r.Component<Shield>({.name = "Shield"});
    r.Component<Label>({.name = "Label"});
    r.Component<Phase>({.name = "Phase"});
    r.Resource<TickCount>({.name = "TickCount"});
    r.InitialValue<Shield, &ShieldFromHp>();
    r.Hook<Hp, &LogHpAdd>(HookTrigger::OnAdd, {.name = "LogHpAdd"});
    r.Hook<Hp, &LogHpRemove>(HookTrigger::OnRemove, {.name = "LogHpRemove"});
    r.Hook<Label, &LogLabelAdd>(HookTrigger::OnAdd, {.name = "LogLabelAdd"});
    r.Hook<Label, &LogLabelRemove>(HookTrigger::OnRemove, {.name = "LogLabelRemove"});
    if (options.observers) {
        r.Observer<Add<Hp>, &ObserveHpAdded>({.name = "obs+Hp"});
        r.Observer<Remove<Hp>, &ObserveHpRemoved>({.name = "obs-Hp"});
    }
    ScheduleOptions tick;
    tick.name = "Tick";
    tick.stages = {"A", "B", "C"};
    r.Schedule(tick);
    auto first = [&] {
        if (options.play) r.AddSystem<&Play<0>>(In("Play0", options.stage));
    };
    auto second = [&] {
        if (options.secondOrdered) {
            r.AddSystem<&Play<1>>(In("Play1", "A", {OrderName<"Play0">{}}));
        } else {
            r.AddSystem<&Play<1>>(In("Play1", "A"));
        }
    };
    if (options.second && options.secondFirst) second();
    first();
    if (options.second && !options.secondFirst) second();
}

std::unique_ptr<Rig> Start(std::vector<Step> zero, std::vector<Step> one = {}, Options options = {},
                           std::function<void(Registrar&)> more = {}) {
    Log().clear();
    Script(0) = std::move(zero);
    Script(1) = std::move(one);
    if (!Script(1).empty()) options.second = true;
    return MakeRig([options, more](Registrar& r) {
        Net(r, options);
        if (more) more(r);
    });
}

std::int32_t HpOf(World& world, EntityId id) {
    const Hp* hp = world.Get<Hp>(id);
    return hp != nullptr ? hp->v : -1;
}

// ---- Cells

TEST_CASE("net cells: insert then remove of a cell the entity did not have leaves nothing, notifies nothing and derives nothing") {
    auto rig = Start({{Do::InsertHp, 1, 5}, {Do::RemoveHp, 1}});
    REQUIRE(rig->executor);
    rig->world().Insert(1, Label{1});
    Log().clear();
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    CHECK_MESSAGE(rig->world().Get<Hp>(1) == nullptr, "[net-c1-insert-remove-absent] Hp " << HpOf(rig->world(), 1));
    CHECK_MESSAGE(rig->world().Get<Shield>(1) == nullptr, "[net-c1-insert-remove-absent] the initial value was filled");
    CHECK_MESSAGE(Joined().empty(), "[net-c1-insert-remove-absent] " << Joined());
}

TEST_CASE("net cells: insert then remove of a cell the entity had removes it; OnRemove reads the value it had") {
    auto rig = Start({{Do::InsertHp, 1, 2}, {Do::RemoveHp, 1}});
    REQUIRE(rig->executor);
    rig->world().Insert(1, Hp{1});
    Log().clear();
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    CHECK_MESSAGE(rig->world().Get<Hp>(1) == nullptr, "[net-c2-insert-remove-present] Hp " << HpOf(rig->world(), 1));
    CHECK_MESSAGE(Joined() == "obs-Hp 1 | remove Hp 1 v1", "[net-c2-insert-remove-present] " << Joined());
}

TEST_CASE("net cells: remove then insert of a cell the entity had replaces it: OnRemove, then OnAdd") {
    auto rig = Start({{Do::RemoveHp, 1}, {Do::InsertHp, 1, 2}});
    REQUIRE(rig->executor);
    rig->world().Insert(1, Hp{1});
    Log().clear();
    const ChangeStamp before = rig->world().Stamps<Hp>(1)->first;
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    CHECK_MESSAGE(HpOf(rig->world(), 1) == 2, "[net-c3-remove-insert-replaces] Hp " << HpOf(rig->world(), 1));
    CHECK_MESSAGE(Joined() == "obs-Hp 1 | remove Hp 1 v1 | add Hp 1 v2 | obs+Hp 1", "[net-c3-remove-insert-replaces] " << Joined());
    CHECK_MESSAGE(rig->world().Stamps<Hp>(1)->first > before, "[net-c3-remove-insert-replaces] added stamp kept");
}

TEST_CASE("net cells: insert then insert of a cell the entity had overwrites it: no hook") {
    auto rig = Start({{Do::InsertHp, 1, 2}, {Do::InsertHp, 1, 3}});
    REQUIRE(rig->executor);
    rig->world().Insert(1, Hp{1});
    Log().clear();
    const ChangeStamp added = rig->world().Stamps<Hp>(1)->first;
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    CHECK_MESSAGE(HpOf(rig->world(), 1) == 3, "[net-c4-overwrite] Hp " << HpOf(rig->world(), 1));
    CHECK_MESSAGE(Joined().empty(), "[net-c4-overwrite] " << Joined());
    CHECK_MESSAGE(rig->world().Stamps<Hp>(1)->first == added, "[net-c4-overwrite] the added stamp moved");
}

TEST_CASE("net cells: across Systems with an order, the later record decides") {
    SUBCASE("insert, then remove") {
        auto rig = Start({{Do::InsertHp, 1, 5}}, {{Do::RemoveHp, 1}});
        REQUIRE(rig->executor);
        rig->world().Insert(1, Label{1});
        KERNEL_REQUIRE_RUN_OK(rig->Run());
        CHECK_MESSAGE(rig->world().Get<Hp>(1) == nullptr, "[net-c5-across-systems] Hp " << HpOf(rig->world(), 1));
    }
    SUBCASE("remove, then insert") {
        auto rig = Start({{Do::RemoveHp, 1}}, {{Do::InsertHp, 1, 5}});
        REQUIRE(rig->executor);
        rig->world().Insert(1, Label{1});
        KERNEL_REQUIRE_RUN_OK(rig->Run());
        CHECK_MESSAGE(HpOf(rig->world(), 1) == 5, "[net-c5-across-systems] Hp " << HpOf(rig->world(), 1));
    }
}

TEST_CASE("net cells: across Systems with no order, the registration order decides and the two are listed as a tie") {
    auto run = [](bool secondFirst) {
        Options options;
        options.secondOrdered = false;
        options.secondFirst = secondFirst;
        auto rig = Start({{Do::InsertHp, 1, 5}}, {{Do::RemoveHp, 1}}, options);
        REQUIRE(rig->executor);
        rig->world().Insert(1, Label{1});
        KERNEL_REQUIRE_RUN_OK(rig->Run());
        const auto ties = rig->built.registry->Frozen().TieBreaks();
        const bool listed = std::any_of(ties.begin(), ties.end(), [](const TieBreak& tie) {
            return (tie.first == "Play0" && tie.second == "Play1") || (tie.first == "Play1" && tie.second == "Play0");
        });
        CHECK_MESSAGE(listed, "[net-c6-tie-listed] " << ties.size());
        return rig->world().Get<Hp>(1) != nullptr;
    };
    // Play0 inserts, Play1 removes: registered first runs first.
    CHECK_MESSAGE(!run(false), "[net-c6-tie-registration-order] Play0 first: the remove is last");
    CHECK_MESSAGE(run(true), "[net-c6-tie-registration-order] Play1 first: the insert is last");
}

TEST_CASE("net cells: a spawn's bundle cell removed after it is not written and not notified") {
    auto rig = Start({{Do::Spawn, 10, 1}, {Do::RemoveHp, 10}});
    REQUIRE(rig->executor);
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    CHECK_MESSAGE(rig->world().Alive(10), "[net-c7-spawn-remove-bundle-cell] 10 not alive");
    CHECK_MESSAGE(rig->world().Get<Label>(10) != nullptr, "[net-c7-spawn-remove-bundle-cell] Label missing");
    CHECK_MESSAGE(rig->world().Get<Hp>(10) == nullptr, "[net-c7-spawn-remove-bundle-cell] Hp " << HpOf(rig->world(), 10));
    CHECK_MESSAGE(rig->world().Get<Shield>(10) == nullptr, "[net-c7-spawn-remove-bundle-cell] the initial value was filled");
    CHECK_MESSAGE(Joined() == "add Label 10", "[net-c7-spawn-remove-bundle-cell] " << Joined());
}

TEST_CASE("net cells: a spawn's bundle cell removed and inserted again is added once, with the last value") {
    auto rig = Start({{Do::Spawn, 10, 1}, {Do::RemoveHp, 10}, {Do::InsertHp, 10, 2}});
    REQUIRE(rig->executor);
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    CHECK_MESSAGE(HpOf(rig->world(), 10) == 2, "[net-c8-spawn-remove-insert] Hp " << HpOf(rig->world(), 10));
    CHECK_MESSAGE(Joined() == "add Hp 10 v2 | obs+Hp 10 | add Label 10", "[net-c8-spawn-remove-insert] " << Joined());
}

TEST_CASE("net cells: a relationship source inserted then removed leaves the target as it was") {
    auto rig = Start({{Do::InsertChild, 3, 1}, {Do::InsertChild, 2, 1, 2}, {Do::RemoveChild, 2, 0, 2}});
    REQUIRE(rig->executor);
    rig->world().Insert(1, Label{1});
    rig->world().Insert(2, Label{2});
    rig->world().Insert(3, Label{3});
    KERNEL_REQUIRE_RUN_OK(rig->Run());  // 3 under 1
    const auto settled = rig->world().Stamps<Children>(1);
    REQUIRE(settled.has_value());
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    CHECK_MESSAGE(rig->world().Get<ChildOf>(2) == nullptr, "[net-c9-relationship-insert-remove] ChildOf on 2");
    const Children* children = rig->world().Get<Children>(1);
    REQUIRE(children != nullptr);
    CHECK_MESSAGE(std::vector<EntityId>(children->begin(), children->end()) == std::vector<EntityId>{3},
                  "[net-c9-relationship-insert-remove] the children of 1 changed");
    CHECK_MESSAGE(rig->world().Stamps<Children>(1)->second == settled->second,
                  "[net-c9-relationship-insert-remove] the changed stamp of Children moved");
}

TEST_CASE("net cells: take A, add B, take B, add A back (the I4 shape) leaves A only") {
    auto rig = Start({{Do::RemoveHp, 1}, {Do::InsertPhase, 1, 7}, {Do::RemovePhase, 1}, {Do::InsertHp, 1, 1}});
    REQUIRE(rig->executor);
    rig->world().Insert(1, Hp{1});
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    CHECK_MESSAGE(HpOf(rig->world(), 1) == 1, "[net-c10-i4-shape] Hp " << HpOf(rig->world(), 1));
    CHECK_MESSAGE(rig->world().Get<Phase>(1) == nullptr, "[net-c10-i4-shape] Phase on 1");
}

TEST_CASE("net cells: different keys are still applied by stage, not in record order") {
    Options options;
    options.observers = false;
    auto rig = Start({{Do::InsertHp, 1, 1}, {Do::RemoveHp, 2}, {Do::Despawn, 3}}, {}, options);
    REQUIRE(rig->executor);
    rig->world().Insert(1, Phase{1});
    rig->world().Insert(2, Hp{2});
    rig->world().Insert(3, Hp{3});
    Log().clear();
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    CHECK_MESSAGE(Joined() == "remove Hp 3 v3 | remove Hp 2 v2 | add Hp 1 v1", "[net-c11-still-by-stage] " << Joined());
}

// ---- Entities

// OnAdd<Phase>: spawns 30 (and despawns it, for the ghost).
SystemResult PhaseSpawnsThirty(HookCtx, SpawnWithId<Bundle<Label, Hp>> spawn) {
    spawn.New(30, Label{30}, Hp{30});
    return Ok();
}
SystemResult PhaseSpawnsAndDespawnsThirty(HookCtx, SpawnWithId<Bundle<Label, Hp>> spawn, Despawn despawn) {
    spawn.New(30, Label{30}, Hp{30});
    despawn.Entity(30);
    return Ok();
}
SystemResult SpawnThirtyLater(SpawnWithId<Bundle<Label, Hp>> spawn, Res<TickCount> tick) {
    if (tick->value == 1) spawn.New(30, Label{30}, Hp{31});
    return Ok();
}
SystemResult DespawnThirtyLater(Despawn despawn, Res<TickCount> tick) {
    if (tick->value == 1) despawn.Entity(30);
    return Ok();
}
// The pair of LIM-10: they do not conflict (a Despawn makes no conflict edge).
SystemResult OnlySpawnsSeven(SpawnWithId<Bundle<Phase>> spawn) {
    spawn.New(7, Phase{7});
    return Ok();
}
SystemResult OnlyDespawnsSeven(Despawn despawn) {
    despawn.Entity(7);
    return Ok();
}

std::size_t Rejects(World& world, SpawnRejectReason reason) {
    const std::vector<RejectedSpawn> rejected = world.Diagnostics<RejectedSpawn>();
    return static_cast<std::size_t>(std::count_if(rejected.begin(), rejected.end(),
                                                  [&](const RejectedSpawn& r) { return r.reason == reason; }));
}

TEST_CASE("net entities: the four orders of one emitter's spawn and despawn of one id") {
    Options options;
    options.observers = false;
    SUBCASE("an id alive before, despawn then spawn: replaced") {
        auto rig = Start({{Do::Despawn, 7}, {Do::Spawn, 7, 2}}, {}, options);
        REQUIRE(rig->executor);
        rig->world().Insert(7, Label{7});
        rig->world().Insert(7, Hp{1});
        Log().clear();
        KERNEL_REQUIRE_RUN_OK(rig->Run());
        CHECK_MESSAGE(HpOf(rig->world(), 7) == 2, "[net-e1-old-despawn-spawn] Hp " << HpOf(rig->world(), 7));
        CHECK_MESSAGE(Joined() == "remove Hp 7 v1 | remove Label 7 | add Hp 7 v2 | add Label 7",
                      "[net-e1-old-despawn-spawn] " << Joined());
        CHECK_MESSAGE(rig->world().RejectedSpawns() == 0, "[net-e1-old-despawn-spawn] " << rig->world().RejectedSpawns());
    }
    SUBCASE("an id alive before, spawn then despawn: gone, the spawn dropped as IdAlive") {
        auto rig = Start({{Do::Spawn, 7, 2}, {Do::Despawn, 7}}, {}, options);
        REQUIRE(rig->executor);
        rig->world().Insert(7, Label{7});
        rig->world().Insert(7, Hp{1});
        Log().clear();
        KERNEL_REQUIRE_RUN_OK(rig->Run());
        CHECK_MESSAGE(!rig->world().Alive(7), "[net-e2-old-spawn-despawn] 7 alive");
        CHECK_MESSAGE(Joined() == "remove Hp 7 v1 | remove Label 7", "[net-e2-old-spawn-despawn] " << Joined());
        const std::vector<RejectedSpawn> rejected = rig->world().Diagnostics<RejectedSpawn>();
        REQUIRE_MESSAGE(rejected.size() == 1, "[net-e7-old-spawn-despawn-id-alive] " << rejected.size());
        CHECK_MESSAGE(rejected[0].reason == SpawnRejectReason::IdAlive, "[net-e7-old-spawn-despawn-id-alive]");
        CHECK_MESSAGE(rejected[0].entity == 7, "[net-e7-old-spawn-despawn-id-alive]");
        CHECK_MESSAGE(rejected[0].emitter == "Play0", "[net-e7-old-spawn-despawn-id-alive]");
    }
    SUBCASE("a new id, spawn then despawn: never exists, nothing notified, nothing recorded") {
        Options observed;  // the observers on too: none runs for it
        auto rig = Start({{Do::Spawn, 20, 2}, {Do::Despawn, 20}}, {}, observed);
        REQUIRE(rig->executor);
        Log().clear();
        KERNEL_REQUIRE_RUN_OK(rig->Run());
        CHECK_MESSAGE(!rig->world().Alive(20), "[net-e3-new-spawn-despawn] 20 alive");
        CHECK_MESSAGE(Joined().empty(), "[net-e3-new-spawn-despawn] " << Joined());
        CHECK_MESSAGE(rig->world().RejectedSpawns() == 0, "[net-e3-new-spawn-despawn] " << rig->world().RejectedSpawns());
        CHECK_MESSAGE(rig->world().Get<Shield>(20) == nullptr, "[net-e3-new-spawn-despawn] the initial value was filled");
    }
    SUBCASE("a new id, despawn then spawn: spawned") {
        auto rig = Start({{Do::Despawn, 20}, {Do::Spawn, 20, 2}}, {}, options);
        REQUIRE(rig->executor);
        Log().clear();
        KERNEL_REQUIRE_RUN_OK(rig->Run());
        CHECK_MESSAGE(HpOf(rig->world(), 20) == 2, "[net-e4-new-despawn-spawn] Hp " << HpOf(rig->world(), 20));
        CHECK_MESSAGE(Joined() == "add Hp 20 v2 | add Label 20", "[net-e4-new-despawn-spawn] " << Joined());
    }
}

TEST_CASE("net entities: despawn, spawn, despawn of an id alive before leaves it gone, notified as the old entity only") {
    Options options;
    options.observers = false;
    auto rig = Start({{Do::Despawn, 7}, {Do::Spawn, 7, 2}, {Do::Despawn, 7}}, {}, options);
    REQUIRE(rig->executor);
    rig->world().Insert(7, Label{7});
    rig->world().Insert(7, Hp{1});
    Log().clear();
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    CHECK_MESSAGE(!rig->world().Alive(7), "[net-e5-despawn-spawn-despawn] 7 alive");
    CHECK_MESSAGE(Joined() == "remove Hp 7 v1 | remove Label 7", "[net-e5-despawn-spawn-despawn] " << Joined());
    CHECK_MESSAGE(rig->world().RejectedSpawns() == 0, "[net-e5-despawn-spawn-despawn] " << rig->world().RejectedSpawns());
}

TEST_CASE("net entities: spawn, despawn, spawn of a new id by one emitter keeps the last spawn, nothing dropped") {
    Options options;
    options.observers = false;
    auto rig = Start({{Do::Spawn, 20, 1}, {Do::Despawn, 20}, {Do::Spawn, 20, 2}}, {}, options);
    REQUIRE(rig->executor);
    Log().clear();
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    CHECK_MESSAGE(HpOf(rig->world(), 20) == 2, "[net-e6-spawn-despawn-spawn] Hp " << HpOf(rig->world(), 20));
    CHECK_MESSAGE(Joined() == "add Hp 20 v2 | add Label 20", "[net-e6-spawn-despawn-spawn] " << Joined());
    CHECK_MESSAGE(rig->world().RejectedSpawns() == 0, "[net-e6-spawn-despawn-spawn] " << rig->world().RejectedSpawns());
}

TEST_CASE("net entities: of two spawns before a despawn, the second is dropped as spawned twice; the first never existed") {
    Options options;
    options.observers = false;
    auto rig = Start({{Do::Spawn, 20, 1}, {Do::Spawn, 20, 2}, {Do::Despawn, 20}}, {}, options);
    REQUIRE(rig->executor);
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    CHECK_MESSAGE(!rig->world().Alive(20), "[net-e5-spawn-spawn-despawn] 20 alive");
    const std::vector<RejectedSpawn> rejected = rig->world().Diagnostics<RejectedSpawn>();
    REQUIRE_MESSAGE(rejected.size() == 1, "[net-e5-spawn-spawn-despawn] " << rejected.size());
    CHECK_MESSAGE(rejected[0].reason == SpawnRejectReason::IdSpawnedTwice, "[net-e5-spawn-spawn-despawn]");
    CHECK_MESSAGE(rejected[0].otherEmitter == "Play0", "[net-e5-spawn-spawn-despawn] " << rejected[0].otherEmitter);
}

TEST_CASE("net entities: an id step 0 spawned and despawned never existed: the window spawns it, not spawned twice") {
    auto rig = Start({{Do::InsertPhase, 1, 1}}, {}, {}, [](Registrar& r) {
        r.Hook<Phase, &PhaseSpawnsAndDespawnsThirty>(HookTrigger::OnAdd, {.name = "PhaseSpawnsAndDespawnsThirty"});
        r.AddSystem<&SpawnThirtyLater>(In("SpawnThirtyLater", "B"));
    });
    REQUIRE(rig->executor);
    rig->world().Insert(1, Label{1});
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    CHECK_MESSAGE(HpOf(rig->world(), 30) == 31, "[net-e8-step0-ghost-then-window-spawn] Hp " << HpOf(rig->world(), 30));
    CHECK_MESSAGE(rig->world().RejectedSpawns() == 0,
                  "[net-e8-step0-ghost-then-window-spawn] " << rig->world().RejectedSpawns());
}

TEST_CASE("net entities: an insert before a despawn does not land on the entity spawned after it with the same id") {
    auto rig = Start({{Do::InsertPhase, 7, 5}, {Do::Despawn, 7}, {Do::Spawn, 7, 2}});
    REQUIRE(rig->executor);
    rig->world().Insert(7, Label{7});
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    CHECK_MESSAGE(HpOf(rig->world(), 7) == 2, "[net-e9-insert-despawn-spawn] Hp " << HpOf(rig->world(), 7));
    CHECK_MESSAGE(rig->world().Get<Phase>(7) == nullptr, "[net-e9-insert-despawn-spawn] Phase landed on the new 7");
    CHECK_MESSAGE(rig->world().DroppedMissingEntity() == 0,
                  "[net-e9-insert-despawn-spawn] " << rig->world().DroppedMissingEntity());
}

TEST_CASE("net entities: an insert before the spawn of its id is dropped and counted") {
    auto rig = Start({{Do::InsertPhase, 20, 5}, {Do::Spawn, 20, 2}});
    REQUIRE(rig->executor);
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    CHECK_MESSAGE(HpOf(rig->world(), 20) == 2, "[net-e10-insert-before-spawn] Hp " << HpOf(rig->world(), 20));
    CHECK_MESSAGE(rig->world().Get<Phase>(20) == nullptr, "[net-e10-insert-before-spawn] Phase on 20");
    CHECK_MESSAGE(rig->world().DroppedMissingEntity() == 1,
                  "[net-e10-insert-before-spawn] " << rig->world().DroppedMissingEntity());
}

TEST_CASE("net entities: a child despawned with its parent is spawned again with its id at the same sync point") {
    Options options;
    options.observers = false;
    // Run 1: 2 under 1. Run 2: the spawn of 2 recorded before the despawn of 1.
    auto rig = Start({{Do::InsertChild, 2, 1}, {Do::Spawn, 2, 9, 2}, {Do::Despawn, 1, 0, 2}}, {}, options);
    REQUIRE(rig->executor);
    rig->world().Insert(1, Label{1});
    rig->world().Insert(2, Label{2});
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    REQUIRE(rig->world().Get<ChildOf>(2) != nullptr);
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    CHECK_MESSAGE(!rig->world().Alive(1), "[net-e11-linked-despawn-respawn] 1 alive");
    CHECK_MESSAGE(HpOf(rig->world(), 2) == 9, "[net-e11-linked-despawn-respawn] Hp " << HpOf(rig->world(), 2));
    CHECK_MESSAGE(rig->world().Get<ChildOf>(2) == nullptr, "[net-e11-linked-despawn-respawn] ChildOf on the new 2");
    CHECK_MESSAGE(rig->world().RejectedSpawns() == 0, "[net-e11-linked-despawn-respawn] " << rig->world().RejectedSpawns());
}

// Kernel-follow-target (declaration 6.2): the target is a ghost, so a Despawn source spawned with it never exists
// either (a new follower), with no record.
SystemResult ObserveChildTargetDespawned(On<TargetDespawned<ChildOf>> on) {
    Log().push_back("td ChildOf " + std::to_string(*on.Target()) + ">" + std::to_string(on.DespawnedTarget()));
    return Ok();
}

TEST_CASE("net entities: a child of a target that never existed never exists either, with no record") {
    auto rig = Start({{Do::Spawn, 40, 4}, {Do::SpawnChild, 41, 40}, {Do::Despawn, 40}}, {}, {}, [](Registrar& r) {
        r.Observer<TargetDespawned<ChildOf>, &ObserveChildTargetDespawned>({.name = "td-ChildOf"});
    });
    REQUIRE(rig->executor);
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    CHECK_MESSAGE(!rig->world().Alive(40), "[net-e12-ghost-target] 40 alive");
    CHECK_MESSAGE(!rig->world().Alive(41), "[net-e12-ghost-target] 41 alive");
    CHECK_MESSAGE(rig->world().Diagnostics<RejectedRelationship>().empty(), "[net-e12-ghost-target] a record");
    CHECK_MESSAGE(rig->world().DroppedMissingEntity() == 0, "[net-e12-ghost-target] " << rig->world().DroppedMissingEntity());
    // No hook of either (both ghosts), and one TargetDespawned<ChildOf> on the child, naming the ghost target
    // (kernel-follow-target declaration 6.2).
    CHECK_MESSAGE(Joined() == "td ChildOf 41>40", "[net-e12-ghost-target] " << Joined());
}

TEST_CASE("net entities: two emitters, one of them despawns then spawns: both spawns dropped, the same in both orders") {
    Fingerprint summaries[2];
    for (int order = 0; order < 2; ++order) {
        Options options;
        options.secondOrdered = false;
        options.secondFirst = order == 1;
        auto rig = Start({{Do::Spawn, 20, 1}}, {{Do::Despawn, 20}, {Do::Spawn, 20, 2}}, options);
        REQUIRE(rig->executor);
        KERNEL_REQUIRE_RUN_OK(rig->Run());
        CHECK_MESSAGE(!rig->world().Alive(20), "[net-e13-two-emitters-respawn] 20 alive, order " << order);
        CHECK_MESSAGE(Rejects(rig->world(), SpawnRejectReason::IdSpawnedTwice) == 2,
                      "[net-e13-two-emitters-respawn] order " << order);
        summaries[order] = SummaryOf(rig->world());
    }
    CHECK_MESSAGE(summaries[0] == summaries[1], "[net-e13-two-emitters-respawn] the World differs by registration order");
}

TEST_CASE("net entities: step 0 spawned it, the window despawns it: two applications, each notifies") {
    Options options;
    options.observers = false;
    auto rig = Start({{Do::InsertPhase, 1, 1}}, {}, options, [](Registrar& r) {
        r.Hook<Phase, &PhaseSpawnsThirty>(HookTrigger::OnAdd, {.name = "PhaseSpawnsThirty"});
        r.AddSystem<&DespawnThirtyLater>(In("DespawnThirtyLater", "B"));
    });
    REQUIRE(rig->executor);
    rig->world().Insert(1, Label{1});
    Log().clear();
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    CHECK_MESSAGE(!rig->world().Alive(30), "[net-e14-step0-then-window] 30 alive");
    CHECK_MESSAGE(Joined() == "add Hp 30 v30 | add Label 30 | remove Hp 30 v30 | remove Label 30",
                  "[net-e14-step0-then-window] " << Joined());
}

TEST_CASE("net entities: spawned and despawned in one hook round: never exists") {
    Options options;
    options.observers = false;
    options.stage = "C";
    auto rig = Start({{Do::InsertPhase, 1, 1}}, {}, options, [](Registrar& r) {
        r.Hook<Phase, &PhaseSpawnsAndDespawnsThirty>(HookTrigger::OnAdd, {.name = "PhaseSpawnsAndDespawnsThirty"});
    });
    REQUIRE(rig->executor);
    rig->world().Insert(1, Label{1});
    Log().clear();
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    CHECK_MESSAGE(!rig->world().Alive(30), "[net-e15-hook-round-ghost] 30 alive");
    CHECK_MESSAGE(Joined().empty(), "[net-e15-hook-round-ghost] " << Joined());
    CHECK_MESSAGE(rig->world().RejectedSpawns() == 0, "[net-e15-hook-round-ghost] " << rig->world().RejectedSpawns());
}

// ---- Immediate changes and restores: one record (or one cell) each

bool SameHp(const Hp& a, const Hp& b) { return a.v == b.v; }
bool SameLabel(const Label& a, const Label& b) { return a.l == b.l; }

SystemResult SpawnsThenDespawnsNow(ExclusiveWorld<> world) {
    auto spawned = world.SpawnWithId(60, Label{60}, Hp{6});
    if (!spawned) return GYO::Engine::Base::Err(std::move(spawned).error());
    auto despawned = world.Despawn(60);
    if (!despawned) return GYO::Engine::Base::Err(std::move(despawned).error());
    return Ok();
}
SystemResult RestoresNow(ExclusiveWorld<> world) {
    RestoreSet set;
    set.Alive({1, 61});
    set.Column<Hp>({{61, Hp{6}}}, &SameHp);
    set.Column<Label>({{1, Label{1}}, {61, Label{61}}}, &SameLabel);
    auto restored = world.Restore(std::move(set));
    if (!restored) return GYO::Engine::Base::Err(std::move(restored).error());
    return Ok();
}

TEST_CASE("net immediate: each immediate change is its own application; a restore puts back as given") {
    Options options;
    options.observers = false;
    options.play = false;
    SUBCASE("spawn now, then despawn now: notified both times") {
        auto rig = Start({}, {}, options, [](Registrar& r) { r.AddSystem<&SpawnsThenDespawnsNow>(In("Now", "A")); });
        REQUIRE(rig->executor);
        Log().clear();
        KERNEL_REQUIRE_RUN_OK(rig->Run());
        CHECK_MESSAGE(!rig->world().Alive(60), "[net-e16-immediate] 60 alive");
        CHECK_MESSAGE(Joined() == "add Hp 60 v6 | add Label 60 | remove Hp 60 v6 | remove Label 60",
                      "[net-e16-immediate] " << Joined());
    }
    SUBCASE("a restore that spawns an entity with its cells and takes a cell off another") {
        auto rig = Start({}, {}, options, [](Registrar& r) { r.AddSystem<&RestoresNow>(In("Now", "A")); });
        REQUIRE(rig->executor);
        rig->world().Insert(1, Label{1});
        rig->world().Insert(1, Hp{1});
        Log().clear();
        KERNEL_REQUIRE_RUN_OK(rig->Run());
        CHECK_MESSAGE(HpOf(rig->world(), 61) == 6, "[net-e16-restore] Hp " << HpOf(rig->world(), 61));
        CHECK_MESSAGE(rig->world().Get<Hp>(1) == nullptr, "[net-e16-restore] Hp on 1");
        CHECK_MESSAGE(Joined() == "remove Hp 1 v1 | add Hp 61 v6 | add Label 61", "[net-e16-restore] " << Joined());
    }
}

// ---- LIM-10: a Despawn makes no conflict edge, so its place among unordered Systems is the registration order

TEST_CASE("net limit: a spawn and a despawn of one id by two unordered Systems depend on the registration order, untied") {
    bool alive[2] = {false, false};
    for (int order = 0; order < 2; ++order) {
        Options options;
        options.play = false;
        options.observers = false;
        auto rig = Start({}, {}, options, [order](Registrar& r) {
            if (order == 0) {
                r.AddSystem<&OnlySpawnsSeven>(In("OnlySpawnsSeven", "A"));
                r.AddSystem<&OnlyDespawnsSeven>(In("OnlyDespawnsSeven", "A"));
            } else {
                r.AddSystem<&OnlyDespawnsSeven>(In("OnlyDespawnsSeven", "A"));
                r.AddSystem<&OnlySpawnsSeven>(In("OnlySpawnsSeven", "A"));
            }
        });
        REQUIRE(rig->executor);
        CHECK_MESSAGE(rig->built.registry->Frozen().TieBreaks().empty(), "[net-limit-despawn-no-edge] a tie is listed");
        rig->world().Insert(7, Label{7});
        KERNEL_REQUIRE_RUN_OK(rig->Run());
        alive[order] = rig->world().Alive(7);
    }
    // Spawn first: dropped (IdAlive), then the despawn. Despawn first: replaced.
    CHECK_MESSAGE(!alive[0], "[net-limit-despawn-no-edge] spawn registered first: 7 alive");
    CHECK_MESSAGE(alive[1], "[net-limit-despawn-no-edge] despawn registered first: 7 gone");
}

} // namespace
