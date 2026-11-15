// SPIKE (not for merge): a despawn record carries the stamp of the step that made
// it, an entity carries its birth stamp, and a despawn recorded before the target
// was born is void. Two birth definitions: (i) the stamp of the step that recorded
// the spawn, (ii) the stamp of the sync point that applied it. Two answers to "an
// inner SpawnWithId of a live id an outer level still despawns": (b1) Err, (b2)
// apply that despawn now, then spawn.
//
// Every case writes its expectation first and prints the actual result next to the
// result without nesting (both records in one window). A case whose actual result
// differs from the expectation is left failing, not adjusted.

#include "WorldTestSupport.hpp"

#include <algorithm>
#include <cstdint>
#include <functional>
#include <string>
#include <type_traits>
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

// The rule settings of one run: birth 0 off, 1 (i), 2 (ii); respawn 1 b1, 2 b2.
struct Mode2 {
    int birth;
    int respawn;
    const char* name;
};
constexpr Mode2 kOff{0, 2, "off"};
constexpr Mode2 kI{1, 2, "i"};
constexpr Mode2 kII{2, 2, "ii"};
constexpr Mode2 kIb1{1, 1, "i/b1"};
constexpr Mode2 kIIb1{2, 1, "ii/b1"};
constexpr Mode2 kIb2{1, 2, "i/b2"};
constexpr Mode2 kIIb2{2, 2, "ii/b2"};

// Runs one schedule; a GYO_ASSERT is caught and named.
std::string RunCaught(Rig& rig, std::string_view schedule = "Tick") {
    Engine::Test::ScopedAssertionHandler scope;
    try {
        const auto result = rig.Run(schedule);
        if (result) return "ok";
        for (const auto& [code, name] : std::vector<std::pair<KernelErrorCode, const char*>>{
                 {KernelErrorCode::ZoneCDespawn, "Z5"},
                 {KernelErrorCode::NestedRespawn, "NestedRespawn"},
                 {KernelErrorCode::NestedConflict, "NestedConflict"},
                 {KernelErrorCode::SystemFailed, "SystemFailed"}}) {
            if (result.error().Has(code)) {
                std::string where;
                for (const char* s : {"Inner2", "Inner", "Tick", "Frame"}) {
                    if (where.empty() && Text(result).find(std::string("schedule '") + s + "'") != std::string::npos) where = s;
                }
                return std::string("Err(") + name + (where.empty() ? "" : " at " + where) + ")";
            }
        }
        return "Err(other: " + Text(result) + ")";
    } catch (const Engine::Base::AssertionFailure& failure) {
        return std::string("ASSERT(") + failure.expression + ")";
    }
}

std::string TagOf(World& w, EntityId id) {
    if (!w.Alive(id)) return "dead";
    const Tag* t = w.Get<Tag>(id);
    return t ? "Tag=" + std::to_string(t->t) : "alive,noTag";
}
std::string ModeOf(World& w, EntityId id) {
    if (!w.Alive(id)) return "dead";
    const Mode* m = w.Get<Mode>(id);
    return m ? "Mode=" + std::to_string(m->m) : "alive,noMode";
}
// The log without the X markers (for the comparison with one window).
std::string Hooks() {
    std::vector<std::string> kept;
    for (const std::string& line : Log()) {
        if (line != "X-enter" && line != "X-exit") kept.push_back(line);
    }
    return Join(kept);
}

// ---- Shared Systems and hooks

SystemResult RunsInnerLogged(ExclusiveWorld world) {
    Log().push_back("X-enter");
    auto result = world.RunSchedule("Inner");
    Log().push_back("X-exit");
    return result;
}
SystemResult RunsInner2(ExclusiveWorld world) { return world.RunSchedule("Inner2"); }
SystemResult DespawnsFive(Despawn d) { return d.Entity(5); }
SystemResult DespawnsSeven(Despawn d) { return d.Entity(7); }
SystemResult SpawnsFiveTag55(SpawnWithId<Bundle<Tag>> s) {
    s.New(5, Tag{55});
    return Ok();
}
SystemResult SpawnsFiveTag56(SpawnWithId<Bundle<Tag>> s) {
    s.New(5, Tag{56});
    return Ok();
}
SystemResult SpawnsFivePos(SpawnWithId<Bundle<Pos>> s) {
    s.New(5, Pos{55});
    return Ok();
}
SystemResult LogAddTag(HookCtx ctx, Query<Read<Tag>> tags) {
    const Tag* t = tags.Get<Tag>(ctx.Entity());
    Log().push_back("add-tag:" + std::to_string(ctx.Entity()) + "=" + std::to_string(t ? t->t : -1));
    return Ok();
}
SystemResult LogRemoveTag(HookCtx ctx, Query<Read<Tag>> tags) {
    const Tag* t = tags.Get<Tag>(ctx.Entity());
    Log().push_back("remove-tag:" + std::to_string(ctx.Entity()) + "=" + std::to_string(t ? t->t : -1));
    return Ok();
}
SystemResult LogAddMode(HookCtx ctx, Query<Read<Mode>> modes) {
    const Mode* m = modes.Get<Mode>(ctx.Entity());
    Log().push_back("add-mode:" + std::to_string(ctx.Entity()) + "=" + std::to_string(m ? m->m : -1));
    return Ok();
}
SystemResult LogRemoveMode(HookCtx ctx, Query<Read<Mode>> modes) {
    const Mode* m = modes.Get<Mode>(ctx.Entity());
    Log().push_back("remove-mode:" + std::to_string(ctx.Entity()) + "=" + std::to_string(m ? m->m : -1));
    return Ok();
}
void TagHooks(Registrar& r) {
    r.Hook<Tag, &LogAddTag>(HookTrigger::OnAdd, {.name = "LogAddTag", .zone = Zone::B});
    r.Hook<Tag, &LogRemoveTag>(HookTrigger::OnRemove, {.name = "LogRemoveTag", .zone = Zone::B});
}

