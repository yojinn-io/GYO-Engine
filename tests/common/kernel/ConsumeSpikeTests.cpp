// SPIKE (not for merge): "despawn, then spawn" carried into nesting, without stamps.
// A SpawnWithId of id X at a sync point first applies every despawn and remove of X
// that an outer list still holds (outer levels' window records, hook queues of the
// outer schedules on the run stack), takes them out of those lists, then spawns.
// Outer inserts of X stay. No birth, no record stamp, no new World state.
//
// Every case writes its expectation first and prints the actual result next to the
// result without nesting (both records in one window). A case whose actual result
// differs from the expectation is left failing, not adjusted.

#include "WorldTestSupport.hpp"

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace {

using namespace WorldTest;
using GYO::Kernel::NestedSpikeAccess;
using RK = GYO::Kernel::Detail::RecordKind;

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

// The rule settings of one run.
struct CM {
    bool consume;
    bool z5;
    const char* name;
};
constexpr CM kOn{true, true, "consume"};
constexpr CM kOnNoZ5{true, false, "consume/noZ5"};
constexpr CM kOff{false, true, "off"};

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
// The log without the driver's markers (for the comparison with one window).
std::string Hooks() {
    std::vector<std::string> kept;
    for (const std::string& line : Log()) {
        if (line.rfind("X-", 0) != 0 && line.rfind("count:", 0) != 0) kept.push_back(line);
    }
    return Join(kept);
}
std::string Counts(World& w) {
    return "consumed(absent=" + std::to_string(NestedSpikeAccess::ConsumedDespawnAbsent(w)) +
           ",alive=" + std::to_string(NestedSpikeAccess::ConsumedDespawnAlive(w)) +
           ",remove=" + std::to_string(NestedSpikeAccess::ConsumedRemove(w)) + ")";
}

// One run of a case: builds, writes the Host data, sets the rule, runs, describes.
// The full log (with driver markers) is left in Log() for the caller.
std::string Case(const std::function<void(Registrar&)>& build, const std::function<void(World&)>& host, CM mode,
                 const std::function<std::string(World&)>& describe, std::vector<std::string_view> schedules = {"Tick"}) {
    auto rig = MakeRig(build, false);
    KeptWorld() = &rig->world();
    host(rig->world());
    NestedSpikeAccess::SetConsume(rig->world(), mode.consume, mode.z5);
    Log().clear();
    std::string runs;
    for (std::string_view s : schedules) runs += (runs.empty() ? "" : ",") + RunCaught(*rig, s);
    const std::string out = runs + " " + describe(rig->world()) + " " + Counts(rig->world());
    KeptWorld() = nullptr;
    return out;
}
// The part before the counters (end state and hooks), for comparing nested with one window.
std::string State(const std::string& s) { return s.substr(0, s.find(" consumed(")); }

// ---- Shared Systems and hooks

// The driver: logs the pending despawns and removes of 5 and the size of Tick's hook queue
// before and after the inner run.
std::string Pending5() {
    World& w = *KeptWorld();
    return "pd5=" + std::to_string(NestedSpikeAccess::PendingOf(w, RK::Despawn, 5)) +
           ",pr5=" + std::to_string(NestedSpikeAccess::PendingOf(w, RK::Remove, 5)) +
           ",pi5=" + std::to_string(NestedSpikeAccess::PendingOf(w, RK::Insert, 5)) +
           ",hqTick=" + std::to_string(NestedSpikeAccess::HookQueueSize(w, "Tick"));
}
SystemResult RunsInner(ExclusiveWorld world) {
    Log().push_back("X-enter:" + Pending5());
    auto result = world.RunSchedule("Inner");
    Log().push_back("X-exit:" + Pending5());
    return result;
}
SystemResult RunsInnerThrice(ExclusiveWorld world) {
    for (int i = 0; i < 3; ++i) {
        Log().push_back("X-run" + std::to_string(i) + ":" + Pending5());
        if (auto result = world.RunSchedule("Inner"); !result) return result;
    }
    Log().push_back("X-exit:" + Pending5());
    return Ok();
}
SystemResult RunsInner2(ExclusiveWorld world) {
    Log().push_back("X-enter2:" + Pending5());
    auto result = world.RunSchedule("Inner2");
    Log().push_back("X-exit2:" + Pending5());
    return result;
}
SystemResult DespawnsFive(Despawn d) { return d.Entity(5); }
SystemResult SpawnsFiveTag55(SpawnWithId<Bundle<Tag>> s) {
    s.New(5, Tag{55});
    return Ok();
}
SystemResult SpawnsFiveTag8(SpawnWithId<Bundle<Tag>> s) {
    s.New(5, Tag{8});
    return Ok();
}
SystemResult SpawnsFivePos(SpawnWithId<Bundle<Pos>> s) {
    s.New(5, Pos{55});
    return Ok();
}
SystemResult DespawnsAndSpawnsFive(Despawn d, SpawnWithId<Bundle<Tag>> s) {
    if (auto r = d.Entity(5); !r) return r;
    s.New(5, Tag{55});
    return Ok();
}
SystemResult RemovesTagFromFive(CommandsFor<Inserts<>, Removes<Tag>> c) {
    c.Remove<Tag>(5);
    return Ok();
}
SystemResult InsertsTag1IntoFive(CommandsFor<Inserts<Tag>, Removes<>> c) {
    c.Insert(5, Tag{1});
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

// P in Tick stage A; nested: X (RunsInner) after P, Q in Inner stage X;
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

auto NoHost = [](World&) {};
auto Host5 = [](World& w) { w.Insert(5, Tag{5}); };

// ---- Case 1: the old 5 is absent

TEST_CASE("spike consume 1 (old absent): outer despawn of 5 (absent), inner SpawnWithId(5)") {
    auto describe = [](World& w) { return TagOf(w, 5) + " hooks=[" + Hooks() + "] dropped=" + std::to_string(w.DroppedMissingEntity()); };
    const std::string n = Case([](Registrar& r) { Data(r); Pair<&DespawnsFive, &SpawnsFiveTag55>(r, true); TagHooks(r); }, NoHost, kOn, describe);
    const std::string nlog = Join(Log());
    const std::string off = Case([](Registrar& r) { Data(r); Pair<&DespawnsFive, &SpawnsFiveTag55>(r, true); TagHooks(r); }, NoHost, kOff, describe);
    const std::string offlog = Join(Log());
    const std::string f = Case([](Registrar& r) { Data(r); Pair<&DespawnsFive, &SpawnsFiveTag55>(r, false); TagHooks(r); }, NoHost, kOn, describe);
    MESSAGE("case 1 nested: " << n << " | log: " << nlog);
    MESSAGE("case 1 nested, rule off: " << off << " | log: " << offlog);
    MESSAGE("case 1 one window: " << f);
    // Expected: the new 5 stays with its Tag, OnAdd once, nothing dropped; after the inner run the outer despawn is gone.
    CHECK(n == "ok Tag=55 hooks=[add-tag:5=55] dropped=0 consumed(absent=1,alive=0,remove=0)");
    CHECK(nlog == "X-enter:pd5=1,pr5=0,pi5=0,hqTick=0 add-tag:5=55 X-exit:pd5=0,pr5=0,pi5=0,hqTick=0");
    CHECK(State(n) == State(f));
}

// ---- Case 2: the old 5 is alive

TEST_CASE("spike consume 2 (old alive): 5 alive, outer despawn of 5, inner SpawnWithId(5)") {
    auto describe = [](World& w) { return TagOf(w, 5) + " hooks=[" + Hooks() + "]"; };
    const std::string n = Case([](Registrar& r) { Data(r); Pair<&DespawnsFive, &SpawnsFiveTag55>(r, true); TagHooks(r); }, Host5, kOn, describe);
    const std::string nlog = Join(Log());
    const std::string off = Case([](Registrar& r) { Data(r); Pair<&DespawnsFive, &SpawnsFiveTag55>(r, true); TagHooks(r); }, Host5, kOff, describe);
    const std::string f = Case([](Registrar& r) { Data(r); Pair<&DespawnsFive, &SpawnsFiveTag55>(r, false); TagHooks(r); }, Host5, kOn, describe);
    MESSAGE("case 2 nested: " << n << " | log: " << nlog);
    MESSAGE("case 2 nested, rule off: " << off);
    MESSAGE("case 2 one window: " << f);
    // Expected: old deleted, new kept; hooks remove then add, the same count and order as one window.
    CHECK(n == "ok Tag=55 hooks=[remove-tag:5=5 add-tag:5=55] consumed(absent=0,alive=1,remove=0)");
    CHECK(State(n) == State(f));
    CHECK(nlog == "X-enter:pd5=1,pr5=0,pi5=0,hqTick=0 remove-tag:5=5 add-tag:5=55 X-exit:pd5=0,pr5=0,pi5=0,hqTick=0");
}

// ---- Case 3: the outer list holds a remove

TEST_CASE("spike consume 3 (outer remove): outer remove of Tag from 5, inner SpawnWithId(5) with Tag") {
    auto describe = [](World& w) { return "5:" + TagOf(w, 5) + " hooks=[" + Hooks() + "]"; };
    const std::string n = Case([](Registrar& r) { Data(r); TagHooks(r); Pair<&RemovesTagFromFive, &SpawnsFiveTag55>(r, true); }, NoHost, kOn, describe);
    const std::string nlog = Join(Log());
    const std::string off = Case([](Registrar& r) { Data(r); TagHooks(r); Pair<&RemovesTagFromFive, &SpawnsFiveTag55>(r, true); }, NoHost, kOff, describe);
    const std::string f = Case([](Registrar& r) { Data(r); TagHooks(r); Pair<&RemovesTagFromFive, &SpawnsFiveTag55>(r, false); }, NoHost, kOn, describe);
    MESSAGE("case 3 (5 absent) nested: " << n << " | log: " << nlog);
    MESSAGE("case 3 (5 absent) nested, rule off: " << off);
    MESSAGE("case 3 (5 absent) one window: " << f);
    // Expected: the Tag stays (as in one window).
    CHECK(n == "ok 5:Tag=55 hooks=[add-tag:5=55] consumed(absent=0,alive=0,remove=1)");
    CHECK(State(n) == State(f));

    // 5 alive, outer remove of Tag, inner spawn of 5 without any despawn: the step 4 GYO_ASSERT as before.
    const std::string n5 = Case([](Registrar& r) { Data(r); TagHooks(r); Pair<&RemovesTagFromFive, &SpawnsFiveTag55>(r, true); }, Host5, kOn, describe);
    const std::string n5log = Join(Log());
    const std::string off5 = Case([](Registrar& r) { Data(r); TagHooks(r); Pair<&RemovesTagFromFive, &SpawnsFiveTag55>(r, true); }, Host5, kOff, describe);
    const std::string f5 = Case([](Registrar& r) { Data(r); TagHooks(r); Pair<&RemovesTagFromFive, &SpawnsFiveTag55>(r, false); }, Host5, kOn, describe);
    MESSAGE("case 3 (5 alive) nested: " << n5 << " | log: " << n5log);
    MESSAGE("case 3 (5 alive) nested, rule off: " << off5);
    MESSAGE("case 3 (5 alive) one window: " << f5);
    CHECK(n5.rfind("ASSERT(!std::binary_search(entities_.begin(), entities_.end(), spawn.entity))", 0) == 0);
    CHECK(f5.rfind("ASSERT(!std::binary_search(entities_.begin(), entities_.end(), spawn.entity))", 0) == 0);
}

// ---- Case 4: the outer list holds an insert

TEST_CASE("spike consume 4 (outer insert): outer insert Tag=1 into 5, inner SpawnWithId(5) with Tag=8") {
    auto describe = [](World& w) { return "5:" + TagOf(w, 5) + " hooks=[" + Hooks() + "]"; };
    const std::string n = Case([](Registrar& r) { Data(r); TagHooks(r); Pair<&InsertsTag1IntoFive, &SpawnsFiveTag8>(r, true); }, NoHost, kOn, describe);
    const std::string nlog = Join(Log());
    const std::string off = Case([](Registrar& r) { Data(r); TagHooks(r); Pair<&InsertsTag1IntoFive, &SpawnsFiveTag8>(r, true); }, NoHost, kOff, describe);
    const std::string f = Case([](Registrar& r) { Data(r); TagHooks(r); Pair<&InsertsTag1IntoFive, &SpawnsFiveTag8>(r, false); }, NoHost, kOn, describe);
    MESSAGE("case 4 nested: " << n << " | log: " << nlog);
    MESSAGE("case 4 nested, rule off: " << off);
    MESSAGE("case 4 one window: " << f);
    // Expected: the insert is not touched; it lands on the new 5 at the outer sync point: Tag=1, as in one window.
    CHECK(n.rfind("ok 5:Tag=1 ", 0) == 0);
    CHECK(f.rfind("ok 5:Tag=1 ", 0) == 0);
    CHECK(nlog.find("X-exit:pd5=0,pr5=0,pi5=1") != std::string::npos);
}

// ---- Case 5: the outer despawn is recorded after the driver

TEST_CASE("spike consume 5 (outer despawn after the driver): X runs Inner, then P despawns 5") {
    auto describe = [](World& w) { return "5:" + TagOf(w, 5) + " hooks=[" + Hooks() + "]"; };
    auto nested = [](Registrar& r) {
        Data(r);
        TagHooks(r);
        r.Schedule(ClockSchedule("Inner", Domain::Frame, {"X"}));
        r.AddSystem<&RunsInner>(B("X", "A", {"P"}));
        r.AddSystem<&DespawnsFive>(B("P", "A"));
        r.AddSystem<&SpawnsFiveTag55>(In("Q", Zone::B, "Inner", "X"));
    };
    auto flat = [](Registrar& r) {
        Data(r);
        TagHooks(r);
        r.AddSystem<&SpawnsFiveTag55>(B("Q", "A", {"P"}));
        r.AddSystem<&DespawnsFive>(B("P", "A"));
    };
    const std::string n = Case(nested, NoHost, kOn, describe);
    const std::string nlog = Join(Log());
    const std::string off = Case(nested, NoHost, kOff, describe);
    const std::string f = Case(flat, NoHost, kOn, describe);
    MESSAGE("case 5 (5 absent) nested: " << n << " | log: " << nlog);
    MESSAGE("case 5 (5 absent) nested, rule off: " << off);
    MESSAGE("case 5 (5 absent) one window (spawn recorded before the despawn): " << f);
    // Expected: by order of execution, the new 5 is despawned at the outer sync point.
    CHECK(n == "ok 5:dead hooks=[add-tag:5=55 remove-tag:5=55] consumed(absent=0,alive=0,remove=0)");
    CHECK(n == off);
    // Extra: 5 alive at the start.
    const std::string n5 = Case(nested, Host5, kOn, describe);
    const std::string f5 = Case(flat, Host5, kOn, describe);
    MESSAGE("case 5 (5 alive) nested: " << n5 << " | one window: " << f5);
}

// ---- Case 6: the inner System despawns 5 itself too

TEST_CASE("spike consume 6 (inner despawns too): outer despawn of 5, inner despawn 5 then SpawnWithId(5)") {
    auto describe = [](World& w) { return "5:" + TagOf(w, 5) + " hooks=[" + Hooks() + "]"; };
    for (const bool alive : {true, false}) {
        auto host = alive ? std::function<void(World&)>(Host5) : std::function<void(World&)>(NoHost);
        const std::string n = Case([](Registrar& r) { Data(r); TagHooks(r); Pair<&DespawnsFive, &DespawnsAndSpawnsFive>(r, true); }, host, kOn, describe);
        const std::string nlog = Join(Log());
        const std::string off = Case([](Registrar& r) { Data(r); TagHooks(r); Pair<&DespawnsFive, &DespawnsAndSpawnsFive>(r, true); }, host, kOff, describe);
        const std::string f = Case([](Registrar& r) { Data(r); TagHooks(r); Pair<&DespawnsFive, &DespawnsAndSpawnsFive>(r, false); }, host, kOn, describe);
        MESSAGE("case 6 (5 " << std::string(alive ? "alive" : "absent") << ") nested: " << n << " | log: " << nlog);
        MESSAGE("case 6 (5 " << std::string(alive ? "alive" : "absent") << ") nested, rule off: " << off);
        MESSAGE("case 6 (5 " << std::string(alive ? "alive" : "absent") << ") one window: " << f);
        // Expected: the new 5 stays; the outer despawn is used up as well.
        CHECK(n.rfind("ok 5:Tag=55 ", 0) == 0);
        CHECK(State(n) == State(f));
        CHECK(nlog.find("X-exit:pd5=0") != std::string::npos);
    }
}

// ---- Case 7: the outer record is in the outer schedule's hook queue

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
        r.AddSystem<&RunsInner>(B("X", "B"));
        r.AddSystem<SpawnFn>(In("R", Zone::B, "Inner", "X"));
    } else {
        r.AddSystem<SpawnFn>(B("R", "B"));
    }
}

