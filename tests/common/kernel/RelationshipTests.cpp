// Relationships: ChildOf and Children (kernel DI-KS 29 to 33; declaration
// docs/architecture/target/v2/kernel-relationship-declaration.zh-Hant.md,
// approved by the user 2026-11-23: Q1 (A') attach order, Q2 kept in the apply
// steps, Q3 a rewired child is not despawned with its parent, Q4 depth first).
// Each case's tag in brackets is the declaration's section 12.1 tag; the
// mutants of section 12.3 expect these tags.
//
// Reads across entities (a child's event reading its parent's Children) go
// through observers, which are Systems; a hook reads only its own entity
// (spec F.4).

#include "WorldTestSupport.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

using namespace GYO::Kernel;
using GYO::Test::TestRangeAllotter;
using GYO::Test::OrderName;
using GYO::Test::Kernel::At;
using GYO::Test::Kernel::Describe;
using GYO::Test::Kernel::Finish;
using GYO::Test::Kernel::Log;
using GYO::Test::Kernel::MakeRig;
using GYO::Test::Kernel::Ok;
using GYO::Test::Kernel::Rig;
using GYO::Test::Kernel::Sys;
using GYO::Test::Kernel::TickCount;

namespace {

struct Item {
    std::int32_t v;
    friend bool operator==(const Item&, const Item&) = default;
};
struct Mark { std::int32_t from; };      // an initial value from ChildOf
struct Crowd { std::int32_t first; };    // an initial value from Children
inline void HashValue(Hasher& h, const Item& v) { HashValue(h, v.v); }
inline void HashValue(Hasher& h, const Mark& v) { HashValue(h, v.from); }
inline void HashValue(Hasher& h, const Crowd& v) { HashValue(h, v.first); }

Mark MarkFromChildOf(const ChildOf& c) { return Mark{static_cast<std::int32_t>(c.parent)}; }
Crowd CrowdFromChildren(const Children& c) { return Crowd{static_cast<std::int32_t>(c[0])}; }

// What a driver System does on one Run.
struct Act {
    Commands& commands;
    SpawnWithId<Bundle<Item>>& spawn;
    SpawnWithId<Bundle<ChildOf>>& spawnChild;
    Spawn<Bundle<Item>>& spawnFresh;
    Despawn& despawn;
};
using Script = std::map<std::uint64_t, std::function<void(Act&)>>;
Script& Early() { static Script s; return s; }    // stage A
Script& Second() { static Script s; return s; }   // stage A, after Early's System
Script& Late() { static Script s; return s; }     // stage C (the last sync point)
using ExclusiveScript = std::map<std::uint64_t, std::function<SystemResult(ExclusiveWorld<>&)>>;
ExclusiveScript& Exclusive() { static ExclusiveScript s; return s; }  // stage B

SystemResult Play(Script& script, std::uint64_t tick, Act& act) {
    const auto found = script.find(tick);
    if (found != script.end()) found->second(act);
    return Ok();
}

SystemResult DriveEarly(Commands commands, SpawnWithId<Bundle<Item>> spawn, SpawnWithId<Bundle<ChildOf>> spawnChild,
                        Spawn<Bundle<Item>> spawnFresh, Despawn despawn, Res<TickCount> tick) {
    Act act{commands, spawn, spawnChild, spawnFresh, despawn};
    return Play(Early(), tick->value, act);
}
SystemResult DriveSecond(Commands commands, SpawnWithId<Bundle<Item>> spawn, SpawnWithId<Bundle<ChildOf>> spawnChild,
                         Spawn<Bundle<Item>> spawnFresh, Despawn despawn, Res<TickCount> tick) {
    Act act{commands, spawn, spawnChild, spawnFresh, despawn};
    return Play(Second(), tick->value, act);
}
SystemResult DriveLate(Commands commands, SpawnWithId<Bundle<Item>> spawn, SpawnWithId<Bundle<ChildOf>> spawnChild,
                       Spawn<Bundle<Item>> spawnFresh, Despawn despawn, Res<TickCount> tick) {
    Act act{commands, spawn, spawnChild, spawnFresh, despawn};
    return Play(Late(), tick->value, act);
}
SystemResult DriveExclusive(ExclusiveWorld<> world) {
    std::uint64_t tick = 0;
    (void)world.Read<TickCount>([&](const TickCount& t) { tick = t.value; });
    const auto found = Exclusive().find(tick);
    if (found == Exclusive().end()) return Ok();
    return found->second(world);
}

ScheduleOptions Tick() {
    ScheduleOptions s;
    s.name = "Tick";
    s.stages = {"A", "B", "C"};
    return s;
}

SystemOptions In(std::string name, std::string stage, std::vector<OrderTarget> after = {}) {
    return Sys(std::move(name), {At("Tick", std::move(stage), {}, std::move(after))});
}

void Data(Registrar& r) {
    r.Component<Item>({.name = "Item"});
    r.Resource<TestRangeAllotter>({.name = "Allotter"});
    r.Allotter<TestRangeAllotter>();
    r.Resource<TickCount>({.name = "TickCount"});
    r.Schedule(Tick());
    r.AddSystem<&DriveEarly>(In("DriveEarly", "A"));
    r.AddSystem<&DriveSecond>(In("DriveSecond", "A", {OrderName<"DriveEarly">{}}));
    r.AddSystem<&DriveExclusive>(In("DriveExclusive", "B"));
    r.AddSystem<&DriveLate>(In("DriveLate", "C"));
}

std::unique_ptr<Rig> Start(std::function<void(Registrar&)> more = {}) {
    Early().clear();
    Second().clear();
    Late().clear();
    Exclusive().clear();
    Log().clear();
    auto rig = MakeRig([more](Registrar& r) {
        Data(r);
        if (more) more(r);
    });
    if (rig->executor) rig->world().SetResource(TestRangeAllotter::Of(1000, 1999));
    return rig;
}

std::vector<EntityId> Kids(World& world, EntityId parent) {
    const Children* children = world.Get<Children>(parent);
    if (children == nullptr) return {};
    return {children->begin(), children->end()};
}

std::optional<EntityId> ParentOf(World& world, EntityId child) {
    const ChildOf* of = world.Get<ChildOf>(child);
    if (of == nullptr) return std::nullopt;
    return of->parent;
}

void Items(Act& act, std::initializer_list<EntityId> ids) {
    for (EntityId id : ids) act.spawn.New(id, Item{static_cast<std::int32_t>(id)});
}

std::string Joined() {
    std::string out;
    for (const std::string& entry : Log()) out += (out.empty() ? "" : " ") + entry;
    return out;
}

bool Logged(const std::string& entry) {
    for (const std::string& seen : Log()) {
        if (seen == entry) return true;
    }
    return false;
}

// Observers and hooks that log (a hook reads only its own entity).
SystemResult ObserveChildAdded(On<Add<ChildOf>> on, Query<Read<ChildOf>> of, Query<Read<Children>> children) {
    const EntityId child = *on.Target();
    const EntityId parent = of.Get<ChildOf>(child)->parent;
    const Children* list = children.Get<Children>(parent);
    Log().push_back("childof+:" + std::to_string(child) + (list != nullptr && list->Contains(child) ? ":listed" : ":unlisted"));
    return Ok();
}
SystemResult ObserveChildRemoved(On<Remove<ChildOf>> on, Query<Read<ChildOf>> of, Query<Read<Children>> children) {
    const EntityId child = *on.Target();
    const EntityId parent = of.Get<ChildOf>(child)->parent;
    const Children* list = children.Get<Children>(parent);
    Log().push_back("childof-:" + std::to_string(child) + ">" + std::to_string(parent) +
                    (list != nullptr && list->Contains(child) ? ":listed" : ":unlisted"));
    return Ok();
}
SystemResult ChildrenAdded(HookCtx ctx, Query<Read<Children>> children) {
    Log().push_back("children+:" + std::to_string(ctx.Entity()) + ":" + std::to_string(children.Get<Children>(ctx.Entity())->size()));
    return Ok();
}
SystemResult ChildrenRemoved(HookCtx ctx, Query<Read<Children>> children) {
    Log().push_back("children-:" + std::to_string(ctx.Entity()) + ":" + std::to_string(children.Get<Children>(ctx.Entity())->size()));
    return Ok();
}
SystemResult ObserveChildrenAdded(On<Add<Children>> on) {
    Log().push_back("obs-children+:" + std::to_string(*on.Target()));
    return Ok();
}
SystemResult ObserveChildrenRemoved(On<Remove<Children>> on) {
    Log().push_back("obs-children-:" + std::to_string(*on.Target()));
    return Ok();
}
SystemResult ChildOfAdded(HookCtx ctx) {
    Log().push_back("hook-childof+:" + std::to_string(ctx.Entity()));
    return Ok();
}
SystemResult ItemRemoved(HookCtx ctx) {
    Log().push_back("rm:" + std::to_string(ctx.Entity()));
    return Ok();
}
SystemResult WatchChanges(Query<Read<ChildOf>, Changed<ChildOf>> of, Query<Read<Children>, Changed<Children>> children) {
    of.ForEach([](EntityId id, const ChildOf&) { Log().push_back("childof~:" + std::to_string(id)); });
    children.ForEach([](EntityId id, const Children&) { Log().push_back("children~:" + std::to_string(id)); });
    return Ok();
}
// A hook that attaches the entity it sees (its record waits for the next sync point, or the hook rounds).
SystemResult AttachTo10(HookCtx ctx, Commands commands) {
    commands.Insert(ctx.Entity(), ChildOf{10});
    return Ok();
}
SystemResult ReadKidsOf10(Query<Read<Children>> children) {
    const Children* list = children.Get<Children>(10);
    Log().push_back("C-sees:" + std::to_string(list == nullptr ? 0U : list->size()));
    return Ok();
}

// The kernel's TargetDespawned<R> (kernel-follow-target declaration 3.5.3), logged "td:<R>:<source>><target>".
template <class R>
SystemResult NoteTargetDespawned(On<TargetDespawned<R>> on) {
    Log().push_back(std::string("td:") + R::kRelationship.source + ":" + std::to_string(*on.Target()) + ">" +
                    std::to_string(on.DespawnedTarget()));
    return Ok();
}
template <class R>
void ObserveTargetDespawned(Registrar& r) {
    r.Observer<TargetDespawned<R>, &NoteTargetDespawned<R>>({.name = std::string("td-") + R::kRelationship.source});
}
// The lines of the log that start with prefix, in order.
std::vector<std::string> LoggedWith(const std::string& prefix) {
    std::vector<std::string> lines;
    for (const std::string& line : Log()) {
        if (line.rfind(prefix, 0) == 0) lines.push_back(line);
    }
    return lines;
}
// The TargetDespawned<R> notices, in the order they were sent.
std::vector<std::string> Notices() { return LoggedWith("td:"); }

// A hook that attaches entity 21 to a parent that is not alive (S-1: an immediate insert's hook round).
SystemResult AttachTwentyOneToNothing(HookCtx, Commands commands) {
    commands.Insert(21, ChildOf{99});
    return Ok();
}

// The whole state of a World's relationships, read by an exclusive System (for the restore cases).
struct Saved {
    std::vector<EntityId> alive;
    std::vector<std::pair<EntityId, Item>> items;
    std::vector<std::pair<EntityId, ChildOf>> childOf;
    std::vector<std::pair<EntityId, Children>> children;
};
Saved& Snapshot() {
    static Saved saved;
    return saved;
}
SystemResult Save(ExclusiveWorld<>& world) {
    Saved saved;
    saved.alive = world.Entities();
    world.ReadColumn<Item>([&](EntityId id, ChangeStamp, ChangeStamp, const Item& v) { saved.items.emplace_back(id, v); });
    world.ReadColumn<ChildOf>([&](EntityId id, ChangeStamp, ChangeStamp, const ChildOf& v) { saved.childOf.emplace_back(id, v); });
    world.ReadColumn<Children>([&](EntityId id, ChangeStamp, ChangeStamp, const Children& v) { saved.children.emplace_back(id, v); });
    Snapshot() = std::move(saved);
    return Ok();
}
// targets: whether the set names Children; childOf: whether it names ChildOf.
SystemResult PutBack(ExclusiveWorld<>& world, bool childOf, bool targets) {
    RestoreSet set;
    set.Alive(Snapshot().alive);
    set.Column<Item>(Snapshot().items);
    if (childOf) set.Column<ChildOf>(Snapshot().childOf);
    if (targets) set.Column<Children>(Snapshot().children);
    return world.Restore(std::move(set));
}

std::string Summary(World& world) {
    auto summary = world.Summary();
    REQUIRE(static_cast<bool>(summary));
    return summary->Text();
}

} // namespace

// ---- The shape and the upkeep (DI-KS 29, 30)

TEST_CASE("relationship: a spawned child is in its parent's Children at the same sync point [kr-spawn]") {
    auto rig = Start();
    Early()[1] = [](Act& a) {
        Items(a, {10});
        a.spawnChild.New(20, ChildOf{10});
    };
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    World& world = rig->world();
    CHECK(Kids(world, 10) == std::vector<EntityId>{20});
    CHECK(ParentOf(world, 20) == 10);
    CHECK(world.Get<Children>(20) == nullptr);
    CHECK(world.RejectedRelationships() == 0U);
}

TEST_CASE("relationship: a child with a smaller id than its parent spawned in the same phase holds [kr-same-phase-small-id]") {
    auto rig = Start();
    Early()[1] = [](Act& a) {
        Items(a, {50});
        a.spawnChild.New(5, ChildOf{50});
    };
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    CHECK(Kids(rig->world(), 50) == std::vector<EntityId>{5});
    CHECK(rig->world().RejectedRelationships() == 0U);
}

TEST_CASE("relationship: a new ChildOf moves the child to the end of the new parent's Children [kr-reparent]") {
    auto rig = Start();
    Early()[1] = [](Act& a) {
        Items(a, {10, 11, 12});
        a.commands.Insert(12, ChildOf{11});
        a.spawnChild.New(20, ChildOf{10});
        a.spawnChild.New(21, ChildOf{10});
    };
    Early()[2] = [](Act& a) { a.commands.Insert(20, ChildOf{11}); };
    Early()[3] = [](Act& a) { a.commands.Insert(21, ChildOf{11}); };
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    World& world = rig->world();
    CHECK(Kids(world, 11) == std::vector<EntityId>{12});
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    CHECK(Kids(world, 10) == std::vector<EntityId>{21});
    CHECK(Kids(world, 11) == (std::vector<EntityId>{12, 20}));
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    CHECK_MESSAGE(world.Get<Children>(10) == nullptr, "a parent left with no child has no Children cell");
    CHECK(Kids(world, 11) == (std::vector<EntityId>{12, 20, 21}));
}

TEST_CASE("relationship: removing ChildOf, or despawning the child, takes it out of Children [kr-detach] [kr-child-despawn]") {
    auto rig = Start();
    Early()[1] = [](Act& a) {
        Items(a, {10});
        a.spawnChild.New(20, ChildOf{10});
        a.spawnChild.New(21, ChildOf{10});
    };
    Early()[2] = [](Act& a) { a.commands.Remove<ChildOf>(20); };
    Early()[3] = [](Act& a) { a.despawn.Entity(21); };
    World& world = rig->world();
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    CHECK(Kids(world, 10) == std::vector<EntityId>{21});
    CHECK(world.Alive(20));
    CHECK(ParentOf(world, 20) == std::nullopt);
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    CHECK(world.Get<Children>(10) == nullptr);
}

TEST_CASE("relationship: Children follows the attach order, records in one phase by record order [kr-order]") {
    auto rig = Start();
    Early()[1] = [](Act& a) {
        Items(a, {5, 10});
        // Recorded 31 first, then 30: the record order, not the id order.
        a.spawnChild.New(31, ChildOf{10});
        a.spawnChild.New(30, ChildOf{10});
    };
    Early()[2] = [](Act& a) { a.spawnChild.New(25, ChildOf{10}); };
    Early()[3] = [](Act& a) { a.commands.Insert(5, ChildOf{10}); };  // an older entity, attached last
    World& world = rig->world();
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    CHECK(Kids(world, 10) == (std::vector<EntityId>{31, 30}));
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    CHECK(Kids(world, 10) == (std::vector<EntityId>{31, 30, 25, 5}));
}

TEST_CASE("relationship: two Systems attaching in one phase follow the Plan's order [kr-order-two-systems]") {
    auto rig = Start();
    Early()[1] = [](Act& a) { Items(a, {10}); };
    // DriveSecond is declared after DriveEarly.
    Second()[2] = [](Act& a) { a.spawnChild.New(20, ChildOf{10}); };
    Early()[2] = [](Act& a) { a.spawnChild.New(30, ChildOf{10}); };
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    CHECK(Kids(rig->world(), 10) == (std::vector<EntityId>{30, 20}));
}

TEST_CASE("relationship: an Add<ChildOf> observer sees the child listed; a Remove<ChildOf> observer still sees it [kr-observer-add] [kr-observer-remove]") {
    auto rig = Start([](Registrar& r) {
        r.Observer<Add<ChildOf>, &ObserveChildAdded>({.name = "obs+ChildOf"});
        r.Observer<Remove<ChildOf>, &ObserveChildRemoved>({.name = "obs-ChildOf"});
    });
    Early()[1] = [](Act& a) {
        Items(a, {10});
        a.spawnChild.New(20, ChildOf{10});
        a.spawnChild.New(21, ChildOf{10});
    };
    Early()[2] = [](Act& a) { a.commands.Remove<ChildOf>(20); };
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    CHECK(Logged("childof+:20:listed"));
    CHECK(Logged("childof+:21:listed"));
    Log().clear();
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    CHECK(Joined() == "childof-:20>10:listed");
}

TEST_CASE("relationship: Children's own OnAdd and OnRemove, and its Add and Remove observers [kr-children-hooks] [kr-children-observers]") {
    auto rig = Start([](Registrar& r) {
        r.Hook<Children, &ChildrenAdded>(HookTrigger::OnAdd, {.name = "ChildrenAdded"});
        r.Hook<Children, &ChildrenRemoved>(HookTrigger::OnRemove, {.name = "ChildrenRemoved"});
        r.Observer<Add<Children>, &ObserveChildrenAdded>({.name = "obs+Children"});
        r.Observer<Remove<Children>, &ObserveChildrenRemoved>({.name = "obs-Children"});
    });
    Early()[1] = [](Act& a) {
        Items(a, {10});
        a.spawnChild.New(20, ChildOf{10});
        a.spawnChild.New(21, ChildOf{10});
    };
    Early()[2] = [](Act& a) { a.commands.Remove<ChildOf>(20); };
    Early()[3] = [](Act& a) { a.commands.Remove<ChildOf>(21); };
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    CHECK(Joined() == "children+:10:2 obs-children+:10");
    Log().clear();
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    CHECK(Joined().empty());
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    CHECK_MESSAGE(Joined() == "obs-children-:10 children-:10:0",
                  "the OnRemove of the last child's leaving sees an empty Children (declaration 5.3, exception 4)");
}

TEST_CASE("relationship: a parent that loses one child and gains another in one phase is not notified, whatever the ids [kr-net-diff]") {
    for (const EntityId newcomer : {EntityId{30}, EntityId{15}}) {
        CAPTURE(newcomer);
        auto rig = Start([](Registrar& r) {
            r.Hook<Children, &ChildrenAdded>(HookTrigger::OnAdd, {.name = "ChildrenAdded"});
            r.Hook<Children, &ChildrenRemoved>(HookTrigger::OnRemove, {.name = "ChildrenRemoved"});
        });
        Early()[1] = [](Act& a) {
            Items(a, {10});
            a.spawnChild.New(20, ChildOf{10});
        };
        Early()[2] = [newcomer](Act& a) {
            a.commands.Remove<ChildOf>(20);
            a.spawnChild.New(newcomer, ChildOf{10});
        };
        KERNEL_REQUIRE_RUN_OK(rig->Run());
        Log().clear();
        KERNEL_REQUIRE_RUN_OK(rig->Run());
        CHECK(Joined().empty());
        CHECK(Kids(rig->world(), 10) == std::vector<EntityId>{newcomer});
    }
}