// P in Tick stage A; nested: X (RunsInnerLogged) after P, Q in Inner stage X;
// one window: Q in Tick stage A after P.
template <auto OuterFn, auto InnerFn>
void Pair(Registrar& r, bool nested, Zone outerZone = Zone::B, Zone innerZone = Zone::B) {
    r.Schedule(ClockSchedule("Inner", Domain::Frame, {"X", "Y"}));
    if (nested) {
        r.AddSystem<OuterFn>(Sys("P", outerZone, {At("Tick", "A", {"X"})}));
        r.AddSystem<&RunsInnerLogged>(B("X", "A"));
        r.AddSystem<InnerFn>(In("Q", innerZone, "Inner", "X"));
    } else {
        r.AddSystem<OuterFn>(Sys("P", outerZone, {At("Tick", "A", {"Q"})}));
        r.AddSystem<InnerFn>(Sys("Q", innerZone, {At("Tick", "A")}));
    }
}

// One run of a case: builds, writes the Host data, sets the rule, runs, describes.
std::string Case(const std::function<void(Registrar&)>& build, const std::function<void(World&)>& host, Mode2 mode,
                 const std::function<std::string(World&)>& describe, std::vector<std::string_view> schedules = {"Tick"}) {
    auto rig = MakeRig(build, false);
    host(rig->world());
    NestedSpikeAccess::SetStampRule(rig->world(), mode.birth, mode.respawn);
    Log().clear();
    std::string runs;
    for (std::string_view s : schedules) runs += (runs.empty() ? "" : ",") + RunCaught(*rig, s);
    return runs + " " + describe(rig->world()) + " voided=" + std::to_string(NestedSpikeAccess::VoidedDespawns(rig->world())) +
           " early=" + std::to_string(NestedSpikeAccess::EarlyDespawns(rig->world()));
}

// ---- S1: outer despawn of an absent id, inner SpawnWithId of it

TEST_CASE("spike stamp order S1: case (a): outer despawn of 5 (absent), inner SpawnWithId(5)") {
    auto describe = [](World& w) {
        return TagOf(w, 5) + " hooks=[" + Hooks() + "] dropped=" + std::to_string(w.DroppedMissingEntity());
    };
    for (const Mode2 mode : {kOff, kI, kII}) {
        const std::string nested = Case([](Registrar& r) { Data(r); Pair<&DespawnsFive, &SpawnsFiveTag55>(r, true); TagHooks(r); },
                                        [](World&) {}, mode, describe);
        const std::string flat = Case([](Registrar& r) { Data(r); Pair<&DespawnsFive, &SpawnsFiveTag55>(r, false); TagHooks(r); },
                                      [](World&) {}, mode, describe);
        MESSAGE("S1 [" << std::string(mode.name) << "] nested: " << nested << " | one window: " << flat << " | log: " << Join(Log()));
        // Expected with the rule: the new 5 stays with its Tag; OnAdd once; nothing dropped.
        if (mode.birth != 0) CHECK(nested.rfind("ok Tag=55 hooks=[add-tag:5=55] dropped=0 voided=1", 0) == 0);
        CHECK(flat.rfind("ok Tag=55 hooks=[add-tag:5=55] dropped=0 voided=0", 0) == 0);
    }
}

TEST_CASE("spike stamp order S1c: case (a) with a zone C bundle: outer zone B despawn of 5, inner zone C SpawnWithId(5) with Pos") {
    auto describe = [](World& w) { return std::string(w.Alive(5) ? (w.Get<Pos>(5) ? "Pos" : "alive,noPos") : "dead"); };
    for (const Mode2 mode : {kOff, kI, kII}) {
        const std::string nested = Case([](Registrar& r) { Data(r); Pair<&DespawnsFive, &SpawnsFivePos>(r, true, Zone::B, Zone::C); },
                                        [](World&) {}, mode, describe);
        const std::string flat = Case([](Registrar& r) { Data(r); Pair<&DespawnsFive, &SpawnsFivePos>(r, false, Zone::B, Zone::C); },
                                      [](World&) {}, mode, describe);
        MESSAGE("S1c [" << std::string(mode.name) << "] nested: " << nested << " | one window: " << flat);
        // Expected (same as one window): what one window gives.
        if (mode.birth != 0) CHECK(nested.substr(0, nested.find(" voided")) == flat.substr(0, flat.find(" voided")));
    }
}

// ---- S2: case (b): 5 alive