TEST_CASE("spike consume 7 (outer hook queue): a Tick hook records despawn at stage A's sync point, Inner spawns in stage B") {
    auto describe = [](World& w) { return "5:" + ModeOf(w, 5) + " 6:" + ModeOf(w, 6) + " hooks=[" + Hooks() + "]"; };
    auto host = [](World& w) { w.Insert(5, Mode{5}); };
    // 5 alive: the hook despawns 5 (itself), Inner spawns 5.
    const std::string n = Case([](Registrar& r) { HookQueueCase<&HookDespawnsSelf, &SpawnsFiveMode55>(r, true); }, host, kOn, describe);
    const std::string nlog = Join(Log());
    const std::string off = Case([](Registrar& r) { HookQueueCase<&HookDespawnsSelf, &SpawnsFiveMode55>(r, true); }, host, kOff, describe);
    const std::string f = Case([](Registrar& r) { HookQueueCase<&HookDespawnsSelf, &SpawnsFiveMode55>(r, false); }, host, kOn, describe);
    MESSAGE("case 7 (5 alive) nested: " << n << " | log: " << nlog);
    MESSAGE("case 7 (5 alive) nested, rule off: " << off);
    MESSAGE("case 7 (5 alive) one window (R in stage B): " << f);
    CHECK(State(n) == State(f));
    CHECK(nlog.find("X-enter:pd5=1,pr5=0,pi5=0,hqTick=1") != std::string::npos);
    CHECK(nlog.find("X-exit:pd5=0,pr5=0,pi5=0,hqTick=0") != std::string::npos);
    // 6 absent: the hook despawns 6, Inner spawns 6.
    const std::string a = Case([](Registrar& r) { HookQueueCase<&HookDespawnsNext, &SpawnsSixMode66>(r, true); }, host, kOn, describe);
    const std::string alog = Join(Log());
    const std::string aoff = Case([](Registrar& r) { HookQueueCase<&HookDespawnsNext, &SpawnsSixMode66>(r, true); }, host, kOff, describe);
    const std::string af = Case([](Registrar& r) { HookQueueCase<&HookDespawnsNext, &SpawnsSixMode66>(r, false); }, host, kOn, describe);
    MESSAGE("case 7 (6 absent) nested: " << a << " | log: " << alog);
    MESSAGE("case 7 (6 absent) nested, rule off: " << aoff);
    MESSAGE("case 7 (6 absent) one window (R in stage B): " << af);
    CHECK(State(a) == State(af));
}