TEST_CASE("relationship: the same parent again writes ChildOf and leaves Children unchanged [kr-children-changed]") {
    auto rig = Start([](Registrar& r) { r.AddSystem<&WatchChanges>(In("WatchChanges", "C")); });
    Early()[1] = [](Act& a) {
        Items(a, {10});
        a.spawnChild.New(20, ChildOf{10});
    };
    Early()[2] = [](Act& a) { a.commands.Insert(20, ChildOf{10}); };
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    CHECK(Joined() == "childof~:20 children~:10");
    Log().clear();
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    CHECK(Joined() == "childof~:20");
    CHECK(Kids(rig->world(), 10) == std::vector<EntityId>{20});
}

TEST_CASE("relationship: an initial value from ChildOf rests only on a ChildOf that holds [kr-initial-from-childof]") {
    auto rig = Start([](Registrar& r) {
        r.Component<Mark>({.name = "Mark"});
        r.InitialValue<Mark, &MarkFromChildOf>();
    });
    Early()[1] = [](Act& a) {
        Items(a, {10});
        a.spawnChild.New(20, ChildOf{10});
        a.spawnChild.New(21, ChildOf{99});  // 99 is not alive
    };
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    World& world = rig->world();
    REQUIRE(world.Get<Mark>(20) != nullptr);
    CHECK(world.Get<Mark>(20)->from == 10);
    CHECK(world.Get<Mark>(21) == nullptr);
}

TEST_CASE("relationship: an initial value from Children comes at the sync point of the first child [kr-initial-from-children]") {
    auto rig = Start([](Registrar& r) {
        r.Component<Crowd>({.name = "Crowd"});
        r.InitialValue<Crowd, &CrowdFromChildren>();
    });
    Early()[1] = [](Act& a) {
        Items(a, {10});
        a.spawnChild.New(20, ChildOf{10});
    };
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    REQUIRE(rig->world().Get<Crowd>(10) != nullptr);
    CHECK(rig->world().Get<Crowd>(10)->first == 20);
}

// ---- Relationships that do not hold (DI-KS 31)

TEST_CASE("relationship: a parent that is not alive, or the entity itself, does not hold, with every field recorded [kr-dead-target] [kr-self]") {
    auto rig = Start();
    Early()[1] = [](Act& a) { Items(a, {20, 21}); };
    Early()[2] = [](Act& a) {
        a.commands.Insert(20, ChildOf{99});
        a.commands.Insert(21, ChildOf{21});
    };
    World& world = rig->world();
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    const std::uint64_t epoch = world.SyncEpoch();
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    CHECK(ParentOf(world, 20) == std::nullopt);
    CHECK(ParentOf(world, 21) == std::nullopt);
    CHECK(world.RejectedRelationships() == 2U);
    const std::vector<RejectedRelationship> rejected = world.Diagnostics<RejectedRelationship>();
    REQUIRE(rejected.size() == 2U);
    const RejectedRelationship& dead = rejected[0];
    CHECK(dead.entity == 20U);
    CHECK(dead.target == 99U);
    CHECK(dead.reason == RelationshipRejectReason::TargetNotAlive);
    CHECK(dead.relationship == "ChildOf");
    CHECK(dead.emitter == "DriveEarly");
    CHECK_FALSE(dead.emitterIsHook);
    CHECK(dead.schedule == "Tick");
    CHECK(dead.step < dead.appliedAt);
    CHECK(dead.syncEpoch == epoch);
    CHECK(dead.path == RelationshipPath::SyncPoint);
    const RejectedRelationship& self = rejected[1];
    CHECK(self.entity == 21U);
    CHECK(self.target == 21U);
    CHECK(self.reason == RelationshipRejectReason::SelfReference);
}

TEST_CASE("relationship: a spawned ChildOf whose parent is not alive goes without a hook [kr-spawn-dead-target]") {
    auto rig = Start([](Registrar& r) {
        r.Hook<ChildOf, &ChildOfAdded>(HookTrigger::OnAdd, {.name = "ChildOfAdded"});
        r.Observer<Remove<ChildOf>, &ObserveChildRemoved>({.name = "obs-ChildOf"});
    });
    Early()[1] = [](Act& a) { a.spawnChild.New(20, ChildOf{99}); };
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    World& world = rig->world();
    CHECK(world.Alive(20));
    CHECK(ParentOf(world, 20) == std::nullopt);
    CHECK(Joined().empty());
    CHECK(world.RejectedRelationships() == 1U);
}

TEST_CASE("relationship: a child given a parent that is not alive loses its ChildOf, read through its old value [kr-reparent-dead]") {
    auto rig = Start([](Registrar& r) { r.Observer<Remove<ChildOf>, &ObserveChildRemoved>({.name = "obs-ChildOf"}); });
    Early()[1] = [](Act& a) {
        Items(a, {10});
        a.spawnChild.New(20, ChildOf{10});
    };
    Early()[2] = [](Act& a) { a.commands.Insert(20, ChildOf{99}); };
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    World& world = rig->world();
    CHECK(ParentOf(world, 20) == std::nullopt);
    CHECK(world.Get<Children>(10) == nullptr);
    CHECK(Joined() == "childof-:20>10:listed");
}

// ---- Linked despawn (DI-KS 32)

TEST_CASE("relationship: despawning a parent despawns its children and grandchildren [kr-linked]") {
    auto rig = Start();
    Early()[1] = [](Act& a) {
        Items(a, {10, 30});
        a.spawnChild.New(20, ChildOf{10});
        a.commands.Insert(30, ChildOf{20});
    };
    Early()[2] = [](Act& a) { a.despawn.Entity(10); };
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    REQUIRE(ParentOf(rig->world(), 30) == 20);
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    CHECK_FALSE(rig->world().Alive(10));
    CHECK_FALSE(rig->world().Alive(20));
    CHECK_FALSE(rig->world().Alive(30));
}

TEST_CASE("relationship: a chain deeper than the hook round limit is despawned in one sync point [kr-linked-deep]") {
    auto rig = Start();
    Early()[1] = [](Act& a) {
        Items(a, {100});
        for (EntityId id = 101; id <= 120; ++id) a.spawnChild.New(id, ChildOf{id - 1});
    };
    Early()[2] = [](Act& a) { a.despawn.Entity(100); };
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    REQUIRE(ParentOf(rig->world(), 120) == 119);
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    for (EntityId id = 100; id <= 120; ++id) CHECK_FALSE(rig->world().Alive(id));
}

TEST_CASE("relationship: a parent, then each child's whole subtree, depth first; explicit despawns by id [kr-linked-order]") {
    auto rig = Start([](Registrar& r) { r.Hook<Item, &ItemRemoved>(HookTrigger::OnRemove, {.name = "ItemRemoved"}); });
    // P 50 with children B 30 then A 10 (attach order, not id order); A1 40 under A, B1 20 under B; E 25 unrelated.
    Early()[1] = [](Act& a) { Items(a, {50, 10, 30, 40, 20, 25}); };
    Early()[2] = [](Act& a) {
        a.commands.Insert(30, ChildOf{50});
        a.commands.Insert(10, ChildOf{50});
        a.commands.Insert(40, ChildOf{10});
        a.commands.Insert(20, ChildOf{30});
    };
    Early()[3] = [](Act& a) {
        a.despawn.Entity(50);
        a.despawn.Entity(25);
    };
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    REQUIRE(Kids(rig->world(), 50) == (std::vector<EntityId>{30, 10}));
    Log().clear();
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    CHECK(Joined() == "rm:25 rm:50 rm:30 rm:20 rm:10 rm:40");
}

TEST_CASE("relationship: despawning one entity of a cycle ends and despawns both [kr-linked-cycle]") {
    auto rig = Start();
    Early()[1] = [](Act& a) { Items(a, {10, 11}); };
    Early()[2] = [](Act& a) {
        a.commands.Insert(10, ChildOf{11});
        a.commands.Insert(11, ChildOf{10});
    };
    Early()[3] = [](Act& a) { a.despawn.Entity(10); };
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    REQUIRE(ParentOf(rig->world(), 10) == 11);
    REQUIRE(ParentOf(rig->world(), 11) == 10);
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    CHECK_FALSE(rig->world().Alive(10));
    CHECK_FALSE(rig->world().Alive(11));
}

TEST_CASE("relationship: a weapon dropped in the phase its owner dies stays [kr-detach-then-despawn]") {
    auto rig = Start();
    Early()[1] = [](Act& a) {
        Items(a, {10});
        a.spawnChild.New(20, ChildOf{10});
    };
    Early()[2] = [](Act& a) {
        a.commands.Remove<ChildOf>(20);
        a.despawn.Entity(10);
    };
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    CHECK_FALSE(rig->world().Alive(10));
    CHECK(rig->world().Alive(20));
    CHECK(ParentOf(rig->world(), 20) == std::nullopt);
}

TEST_CASE("relationship: a weapon handed over in the phase its owner dies goes to the new owner [kr-reparent-then-despawn]") {
    auto rig = Start();
    Early()[1] = [](Act& a) {
        Items(a, {10, 11});
        a.spawnChild.New(20, ChildOf{10});
    };
    Early()[2] = [](Act& a) {
        a.despawn.Entity(10);
        a.commands.Insert(20, ChildOf{11});
    };
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    CHECK(rig->world().Alive(20));
    CHECK(Kids(rig->world(), 11) == std::vector<EntityId>{20});
}

TEST_CASE("relationship: the same parent again in the phase it dies is no detach: the child goes with it [kr-same-parent-then-despawn]") {
    auto rig = Start([](Registrar& r) { r.Hook<Item, &ItemRemoved>(HookTrigger::OnRemove, {.name = "ItemRemoved"}); });
    Early()[1] = [](Act& a) {
        Items(a, {10, 20, 30});
        a.commands.Insert(20, ChildOf{10});
    };
    // A System that sets the same ChildOf every frame, in the frame the owner dies (R-1, the user 2026-11-23).
    Early()[2] = [](Act& a) {
        a.commands.Insert(20, ChildOf{10});
        a.despawn.Entity(10);
        a.despawn.Entity(30);
    };
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    CHECK_FALSE(rig->world().Alive(10));
    CHECK_FALSE(rig->world().Alive(20));
    CHECK(rig->world().RejectedRelationships() == 0U);
    // Not rewired, so the action takes it right after its parent (depth first, DI-KS 32), before the next root
    // 30; a rewired child would go at step 2b, after every root (kernel-follow-target, the user's Q3 A).
    CHECK(LoggedWith("rm:") == (std::vector<std::string>{"rm:10", "rm:20", "rm:30"}));
}

// Kernel-follow-target (declaration 6.2): the parent lived in the window and is gone at the end, so the child
// spawned with it goes as ChildOf says (a new follower), whichever was recorded first.
TEST_CASE("relationship: a child attached to a parent despawned in the same phase goes with it [kr-despawn-and-attach]") {
    auto rig = Start([](Registrar& r) { ObserveTargetDespawned<ChildOf>(r); });
    Early()[1] = [](Act& a) { Items(a, {10}); };
    Early()[2] = [](Act& a) {
        a.despawn.Entity(10);
        a.spawnChild.New(20, ChildOf{10});
    };
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    CHECK_FALSE(rig->world().Alive(10));
    CHECK_FALSE(rig->world().Alive(20));
    CHECK(rig->world().RejectedRelationships() == 0U);
    // One TargetDespawned<ChildOf> on the child, naming the parent (declaration 3.5.3).
    CHECK(Notices() == std::vector<std::string>{"td:ChildOf:20>10"});
}

// ---- Every application keeps them (DI-KS 30)

TEST_CASE("relationship: a hook's ChildOf is applied at step 0 of the next sync point [kr-hook-queue-phase]") {
    auto rig = Start([](Registrar& r) {
        r.Hook<Item, &AttachTo10>(HookTrigger::OnAdd, {.name = "AttachTo10"});
        r.AddSystem<&ReadKidsOf10>(In("ReadKidsOf10", "C"));
    });
    // 10 gets an Item on the Host's path (no hook); 30 at stage A's sync point (its hook records the attach).
    rig->world().Insert(10, Item{10});
    Early()[1] = [](Act& a) { Items(a, {30}); };
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    CHECK(Kids(rig->world(), 10) == std::vector<EntityId>{30});
    CHECK(Logged("C-sees:1"));
}

TEST_CASE("relationship: a hook's ChildOf at the last sync point is applied by the hook rounds [kr-hook-round]") {
    auto rig = Start([](Registrar& r) { r.Hook<Item, &AttachTo10>(HookTrigger::OnAdd, {.name = "AttachTo10"}); });
    rig->world().Insert(10, Item{10});
    Late()[1] = [](Act& a) { Items(a, {40}); };
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    CHECK(Kids(rig->world(), 10) == std::vector<EntityId>{40});
}

TEST_CASE("relationship: an immediate insert of ChildOf is kept before it returns; one that does not hold returns false [kr-immediate]") {
    auto rig = Start();
    Early()[1] = [](Act& a) { Items(a, {10, 20, 21}); };
    Exclusive()[1] = [](ExclusiveWorld<>& world) -> SystemResult {
        auto held = world.Insert(20, ChildOf{10});
        REQUIRE(static_cast<bool>(held));
        CHECK(*held);
        std::size_t listed = 0;
        (void)world.Read<Children>(10, [&](const Children& c) { listed = c.size(); });
        CHECK(listed == 1U);
        auto failed = world.Insert(21, ChildOf{99});
        REQUIRE(static_cast<bool>(failed));
        CHECK_FALSE(*failed);
        return Ok();
    };
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    CHECK(Kids(rig->world(), 10) == std::vector<EntityId>{20});
    const auto rejected = rig->world().Diagnostics<RejectedRelationship>();
    REQUIRE(rejected.size() == 1U);
    CHECK(rejected[0].path == RelationshipPath::ImmediateChange);
}

TEST_CASE("relationship: the Host's direct puts keep Children and despawn linked children, without a boundary report [kr-host]") {
    auto rig = Start([](Registrar& r) { r.Hook<ChildOf, &ChildOfAdded>(HookTrigger::OnAdd, {.name = "ChildOfAdded"}); });
    World& world = rig->world();
    world.Insert(10, Item{10});
    world.Insert(20, ChildOf{10});
    world.Insert(21, ChildOf{10});
    world.Insert(30, ChildOf{21});
    CHECK(Kids(world, 10) == (std::vector<EntityId>{20, 21}));
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    // After a Run the boundary snapshots exist: a Host insert changes Children through the World API,
    // so verification does not report it at the next Run.
    world.Insert(22, ChildOf{10});
    CHECK(Kids(world, 10) == (std::vector<EntityId>{20, 21, 22}));
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    REQUIRE(world.Remove<ChildOf>(20));
    CHECK(Kids(world, 10) == (std::vector<EntityId>{21, 22}));
    REQUIRE(world.Despawn(10));
    CHECK_FALSE(world.Alive(21));
    CHECK_FALSE(world.Alive(22));
    CHECK_FALSE(world.Alive(30));
    CHECK(world.Alive(20));
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    CHECK(Joined().empty());
}

TEST_CASE("relationship: the Host putting a child before its parent leaves the relationship out [kr-host-load-order]") {
    auto rig = Start();
    World& world = rig->world();
    world.Insert(20, ChildOf{10});
    world.Insert(10, Item{10});
    CHECK(ParentOf(world, 20) == std::nullopt);
    const auto rejected = world.Diagnostics<RejectedRelationship>();
    REQUIRE(rejected.size() == 1U);
    CHECK(rejected[0].path == RelationshipPath::Host);
    CHECK(rejected[0].emitter == "Host");
    CHECK(rejected[0].schedule.empty());
    CHECK(rejected[0].step == 0U);
}


TEST_CASE("relationship: a Children that ends a phase as it began keeps its changed stamp [kr-children-unchanged-net]") {
    auto rig = Start([](Registrar& r) { r.AddSystem<&WatchChanges>(In("WatchChanges", "C")); });
    Early()[1] = [](Act& a) {
        Items(a, {10});
        a.spawnChild.New(20, ChildOf{10});
    };
    // The same child taken off and put back on the same parent in one phase: Children is [20] before and after.
    Early()[2] = [](Act& a) {
        a.commands.Remove<ChildOf>(20);
        a.commands.Insert(20, ChildOf{10});
    };
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    Log().clear();
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    CHECK(Kids(rig->world(), 10) == std::vector<EntityId>{20});
    CHECK_MESSAGE(!Logged("children~:10"), Joined());
}

TEST_CASE("relationship: attaching and detaching take a new write number of Children; a phase that ends as it began keeps it [kr-write-number]") {
    // Spec W-11 (v8-arch-gyo2-diff-write-detection): the target cell is written like any other, and put back with its
    // stamp when the phase leaves its list as it was.
    static std::vector<std::uint64_t> numbers;
    numbers.clear();
    auto rig = Start();
    Early()[1] = [](Act& a) {
        Items(a, {10});
        a.spawnChild.New(20, ChildOf{10});
    };
    Early()[2] = [](Act& a) { a.spawnChild.New(21, ChildOf{10}); };  // attach to a target that has a cell
    Early()[3] = [](Act& a) { a.commands.Remove<ChildOf>(21); };     // detach, the list stays
    Early()[4] = [](Act& a) {                                         // off and back on: [20] before and after
        a.commands.Remove<ChildOf>(20);
        a.commands.Insert(20, ChildOf{10});
    };
    for (std::uint64_t tick = 1; tick <= 4; ++tick) {
        Exclusive()[tick] = [](ExclusiveWorld<>& world) {
            numbers.push_back(world.LastWrite<Children>(10).value_or(0));
            return Ok();
        };
    }
    for (int run = 0; run < 4; ++run) KERNEL_REQUIRE_RUN_OK(rig->Run());
    REQUIRE(numbers.size() == 4);
    CHECK(numbers[0] > 0);
    CHECK(numbers[1] > numbers[0]);
    CHECK(numbers[2] > numbers[1]);
    CHECK(numbers[3] == numbers[2]);
    CHECK(Kids(rig->world(), 10) == std::vector<EntityId>{20});
}

TEST_CASE("relationship: a weapon handed over in the phase its owner dies is an overwrite, with no hook [kr-handover-while-owner-dies]") {
    auto rig = Start([](Registrar& r) {
        r.Hook<ChildOf, &ChildOfAdded>(HookTrigger::OnAdd, {.name = "ChildOfAdded"});
        r.Observer<Remove<ChildOf>, &ObserveChildRemoved>({.name = "obs-ChildOf"});
    });
    Early()[1] = [](Act& a) {
        Items(a, {10, 11});
        a.spawnChild.New(20, ChildOf{10});
    };
    Early()[2] = [](Act& a) {
        a.despawn.Entity(10);
        a.commands.Insert(20, ChildOf{11});
    };
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    Log().clear();
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    CHECK(Kids(rig->world(), 11) == std::vector<EntityId>{20});
    CHECK_MESSAGE(Joined().empty(), "the same as handing it over while the owner lives: " << Joined());
}

TEST_CASE("relationship: an immediate insert reports its own result, not one its hook round records [kr-immediate-hook-reject]") {
    auto rig = Start([](Registrar& r) { r.Hook<ChildOf, &AttachTwentyOneToNothing>(HookTrigger::OnAdd, {.name = "AttachTwentyOneToNothing"}); });
    Early()[1] = [](Act& a) { Items(a, {10, 20, 21}); };
    Exclusive()[1] = [](ExclusiveWorld<>& world) -> SystemResult {
        auto held = world.Insert(20, ChildOf{10});
        REQUIRE(static_cast<bool>(held));
        CHECK(*held);
        return Ok();
    };
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    CHECK(Kids(rig->world(), 10) == std::vector<EntityId>{20});
    CHECK(rig->world().RejectedRelationships() == 1U);
}

// ---- Restore (DI-KS 12, 32, 33)

TEST_CASE("relationship: a restore that names ChildOf and Children puts both back; the summary equals running straight [kr-restore-reparent]") {
    auto setup = [](bool reparent) {
        auto rig = Start();
        Early()[1] = [](Act& a) {
            Items(a, {10, 11});
            a.spawnChild.New(20, ChildOf{10});
        };
        Exclusive()[1] = [](ExclusiveWorld<>& world) { return Save(world); };
        if (reparent) {
            Early()[2] = [](Act& a) { a.commands.Insert(20, ChildOf{11}); };
            Exclusive()[2] = [](ExclusiveWorld<>& world) { return PutBack(world, true, true); };
        }
        KERNEL_REQUIRE_RUN_OK(rig->Run());
        KERNEL_REQUIRE_RUN_OK(rig->Run());
        return rig;
    };
    auto straight = setup(false);
    const std::string expected = Summary(straight->world());
    auto rolled = setup(true);
    CHECK(Kids(rolled->world(), 10) == std::vector<EntityId>{20});
    CHECK(rolled->world().Get<Children>(11) == nullptr);
    CHECK(Summary(rolled->world()) == expected);
}