TEST_CASE("spike stamp order S2: case (b): 5 alive, outer despawn of 5, inner SpawnWithId(5)") {
    auto describe = [](World& w) {
        return TagOf(w, 5) + " hooks=[" + Hooks() + "] pendingDespawn5=" + std::to_string(NestedSpikeAccess::PendingDespawnsOf(w, 5));
    };
    auto host = [](World& w) { w.Insert(5, Tag{5}); };
    for (const Mode2 mode : {kOff, kIb1, kIIb1, kIb2, kIIb2}) {
        const std::string nested = Case([](Registrar& r) { Data(r); Pair<&DespawnsFive, &SpawnsFiveTag55>(r, true); TagHooks(r); },
                                        host, mode, describe);
        const std::string fullLog = Join(Log());
        const std::string flat = Case([](Registrar& r) { Data(r); Pair<&DespawnsFive, &SpawnsFiveTag55>(r, false); TagHooks(r); },
                                      host, mode, describe);
        MESSAGE("S2 [" << std::string(mode.name) << "] nested: " << nested << " | one window: " << flat << " | nested log: " << fullLog);
        CHECK(flat.rfind("ok Tag=55 hooks=[remove-tag:5=5 add-tag:5=55]", 0) == 0);
        if (mode.birth != 0 && mode.respawn == 1) {
            // Expected b1: Err at the inner sync point; nothing of it applied; old 5 kept.
            CHECK(nested.rfind("Err(NestedRespawn at Inner) Tag=5 hooks=[]", 0) == 0);
        }
        if (mode.birth != 0 && mode.respawn == 2) {
            // Expected b2: the same end state and hook order as one window; the outer despawn is void at the outer sync point.
            CHECK(nested.rfind("ok Tag=55 hooks=[remove-tag:5=5 add-tag:5=55] pendingDespawn5=0 voided=1 early=1", 0) == 0);
            CHECK(fullLog == "X-enter remove-tag:5=5 add-tag:5=55 X-exit");
        }
    }
}

// ---- S3: the outer despawn names another id

TEST_CASE("spike stamp order S3: outer despawn of 7, inner SpawnWithId(5)") {
    auto describe = [](World& w) { return "5:" + TagOf(w, 5) + " 7:" + TagOf(w, 7); };
    for (const Mode2 mode : {kOff, kIb1, kIIb2}) {
        const std::string nested = Case([](Registrar& r) { Data(r); Pair<&DespawnsSeven, &SpawnsFiveTag55>(r, true); },
                                        [](World& w) { w.Insert(7, Tag{7}); }, mode, describe);
        const std::string flat = Case([](Registrar& r) { Data(r); Pair<&DespawnsSeven, &SpawnsFiveTag55>(r, false); },
                                      [](World& w) { w.Insert(7, Tag{7}); }, mode, describe);
        MESSAGE("S3 5-absent [" << std::string(mode.name) << "] nested: " << nested << " | one window: " << flat);
        CHECK(nested.rfind("ok 5:Tag=55 7:dead voided=0 early=0", 0) == 0);
        CHECK(flat.rfind("ok 5:Tag=55 7:dead voided=0 early=0", 0) == 0);
        // 5 alive as well: no despawn of 5 anywhere, so the step 4 GYO_ASSERT as today.
        const std::string nested5 = Case([](Registrar& r) { Data(r); Pair<&DespawnsSeven, &SpawnsFiveTag55>(r, true); },
                                         [](World& w) { w.Insert(7, Tag{7}); w.Insert(5, Tag{5}); }, mode, describe);
        const std::string flat5 = Case([](Registrar& r) { Data(r); Pair<&DespawnsSeven, &SpawnsFiveTag55>(r, false); },
                                       [](World& w) { w.Insert(7, Tag{7}); w.Insert(5, Tag{5}); }, mode, describe);
        MESSAGE("S3 5-alive [" << std::string(mode.name) << "] nested: " << nested5 << " | one window: " << flat5);
        CHECK(nested5.rfind("ASSERT(", 0) == 0);
        CHECK(nested5.find("alive, not despawned") == std::string::npos);  // the expression text, not the comment
        CHECK(flat5.rfind("ASSERT(", 0) == 0);
    }
}

// ---- S4: one sync point, unchanged

SystemResult DespawnsFour(Despawn d) { return d.Entity(4); }
SystemResult SpawnsFourTag44(SpawnWithId<Bundle<Tag>> s) {
    s.New(4, Tag{44});
    return Ok();
}