// ---- Case 8: three levels

void ThreeLevels(Registrar& r) {
    Data(r);
    TagHooks(r);
    r.Schedule(ClockSchedule("Inner", Domain::Frame, {"X"}));
    r.Schedule(ClockSchedule("Inner2", Domain::Loading, {"Z"}));
    r.AddSystem<&DespawnsFive>(B("P", "A", {"X"}));
    r.AddSystem<&RunsInner>(B("X", "A"));
    r.AddSystem<&RunsInner2>(In("XB", Zone::B, "Inner", "X"));
    r.AddSystem<&SpawnsFiveTag55>(In("R", Zone::B, "Inner2", "Z"));
}

TEST_CASE("spike consume 8 (three levels): despawn at the outermost level, SpawnWithId at the innermost") {
    auto describe = [](World& w) { return "5:" + TagOf(w, 5) + " hooks=[" + Hooks() + "]"; };
    for (const bool alive : {false, true}) {
        auto host = alive ? std::function<void(World&)>(Host5) : std::function<void(World&)>(NoHost);
        const std::string n = Case(ThreeLevels, host, kOn, describe);
        const std::string nlog = Join(Log());
        const std::string off = Case(ThreeLevels, host, kOff, describe);
        const std::string f = Case([](Registrar& r) { Data(r); TagHooks(r); Pair<&DespawnsFive, &SpawnsFiveTag55>(r, false); }, host, kOn, describe);
        MESSAGE("case 8 (5 " << std::string(alive ? "alive" : "absent") << ") nested: " << n << " | log: " << nlog);
        MESSAGE("case 8 (5 " << std::string(alive ? "alive" : "absent") << ") nested, rule off: " << off);
        MESSAGE("case 8 (5 " << std::string(alive ? "alive" : "absent") << ") one window: " << f);
        CHECK(State(n) == State(f));
    }
}