TEST_CASE("relationship: a restore puts back the order of Children as given [kr-restore-order]") {
    auto rig = Start();
    Early()[1] = [](Act& a) {
        Items(a, {10});
        a.spawnChild.New(30, ChildOf{10});
        a.spawnChild.New(31, ChildOf{10});
    };
    Exclusive()[1] = [](ExclusiveWorld<>& world) { return Save(world); };
    Early()[2] = [](Act& a) { a.commands.Remove<ChildOf>(30); };
    Early()[3] = [](Act& a) { a.commands.Insert(30, ChildOf{10}); };
    Exclusive()[3] = [](ExclusiveWorld<>& world) { return PutBack(world, true, true); };
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    REQUIRE(Kids(rig->world(), 10) == std::vector<EntityId>{31});
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    CHECK(Kids(rig->world(), 10) == (std::vector<EntityId>{30, 31}));
}

TEST_CASE("relationship: a restore brings back a child a linked despawn took; the summary equals running straight [kr-restore-revive]") {
    auto setup = [](bool despawn) {
        auto rig = Start();
        Early()[1] = [](Act& a) {
            Items(a, {10});
            a.spawnChild.New(20, ChildOf{10});
        };
        Exclusive()[1] = [](ExclusiveWorld<>& world) { return Save(world); };
        if (despawn) {
            Early()[2] = [](Act& a) { a.despawn.Entity(10); };
            Exclusive()[2] = [](ExclusiveWorld<>& world) { return PutBack(world, true, true); };
        }
        KERNEL_REQUIRE_RUN_OK(rig->Run());
        KERNEL_REQUIRE_RUN_OK(rig->Run());
        return rig;
    };
    auto straight = setup(false);
    auto rolled = setup(true);
    CHECK(rolled->world().Alive(20));
    CHECK(Kids(rolled->world(), 10) == std::vector<EntityId>{20});
    CHECK(Summary(rolled->world()) == Summary(straight->world()));
}

TEST_CASE("relationship: a restore does not expand linked despawns [kr-restore-no-expand]") {
    auto rig = Start();
    Early()[1] = [](Act& a) { Items(a, {20}); };
    Exclusive()[1] = [](ExclusiveWorld<>& world) { return Save(world); };
    // 30 is born after the save and 20 is attached to it: the restore takes 30 away, 20 was alive then.
    Early()[2] = [](Act& a) {
        Items(a, {30});
        a.commands.Insert(20, ChildOf{30});
    };
    Exclusive()[2] = [](ExclusiveWorld<>& world) { return PutBack(world, true, true); };
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    CHECK_FALSE(rig->world().Alive(30));
    CHECK(rig->world().Alive(20));
    CHECK(ParentOf(rig->world(), 20) == std::nullopt);
}

TEST_CASE("relationship: a restore that does not name ChildOf takes the ChildOf of a child whose parent it despawns [kr-restore-unregistered-childof]") {
    auto rig = Start();
    Early()[1] = [](Act& a) { Items(a, {20}); };
    Exclusive()[1] = [](ExclusiveWorld<>& world) { return Save(world); };
    Early()[2] = [](Act& a) {
        Items(a, {30});
        a.commands.Insert(20, ChildOf{30});
    };
    Exclusive()[2] = [](ExclusiveWorld<>& world) { return PutBack(world, false, false); };
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    CHECK(rig->world().Alive(20));
    CHECK(ParentOf(rig->world(), 20) == std::nullopt);
}

TEST_CASE("relationship: a restore's ChildOf whose parent is not alive does not hold [kr-restore-rejected]") {
    auto rig = Start();
    Early()[1] = [](Act& a) {
        Items(a, {10});
        a.spawnChild.New(20, ChildOf{10});
    };
    Exclusive()[1] = [](ExclusiveWorld<>& world) { return Save(world); };
    Early()[2] = [](Act& a) { a.commands.Remove<ChildOf>(20); };
    Exclusive()[2] = [](ExclusiveWorld<>& world) -> SystemResult {
        Snapshot().childOf = {{20, ChildOf{99}}};
        Snapshot().children.clear();
        return PutBack(world, true, false);
    };
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    CHECK(ParentOf(rig->world(), 20) == std::nullopt);
    const auto rejected = rig->world().Diagnostics<RejectedRelationship>();
    REQUIRE(rejected.size() == 1U);
    CHECK(rejected[0].path == RelationshipPath::Restore);
    CHECK(rejected[0].emitter == "DriveExclusive");
}

TEST_CASE("relationship: a restore that names ChildOf but not Children keeps Children itself [kr-restore-maintain]") {
    auto rig = Start();
    Early()[1] = [](Act& a) {
        Items(a, {10, 11});
        a.spawnChild.New(20, ChildOf{10});
    };
    Exclusive()[1] = [](ExclusiveWorld<>& world) { return Save(world); };
    Early()[2] = [](Act& a) { a.commands.Insert(20, ChildOf{11}); };
    Exclusive()[2] = [](ExclusiveWorld<>& world) { return PutBack(world, true, false); };
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    CHECK(Kids(rig->world(), 10) == std::vector<EntityId>{20});
    CHECK(rig->world().Get<Children>(11) == nullptr);
}

TEST_CASE("relationship: with verification on, ChildOf and Children that disagree are reported [kr-structure-check]") {
    auto rig = Start();
    Early()[1] = [](Act& a) {
        Items(a, {10});
        a.spawnChild.New(20, ChildOf{10});
    };
    Exclusive()[1] = [](ExclusiveWorld<>& world) { return Save(world); };
    Early()[2] = [](Act& a) { a.commands.Remove<ChildOf>(20); };
    // Put back Children {20} but no ChildOf on 20: the two disagree.
    Exclusive()[2] = [](ExclusiveWorld<>& world) -> SystemResult {
        Snapshot().childOf.clear();
        return PutBack(world, true, true);
    };
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    const auto result = rig->Run();
    REQUIRE_FALSE(static_cast<bool>(result));
    CHECK_MESSAGE(result.error().Text().find("Children lists 20") != std::string::npos, result.error().Text());
}

// ---- The summary and the hash (DI-KS 33)

TEST_CASE("relationship: the same steps give the same summary [kr-summary]") {
    auto run = [] {
        auto rig = Start();
        Early()[1] = [](Act& a) {
            Items(a, {10, 11});
            a.spawnChild.New(20, ChildOf{10});
            a.spawnChild.New(21, ChildOf{10});
        };
        Early()[2] = [](Act& a) { a.commands.Insert(20, ChildOf{11}); };
        KERNEL_REQUIRE_RUN_OK(rig->Run());
        KERNEL_REQUIRE_RUN_OK(rig->Run());
        return Summary(rig->world());
    };
    CHECK(run() == run());
}

TEST_CASE("relationship: ChildOf hashes its parent; Children its count and each child in order [kr-hash]") {
    Hasher of;
    HashValue(of, ChildOf{5});
    Hasher expectedOf;
    expectedOf.U64(5);
    CHECK(std::vector<std::byte>(of.Data().begin(), of.Data().end()) ==
          std::vector<std::byte>(expectedOf.Data().begin(), expectedOf.Data().end()));

    auto rig = Start();
    Early()[1] = [](Act& a) {
        Items(a, {10, 11});
        a.spawnChild.New(31, ChildOf{10});
        a.spawnChild.New(30, ChildOf{10});
        a.spawnChild.New(40, ChildOf{11});
        a.spawnChild.New(41, ChildOf{11});
    };
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    const Children* first = rig->world().Get<Children>(10);
    const Children* second = rig->world().Get<Children>(11);
    REQUIRE(first != nullptr);
    REQUIRE(second != nullptr);
    Hasher h;
    HashValue(h, *first);
    Hasher expected;
    expected.U64(2);
    expected.U64(31);
    expected.U64(30);
    CHECK(std::vector<std::byte>(h.Data().begin(), h.Data().end()) ==
          std::vector<std::byte>(expected.Data().begin(), expected.Data().end()));
    Hasher other;
    HashValue(other, *second);
    Hasher ascending;
    ascending.U64(2);
    ascending.U64(40);
    ascending.U64(41);
    CHECK(std::vector<std::byte>(other.Data().begin(), other.Data().end()) ==
          std::vector<std::byte>(ascending.Data().begin(), ascending.Data().end()));
}

// ---- Loading (declaration 5.9): only ChildOf is saved; the order comes from the order of spawning

TEST_CASE("relationship: a load that spawns children in the saved order gives the same Children, ids kept or renumbered [kr-load]") {
    // Saved: parent 10 with children 31, 30 (that order).
    SUBCASE("with the saved ids") {
        auto rig = Start();
        Early()[1] = [](Act& a) {
            Items(a, {10});
            a.spawnChild.New(31, ChildOf{10});
            a.spawnChild.New(30, ChildOf{10});
        };
        KERNEL_REQUIRE_RUN_OK(rig->Run());
        CHECK(Kids(rig->world(), 10) == (std::vector<EntityId>{31, 30}));
    }
    SUBCASE("renumbered: the loader rewrites ChildOf::parent through its table") {
        auto rig = Start();
        Early()[1] = [](Act& a) {
            std::map<EntityId, EntityId> table;
            for (EntityId saved : {EntityId{10}, EntityId{31}, EntityId{30}}) {
                auto made = a.spawnFresh.New(Item{static_cast<std::int32_t>(saved)});
                REQUIRE(static_cast<bool>(made));
                table[saved] = *made;
            }
            a.commands.Insert(table[31], ChildOf{table[10]});
            a.commands.Insert(table[30], ChildOf{table[10]});
        };
        KERNEL_REQUIRE_RUN_OK(rig->Run());
        World& world = rig->world();
        // 1000 is the parent (saved 10); 1001 is saved 31, 1002 saved 30.
        CHECK(Kids(world, 1000) == (std::vector<EntityId>{1001, 1002}));
    }
}

// ---- Ownership (DI-KS 29)
// [kr-kernel-owned] is a compile-failure sample since v8-arch-gyo2-kernel-relationship-general (the user's Q4 (A):
// no relationship's source, ChildOf included, is an initial value target): compile_fail/RelationshipSample.cpp,
// variant REL_INITIAL_VALUE_CHILDOF.

// ---- Relationships an author declares (v8-arch-gyo2-kernel-relationship-general, DI-KS 29 to 34; declaration
// docs/architecture/target/v2/kernel-relationship-general-declaration.zh-Hant.md, section 9.1: the [krg-...] tags,
// which the krg- mutants of section 9.2 expect). The relationships below are the game's examples of the
// declaration's section 1, in the tests only: the kernel knows none of them.

namespace {

// An item in a container (Detach, many items per holder); slot is the game's data.
struct ItemIn {
    EntityId holder = 0;
    std::int32_t slot = 0;
    static constexpr RelationshipKind kRelationship{.source = "ItemIn", .target = "HeldItems"};
    static EntityId TargetOf(const ItemIn& v) noexcept { return v.holder; }
    friend bool operator==(const ItemIn&, const ItemIn&) = default;
};
inline void HashValue(Hasher& h, const ItemIn& v) {
    HashValue(h, v.holder);
    HashValue(h, v.slot);
}
using HeldItems = RelationshipTarget<ItemIn>;

// A player in a team.
struct MemberOf {
    EntityId team = 0;
    static constexpr RelationshipKind kRelationship{.source = "MemberOf", .target = "Members"};
    static EntityId TargetOf(const MemberOf& v) noexcept { return v.team; }
};
inline void HashValue(Hasher& h, const MemberOf& v) { HashValue(h, v.team); }
using Members = RelationshipTarget<MemberOf>;

// A lock on a target (released when the target is despawned).
struct Targeting {
    EntityId target = 0;
    static constexpr RelationshipKind kRelationship{.source = "Targeting", .target = "TargetedBy"};
    static EntityId TargetOf(const Targeting& v) noexcept { return v.target; }
};
inline void HashValue(Hasher& h, const Targeting& v) { HashValue(h, v.target); }
using TargetedBy = RelationshipTarget<Targeting>;

// A passenger in a seat (one passenger per seat).
struct SeatedIn {
    EntityId seat = 0;
    static constexpr RelationshipKind kRelationship{
        .source = "SeatedIn", .target = "Occupant", .sources = SourcesPerTarget::One};
    static EntityId TargetOf(const SeatedIn& v) noexcept { return v.seat; }
    friend bool operator==(const SeatedIn&, const SeatedIn&) = default;
};
inline void HashValue(Hasher& h, const SeatedIn& v) { HashValue(h, v.seat); }
using Occupant = RelationshipTarget<SeatedIn>;

// A part mounted on a weapon, despawned with it (an author's Despawn relationship).
struct MountedOn {
    EntityId weapon = 0;
    static constexpr RelationshipKind kRelationship{
        .source = "MountedOn", .target = "Mounts", .onTargetDespawn = OnTargetDespawn::Despawn};
    static EntityId TargetOf(const MountedOn& v) noexcept { return v.weapon; }
};
inline void HashValue(Hasher& h, const MountedOn& v) { HashValue(h, v.weapon); }
using Mounts = RelationshipTarget<MountedOn>;

template <class Target>
std::vector<EntityId> Sources(World& world, EntityId target) {
    const Target* list = world.Get<Target>(target);
    if (list == nullptr) return {};
    return {list->begin(), list->end()};
}
std::vector<EntityId> Held(World& world, EntityId holder) { return Sources<HeldItems>(world, holder); }

// Spawns with an ItemIn in the bundle (stage A, after DriveSecond).
using ItemSpawn = SpawnWithId<Bundle<Item, ItemIn>>;
using ItemSpawnScript = std::map<std::uint64_t, std::function<void(ItemSpawn&)>>;
ItemSpawnScript& ItemSpawns() {
    static ItemSpawnScript s;
    return s;
}
SystemResult DriveItemSpawns(ItemSpawn spawn, Res<TickCount> tick) {
    const auto found = ItemSpawns().find(tick->value);
    if (found != ItemSpawns().end()) found->second(spawn);
    return Ok();
}

// Hooks that log (a hook reads only its own entity).
std::string HolderText(const ItemIn* v) {
    return v == nullptr ? "none" : std::to_string(v->holder) + "/" + std::to_string(v->slot);
}
// An item's own despawn: "rm:<id>", with "@<holder>" while its ItemIn is still readable.
SystemResult ItemGone(HookCtx ctx, Query<Read<ItemIn>> of) {
    const ItemIn* v = of.Get<ItemIn>(ctx.Entity());
    Log().push_back("rm:" + std::to_string(ctx.Entity()) + (v == nullptr ? "" : "@" + std::to_string(v->holder)));
    return Ok();
}
SystemResult ItemInRemoved(HookCtx ctx, Query<Read<ItemIn>> of) {
    Log().push_back("item-:" + std::to_string(ctx.Entity()) + ">" + HolderText(of.Get<ItemIn>(ctx.Entity())));
    return Ok();
}
SystemResult ItemInAdded(HookCtx ctx) {
    Log().push_back("item+:" + std::to_string(ctx.Entity()));
    return Ok();
}
SystemResult MemberRemoved(HookCtx ctx) {
    Log().push_back("member-:" + std::to_string(ctx.Entity()));
    return Ok();
}
SystemResult LockRemoved(HookCtx ctx, Query<Read<Targeting>> of) {
    const Targeting* v = of.Get<Targeting>(ctx.Entity());
    Log().push_back("lock-:" + std::to_string(ctx.Entity()) + ">" + (v == nullptr ? "none" : std::to_string(v->target)));
    return Ok();
}
SystemResult SeatRemoved(HookCtx ctx) {
    Log().push_back("seat-:" + std::to_string(ctx.Entity()));
    return Ok();
}
SystemResult SeatAdded(HookCtx ctx) {
    Log().push_back("seat+:" + std::to_string(ctx.Entity()));
    return Ok();
}
SystemResult HeldAdded(HookCtx ctx) {
    Log().push_back("held+:" + std::to_string(ctx.Entity()));
    return Ok();
}
SystemResult HeldRemoved(HookCtx ctx) {
    Log().push_back("held-:" + std::to_string(ctx.Entity()));
    return Ok();
}
SystemResult TargetedAdded(HookCtx ctx) {
    Log().push_back("targeted+:" + std::to_string(ctx.Entity()));
    return Ok();
}
SystemResult TargetedRemoved(HookCtx ctx) {
    Log().push_back("targeted-:" + std::to_string(ctx.Entity()));
    return Ok();
}
// Observers read across entities.
SystemResult ObserveItemRemoved(On<Remove<ItemIn>> on, Query<Read<ItemIn>> of) {
    const EntityId item = *on.Target();
    Log().push_back("obs-item-:" + std::to_string(item) + ">" + HolderText(of.Get<ItemIn>(item)));
    return Ok();
}
SystemResult ObserveSeatRemoved(On<Remove<SeatedIn>> on, Query<Read<SeatedIn>> of, Query<Read<Occupant>> occupant) {
    const EntityId passenger = *on.Target();
    const EntityId seat = of.Get<SeatedIn>(passenger)->seat;
    const Occupant* list = occupant.Get<Occupant>(seat);
    Log().push_back("obs-seat-:" + std::to_string(passenger) + (list != nullptr && list->Contains(passenger) ? ":listed" : ":unlisted") +
                    ":" + std::to_string(list == nullptr ? 0U : list->size()));
    return Ok();
}
SystemResult WatchItems(Query<Read<ItemIn>, Changed<ItemIn>> of, Query<Read<HeldItems>, Changed<HeldItems>> held) {
    of.ForEach([](EntityId id, const ItemIn&) { Log().push_back("itemin~:" + std::to_string(id)); });
    held.ForEach([](EntityId id, const HeldItems&) { Log().push_back("held~:" + std::to_string(id)); });
    return Ok();
}
SystemResult ReadHeldOf10(Query<Read<HeldItems>> held) {
    const HeldItems* list = held.Get<HeldItems>(10);
    Log().push_back("C-sees-held:" + std::to_string(list == nullptr ? 0U : list->size()));
    return Ok();
}
// A hook that puts the entity it sees into holder 10 (its record waits for the next sync point, or the hook rounds).
SystemResult PutInto10(HookCtx ctx, Commands commands) {
    commands.Insert(ctx.Entity(), ItemIn{10, 0});
    return Ok();
}

// The four relationships, in this order (the relationship table: ChildOf, ItemIn, MemberOf, Targeting, SeatedIn),
// the item and source hooks, and the System that spawns with an ItemIn.
void Krg(Registrar& r) {
    r.Relationship<ItemIn>();
    r.Relationship<MemberOf>();
    r.Relationship<Targeting>();
    r.Relationship<SeatedIn>();
    r.Hook<Item, &ItemGone>(HookTrigger::OnRemove, {.name = "ItemGone"});
    r.Hook<ItemIn, &ItemInRemoved>(HookTrigger::OnRemove, {.name = "ItemInRemoved"});
    r.Hook<ItemIn, &ItemInAdded>(HookTrigger::OnAdd, {.name = "ItemInAdded"});
    r.Hook<MemberOf, &MemberRemoved>(HookTrigger::OnRemove, {.name = "MemberRemoved"});
    r.Hook<Targeting, &LockRemoved>(HookTrigger::OnRemove, {.name = "LockRemoved"});
    r.Hook<SeatedIn, &SeatRemoved>(HookTrigger::OnRemove, {.name = "SeatRemoved"});
    r.Hook<SeatedIn, &SeatAdded>(HookTrigger::OnAdd, {.name = "SeatAdded"});
    r.AddSystem<&DriveItemSpawns>(In("DriveItemSpawns", "A", {OrderName<"DriveSecond">{}}));
}

std::unique_ptr<Rig> StartKrg(std::function<void(Registrar&)> more = {}) {
    ItemSpawns().clear();
    return Start([more](Registrar& r) {
        Krg(r);
        if (more) more(r);
    });
}

// The state of the items, for the restore cases.
struct SavedItems {
    std::vector<EntityId> alive;
    std::vector<std::pair<EntityId, Item>> items;
    std::vector<std::pair<EntityId, ChildOf>> childOf;
    std::vector<std::pair<EntityId, Children>> children;
    std::vector<std::pair<EntityId, ItemIn>> itemIn;
};
SavedItems& ItemSnapshot() {
    static SavedItems saved;
    return saved;
}
SystemResult SaveItems(ExclusiveWorld<>& world) {
    SavedItems saved;
    saved.alive = world.Entities();
    world.ReadColumn<Item>([&](EntityId id, ChangeStamp, ChangeStamp, const Item& v) { saved.items.emplace_back(id, v); });
    world.ReadColumn<ChildOf>([&](EntityId id, ChangeStamp, ChangeStamp, const ChildOf& v) { saved.childOf.emplace_back(id, v); });
    world.ReadColumn<Children>([&](EntityId id, ChangeStamp, ChangeStamp, const Children& v) { saved.children.emplace_back(id, v); });
    world.ReadColumn<ItemIn>([&](EntityId id, ChangeStamp, ChangeStamp, const ItemIn& v) { saved.itemIn.emplace_back(id, v); });
    ItemSnapshot() = std::move(saved);
    return Ok();
}

std::vector<RejectedRelationship> Rejected(World& world) { return world.Diagnostics<RejectedRelationship>(); }

} // namespace