TEST_CASE("spike stamp order S4: one sync point: despawn then SpawnWithId of one id; SpawnWithId then despawn of one id") {
    auto two = [](auto first, auto second) {
        return [](Registrar& r) {
            Data(r);
            TagHooks(r);
            r.AddSystem<decltype(first)::value>(B("First", "A", {"Second"}));
            r.AddSystem<decltype(second)::value>(B("Second", "A"));
        };
    };
    using DF = std::integral_constant<decltype(&DespawnsFour), &DespawnsFour>;
    using SF = std::integral_constant<decltype(&SpawnsFourTag44), &SpawnsFourTag44>;
    using D5 = std::integral_constant<decltype(&DespawnsFive), &DespawnsFive>;
    using S5 = std::integral_constant<decltype(&SpawnsFiveTag55), &SpawnsFiveTag55>;
    for (const Mode2 mode : {kOff, kI, kII}) {
        auto d4 = [](World& w) { return "4:" + TagOf(w, 4) + " hooks=[" + Hooks() + "]"; };
        auto d5 = [](World& w) { return "5:" + TagOf(w, 5) + " hooks=[" + Hooks() + "]"; };
        const std::string rejoin = Case(two(DF{}, SF{}), [](World& w) { w.Insert(4, Tag{4}); }, mode, d4);
        const std::string rejoinRev = Case(two(SF{}, DF{}), [](World& w) { w.Insert(4, Tag{4}); }, mode, d4);
        const std::string spawnThenDespawn = Case(two(S5{}, D5{}), [](World&) {}, mode, d5);
        const std::string despawnThenSpawn = Case(two(D5{}, S5{}), [](World&) {}, mode, d5);
        MESSAGE("S4 [" << std::string(mode.name) << "] despawn4->spawn4: " << rejoin << " | spawn4->despawn4: " << rejoinRev
                       << " | spawn5->despawn5 (5 absent): " << spawnThenDespawn << " | despawn5->spawn5: " << despawnThenSpawn);
        // Expected (spec F.2, J-32): the rejoin keeps the new 4 and the hooks see remove then add, in either order.
        CHECK(rejoin.rfind("ok 4:Tag=44 hooks=[remove-tag:4=4 add-tag:4=44] voided=0", 0) == 0);
        CHECK(rejoinRev.rfind("ok 4:Tag=44 hooks=[remove-tag:4=4 add-tag:4=44] voided=0", 0) == 0);
        // Expected (spec F.2 "spawn wins"): 5 alive in either order.
        CHECK(spawnThenDespawn.rfind("ok 5:Tag=55 hooks=[add-tag:5=55] voided=0", 0) == 0);
        CHECK(despawnThenSpawn.rfind("ok 5:Tag=55 hooks=[add-tag:5=55] voided=0", 0) == 0);
    }
}

// ---- S5: no nesting, across sync points

SystemResult DespawnsOne(Despawn d) { return d.Entity(1); }
SystemResult SpawnsSix(SpawnWithId<Bundle<Tag>> s) {
    s.New(6, Tag{6});
    return Ok();
}
SystemResult DespawnsSix(Despawn d) { return d.Entity(6); }
SystemResult AllotSpawn(Spawn<Bundle<Tag>> spawn, ResMut<Out> out) {
    auto made = spawn.New(Tag{0});
    if (!made) return Engine::Base::Err(std::move(made).error());
    out->value = static_cast<std::int64_t>(*made);
    return Ok();
}
SystemResult DespawnsOut(Res<Out> out, Despawn d) { return d.Entity(static_cast<EntityId>(out->value)); }

TEST_CASE("spike stamp order S5: no nesting, across sync points: a despawn of a live entity; a spawn in stage A, its despawn in stage B") {
    for (const Mode2 mode : {kOff, kI, kII}) {
        const std::string a = Case([](Registrar& r) { Data(r); r.AddSystem<&DespawnsOne>(B("D", "A")); },
                                   [](World& w) { w.Insert(1, Tag{1}); }, mode, [](World& w) { return "1:" + TagOf(w, 1); });
        const std::string b = Case([](Registrar& r) {
            Data(r);
            r.AddSystem<&SpawnsSix>(B("S", "A"));
            r.AddSystem<&DespawnsSix>(B("D", "B"));
        }, [](World&) {}, mode, [](World& w) { return "6:" + TagOf(w, 6); });
        const std::string c = Case([](Registrar& r) {
            Data(r, true);
            r.AddSystem<&AllotSpawn>(B("S", "A"));
            r.AddSystem<&DespawnsOut>(B("D", "B"));
        }, [](World& w) { w.SetResource(Out{0}); w.SetResource(RangeAllotter::Of(100, 199)); }, mode,
            [](World& w) { return "N=" + std::to_string(w.Resource<Out>()->value) + ":" + TagOf(w, static_cast<EntityId>(w.Resource<Out>()->value)); });
        MESSAGE("S5 [" << std::string(mode.name) << "] despawn E: " << a << " | SpawnWithId A, despawn B: " << b << " | Spawn A, despawn B: " << c);
        CHECK(a.rfind("ok 1:dead voided=0", 0) == 0);
        CHECK(b.rfind("ok 6:dead voided=0", 0) == 0);
        CHECK(c.rfind("ok N=100:dead voided=0", 0) == 0);
    }
}

// ---- S6: an outer Spawn (allotter), an inner despawn of the allotted id

TEST_CASE("spike stamp order S6: outer Spawn gets N (not applied), inner despawn of N through a resource") {
    for (const Mode2 mode : {kOff, kI, kII}) {
        std::string births[2];
        auto describe = [](World& w) {
            const EntityId n = static_cast<EntityId>(w.Resource<Out>()->value);
            return "N=" + std::to_string(n) + ":" + TagOf(w, n) + (w.Alive(n) ? " birth=" + std::to_string(NestedSpikeAccess::Birth(w, n)) : "") +
                   " stamp=" + std::to_string(w.Stamp());
        };
        auto host = [](World& w) { w.SetResource(Out{0}); w.SetResource(RangeAllotter::Of(100, 199)); };
        const std::string nested = Case([](Registrar& r) { Data(r, true); Pair<&AllotSpawn, &DespawnsOut>(r, true); }, host, mode, describe);
        const std::string flat = Case([](Registrar& r) { Data(r, true); Pair<&AllotSpawn, &DespawnsOut>(r, false); }, host, mode, describe);
        MESSAGE("S6 [" << std::string(mode.name) << "] nested: " << nested << " | one window: " << flat);
        // Expected by execution order (the despawn runs after the Spawn handed out N): N dead.
        CHECK(nested.rfind("ok N=100:dead", 0) == 0);
    }
}

