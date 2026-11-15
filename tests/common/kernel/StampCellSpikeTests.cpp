// SPIKE (not for merge): a global record order (callSerial, recSeq) plus a side table of
// cells deeper run levels changed by deferred applies ("cell marks"), so a pending outer
// record that meets such a cell can be skipped, and a deeper insert into an id an outer
// level still has a pending spawn of is forwarded instead of dropped (adversary S4).
// Two goals are compared (World::SpikeCellMode): Ga = "as if in one window", Otsu =
// execution order across levels; OtsuFlat also changes one window to execution order.
// Every case writes its prediction first; a case whose actual result differs is left
// failing, not adjusted. Each prints the results side by side.

#include "WorldTestSupport.hpp"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <string>
#include <vector>

namespace {

using namespace WorldTest;
using GYO::Kernel::NestedSpikeAccess;
using CellMode = GYO::Kernel::World::SpikeCellMode;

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

std::string Opt(const std::int32_t* v) { return v ? std::to_string(*v) : std::string("none"); }

// How many times the driving System runs Inner (C10). Test-side state, like Log().
int& InnerRuns() {
    static int runs = 1;
    return runs;
}

SystemResult RunsInner(ExclusiveWorld world) {
    for (int i = 0; i < InnerRuns(); ++i) {
        if (auto result = world.RunSchedule("Inner"); !result) return result;
    }
    return Ok();
}
SystemResult RunsInner2(ExclusiveWorld world) { return world.RunSchedule("Inner2"); }
SystemResult Nothing() { return Ok(); }
SystemResult LogsInnerY() {
    Log().push_back("innerY");
    return Ok();
}
SystemResult LogsTickB() {
    Log().push_back("tickB");
    return Ok();
}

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

void InnerSchedules(Registrar& r) {
    r.Schedule(ClockSchedule("Inner", Domain::Frame, {"X", "Y"}));
    r.Schedule(ClockSchedule("Inner2", Domain::Loading, {"X"}));
}

// Outer P before the nested call: nested: P, X (runs Inner) in Tick A, Q in Inner X;
// one window: P then Q in Tick A (Q at X's position).
template <auto OuterFn, auto InnerFn>
void Before(Registrar& r, bool nested, Zone outerZone = Zone::B, Zone innerZone = Zone::B) {
    InnerSchedules(r);
    if (nested) {
        r.AddSystem<OuterFn>(Sys("P", outerZone, {At("Tick", "A", {"X"})}));
        r.AddSystem<&RunsInner>(B("X", "A"));
        r.AddSystem<InnerFn>(In("Q", innerZone, "Inner", "X"));
    } else {
        r.AddSystem<OuterFn>(Sys("P", outerZone, {At("Tick", "A", {"Q"})}));
        r.AddSystem<InnerFn>(Sys("Q", innerZone, {At("Tick", "A")}));
    }
}

// Outer R after the nested call: nested: X then R in Tick A, Q in Inner X;
// one window: Q then R in Tick A.
template <auto InnerFn, auto OuterAfterFn>
void After(Registrar& r, bool nested) {
    InnerSchedules(r);
    if (nested) {
        r.AddSystem<&RunsInner>(B("X", "A", {"R"}));
        r.AddSystem<InnerFn>(In("Q", Zone::B, "Inner", "X"));
    } else {
        r.AddSystem<InnerFn>(B("Q", "A", {"R"}));
    }
    r.AddSystem<OuterAfterFn>(B("R", "A"));
}

struct Config {
    const char* name;
    bool nested;
    CellMode mode;
};
const Config kOneWindow{"one-window", false, CellMode::Off};
const Config kNow{"nested(now)", true, CellMode::Off};
const Config kGa{"nested+Ga", true, CellMode::Ga};
const Config kOtsu{"nested+Otsu", true, CellMode::Otsu};
const Config kOneWindowGa{"one-window+Ga", false, CellMode::Ga};

template <class Build, class Setup, class Observe>
std::string Outcome(Build build, const Config& c, Setup setup, Observe observe) {
    auto rig = MakeRig([&](Registrar& r) { build(r, c.nested); }, false);
    NestedSpikeAccess::SetCellMode(rig->world(), c.mode);
    setup(rig->world());
    Log().clear();
    const auto result = rig->Run();
    std::string out;
    if (!result) {
        const std::string text = result.error().Text();
        out = "ERR(" + text.substr(0, text.find('\n')) + ") ";
    }
    return out + observe(*rig);
}

struct Row {
    std::string oneWindow, now, ga, otsu;
};

template <class Build, class Setup, class Observe>
Row Table(const char* label, Build build, Setup setup, Observe observe) {
    Row row{Outcome(build, kOneWindow, setup, observe), Outcome(build, kNow, setup, observe),
            Outcome(build, kGa, setup, observe), Outcome(build, kOtsu, setup, observe)};
    MESSAGE(std::string(label) << " | one-window: " << row.oneWindow << " | nested(now): " << row.now << " | nested+Ga: " << row.ga
                  << " | nested+Otsu: " << row.otsu);
    return row;
}

auto NoSetup = [](World&) {};
auto Entity1Tag0 = [](World& w) { w.Insert(1, Tag{0}); };
auto Entity1Mode0 = [](World& w) { w.Insert(1, Mode{0}); };
auto TagOf1 = [](Rig& rig) {
    const Tag* t = rig.world().Get<Tag>(1);
    return "C=" + Opt(t ? &t->t : nullptr);
};

// ---- Systems of the pairs
SystemResult RemovesTag(CommandsFor<Inserts<>, Removes<Tag>> c) {
    c.Remove<Tag>(1);
    return Ok();
}
SystemResult InsertsTag1(CommandsFor<Inserts<Tag>, Removes<>> c) {
    c.Insert(1, Tag{1});
    return Ok();
}
SystemResult InsertsTag2(CommandsFor<Inserts<Tag>, Removes<>> c) {
    c.Insert(1, Tag{2});
    return Ok();
}
SystemResult InsertsTag3(CommandsFor<Inserts<Tag>, Removes<>> c) {
    c.Insert(1, Tag{3});
    return Ok();
}
SystemResult InsertsTag9(CommandsFor<Inserts<Tag>, Removes<>> c) {
    c.Insert(1, Tag{9});
    return Ok();
}

// ======== C1 (N): outer remove of C, inner insert of C
TEST_CASE("spike stamp cell C1 (N): outer remove of C before X, inner insert of C") {
    const Row row = Table("C1 N", [](Registrar& r, bool nested) { Data(r); Before<&RemovesTag, &InsertsTag9>(r, nested); },
                          Entity1Tag0, TagOf1);
    CHECK(row.oneWindow == "C=9");
    CHECK(row.now == "C=none");
    CHECK(row.ga == "C=9");
    CHECK(row.otsu == "C=9");
}

// ======== C2 (O): outer insert C=1, inner insert C=2
TEST_CASE("spike stamp cell C2 (O): outer insert C=1 before X, inner insert C=2") {
    const Row row = Table("C2 O", [](Registrar& r, bool nested) { Data(r); Before<&InsertsTag1, &InsertsTag2>(r, nested); },
                          Entity1Mode0, TagOf1);
    CHECK(row.oneWindow == "C=2");
    CHECK(row.now == "C=1");
    CHECK(row.ga == "C=2");
    CHECK(row.otsu == "C=2");
}

// ======== C3 (P): outer spawn N (not applied), inner insert into N
SystemResult SpawnsIntoOut(Spawn<Bundle<Tag>> spawn, ResMut<Out> out) {
    auto made = spawn.New(Tag{0});
    if (!made) return Engine::Base::Err(std::move(made).error());
    out->value = static_cast<std::int64_t>(*made);
    return Ok();
}
SystemResult InsertsModeIntoOut(Res<Out> out, CommandsFor<Inserts<Mode>, Removes<>> c) {
    c.Insert(static_cast<EntityId>(out->value), Mode{5});
    return Ok();
}
SystemResult Spawns600(SpawnWithId<Bundle<Tag>> spawn) {
    spawn.New(600, Tag{0});
    return Ok();
}
SystemResult InsertsModeInto600(CommandsFor<Inserts<Mode>, Removes<>> c) {
    c.Insert(600, Mode{5});
    return Ok();
}

TEST_CASE("spike stamp cell C3 (P): outer spawn, inner insert into the spawned id") {
    auto observe = [](Rig& rig) {
        World& w = rig.world();
        const EntityId n = w.Resource<Out>() ? static_cast<EntityId>(w.Resource<Out>()->value) : 600;
        const Mode* m = w.Get<Mode>(n);
        return "alive(N)=" + std::to_string(w.Alive(n)) + " V=" + Opt(m ? &m->m : nullptr) +
               " dropped=" + std::to_string(w.DroppedMissingEntity()) + " fwd=" + std::to_string(NestedSpikeAccess::Forwarded(w));
    };
    SUBCASE("Spawn (allotter), the id passed through a resource") {
        const Row row = Table(
            "C3 P(Spawn)", [](Registrar& r, bool nested) { Data(r, true); Before<&SpawnsIntoOut, &InsertsModeIntoOut>(r, nested); },
            [](World& w) {
                w.SetResource(Out{0});
                w.SetResource(RangeAllotter::Of(100, 199));
            },
            observe);
        CHECK(row.oneWindow == "alive(N)=1 V=5 dropped=0 fwd=0");
        CHECK(row.now == "alive(N)=1 V=none dropped=1 fwd=0");
        CHECK(row.ga == "alive(N)=1 V=5 dropped=0 fwd=1");
        CHECK(row.otsu == "alive(N)=1 V=5 dropped=0 fwd=1");
    }
    SUBCASE("SpawnWithId") {
        const Row row = Table(
            "C3 P(SpawnWithId)", [](Registrar& r, bool nested) { Data(r); Before<&Spawns600, &InsertsModeInto600>(r, nested); },
            NoSetup, [](Rig& rig) {
                World& w = rig.world();
                const Mode* m = w.Get<Mode>(600);
                return "alive(N)=" + std::to_string(w.Alive(600)) + " V=" + Opt(m ? &m->m : nullptr) + " dropped=" +
                       std::to_string(w.DroppedMissingEntity()) + " fwd=" + std::to_string(NestedSpikeAccess::Forwarded(w));
            });
        CHECK(row.oneWindow == "alive(N)=1 V=5 dropped=0 fwd=0");
        CHECK(row.now == "alive(N)=1 V=none dropped=1 fwd=0");
        CHECK(row.ga == "alive(N)=1 V=5 dropped=0 fwd=1");
        CHECK(row.otsu == "alive(N)=1 V=5 dropped=0 fwd=1");
    }
}

// ======== C4 (Q): outer despawn of E, inner insert into E (both zone B)
SystemResult DespawnsOne(Despawn despawn) { return despawn.Entity(1); }
SystemResult InsertsMode5(CommandsFor<Inserts<Mode>, Removes<>> c) {
    c.Insert(1, Mode{5});
    return Ok();
}
SystemResult HookAddMode(HookCtx ctx) {
    Log().push_back("OnAdd(Mode," + std::to_string(ctx.Entity()) + ")");
    return Ok();
}
SystemResult HookRemoveMode(HookCtx ctx) {
    Log().push_back("OnRemove(Mode," + std::to_string(ctx.Entity()) + ")");
    return Ok();
}

TEST_CASE("spike stamp cell C4 (Q): outer despawn of E before X, inner insert into E") {
    const Row row = Table(
        "C4 Q",
        [](Registrar& r, bool nested) {
            Data(r);
            Before<&DespawnsOne, &InsertsMode5>(r, nested);
            r.Hook<Mode, &HookAddMode>(HookTrigger::OnAdd, {.name = "QAdd", .zone = Zone::B});
            r.Hook<Mode, &HookRemoveMode>(HookTrigger::OnRemove, {.name = "QRemove", .zone = Zone::B});
        },
        Entity1Tag0,
        [](Rig& rig) {
            return "alive(E)=" + std::to_string(rig.world().Alive(1)) + " hooks=[" + Join(Log()) +
                   "] dropped=" + std::to_string(rig.world().DroppedMissingEntity());
        });
    CHECK(row.oneWindow == "alive(E)=0 hooks=[] dropped=1");
    // Prediction: the cell marks do not touch this pair (the inner insert is already applied
    // and its hook already ran when the outer despawn is applied).
    CHECK(row.now == "alive(E)=0 hooks=[OnAdd(Mode,1) OnRemove(Mode,1)] dropped=0");
    CHECK(row.ga == row.now);
    CHECK(row.otsu == row.now);
}

// ======== C5 (L): funnel, outer request R=1, inner request R=2
SystemResult RequestsA1(CommandsFor<Inserts<ReqA>, Removes<>> c) {
    c.Insert(1, ReqA{1});
    return Ok();
}
SystemResult RequestsA2(CommandsFor<Inserts<ReqA>, Removes<>> c) {
    c.Insert(1, ReqA{2});
    return Ok();
}
SystemResult RequestsA4(CommandsFor<Inserts<ReqA>, Removes<>> c) {
    c.Insert(1, ReqA{4});
    return Ok();
}
SystemResult RequestsB4(CommandsFor<Inserts<ReqB>, Removes<>> c) {
    c.Insert(1, ReqB{4});
    return Ok();
}
auto RequestAndTarget = [](Rig& rig) {
    const ReqA* a = rig.world().Get<ReqA>(1);
    const Tgt* t = rig.world().Get<Tgt>(1);
    return "R=" + Opt(a ? &a->x : nullptr) + " T=" + Opt(t ? &t->v : nullptr);
};
auto TargetOf1 = [](Rig& rig) {
    const Tgt* t = rig.world().Get<Tgt>(1);
    return "T=" + Opt(t ? &t->v : nullptr);
};

TEST_CASE("spike stamp cell C5 (L): funnel, outer request R=1 before X, inner request R=2") {
    const Row row = Table(
        "C5 L", [](Registrar& r, bool nested) { Data(r); FunnelData(r); Before<&RequestsA1, &RequestsA2>(r, nested); },
        Entity1Mode0, RequestAndTarget);
    CHECK(row.oneWindow == "R=2 T=20");
    CHECK(row.now == "R=1 T=20");
    CHECK(row.ga == "R=2 T=20");    // the outer R=1 loses to the later inner R=2 (insert vs insert)
    CHECK(row.otsu == "R=2 T=20");
}

// ======== C6 (M): funnel, two requests of one target in two cells
TEST_CASE("spike stamp cell C6 (M): funnel, outer request ReqA before X, inner request ReqB, same target") {
    SUBCASE("outer ReqA (lower ComponentId), inner ReqB") {
        const Row row = Table(
            "C6 M", [](Registrar& r, bool nested) { Data(r); FunnelData(r); Before<&RequestsA4, &RequestsB4>(r, nested); },
            Entity1Mode0, TargetOf1);
        // 40 = from ReqA, 1004 = from ReqB. Goal Ga wants 40 (lower ComponentId), goal Otsu
        // wants 40 (ReqA recorded first). Prediction: not fixed by cell marks (two cells).
        CHECK(row.oneWindow == "T=40");
        CHECK(row.now == "T=1004");
        CHECK(row.ga == "T=1004");
        CHECK(row.otsu == "T=1004");
    }
    SUBCASE("reversed: outer ReqB, inner ReqA") {
        const Row row = Table(
            "C6 M-reversed", [](Registrar& r, bool nested) { Data(r); FunnelData(r); Before<&RequestsB4, &RequestsA4>(r, nested); },
            Entity1Mode0, TargetOf1);
        // Goal Ga wants 40 (lower ComponentId); goal Otsu wants 1004 (ReqB recorded first).
        CHECK(row.oneWindow == "T=40");
        CHECK(row.now == "T=40");
        CHECK(row.ga == "T=40");
        CHECK(row.otsu == "T=40");
    }
}

// ======== C7: the other directions, and the outer Systems after X
SystemResult RemovesTagIfNine(Query<Read<Tag>> tags, CommandsFor<Inserts<>, Removes<Tag>> c) {
    const Tag* t = tags.Get<Tag>(1);
    if (t != nullptr && t->t == 9) {
        Log().push_back("R saw 9 and removes");
        c.Remove<Tag>(1);
    }
    return Ok();
}
SystemResult RequestsA1After(CommandsFor<Inserts<ReqA>, Removes<>> c) {
    c.Insert(1, ReqA{1});
    return Ok();
}

SystemResult InsertsTag1Into800(CommandsFor<Inserts<Tag>, Removes<>> c) {
    c.Insert(800, Tag{1});
    return Ok();
}
SystemResult RemovesTagOf800(CommandsFor<Inserts<>, Removes<Tag>> c) {
    c.Remove<Tag>(800);
    return Ok();
}
SystemResult Spawns800(SpawnWithId<Bundle<Tag>> spawn) {
    spawn.New(800, Tag{8});
    return Ok();
}
auto TagOf800 = [](Rig& rig) {
    const Tag* t = rig.world().Get<Tag>(800);
    return "Tag=" + Opt(t ? &t->t : nullptr) + " dropped=" + std::to_string(rig.world().DroppedMissingEntity());
};

// Order check: P before X, Q inner, R after X each insert into their own entity and look
// at the queue's (level, order) pairs.
std::vector<std::pair<std::uint32_t, std::uint64_t>>& Seen() {
    static std::vector<std::pair<std::uint32_t, std::uint64_t>> seen;
    return seen;
}
SystemResult OrderP(CommandsFor<Inserts<Tag>, Removes<>> c) {
    c.Insert(1, Tag{1});
    return Ok();
}
SystemResult OrderQ(CommandsFor<Inserts<Tag>, Removes<>> c) {
    c.Insert(2, Tag{2});
    for (const auto& p : NestedSpikeAccess::PendingOrders(*KeptWorld())) Seen().push_back(p);
    return Ok();
}
SystemResult OrderR(CommandsFor<Inserts<Tag>, Removes<>> c) {
    c.Insert(3, Tag{3});
    for (const auto& p : NestedSpikeAccess::PendingOrders(*KeptWorld())) Seen().push_back({p.first + 10, p.second});
    return Ok();
}

TEST_CASE("spike stamp cell C7: reverse directions and outer records after X") {
    SUBCASE("(a) outer insert C=1 before X, inner remove C") {
        const Row row = Table("C7a ins/rem", [](Registrar& r, bool nested) { Data(r); Before<&InsertsTag1, &RemovesTag>(r, nested); },
                              Entity1Tag0, TagOf1);
        CHECK(row.oneWindow == "C=1");  // remove, then insert
        CHECK(row.now == "C=1");
        CHECK(row.ga == "C=1");
        CHECK(row.otsu == "C=none");    // execution order: insert, then remove
    }
    SUBCASE("(b) inner insert C=9, outer remove C after X") {
        const Row row = Table("C7b rem-after", [](Registrar& r, bool nested) { Data(r); After<&InsertsTag9, &RemovesTag>(r, nested); },
                              Entity1Tag0, TagOf1);
        CHECK(row.oneWindow == "C=9");  // remove, then insert
        CHECK(row.now == "C=none");
        CHECK(row.ga == "C=9");         // Ga: an outer remove loses to any deeper insert, even a later remove
        CHECK(row.otsu == "C=none");
    }
    SUBCASE("(b2) inner insert C=9; outer R after X reads C=9 and removes it") {
        const Row row = Table(
            "C7b2 saw-and-removed", [](Registrar& r, bool nested) { Data(r); After<&InsertsTag9, &RemovesTagIfNine>(r, nested); },
            Entity1Tag0, [](Rig& rig) { return "log=[" + Join(Log()) + "] " + TagOf1(rig); });
        CHECK(row.oneWindow == "log=[] C=9");  // in one window R cannot see the pending 9
        CHECK(row.now == "log=[R saw 9 and removes] C=none");
        CHECK(row.ga == "log=[R saw 9 and removes] C=9");  // R saw 9, removed it, and 9 stays
        CHECK(row.otsu == "log=[R saw 9 and removes] C=none");
    }
    SUBCASE("(c) inner insert C=2, outer insert C=1 after X") {
        const Row row = Table("C7c ins-after", [](Registrar& r, bool nested) { Data(r); After<&InsertsTag2, &InsertsTag1>(r, nested); },
                              Entity1Mode0, TagOf1);
        CHECK(row.oneWindow == "C=1");
        CHECK(row.now == "C=1");
        CHECK(row.ga == "C=1");
        CHECK(row.otsu == "C=1");
    }
    SUBCASE("(d) funnel: inner request R=2, outer request R=1 after X") {
        const Row row = Table(
            "C7d req-after", [](Registrar& r, bool nested) { Data(r); FunnelData(r); After<&RequestsA2, &RequestsA1After>(r, nested); },
            Entity1Mode0, RequestAndTarget);
        CHECK(row.oneWindow == "R=1 T=10");
        CHECK(row.now == "R=1 T=20");
        CHECK(row.ga == "R=1 T=20");    // goal Ga would want R=1 T=10: not reached
        CHECK(row.otsu == "R=1 T=20");  // execution order: R=2 filled T first; R=1 overwrites, no refill
    }
    SUBCASE("(f) outer insert Tag=1 into 800 before X, inner SpawnWithId(800) with Tag=8") {
        const Row row = Table("C7f ins vs spawn", [](Registrar& r, bool nested) { Data(r); Before<&InsertsTag1Into800, &Spawns800>(r, nested); },
                              NoSetup, TagOf800);
        CHECK(row.oneWindow == "Tag=1 dropped=0");  // spawn, then insert
        CHECK(row.now == "Tag=1 dropped=0");
        CHECK(row.ga == "Tag=1 dropped=0");         // a spawn's bundle never beats an insert
        CHECK(row.otsu == "Tag=8 dropped=0");       // execution order: the insert came first (into nothing)
    }
    SUBCASE("(g) outer remove of Tag on 800 before X, inner SpawnWithId(800) with Tag=8") {
        const Row row = Table("C7g rem vs spawn", [](Registrar& r, bool nested) { Data(r); Before<&RemovesTagOf800, &Spawns800>(r, nested); },
                              NoSetup, TagOf800);
        CHECK(row.oneWindow == "Tag=8 dropped=0");  // remove (nothing there), then spawn
        CHECK(row.now == "Tag=none dropped=0");
        CHECK(row.ga == "Tag=8 dropped=0");
        CHECK(row.otsu == "Tag=8 dropped=0");
    }
    SUBCASE("(e) orders: P before X < every inner record < R after X") {
        Seen().clear();
        auto rig = MakeRig([](Registrar& r) {
            Data(r);
            InnerSchedules(r);
            r.AddSystem<&OrderP>(B("P", "A", {"X"}));
            r.AddSystem<&RunsInner>(B("X", "A", {"R"}));
            r.AddSystem<&OrderR>(B("R", "A"));
            r.AddSystem<&OrderQ>(In("Q", Zone::B, "Inner", "X"));
        }, false);
        for (EntityId e : {1, 2, 3}) rig->world().Insert(e, Mode{0});
        KeptWorld() = &rig->world();
        KERNEL_REQUIRE_RUN_OK(rig->Run());
        KeptWorld() = nullptr;
        std::string text;
        for (const auto& [lv, order] : Seen()) text += "(" + std::to_string(lv) + "," + std::to_string(order) + ")";
        MESSAGE("C7e seen in Q: (level, order); seen in R: (10+level, order): " << text);
        std::uint64_t maxOuterInQ = 0, minInnerInQ = UINT64_MAX, maxInQ = 0, rOrder = 0;
        for (const auto& [lv, order] : Seen()) {
            if (lv == 0) maxOuterInQ = std::max(maxOuterInQ, order);
            if (lv == 1) minInnerInQ = std::min(minInnerInQ, order);
            if (lv < 10) maxInQ = std::max(maxInQ, order);
            if (lv >= 10) rOrder = std::max(rOrder, order);
        }
        CHECK(maxOuterInQ < minInnerInQ);
        CHECK(rOrder > maxInQ);
    }
}

// ======== C8: one window, no nesting: does the mode change the flat result?
template <auto First, auto Second>
void Flat(Registrar& r, bool) {
    r.AddSystem<First>(B("P", "A", {"Q"}));
    r.AddSystem<Second>(B("Q", "A"));
}

TEST_CASE("spike stamp cell C8: one window, P then Q on one cell, every mode") {
    auto run = [](auto build, CellMode mode) {
        auto rig = MakeRig([&](Registrar& r) { Data(r); build(r, false); }, false);
        NestedSpikeAccess::SetCellMode(rig->world(), mode);
        rig->world().Insert(1, Tag{0});
        const auto result = rig->Run();
        return std::string(result ? "" : "ERR ") + TagOf1(*rig);
    };
    const CellMode modes[] = {CellMode::Off, CellMode::Ga, CellMode::Otsu, CellMode::OtsuFlat};
    std::vector<std::string> insertRemove, removeInsert;
    for (CellMode m : modes) {
        insertRemove.push_back(run(&Flat<&InsertsTag1, &RemovesTag>, m));
        removeInsert.push_back(run(&Flat<&RemovesTag, &InsertsTag9>, m));
    }
    MESSAGE("C8 P inserts 1, Q removes | Off/Ga/Otsu/OtsuFlat: " << Join(insertRemove));
    MESSAGE("C8 P removes, Q inserts 9 | Off/Ga/Otsu/OtsuFlat: " << Join(removeInsert));
    CHECK(Join(insertRemove) == "C=1 C=1 C=1 C=none");
    CHECK(Join(removeInsert) == "C=9 C=9 C=9 C=9");
}

// ======== C9: three levels; hook records
template <auto InnerAfterX1>
void ThreeLevels(Registrar& r, bool nested) {
    Data(r);
    InnerSchedules(r);
    if (nested) {
        r.AddSystem<&InsertsTag1>(B("P", "A", {"X0"}));
        r.AddSystem<&RunsInner>(B("X0", "A"));
        r.AddSystem<&RunsInner2>(In("X1", Zone::B, "Inner", "X", {"R"}));
        r.AddSystem<InnerAfterX1>(In("R", Zone::B, "Inner", "X"));
        r.AddSystem<&InsertsTag3>(In("Q", Zone::B, "Inner2", "X"));
    } else {
        r.AddSystem<&InsertsTag1>(B("P", "A", {"Q"}));
        r.AddSystem<&InsertsTag3>(B("Q", "A", {"R"}));
        r.AddSystem<InnerAfterX1>(B("R", "A"));
    }
}
SystemResult InsertsMode1(CommandsFor<Inserts<Mode>, Removes<>> c) {
    c.Insert(1, Mode{1});
    return Ok();
}
SystemResult HookInsertsTag7(HookCtx ctx, CommandsFor<Inserts<Tag>, Removes<>> c) {
    c.Insert(ctx.Entity(), Tag{7});
    return Ok();
}
SystemResult HookInsertsTag5(HookCtx ctx, CommandsFor<Inserts<Tag>, Removes<>> c) {
    c.Insert(ctx.Entity(), Tag{5});
    return Ok();
}

TEST_CASE("spike stamp cell C9: three levels and hook records") {
    SUBCASE("(a) Tick P inserts 1 before X0; Inner2 Q inserts 3; Inner R inserts 2 after X1") {
        const Row row = Table("C9a 3-level ins", &ThreeLevels<&InsertsTag2>, Entity1Mode0, TagOf1);
        CHECK(row.oneWindow == "C=2");
        CHECK(row.now == "C=1");
        CHECK(row.ga == "C=2");
        CHECK(row.otsu == "C=2");
    }
    SUBCASE("(a2) as (a), but Inner R removes C after X1") {
        const Row row = Table("C9a2 3-level rem", &ThreeLevels<&RemovesTag>, Entity1Mode0, TagOf1);
        CHECK(row.oneWindow == "C=3");  // remove first; then 1 and 3, the later 3 wins
        CHECK(row.now == "C=1");
        CHECK(row.ga == "C=3");
        CHECK(row.otsu == "C=none");    // 1, 3, remove
    }
    SUBCASE("(b) a record in the outer schedule's hook queue (Tag=7) vs an inner insert Tag=2") {
        const Row row = Table(
            "C9b outer hook queue",
            [](Registrar& r, bool nested) {
                Data(r);
                InnerSchedules(r);
                r.AddSystem<&InsertsMode1>(B("S", "A"));
                if (nested) {
                    r.AddSystem<&RunsInner>(B("X", "B"));
                    r.AddSystem<&InsertsTag2>(In("Q", Zone::B, "Inner", "X"));
                } else {
                    r.AddSystem<&InsertsTag2>(B("Q", "B"));
                }
                r.Hook<Mode, &HookInsertsTag7>(HookTrigger::OnAdd, {.name = "H7", .zone = Zone::B});
            },
            [](World& w) { w.Insert(1, Tag{0}); }, TagOf1);
        CHECK(row.oneWindow == "C=2");  // stage B sync: step 0 hook Tag=7, then Q's Tag=2
        CHECK(row.now == "C=7");
        CHECK(row.ga == "C=2");
        CHECK(row.otsu == "C=2");
    }
    SUBCASE("(c) a record in the inner schedule's hook queue (Tag=5, applied at Inner's stage Y sync) vs outer insert Tag=1") {
        const Row row = Table(
            "C9c inner hook queue",
            [](Registrar& r, bool nested) {
                Data(r);
                InnerSchedules(r);
                if (nested) {
                    r.AddSystem<&InsertsTag1>(B("P", "A", {"X"}));
                    r.AddSystem<&RunsInner>(B("X", "A"));
                    r.AddSystem<&InsertsMode1>(In("Q", Zone::B, "Inner", "X"));
                    r.AddSystem<&Nothing>(In("Y0", Zone::B, "Inner", "Y"));
                } else {
                    r.AddSystem<&InsertsTag1>(B("P", "A", {"Q"}));
                    r.AddSystem<&InsertsMode1>(B("Q", "A"));
                    r.AddSystem<&Nothing>(B("B0", "B"));
                }
                r.Hook<Mode, &HookInsertsTag5>(HookTrigger::OnAdd, {.name = "H5", .zone = Zone::B});
            },
            [](World& w) { w.Insert(1, Tag{0}); }, TagOf1);
        CHECK(row.oneWindow == "C=5");  // stage A: Tag=1 and Mode; the hook's Tag=5 at stage B's sync
        CHECK(row.now == "C=1");
        CHECK(row.ga == "C=5");
        CHECK(row.otsu == "C=5");
    }
}

template <auto InnerInsert>
void ThreeLevelsSpawn(Registrar& r, bool nested) {
    Data(r);
    InnerSchedules(r);
    if (nested) {
        r.AddSystem<&Spawns600>(B("P", "A", {"X0"}));
        r.AddSystem<&RunsInner>(B("X0", "A"));
        r.AddSystem<&RunsInner2>(In("X1", Zone::B, "Inner", "X"));
        r.AddSystem<InnerInsert>(In("Q", Zone::B, "Inner2", "X"));
    } else {
        r.AddSystem<&Spawns600>(B("P", "A", {"Q"}));
        r.AddSystem<InnerInsert>(B("Q", "A"));
    }
}

TEST_CASE("spike stamp cell C9d: three levels: Tick spawns 600 before X0, Inner2 inserts into 600") {
    const Row row = Table("C9d 3-level forward", &ThreeLevelsSpawn<&InsertsModeInto600>, NoSetup, [](Rig& rig) {
        const Mode* m = rig.world().Get<Mode>(600);
        return "V=" + Opt(m ? &m->m : nullptr) + " dropped=" + std::to_string(rig.world().DroppedMissingEntity()) +
               " fwd=" + std::to_string(NestedSpikeAccess::Forwarded(rig.world()));
    });
    CHECK(row.oneWindow == "V=5 dropped=0 fwd=0");
    CHECK(row.now == "V=none dropped=1 fwd=0");
    CHECK(row.ga == "V=5 dropped=0 fwd=1");  // forwarded from level 2 straight to level 0
    CHECK(row.otsu == row.ga);
}

// ======== C10: the driving System runs Inner k = 0, 1, 3 times; each run twice
TEST_CASE("spike stamp cell C10: Inner run k = 0, 1, 3 times") {
    struct Pair {
        const char* name;
        void (*build)(Registrar&, bool);
        void (*setup)(World&);
        std::string (*observe)(Rig&);
    };
    const Pair pairs[] = {
        {"O", [](Registrar& r, bool n) { Data(r); Before<&InsertsTag1, &InsertsTag2>(r, n); }, [](World& w) { w.Insert(1, Mode{0}); },
         [](Rig& rig) { return TagOf1(rig); }},
        {"N", [](Registrar& r, bool n) { Data(r); Before<&RemovesTag, &InsertsTag9>(r, n); }, [](World& w) { w.Insert(1, Tag{0}); },
         [](Rig& rig) { return TagOf1(rig); }},
        {"P", [](Registrar& r, bool n) { Data(r); Before<&Spawns600, &InsertsModeInto600>(r, n); }, [](World&) {},
         [](Rig& rig) {
             const Mode* m = rig.world().Get<Mode>(600);
             return "V=" + Opt(m ? &m->m : nullptr) + " fwd=" + std::to_string(NestedSpikeAccess::Forwarded(rig.world()));
         }},
    };
    std::string all;
    for (const Pair& pair : pairs) {
        for (const Config* c : {&kNow, &kGa, &kOtsu}) {
            std::string line = std::string(pair.name) + " " + c->name + ":";
            std::vector<std::string> byK;
            for (int k : {0, 1, 3}) {
                InnerRuns() = k;
                const std::string first = Outcome(pair.build, *c, pair.setup, pair.observe);
                const std::string second = Outcome(pair.build, *c, pair.setup, pair.observe);
                CHECK_MESSAGE(first == second, pair.name << " " << c->name << " k=" << k);  // same input, same result
                line += " k=" + std::to_string(k) + "[" + first + "]";
                byK.push_back(first);
            }
            MESSAGE("C10 " << line);
            all += line + "\n";
        }
    }
    InnerRuns() = 1;
    CHECK(all ==
          "O nested(now): k=0[C=1] k=1[C=1] k=3[C=1]\n"
          "O nested+Ga: k=0[C=1] k=1[C=2] k=3[C=2]\n"
          "O nested+Otsu: k=0[C=1] k=1[C=2] k=3[C=2]\n"
          "N nested(now): k=0[C=none] k=1[C=none] k=3[C=none]\n"
          "N nested+Ga: k=0[C=none] k=1[C=9] k=3[C=9]\n"
          "N nested+Otsu: k=0[C=none] k=1[C=9] k=3[C=9]\n"
          "P nested(now): k=0[V=none fwd=0] k=1[V=none fwd=0] k=3[V=none fwd=0]\n"
          "P nested+Ga: k=0[V=none fwd=0] k=1[V=5 fwd=1] k=3[V=5 fwd=3]\n"
          "P nested+Otsu: k=0[V=none fwd=0] k=1[V=5 fwd=1] k=3[V=5 fwd=3]\n");
}

// ======== C11: the forwarded insert: hooks, funnel, and an outer spawn that never happens
SystemResult RequestsA3Into600(CommandsFor<Inserts<ReqA>, Removes<>> c) {
    c.Insert(600, ReqA{3});
    return Ok();
}
SystemResult HookAddReqA(HookCtx ctx) {
    Log().push_back("OnAdd(ReqA," + std::to_string(ctx.Entity()) + ")");
    return Ok();
}
SystemResult HookAddTgt(HookCtx ctx, Query<Read<Tgt>> t) {
    const Tgt* v = t.Get<Tgt>(ctx.Entity());
    Log().push_back("OnAdd(Tgt," + std::to_string(ctx.Entity()) + ")=" + (v ? std::to_string(v->v) : std::string("none")));
    return Ok();
}
SystemResult FailsAfterX() { return Engine::Base::Err(KernelError(KernelErrorCode::Siblings, "spike: fail after X")); }
SystemResult HookSpawns700(HookCtx, SpawnWithId<Bundle<Tag>> spawn) {
    spawn.New(700, Tag{0});
    return Ok();
}
SystemResult InsertsTag7Into700(CommandsFor<Inserts<Tag>, Removes<>> c) {
    c.Insert(700, Tag{7});
    return Ok();
}

TEST_CASE("spike stamp cell C11: the forwarded insert") {
    SUBCASE("(a) OnAdd and the funnel of a forwarded request") {
        const Row row = Table(
            "C11a hooks+funnel",
            [](Registrar& r, bool nested) {
                Data(r);
                FunnelData(r);
                Before<&Spawns600, &RequestsA3Into600>(r, nested);
                if (nested) r.AddSystem<&LogsInnerY>(In("QY", Zone::B, "Inner", "Y"));
                r.AddSystem<&LogsTickB>(B("TB", "B"));
                r.Hook<ReqA, &HookAddReqA>(HookTrigger::OnAdd, {.name = "HA", .zone = Zone::B});
                r.Hook<Tgt, &HookAddTgt>(HookTrigger::OnAdd, {.name = "HT", .zone = Zone::B});
            },
            NoSetup,
            [](Rig& rig) {
                const ReqA* a = rig.world().Get<ReqA>(600);
                const Tgt* t = rig.world().Get<Tgt>(600);
                return "log=[" + Join(Log()) + "] R=" + Opt(a ? &a->x : nullptr) + " T=" + Opt(t ? &t->v : nullptr);
            });
        CHECK(row.oneWindow == "log=[OnAdd(ReqA,600) OnAdd(Tgt,600)=30 tickB] R=3 T=30");
        CHECK(row.now == "log=[innerY tickB] R=none T=none");
        CHECK(row.ga == "log=[innerY OnAdd(ReqA,600) OnAdd(Tgt,600)=30 tickB] R=3 T=30");
        CHECK(row.otsu == row.ga);
    }
    SUBCASE("(b) the outer level fails after the forward: nothing is applied, nothing stays") {
        auto rig = MakeRig([](Registrar& r) {
            Data(r);
            InnerSchedules(r);
            r.AddSystem<&Spawns600>(B("P", "A", {"X"}));
            r.AddSystem<&RunsInner>(B("X", "A", {"F"}));
            r.AddSystem<&FailsAfterX>(B("F", "A"));
            r.AddSystem<&InsertsModeInto600>(In("Q", Zone::B, "Inner", "X"));
        }, false);
        NestedSpikeAccess::SetCellMode(rig->world(), CellMode::Ga);
        const auto result = rig->Run();
        World& w = rig->world();
        const std::string text = std::string(result ? "ok" : "err") + " fwd=" + std::to_string(NestedSpikeAccess::Forwarded(w)) +
                                 " pending=" + std::to_string(NestedSpikeAccess::Pending(w)) + " marks=" +
                                 std::to_string(NestedSpikeAccess::Marks(w)) + " alive(600)=" + std::to_string(w.Alive(600)) +
                                 " dropped=" + std::to_string(w.DroppedMissingEntity());
        MESSAGE("C11b " << text);
        CHECK(text == "err fwd=1 pending=0 marks=0 alive(600)=0 dropped=0");
    }
    SUBCASE("(c) the spawn waits in the outer schedule's hook queue") {
        const Row row = Table(
            "C11c spawn in outer hook queue",
            [](Registrar& r, bool nested) {
                Data(r);
                InnerSchedules(r);
                r.AddSystem<&InsertsMode1>(B("S", "A"));
                if (nested) {
                    r.AddSystem<&RunsInner>(B("X", "B"));
                    r.AddSystem<&InsertsTag7Into700>(In("Q", Zone::B, "Inner", "X"));
                } else {
                    r.AddSystem<&InsertsTag7Into700>(B("Q", "B"));
                }
                r.Hook<Mode, &HookSpawns700>(HookTrigger::OnAdd, {.name = "HS", .zone = Zone::B});
            },
            [](World& w) { w.Insert(1, Tag{0}); },
            [](Rig& rig) {
                const Tag* t = rig.world().Get<Tag>(700);
                return "alive=" + std::to_string(rig.world().Alive(700)) + " Tag=" + Opt(t ? &t->t : nullptr) +
                       " dropped=" + std::to_string(rig.world().DroppedMissingEntity()) +
                       " fwd=" + std::to_string(NestedSpikeAccess::Forwarded(rig.world()));
            });
        CHECK(row.oneWindow == "alive=1 Tag=7 dropped=0 fwd=0");
        CHECK(row.now == "alive=1 Tag=0 dropped=1 fwd=0");
        CHECK(row.ga == "alive=1 Tag=7 dropped=0 fwd=1");
        CHECK(row.otsu == row.ga);
    }
}

// ======== Cost: one Run of Tick; P records n inserts before X, Inner's Q records n inserts
// (same cells: every outer record meets a mark; other cells: marks but no meeting).
int& CostN() {
    static int n = 0;
    return n;
}
bool& CostOverlap() {
    static bool overlap = true;
    return overlap;
}
SystemResult CostP(CommandsFor<Inserts<Tag>, Removes<>> c) {
    for (int e = 1; e <= CostN(); ++e) c.Insert(static_cast<EntityId>(e), Tag{1});
    return Ok();
}
SystemResult CostQ(CommandsFor<Inserts<Tag>, Removes<>> c) {
    const int base = CostOverlap() ? 0 : CostN();
    for (int e = 1; e <= CostN(); ++e) c.Insert(static_cast<EntityId>(base + e), Tag{2});
    return Ok();
}

TEST_CASE("spike stamp cell cost: one Tick with n outer and n inner inserts") {
    for (int n : {100, 10000}) {
        for (bool overlap : {true, false}) {
            for (const Config* c : {&kOneWindow, &kOneWindowGa, &kNow, &kGa, &kOtsu}) {
                CostN() = n;
                CostOverlap() = overlap;
                const bool nested = c->nested;
                auto rig = MakeRig([nested](Registrar& r) { Data(r); Before<&CostP, &CostQ>(r, nested); }, false);
                NestedSpikeAccess::SetCellMode(rig->world(), c->mode);
                for (int e = 1; e <= 2 * n; ++e) rig->world().Insert(static_cast<EntityId>(e), Mode{0});
                for (int warm = 0; warm < 2; ++warm) KERNEL_REQUIRE_RUN_OK(rig->Run());
                std::vector<double> us;
                for (int i = 0; i < 21; ++i) {
                    const auto t0 = std::chrono::steady_clock::now();
                    KERNEL_REQUIRE_RUN_OK(rig->Run());
                    const auto t1 = std::chrono::steady_clock::now();
                    us.push_back(std::chrono::duration<double, std::micro>(t1 - t0).count());
                }
                std::sort(us.begin(), us.end());
                const Tag* t = rig->world().Get<Tag>(1);
                MESSAGE("cost n=" << n << " " << std::string(overlap ? "same-cells" : "other-cells") << " " << std::string(c->name) << ": median "
                                  << us[us.size() / 2] << " us, min " << us.front() << " us; marks peak "
                                  << NestedSpikeAccess::MarksPeak(rig->world()) << "; skipped "
                                  << NestedSpikeAccess::Skipped(rig->world()) << "; Tag(1)=" << (t ? t->t : -1));
            }
        }
    }
    CostN() = 0;
}

} // namespace