// ---- Declaring and registering (6.1)

TEST_CASE("relationship: an author's relationships come after ChildOf, in registration order, in ComponentIds and in the table [krg-register]") {
    // Targeting is registered before ItemIn here: the table's order is the registration order, not the names'.
    auto rig = Start([](Registrar& r) {
        r.Relationship<Targeting>();
        r.Relationship<ItemIn>();
        r.Hook<Targeting, &LockRemoved>(HookTrigger::OnRemove, {.name = "LockRemoved"});
        r.Hook<ItemIn, &ItemInRemoved>(HookTrigger::OnRemove, {.name = "ItemInRemoved"});
    });
    const FrozenRegistry& frozen = rig->built.registry->Frozen();
    CHECK(frozen.ComponentIdOf<ChildOf>() == std::optional<ComponentId>(0));
    CHECK(frozen.ComponentIdOf<Children>() == std::optional<ComponentId>(1));
    const std::optional<ComponentId> first = frozen.ComponentIdOf<Targeting>();
    REQUIRE(first.has_value());
    CHECK(*first > *frozen.ComponentIdOf<Item>());
    CHECK(frozen.ComponentIdOf<TargetedBy>() == std::optional<ComponentId>(*first + 1));
    CHECK(frozen.ComponentIdOf<ItemIn>() == std::optional<ComponentId>(*first + 2));
    CHECK(frozen.ComponentIdOf<HeldItems>() == std::optional<ComponentId>(*first + 3));
    // 10 is the target of both: its despawn detaches the Targeting sources before the ItemIn ones (the table's
    // order), though the locker's id is larger; and the kernel's ChildOf (row 0) despawns its child first.
    Early()[1] = [](Act& a) {
        Items(a, {10, 20, 30});
        a.commands.Insert(20, ItemIn{10, 1});
        a.commands.Insert(30, Targeting{10});
    };
    Early()[2] = [](Act& a) { a.despawn.Entity(10); };
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    Log().clear();
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    CHECK(Joined() == "lock-:30>10 item-:20>10/1");
}

TEST_CASE("relationship: a relationship registered in a later round is kept from then on; ChildOf is as before [krg-later-round]") {
    auto rig = Start();
    World& world = rig->world();
    world.Insert(10, Item{10});
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    REQUIRE(static_cast<bool>(rig->built.registry->Register(RegistrationOwner{"later", 9}, [](Registrar& r) { r.Relationship<ItemIn>(); })));
    REQUIRE(static_cast<bool>(rig->built.registry->BuildPlans()));
    world.Insert(20, ItemIn{10, 1});
    CHECK(Held(world, 10) == std::vector<EntityId>{20});
    Early()[2] = [](Act& a) {
        Items(a, {11});
        a.commands.Insert(20, ItemIn{11, 1});
        a.spawnChild.New(30, ChildOf{11});
    };
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    CHECK(world.Get<HeldItems>(10) == nullptr);
    CHECK(Held(world, 11) == std::vector<EntityId>{20});
    CHECK(Kids(world, 11) == std::vector<EntityId>{30});
    Early()[3] = [](Act& a) { a.despawn.Entity(11); };
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    CHECK_FALSE(world.Alive(30));
    CHECK(world.Alive(20));
    CHECK(world.Get<ItemIn>(20) == nullptr);
    CHECK(world.RejectedRelationships() == 0U);
}

// ---- The upkeep of every relationship (6.2, 6.3)

TEST_CASE("relationship: items put into a container are in its HeldItems in attach order [krg-item-in-container]") {
    auto rig = StartKrg();
    Early()[1] = [](Act& a) { Items(a, {5, 10}); };
    // Spawned with ItemIn in one phase, recorded 32, 30, 31: the record order, not the id order.
    ItemSpawns()[2] = [](ItemSpawn& spawn) {
        spawn.New(32, Item{32}, ItemIn{10, 0});
        spawn.New(30, Item{30}, ItemIn{10, 1});
        spawn.New(31, Item{31}, ItemIn{10, 2});
    };
    Early()[3] = [](Act& a) { a.commands.Insert(5, ItemIn{10, 3}); };  // an older entity, put in last
    World& world = rig->world();
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    CHECK(Held(world, 10) == (std::vector<EntityId>{32, 30, 31}));
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    CHECK(Held(world, 10) == (std::vector<EntityId>{32, 30, 31, 5}));
    CHECK(world.Get<HeldItems>(5) == nullptr);
    CHECK(world.RejectedRelationships() == 0U);
}

TEST_CASE("relationship: the same holder again writes the new slot; HeldItems keeps its order and its stamp [krg-same-target-new-data]") {
    auto rig = StartKrg([](Registrar& r) { r.AddSystem<&WatchItems>(In("WatchItems", "C")); });
    Early()[1] = [](Act& a) {
        Items(a, {10, 20, 21});
        a.commands.Insert(20, ItemIn{10, 1});
        a.commands.Insert(21, ItemIn{10, 3});
    };
    Early()[2] = [](Act& a) { a.commands.Insert(20, ItemIn{10, 7}); };
    World& world = rig->world();
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    const auto stamps = world.Stamps<HeldItems>(10);
    REQUIRE(stamps.has_value());
    Log().clear();
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    REQUIRE(world.Get<ItemIn>(20) != nullptr);
    CHECK(world.Get<ItemIn>(20)->slot == 7);
    CHECK_MESSAGE(Joined() == "itemin~:20", "Changed<ItemIn> of 20 only; no OnRemove, no OnAdd, HeldItems unchanged: " << Joined());
    CHECK(Held(world, 10) == (std::vector<EntityId>{20, 21}));
    CHECK(world.Stamps<HeldItems>(10) == stamps);
}

TEST_CASE("relationship: an item moved from one container to another leaves one and comes last in the other [krg-move-container]") {
    auto rig = StartKrg();
    Early()[1] = [](Act& a) {
        Items(a, {10, 11, 20, 21, 22});
        a.commands.Insert(20, ItemIn{10, 1});
        a.commands.Insert(21, ItemIn{10, 2});
        a.commands.Insert(22, ItemIn{11, 1});
    };
    Early()[2] = [](Act& a) { a.commands.Insert(20, ItemIn{11, 5}); };
    Early()[3] = [](Act& a) { a.commands.Insert(21, ItemIn{11, 6}); };
    World& world = rig->world();
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    CHECK(Held(world, 10) == std::vector<EntityId>{21});
    CHECK(Held(world, 11) == (std::vector<EntityId>{22, 20}));
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    CHECK_MESSAGE(world.Get<HeldItems>(10) == nullptr, "a container left with no item has no HeldItems cell");
    CHECK(Held(world, 11) == (std::vector<EntityId>{22, 20, 21}));
    REQUIRE(world.Get<ItemIn>(21) != nullptr);
    CHECK(*world.Get<ItemIn>(21) == ItemIn{11, 6});
}

// ---- A despawned target (6.4)

TEST_CASE("relationship: despawning a container leaves its items, each told once by its OnRemove and its observer [krg-detach-on-target-despawn]") {
    auto rig = StartKrg([](Registrar& r) { r.Observer<Remove<ItemIn>, &ObserveItemRemoved>({.name = "obs-ItemIn"}); });
    Early()[1] = [](Act& a) {
        Items(a, {10, 11, 20, 21, 22});
        a.commands.Insert(21, ItemIn{10, 7});
        a.commands.Insert(20, ItemIn{10, 3});
        a.commands.Insert(22, ItemIn{11, 1});
    };
    Early()[2] = [](Act& a) { a.despawn.Entity(10); };
    World& world = rig->world();
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    REQUIRE(Held(world, 10) == (std::vector<EntityId>{21, 20}));
    Log().clear();
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    CHECK_FALSE(world.Alive(10));
    CHECK(world.Alive(20));
    CHECK(world.Alive(21));
    CHECK(world.Get<ItemIn>(20) == nullptr);
    CHECK(world.Get<ItemIn>(21) == nullptr);
    CHECK(Held(world, 11) == std::vector<EntityId>{22});
    CHECK(Joined() == "rm:10 obs-item-:21>10/7 item-:21>10/7 obs-item-:20>10/3 item-:20>10/3");
    CHECK(world.RejectedRelationships() == 0U);
}

TEST_CASE("relationship: a lock on a target that is despawned is released [krg-lock-released]") {
    auto rig = StartKrg();
    Early()[1] = [](Act& a) {
        Items(a, {10, 30});
        a.commands.Insert(30, Targeting{10});
    };
    Early()[2] = [](Act& a) { a.despawn.Entity(10); };
    World& world = rig->world();
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    REQUIRE(Sources<TargetedBy>(world, 10) == std::vector<EntityId>{30});
    Log().clear();
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    CHECK(world.Alive(30));
    CHECK(world.Get<Targeting>(30) == nullptr);
    CHECK(Joined() == "rm:10 lock-:30>10");
}

TEST_CASE("relationship: a despawned locker leaves its target's TargetedBy; the last one takes the cell [krg-source-despawn]") {
    auto rig = StartKrg();
    Early()[1] = [](Act& a) {
        Items(a, {10, 30, 31});
        a.commands.Insert(30, Targeting{10});
        a.commands.Insert(31, Targeting{10});
    };
    Early()[2] = [](Act& a) { a.despawn.Entity(30); };
    Early()[3] = [](Act& a) { a.despawn.Entity(31); };
    World& world = rig->world();
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    CHECK(Sources<TargetedBy>(world, 10) == (std::vector<EntityId>{30, 31}));
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    CHECK(Sources<TargetedBy>(world, 10) == std::vector<EntityId>{31});
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    CHECK(world.Alive(10));
    CHECK(world.Get<TargetedBy>(10) == nullptr);
}

TEST_CASE("relationship: a team lists its members in join order; one leaves; the team disbands and no one keeps MemberOf [krg-team-reverse]") {
    auto rig = StartKrg();
    Early()[1] = [](Act& a) {
        Items(a, {10, 20, 21, 22});
        a.commands.Insert(22, MemberOf{10});
        a.commands.Insert(20, MemberOf{10});
        a.commands.Insert(21, MemberOf{10});
    };
    Early()[2] = [](Act& a) { a.commands.Remove<MemberOf>(20); };
    Early()[3] = [](Act& a) { a.despawn.Entity(10); };
    World& world = rig->world();
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    CHECK(Sources<Members>(world, 10) == (std::vector<EntityId>{22, 20, 21}));
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    CHECK(Sources<Members>(world, 10) == (std::vector<EntityId>{22, 21}));
    Log().clear();
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    for (EntityId player : {EntityId{20}, EntityId{21}, EntityId{22}}) {
        CAPTURE(player);
        CHECK(world.Alive(player));
        CHECK(world.Get<MemberOf>(player) == nullptr);
    }
    CHECK(Joined() == "rm:10 member-:22 member-:21");
}

TEST_CASE("relationship: an item moved out of a container the same System despawns is moved, not taken out and put back [krg-detach-q3]") {
    auto rig = StartKrg();
    Early()[1] = [](Act& a) {
        Items(a, {10, 11, 20});
        a.commands.Insert(20, ItemIn{10, 1});
    };
    Early()[2] = [](Act& a) {
        a.commands.Insert(20, ItemIn{11, 4});
        a.despawn.Entity(10);
    };
    World& world = rig->world();
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    Log().clear();
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    CHECK(Held(world, 11) == std::vector<EntityId>{20});
    REQUIRE(world.Get<ItemIn>(20) != nullptr);
    CHECK(*world.Get<ItemIn>(20) == ItemIn{11, 4});
    CHECK_MESSAGE(Joined() == "rm:10", "no OnRemove and no OnAdd of ItemIn: " << Joined());
}

TEST_CASE("relationship: despawning an entity that is a parent and a holder: itself, then its children's subtrees, then its items [krg-mixed-actions]") {
    auto rig = StartKrg();
    // The item's id is smaller than the child's: the order is the actions', not the ids'.
    Early()[1] = [](Act& a) {
        Items(a, {10, 20, 30, 31});
        a.commands.Insert(20, ItemIn{10, 1});
        a.commands.Insert(30, ChildOf{10});
        a.commands.Insert(31, ChildOf{30});
    };
    Early()[2] = [](Act& a) { a.despawn.Entity(10); };
    World& world = rig->world();
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    Log().clear();
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    CHECK_FALSE(world.Alive(30));
    CHECK_FALSE(world.Alive(31));
    CHECK(world.Alive(20));
    CHECK(world.Get<ItemIn>(20) == nullptr);
    CHECK(Joined() == "rm:10 rm:30 rm:31 item-:20>10/1");
}

TEST_CASE("relationship: a child that is also an item of its parent is despawned whole, with no OnRemove of ItemIn of its own after [krg-source-in-two-kinds]") {
    auto rig = StartKrg();
    Early()[1] = [](Act& a) {
        Items(a, {10, 20});
        a.commands.Insert(20, ChildOf{10});
        a.commands.Insert(20, ItemIn{10, 2});
    };
    Early()[2] = [](Act& a) { a.despawn.Entity(10); };
    World& world = rig->world();
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    Log().clear();
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    CHECK_FALSE(world.Alive(20));
    CHECK_MESSAGE(Joined() == "rm:10 rm:20@10 item-:20>10/2",
                  "20's despawn reads its ItemIn, and nothing comes after it: " << Joined());
}

TEST_CASE("relationship: an item despawned in the phase its container is gets its own despawn's notices only, whatever the ids [krg-source-own-despawn]") {
    for (const EntityId item : {EntityId{5}, EntityId{20}}) {
        CAPTURE(item);
        auto rig = StartKrg();
        Early()[1] = [item](Act& a) {
            Items(a, {10, item});
            a.commands.Insert(item, ItemIn{10, 1});
        };
        Early()[2] = [item](Act& a) {
            a.despawn.Entity(10);
            a.despawn.Entity(item);
        };
        KERNEL_REQUIRE_RUN_OK(rig->Run());
        Log().clear();
        KERNEL_REQUIRE_RUN_OK(rig->Run());
        const std::string own = "rm:" + std::to_string(item) + "@10 item-:" + std::to_string(item) + ">10/1";
        CHECK(Joined() == (item < 10 ? own + " rm:10" : "rm:10 " + own));
        CHECK_FALSE(rig->world().Alive(item));
    }
}

TEST_CASE("relationship: a child with a despawn of its own in the phase its parent is despawned goes with its parent, in attach order [krg-linked-own-despawn]") {
    auto rig = Start([](Registrar& r) { r.Hook<Item, &ItemRemoved>(HookTrigger::OnRemove, {.name = "ItemRemoved"}); });
    // P 10 with children 30 then 20 (attach order, not id order); only 30 is despawned by a record of its own too.
    Early()[1] = [](Act& a) { Items(a, {10, 30, 20}); };
    Early()[2] = [](Act& a) {
        a.commands.Insert(30, ChildOf{10});
        a.commands.Insert(20, ChildOf{10});
    };
    Early()[3] = [](Act& a) {
        a.despawn.Entity(10);
        a.despawn.Entity(30);
    };
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    REQUIRE(Kids(rig->world(), 10) == (std::vector<EntityId>{30, 20}));
    Log().clear();
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    // The linked despawn takes 30 in its place in 10's subtree, not later as its own record's root.
    CHECK(Joined() == "rm:10 rm:30 rm:20");
    CHECK_FALSE(rig->world().Alive(10));
    CHECK_FALSE(rig->world().Alive(20));
    CHECK_FALSE(rig->world().Alive(30));
}

TEST_CASE("relationship: two relationships attached and detached in one phase each hold, one after the other in table order [krg-two-kinds-one-phase]") {
    auto rig = StartKrg([](Registrar& r) {
        r.Hook<HeldItems, &HeldAdded>(HookTrigger::OnAdd, {.name = "HeldAdded"});
        r.Hook<HeldItems, &HeldRemoved>(HookTrigger::OnRemove, {.name = "HeldRemoved"});
        r.Hook<TargetedBy, &TargetedAdded>(HookTrigger::OnAdd, {.name = "TargetedAdded"});
        r.Hook<TargetedBy, &TargetedRemoved>(HookTrigger::OnRemove, {.name = "TargetedRemoved"});
    });
    // The locker's ids are smaller than the items': the order of the target cells is the table's (ItemIn before Targeting).
    Early()[1] = [](Act& a) {
        Items(a, {10, 11, 5, 6, 20, 21});
        a.commands.Insert(20, ItemIn{10, 1});
        a.commands.Insert(5, Targeting{10});
    };
    Early()[2] = [](Act& a) {
        a.commands.Remove<ItemIn>(20);
        a.commands.Remove<Targeting>(5);
        a.commands.Insert(6, Targeting{11});
        a.commands.Insert(21, ItemIn{11, 1});
    };
    World& world = rig->world();
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    Log().clear();
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    CHECK(world.Get<HeldItems>(10) == nullptr);
    CHECK(world.Get<TargetedBy>(10) == nullptr);
    CHECK(Held(world, 11) == std::vector<EntityId>{21});
    CHECK(Sources<TargetedBy>(world, 11) == std::vector<EntityId>{6});
    CHECK(Joined() == "lock-:5>10 item-:20>10/1 held-:10 targeted-:10 held+:11 targeted+:11 item+:21");
}

TEST_CASE("relationship: an author's Despawn relationship despawns its sources with their target, depth first [krg-author-despawn]") {
    auto rig = StartKrg([](Registrar& r) { r.Relationship<MountedOn>(); });
    // 30 is mounted on 20, 31 on 30; 20 is also an item of 10 (Detach): despawning 20 takes 30 and 31, not 10.
    Early()[1] = [](Act& a) {
        Items(a, {10, 20, 30, 31});
        a.commands.Insert(20, ItemIn{10, 1});
        a.commands.Insert(30, MountedOn{20});
        a.commands.Insert(31, MountedOn{30});
    };
    Early()[2] = [](Act& a) { a.despawn.Entity(20); };
    World& world = rig->world();
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    REQUIRE(Sources<Mounts>(world, 20) == std::vector<EntityId>{30});
    Log().clear();
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    CHECK_FALSE(world.Alive(20));
    CHECK_FALSE(world.Alive(30));
    CHECK_FALSE(world.Alive(31));
    CHECK(world.Alive(10));
    CHECK(world.Get<HeldItems>(10) == nullptr);
    CHECK(Joined() == "rm:20@10 item-:20>10/1 rm:30 rm:31");
}

// ---- Relationships that do not hold (6.6)

TEST_CASE("relationship: an author's relationship naming an entity that is not alive, or itself, does not hold, recorded with its name [krg-dead-target] [krg-self]") {
    auto rig = StartKrg();
    Early()[1] = [](Act& a) { Items(a, {20, 21}); };
    Early()[2] = [](Act& a) {
        a.commands.Insert(20, ItemIn{99, 1});
        a.commands.Insert(21, Targeting{21});
    };
    World& world = rig->world();
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    CHECK(world.Get<ItemIn>(20) == nullptr);
    CHECK(world.Get<Targeting>(21) == nullptr);
    CHECK(world.Get<TargetedBy>(21) == nullptr);
    const std::vector<RejectedRelationship> rejected = Rejected(world);
    REQUIRE(rejected.size() == 2U);
    CHECK(rejected[0].entity == 20U);
    CHECK(rejected[0].target == 99U);
    CHECK(rejected[0].reason == RelationshipRejectReason::TargetNotAlive);
    CHECK(rejected[0].relationship == "ItemIn");
    CHECK(rejected[0].path == RelationshipPath::SyncPoint);
    CHECK(rejected[1].entity == 21U);
    CHECK(rejected[1].reason == RelationshipRejectReason::SelfReference);
    CHECK(rejected[1].relationship == "Targeting");
}