// ---- Case 9: the inner schedule runs several times in one outer round

int& InnerCalls() {
    static int n = 0;
    return n;
}
SystemResult SpawnsFiveFirstCallOnly(SpawnWithId<Bundle<Tag>> s) {
    if (InnerCalls()++ == 0) s.New(5, Tag{55});
    return Ok();
}

TEST_CASE("spike consume 9 (inner runs three times): despawn 5 then spawn 5 every run; spawn only at the first run") {
    auto describe = [](World& w) { return "5:" + TagOf(w, 5) + " hooks=[" + Hooks() + "]"; };
    auto every = [](Registrar& r) {
        Data(r);
        TagHooks(r);
        r.Schedule(ClockSchedule("Inner", Domain::Frame, {"X"}));
        r.AddSystem<&DespawnsFive>(B("P", "A", {"X"}));
        r.AddSystem<&RunsInnerThrice>(B("X", "A"));
        r.AddSystem<&DespawnsAndSpawnsFive>(In("Q", Zone::B, "Inner", "X"));
    };
    auto first = [](Registrar& r) {
        Data(r);
        TagHooks(r);
        r.Schedule(ClockSchedule("Inner", Domain::Frame, {"X"}));
        r.AddSystem<&DespawnsFive>(B("P", "A", {"X"}));
        r.AddSystem<&RunsInnerThrice>(B("X", "A"));
        r.AddSystem<&SpawnsFiveFirstCallOnly>(In("Q", Zone::B, "Inner", "X"));
    };
    for (const bool alive : {true, false}) {
        auto host = alive ? std::function<void(World&)>(Host5) : std::function<void(World&)>(NoHost);
        const std::string tag = alive ? "5 alive" : "5 absent";  // NOLINT
        const std::string e = Case(every, host, kOn, describe);
        const std::string elog = Join(Log());
        const std::string eoff = Case(every, host, kOff, describe);
        InnerCalls() = 0;
        const std::string o = Case(first, host, kOn, describe);
        const std::string olog = Join(Log());
        InnerCalls() = 0;
        const std::string ooff = Case(first, host, kOff, describe);
        InnerCalls() = 0;
        const std::string f = Case([](Registrar& r) { Data(r); TagHooks(r); Pair<&DespawnsFive, &SpawnsFiveTag55>(r, false); }, host, kOn, describe);
        MESSAGE("case 9 (" << tag << ") every run: " << e << " | log: " << elog);
        MESSAGE("case 9 (" << tag << ") every run, rule off: " << eoff);
        MESSAGE("case 9 (" << tag << ") first run only: " << o << " | log: " << olog);
        MESSAGE("case 9 (" << tag << ") first run only, rule off: " << ooff);
        MESSAGE("case 9 (" << tag << ") one window (despawn + one spawn): " << f);
        // Expected: the new 5 stays in both; the outer despawn is used up at the first inner sync point.
        CHECK(e.rfind("ok 5:Tag=55 ", 0) == 0);
        CHECK(o.rfind("ok 5:Tag=55 ", 0) == 0);
        CHECK(State(o) == State(f));
    }
}