// ---- S7: the previous round's Q and B

SystemResult QInsertsModeOne(CommandsFor<Inserts<Mode>, Removes<>> c) {
    c.Insert(1, Mode{5});
    return Ok();
}
SystemResult ZoneCInsertsPosOne(CommandsFor<Inserts<Pos>, Removes<>> c) {
    c.Insert(1, Pos{1});
    return Ok();
}
SystemResult LogAddModeShort(HookCtx ctx) {
    Log().push_back("OnAdd(Mode," + std::to_string(ctx.Entity()) + ")");
    return Ok();
}
SystemResult LogRemoveModeShort(HookCtx ctx) {
    Log().push_back("OnRemove(Mode," + std::to_string(ctx.Entity()) + ")");
    return Ok();
}

TEST_CASE("spike stamp order S7: previous Q (outer despawn E, inner insert into E) and B (outer zone C insert, inner zone B despawn)") {
    for (const Mode2 mode : {kOff, kI, kII}) {
        auto qBuild = [](bool nested) {
            return [nested](Registrar& r) {
                Data(r);
                Pair<&DespawnsOne, &QInsertsModeOne>(r, nested);
                r.Hook<Mode, &LogAddModeShort>(HookTrigger::OnAdd, {.name = "QAdd", .zone = Zone::B});
                r.Hook<Mode, &LogRemoveModeShort>(HookTrigger::OnRemove, {.name = "QRemove", .zone = Zone::B});
            };
        };
        auto qDescribe = [](World& w) {
            return "alive(E)=" + std::to_string(w.Alive(1)) + " hooks=[" + Hooks() + "] dropped=" + std::to_string(w.DroppedMissingEntity());
        };
        const std::string qn = Case(qBuild(true), [](World& w) { w.Insert(1, Tag{0}); }, mode, qDescribe);
        const std::string qf = Case(qBuild(false), [](World& w) { w.Insert(1, Tag{0}); }, mode, qDescribe);
        MESSAGE("S7 Q [" << std::string(mode.name) << "] nested: " << qn << " | one window: " << qf);
        // Expected: unchanged from the previous round.
        CHECK(qn.rfind("ok alive(E)=0 hooks=[OnAdd(Mode,1) OnRemove(Mode,1)] dropped=0 voided=0", 0) == 0);
        CHECK(qf.rfind("ok alive(E)=0 hooks=[] dropped=1 voided=0", 0) == 0);

        auto bBuild = [](Registrar& r) {
            Data(r);
            r.Schedule(ClockSchedule("Inner", Domain::Frame, {"X"}));
            r.AddSystem<&ZoneCInsertsPosOne>(C("PC", "A", {"X"}));
            r.AddSystem<&RunsInnerLogged>(B("X", "A"));
            r.AddSystem<&DespawnsOne>(In("ID", Zone::B, "Inner", "X"));
        };
        const std::string bn = Case(bBuild, [](World& w) { w.Insert(1, Tag{0}); }, mode,
                                    [](World& w) { return "alive(E)=" + std::to_string(w.Alive(1)); });
        MESSAGE("S7 B [" << std::string(mode.name) << "] nested: " << bn);
        CHECK(bn.rfind("Err(Z5 at Inner) alive(E)=1", 0) == 0);
    }
}

// ---- S8: three levels; the despawn in the outer schedule's hook queue (CE-2)

SystemResult DespawnsFiveMid(Despawn d) { return d.Entity(5); }

void ThreeLevels(Registrar& r, bool despawnAtLevel0) {
    Data(r);
    TagHooks(r);
    r.Schedule(ClockSchedule("Inner", Domain::Frame, {"X"}));
    r.Schedule(ClockSchedule("Inner2", Domain::Loading, {"Z"}));
    if (despawnAtLevel0) r.AddSystem<&DespawnsFive>(B("P", "A", {"X"}));
    r.AddSystem<&RunsInnerLogged>(B("X", "A"));
    if (!despawnAtLevel0) r.AddSystem<&DespawnsFiveMid>(In("PM", Zone::B, "Inner", "X", {"XB"}));
    r.AddSystem<&RunsInner2>(In("XB", Zone::B, "Inner", "X"));
    r.AddSystem<&SpawnsFiveTag55>(In("R", Zone::B, "Inner2", "Z"));
}

SystemResult PInsertsTagIntoFive(CommandsFor<Inserts<Tag>, Removes<>> c) {
    c.Insert(5, Tag{1});
    return Ok();
}
SystemResult HookDespawnsSelf(HookCtx ctx, Despawn d) {
    Log().push_back("hook-despawn:" + std::to_string(ctx.Entity()));
    return d.Entity(ctx.Entity());
}
SystemResult HookDespawnsNext(HookCtx ctx, Despawn d) {
    Log().push_back("hook-despawn:" + std::to_string(ctx.Entity() + 1));
    return d.Entity(ctx.Entity() + 1);
}
SystemResult SpawnsFiveMode55(SpawnWithId<Bundle<Mode>> s) {
    s.New(5, Mode{55});
    return Ok();
}
SystemResult SpawnsSixMode66(SpawnWithId<Bundle<Mode>> s) {
    s.New(6, Mode{66});
    return Ok();
}