// ---- Every application keeps them (6.3)

TEST_CASE("relationship: a hook's ItemIn is applied at step 0 of the next sync point [krg-hook-queue-phase]") {
    auto rig = StartKrg([](Registrar& r) {
        r.Hook<Item, &PutInto10>(HookTrigger::OnAdd, {.name = "PutInto10"});
        r.AddSystem<&ReadHeldOf10>(In("ReadHeldOf10", "C"));
    });
    rig->world().Insert(10, Item{10});  // the Host's path: no hook
    Early()[1] = [](Act& a) { Items(a, {30}); };
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    CHECK(Held(rig->world(), 10) == std::vector<EntityId>{30});
    CHECK(Logged("C-sees-held:1"));
}

TEST_CASE("relationship: a hook's ItemIn at the last sync point is applied by the hook rounds [krg-hook-round]") {
    auto rig = StartKrg([](Registrar& r) { r.Hook<Item, &PutInto10>(HookTrigger::OnAdd, {.name = "PutInto10"}); });
    rig->world().Insert(10, Item{10});
    Late()[1] = [](Act& a) { Items(a, {40}); };
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    CHECK(Held(rig->world(), 10) == std::vector<EntityId>{40});
}

TEST_CASE("relationship: an immediate ItemIn is kept before it returns, one that does not hold returns false; a container despawned now leaves its item [krg-immediate]") {
    auto rig = StartKrg();
    Early()[1] = [](Act& a) { Items(a, {10, 11, 20, 21}); };
    Exclusive()[1] = [](ExclusiveWorld<>& world) -> SystemResult {
        auto held = world.Insert(20, ItemIn{10, 1});
        REQUIRE(static_cast<bool>(held));
        CHECK(*held);
        std::size_t listed = 0;
        (void)world.Read<HeldItems>(10, [&](const HeldItems& h) { listed = h.size(); });
        CHECK(listed == 1U);
        auto failed = world.Insert(21, ItemIn{99, 1});
        REQUIRE(static_cast<bool>(failed));
        CHECK_FALSE(*failed);
        auto put = world.Insert(21, ItemIn{11, 2});
        REQUIRE(static_cast<bool>(put));
        CHECK(*put);
        auto gone = world.Despawn(11);
        REQUIRE(static_cast<bool>(gone));
        CHECK(*gone);
        return Ok();
    };
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    World& world = rig->world();
    CHECK(Held(world, 10) == std::vector<EntityId>{20});
    CHECK(world.Alive(21));
    CHECK(world.Get<ItemIn>(21) == nullptr);
    CHECK(Joined() == "item+:20 item+:21 rm:11 item-:21>11/2");
    const auto rejected = Rejected(world);
    REQUIRE(rejected.size() == 1U);
    CHECK(rejected[0].path == RelationshipPath::ImmediateChange);
    CHECK(rejected[0].relationship == "ItemIn");
}

TEST_CASE("relationship: the Host's puts keep HeldItems; its despawn of a container leaves the items, without a hook [krg-host]") {
    auto rig = StartKrg();
    World& world = rig->world();
    world.Insert(10, Item{10});
    world.Insert(20, ItemIn{10, 1});
    world.Insert(21, ItemIn{10, 2});
    CHECK(Held(world, 10) == (std::vector<EntityId>{20, 21}));
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    // After a Run the boundary snapshots exist: the Host's puts change HeldItems through the World API.
    world.Insert(22, ItemIn{10, 3});
    world.Insert(21, ItemIn{10, 5});
    CHECK(world.Get<ItemIn>(21)->slot == 5);
    CHECK(Held(world, 10) == (std::vector<EntityId>{20, 21, 22}));
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    REQUIRE(world.Remove<ItemIn>(20));
    CHECK(Held(world, 10) == (std::vector<EntityId>{21, 22}));
    REQUIRE(world.Despawn(10));
    CHECK(world.Alive(21));
    CHECK(world.Alive(22));
    CHECK(world.Get<ItemIn>(21) == nullptr);
    CHECK(world.Get<ItemIn>(22) == nullptr);
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    CHECK(Joined().empty());
}

// ---- Restore (6.3, 6.4)

TEST_CASE("relationship: a restore that names Children but not HeldItems puts Children back as given and keeps HeldItems itself [krg-restore-per-kind]") {
    auto rig = StartKrg();
    Early()[1] = [](Act& a) {
        Items(a, {10, 11, 20, 30});
        a.commands.Insert(20, ItemIn{10, 1});
        a.commands.Insert(30, ChildOf{10});
    };
    Exclusive()[1] = [](ExclusiveWorld<>& world) { return SaveItems(world); };
    Early()[2] = [](Act& a) {
        a.commands.Insert(20, ItemIn{11, 1});
        a.commands.Insert(30, ChildOf{11});
    };
    Exclusive()[2] = [](ExclusiveWorld<>& world) -> SystemResult {
        RestoreSet set;
        set.Alive(ItemSnapshot().alive);
        set.Column<Item>(ItemSnapshot().items);
        set.Column<ChildOf>(ItemSnapshot().childOf);
        set.Column<Children>(ItemSnapshot().children);
        set.Column<ItemIn>(ItemSnapshot().itemIn);
        return world.Restore(std::move(set));
    };
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    World& world = rig->world();
    CHECK(Held(world, 10) == std::vector<EntityId>{20});
    CHECK(world.Get<HeldItems>(11) == nullptr);
    CHECK(Kids(world, 10) == std::vector<EntityId>{30});
    CHECK(world.Get<Children>(11) == nullptr);
}

TEST_CASE("relationship: a restore that despawns a container takes the ItemIn of an item it leaves [krg-restore-target-gone]") {
    auto rig = StartKrg();
    Early()[1] = [](Act& a) { Items(a, {20}); };
    Exclusive()[1] = [](ExclusiveWorld<>& world) { return SaveItems(world); };
    // 10 is born after the save and 20 is put into it: the restore takes 10 away, 20 was alive then.
    Early()[2] = [](Act& a) {
        Items(a, {10});
        a.commands.Insert(20, ItemIn{10, 1});
    };
    Exclusive()[3] = [](ExclusiveWorld<>& world) -> SystemResult {
        RestoreSet set;
        set.Alive(ItemSnapshot().alive);
        set.Column<Item>(ItemSnapshot().items);
        return world.Restore(std::move(set));
    };
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    REQUIRE(Held(rig->world(), 10) == std::vector<EntityId>{20});
    Log().clear();
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    World& world = rig->world();
    CHECK_FALSE(world.Alive(10));
    CHECK(world.Alive(20));
    CHECK(world.Get<ItemIn>(20) == nullptr);
    CHECK(Joined() == "rm:10 item-:20>10/1");
}

// ---- Loading (6.8): only ItemIn is saved; HeldItems comes from the order the sources are put back

TEST_CASE("relationship: a load that puts the items back in the saved order gives the same HeldItems, by the Host or in one phase [krg-load]") {
    // Saved: container 10 holding 31, 30 (that order; 30 was put in first, taken out and put back).
    auto saved = StartKrg();
    Early()[1] = [](Act& a) {
        Items(a, {10, 30, 31});
        a.commands.Insert(30, ItemIn{10, 1});
        a.commands.Insert(31, ItemIn{10, 2});
    };
    Early()[2] = [](Act& a) {
        Items(a, {11});
        a.commands.Insert(30, ItemIn{11, 0});
    };
    Early()[3] = [](Act& a) { a.commands.Insert(30, ItemIn{10, 1}); };
    for (int run = 0; run < 3; ++run) KERNEL_REQUIRE_RUN_OK(saved->Run());
    const std::vector<EntityId> order = Held(saved->world(), 10);
    REQUIRE(order == (std::vector<EntityId>{31, 30}));
    // The save: each item's ItemIn in its holder's order.
    std::vector<std::pair<EntityId, ItemIn>> file;
    for (EntityId item : order) file.emplace_back(item, *saved->world().Get<ItemIn>(item));
    SUBCASE("the Host puts the holder, then the items") {
        auto rig = StartKrg();
        World& world = rig->world();
        world.Insert(10, Item{10});
        for (const auto& [item, in] : file) world.Insert(item, in);
        CHECK(Held(world, 10) == order);
    }
    SUBCASE("spawned in one phase, the items after the holder") {
        auto rig = StartKrg();
        Early()[1] = [](Act& a) { Items(a, {10}); };
        ItemSpawns()[1] = [file](ItemSpawn& spawn) {
            for (const auto& [item, in] : file) spawn.New(item, Item{static_cast<std::int32_t>(item)}, in);
        };
        KERNEL_REQUIRE_RUN_OK(rig->Run());
        CHECK(Held(rig->world(), 10) == order);
    }
}

// ---- One source per target (6.5, the user's Q1 (A))

TEST_CASE("relationship: a passenger sitting in a taken seat replaces the one there, who is told while still listed [krg-one-replace]") {
    auto rig = StartKrg([](Registrar& r) { r.Observer<Remove<SeatedIn>, &ObserveSeatRemoved>({.name = "obs-SeatedIn"}); });
    Early()[1] = [](Act& a) {
        Items(a, {10, 20, 21});
        a.commands.Insert(20, SeatedIn{10});
    };
    Early()[2] = [](Act& a) { a.commands.Insert(21, SeatedIn{10}); };
    World& world = rig->world();
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    REQUIRE(Sources<Occupant>(world, 10) == std::vector<EntityId>{20});
    Log().clear();
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    CHECK_MESSAGE(Joined() == "obs-seat-:20:listed:1 seat-:20 seat+:21", "20's OnRemove once, the seat listing 20 only: " << Joined());
    CHECK(world.Get<SeatedIn>(20) == nullptr);
    CHECK(world.Alive(20));
    CHECK(Sources<Occupant>(world, 10) == std::vector<EntityId>{21});
    CHECK(world.RejectedRelationships() == 0U);
}

TEST_CASE("relationship: two new passengers sitting in one seat in one phase: the later record sits, the other goes unseen and recorded [krg-one-same-phase]") {
    auto rig = StartKrg();
    Early()[1] = [](Act& a) { Items(a, {10, 22, 23}); };
    // Recorded 23 first, then 22: the later record sits, whatever the ids.
    Early()[2] = [](Act& a) {
        a.commands.Insert(23, SeatedIn{10});
        a.commands.Insert(22, SeatedIn{10});
    };
    World& world = rig->world();
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    Log().clear();
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    CHECK(Sources<Occupant>(world, 10) == std::vector<EntityId>{22});
    CHECK(world.Get<SeatedIn>(23) == nullptr);
    CHECK_MESSAGE(Joined() == "seat+:22", "no OnAdd and no OnRemove of 23: " << Joined());
    const auto rejected = Rejected(world);
    REQUIRE(rejected.size() == 1U);
    CHECK(rejected[0].entity == 23U);
    CHECK(rejected[0].target == 10U);
    CHECK(rejected[0].reason == RelationshipRejectReason::Displaced);
    CHECK(rejected[0].relationship == "SeatedIn");
    CHECK(rejected[0].path == RelationshipPath::SyncPoint);
    CHECK(rejected[0].emitter == "DriveEarly");
}

TEST_CASE("relationship: a passenger who changes seats and is replaced in the new seat in one phase is told, and leaves the old seat [krg-one-repointed-displaced]") {
    auto rig = StartKrg([](Registrar& r) { r.Observer<Remove<SeatedIn>, &ObserveSeatRemoved>({.name = "obs-SeatedIn"}); });
    Early()[1] = [](Act& a) {
        Items(a, {10, 11, 20, 21});
        a.commands.Insert(20, SeatedIn{11});
    };
    // 20 moves from 11 to 10; 21 sits in 10 with a later record.
    Early()[2] = [](Act& a) {
        a.commands.Insert(20, SeatedIn{10});
        a.commands.Insert(21, SeatedIn{10});
    };
    World& world = rig->world();
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    Log().clear();
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    CHECK_MESSAGE(Joined() == "obs-seat-:20:listed:1 seat-:20 seat+:21", "20 had its OnAdd: its OnRemove runs once: " << Joined());
    CHECK(world.Get<SeatedIn>(20) == nullptr);
    CHECK(world.Get<Occupant>(11) == nullptr);
    CHECK(Sources<Occupant>(world, 10) == std::vector<EntityId>{21});
    CHECK(world.RejectedRelationships() == 0U);
}

TEST_CASE("relationship: the Host's seat replaces the one there and records it; a restore keeps the larger id and records the other [krg-one-host] [krg-one-restore]") {
    SUBCASE("the Host") {
        auto rig = StartKrg();
        World& world = rig->world();
        world.Insert(10, Item{10});
        world.Insert(30, SeatedIn{10});
        world.Insert(31, SeatedIn{10});
        CHECK(Sources<Occupant>(world, 10) == std::vector<EntityId>{31});
        CHECK(world.Get<SeatedIn>(30) == nullptr);
        CHECK(world.Alive(30));
        const auto rejected = Rejected(world);
        REQUIRE(rejected.size() == 1U);
        CHECK(rejected[0].entity == 30U);
        CHECK(rejected[0].target == 10U);
        CHECK(rejected[0].reason == RelationshipRejectReason::Displaced);
        CHECK(rejected[0].path == RelationshipPath::Host);
        CHECK(rejected[0].emitter == "Host");
        KERNEL_REQUIRE_RUN_OK(rig->Run());
        CHECK(Joined().empty());
    }
    SUBCASE("a restore that does not name Occupant, with two passengers for one seat") {
        auto rig = StartKrg();
        Early()[1] = [](Act& a) { Items(a, {10, 20, 21}); };
        Exclusive()[1] = [](ExclusiveWorld<>& world) { return SaveItems(world); };
        Exclusive()[2] = [](ExclusiveWorld<>& world) -> SystemResult {
            RestoreSet set;
            set.Alive(ItemSnapshot().alive);
            set.Column<Item>(ItemSnapshot().items);
            set.Column<SeatedIn>({{21, SeatedIn{10}}, {20, SeatedIn{10}}});
            return world.Restore(std::move(set));
        };
        KERNEL_REQUIRE_RUN_OK(rig->Run());
        Log().clear();
        KERNEL_REQUIRE_RUN_OK(rig->Run());
        World& world = rig->world();
        CHECK(Sources<Occupant>(world, 10) == std::vector<EntityId>{21});
        CHECK(world.Get<SeatedIn>(20) == nullptr);
        CHECK_MESSAGE(Joined() == "seat+:21", Joined());
        const auto rejected = Rejected(world);
        REQUIRE(rejected.size() == 1U);
        CHECK(rejected[0].entity == 20U);
        CHECK(rejected[0].reason == RelationshipRejectReason::Displaced);
        CHECK(rejected[0].path == RelationshipPath::Restore);
    }
}

// ---- The summary (6.8) and the structure check (6.3)

TEST_CASE("relationship: the same steps with author relationships give the same summary [krg-summary]") {
    auto run = [] {
        auto rig = StartKrg();
        Early()[1] = [](Act& a) {
            Items(a, {10, 11, 20, 21, 22, 30});
            a.commands.Insert(21, ItemIn{10, 1});
            a.commands.Insert(20, ItemIn{10, 2});
            a.commands.Insert(22, MemberOf{11});
            a.commands.Insert(30, SeatedIn{11});
        };
        Early()[2] = [](Act& a) {
            a.commands.Insert(21, ItemIn{11, 4});
            a.commands.Insert(20, ItemIn{10, 9});
            a.commands.Insert(22, Targeting{20});
            a.commands.Insert(20, SeatedIn{11});
        };
        KERNEL_REQUIRE_RUN_OK(rig->Run());
        KERNEL_REQUIRE_RUN_OK(rig->Run());
        return Summary(rig->world());
    };
    const std::string first = run();
    CHECK(first == run());
}

TEST_CASE("relationship: with verification on, an author's source and target that disagree, or a one-to-one target listing two, are reported [krg-structure-check]") {
    SUBCASE("ItemIn and HeldItems that disagree") {
        auto rig = StartKrg();
        Early()[1] = [](Act& a) {
            Items(a, {10, 20});
            a.commands.Insert(20, ItemIn{10, 1});
        };
        // Put back HeldItems {20} but no ItemIn on 20.
        Exclusive()[2] = [](ExclusiveWorld<>& world) -> SystemResult {
            HeldItems copy;
            (void)world.Read<HeldItems>(10, [&](const HeldItems& held) { copy = held; });
            RestoreSet set;
            set.Column<ItemIn>({});
            set.Column<HeldItems>({{10, copy}});
            return world.Restore(std::move(set));
        };
        KERNEL_REQUIRE_RUN_OK(rig->Run());
        const auto result = rig->Run();
        REQUIRE_FALSE(static_cast<bool>(result));
        const std::string text = result.error().Text();
        CHECK_MESSAGE(text.find("HeldItems lists 20, whose ItemIn does not name it") != std::string::npos, text);
    }
    SUBCASE("an Occupant given two passengers") {
        auto rig = StartKrg();
        Early()[1] = [](Act& a) {
            Items(a, {10, 20, 21});
            a.commands.Insert(20, ItemIn{10, 1});
            a.commands.Insert(21, ItemIn{10, 2});
        };
        // A RestoreSet that breaks R-2 premise 8: an Occupant listing 20 and 21 (copied from a HeldItems), and both
        // passengers naming that seat.
        Exclusive()[2] = [](ExclusiveWorld<>& world) -> SystemResult {
            HeldItems two;
            (void)world.Read<HeldItems>(10, [&](const HeldItems& held) { two = held; });
            Occupant both;
            static_cast<Detail::SourceList&>(both) = static_cast<const Detail::SourceList&>(two);
            RestoreSet set;
            set.Column<SeatedIn>({{20, SeatedIn{10}}, {21, SeatedIn{10}}});
            set.Column<Occupant>({{10, both}});
            return world.Restore(std::move(set));
        };
        KERNEL_REQUIRE_RUN_OK(rig->Run());
        const auto result = rig->Run();
        REQUIRE_FALSE(static_cast<bool>(result));
        const std::string text = result.error().Text();
        CHECK_MESSAGE(text.find("Occupant lists 2 sources, and it takes one") != std::string::npos, text);
    }
}

// ---- Q3 read on the net result (v8-arch-gyo2-kernel-net-result, the pure Code Review's item 1; HANDOFF
// v8-arch-gyo2-1213-498-f1-fix-in-card): whether a source is left alone by its target's despawn follows the net
// result of its cell, not each record. P = 10, Q = 11, C = 20; DriveEarly records first and despawns P, DriveSecond
// records second, in the same stage.

namespace {

struct Rewire {
    std::unique_ptr<Rig> rig;
    // The log of the second Run (the next RewireRun clears the log).
    std::string log;
    // The TargetDespawned<ChildOf> and TargetDespawned<ItemIn> notices of the second Run.
    std::vector<std::string> notices;
    // The OnRemove hooks of Item in the second Run ("rm:<id>"; an item in a holder adds "@<holder>").
    std::vector<std::string> removed;
    World& world() { return rig->world(); }
};
Rewire RewireRun(bool item, std::function<void(Act&)> first, std::function<void(Act&)> second) {
    Rewire run{StartKrg([](Registrar& r) {
        ObserveTargetDespawned<ChildOf>(r);
        ObserveTargetDespawned<ItemIn>(r);
    }), {}, {}, {}};
    Early()[1] = [item](Act& a) {
        // 30: a second root, despawned after 10, so the order tells the action (depth first) from step 2b.
        Items(a, {10, 11, 20, 30});
        if (item) a.commands.Insert(20, ItemIn{10, 0});
        else a.commands.Insert(20, ChildOf{10});
    };
    Early()[2] = [first](Act& a) {
        first(a);
        a.despawn.Entity(10);
        a.despawn.Entity(30);
    };
    Second()[2] = [second](Act& a) { second(a); };
    KERNEL_REQUIRE_RUN_OK(run.rig->Run());
    Log().clear();
    KERNEL_REQUIRE_RUN_OK(run.rig->Run());
    run.log = Joined();
    run.notices = Notices();
    run.removed = LoggedWith("rm:");
    return run;
}
void Nothing(Act&) {}

} // namespace