// ---- Case 10: Z5

TEST_CASE("spike consume 10 (Z5): outer zone B despawn of 5 (absent), inner zone C SpawnWithId(5) with Pos") {
    auto describe = [](World& w) { return std::string(w.Alive(5) ? (w.Get<Pos>(5) ? "5:Pos" : "5:alive,noPos") : "5:dead"); };
    auto nested = [](Registrar& r) { Data(r); Pair<&DespawnsFive, &SpawnsFivePos>(r, true, Zone::B, Zone::C); };
    auto flat = [](Registrar& r) { Data(r); Pair<&DespawnsFive, &SpawnsFivePos>(r, false, Zone::B, Zone::C); };
    const std::string z5 = Case(nested, NoHost, kOn, describe);
    const std::string z5log = Join(Log());
    const std::string noZ5 = Case(nested, NoHost, kOnNoZ5, describe);
    const std::string noZ5log = Join(Log());
    const std::string off = Case(nested, NoHost, kOff, describe);
    const std::string f = Case(flat, NoHost, kOn, describe);
    MESSAGE("case 10 nested, Z5 on: " << z5 << " | log: " << z5log);
    MESSAGE("case 10 nested, Z5 off: " << noZ5 << " | log: " << noZ5log);
    MESSAGE("case 10 nested, rule off: " << off);
    MESSAGE("case 10 one window: " << f);
    // Expected: Z5 on = Err like one window (the schedule differs); Z5 off = the new 5 with Pos.
    CHECK(f.rfind("Err(Z5 at Tick) 5:dead", 0) == 0);
    CHECK(z5.rfind("Err(Z5 at Inner) 5:dead", 0) == 0);
    CHECK(noZ5.rfind("ok 5:Pos", 0) == 0);
}