template <auto HookFn, auto SpawnFn>
void HookQueueCase(Registrar& r, bool nested) {
    Data(r);
    r.Schedule(ClockSchedule("Inner", Domain::Frame, {"X"}));
    r.AddSystem<&PInsertsTagIntoFive>(B("PI", "A"));
    r.Hook<Tag, HookFn>(HookTrigger::OnAdd, {.name = "H2", .zone = Zone::B});
    r.Hook<Mode, &LogAddMode>(HookTrigger::OnAdd, {.name = "LogAddMode", .zone = Zone::B});
    r.Hook<Mode, &LogRemoveMode>(HookTrigger::OnRemove, {.name = "LogRemoveMode", .zone = Zone::B});
    if (nested) {
        r.AddSystem<&RunsInnerLogged>(B("X", "B"));
        r.AddSystem<SpawnFn>(In("R", Zone::B, "Inner", "X"));
    } else {
        r.AddSystem<SpawnFn>(B("R", "B"));
    }
}

TEST_CASE("spike stamp order S8: three levels, and the despawn in the outer schedule's hook queue (CE-2)") {
    auto describe = [](World& w) { return "5:" + TagOf(w, 5) + " hooks=[" + Hooks() + "]"; };
    auto flatBuild = [](Registrar& r) { Data(r); TagHooks(r); Pair<&DespawnsFive, &SpawnsFiveTag55>(r, false); };
    for (const Mode2 mode : {kOff, kIb1, kIIb1, kIb2, kIIb2}) {
        for (const bool alive : {false, true}) {
            auto host = [alive](World& w) { if (alive) w.Insert(5, Tag{5}); };
            const std::string l0 = Case([](Registrar& r) { ThreeLevels(r, true); }, host, mode, describe);
            const std::string l1 = Case([](Registrar& r) { ThreeLevels(r, false); }, host, mode, describe);
            const std::string flat = Case(flatBuild, host, mode, describe);
            MESSAGE("S8 three levels [" << std::string(mode.name) << std::string(alive ? " 5 alive" : " 5 absent") << "] despawn at level 0: " << l0
                                        << " | at level 1: " << l1 << " | one window: " << flat);
            if (mode.birth == 0) continue;
            if (!alive) {
                CHECK(l0.rfind("ok 5:Tag=55 hooks=[add-tag:5=55] voided=1 early=0", 0) == 0);
                CHECK(l1.rfind("ok 5:Tag=55 hooks=[add-tag:5=55] voided=1 early=0", 0) == 0);
            } else if (mode.respawn == 1) {
                CHECK(l0.rfind("Err(NestedRespawn at Inner2) 5:Tag=5", 0) == 0);
                CHECK(l1.rfind("Err(NestedRespawn at Inner2) 5:Tag=5", 0) == 0);
            } else {
                CHECK(l0.rfind("ok 5:Tag=55 hooks=[remove-tag:5=5 add-tag:5=55] voided=1 early=1", 0) == 0);
                CHECK(l1.rfind("ok 5:Tag=55 hooks=[remove-tag:5=5 add-tag:5=55] voided=1 early=1", 0) == 0);
            }
        }
        // CE-2: a zone B hook of Tick (OnAdd(Tag), from stage A's sync point) records "despawn 5";
        // the inner schedule (run by X in stage B) spawns 5 with an id.
        auto modeDescribe = [](World& w) { return "5:" + ModeOf(w, 5) + " 6:" + ModeOf(w, 6) + " hooks=[" + Hooks() + "]"; };
        auto host = [](World& w) { w.Insert(5, Mode{5}); };
        const std::string ceN = Case([](Registrar& r) { HookQueueCase<&HookDespawnsSelf, &SpawnsFiveMode55>(r, true); }, host, mode, modeDescribe);
        const std::string ceF = Case([](Registrar& r) { HookQueueCase<&HookDespawnsSelf, &SpawnsFiveMode55>(r, false); }, host, mode, modeDescribe);
        MESSAGE("S8 CE-2 (b) [" << std::string(mode.name) << "] nested: " << ceN << " | one window (R in stage B): " << ceF);
        // (a) version: the hook despawns 6 (absent); the inner schedule spawns 6.
        const std::string caN = Case([](Registrar& r) { HookQueueCase<&HookDespawnsNext, &SpawnsSixMode66>(r, true); }, host, mode, modeDescribe);
        const std::string caF = Case([](Registrar& r) { HookQueueCase<&HookDespawnsNext, &SpawnsSixMode66>(r, false); }, host, mode, modeDescribe);
        MESSAGE("S8 CE-2 (a) [" << std::string(mode.name) << "] nested: " << caN << " | one window (R in stage B): " << caF);
        CHECK(ceF.rfind("ok 5:Mode=55 6:dead hooks=[hook-despawn:5 remove-mode:5=5 add-mode:5=55]", 0) == 0);
        CHECK(caF.rfind("ok 5:Mode=5 6:Mode=66 hooks=[hook-despawn:6 add-mode:6=66]", 0) == 0);
        if (mode.birth == 0) continue;
        if (mode.respawn == 1) {
            CHECK(ceN.rfind("Err(NestedRespawn at Inner)", 0) == 0);
        } else {
            CHECK(ceN.rfind("ok 5:Mode=55 6:dead hooks=[hook-despawn:5 remove-mode:5=5 add-mode:5=55] voided=1 early=1", 0) == 0);
        }
        CHECK(caN.rfind("ok 5:Mode=5 6:Mode=66 hooks=[hook-despawn:6 add-mode:6=66] voided=1", 0) == 0);
    }
}