TEST_CASE("relationship: a new parent and back again in the phase the parent dies: the child goes with it, as with the same parent once [kr-net-back-then-despawn]") {
    // The net of Q then P is P, the same parent: as kr-same-parent-then-despawn, not a handover.
    Rewire back = RewireRun(false, [](Act& a) { a.commands.Insert(20, ChildOf{11}); },
                            [](Act& a) { a.commands.Insert(20, ChildOf{10}); });
    Rewire once = RewireRun(false, Nothing, [](Act& a) { a.commands.Insert(20, ChildOf{10}); });
    for (Rewire* run : {&back, &once}) {
        CHECK_FALSE(run->world().Alive(10));
        CHECK_FALSE(run->world().Alive(20));
        CHECK(run->world().RejectedRelationships() == 0U);
        CHECK(Kids(run->world(), 11).empty());
        // Not rewired: the action takes the child right after its parent, before the next root (DI-KS 32).
        CHECK(run->removed == (std::vector<std::string>{"rm:10", "rm:20", "rm:30"}));
    }
}

TEST_CASE("relationship: a remove then the same parent in the phase it dies is a replacement: the child goes with its new parent [kr-net-replace-then-despawn]") {
    // Two Systems, and one System: a replacement (DI-KS 9) rewires the child (Q3), so step 2 leaves it; its net
    // parent lived in the window and is gone, so it follows at step 2b (kernel-follow-target declaration 6.2).
    Rewire two = RewireRun(false, [](Act& a) { a.commands.Remove<ChildOf>(20); },
                           [](Act& a) { a.commands.Insert(20, ChildOf{10}); });
    Rewire one = RewireRun(false, [](Act& a) {
        a.commands.Remove<ChildOf>(20);
        a.commands.Insert(20, ChildOf{10});
    }, Nothing);
    for (Rewire* run : {&two, &one}) {
        CHECK_FALSE(run->world().Alive(10));
        CHECK_FALSE(run->world().Alive(20));
        CHECK(run->world().Diagnostics<RejectedRelationship>().empty());
        CHECK(Kids(run->world(), 11).empty());
        // An old follower: its OnRemove runs at step 2b, after every root of step 2 (the user's Q3 A).
        CHECK_MESSAGE(run->removed == (std::vector<std::string>{"rm:10", "rm:30", "rm:20"}), run->log);
        CHECK(run->notices == std::vector<std::string>{"td:ChildOf:20>10"});
    }
}

TEST_CASE("relationship: the same parent then a remove, or then a new parent, in the phase it dies: the last decides [kr-net-last-decides]") {
    Rewire dropped = RewireRun(false, [](Act& a) { a.commands.Insert(20, ChildOf{10}); },
                               [](Act& a) { a.commands.Remove<ChildOf>(20); });
    CHECK(dropped.world().Alive(20));
    CHECK(ParentOf(dropped.world(), 20) == std::nullopt);
    CHECK(dropped.world().RejectedRelationships() == 0U);
    Rewire moved = RewireRun(false, [](Act& a) { a.commands.Insert(20, ChildOf{10}); },
                             [](Act& a) { a.commands.Insert(20, ChildOf{11}); });
    CHECK(moved.world().Alive(20));
    CHECK(Kids(moved.world(), 11) == std::vector<EntityId>{20});
    CHECK(moved.world().RejectedRelationships() == 0U);
}

TEST_CASE("relationship: a Detach source's records in the phase its target dies: the net decides, the source lives [krg-net-detach-records]") {
    // The same holder once, and a new holder and back: no detach at the records; the holder's despawn takes the
    // relationship (OnRemove reads it), then the insert finds the holder dead. The holder lived in the window, so
    // that is no record (kernel-follow-target declaration 6.2; the user's Q2 A).
    Rewire once = RewireRun(true, Nothing, [](Act& a) { a.commands.Insert(20, ItemIn{10, 0}); });
    Rewire back = RewireRun(true, [](Act& a) { a.commands.Insert(20, ItemIn{11, 0}); },
                            [](Act& a) { a.commands.Insert(20, ItemIn{10, 0}); });
    Rewire replaced = RewireRun(true, [](Act& a) { a.commands.Remove<ItemIn>(20); },
                                [](Act& a) { a.commands.Insert(20, ItemIn{10, 0}); });
    for (Rewire* run : {&once, &back, &replaced}) {
        CHECK(run->world().Alive(20));
        CHECK(run->world().Get<ItemIn>(20) == nullptr);
        CHECK(Held(run->world(), 11).empty());
        CHECK(run->world().RejectedRelationships() == 0U);
        // One TargetDespawned<ItemIn> on the item, naming the holder (declaration 3.5.3).
        CHECK(run->notices == std::vector<std::string>{"td:ItemIn:20>10"});
    }
    Rewire dropped = RewireRun(true, [](Act& a) { a.commands.Insert(20, ItemIn{10, 0}); },
                               [](Act& a) { a.commands.Remove<ItemIn>(20); });
    CHECK(dropped.world().Alive(20));
    CHECK(dropped.world().Get<ItemIn>(20) == nullptr);
    CHECK(dropped.world().RejectedRelationships() == 0U);
    CHECK_MESSAGE(dropped.notices.empty(), "the author's removal decides: no notice");
    Rewire moved = RewireRun(true, [](Act& a) { a.commands.Insert(20, ItemIn{10, 0}); },
                             [](Act& a) { a.commands.Insert(20, ItemIn{11, 0}); });
    CHECK(moved.world().Alive(20));
    CHECK(Held(moved.world(), 11) == std::vector<EntityId>{20});
    CHECK(moved.world().RejectedRelationships() == 0U);
    CHECK_MESSAGE(moved.notices.empty(), "the net target lives: no notice");
}

// ---- Kernel-follow-target (v8-arch-gyo2-kernel-follow-target; declaration
// docs/architecture/target/v2/kernel-follow-target-declaration.zh-Hant.md, section 7: the [ktf-...] tags, which
// the ktf- mutants of section 8 expect). A source whose net target lived in the record's window and is not alive
// when the application ends goes as its relationship's OnTargetDespawn says (DI-KS 32, 34), whichever was
// recorded first; the kernel tells it through TargetDespawned<R> (DI-KS 10). Every rig here observes
// TargetDespawned<ChildOf> and TargetDespawned<ItemIn> ("td:<R>:<source>><target>").

namespace {

// Stage B, before the exclusive System (a record of this level's window there).
Script& Middle() { static Script s; return s; }
SystemResult DriveMiddle(Commands commands, SpawnWithId<Bundle<Item>> spawn, SpawnWithId<Bundle<ChildOf>> spawnChild,
                         Spawn<Bundle<Item>> spawnFresh, Despawn despawn, Res<TickCount> tick) {
    Act act{commands, spawn, spawnChild, spawnFresh, despawn};
    return Play(Middle(), tick->value, act);
}

std::unique_ptr<Rig> StartKtf(std::function<void(Registrar&)> more = {}) {
    Middle().clear();
    return StartKrg([more](Registrar& r) {
        r.AddSystem<&DriveMiddle>(Sys("DriveMiddle", {At("Tick", "B", {OrderName<"DriveExclusive">{}}, {})}));
        ObserveTargetDespawned<ChildOf>(r);
        ObserveTargetDespawned<ItemIn>(r);
        if (more) more(r);
    });
}

std::ptrdiff_t IndexOf(const std::string& entry) {
    for (std::size_t i = 0; i < Log().size(); ++i) {
        if (Log()[i] == entry) return static_cast<std::ptrdiff_t>(i);
    }
    return -1;
}

SystemResult ChildOfGone(HookCtx ctx) {
    Log().push_back("hook-childof-:" + std::to_string(ctx.Entity()));
    return Ok();
}
SystemResult MountAdded(HookCtx ctx) {
    Log().push_back("mount+:" + std::to_string(ctx.Entity()));
    return Ok();
}
SystemResult ObserveChildOfLeaving(On<Remove<ChildOf>> on) {
    Log().push_back("obs-childof-:" + std::to_string(*on.Target()));
    return Ok();
}
// What a TargetDespawned<ChildOf> observer reads of the source when the notice is sent: its Item, its ChildOf.
SystemResult NoteSourceState(On<TargetDespawned<ChildOf>> on, Query<Read<Item>> items, Query<Read<ChildOf>> of) {
    const EntityId source = *on.Target();
    const Item* item = items.Get<Item>(source);
    const ChildOf* parent = of.Get<ChildOf>(source);
    Log().push_back("state:" + std::to_string(source) + ":" + (item == nullptr ? "-" : std::to_string(item->v)) +
                    (parent == nullptr ? "" : ">" + std::to_string(parent->parent)));
    return Ok();
}

// A hook whose record waits for step 0 of the next sync point: 40's Item despawns 10.
SystemResult DespawnTenWhenFortyAdded(HookCtx ctx, Despawn despawn) {
    if (ctx.Entity() == 40) despawn.Entity(10);
    return Ok();
}

// An event type for the order of the pushed events.
struct Bell { std::uint32_t n; };
SystemResult LogBell(On<Bell> on) {
    Log().push_back("bell:" + std::to_string(on.Event().n));
    return Ok();
}
// As DespawnTenWhenFortyAdded, and a Commands::Trigger of Bell{0} at that step 0.
SystemResult DespawnTenAndRingWhenFortyAdded(HookCtx ctx, Commands commands, Despawn despawn) {
    if (ctx.Entity() != 40) return Ok();
    despawn.Entity(10);
    commands.Trigger(Bell{0});
    return Ok();
}

// A hook of the last sync point that spawns 10, spawns 20 under it and despawns 10 (applied by a hook round).
SystemResult GhostFamilyWhenFortyAdded(HookCtx ctx, SpawnWithId<Bundle<Item>> spawn, SpawnWithId<Bundle<ChildOf>> spawnChild,
                                       Despawn despawn) {
    if (ctx.Entity() != 40) return Ok();
    spawn.New(10, Item{10});
    spawnChild.New(20, ChildOf{10});
    despawn.Entity(10);
    return Ok();
}

// Two Systems with no order and no conflict: one despawns 10, one spawns 20 under 10 (Run 2).
SystemResult OnlyDespawnsTen(Despawn despawn, Res<TickCount> tick) {
    if (tick->value == 2) despawn.Entity(10);
    return Ok();
}
SystemResult OnlySpawnsTwentyUnderTen(SpawnWithId<Bundle<ChildOf>> spawn, Res<TickCount> tick) {
    if (tick->value == 2) spawn.New(20, ChildOf{10});
    return Ok();
}

// An observer that records an Insert when it is told (its record goes to the hook queue), and readers of 11's Item.
SystemResult MarkElevenOnNotice(On<TargetDespawned<ChildOf>>, Commands commands) {
    commands.Insert(11, Item{77});
    return Ok();
}
template <char Stage>
SystemResult ReadItemOf11(Query<Read<Item>> items, Res<TickCount> tick) {
    if (tick->value != 2) return Ok();
    const Item* item = items.Get<Item>(11);
    Log().push_back(std::string(1, Stage) + "-sees-11:" + (item == nullptr ? "-" : std::to_string(item->v)));
    return Ok();
}

} // namespace

TEST_CASE("relationship: a child spawned under a parent the same System spawns and despawns never exists, with no hook and no record [ktf-ghost-parent]") {
    for (const bool childFirst : {false, true}) {
        CAPTURE(childFirst);
        auto rig = StartKtf([](Registrar& r) { r.Hook<ChildOf, &ChildOfAdded>(HookTrigger::OnAdd, {.name = "ChildOfAdded"}); });
        Early()[1] = [childFirst](Act& a) {
            if (childFirst) a.spawnChild.New(20, ChildOf{10});
            Items(a, {10});
            if (!childFirst) a.spawnChild.New(20, ChildOf{10});
            a.despawn.Entity(10);
        };
        KERNEL_REQUIRE_RUN_OK(rig->Run());
        World& world = rig->world();
        CHECK_FALSE(world.Alive(10));
        CHECK_FALSE(world.Alive(20));
        CHECK(world.RejectedRelationships() == 0U);
        CHECK(world.DroppedMissingEntity() == 0U);
        CHECK(world.RejectedSpawns() == 0U);
        CHECK_MESSAGE(!Logged("hook-childof+:20"), Joined());
    }
}

TEST_CASE("relationship: a weapon given to an old owner the same System despawns goes with the owner, despawn first or last [ktf-old-parent-both-orders]") {
    for (const bool despawnFirst : {true, false}) {
        CAPTURE(despawnFirst);
        auto rig = StartKtf();
        Early()[1] = [](Act& a) { Items(a, {10}); };
        Early()[2] = [despawnFirst](Act& a) {
            if (despawnFirst) a.despawn.Entity(10);
            a.spawnChild.New(20, ChildOf{10});
            if (!despawnFirst) a.despawn.Entity(10);
        };
        KERNEL_REQUIRE_RUN_OK(rig->Run());
        KERNEL_REQUIRE_RUN_OK(rig->Run());
        World& world = rig->world();
        CHECK_FALSE(world.Alive(10));
        CHECK_FALSE(world.Alive(20));
        CHECK(world.RejectedRelationships() == 0U);
        CHECK(world.DroppedMissingEntity() == 0U);
    }
}

TEST_CASE("relationship: two Systems with no order and no conflict, one despawning the owner and one giving it a weapon, end the same in both registration orders [ktf-unordered-systems]") {
    std::string summaries[2];
    for (int order = 0; order < 2; ++order) {
        CAPTURE(order);
        auto rig = StartKtf([order](Registrar& r) {
            if (order == 0) {
                r.AddSystem<&OnlyDespawnsTen>(In("OnlyDespawnsTen", "A"));
                r.AddSystem<&OnlySpawnsTwentyUnderTen>(In("OnlySpawnsTwentyUnderTen", "A"));
            } else {
                r.AddSystem<&OnlySpawnsTwentyUnderTen>(In("OnlySpawnsTwentyUnderTen", "A"));
                r.AddSystem<&OnlyDespawnsTen>(In("OnlyDespawnsTen", "A"));
            }
        });
        const auto ties = rig->built.registry->Frozen().TieBreaks();
        const bool tied = std::any_of(ties.begin(), ties.end(), [](const TieBreak& tie) {
            return (tie.first == "OnlyDespawnsTen" && tie.second == "OnlySpawnsTwentyUnderTen") ||
                   (tie.first == "OnlySpawnsTwentyUnderTen" && tie.second == "OnlyDespawnsTen");
        });
        CHECK_MESSAGE(!tied, "the two Systems conflict");
        Early()[1] = [](Act& a) { Items(a, {10}); };
        KERNEL_REQUIRE_RUN_OK(rig->Run());
        KERNEL_REQUIRE_RUN_OK(rig->Run());
        World& world = rig->world();
        CHECK_FALSE(world.Alive(10));
        CHECK_FALSE(world.Alive(20));
        CHECK(world.RejectedRelationships() == 0U);
        CHECK(Notices() == std::vector<std::string>{"td:ChildOf:20>10"});
        summaries[order] = Summary(world);
    }
    CHECK_MESSAGE(summaries[0] == summaries[1], "the World differs by registration order");
}

TEST_CASE("relationship: a weapon given to an owner despawned with its vehicle in the same phase goes with it [ktf-cascaded-target]") {
    auto rig = StartKtf();
    // V 10, P 20 under V; W 30 spawned under P while V is despawned.
    Early()[1] = [](Act& a) {
        Items(a, {10});
        a.spawnChild.New(20, ChildOf{10});
    };
    Early()[2] = [](Act& a) {
        a.despawn.Entity(10);
        a.spawnChild.New(30, ChildOf{20});
    };
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    Log().clear();
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    World& world = rig->world();
    CHECK_FALSE(world.Alive(10));
    CHECK_FALSE(world.Alive(20));
    CHECK_FALSE(world.Alive(30));
    CHECK(world.RejectedRelationships() == 0U);
    CHECK(Notices() == (std::vector<std::string>{"td:ChildOf:20>10", "td:ChildOf:30>20"}));
}

TEST_CASE("relationship: an old entity moved under a parent despawned in the same phase is despawned at step 2b, with its OnRemove and its subtree [ktf-old-follower]") {
    auto rig = StartKtf([](Registrar& r) {
        r.Hook<ChildOf, &ChildOfGone>(HookTrigger::OnRemove, {.name = "ChildOfGone"});
        r.Hook<Children, &ChildrenRemoved>(HookTrigger::OnRemove, {.name = "ChildrenRemoved"});
    });
    // X 10, P 11, C 20 under X with a child D 30.
    Early()[1] = [](Act& a) {
        Items(a, {10, 11, 20, 30});
        a.commands.Insert(20, ChildOf{10});
        a.commands.Insert(30, ChildOf{20});
    };
    Early()[2] = [](Act& a) {
        a.commands.Insert(20, ChildOf{11});
        a.despawn.Entity(11);
    };
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    REQUIRE(Kids(rig->world(), 10) == std::vector<EntityId>{20});
    Log().clear();
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    World& world = rig->world();
    CHECK_FALSE(world.Alive(11));
    CHECK_FALSE(world.Alive(20));
    CHECK_FALSE(world.Alive(30));
    CHECK(world.Alive(10));
    CHECK(world.Get<Children>(10) == nullptr);
    // C's OnRemove of every component it had (ChildOf naming X, Children, Item), then D with it.
    CHECK_MESSAGE(Logged("hook-childof-:20"), Joined());
    CHECK_MESSAGE(Logged("children-:20:1"), Joined());
    CHECK_MESSAGE(Logged("rm:20"), Joined());
    CHECK_MESSAGE(Logged("rm:30"), Joined());
    CHECK_MESSAGE(IndexOf("rm:11") < IndexOf("hook-childof-:20"), Joined());
    CHECK(world.Diagnostics<RejectedRelationship>().empty());
    // The insert that made it follow lands on no entity (E1's exception: it begins as not alive).
    CHECK(world.DroppedMissingEntity() == 1U);
}

TEST_CASE("relationship: an old follower spawned again with its id in the same application is replaced, with no ChildOf [ktf-old-follower-respawn]") {
    auto rig = StartKtf();
    Early()[1] = [](Act& a) {
        Items(a, {10, 11, 20, 30});
        a.commands.Insert(20, ChildOf{10});
        a.commands.Insert(30, ChildOf{20});
    };
    Early()[2] = [](Act& a) {
        a.commands.Insert(20, ChildOf{11});
        a.despawn.Entity(11);
        a.spawn.New(20, Item{200});
    };
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    World& world = rig->world();
    REQUIRE(world.Alive(20));
    REQUIRE(world.Get<Item>(20) != nullptr);
    CHECK(world.Get<Item>(20)->v == 200);
    CHECK(ParentOf(world, 20) == std::nullopt);
    CHECK(world.Get<Children>(10) == nullptr);
    CHECK_FALSE(world.Alive(30));
    CHECK(world.RejectedSpawns() == 0U);
    CHECK(world.Diagnostics<RejectedRelationship>().empty());
    CHECK(world.DroppedMissingEntity() == 1U);
}

TEST_CASE("relationship: a new child of an entity step 2b despawns with an old follower goes too [ktf-follower-descendant-target]") {
    auto rig = StartKtf();
    Early()[1] = [](Act& a) {
        Items(a, {10, 11, 20, 30});
        a.commands.Insert(20, ChildOf{10});
        a.commands.Insert(30, ChildOf{20});
    };
    // G 40 spawned under D 30; C 20 follows P 11 at step 2b and takes D with it.
    Early()[2] = [](Act& a) {
        a.commands.Insert(20, ChildOf{11});
        a.despawn.Entity(11);
        a.spawnChild.New(40, ChildOf{30});
    };
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    Log().clear();
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    World& world = rig->world();
    CHECK_FALSE(world.Alive(20));
    CHECK_FALSE(world.Alive(30));
    CHECK_FALSE(world.Alive(40));
    CHECK(world.Diagnostics<RejectedRelationship>().empty());
    CHECK(world.DroppedMissingEntity() == 1U);
    CHECK(Notices() == (std::vector<std::string>{"td:ChildOf:20>11", "td:ChildOf:30>20", "td:ChildOf:40>30"}));
}