// ---- Case 11: what an early OnRemove records moves to another queue

SystemResult HookDespawnsSevenLogged(HookCtx ctx, Despawn d) {
    Log().push_back("hook-remove-tag:" + std::to_string(ctx.Entity()) + "->despawn7");
    return d.Entity(7);
}
SystemResult CountsSeven(Query<Read<Mode>> modes) {
    Log().push_back(std::string("count:7=") + (modes.Get<Mode>(7) != nullptr ? "alive" : "dead"));
    return Ok();
}

TEST_CASE("spike consume 11 (hook record changes queue): the early OnRemove of the old 5 records despawn 7") {
    auto describe = [](World& w) {
        return "5:" + TagOf(w, 5) + " 7:" + ModeOf(w, 7) + " hqInner=" + std::to_string(NestedSpikeAccess::HookQueueSize(w, "Inner")) +
               " hqTick=" + std::to_string(NestedSpikeAccess::HookQueueSize(w, "Tick"));
    };
    auto host = [](World& w) { w.Insert(5, Tag{5}); w.Insert(7, Mode{7}); };
    auto build = [](bool nested) {
        return [nested](Registrar& r) {
            Data(r);
            r.Hook<Tag, &HookDespawnsSevenLogged>(HookTrigger::OnRemove, {.name = "H7", .zone = Zone::B});
            Pair<&DespawnsFive, &SpawnsFiveTag55>(r, nested);
            r.AddSystem<&CountsSeven>(B("Count", "B"));
        };
    };
    const std::string n = Case(build(true), host, kOn, describe);
    const std::string nlog = Join(Log());
    const std::string f = Case(build(false), host, kOn, describe);
    const std::string flog = Join(Log());
    // Two Tick runs: does the record left in Inner's hook queue come back?
    const std::string n2 = Case(build(true), host, kOn, describe, {"Tick", "Tick"});
    const std::string n2log = Join(Log());
    const std::string f2 = Case(build(false), host, kOn, describe, {"Tick", "Tick"});
    const std::string f2log = Join(Log());
    MESSAGE("case 11 nested: " << n << " | log: " << nlog);
    MESSAGE("case 11 one window: " << f << " | log: " << flog);
    MESSAGE("case 11 nested, two Ticks: " << n2 << " | log: " << n2log);
    MESSAGE("case 11 one window, two Ticks: " << f2 << " | log: " << f2log);
    // Inner with one stage: the early OnRemove's record goes to Inner's hook queue at its last sync point.
    auto oneStage = [](Registrar& r) {
        Data(r);
        r.Hook<Tag, &HookDespawnsSevenLogged>(HookTrigger::OnRemove, {.name = "H7", .zone = Zone::B});
        r.Schedule(ClockSchedule("Inner", Domain::Frame, {"X"}));
        r.AddSystem<&DespawnsFive>(B("P", "A", {"X"}));
        r.AddSystem<&RunsInner>(B("X", "A"));
        r.AddSystem<&SpawnsFiveTag55>(In("Q", Zone::B, "Inner", "X"));
        r.AddSystem<&CountsSeven>(B("Count", "B"));
    };
    const std::string o = Case(oneStage, host, kOn, describe);
    const std::string olog = Join(Log());
    const std::string o2 = Case(oneStage, host, kOn, describe, {"Tick", "Inner"});
    MESSAGE("case 11 nested, Inner with one stage: " << o << " | log: " << olog);
    MESSAGE("case 11 nested, Inner with one stage, then Inner run on its own: " << o2);
    // Expected: 7 dead at the end in both; Count (Tick stage B) sees 7 alive in one window and dead in nested.
    CHECK(flog.find("count:7=alive") != std::string::npos);
    CHECK(nlog.find("count:7=dead") != std::string::npos);
    CHECK(f.find("7:dead") != std::string::npos);
    CHECK(n.find("7:dead") != std::string::npos);
}

