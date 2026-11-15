// SPIKE (not for merge): one deferred queue with a run-level tag per record,
// for nested schedule runs from an ExclusiveWorld System (K0 declaration,
// section 3.1 and section 10 items 1, 2, 16, 18, 19). Cases A to J and a rough
// cost measurement. Expectations are written first; a case whose actual
// behaviour differs is left failing, not adjusted.

#include "WorldTestSupport.hpp"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <string>
#include <vector>


namespace {

using namespace WorldTest;
using GYO::Kernel::NestedSpikeAccess;

std::string Join(const std::vector<std::string>& parts) {
    std::string out;
    for (const std::string& part : parts) out += (out.empty() ? "" : " ") + part;
    return out;
}

ScheduleOptions ClockSchedule(std::string name, Domain domain, std::vector<std::string> stages) {
    ScheduleOptions s;
    s.name = std::move(name);
    s.domain = domain;
    s.clock = true;
    s.stages = std::move(stages);
    return s;
}

SystemOptions In(std::string name, Zone zone, std::string schedule, std::string stage, std::vector<std::string> before = {},
                 std::vector<std::string> after = {}) {
    return Sys(std::move(name), zone, {At(std::move(schedule), std::move(stage), std::move(before), std::move(after))});
}

// ---- Shared Systems

SystemResult RunsInner(ExclusiveWorld world) { return world.RunSchedule("Inner"); }
SystemResult RunsInner2(ExclusiveWorld world) { return world.RunSchedule("Inner2"); }
SystemResult RunsTick(ExclusiveWorld world) { return world.RunSchedule("Tick"); }
SystemResult DespawnsOne(Despawn despawn) { return despawn.Entity(1); }
SystemResult ZoneCInsertsPosOne(CommandsFor<Inserts<Pos>, Removes<>> commands) {
    commands.Insert(1, Pos{1});
    return Ok();
}

// ---- A

SystemResult ASpawnsAndInserts(SpawnWithId<Bundle<Tag>> spawn, CommandsFor<Inserts<Tag>, Removes<>> commands) {
    spawn.New(10, Tag{10});
    commands.Insert(1, Tag{1});
    return Ok();
}
SystemResult ARunsInnerAndLooks(ExclusiveWorld world) {
    Log().push_back(std::string("X-before:tag1=") + (world.Get<Tag>(1) ? "yes" : "no") +
                    " tag10=" + (world.Get<Tag>(10) ? "yes" : "no"));
    auto result = world.RunSchedule("Inner");
    Log().push_back(std::string("X-after:tag1=") + (world.Get<Tag>(1) ? "yes" : "no") +
                    " tag5=" + (world.Get<Tag>(5) ? "yes" : "no"));
    return result;
}
SystemResult ADoesNotRunAndLooks(ExclusiveWorld) { return Ok(); }
SystemResult AAfterInserts(CommandsFor<Inserts<Tag>, Removes<>> commands) {
    commands.Insert(2, Tag{2});
    return Ok();
}
SystemResult AInnerInserts(CommandsFor<Inserts<Tag>, Removes<>> commands) {
    commands.Insert(5, Tag{5});
    return Ok();
}
SystemResult AInnerLooks(Query<Read<Tag>> tags) {
    Log().push_back("inner-Y:tags=" + std::to_string(tags.Count()));
    return Ok();
}

void ARegistry(Registrar& r, bool nested) {
    Data(r);
    r.Schedule(ClockSchedule("Inner", Domain::Frame, {"X", "Y"}));
    r.AddSystem<&ASpawnsAndInserts>(B("P", "A", {"X"}));
    if (nested) {
        r.AddSystem<&ARunsInnerAndLooks>(B("X", "A", {"Q"}));
    } else {
        r.AddSystem<&ADoesNotRunAndLooks>(B("X", "A", {"Q"}));
    }
    r.AddSystem<&AAfterInserts>(B("Q", "A"));
    r.AddSystem<&AInnerInserts>(In("IR", Zone::B, "Inner", "X"));
    r.AddSystem<&AInnerLooks>(In("IL", Zone::B, "Inner", "Y"));
}

void AHostData(World& world) {
    world.Insert(1, Mode{0});
    world.Insert(2, Mode{0});
    world.Insert(5, Mode{0});
}

TEST_CASE("spike nested queue A: outer records stay for the outer sync point; the inner schedule does not see them") {
    for (const bool verification : {false, true}) {
        CAPTURE(verification);
        auto nestedRig = MakeRig([](Registrar& r) { ARegistry(r, true); }, verification);
        AHostData(nestedRig->world());
        Log().clear();
        KERNEL_REQUIRE_RUN_OK(nestedRig->Run());
        // Expected: X sees nothing of P yet; the inner sync point applies only IR's
        // record (Y sees one Tag: entity 5); back in X, entity 1 still has no Tag.
        CHECK(Join(Log()) == "X-before:tag1=no tag10=no inner-Y:tags=1 X-after:tag1=no tag5=yes");
        // Expected: the outer sync point applied P's (before X) and Q's (after X) records.
        World& w = nestedRig->world();
        REQUIRE(w.Get<Tag>(1) != nullptr);
        CHECK(w.Get<Tag>(1)->t == 1);
        REQUIRE(w.Get<Tag>(10) != nullptr);
        CHECK(w.Get<Tag>(10)->t == 10);
        REQUIRE(w.Get<Tag>(2) != nullptr);
        CHECK(w.Get<Tag>(2)->t == 2);
        REQUIRE(w.Get<Tag>(5) != nullptr);
        CHECK(NestedSpikeAccess::Pending(w) == 0);

        // Same result as not nesting: Tick without the nested run, then Inner from outside.
        auto flatRig = MakeRig([](Registrar& r) { ARegistry(r, false); }, verification);
        AHostData(flatRig->world());
        KERNEL_REQUIRE_RUN_OK(flatRig->Run());
        KERNEL_REQUIRE_RUN_OK(flatRig->Run("Inner"));
        CHECK(flatRig->world().Summary().Text() == w.Summary().Text());
        CHECK(flatRig->world().Stamp() != w.Stamp());  // stamps are not part of the summary (expected to differ)
    }
}

// ---- B (item 1)

TEST_CASE("spike nested queue B: an outer zone C insert and an inner zone B despawn of the same entity: Z5") {
    SUBCASE("with the outer zone C insert: Z5 at the inner sync point, no despawn") {
        auto rig = MakeRig([](Registrar& r) {
            Data(r);
            r.Schedule(ClockSchedule("Inner", Domain::Frame, {"X"}));
            r.AddSystem<&ZoneCInsertsPosOne>(C("PC", "A", {"X"}));
            r.AddSystem<&RunsInner>(B("X", "A"));
            r.AddSystem<&DespawnsOne>(In("ID", Zone::B, "Inner", "X"));
        }, false);
        rig->world().Insert(1, Tag{0});
        const auto result = rig->Run();
        CHECK_MESSAGE(HasCode(result, KernelErrorCode::ZoneCDespawn), Text(result));
        CHECK_MESSAGE(Text(result).find("schedule 'Inner'") != std::string::npos, Text(result));
        CHECK(rig->world().Alive(1));
        CHECK(rig->world().Get<Pos>(1) == nullptr);
        MESSAGE("B error handler calls: " << rig->recorded.size());
    }
    SUBCASE("control: without the outer record the despawn is applied") {
        auto rig = MakeRig([](Registrar& r) {
            Data(r);
            r.Schedule(ClockSchedule("Inner", Domain::Frame, {"X"}));
            r.AddSystem<&RunsInner>(B("X", "A"));
            r.AddSystem<&DespawnsOne>(In("ID", Zone::B, "Inner", "X"));
        }, false);
        rig->world().Insert(1, Tag{0});
        KERNEL_REQUIRE_RUN_OK(rig->Run());
        CHECK_FALSE(rig->world().Alive(1));
    }
}

// ---- C (item 18, three levels)

void CRegistry(Registrar& r, bool recordAtLevel0, bool recordAtLevel1) {
    Data(r);
    r.Schedule(ClockSchedule("Inner", Domain::Frame, {"X"}));
    r.Schedule(ClockSchedule("Inner2", Domain::Loading, {"Z"}));
    if (recordAtLevel0) r.AddSystem<&ZoneCInsertsPosOne>(C("PC", "A", {"X"}));
    r.AddSystem<&RunsInner>(B("X", "A"));
    if (recordAtLevel1) r.AddSystem<&ZoneCInsertsPosOne>(In("IC", Zone::C, "Inner", "X", {"XB"}));
    r.AddSystem<&RunsInner2>(In("XB", Zone::B, "Inner", "X"));
    r.AddSystem<&DespawnsOne>(In("ID2", Zone::B, "Inner2", "Z"));
}

TEST_CASE("spike nested queue C: A runs B, B runs C; a zone C insert at the outermost level, a zone B despawn in C: Z5") {
    SUBCASE("record at level 0 (not the nearest outer level)") {
        auto rig = MakeRig([](Registrar& r) { CRegistry(r, true, false); }, false);
        rig->world().Insert(1, Tag{0});
        const auto result = rig->Run();
        CHECK_MESSAGE(HasCode(result, KernelErrorCode::ZoneCDespawn), Text(result));
        CHECK_MESSAGE(Text(result).find("schedule 'Inner2'") != std::string::npos, Text(result));
        CHECK(rig->world().Alive(1));
    }
    SUBCASE("record at level 1") {
        auto rig = MakeRig([](Registrar& r) { CRegistry(r, false, true); }, false);
        rig->world().Insert(1, Tag{0});
        const auto result = rig->Run();
        CHECK_MESSAGE(HasCode(result, KernelErrorCode::ZoneCDespawn), Text(result));
        CHECK(rig->world().Alive(1));
    }
    SUBCASE("control: no record, the despawn three levels down is applied") {
        auto rig = MakeRig([](Registrar& r) { CRegistry(r, false, false); }, false);
        rig->world().Insert(1, Tag{0});
        KERNEL_REQUIRE_RUN_OK(rig->Run());
        CHECK_FALSE(rig->world().Alive(1));
    }
}

// ---- D (item 18, the outer schedule's hook queue)

SystemResult DSpawnsVel(SpawnWithId<Bundle<Vel>> spawn, CurrentTick tick) {
    if (tick.Tick() == 1) spawn.New(2, Vel{2});
    return Ok();
}
SystemResult DZoneCHookInsertsPos(HookCtx, CommandsFor<Inserts<Pos>, Removes<>> commands) {
    commands.Insert(1, Pos{1});
    return Ok();
}

TEST_CASE("spike nested queue D: a zone C insert in the outer schedule's hook queue and an inner zone B despawn: Z5") {
    for (const bool withHook : {true, false}) {
        CAPTURE(withHook);
        auto rig = MakeRig([withHook](Registrar& r) {
            Data(r);
            r.Schedule(ClockSchedule("Inner", Domain::Frame, {"X"}));
            r.AddSystem<&DSpawnsVel>(C("S1", "A"));
            r.AddSystem<&RunsInner>(B("X", "B"));
            r.AddSystem<&DespawnsOne>(In("ID", Zone::B, "Inner", "X"));
            if (withHook) r.Hook<Vel, &DZoneCHookInsertsPos>(HookTrigger::OnAdd, {.name = "DHook", .zone = Zone::C});
        }, false);
        rig->world().Insert(1, Tag{0});
        const auto result = rig->Run();
        if (withHook) {
            CHECK_MESSAGE(HasCode(result, KernelErrorCode::ZoneCDespawn), Text(result));
            CHECK(rig->world().Alive(1));
        } else {
            CHECK_MESSAGE(static_cast<bool>(result), Text(result));
            CHECK_FALSE(rig->world().Alive(1));
        }
    }
}

// ---- E (the reverse direction)

SystemResult ZoneCInsertsPosOneLogged(CommandsFor<Inserts<Pos>, Removes<>> commands) {
    commands.Insert(1, Pos{9});
    Log().push_back("inner-c-insert");
    return Ok();
}

TEST_CASE("spike nested queue E: an outer zone B despawn and an inner zone C insert of the same entity") {
    auto rig = MakeRig([](Registrar& r) {
        Data(r);
        r.Schedule(ClockSchedule("Inner", Domain::Frame, {"X"}));
        r.AddSystem<&DespawnsOne>(B("PB", "A", {"X"}));
        r.AddSystem<&RunsInner>(B("X", "A"));
        r.AddSystem<&ZoneCInsertsPosOneLogged>(In("IC", Zone::C, "Inner", "X"));
    }, false);
    rig->world().Insert(1, Tag{0});
    Log().clear();
    const auto result = rig->Run();
    // Expected: the inner sync point applies Pos to entity 1; the outer sync point's
    // recheck sees the zone C column and reports Z5; entity 1 stays, with Pos.
    CHECK_MESSAGE(HasCode(result, KernelErrorCode::ZoneCDespawn), Text(result));
    CHECK_MESSAGE(Text(result).find("schedule 'Tick'") != std::string::npos, Text(result));
    CHECK(rig->world().Alive(1));
    CHECK(rig->world().Get<Pos>(1) != nullptr);
    MESSAGE("E actual: " << Text(result));
}

// ---- F (items 2, 19)

SystemResult FSpawnsVel(SpawnWithId<Bundle<Vel>> spawn) {
    spawn.New(2, Vel{2});
    return Ok();
}
SystemResult FOuterInserts(CommandsFor<Inserts<Tag>, Removes<>> commands) {
    commands.Insert(1, Tag{1});
    return Ok();
}
SystemResult FInnerInserts(CommandsFor<Inserts<Tag>, Removes<>> commands) {
    commands.Insert(5, Tag{5});
    return Ok();
}
SystemResult FInnerHook(HookCtx ctx, CommandsFor<Inserts<Mode>, Removes<>> commands) {
    commands.Insert(ctx.Entity(), Mode{7});
    return Ok();
}
SystemResult FInnerFails(CommandsFor<Inserts<Tag>, Removes<>> commands) {
    commands.Insert(6, Tag{6});
    Log().push_back("pending=" + std::to_string(NestedSpikeAccess::Pending(*KeptWorld())));
    return Engine::Base::Err(KernelError(KernelErrorCode::SystemFailed, "inner fails"));
}

TEST_CASE("spike nested queue F: an inner Err interrupts the World; the whole queue and every hook queue are empty") {
    auto rig = MakeRig([](Registrar& r) {
        Data(r);
        r.Schedule(ClockSchedule("Inner", Domain::Frame, {"X", "Y"}));
        r.AddSystem<&FSpawnsVel>(C("S1", "A"));
        r.AddSystem<&FOuterInserts>(B("P", "B", {"X"}));
        r.AddSystem<&RunsInner>(B("X", "B"));
        r.AddSystem<&FInnerInserts>(In("IR", Zone::B, "Inner", "X"));
        r.AddSystem<&FInnerFails>(In("IE", Zone::B, "Inner", "Y"));
        r.Hook<Vel, &DZoneCHookInsertsPos>(HookTrigger::OnAdd, {.name = "OuterHook", .zone = Zone::C});
        r.Hook<Tag, &FInnerHook>(HookTrigger::OnAdd, {.name = "InnerHook", .zone = Zone::B});
    }, false);
    rig->world().Insert(1, Mode{0});
    rig->world().Insert(5, Mode{0});  // the inner insert into 5 adds a cell: InnerHook records into Inner's queue
    rig->world().Insert(6, Mode{0});
    KeptWorld() = &rig->world();
    Log().clear();
    const auto result = rig->Run();
    KeptWorld() = nullptr;
    CHECK(HasCode(result, KernelErrorCode::SystemFailed));
    CHECK(rig->world().State() == WorldState::Interrupted);
    // Before the Err: level 0 window (P), level 1 window (IE), Tick's hook queue (OuterHook), Inner's (InnerHook).
    CHECK(Join(Log()) == "pending=4");
    CHECK(NestedSpikeAccess::Pending(rig->world()) == 0);
    MESSAGE("F error handler calls: " << rig->recorded.size() << " (the handler-once rule is out of the spike's scope)");
}

// ---- G (item 16)

SystemResult GDespawnsThree(Despawn despawn) { return despawn.Entity(3); }
SystemResult GSpawnsThree(SpawnWithId<Bundle<Tag>> spawn) {
    spawn.New(3, Tag{33});
    return Ok();
}
SystemResult GSpawnsFour(SpawnWithId<Bundle<Tag>> spawn) {
    spawn.New(4, Tag{44});
    return Ok();
}
SystemResult GDespawnsAndSpawnsThree(Despawn despawn, SpawnWithId<Bundle<Tag>> spawn) {
    if (auto r = despawn.Entity(3); !r) return r;
    spawn.New(3, Tag{33});
    return Ok();
}

std::unique_ptr<Rig> GRig(bool outerDespawn, SystemResult (*inner)(SpawnWithId<Bundle<Tag>>)) {
    return MakeRig([outerDespawn, inner](Registrar& r) {
        Data(r);
        r.Schedule(ClockSchedule("Inner", Domain::Frame, {"X"}));
        if (outerDespawn) r.AddSystem<&GDespawnsThree>(B("PD", "A", {"X"}));
        r.AddSystem<&RunsInner>(B("X", "A"));
        if (inner == &GSpawnsThree) r.AddSystem<&GSpawnsThree>(In("IS", Zone::B, "Inner", "X"));
        if (inner == &GSpawnsFour) r.AddSystem<&GSpawnsFour>(In("IS", Zone::B, "Inner", "X"));
    }, false);
}

TEST_CASE("spike nested queue G: an outer despawn and an inner SpawnWithId of the same id") {
    SUBCASE("check off: the step 4 GYO_ASSERT (alive, not despawned)") {
        auto rig = GRig(true, &GSpawnsThree);
        rig->world().Insert(3, Tag{3});
        NestedSpikeAccess::SetRespawnCheck(rig->world(), false);
        GYO_CHECK_ASSERTS(rig->Run());
        CHECK(rig->world().State() == WorldState::Interrupted);
    }
    SUBCASE("check on: Err, nothing applied") {
        auto rig = GRig(true, &GSpawnsThree);
        rig->world().Insert(3, Tag{3});
        const auto result = rig->Run();
        CHECK_MESSAGE(HasCode(result, KernelErrorCode::NestedRespawn), Text(result));
        CHECK(rig->world().Alive(3));
        CHECK(rig->world().Get<Tag>(3)->t == 3);
    }
    SUBCASE("check on: the inner spawn is another id: allowed") {
        auto rig = GRig(true, &GSpawnsFour);
        rig->world().Insert(3, Tag{3});
        KERNEL_REQUIRE_RUN_OK(rig->Run());
        CHECK_FALSE(rig->world().Alive(3));
        CHECK(rig->world().Get<Tag>(4)->t == 44);
    }
    SUBCASE("check off: the id is not alive; outer despawn, inner spawn of it: silently dead at the end") {
        // Not nested (one window): despawn (no-op) then spawn: entity 3 alive at the end.
        auto rig = GRig(true, &GSpawnsThree);
        NestedSpikeAccess::SetRespawnCheck(rig->world(), false);
        const auto result = rig->Run();
        MESSAGE("G4 actual: " << Text(result) << ", alive(3)=" << rig->world().Alive(3));
        CHECK(static_cast<bool>(result));
        CHECK_FALSE(rig->world().Alive(3));  // recorded as the actual behaviour: differs from one window
    }
    SUBCASE("check on: the id is not alive: Err as well (the check looks at the despawn record, not at liveness)") {
        auto rig = GRig(true, &GSpawnsThree);
        const auto result = rig->Run();
        CHECK_MESSAGE(HasCode(result, KernelErrorCode::NestedRespawn), Text(result));
    }
    SUBCASE("check on: despawn and spawn of the same id inside one inner window: allowed") {
        auto rig = MakeRig([](Registrar& r) {
            Data(r);
            r.Schedule(ClockSchedule("Inner", Domain::Frame, {"X"}));
            r.AddSystem<&RunsInner>(B("X", "A"));
            r.AddSystem<&GDespawnsAndSpawnsThree>(In("IDS", Zone::B, "Inner", "X"));
        }, false);
        rig->world().Insert(3, Tag{3});
        KERNEL_REQUIRE_RUN_OK(rig->Run());
        CHECK(rig->world().Get<Tag>(3)->t == 33);
    }
}

// ---- H (the key is unique per level)

SystemResult HOuterInserts(CommandsFor<Inserts<Tag>, Removes<>> commands) {
    commands.Insert(1, Tag{100});
    return Ok();
}
SystemResult HInnerInserts(CommandsFor<Inserts<Tag>, Removes<>> commands) {
    commands.Insert(1, Tag{200});
    return Ok();
}
SystemResult HRunsInnerAndLooks(ExclusiveWorld world) {
    auto result = world.RunSchedule("Inner");
    const Tag* tag = world.Get<Tag>(1);
    Log().push_back("X-after:tag1=" + (tag ? std::to_string(tag->t) : std::string("none")));
    return result;
}

TEST_CASE("spike nested queue H: outer and inner records with the same (entity, component, planPos, recSeq)") {
    auto rig = MakeRig([](Registrar& r) {
        Data(r);
        r.Schedule(ClockSchedule("Inner", Domain::Frame, {"X"}));
        r.AddSystem<&HOuterInserts>(B("P0", "A", {"X"}));
        r.AddSystem<&HRunsInnerAndLooks>(B("X", "A"));
        r.AddSystem<&HInnerInserts>(In("I0", Zone::B, "Inner", "X"));
    }, false);
    const Plan* outer = rig->built.registry->Frozen().PlanOf("Tick");
    const Plan* inner = rig->built.registry->Frozen().PlanOf("Inner");
    REQUIRE(outer != nullptr);
    REQUIRE(inner != nullptr);
    REQUIRE(PositionOf(*outer, "P0") == PositionOf(*inner, "I0"));  // same planPos; recSeq 0 for both
    rig->world().Insert(1, Mode{0});
    Log().clear();
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    CHECK(Join(Log()) == "X-after:tag1=200");  // the inner record applied at the inner sync point
    CHECK(rig->world().Get<Tag>(1)->t == 100);  // the outer record applied at the outer sync point, after
}

// ======== J to T (coordinator's added cases). Each runs nested and in one window
// (the inner System mounted in Tick stage A after P, no X), and prints both.

struct ReqA { std::int32_t x; };  // request of Tgt (Shared, zone B)
struct ReqB { std::int32_t x; };  // a second request of Tgt
struct Tgt { std::int32_t v; };   // the funnel target (Exclusive, zone B)
Tgt TgtFromA(const ReqA& a) { return Tgt{a.x * 10}; }
Tgt TgtFromB(const ReqB& b) { return Tgt{b.x + 1000}; }

void FunnelData(Registrar& r) {
    r.Component<ReqA>({.name = "ReqA", .zone = Zone::B, .writePolicy = WritePolicy::Shared});
    r.Component<ReqB>({.name = "ReqB", .zone = Zone::B, .writePolicy = WritePolicy::Shared});
    r.Component<Tgt>({.name = "Tgt", .zone = Zone::B});
    r.InitialValue<Tgt, &TgtFromA>();
    r.InitialValue<Tgt, &TgtFromB>();
}

// P in Tick stage A; nested: X (RunsInner) after P and Q in Inner stage X;
// one window: Q in Tick stage A after P.
template <auto OuterFn, auto InnerFn>
void Pair(Registrar& r, bool nested, Zone outerZone = Zone::B, Zone innerZone = Zone::B) {
    r.Schedule(ClockSchedule("Inner", Domain::Frame, {"X", "Y"}));
    if (nested) {
        r.AddSystem<OuterFn>(Sys("P", outerZone, {At("Tick", "A", {"X"})}));
        r.AddSystem<&RunsInner>(B("X", "A"));
        r.AddSystem<InnerFn>(In("Q", innerZone, "Inner", "X"));
    } else {
        r.AddSystem<OuterFn>(Sys("P", outerZone, {At("Tick", "A", {"Q"})}));
        r.AddSystem<InnerFn>(Sys("Q", innerZone, {At("Tick", "A")}));
    }
}

std::string Opt(const std::int32_t* v) { return v ? std::to_string(*v) : std::string("none"); }

// ---- J (funnel 1)
SystemResult JPRequests(CommandsFor<Inserts<ReqA>, Removes<>> c) {
    c.Insert(1, ReqA{3});
    return Ok();
}
SystemResult JQReadsTgt(Query<Read<Tgt>> t) {
    Log().push_back("Q:tgt=" + std::to_string(t.Count()));
    return Ok();
}
SystemResult JInnerYReadsTgt(Query<Read<Tgt>> t) {
    Log().push_back("innerY:tgt=" + std::to_string(t.Count()));
    return Ok();
}

TEST_CASE("spike nested queue J: funnel 1: an outer request, the inner schedule reads the target") {
    for (const bool nested : {true, false}) {
        CAPTURE(nested);
        auto rig = MakeRig([nested](Registrar& r) {
            Data(r);
            FunnelData(r);
            Pair<&JPRequests, &JQReadsTgt>(r, nested);
            if (nested) r.AddSystem<&JInnerYReadsTgt>(In("QY", Zone::B, "Inner", "Y"));
        }, false);
        rig->world().Insert(1, Mode{0});
        Log().clear();
        KERNEL_REQUIRE_RUN_OK(rig->Run());
        const Tgt* t = rig->world().Get<Tgt>(1);
        MESSAGE("J " << std::string(nested ? "nested" : "one-window") << ": log=[" << Join(Log()) << "] final Tgt=" << (t ? std::to_string(t->v) : "none"));
        CHECK(Join(Log()) == (nested ? "Q:tgt=0 innerY:tgt=0" : "Q:tgt=0"));
        REQUIRE(t != nullptr);
        CHECK(t->v == 30);
    }
}

// ---- K (funnel 2)
SystemResult KQInsertsTgt(CommandsFor<Inserts<Tgt>, Removes<>> c) {
    c.Insert(1, Tgt{77});
    return Ok();
}
SystemResult KHookOnTgt(HookCtx ctx, Query<Read<Tgt>> t) {
    const Tgt* v = t.Get<Tgt>(ctx.Entity());
    Log().push_back("OnAdd(Tgt)=" + std::string(v ? std::to_string(v->v) : "none"));
    return Ok();
}

TEST_CASE("spike nested queue K: funnel 2: an outer request, an inner explicit insert of the target") {
    for (const bool nested : {true, false}) {
        CAPTURE(nested);
        auto rig = MakeRig([nested](Registrar& r) {
            Data(r);
            FunnelData(r);
            Pair<&JPRequests, &KQInsertsTgt>(r, nested);
            r.Hook<Tgt, &KHookOnTgt>(HookTrigger::OnAdd, {.name = "KHook", .zone = Zone::B});
        }, false);
        rig->world().Insert(1, Mode{0});
        Log().clear();
        KERNEL_REQUIRE_RUN_OK(rig->Run());
        const Tgt* t = rig->world().Get<Tgt>(1);
        MESSAGE("K " << std::string(nested ? "nested" : "one-window") << ": hooks=[" << Join(Log()) << "] final Tgt=" << (t ? std::to_string(t->v) : "none"));
        REQUIRE(t != nullptr);
        CHECK(t->v == 77);
        CHECK(Join(Log()) == "OnAdd(Tgt)=77");
    }
}

// ---- L (funnel 3)
SystemResult LPInsertsA1(CommandsFor<Inserts<ReqA>, Removes<>> c) {
    c.Insert(1, ReqA{1});
    return Ok();
}
SystemResult LQInsertsA2(CommandsFor<Inserts<ReqA>, Removes<>> c) {
    c.Insert(1, ReqA{2});
    return Ok();
}

TEST_CASE("spike nested queue L: funnel 3: outer request R=1, inner request R=2") {
    std::string results[2];
    for (const bool nested : {true, false}) {
        auto rig = MakeRig([nested](Registrar& r) {
            Data(r);
            FunnelData(r);
            Pair<&LPInsertsA1, &LQInsertsA2>(r, nested);
        }, false);
        rig->world().Insert(1, Mode{0});
        KERNEL_REQUIRE_RUN_OK(rig->Run());
        const ReqA* a = rig->world().Get<ReqA>(1);
        const Tgt* t = rig->world().Get<Tgt>(1);
        results[nested ? 0 : 1] = "R=" + Opt(a ? &a->x : nullptr) + " T=" + Opt(t ? &t->v : nullptr);
    }
    MESSAGE("L nested: " << results[0] << " | one-window: " << results[1]);
    CHECK(results[0] == "R=1 T=20");  // scan's prediction: R=a, T=f(b)
    CHECK(results[1] == "R=2 T=20");  // one window: the later (planPos) insert wins both
}

// ---- M (funnel 4)
SystemResult MPInsertsA(CommandsFor<Inserts<ReqA>, Removes<>> c) {
    c.Insert(1, ReqA{4});
    return Ok();
}
SystemResult MQInsertsB(CommandsFor<Inserts<ReqB>, Removes<>> c) {
    c.Insert(1, ReqB{4});
    return Ok();
}

TEST_CASE("spike nested queue M: funnel 4: outer request R1 (lower ComponentId), inner request R2, same target") {
    std::string results[2];
    for (const bool nested : {true, false}) {
        auto rig = MakeRig([nested](Registrar& r) {
            Data(r);
            FunnelData(r);
            Pair<&MPInsertsA, &MQInsertsB>(r, nested);
        }, false);
        const auto a = rig->world().Types().ComponentIdOf<ReqA>();
        const auto b = rig->world().Types().ComponentIdOf<ReqB>();
        REQUIRE(a.has_value());
        REQUIRE(b.has_value());
        REQUIRE(*a < *b);  // R1 = ReqA has the lower ComponentId
        rig->world().Insert(1, Mode{0});
        KERNEL_REQUIRE_RUN_OK(rig->Run());
        const Tgt* t = rig->world().Get<Tgt>(1);
        results[nested ? 0 : 1] = "T=" + Opt(t ? &t->v : nullptr);
    }
    MESSAGE("M nested: " << results[0] << " (40 = from ReqA, 1004 = from ReqB) | one-window: " << results[1]);
    CHECK(results[0] == "T=1004");  // scan: decided by the inner R2
    CHECK(results[1] == "T=40");    // one window: the lower ComponentId R1
}

// ---- N (remove vs insert)
SystemResult NPRemoves(CommandsFor<Inserts<>, Removes<Tag>> c) {
    c.Remove<Tag>(1);
    return Ok();
}
SystemResult NQInserts(CommandsFor<Inserts<Tag>, Removes<>> c) {
    c.Insert(1, Tag{9});
    return Ok();
}

TEST_CASE("spike nested queue N: outer remove of C, inner insert of C") {
    std::string results[2];
    for (const bool nested : {true, false}) {
        auto rig = MakeRig([nested](Registrar& r) {
            Data(r);
            Pair<&NPRemoves, &NQInserts>(r, nested);
        }, false);
        rig->world().Insert(1, Tag{0});
        KERNEL_REQUIRE_RUN_OK(rig->Run());
        const Tag* t = rig->world().Get<Tag>(1);
        results[nested ? 0 : 1] = "C=" + Opt(t ? &t->t : nullptr);
    }
    MESSAGE("N nested: " << results[0] << " | one-window: " << results[1]);
    CHECK(results[0] == "C=none");
    CHECK(results[1] == "C=9");
}

// ---- O (insert vs insert)
SystemResult OPInserts(CommandsFor<Inserts<Tag>, Removes<>> c) {
    c.Insert(1, Tag{1});
    return Ok();
}
SystemResult OQInserts(CommandsFor<Inserts<Tag>, Removes<>> c) {
    c.Insert(1, Tag{2});
    return Ok();
}

TEST_CASE("spike nested queue O: outer insert C=1, inner insert C=2 (Shared)") {
    std::string results[2];
    for (const bool nested : {true, false}) {
        auto rig = MakeRig([nested](Registrar& r) {
            Data(r);
            Pair<&OPInserts, &OQInserts>(r, nested);
        }, false);
        rig->world().Insert(1, Mode{0});
        KERNEL_REQUIRE_RUN_OK(rig->Run());
        const Tag* t = rig->world().Get<Tag>(1);
        results[nested ? 0 : 1] = "C=" + Opt(t ? &t->t : nullptr);
    }
    MESSAGE("O nested: " << results[0] << " | one-window: " << results[1]);
    CHECK(results[0] == "C=1");
    CHECK(results[1] == "C=2");
}

// ---- P (insert into a spawn not applied yet)
SystemResult PPSpawns(Spawn<Bundle<Tag>> spawn, ResMut<Out> out) {
    auto made = spawn.New(Tag{0});
    if (!made) return Engine::Base::Err(std::move(made).error());
    out->value = static_cast<std::int64_t>(*made);
    return Ok();
}
SystemResult PQInsertsIntoSpawned(Res<Out> out, CommandsFor<Inserts<Mode>, Removes<>> c) {
    c.Insert(static_cast<EntityId>(out->value), Mode{5});
    return Ok();
}
SystemResult PPSpawnsWithId(SpawnWithId<Bundle<Tag>> spawn) {
    spawn.New(600, Tag{0});
    return Ok();
}
SystemResult PQInsertsInto600(CommandsFor<Inserts<Mode>, Removes<>> c) {
    c.Insert(600, Mode{5});
    return Ok();
}

TEST_CASE("spike nested queue P: an outer spawn, an inner insert into the spawned id") {
    SUBCASE("Spawn (allotter), the id passed through a resource") {
        std::string results[2];
        for (const bool nested : {true, false}) {
            auto rig = MakeRig([nested](Registrar& r) {
                Data(r, true);
                Pair<&PPSpawns, &PQInsertsIntoSpawned>(r, nested);
            }, false);
            rig->world().SetResource(Out{0});
            rig->world().SetResource(RangeAllotter::Of(100, 199));
            KERNEL_REQUIRE_RUN_OK(rig->Run());
            const EntityId n = static_cast<EntityId>(rig->world().Resource<Out>()->value);
            const Mode* m = rig->world().Get<Mode>(n);
            results[nested ? 0 : 1] = "alive(N)=" + std::to_string(rig->world().Alive(n)) + " V=" + Opt(m ? &m->m : nullptr) +
                                      " dropped=" + std::to_string(rig->world().DroppedMissingEntity());
        }
        MESSAGE("P(Spawn) nested: " << results[0] << " | one-window: " << results[1]);
        CHECK(results[0] == "alive(N)=1 V=none dropped=1");
        CHECK(results[1] == "alive(N)=1 V=5 dropped=0");
    }
    SUBCASE("SpawnWithId") {
        std::string results[2];
        for (const bool nested : {true, false}) {
            auto rig = MakeRig([nested](Registrar& r) {
                Data(r);
                Pair<&PPSpawnsWithId, &PQInsertsInto600>(r, nested);
            }, false);
            KERNEL_REQUIRE_RUN_OK(rig->Run());
            const Mode* m = rig->world().Get<Mode>(600);
            results[nested ? 0 : 1] = "alive(N)=" + std::to_string(rig->world().Alive(600)) + " V=" + Opt(m ? &m->m : nullptr) +
                                      " dropped=" + std::to_string(rig->world().DroppedMissingEntity());
        }
        MESSAGE("P(SpawnWithId) nested: " << results[0] << " | one-window: " << results[1]);
        CHECK(results[0] == "alive(N)=1 V=none dropped=1");
        CHECK(results[1] == "alive(N)=1 V=5 dropped=0");
    }
}

// ---- Q (outer despawn, inner insert, both zone B)
SystemResult QQInsertsMode(CommandsFor<Inserts<Mode>, Removes<>> c) {
    c.Insert(1, Mode{5});
    return Ok();
}
SystemResult QHookAdd(HookCtx ctx) {
    Log().push_back("OnAdd(Mode," + std::to_string(ctx.Entity()) + ")");
    return Ok();
}
SystemResult QHookRemove(HookCtx ctx) {
    Log().push_back("OnRemove(Mode," + std::to_string(ctx.Entity()) + ")");
    return Ok();
}

TEST_CASE("spike nested queue Q: outer zone B despawn of E, inner zone B insert into E") {
    std::string results[2];
    for (const bool nested : {true, false}) {
        auto rig = MakeRig([nested](Registrar& r) {
            Data(r);
            Pair<&DespawnsOne, &QQInsertsMode>(r, nested);
            r.Hook<Mode, &QHookAdd>(HookTrigger::OnAdd, {.name = "QAdd", .zone = Zone::B});
            r.Hook<Mode, &QHookRemove>(HookTrigger::OnRemove, {.name = "QRemove", .zone = Zone::B});
        }, false);
        rig->world().Insert(1, Tag{0});
        Log().clear();
        KERNEL_REQUIRE_RUN_OK(rig->Run());
        results[nested ? 0 : 1] = "alive(E)=" + std::to_string(rig->world().Alive(1)) + " hooks=[" + Join(Log()) +
                                  "] dropped=" + std::to_string(rig->world().DroppedMissingEntity());
    }
    MESSAGE("Q nested: " << results[0] << " | one-window: " << results[1]);
    CHECK(results[0] == "alive(E)=0 hooks=[OnAdd(Mode,1) OnRemove(Mode,1)] dropped=0");
    CHECK(results[1] == "alive(E)=0 hooks=[] dropped=1");
}

// ---- R (Z5 counts a zone C spawn)
SystemResult RPSpawns500(SpawnWithId<Bundle<Pos>> spawn) {
    spawn.New(500, Pos{5});
    return Ok();
}
SystemResult RQDespawns500(Despawn despawn) { return despawn.Entity(500); }

TEST_CASE("spike nested queue R: outer zone C SpawnWithId(500), inner zone B despawn of 500: Z5") {
    std::string results[2];
    for (const bool nested : {true, false}) {
        auto rig = MakeRig([nested](Registrar& r) {
            Data(r);
            Pair<&RPSpawns500, &RQDespawns500>(r, nested, Zone::C, Zone::B);
        }, false);
        const auto result = rig->Run();
        results[nested ? 0 : 1] = std::string(HasCode(result, KernelErrorCode::ZoneCDespawn) ? "Z5" : Text(result)) +
                                  (Text(result).find("schedule 'Inner'") != std::string::npos ? " at Inner" : "") +
                                  " alive(500)=" + std::to_string(rig->world().Alive(500));
    }
    MESSAGE("R nested: " << results[0] << " | one-window: " << results[1]);
    CHECK(results[0] == "Z5 at Inner alive(500)=0");
    CHECK(results[1] == "Z5 alive(500)=0");
}

// ---- S (the same level reused: A -> B, back, A -> C)
SystemResult SPInserts(CommandsFor<Inserts<Tag>, Removes<>> c) {
    c.Insert(1, Tag{1});
    return Ok();
}
SystemResult SRunsTwo(ExclusiveWorld world) {
    if (auto r = world.RunSchedule("Inner"); !r) return r;
    Log().push_back("after-Inner:pending=" + std::to_string(NestedSpikeAccess::Pending(*KeptWorld())));
    if (auto r = world.RunSchedule("Inner2"); !r) return r;
    Log().push_back("after-Inner2:pending=" + std::to_string(NestedSpikeAccess::Pending(*KeptWorld())));
    return Ok();
}
SystemResult SInnerRecords(CommandsFor<Inserts<Tag>, Removes<>> c) {
    c.Insert(5, Tag{5});
    return Ok();
}
SystemResult SLooks(Query<Read<Tag>> t) {
    Log().push_back(std::string("look:tag1=") + (t.Get<Tag>(1) ? "yes" : "no"));
    return Ok();
}

TEST_CASE("spike nested queue S: one level reused (Inner, back, Inner2) with an outer record pending") {
    auto rig = MakeRig([](Registrar& r) {
        Data(r);
        r.Schedule(ClockSchedule("Inner", Domain::Frame, {"X", "Y"}));
        r.Schedule(ClockSchedule("Inner2", Domain::Loading, {"Z", "W"}));
        r.AddSystem<&SPInserts>(B("P", "A", {"X"}));
        r.AddSystem<&SRunsTwo>(B("X", "A"));
        r.AddSystem<&SInnerRecords>(In("IR", Zone::B, "Inner", "X"));
        r.AddSystem<&SLooks>(In("IL", Zone::B, "Inner", "Y"));
        r.AddSystem<&SInnerRecords>(In("IR2", Zone::B, "Inner2", "Z"));
        r.AddSystem<&SLooks>(In("IL2", Zone::B, "Inner2", "W"));
    }, false);
    rig->world().Insert(1, Mode{0});
    rig->world().Insert(5, Mode{0});
    KeptWorld() = &rig->world();
    Log().clear();
    const auto result = rig->Run();
    KeptWorld() = nullptr;
    MESSAGE("S actual: " << Text(result) << " log=[" << Join(Log()) << "]");
    KERNEL_REQUIRE_RUN_OK(result);
    CHECK(Join(Log()) == "look:tag1=no after-Inner:pending=1 look:tag1=no after-Inner2:pending=1");
    CHECK(rig->world().Get<Tag>(1)->t == 1);
}

// ---- T (which hook queues the Z5 recheck looks at)
SystemResult TSpawnsVel(SpawnWithId<Bundle<Vel>> spawn) {
    spawn.New(2, Vel{2});
    return Ok();
}

TEST_CASE("spike nested queue T: a zone C insert left in Tick's hook queue by its last sync point, then a Frame zone B despawn") {
    std::string results[2];
    for (const bool nested : {true, false}) {
        auto rig = MakeRig([nested](Registrar& r) {
            Data(r);
            r.Schedule(ClockSchedule("Frame", Domain::Frame, {"F"}));
            r.AddSystem<&TSpawnsVel>(C("S", "C"));  // Tick's last stage
            r.Hook<Vel, &DZoneCHookInsertsPos>(HookTrigger::OnAdd, {.name = "THook", .zone = Zone::C});
            if (nested) {
                r.AddSystem<&RunsTick>(In("X", Zone::B, "Frame", "F", {"Q"}));
            }
            r.AddSystem<&DespawnsOne>(In("Q", Zone::B, "Frame", "F"));
        }, false);
        rig->world().Insert(1, Tag{0});
        Engine::Base::Result<void, KernelError> result = Engine::Base::Result<void, KernelError>{};
        if (nested) {
            result = rig->Run("Frame");
        } else {
            KERNEL_REQUIRE_RUN_OK(rig->Run("Tick"));
            result = rig->Run("Frame");
        }
        results[nested ? 0 : 1] = Text(result).substr(0, 20) + " alive(E)=" + std::to_string(rig->world().Alive(1)) +
                                  " pending=" + std::to_string(NestedSpikeAccess::Pending(rig->world()));
    }
    MESSAGE("T nested: " << results[0] << " | from outside in order: " << results[1]);
    CHECK(results[0] == results[1]);
}

// ---- Y (cross-level conflict check: probes for false blocks). Each probe: nested
// and one-window results with the check off, then nested with the check on.

SystemResult YPInsertsTag2(CommandsFor<Inserts<Tag>, Removes<>> c) {
    c.Insert(1, Tag{2});
    return Ok();
}
SystemResult YInsertsVel(CommandsFor<Inserts<Pos>, Removes<>> c) {
    c.Insert(1, Pos{3});
    return Ok();
}
SystemResult YQInsertsTagOther(CommandsFor<Inserts<Tag>, Removes<>> c) {
    c.Insert(2, Tag{2});
    return Ok();
}
SystemResult YQRequestsOther(CommandsFor<Inserts<ReqA>, Removes<>> c) {
    c.Insert(2, ReqA{3});
    return Ok();
}

struct Probe {
    std::string name;
    void (*build)(Registrar&, bool nested);
};

std::string YState(World& w) {
    const Tag* t1 = w.Get<Tag>(1);
    const Tag* t2 = w.Get<Tag>(2);
    const Pos* p1 = w.Get<Pos>(1);
    return "tag1=" + Opt(t1 ? &t1->t : nullptr) + " tag2=" + Opt(t2 ? &t2->t : nullptr) + " pos1=" + Opt(p1 ? &p1->x : nullptr);
}

TEST_CASE("spike nested queue Y: cross-level conflict check, false-block probes") {
    const std::vector<Probe> probes = {
        // Same value on both sides: every order gives Tag=2.
        {"same value insert-insert", [](Registrar& r, bool nested) { Data(r); Pair<&YPInsertsTag2, &YPInsertsTag2>(r, nested); }},
        // The outer insert is recorded after X (Q2 after X): outer applies last in both shapes.
        {"outer insert after X vs inner insert", [](Registrar& r, bool nested) {
             Data(r);
             r.Schedule(ClockSchedule("Inner", Domain::Frame, {"X"}));
             if (nested) {
                 r.AddSystem<&RunsInner>(B("X", "A", {"P2"}));
                 r.AddSystem<&OQInserts>(In("Q", Zone::B, "Inner", "X"));
             } else {
                 r.AddSystem<&OQInserts>(B("Q", "A", {"P2"}));
             }
             r.AddSystem<&OPInserts>(B("P2", "A"));
         }},
        // Control: different components on one entity.
        {"control: different components", [](Registrar& r, bool nested) { Data(r); Pair<&OPInserts, &YInsertsVel>(r, nested, Zone::B, Zone::C); }},
        // Control: same component, different entities.
        {"control: different entities", [](Registrar& r, bool nested) { Data(r); Pair<&OPInserts, &YQInsertsTagOther>(r, nested); }},
        // Control: funnel requests on different entities.
        {"control: funnel, different entities", [](Registrar& r, bool nested) { Data(r); FunnelData(r); Pair<&JPRequests, &YQRequestsOther>(r, nested); }},
        // K: outer request, inner explicit target.
        {"K: outer request, inner explicit target", [](Registrar& r, bool nested) { Data(r); FunnelData(r); Pair<&JPRequests, &KQInsertsTgt>(r, nested); }},
    };
    for (const Probe& probe : probes) {
        std::string out[3];
        for (int mode = 0; mode < 3; ++mode) {  // 0 nested/off, 1 one-window/off, 2 nested/on
            const bool nested = mode != 1;
            auto rig = MakeRig([&probe, nested](Registrar& r) { probe.build(r, nested); }, false);
            rig->world().Insert(1, Mode{0});
            rig->world().Insert(2, Mode{0});
            NestedSpikeAccess::SetConflictCheck(rig->world(), mode == 2);
            const auto result = rig->Run();
            const Tgt* t = rig->world().Types().ComponentIdOf<Tgt>() ? rig->world().Get<Tgt>(1) : nullptr;
            out[mode] = result ? YState(rig->world()) + " tgt1=" + Opt(t ? &t->v : nullptr)
                               : std::string(ToString(result.error().Leaves().front()->code));
        }
        MESSAGE("Y " << probe.name << ": nested=" << out[0] << " | one-window=" << out[1] << " | nested+check=" << out[2]
                     << std::string(out[0] == out[1] && out[2] != out[0] ? "  => FALSE BLOCK" : ""));
    }
}

// ---- X2 (extra: a hook-queue record keeps the level tag of the run that recorded it)

SystemResult LInnerSpawnsMarker(SpawnWithId<Bundle<Mode>> spawn, CurrentTick tick) {
    if (tick.Tick() == 1) spawn.New(20, Mode{1});
    return Ok();
}
// OnAdd of Mode at Inner's last sync point: spawns 7 into Inner's hook queue (applied at Inner's next run, step 0).
SystemResult LHookSpawnsSeven(HookCtx, SpawnWithId<Bundle<Tag>> spawn) {
    spawn.New(7, Tag{7});
    return Ok();
}
SystemResult LInnerDespawnsSevenAtTwo(Despawn despawn, CurrentTick tick) {
    if (tick.Tick() == 2) return despawn.Entity(7);
    return Ok();
}

TEST_CASE("spike nested queue X2 (extra): Inner run at level 0, then nested at level 1; its hook queue's spawn and its own window's despawn") {
    // One window semantics: step 0 applies the hook's spawn of 7, steps 1 to 7 the
    // window's despawn of 7: legal, 7 is dead at the end. Not an outer/inner pair.
    auto rig = MakeRig([](Registrar& r) {
        Data(r);
        r.Schedule(ClockSchedule("Inner", Domain::Frame, {"X"}));
        r.AddSystem<&RunsInner>(B("X", "A"));
        r.AddSystem<&LInnerSpawnsMarker>(In("IS", Zone::B, "Inner", "X"));
        r.AddSystem<&LInnerDespawnsSevenAtTwo>(In("ID", Zone::B, "Inner", "X"));
        r.Hook<Mode, &LHookSpawnsSeven>(HookTrigger::OnAdd, {.name = "LHook", .zone = Zone::B});
    }, false);
    KERNEL_REQUIRE_RUN_OK(rig->Run("Inner"));  // level 0: Mode on 20; LHook records spawn(7) into Inner's hook queue
    CHECK_FALSE(rig->world().Alive(7));
    const auto result = rig->Run("Tick");      // X runs Inner at level 1: step 0 spawn(7) [tag 0], window despawn(7) [tag 1]
    CHECK_MESSAGE(static_cast<bool>(result), Text(result));
    CHECK_FALSE(rig->world().Alive(7));
}

// ---- X1 (rejections the spike needs)

TEST_CASE("spike nested queue X1: running a schedule already on the run stack is Err") {
    auto rig = MakeRig([](Registrar& r) {
        Data(r);
        r.AddSystem<&RunsTick>(B("X", "A"));
    }, false);
    const auto result = rig->Run();
    CHECK_MESSAGE(HasCode(result, KernelErrorCode::NestedRunRejected), Text(result));
}

// ---- Cost (rough; this machine, the spike's build)

inline std::uint32_t& CostRecords() {
    static std::uint32_t n = 0;
    return n;
}
inline std::vector<std::int64_t>& CostSamples() {
    static std::vector<std::int64_t> samples;
    return samples;
}
SystemResult CostOuterRecords(CommandsFor<Inserts<Tag>, Removes<>> commands) {
    for (std::uint32_t i = 0; i < CostRecords(); ++i) commands.Insert(1000 + i, Tag{static_cast<std::int32_t>(i)});
    return Ok();
}
SystemResult CostTimesInner(ExclusiveWorld world) {
    const auto start = std::chrono::steady_clock::now();
    auto result = world.RunSchedule("Inner");
    const auto end = std::chrono::steady_clock::now();
    CostSamples().push_back(std::chrono::duration_cast<std::chrono::nanoseconds>(end - start).count());
    return result;
}
inline bool& CostWithDespawn() {
    static bool on = true;
    return on;
}
SystemResult CostInnerRecords(CommandsFor<Inserts<Tag>, Removes<>> commands, Despawn despawn) {
    commands.Insert(1, Tag{1});
    if (!CostWithDespawn()) return Ok();
    return despawn.Entity(999999);  // one zone B despawn: the Z5 recheck scans every foreign record once
}

TEST_CASE("spike nested queue cost: one inner sync point with N records of the outer level pending") {
    for (const bool withDespawn : {false, true})
    for (const std::uint32_t n : {0U, 100U, 10000U}) {
        CostWithDespawn() = withDespawn;
        CostRecords() = n;
        CostSamples().clear();
        auto rig = MakeRig([](Registrar& r) {
            Data(r);
            r.Schedule(ClockSchedule("Inner", Domain::Frame, {"X"}));
            r.AddSystem<&CostOuterRecords>(B("P", "A", {"X"}));
            r.AddSystem<&CostTimesInner>(B("X", "A"));
            r.AddSystem<&CostInnerRecords>(In("IR", Zone::B, "Inner", "X"));
        }, false);
        rig->world().Insert(1, Mode{0});
        for (int run = 0; run < 21; ++run) KERNEL_REQUIRE_RUN_OK(rig->Run());
        std::vector<std::int64_t> samples = CostSamples();
        std::sort(samples.begin(), samples.end());
        MESSAGE("COST despawn=" << withDespawn << " N=" << n << " median_ns=" << samples[samples.size() / 2] << " min_ns=" << samples.front()
                          << " max_ns=" << samples.back() << " runs=" << samples.size());
    }
}

} // namespace