TEST_CASE("relationship: a new grandchild of a ghost through a new child: none of the three exists [ktf-chain]") {
    // The declaration's "NetOf runs once" has no counter the tests can read: with no old follower there is no
    // step 2b, so the walk is not taken again; checked here through the results only (all gone, nothing
    // recorded, nothing dropped, no hook).
    // Both record orders, and both id orders: the sources are looked at by EntityId, so a grandchild with the
    // smaller id is looked at before its parent is known to follow (only the closure finds it).
    for (const bool grandchildFirst : {false, true}) {
        for (const bool grandchildSmaller : {false, true}) {
            CAPTURE(grandchildFirst);
            CAPTURE(grandchildSmaller);
            const EntityId child = grandchildSmaller ? 30 : 20;
            const EntityId grandchild = grandchildSmaller ? 20 : 30;
            auto rig = StartKtf([](Registrar& r) { r.Hook<ChildOf, &ChildOfAdded>(HookTrigger::OnAdd, {.name = "ChildOfAdded"}); });
            Early()[1] = [=](Act& a) {
                if (grandchildFirst) a.spawnChild.New(grandchild, ChildOf{child});
                Items(a, {10});
                a.spawnChild.New(child, ChildOf{10});
                if (!grandchildFirst) a.spawnChild.New(grandchild, ChildOf{child});
                a.despawn.Entity(10);
            };
            KERNEL_REQUIRE_RUN_OK(rig->Run());
            World& world = rig->world();
            CHECK_FALSE(world.Alive(10));
            CHECK_FALSE(world.Alive(20));
            CHECK_FALSE(world.Alive(30));
            CHECK(world.RejectedRelationships() == 0U);
            CHECK(world.DroppedMissingEntity() == 0U);
            CHECK(world.RejectedSpawns() == 0U);
            CHECK_MESSAGE(LoggedWith("hook-childof+:").empty(), Joined());
            const std::vector<std::string> told = grandchildSmaller
                                                      ? std::vector<std::string>{"td:ChildOf:20>30", "td:ChildOf:30>10"}
                                                      : std::vector<std::string>{"td:ChildOf:20>10", "td:ChildOf:30>20"};
            CHECK(Notices() == told);
        }
    }
}

TEST_CASE("relationship: an old entity moved under a new child of a ghost is despawned at step 2b [ktf-old-follower-chain]") {
    auto rig = StartKtf();
    Early()[1] = [](Act& a) { Items(a, {30}); };
    // Y 10 a ghost, C 20 new under Y, D 30 old moved under C.
    Early()[2] = [](Act& a) {
        Items(a, {10});
        a.spawnChild.New(20, ChildOf{10});
        a.commands.Insert(30, ChildOf{20});
        a.despawn.Entity(10);
    };
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    Log().clear();
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    World& world = rig->world();
    CHECK_FALSE(world.Alive(10));
    CHECK_FALSE(world.Alive(20));
    CHECK_FALSE(world.Alive(30));
    CHECK_MESSAGE(Logged("rm:30"), Joined());
    CHECK(world.Diagnostics<RejectedRelationship>().empty());
    CHECK(world.DroppedMissingEntity() == 1U);
    CHECK(Notices() == (std::vector<std::string>{"td:ChildOf:20>10", "td:ChildOf:30>20"}));
}

TEST_CASE("relationship: a new child whose bundle names a ghost and whose insert names a living parent follows only the net one [ktf-bundle-overwritten]") {
    SUBCASE("the bundle names the ghost, the insert the living parent: it lives under the living parent") {
        auto rig = StartKtf();
        Early()[1] = [](Act& a) { Items(a, {11}); };
        Early()[2] = [](Act& a) {
            Items(a, {10});
            a.spawnChild.New(20, ChildOf{10});
            a.commands.Insert(20, ChildOf{11});
            a.despawn.Entity(10);
        };
        KERNEL_REQUIRE_RUN_OK(rig->Run());
        Log().clear();
        KERNEL_REQUIRE_RUN_OK(rig->Run());
        World& world = rig->world();
        CHECK(world.Alive(20));
        CHECK(ParentOf(world, 20) == 11);
        CHECK(Kids(world, 11) == std::vector<EntityId>{20});
        CHECK(world.Diagnostics<RejectedRelationship>().empty());
        CHECK(Notices().empty());
    }
    SUBCASE("the bundle names the living parent, the insert the ghost: it goes with the ghost") {
        auto rig = StartKtf();
        Early()[1] = [](Act& a) { Items(a, {11}); };
        Early()[2] = [](Act& a) {
            Items(a, {10});
            a.spawnChild.New(20, ChildOf{11});
            a.commands.Insert(20, ChildOf{10});
            a.despawn.Entity(10);
        };
        KERNEL_REQUIRE_RUN_OK(rig->Run());
        Log().clear();
        KERNEL_REQUIRE_RUN_OK(rig->Run());
        World& world = rig->world();
        CHECK_FALSE(world.Alive(20));
        CHECK(world.Get<Children>(11) == nullptr);
        CHECK(world.Diagnostics<RejectedRelationship>().empty());
        CHECK(world.DroppedMissingEntity() == 0U);
        CHECK(Notices() == std::vector<std::string>{"td:ChildOf:20>10"});
    }
}

TEST_CASE("relationship: old followers are despawned after every root of step 2, ascending, each with its subtree [ktf-follower-order]") {
    auto rig = StartKtf();
    // P 11 despawned with E 50 (unrelated); the old entities 15 and 20 (20 with a child 30) are moved under P.
    // Had they been under P before, the order would be 11's subtree first: rm:11 rm:15 rm:20 rm:30 rm:50.
    Early()[1] = [](Act& a) {
        Items(a, {11, 50, 15, 20, 30});
        a.commands.Insert(30, ChildOf{20});
    };
    Early()[2] = [](Act& a) {
        a.commands.Insert(20, ChildOf{11});
        a.commands.Insert(15, ChildOf{11});
        a.despawn.Entity(11);
        a.despawn.Entity(50);
    };
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    Log().clear();
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    CHECK(LoggedWith("rm:") == (std::vector<std::string>{"rm:11", "rm:50", "rm:15", "rm:20", "rm:30"}));
}

TEST_CASE("relationship: a parent despawned and spawned again with its id in the same phase keeps the new child [ktf-replacement]") {
    auto rig = StartKtf();
    Early()[1] = [](Act& a) { Items(a, {10}); };
    Early()[2] = [](Act& a) {
        a.despawn.Entity(10);
        a.spawn.New(10, Item{100});
        a.spawnChild.New(20, ChildOf{10});
    };
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    Log().clear();
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    World& world = rig->world();
    REQUIRE(world.Alive(10));
    CHECK(world.Get<Item>(10)->v == 100);
    CHECK(world.Alive(20));
    CHECK(ParentOf(world, 20) == 10);
    CHECK(Kids(world, 10) == std::vector<EntityId>{20});
    CHECK(world.RejectedRelationships() == 0U);
    CHECK(Notices().empty());
}

TEST_CASE("relationship: an old child of a parent despawned and spawned again with its id in the same phase goes with the old parent, told [ktf-replacement-old-child]") {
    // Revision 5 of the declaration (condition 2): a source the kernel takes when its target is destroyed is
    // told whatever the id is when the application ends (as Bevy's on_despawn and on_discard), so the old
    // child despawned with the old parent at step 2, and the item detached from it, are told; the new
    // identity of the id is alive (no generations, P7).
    auto rig = StartKtf();
    Early()[1] = [](Act& a) {
        Items(a, {10, 20, 21});
        a.commands.Insert(20, ChildOf{10});
        a.commands.Insert(21, ItemIn{10, 1});
    };
    Early()[2] = [](Act& a) {
        a.despawn.Entity(10);
        a.spawn.New(10, Item{100});
    };
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    REQUIRE(Kids(rig->world(), 10) == std::vector<EntityId>{20});
    REQUIRE(Held(rig->world(), 10) == std::vector<EntityId>{21});
    Log().clear();
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    World& world = rig->world();
    REQUIRE(world.Alive(10));
    CHECK(world.Get<Item>(10)->v == 100);
    CHECK_FALSE(world.Alive(20));
    CHECK_MESSAGE(Logged("rm:20"), Joined());
    CHECK(Kids(world, 10).empty());
    CHECK(world.Alive(21));
    CHECK(world.Get<ItemIn>(21) == nullptr);
    CHECK(Held(world, 10).empty());
    CHECK(world.RejectedRelationships() == 0U);
    CHECK(Notices() == (std::vector<std::string>{"td:ChildOf:20>10", "td:ItemIn:21>10"}));
}

TEST_CASE("relationship: a parent despawned before the window began does not hold, recorded, with no notice [ktf-stale-target]") {
    auto check = [](World& world) {
        CHECK(world.Alive(20));
        CHECK(ParentOf(world, 20) == std::nullopt);
        const auto rejected = world.Diagnostics<RejectedRelationship>();
        REQUIRE(rejected.size() == 1U);
        CHECK(rejected[0].entity == 20U);
        CHECK(rejected[0].target == 10U);
        CHECK(rejected[0].reason == RelationshipRejectReason::TargetNotAlive);
        CHECK(Notices().empty());
    };
    SUBCASE("despawned in an earlier Run") {
        auto rig = StartKtf();
        Early()[1] = [](Act& a) { Items(a, {10}); };
        Early()[2] = [](Act& a) { a.despawn.Entity(10); };
        Early()[3] = [](Act& a) { a.spawnChild.New(20, ChildOf{10}); };
        KERNEL_REQUIRE_RUN_OK(rig->Run());
        KERNEL_REQUIRE_RUN_OK(rig->Run());
        Log().clear();
        KERNEL_REQUIRE_RUN_OK(rig->Run());
        check(rig->world());
    }
    SUBCASE("despawned at an earlier sync point of the same Run") {
        auto rig = StartKtf();
        Early()[1] = [](Act& a) { Items(a, {10}); };
        Early()[2] = [](Act& a) { a.despawn.Entity(10); };
        Late()[2] = [](Act& a) { a.spawnChild.New(20, ChildOf{10}); };
        KERNEL_REQUIRE_RUN_OK(rig->Run());
        Log().clear();
        KERNEL_REQUIRE_RUN_OK(rig->Run());
        check(rig->world());
    }
}

TEST_CASE("relationship: a hook's despawn applied at step 0 and a window's child of that parent: the child follows, told once, no record [ktf-step0-then-window]") {
    auto rig = StartKtf([](Registrar& r) { r.Hook<Item, &DespawnTenWhenFortyAdded>(HookTrigger::OnAdd, {.name = "DespawnTenWhenFortyAdded"}); });
    Early()[1] = [](Act& a) { Items(a, {10}); };
    // Sync point A: 40's OnAdd records the despawn of 10 (step 0 of sync point B); stage B records the child.
    Early()[2] = [](Act& a) { Items(a, {40}); };
    Middle()[2] = [](Act& a) { a.spawnChild.New(20, ChildOf{10}); };
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    Log().clear();
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    World& world = rig->world();
    CHECK(world.Alive(40));
    CHECK_FALSE(world.Alive(10));
    CHECK_FALSE(world.Alive(20));
    CHECK(world.Diagnostics<RejectedRelationship>().empty());
    CHECK(Notices() == std::vector<std::string>{"td:ChildOf:20>10"});
}

TEST_CASE("relationship: a window's child and a hook's despawn of its parent at the same sync point: it holds, then goes at the next step 0, told once [ktf-window-then-step0]") {
    auto rig = StartKtf([](Registrar& r) {
        r.Hook<Item, &DespawnTenWhenFortyAdded>(HookTrigger::OnAdd, {.name = "DespawnTenWhenFortyAdded"});
        r.AddSystem<&ReadKidsOf10>(In("ReadKidsOf10", "B"));
    });
    Early()[1] = [](Act& a) { Items(a, {10}); };
    Early()[2] = [](Act& a) {
        a.spawnChild.New(20, ChildOf{10});
        Items(a, {40});
    };
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    Log().clear();
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    World& world = rig->world();
    // Stage B sees the child under 10 (the attach held at sync point A); step 0 of sync point B takes both.
    CHECK_MESSAGE(Logged("C-sees:1"), Joined());
    CHECK_FALSE(world.Alive(10));
    CHECK_FALSE(world.Alive(20));
    CHECK(world.Diagnostics<RejectedRelationship>().empty());
    CHECK(Notices() == std::vector<std::string>{"td:ChildOf:20>10"});
    CHECK(IndexOf("C-sees:1") < IndexOf("td:ChildOf:20>10"));
}

TEST_CASE("relationship: a parent an exclusive System despawns now, after a System of the same window recorded a child under it: the child follows at the sync point [ktf-immediate-then-window]") {
    auto rig = StartKtf();
    Early()[1] = [](Act& a) { Items(a, {10, 30}); };
    // Stage B: a new child 20 and an old entity 30 under 10, recorded before the exclusive System despawns 10 now.
    Middle()[2] = [](Act& a) {
        a.spawnChild.New(20, ChildOf{10});
        a.commands.Insert(30, ChildOf{10});
    };
    Exclusive()[2] = [](ExclusiveWorld<>& world) -> SystemResult {
        auto gone = world.Despawn(10);
        REQUIRE(static_cast<bool>(gone));
        CHECK(*gone);
        CHECK_MESSAGE(Notices().empty(), "nothing hangs on 10 yet: " << Joined());
        return Ok();
    };
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    Log().clear();
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    World& world = rig->world();
    CHECK_FALSE(world.Alive(10));
    CHECK_FALSE(world.Alive(20));
    CHECK_FALSE(world.Alive(30));
    CHECK(world.Diagnostics<RejectedRelationship>().empty());
    CHECK(world.DroppedMissingEntity() == 1U);
    CHECK(Notices() == (std::vector<std::string>{"td:ChildOf:20>10", "td:ChildOf:30>10"}));
}

TEST_CASE("relationship: items put into a container spawned and despawned in the same phase are left without it, with no hook and no record, each told [ktf-detach-ghost]") {
    auto rig = StartKtf();
    // An old item 21 in 11; Y 10 a ghost; a new item 20 spawned into Y; 21 moved into Y.
    Early()[1] = [](Act& a) {
        Items(a, {11, 21});
        a.commands.Insert(21, ItemIn{11, 1});
    };
    Early()[2] = [](Act& a) {
        Items(a, {10});
        a.commands.Insert(21, ItemIn{10, 2});
        a.despawn.Entity(10);
    };
    ItemSpawns()[2] = [](ItemSpawn& spawn) { spawn.New(20, Item{20}, ItemIn{10, 0}); };
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    REQUIRE(Held(rig->world(), 11) == std::vector<EntityId>{21});
    Log().clear();
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    World& world = rig->world();
    CHECK(world.Alive(20));
    CHECK(world.Get<ItemIn>(20) == nullptr);
    CHECK_MESSAGE(!Logged("item+:20"), Joined());
    CHECK(world.Alive(21));
    CHECK(world.Get<ItemIn>(21) == nullptr);
    CHECK_MESSAGE(Logged("item-:21>11/1"), Joined());
    CHECK(world.Get<HeldItems>(11) == nullptr);
    CHECK_MESSAGE(!Logged("rm:10"), Joined());
    CHECK(world.Diagnostics<RejectedRelationship>().empty());
    CHECK(Notices() == (std::vector<std::string>{"td:ItemIn:20>10", "td:ItemIn:21>10"}));
}

TEST_CASE("relationship: one TargetDespawned observer is told the same for an item put in a window before and in the window its container dies [ktf-notice-same-observer]") {
    auto run = [](bool sameWindow) {
        auto rig = StartKtf([](Registrar& r) { r.Observer<Remove<ItemIn>, &ObserveItemRemoved>({.name = "obs-ItemIn"}); });
        Early()[1] = [sameWindow](Act& a) {
            Items(a, {10, 20});
            if (!sameWindow) a.commands.Insert(20, ItemIn{10, 1});
        };
        Early()[2] = [sameWindow](Act& a) {
            a.despawn.Entity(10);
            if (sameWindow) a.commands.Insert(20, ItemIn{10, 1});
        };
        KERNEL_REQUIRE_RUN_OK(rig->Run());
        Log().clear();
        KERNEL_REQUIRE_RUN_OK(rig->Run());
        CHECK(rig->world().Alive(20));
        CHECK(rig->world().Get<ItemIn>(20) == nullptr);
        CHECK(rig->world().Diagnostics<RejectedRelationship>().empty());
        return std::make_pair(Notices(), LoggedWith("obs-item-:"));
    };
    const auto [before, removedBefore] = run(false);
    const auto [same, removedSame] = run(true);
    CHECK(before == std::vector<std::string>{"td:ItemIn:20>10"});
    CHECK(same == before);
    CHECK(removedBefore == std::vector<std::string>{"obs-item-:20>10/1"});
    CHECK(removedSame.empty());
}

TEST_CASE("relationship: a parent despawned with a child and a grandchild: each told, the grandchild naming the child, after the Remove observers [ktf-notice-cascade]") {
    auto rig = StartKtf([](Registrar& r) { r.Observer<Remove<ChildOf>, &ObserveChildOfLeaving>({.name = "obs-ChildOf"}); });
    Early()[1] = [](Act& a) {
        Items(a, {10, 20, 30});
        a.commands.Insert(20, ChildOf{10});
        a.commands.Insert(30, ChildOf{20});
    };
    Early()[2] = [](Act& a) { a.despawn.Entity(10); };
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    Log().clear();
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    CHECK(Notices() == (std::vector<std::string>{"td:ChildOf:20>10", "td:ChildOf:30>20"}));
    CHECK(LoggedWith("obs-childof-:") == (std::vector<std::string>{"obs-childof-:20", "obs-childof-:30"}));
    CHECK_MESSAGE(IndexOf("obs-childof-:30") < IndexOf("td:ChildOf:20>10"), Joined());
}

TEST_CASE("relationship: a child that follows a ghost parent is told once, as the source, naming the ghost; the ghost is not told [ktf-notice-ghost-follower]") {
    auto rig = StartKtf([](Registrar& r) {
        r.Hook<ChildOf, &ChildOfAdded>(HookTrigger::OnAdd, {.name = "ChildOfAdded"});
        r.Observer<TargetDespawned<ChildOf>, &NoteSourceState>({.name = "td-state"});
    });
    Early()[1] = [](Act& a) {
        Items(a, {10});
        a.spawnChild.New(20, ChildOf{10});
        a.despawn.Entity(10);
    };
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    CHECK_FALSE(rig->world().Alive(20));
    CHECK(Notices() == std::vector<std::string>{"td:ChildOf:20>10"});
    // The source is not alive when told: nothing of it is readable.
    CHECK_MESSAGE(Logged("state:20:-"), Joined());
    CHECK_MESSAGE(LoggedWith("hook-childof+:").empty(), Joined());
}

TEST_CASE("relationship: an old follower and its child are told, the follower naming the parent it was moved under [ktf-notice-old-follower]") {
    auto rig = StartKtf();
    Early()[1] = [](Act& a) {
        Items(a, {10, 11, 20, 30});
        a.commands.Insert(20, ChildOf{10});
        a.commands.Insert(30, ChildOf{20});
    };
    Early()[2] = [](Act& a) {
        a.commands.Insert(20, ChildOf{11});
        a.despawn.Entity(11);
    };
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    Log().clear();
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    CHECK(Notices() == (std::vector<std::string>{"td:ChildOf:20>11", "td:ChildOf:30>20"}));
}

TEST_CASE("relationship: notices go step 0's first, then each application's by source and table order, all before Commands::Trigger's [ktf-notice-order]") {
    auto rig = StartKtf([](Registrar& r) {
        r.Event<Bell>({.name = "Bell"});
        r.Observer<Bell, &LogBell>({.name = "LogBell"});
        r.Hook<Item, &DespawnTenAndRingWhenFortyAdded>(HookTrigger::OnAdd, {.name = "DespawnTenAndRingWhenFortyAdded"});
    });
    // Step 0 of sync point B despawns 10 (60 its child, 50 its item) and triggers Bell 0; the window despawns 11
    // (30 its child, 25 its item) and 12 (30 its item) and triggers Bell 1. The ids of step 0's sources are larger.
    Early()[1] = [](Act& a) {
        Items(a, {10, 11, 12, 25, 30, 50, 60});
        a.commands.Insert(60, ChildOf{10});
        a.commands.Insert(50, ItemIn{10, 0});
        a.commands.Insert(25, ItemIn{11, 0});
        a.commands.Insert(30, ChildOf{11});
        a.commands.Insert(30, ItemIn{12, 0});
    };
    Early()[2] = [](Act& a) { Items(a, {40}); };
    Middle()[2] = [](Act& a) {
        a.despawn.Entity(11);
        a.despawn.Entity(12);
        a.commands.Trigger(Bell{1});
    };
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    Log().clear();
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    std::vector<std::string> pushed;
    for (const std::string& line : Log()) {
        if (line.rfind("td:", 0) == 0 || line.rfind("bell:", 0) == 0) pushed.push_back(line);
    }
    CHECK(pushed == (std::vector<std::string>{"td:ItemIn:50>10", "td:ChildOf:60>10", "td:ItemIn:25>11", "td:ChildOf:30>11",
                                              "td:ItemIn:30>12", "bell:0", "bell:1"}));
}