// ---- Case 12: the allotter

SystemResult AllotSpawn(Spawn<Bundle<Tag>> spawn, ResMut<Out> out) {
    auto made = spawn.New(Tag{0});
    if (!made) return Engine::Base::Err(std::move(made).error());
    out->value = static_cast<std::int64_t>(*made);
    return Ok();
}
SystemResult DespawnsOut(Res<Out> out, Despawn d) { return d.Entity(static_cast<EntityId>(out->value)); }
SystemResult DespawnsHundred(Despawn d) { return d.Entity(100); }

TEST_CASE("spike consume 12 (allotter): outer Spawn gets N, inner despawn N; outer despawn of a guessed id, inner Spawn") {
    auto describe = [](World& w) {
        const EntityId n = static_cast<EntityId>(w.Resource<Out>()->value);
        return "N=" + std::to_string(n) + ":" + TagOf(w, n);
    };
    auto host = [](World& w) { w.SetResource(Out{0}); w.SetResource(RangeAllotter::Of(100, 199)); };
    auto a = [](bool nested) { return [nested](Registrar& r) { Data(r, true); Pair<&AllotSpawn, &DespawnsOut>(r, nested); }; };
    auto b = [](bool nested) { return [nested](Registrar& r) { Data(r, true); Pair<&DespawnsHundred, &AllotSpawn>(r, nested); }; };
    const std::string an = Case(a(true), host, kOn, describe);
    const std::string aoff = Case(a(true), host, kOff, describe);
    const std::string af = Case(a(false), host, kOn, describe);
    const std::string bn = Case(b(true), host, kOn, describe);
    const std::string boff = Case(b(true), host, kOff, describe);
    const std::string bf = Case(b(false), host, kOn, describe);
    MESSAGE("case 12 outer Spawn, inner despawn N: nested " << an << " | rule off " << aoff << " | one window " << af);
    MESSAGE("case 12 outer despawn 100, inner Spawn: nested " << bn << " | rule off " << boff << " | one window " << bf);
    // Expected: the rule does nothing for Spawn: the same as without it.
    CHECK(State(an) == State(aoff));
    CHECK(State(bn) == State(boff));
    CHECK(an.find("consumed(absent=0,alive=0,remove=0)") != std::string::npos);
    CHECK(bn.find("consumed(absent=0,alive=0,remove=0)") != std::string::npos);
}

// ---- Case 13: no nesting: unchanged