// ---- S9: one entity despawned twice; despawned, then spawned twice with the id

SystemResult DespawnsAndSpawnsFive(Despawn d, SpawnWithId<Bundle<Tag>> s) {
    if (auto r = d.Entity(5); !r) return r;
    s.New(5, Tag{55});
    return Ok();
}

TEST_CASE("spike stamp order S9: two despawns of one entity (outer and inner); despawn, then two spawns of the id by different Systems") {
    auto describe = [](World& w) { return "5:" + TagOf(w, 5) + " hooks=[" + Hooks() + "]"; };
    auto host = [](World& w) { w.Insert(5, Tag{5}); };
    for (const Mode2 mode : {kOff, kIb1, kIIb2, kIb2}) {
        const std::string a = Case([](Registrar& r) { Data(r); TagHooks(r); Pair<&DespawnsFive, &DespawnsFive>(r, true); }, host, mode, describe);
        const std::string af = Case([](Registrar& r) { Data(r); TagHooks(r); Pair<&DespawnsFive, &DespawnsFive>(r, false); }, host, mode, describe);
        MESSAGE("S9 two despawns [" << std::string(mode.name) << "] nested: " << a << " | one window: " << af);
        CHECK(a.rfind("ok 5:dead hooks=[remove-tag:5=5] voided=0", 0) == 0);
        CHECK(af.rfind("ok 5:dead hooks=[remove-tag:5=5] voided=0", 0) == 0);

        const std::string b = Case([](Registrar& r) { Data(r); TagHooks(r); Pair<&DespawnsFive, &DespawnsAndSpawnsFive>(r, true); }, host, mode, describe);
        const std::string bf = Case([](Registrar& r) { Data(r); TagHooks(r); Pair<&DespawnsFive, &DespawnsAndSpawnsFive>(r, false); }, host, mode, describe);
        MESSAGE("S9 outer despawn, inner despawn+spawn [" << std::string(mode.name) << "] nested: " << b << " | one window: " << bf);
        CHECK(bf.rfind("ok 5:Tag=55 hooks=[remove-tag:5=5 add-tag:5=55]", 0) == 0);
        if (mode.birth != 0) CHECK(b.rfind("ok 5:Tag=55 hooks=[remove-tag:5=5 add-tag:5=55] voided=1 early=0", 0) == 0);

        // Despawn, then two spawns of 5 by two Systems: in two inner stages (X then Y), and in one inner stage.
        auto twoStages = [](Registrar& r) {
            Data(r);
            r.Schedule(ClockSchedule("Inner", Domain::Frame, {"X", "Y"}));
            r.AddSystem<&DespawnsFive>(B("P", "A", {"X"}));
            r.AddSystem<&RunsInnerLogged>(B("X", "A"));
            r.AddSystem<&SpawnsFiveTag55>(In("Q1", Zone::B, "Inner", "X"));
            r.AddSystem<&SpawnsFiveTag56>(In("Q2", Zone::B, "Inner", "Y"));
        };
        auto twoStagesFlat = [](Registrar& r) {
            Data(r);
            r.AddSystem<&DespawnsFive>(B("P", "A", {"Q1"}));
            r.AddSystem<&SpawnsFiveTag55>(B("Q1", "A"));
            r.AddSystem<&SpawnsFiveTag56>(B("Q2", "B"));
        };
        auto oneStage = [](Registrar& r) {
            Data(r);
            r.Schedule(ClockSchedule("Inner", Domain::Frame, {"X"}));
            r.AddSystem<&DespawnsFive>(B("P", "A", {"X"}));
            r.AddSystem<&RunsInnerLogged>(B("X", "A"));
            r.AddSystem<&SpawnsFiveTag55>(In("Q1", Zone::B, "Inner", "X"));
            r.AddSystem<&SpawnsFiveTag56>(In("Q2", Zone::B, "Inner", "X"));
        };
        auto oneStageFlat = [](Registrar& r) {
            Data(r);
            r.AddSystem<&DespawnsFive>(B("P", "A", {"Q1"}));
            r.AddSystem<&SpawnsFiveTag55>(B("Q1", "A"));
            r.AddSystem<&SpawnsFiveTag56>(B("Q2", "A"));
        };
        const std::string c = Case(twoStages, host, mode, describe);
        const std::string cf = Case(twoStagesFlat, host, mode, describe);
        const std::string d = Case(oneStage, host, mode, describe);
        const std::string df = Case(oneStageFlat, host, mode, describe);
        MESSAGE("S9 two spawns, two stages [" << std::string(mode.name) << "] nested: " << c << " | one window/two stages: " << cf);
        MESSAGE("S9 two spawns, one stage [" << std::string(mode.name) << "] nested: " << d << " | one window: " << df);
        // Expected: the same GYO_ASSERT as without nesting (alive, not despawned / one id spawned twice).
        CHECK(cf.rfind("ASSERT(", 0) == 0);
        CHECK(df.rfind("ASSERT(", 0) == 0);
        if (mode.birth != 0 && mode.respawn == 2) {
            CHECK(c.substr(0, c.find(')') + 1) == cf.substr(0, cf.find(')') + 1));
            CHECK(d.substr(0, d.find(')') + 1) == df.substr(0, df.find(')') + 1));
        }
    }
}