TEST_CASE("relationship: a source given a living new target is not told; one given the same dying target again is told once [ktf-notice-once]") {
    auto rig = StartKtf();
    // (a) 20 (ChildOf) and 21 (ItemIn) rewired to 11, which lives; (b) R-1: 22 (ItemIn) and 23 (ChildOf) given 10 again.
    Early()[1] = [](Act& a) {
        Items(a, {10, 11, 20, 21, 22, 23});
        a.commands.Insert(20, ChildOf{10});
        a.commands.Insert(21, ItemIn{10, 0});
        a.commands.Insert(22, ItemIn{10, 0});
        a.commands.Insert(23, ChildOf{10});
    };
    Early()[2] = [](Act& a) {
        a.commands.Insert(20, ChildOf{11});
        a.commands.Insert(21, ItemIn{11, 0});
        a.commands.Insert(22, ItemIn{10, 0});
        a.commands.Insert(23, ChildOf{10});
        a.despawn.Entity(10);
    };
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    Log().clear();
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    World& world = rig->world();
    CHECK(ParentOf(world, 20) == 11);
    CHECK(Held(world, 11) == std::vector<EntityId>{21});
    CHECK(world.Alive(22));
    CHECK(world.Get<ItemIn>(22) == nullptr);
    CHECK_FALSE(world.Alive(23));
    CHECK(world.Diagnostics<RejectedRelationship>().empty());
    CHECK(Notices() == (std::vector<std::string>{"td:ItemIn:22>10", "td:ChildOf:23>10"}));
}

TEST_CASE("relationship: a source of two relationships whose targets are both despawned is told twice, whatever the ids [ktf-notice-two-kinds]") {
    auto run = [](EntityId y, EntityId z, bool sameWindow) {
        CAPTURE(y);
        CAPTURE(z);
        CAPTURE(sameWindow);
        auto rig = StartKtf();
        if (sameWindow) {
            // A new source of two ghosts.
            Early()[1] = [y, z](Act& a) {
                Items(a, {y, z});
                a.spawnChild.New(20, ChildOf{y});
                a.commands.Insert(20, ItemIn{z, 0});
                a.despawn.Entity(y);
                a.despawn.Entity(z);
            };
        } else {
            // Attached in an earlier window.
            Early()[1] = [y, z](Act& a) {
                Items(a, {y, z, 20});
                a.commands.Insert(20, ChildOf{y});
                a.commands.Insert(20, ItemIn{z, 0});
            };
            Early()[2] = [y, z](Act& a) {
                a.despawn.Entity(y);
                a.despawn.Entity(z);
            };
            KERNEL_REQUIRE_RUN_OK(rig->Run());
            Log().clear();
        }
        KERNEL_REQUIRE_RUN_OK(rig->Run());
        CHECK_FALSE(rig->world().Alive(20));
        CHECK(Notices() == (std::vector<std::string>{"td:ChildOf:20>" + std::to_string(y), "td:ItemIn:20>" + std::to_string(z)}));
    };
    for (const bool sameWindow : {false, true}) {
        run(10, 11, sameWindow);
        run(11, 10, sameWindow);
    }
}

TEST_CASE("relationship: a source despawned by its own record with its target is not told, whatever the ids and the action [ktf-notice-own-despawn]") {
    for (const EntityId source : {EntityId{5}, EntityId{20}}) {
        for (const bool item : {false, true}) {
            CAPTURE(source);
            CAPTURE(item);
            auto rig = StartKtf();
            Early()[1] = [source, item](Act& a) {
                Items(a, {10, source});
                if (item) a.commands.Insert(source, ItemIn{10, 0});
                else a.commands.Insert(source, ChildOf{10});
            };
            Early()[2] = [source](Act& a) {
                a.despawn.Entity(10);
                a.despawn.Entity(source);
            };
            KERNEL_REQUIRE_RUN_OK(rig->Run());
            Log().clear();
            KERNEL_REQUIRE_RUN_OK(rig->Run());
            CHECK_FALSE(rig->world().Alive(source));
            CHECK_MESSAGE(Notices().empty(), Joined());
        }
    }
}

TEST_CASE("relationship: a notice of step 0 is sent after the window spawns the source again: the observer sees the new one [ktf-notice-state-after]") {
    auto rig = StartKtf([](Registrar& r) {
        r.Hook<Item, &DespawnTenWhenFortyAdded>(HookTrigger::OnAdd, {.name = "DespawnTenWhenFortyAdded"});
        r.Observer<TargetDespawned<ChildOf>, &NoteSourceState>({.name = "td-state"});
    });
    Early()[1] = [](Act& a) {
        Items(a, {10, 20});
        a.commands.Insert(20, ChildOf{10});
    };
    // Step 0 of sync point B despawns 10 and 20 with it; the window of stage B spawns 20 again.
    Early()[2] = [](Act& a) { Items(a, {40}); };
    Middle()[2] = [](Act& a) { a.spawn.New(20, Item{200}); };
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    Log().clear();
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    World& world = rig->world();
    REQUIRE(world.Alive(20));
    CHECK(world.Get<Item>(20)->v == 200);
    CHECK(ParentOf(world, 20) == std::nullopt);
    CHECK(Notices() == std::vector<std::string>{"td:ChildOf:20>10"});
    CHECK_MESSAGE(Logged("state:20:200"), Joined());
}

TEST_CASE("relationship: no notice for a target that never lived, itself, a displaced source, a restore, the author's removal or the Host [ktf-notice-none]") {
    SUBCASE("a target that never lived, or itself") {
        auto rig = StartKtf();
        Early()[1] = [](Act& a) { Items(a, {20, 21, 22}); };
        Early()[2] = [](Act& a) {
            a.commands.Insert(20, ChildOf{99});
            a.commands.Insert(21, ChildOf{21});
            a.commands.Insert(22, ItemIn{99, 0});
            a.spawnChild.New(23, ChildOf{99});
        };
        KERNEL_REQUIRE_RUN_OK(rig->Run());
        Log().clear();
        KERNEL_REQUIRE_RUN_OK(rig->Run());
        CHECK(rig->world().Alive(23));
        CHECK(rig->world().RejectedRelationships() == 4U);
        CHECK(Notices().empty());
    }
    SUBCASE("a displaced source") {
        auto rig = StartKtf([](Registrar& r) { ObserveTargetDespawned<SeatedIn>(r); });
        Early()[1] = [](Act& a) { Items(a, {10, 22, 23}); };
        Early()[2] = [](Act& a) {
            a.commands.Insert(23, SeatedIn{10});
            a.commands.Insert(22, SeatedIn{10});
        };
        KERNEL_REQUIRE_RUN_OK(rig->Run());
        KERNEL_REQUIRE_RUN_OK(rig->Run());
        const auto rejected = Rejected(rig->world());
        REQUIRE(rejected.size() == 1U);
        CHECK(rejected[0].reason == RelationshipRejectReason::Displaced);
        CHECK(Notices().empty());
    }
    SUBCASE("a restore that despawns the targets, a Despawn relationship taken as Detach included") {
        auto rig = StartKtf();
        Early()[1] = [](Act& a) { Items(a, {20}); };
        Exclusive()[1] = [](ExclusiveWorld<>& world) { return SaveItems(world); };
        // 30 and 31 are born after the save, 20 attached to both: the restore takes 30 and 31 away.
        Early()[2] = [](Act& a) {
            Items(a, {30, 31});
            a.commands.Insert(20, ChildOf{30});
            a.commands.Insert(20, ItemIn{31, 0});
        };
        Exclusive()[3] = [](ExclusiveWorld<>& world) -> SystemResult {
            RestoreSet set;
            set.Alive(ItemSnapshot().alive);
            set.Column<Item>(ItemSnapshot().items);
            return world.Restore(std::move(set));
        };
        KERNEL_REQUIRE_RUN_OK(rig->Run());
        KERNEL_REQUIRE_RUN_OK(rig->Run());
        REQUIRE(ParentOf(rig->world(), 20) == 30);
        Log().clear();
        KERNEL_REQUIRE_RUN_OK(rig->Run());
        World& world = rig->world();
        CHECK_FALSE(world.Alive(30));
        CHECK_FALSE(world.Alive(31));
        CHECK(world.Alive(20));
        CHECK(ParentOf(world, 20) == std::nullopt);
        CHECK(world.Get<ItemIn>(20) == nullptr);
        CHECK_MESSAGE(Notices().empty(), Joined());
    }
    SUBCASE("the author's removal in the phase the target dies") {
        auto rig = StartKtf();
        Early()[1] = [](Act& a) {
            Items(a, {10, 20, 21});
            a.commands.Insert(20, ChildOf{10});
            a.commands.Insert(21, ItemIn{10, 0});
        };
        Early()[2] = [](Act& a) {
            a.commands.Remove<ChildOf>(20);
            a.commands.Remove<ItemIn>(21);
            a.despawn.Entity(10);
        };
        KERNEL_REQUIRE_RUN_OK(rig->Run());
        Log().clear();
        KERNEL_REQUIRE_RUN_OK(rig->Run());
        CHECK(rig->world().Alive(20));
        CHECK(rig->world().Alive(21));
        CHECK_MESSAGE(Notices().empty(), Joined());
    }
    SUBCASE("the Host's despawn") {
        auto rig = StartKtf();
        World& world = rig->world();
        world.Insert(10, Item{10});
        world.Insert(20, ChildOf{10});
        world.Insert(21, ItemIn{10, 0});
        KERNEL_REQUIRE_RUN_OK(rig->Run());
        Log().clear();
        REQUIRE(world.Despawn(10));
        CHECK_FALSE(world.Alive(20));
        CHECK(world.Alive(21));
        KERNEL_REQUIRE_RUN_OK(rig->Run());
        CHECK_MESSAGE(Notices().empty(), Joined());
    }
}

TEST_CASE("relationship: what an observer of a notice records goes to the next window [ktf-notice-records]") {
    auto rig = StartKtf([](Registrar& r) {
        r.Observer<TargetDespawned<ChildOf>, &MarkElevenOnNotice>({.name = "MarkElevenOnNotice"});
        r.AddSystem<&ReadItemOf11<'B'>>(In("ReadItemOf11B", "B"));
        r.AddSystem<&ReadItemOf11<'C'>>(In("ReadItemOf11C", "C"));
    });
    Early()[1] = [](Act& a) {
        Items(a, {10, 11});
        a.spawnChild.New(20, ChildOf{10});
    };
    // Told at sync point A; the observer's insert waits for step 0 of sync point B.
    Early()[2] = [](Act& a) { a.despawn.Entity(10); };
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    Log().clear();
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    CHECK(Notices() == std::vector<std::string>{"td:ChildOf:20>10"});
    CHECK_MESSAGE(Logged("B-sees-11:11"), Joined());
    CHECK_MESSAGE(Logged("C-sees-11:77"), Joined());
    REQUIRE(rig->world().Get<Item>(11) != nullptr);
    CHECK(rig->world().Get<Item>(11)->v == 77);
}

TEST_CASE("relationship: an exclusive System's despawn of a parent tells its sources before it returns [ktf-notice-immediate]") {
    auto rig = StartKtf();
    Early()[1] = [](Act& a) {
        Items(a, {10, 21});
        a.spawnChild.New(20, ChildOf{10});
        a.commands.Insert(21, ItemIn{10, 0});
    };
    Exclusive()[2] = [](ExclusiveWorld<>& world) -> SystemResult {
        auto gone = world.Despawn(10);
        REQUIRE(static_cast<bool>(gone));
        CHECK(*gone);
        CHECK_MESSAGE(Notices() == (std::vector<std::string>{"td:ChildOf:20>10", "td:ItemIn:21>10"}), Joined());
        return Ok();
    };
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    Log().clear();
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    CHECK_FALSE(rig->world().Alive(20));
    CHECK(rig->world().Alive(21));
    CHECK_MESSAGE(Notices() == (std::vector<std::string>{"td:ChildOf:20>10", "td:ItemIn:21>10"}), "told once: " << Joined());
}

TEST_CASE("relationship: an author's Despawn relationship of a source spawned under a ghost: the source never exists [ktf-author-despawn]") {
    auto rig = StartKtf([](Registrar& r) {
        r.Relationship<MountedOn>();
        r.Hook<MountedOn, &MountAdded>(HookTrigger::OnAdd, {.name = "MountAdded"});
        ObserveTargetDespawned<MountedOn>(r);
    });
    Early()[1] = [](Act& a) {
        Items(a, {10, 20});
        a.commands.Insert(20, MountedOn{10});
        a.despawn.Entity(10);
    };
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    World& world = rig->world();
    CHECK_FALSE(world.Alive(10));
    CHECK_FALSE(world.Alive(20));
    CHECK(world.RejectedRelationships() == 0U);
    CHECK(world.DroppedMissingEntity() == 0U);
    CHECK_MESSAGE(!Logged("mount+:20"), Joined());
    CHECK(Notices() == std::vector<std::string>{"td:MountedOn:20>10"});
}

TEST_CASE("relationship: a child spawned under a ghost parent in a hook round never exists, with no hook and no record [ktf-hook-round]") {
    auto rig = StartKtf([](Registrar& r) {
        r.Hook<Item, &GhostFamilyWhenFortyAdded>(HookTrigger::OnAdd, {.name = "GhostFamilyWhenFortyAdded"});
        r.Hook<ChildOf, &ChildOfAdded>(HookTrigger::OnAdd, {.name = "ChildOfAdded"});
    });
    Late()[1] = [](Act& a) { Items(a, {40}); };
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    World& world = rig->world();
    CHECK(world.Alive(40));
    CHECK_FALSE(world.Alive(10));
    CHECK_FALSE(world.Alive(20));
    CHECK(world.RejectedRelationships() == 0U);
    CHECK(world.DroppedMissingEntity() == 0U);
    CHECK(world.RejectedSpawns() == 0U);
    CHECK_MESSAGE(LoggedWith("hook-childof+:").empty(), Joined());
    CHECK(Notices() == std::vector<std::string>{"td:ChildOf:20>10"});
}

TEST_CASE("relationship: an exclusive System's attach and despawn now are one record each; its despawn tells the linked sources [ktf-immediate]") {
    auto rig = StartKtf();
    Early()[1] = [](Act& a) { Items(a, {10, 11, 20, 21}); };
    Exclusive()[2] = [](ExclusiveWorld<>& world) -> SystemResult {
        // Attach now, then despawn the parent now: the child goes with it, told.
        auto held = world.Insert(20, ChildOf{10});
        REQUIRE(static_cast<bool>(held));
        CHECK(*held);
        auto gone = world.Despawn(10);
        REQUIRE(static_cast<bool>(gone));
        CHECK(*gone);
        // Despawn a parent now, then attach to it now: it does not hold (as before), recorded, not told.
        auto other = world.Despawn(11);
        REQUIRE(static_cast<bool>(other));
        CHECK(*other);
        auto failed = world.Insert(21, ChildOf{11});
        REQUIRE(static_cast<bool>(failed));
        CHECK_FALSE(*failed);
        return Ok();
    };
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    Log().clear();
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    World& world = rig->world();
    CHECK_FALSE(world.Alive(20));
    CHECK(world.Alive(21));
    CHECK(ParentOf(world, 21) == std::nullopt);
    const auto rejected = Rejected(world);
    REQUIRE(rejected.size() == 1U);
    CHECK(rejected[0].entity == 21U);
    CHECK(rejected[0].target == 11U);
    CHECK(rejected[0].reason == RelationshipRejectReason::TargetNotAlive);
    CHECK(rejected[0].path == RelationshipPath::ImmediateChange);
    CHECK(Notices() == std::vector<std::string>{"td:ChildOf:20>10"});
}

TEST_CASE("relationship: a restore that puts back a source naming a target it despawns does not make it follow [ktf-restore]") {
    auto rig = StartKtf();
    Early()[1] = [](Act& a) { Items(a, {10, 20, 21}); };
    // The restore keeps 20 (ChildOf, Despawn) and 21 (ItemIn, Detach) and despawns 10, which both name.
    Exclusive()[2] = [](ExclusiveWorld<>& world) -> SystemResult {
        RestoreSet set;
        set.Alive({20, 21});
        set.Column<Item>({{20, Item{20}}, {21, Item{21}}});
        set.Column<ChildOf>({{20, ChildOf{10}}});
        set.Column<ItemIn>({{21, ItemIn{10, 0}}});
        return world.Restore(std::move(set));
    };
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    Log().clear();
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    World& world = rig->world();
    CHECK_FALSE(world.Alive(10));
    CHECK(world.Alive(20));
    CHECK(world.Alive(21));
    CHECK(ParentOf(world, 20) == std::nullopt);
    CHECK(world.Get<ItemIn>(21) == nullptr);
    const auto rejected = Rejected(world);
    REQUIRE(rejected.size() == 2U);
    for (const RejectedRelationship& one : rejected) {
        CAPTURE(one.entity);
        CHECK(one.target == 10U);
        CHECK(one.reason == RelationshipRejectReason::TargetNotAlive);
        CHECK(one.path == RelationshipPath::Restore);
    }
    CHECK_MESSAGE(Notices().empty(), Joined());
}

// ---- Review of kernel-follow-target S5

namespace {
// An observer of the notice that puts the old entity 50 under the despawned target (its record goes to the next window).
SystemResult AttachFiftyToDespawned(On<TargetDespawned<ChildOf>> on, Commands commands) {
    commands.Insert(50, ChildOf{on.DespawnedTarget()});
    return Ok();
}
} // namespace

TEST_CASE("relationship: what an observer of a notice records under the despawned target does not hold: the target died before it ran [ktf-notice-records-dead-target]") {
    // Declaration 3.2: an observer's window starts when the step that runs it starts, so the target despawned
    // before that step lived in no window of its record (TargetNotAlive, not a follower).
    auto rig = StartKtf([](Registrar& r) {
        r.Observer<TargetDespawned<ChildOf>, &AttachFiftyToDespawned>({.name = "AttachFiftyToDespawned"});
    });
    Early()[1] = [](Act& a) {
        Items(a, {10, 20, 50});
        a.commands.Insert(20, ChildOf{10});
    };
    Early()[2] = [](Act& a) { a.despawn.Entity(10); };
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    REQUIRE(Kids(rig->world(), 10) == std::vector<EntityId>{20});
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    World& world = rig->world();
    CHECK_FALSE(world.Alive(10));
    CHECK_FALSE(world.Alive(20));
    CHECK(world.Alive(50));
    CHECK(ParentOf(world, 50) == std::nullopt);
    const auto rejected = world.Diagnostics<RejectedRelationship>();
    REQUIRE(rejected.size() == 1U);
    CHECK(rejected[0].entity == 50U);
    CHECK(rejected[0].reason == RelationshipRejectReason::TargetNotAlive);
}

TEST_CASE("relationship: an old entity moved under an old follower goes in the next round of step 2b, after it, whatever the ids [ktf-follower-rounds]") {
    // P 10 despawned; A 30 moved under P; B 15 moved under A in the same application. Round 1 takes A (its
    // target died at step 2); round 2 takes B (its target died at round 1), so B goes after A though 15 < 30.
    auto rig = StartKtf();
    Early()[1] = [](Act& a) { Items(a, {10, 15, 30}); };
    Early()[2] = [](Act& a) {
        a.commands.Insert(30, ChildOf{10});
        a.commands.Insert(15, ChildOf{30});
        a.despawn.Entity(10);
    };
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    Log().clear();
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    World& world = rig->world();
    CHECK_FALSE(world.Alive(10));
    CHECK_FALSE(world.Alive(30));
    CHECK_FALSE(world.Alive(15));
    CHECK_MESSAGE(IndexOf("rm:10") >= 0, Joined());
    CHECK_MESSAGE(IndexOf("rm:10") < IndexOf("rm:30"), Joined());
    CHECK_MESSAGE(IndexOf("rm:30") < IndexOf("rm:15"), Joined());
    CHECK(world.Diagnostics<RejectedRelationship>().empty());
    CHECK(world.DroppedMissingEntity() == 2U);
    CHECK(Notices() == (std::vector<std::string>{"td:ChildOf:15>30", "td:ChildOf:30>10"}));
}