SystemResult DespawnsFour(Despawn d) { return d.Entity(4); }
SystemResult SpawnsFourTag44(SpawnWithId<Bundle<Tag>> s) {
    s.New(4, Tag{44});
    return Ok();
}
SystemResult DespawnsSix(Despawn d) { return d.Entity(6); }
SystemResult SpawnsSix(SpawnWithId<Bundle<Tag>> s) {
    s.New(6, Tag{6});
    return Ok();
}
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

template <auto First, auto Second>
void Two(Registrar& r) {
    Data(r);
    TagHooks(r);
    r.AddSystem<First>(B("First", "A", {"Second"}));
    r.AddSystem<Second>(B("Second", "A"));
}

TEST_CASE("spike consume 13 (no nesting unchanged): one window, across sync points, and the S12 three") {
    std::vector<std::string> rows[2];
    for (const CM mode : {kOn, kOff}) {
        std::vector<std::string>& row = rows[mode.consume ? 0 : 1];
        auto d4 = [](World& w) { return "4:" + TagOf(w, 4) + " hooks=[" + Hooks() + "]"; };
        auto d5 = [](World& w) { return "5:" + TagOf(w, 5) + " hooks=[" + Hooks() + "]"; };
        auto host4 = [](World& w) { w.Insert(4, Tag{4}); };
        row.push_back("despawn4->spawn4: " + Case(Two<&DespawnsFour, &SpawnsFourTag44>, host4, mode, d4));
        row.push_back("spawn4->despawn4: " + Case(Two<&SpawnsFourTag44, &DespawnsFour>, host4, mode, d4));
        row.push_back("spawn5->despawn5 (absent): " + Case(Two<&SpawnsFiveTag55, &DespawnsFive>, NoHost, mode, d5));
        row.push_back("despawn5->spawn5 (absent): " + Case(Two<&DespawnsFive, &SpawnsFiveTag55>, NoHost, mode, d5));
        row.push_back("SpawnWithId A, despawn B: " + Case([](Registrar& r) {
            Data(r);
            r.AddSystem<&SpawnsSix>(B("S", "A"));
            r.AddSystem<&DespawnsSix>(B("D", "B"));
        }, NoHost, mode, [](World& w) { return "6:" + TagOf(w, 6); }));
        row.push_back("despawn A, SpawnWithId B (6 alive): " + Case([](Registrar& r) {
            Data(r);
            r.AddSystem<&DespawnsSix>(B("D", "A"));
            r.AddSystem<&SpawnsSix>(B("S", "B"));
        }, [](World& w) { w.Insert(6, Tag{60}); }, mode, [](World& w) { return "6:" + TagOf(w, 6); }));
        auto nine = [](World& w) { return "9:" + ModeOf(w, 9); };
        row.push_back("S12a: " + Case([](Registrar& r) {
            Data(r);
            r.Schedule(ClockSchedule("Frame", Domain::Frame, {"F"}));
            r.AddSystem<&TickOneInsertsTagIntoOne>(B("TI", "C"));
            r.Hook<Tag, &HookDespawnsNine>(HookTrigger::OnAdd, {.name = "H9", .zone = Zone::B});
            r.AddSystem<&FrameSpawnsNine>(In("FS", Zone::B, "Frame", "F"));
        }, [](World& w) { w.Insert(1, Mode{1}); }, mode, nine, {"Tick", "Frame", "Tick"}));
        {
            auto rig = MakeRig([](Registrar& r) {
                Data(r);
                r.AddSystem<&TickOneInsertsTagIntoOne>(B("TI", "C"));
                r.Hook<Tag, &HookDespawnsNine>(HookTrigger::OnAdd, {.name = "H9", .zone = Zone::B});
            }, false);
            rig->world().Insert(1, Mode{1});
            NestedSpikeAccess::SetConsume(rig->world(), mode.consume, mode.z5);
            const std::string b1 = RunCaught(*rig);
            rig->world().Insert(9, Mode{9});
            const std::string b2 = RunCaught(*rig);
            row.push_back("S12b: " + b1 + "," + b2 + " 9:" + ModeOf(rig->world(), 9) + " " + Counts(rig->world()));
        }
        row.push_back("S12c: " + Case([](Registrar& r) {
            Data(r);
            r.AddSystem<&TickOneInsertsTagIntoOne>(B("TI", "A"));
            r.Hook<Tag, &HookSpawnsNine>(HookTrigger::OnAdd, {.name = "HS9", .zone = Zone::B});
            r.AddSystem<&TickOneDespawnsNine>(B("D", "B"));
        }, [](World& w) { w.Insert(1, Mode{1}); }, mode, nine));
    }
    for (std::size_t i = 0; i < rows[0].size(); ++i) {
        MESSAGE("case 13 consume: " << rows[0][i] << " || off: " << rows[1][i]);
        // Expected: identical with and without the rule.
        CHECK(rows[0][i] == rows[1][i]);
    }
}

} // namespace