// ---- S11 (extra): an outer remove recorded before the inner spawn of the id

SystemResult RemovesTagFromFive(CommandsFor<Inserts<>, Removes<Tag>> c) {
    c.Remove<Tag>(5);
    return Ok();
}

TEST_CASE("spike stamp order S11 (extra): outer remove of Tag from 5 (absent), inner SpawnWithId(5) with Tag") {
    for (const Mode2 mode : {kOff, kI, kII}) {
        auto describe = [](World& w) { return "5:" + TagOf(w, 5) + " hooks=[" + Hooks() + "]"; };
        const std::string n = Case([](Registrar& r) { Data(r); TagHooks(r); Pair<&RemovesTagFromFive, &SpawnsFiveTag55>(r, true); },
                                   [](World&) {}, mode, describe);
        const std::string f = Case([](Registrar& r) { Data(r); TagHooks(r); Pair<&RemovesTagFromFive, &SpawnsFiveTag55>(r, false); },
                                   [](World&) {}, mode, describe);
        MESSAGE("S11 [" << std::string(mode.name) << "] nested: " << n << " | one window: " << f);
        CHECK(f.rfind("ok 5:Tag=55 hooks=[add-tag:5=55]", 0) == 0);
        // Expected (same as one window): the new 5 keeps its Tag. The despawn rule does not cover removes.
        CHECK(n.rfind("ok 5:Tag=55 hooks=[add-tag:5=55]", 0) == 0);
    }
}

// ---- S12 (extra): results that change without nesting

SystemResult TickOneInsertsTagIntoOne(CommandsFor<Inserts<Tag>, Removes<>> c, CurrentTick tick) {
    if (tick.Tick() == 1) c.Insert(1, Tag{1});
    return Ok();
}
SystemResult HookDespawnsNine(HookCtx, Despawn d) { return d.Entity(9); }
SystemResult HookSpawnsNine(HookCtx, SpawnWithId<Bundle<Mode>> s) {
    s.New(9, Mode{9});
    return Ok();
}
SystemResult FrameSpawnsNine(SpawnWithId<Bundle<Mode>> s, CurrentTick tick) {
    if (tick.Tick() == 1) s.New(9, Mode{9});
    return Ok();
}
SystemResult TickOneDespawnsNine(Despawn d, CurrentTick tick) {
    if (tick.Tick() == 1) return d.Entity(9);
    return Ok();
}

TEST_CASE("spike stamp order S12 (extra): no nesting: hook-queue despawns and spawns across Runs and stages") {
    for (const Mode2 mode : {kOff, kI, kII}) {
        auto nine = [](World& w) { return "9:" + ModeOf(w, 9); };
        // (a) Tick's last sync point: a hook records "despawn 9" (9 absent). Frame then spawns 9. Next Tick.
        const std::string a = Case([](Registrar& r) {
            Data(r);
            r.Schedule(ClockSchedule("Frame", Domain::Frame, {"F"}));
            r.AddSystem<&TickOneInsertsTagIntoOne>(B("TI", "C"));
            r.Hook<Tag, &HookDespawnsNine>(HookTrigger::OnAdd, {.name = "H9", .zone = Zone::B});
            r.AddSystem<&FrameSpawnsNine>(In("FS", Zone::B, "Frame", "F"));
        }, [](World& w) { w.Insert(1, Mode{1}); }, mode, nine, {"Tick", "Frame", "Tick"});
        // (b) The same hook record, then the Host makes 9 in Ready. Next Tick.
        auto rig = MakeRig([](Registrar& r) {
            Data(r);
            r.AddSystem<&TickOneInsertsTagIntoOne>(B("TI", "C"));
            r.Hook<Tag, &HookDespawnsNine>(HookTrigger::OnAdd, {.name = "H9", .zone = Zone::B});
        }, false);
        rig->world().Insert(1, Mode{1});
        NestedSpikeAccess::SetStampRule(rig->world(), mode.birth, mode.respawn);
        const std::string b1 = RunCaught(*rig);
        rig->world().Insert(9, Mode{9});
        const std::string b2 = RunCaught(*rig);
        const std::string b = b1 + "," + b2 + " 9:" + ModeOf(rig->world(), 9);
        // (c) Stage A's sync point: a hook records "SpawnWithId 9"; stage B despawns 9 (not alive when recorded).
        const std::string c = Case([](Registrar& r) {
            Data(r);
            r.AddSystem<&TickOneInsertsTagIntoOne>(B("TI", "A"));
            r.Hook<Tag, &HookSpawnsNine>(HookTrigger::OnAdd, {.name = "HS9", .zone = Zone::B});
            r.AddSystem<&TickOneDespawnsNine>(B("D", "B"));
        }, [](World& w) { w.Insert(1, Mode{1}); }, mode, nine);
        MESSAGE("S12 [" << std::string(mode.name) << "] (a) Tick hook despawn 9, Frame spawn 9, Tick: " << a << " | (b) Host makes 9: " << b
                        << " | (c) hook spawn 9 queued, stage B despawn 9: " << c);
        // Recorded as found (no expectation that the rule leaves these unchanged).
        if (mode.birth == 0) {
            CHECK(a.rfind("ok,ok,ok 9:dead", 0) == 0);
            CHECK(b == "ok,ok 9:dead");
            CHECK(c.rfind("ok 9:dead", 0) == 0);
        }
    }
}

} // namespace
