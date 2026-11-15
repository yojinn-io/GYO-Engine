// SPIKE (not for merge): nested schedule with one deferred queue per level,
// stacked on the World (declaration kernel-nested-schedule section 4 item 4).
// Cases A to H of the spike brief; each states the expectation first.
// Verification is off in every case (shortcut: the snapshots are only retaken
// around a nested run, the caller's own writes are not attributed).

#include "WorldTestSupport.hpp"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <string>
#include <vector>

namespace {

using namespace WorldTest;

std::string Join(const std::vector<std::string>& parts) {
    std::string out;
    for (const std::string& part : parts) out += (out.empty() ? "" : " | ") + part;
    return out;
}

ScheduleOptions Plain(std::string name, std::vector<std::string> stages) {
    ScheduleOptions s;
    s.name = std::move(name);
    s.domain = Domain::Fixed;
    s.clock = false;
    s.stages = std::move(stages);
    return s;
}

SystemOptions In(std::string name, Zone zone, std::string schedule, std::string stage, std::vector<std::string> before = {},
                 std::vector<std::string> after = {}) {
    return Sys(std::move(name), zone, {At(std::move(schedule), std::move(stage), std::move(before), std::move(after))});
}

// Test-side switches the captureless Systems read (test code, spec J.1).
struct Knobs {
    bool outerInserts = true;   // case B control
    bool runNested = true;      // case A control ("no nesting")
};
Knobs& K() {
    static Knobs knobs;
    return knobs;
}

bool HasRule(const Engine::Base::Result<void, KernelError>& result, const std::string& rule) {
    if (result) return false;
    for (const KernelError* leaf : result.error().Leaves()) {
        if (leaf->rule == rule) return true;
    }
    return false;
}

// ---- Exclusive Systems that run a schedule

SystemResult RunInner(ExclusiveWorld world) {
    if (!K().runNested) return Ok();
    Log().push_back("X enter depth=" + std::to_string(KeptWorld()->SpikeNestedDepth()));
    auto r = world.RunSchedule("Inner");
    Log().push_back("X back depth=" + std::to_string(KeptWorld()->SpikeNestedDepth()) +
                    " pending=" + std::to_string(KeptWorld()->SpikePendingRecordCount()) + (r ? " ok" : " err"));
    return r;
}
SystemResult RunMid(ExclusiveWorld world) {
    return world.RunSchedule("Mid");
}

// ---- Case A

SystemResult ABefore(SpawnWithId<Bundle<Tag>> spawn, Commands commands) {
    spawn.New(10, Tag{10});
    return commands.Insert(1, Tag{1});
}
SystemResult AAfter(SpawnWithId<Bundle<Tag>> spawn, Commands commands) {
    spawn.New(11, Tag{11});
    return commands.Insert(2, Tag{3});
}
SystemResult AInnerSee1(Query<Read<Tag>> tags) {
    Log().push_back("I1 tags=" + std::to_string(tags.Count()) + " depth=" + std::to_string(KeptWorld()->SpikeNestedDepth()));
    return Ok();
}
SystemResult AInnerSee2(Query<Read<Tag>> tags) {
    Log().push_back("I2 tags=" + std::to_string(tags.Count()));
    return Ok();
}
SystemResult AOuterSee(Query<Read<Tag>> tags) {
    Log().push_back("B tags=" + std::to_string(tags.Count()));
    return Ok();
}

void CaseAData(Registrar& r) {
    Data(r);
    r.Schedule(Plain("Inner", {"I1", "I2"}));
    r.AddSystem<&ABefore>(B("ABefore", "A", {"X"}));
    r.AddSystem<&RunInner>(B("X", "A"));
    r.AddSystem<&AAfter>(B("AAfter", "A", {}, {"X"}));
    r.AddSystem<&AInnerSee1>(In("AInnerSee1", Zone::B, "Inner", "I1"));
    r.AddSystem<&AInnerSee2>(In("AInnerSee2", Zone::B, "Inner", "I2"));
    r.AddSystem<&AOuterSee>(B("AOuterSee", "B"));
}

// ---- Cases B, C, E (Z5 across levels)

SystemResult OuterZoneCInsert(CommandsFor<Inserts<Pos>, Removes<>> commands) {
    if (K().outerInserts) commands.Insert(1, Pos{1});
    return Ok();
}
SystemResult InnerZoneBDespawn(Despawn despawn) {
    return despawn.Entity(1);
}
SystemResult OuterZoneBDespawn(Despawn despawn) {
    return despawn.Entity(1);
}
SystemResult InnerZoneCInsert(CommandsFor<Inserts<Pos>, Removes<>> commands) {
    commands.Insert(1, Pos{5});
    return Ok();
}
SystemResult InnerSeesPos(Query<Read<Pos>> pos) {
    Log().push_back(std::string("I2 pos-on-1=") + (pos.Get<Pos>(1) != nullptr ? "yes" : "no"));
    return Ok();
}

// ---- Case D (an outer hook's record)

SystemResult SpawnVelOn2(SpawnWithId<Bundle<Vel>> spawn) {
    spawn.New(2, Vel{2});
    return Ok();
}
SystemResult ZoneCHookInsertsPos(HookCtx, CommandsFor<Inserts<Pos>, Removes<>> commands) {
    commands.Insert(1, Pos{1});
    return Ok();
}

// ---- Case F (an inner Err: every level's records dropped)

SystemResult FOuterRecords(Commands commands) {
    return commands.Insert(1, Tag{1});
}
SystemResult FInnerSpawnsMode(SpawnWithId<Bundle<Mode>> spawn) {
    spawn.New(4, Mode{4});
    return Ok();
}
SystemResult ZoneBHookInsertsTag(HookCtx, Commands commands) {
    return commands.Insert(3, Tag{30});
}
SystemResult FInnerRecords(Commands commands) {
    return commands.Insert(3, Tag{3});
}
SystemResult FInnerFails(Query<Read<Tag>>) {
    Log().push_back("before Err pending=" + std::to_string(KeptWorld()->SpikePendingRecordCount()) +
                    " depth=" + std::to_string(KeptWorld()->SpikeNestedDepth()));
    return Engine::Base::Err(KernelError(KernelErrorCode::SystemFailed, "the inner System's own Err"));
}

// ---- Case G (outer despawn, inner SpawnWithId of the same id)

SystemResult InnerRespawns(SpawnWithId<Bundle<Tag>> spawn) {
    spawn.New(1, Tag{9});
    return Ok();
}

// ---- Case H (equal planPos and recSeq on both levels)

SystemResult HOuter(Commands commands) {
    return commands.Insert(1, Tag{100});
}
SystemResult HInner(Commands commands) {
    return commands.Insert(1, Tag{200});
}
SystemResult HInnerSee(Query<Read<Tag>> tags) {
    const Tag* tag = tags.Get<Tag>(1);
    Log().push_back("I2 tag-on-1=" + (tag != nullptr ? std::to_string(tag->t) : std::string("none")));
    return Ok();
}

// ---- Extra (window split): outer remove, inner insert of the same cell

SystemResult OuterRemovesTag(Commands commands) {
    return commands.Remove<Tag>(1);
}
SystemResult InnerInsertsTag(Commands commands) {
    return commands.Insert(1, Tag{7});
}

std::uint32_t PositionOf(const Plan& plan, const Registry& registry, const std::string& name) {
    const auto& systems = registry.Frozen();
    static_cast<void>(systems);
    for (std::uint32_t p = 0; p < plan.steps.size(); ++p) {
        if (plan.steps[p].kind == StepKind::System && plan.steps[p].name == name) return p;
    }
    return 0xFFFFFFFFU;
}

struct Fresh {
    Fresh() {
        Log().clear();
        K() = Knobs{};
    }
    ~Fresh() { KeptWorld() = nullptr; }
};

std::unique_ptr<Rig> Make(std::function<void(Registrar&)> build) {
    auto rig = MakeRig(std::move(build), false);
    KeptWorld() = &rig->world();
    return rig;
}

} // namespace

TEST_CASE("nested spike A: outer records stay for the outer sync point; the inner schedule does not see them") {
    Fresh fresh;
    // Expected: I1 and I2 see no Tag (entities 10, 1 not yet applied), depth 1;
    // the outer stage A sync point applies ABefore's and AAfter's records: stage B sees 4 Tags;
    // the World summary equals the run without nesting.
    auto rig = Make(CaseAData);
    rig->world().Insert(1, Mode{0});
    rig->world().Insert(2, Mode{0});
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    CHECK_MESSAGE(Join(Log()) == "X enter depth=0 | I1 tags=0 depth=1 | I2 tags=0 | X back depth=0 pending=2 ok | B tags=4",
                  Join(Log()));
    CHECK(rig->world().Alive(10));
    CHECK(rig->world().Alive(11));
    REQUIRE(rig->world().Get<Tag>(1) != nullptr);
    CHECK(rig->world().Get<Tag>(1)->t == 1);
    REQUIRE(rig->world().Get<Tag>(2) != nullptr);
    CHECK(rig->world().Get<Tag>(2)->t == 3);
    const Fingerprint nested = rig->world().Summary();

    Log().clear();
    K().runNested = false;
    auto control = Make(CaseAData);
    control->world().Insert(1, Mode{0});
    control->world().Insert(2, Mode{0});
    KERNEL_REQUIRE_RUN_OK(control->Run());
    CHECK(Join(Log()) == "B tags=4");
    CHECK(control->world().Summary() == nested);

    SUBCASE("control: one queue for every level (the spike's singleQueue switch): the inner sync point applies the outer records") {
        Log().clear();
        K().runNested = true;
        auto single = Make(CaseAData);
        World::SpikeSwitches s;
        s.singleQueue = true;
        single->world().SpikeSetSwitches(s);
        single->world().Insert(1, Mode{0});
        single->world().Insert(2, Mode{0});
        KERNEL_REQUIRE_RUN_OK(single->Run());
        // (The first version of this control expected pending=1: my miscount; the inner sync point
        // applied every outer record, so the restored window is empty.)
        CHECK_MESSAGE(Join(Log()) == "X enter depth=0 | I1 tags=0 depth=1 | I2 tags=2 | X back depth=0 pending=0 ok | B tags=4",
                      Join(Log()));
    }
}

TEST_CASE("nested spike A2: case A with access verification on (snapshots retaken around the nested run)") {
    Fresh fresh;
    auto rig = MakeRig(CaseAData, true);
    KeptWorld() = &rig->world();
    rig->world().Insert(1, Mode{0});
    rig->world().Insert(2, Mode{0});
    const auto result = rig->Run();
    CHECK_MESSAGE(static_cast<bool>(result), Text(result));
    CHECK_MESSAGE(Join(Log()) == "X enter depth=0 | I1 tags=0 depth=1 | I2 tags=0 | X back depth=0 pending=2 ok | B tags=4",
                  Join(Log()));
}

TEST_CASE("nested spike B: an outer zone C insert and an inner zone B despawn of the same entity: Z5 at the inner sync point") {
    Fresh fresh;
    auto build = [](Registrar& r) {
        Data(r);
        r.Schedule(Plain("Inner", {"I1"}));
        r.AddSystem<&OuterZoneCInsert>(C("OuterZoneCInsert", "A", {"X"}));
        r.AddSystem<&RunInner>(B("X", "A"));
        r.AddSystem<&InnerZoneBDespawn>(In("InnerZoneBDespawn", Zone::B, "Inner", "I1"));
    };
    SUBCASE("expected: Z5 from the inner sync point, entity 1 not despawned") {
        auto rig = Make(build);
        rig->world().Insert(1, Tag{1});
        const auto result = rig->Run();
        CHECK(HasCode(result, KernelErrorCode::ZoneCDespawn));
        CHECK(HasRule(result, "Z5"));
        CHECK_MESSAGE((!result || result.error().Text().find("schedule 'Inner'") != std::string::npos), Text(result));
        CHECK(rig->world().Alive(1));
        MESSAGE("B error text:\n" << Text(result));
        MESSAGE("B handler calls: " << rig->recorded.size());
    }
    SUBCASE("control: no outer record: entity 1 despawned, Ok") {
        K().outerInserts = false;
        auto rig = Make(build);
        rig->world().Insert(1, Tag{1});
        KERNEL_REQUIRE_RUN_OK(rig->Run());
        CHECK_FALSE(rig->world().Alive(1));
    }
    SUBCASE("mutation: the recheck ignores the outer levels: silent despawn, the zone C insert dropped") {
        auto rig = Make(build);
        World::SpikeSwitches s;
        s.z5IgnoresOuter = true;
        rig->world().SpikeSetSwitches(s);
        rig->world().Insert(1, Tag{1});
        const auto result = rig->Run();
        CHECK(static_cast<bool>(result));
        CHECK_FALSE(rig->world().Alive(1));
        CHECK(rig->world().DroppedMissingEntity() == 1);
    }
}

TEST_CASE("nested spike C: three levels: the zone C insert is on the outermost level") {
    Fresh fresh;
    auto build = [](Registrar& r) {
        Data(r);
        r.Schedule(Plain("Mid", {"M1"}));
        r.Schedule(Plain("Inner", {"I1"}));
        r.AddSystem<&OuterZoneCInsert>(C("OuterZoneCInsert", "A", {"X1"}));
        r.AddSystem<&RunMid>(B("X1", "A"));
        r.AddSystem<&RunInner>(In("X2", Zone::B, "Mid", "M1"));
        r.AddSystem<&InnerZoneBDespawn>(In("InnerZoneBDespawn", Zone::B, "Inner", "I1"));
    };
    SUBCASE("expected: Z5, entity 1 not despawned") {
        auto rig = Make(build);
        rig->world().Insert(1, Tag{1});
        const auto result = rig->Run();
        CHECK(HasCode(result, KernelErrorCode::ZoneCDespawn));
        CHECK(rig->world().Alive(1));
        CHECK_MESSAGE(Join(Log()) == "X enter depth=1 | X back depth=1 pending=0 err", Join(Log()));
    }
    SUBCASE("mutation: only the nearest outer level: silent despawn") {
        auto rig = Make(build);
        World::SpikeSwitches s;
        s.z5NearestOnly = true;
        rig->world().SpikeSetSwitches(s);
        rig->world().Insert(1, Tag{1});
        const auto result = rig->Run();
        CHECK(static_cast<bool>(result));
        CHECK_FALSE(rig->world().Alive(1));
    }
}

TEST_CASE("nested spike D: the zone C insert is in the outer schedule's hook queue") {
    Fresh fresh;
    auto build = [](Registrar& r) {
        Data(r);
        r.Schedule(Plain("Inner", {"I1"}));
        r.AddSystem<&SpawnVelOn2>(C("SpawnVelOn2", "A"));
        r.Hook<Vel, &ZoneCHookInsertsPos>(HookTrigger::OnAdd, {.name = "ZoneCHookInsertsPos", .zone = Zone::C});
        r.AddSystem<&RunInner>(B("X", "B"));
        r.AddSystem<&InnerZoneBDespawn>(In("InnerZoneBDespawn", Zone::B, "Inner", "I1"));
    };
    SUBCASE("expected: Z5, entity 1 not despawned") {
        auto rig = Make(build);
        rig->world().Insert(1, Tag{1});
        const auto result = rig->Run();
        CHECK(HasCode(result, KernelErrorCode::ZoneCDespawn));
        CHECK(rig->world().Alive(1));
        // Before the inner run the outer hook queue holds the hook's insert.
        CHECK_MESSAGE(Join(Log()).find("X enter depth=0") != std::string::npos, Join(Log()));
    }
    SUBCASE("mutation: the recheck ignores the outer hook queues: silent despawn") {
        auto rig = Make(build);
        World::SpikeSwitches s;
        s.z5IgnoresOuterHookQueues = true;
        rig->world().SpikeSetSwitches(s);
        rig->world().Insert(1, Tag{1});
        const auto result = rig->Run();
        CHECK(static_cast<bool>(result));
        CHECK_FALSE(rig->world().Alive(1));
        CHECK(rig->world().DroppedMissingEntity() == 1);
    }
}

TEST_CASE("nested spike E: an outer zone B despawn and an inner zone C insert: Z5 at the outer sync point") {
    Fresh fresh;
    SUBCASE("nested: the inner sync point applies Pos; the outer recheck finds the zone C column") {
        auto rig = Make([](Registrar& r) {
            Data(r);
            r.Schedule(Plain("Inner", {"I1", "I2"}));
            r.AddSystem<&OuterZoneBDespawn>(B("OuterZoneBDespawn", "A", {"X"}));
            r.AddSystem<&RunInner>(B("X", "A"));
            r.AddSystem<&InnerZoneCInsert>(In("InnerZoneCInsert", Zone::C, "Inner", "I1"));
            r.AddSystem<&InnerSeesPos>(In("InnerSeesPos", Zone::B, "Inner", "I2"));
        });
        rig->world().Insert(1, Tag{1});
        const auto result = rig->Run();
        CHECK(HasCode(result, KernelErrorCode::ZoneCDespawn));
        CHECK_MESSAGE((!result && result.error().Text().find("schedule 'Tick'") != std::string::npos), Text(result));
        CHECK_MESSAGE((!result && result.error().Text().find("it has zone C component 'Pos'") != std::string::npos), Text(result));
        CHECK(rig->world().Alive(1));
        CHECK(rig->world().Get<Pos>(1) != nullptr);
        CHECK_MESSAGE(Join(Log()).find("I2 pos-on-1=yes") != std::string::npos, Join(Log()));
        MESSAGE("E nested error text:\n" << Text(result));
    }
    SUBCASE("not nested (same window): Z5 with the same-window message") {
        auto rig = Make([](Registrar& r) {
            Data(r);
            r.AddSystem<&OuterZoneBDespawn>(B("OuterZoneBDespawn", "A"));
            r.AddSystem<&InnerZoneCInsert>(C("InnerZoneCInsert", "A", {}, {"OuterZoneBDespawn"}));
        });
        rig->world().Insert(1, Tag{1});
        const auto result = rig->Run();
        CHECK(HasCode(result, KernelErrorCode::ZoneCDespawn));
        CHECK(rig->world().Get<Pos>(1) == nullptr);
        MESSAGE("E not-nested error text:\n" << Text(result));
    }
}

namespace {
void CaseFData(Registrar& r) {
    Data(r);
    r.Schedule(Plain("Inner", {"I0", "I1"}));
    r.AddSystem<&SpawnVelOn2>(C("SpawnVelOn2", "A"));  // its hook fills Tick's hook queue at stage A's sync point
    r.Hook<Vel, &ZoneCHookInsertsPos>(HookTrigger::OnAdd, {.name = "ZoneCHookInsertsPos", .zone = Zone::C});
    r.AddSystem<&FOuterRecords>(B("FOuterRecords", "B", {"X"}));
    r.AddSystem<&RunInner>(B("X", "B"));
    r.AddSystem<&FInnerSpawnsMode>(In("FInnerSpawnsMode", Zone::B, "Inner", "I0"));  // its hook fills Inner's hook queue
    r.Hook<Mode, &ZoneBHookInsertsTag>(HookTrigger::OnAdd, {.name = "ZoneBHookInsertsTag", .zone = Zone::B});
    r.AddSystem<&FInnerRecords>(In("FInnerRecords", Zone::B, "Inner", "I1", {"FInnerFails"}));
    r.AddSystem<&FInnerFails>(In("FInnerFails", Zone::B, "Inner", "I1"));
}
} // namespace

TEST_CASE("nested spike F: an inner Err: every level's records and every hook queue are empty") {
    Fresh fresh;
    SUBCASE("expected") {
        auto rig = Make(CaseFData);
        rig->world().Insert(1, Tag{0});
        rig->world().Insert(3, Tag{0});
        const auto result = rig->Run();
        CHECK(HasCode(result, KernelErrorCode::SystemFailed));
        CHECK(rig->world().State() == WorldState::Interrupted);
        // Before the Err: Tick's hook queue (Pos into 1), the saved outer window (Tag into 1),
        // Inner's hook queue (Tag into 3) and the inner window (Tag into 3).
        CHECK_MESSAGE(Join(Log()) == "X enter depth=0 | before Err pending=4 depth=1 | X back depth=0 pending=0 err", Join(Log()));
        CHECK(rig->world().SpikePendingRecordCount() == 0);
        CHECK(rig->world().SpikeNestedDepth() == 0);
        MESSAGE("F handler calls: " << rig->recorded.size());
    }
    SUBCASE("mutation: DiscardDeferred keeps the saved outer windows: seen inside the caller, not from outside") {
        auto rig = Make(CaseFData);
        World::SpikeSwitches s;
        s.discardKeepsOuter = true;
        rig->world().SpikeSetSwitches(s);
        rig->world().Insert(1, Tag{0});
        rig->world().Insert(3, Tag{0});
        const auto result = rig->Run();
        CHECK(HasCode(result, KernelErrorCode::SystemFailed));
        CHECK_MESSAGE(Join(Log()) == "X enter depth=0 | before Err pending=4 depth=1 | X back depth=0 pending=1 err", Join(Log()));
        // From outside: the outer Fail discards again, so the mutant is not visible here.
        CHECK(rig->world().SpikePendingRecordCount() == 0);
    }
}

namespace {
void CaseGData(Registrar& r) {
    Data(r);
    r.Schedule(Plain("Inner", {"I1"}));
    r.AddSystem<&OuterZoneBDespawn>(B("OuterZoneBDespawn", "A", {"X"}));
    r.AddSystem<&RunInner>(B("X", "A"));
    r.AddSystem<&InnerRespawns>(In("InnerRespawns", Zone::B, "Inner", "I1"));
}
} // namespace

TEST_CASE("nested spike G: an outer despawn and an inner SpawnWithId of the same id") {
    Fresh fresh;
    SUBCASE("as is: the 'alive, not despawned' GYO_ASSERT") {
        auto rig = Make(CaseGData);
        rig->world().Insert(1, Tag{1});
        GYO_CHECK_ASSERTS(rig->Run());
        CHECK(rig->world().State() == WorldState::Interrupted);
    }
    SUBCASE("with the spike's check: an Err from the inner sync point, nothing applied") {
        auto rig = Make(CaseGData);
        World::SpikeSwitches s;
        s.respawnErr = true;
        rig->world().SpikeSetSwitches(s);
        rig->world().Insert(1, Tag{1});
        const auto result = rig->Run();
        CHECK(HasCode(result, KernelErrorCode::SpikeNestedRespawn));
        CHECK_MESSAGE((!result && result.error().Text().find("schedule 'Inner'") != std::string::npos), Text(result));
        CHECK(rig->world().Alive(1));
        REQUIRE(rig->world().Get<Tag>(1) != nullptr);
        CHECK(rig->world().Get<Tag>(1)->t == 1);
    }
    SUBCASE("not nested (same window): despawn then spawn, legal") {
        auto rig = Make([](Registrar& r) {
            Data(r);
            r.AddSystem<&OuterZoneBDespawn>(B("OuterZoneBDespawn", "A"));
            r.AddSystem<&InnerRespawns>(B("InnerRespawns", "A", {}, {"OuterZoneBDespawn"}));
        });
        rig->world().Insert(1, Tag{1});
        KERNEL_REQUIRE_RUN_OK(rig->Run());
        CHECK(rig->world().Alive(1));
        REQUIRE(rig->world().Get<Tag>(1) != nullptr);
        CHECK(rig->world().Get<Tag>(1)->t == 9);
    }
    SUBCASE("extra: the id is not alive: nested, the outer despawn kills the inner spawn (silent)") {
        auto rig = Make(CaseGData);
        rig->world().Insert(5, Tag{5});  // entity 1 not alive
        const auto result = rig->Run();
        CHECK(static_cast<bool>(result));
        MESSAGE("G extra nested: alive(1)=" << rig->world().Alive(1) << " result=" << Text(result));
        CHECK_FALSE(rig->world().Alive(1));  // observed: despawned at the outer sync point
    }
    SUBCASE("extra: the id is not alive: with the spike's check (no alive condition): an Err") {
        auto rig = Make(CaseGData);
        World::SpikeSwitches s;
        s.respawnErr = true;
        rig->world().SpikeSetSwitches(s);
        rig->world().Insert(5, Tag{5});
        const auto result = rig->Run();
        CHECK(HasCode(result, KernelErrorCode::SpikeNestedRespawn));
        CHECK_FALSE(rig->world().Alive(1));
    }
    SUBCASE("extra: the id is not alive: not nested, the spawn survives") {
        auto rig = Make([](Registrar& r) {
            Data(r);
            r.AddSystem<&OuterZoneBDespawn>(B("OuterZoneBDespawn", "A"));
            r.AddSystem<&InnerRespawns>(B("InnerRespawns", "A", {}, {"OuterZoneBDespawn"}));
        });
        rig->world().Insert(5, Tag{5});
        KERNEL_REQUIRE_RUN_OK(rig->Run());
        CHECK(rig->world().Alive(1));
    }
}

namespace {
void CaseHData(Registrar& r) {
    Data(r);
    r.Schedule(Plain("Inner", {"I1", "I2"}));
    r.AddSystem<&HOuter>(B("HOuter", "A", {"X"}));
    r.AddSystem<&RunInner>(B("X", "A"));
    r.AddSystem<&HInner>(In("HInner", Zone::B, "Inner", "I1"));
    r.AddSystem<&HInnerSee>(In("HInnerSee", Zone::B, "Inner", "I2"));
}
} // namespace

TEST_CASE("nested spike H: equal (planPos, recSeq) on two levels: no key assert, each applied at its own sync point") {
    Fresh fresh;
    auto rig = Make(CaseHData);
    const Plan* tick = rig->built.registry->Frozen().PlanOf("Tick");
    const Plan* inner = rig->built.registry->Frozen().PlanOf("Inner");
    REQUIRE(tick != nullptr);
    REQUIRE(inner != nullptr);
    const std::uint32_t outerPos = PositionOf(*tick, *rig->built.registry, "HOuter");
    const std::uint32_t innerPos = PositionOf(*inner, *rig->built.registry, "HInner");
    REQUIRE(outerPos == innerPos);  // both records: (planPos, recSeq) = (outerPos, 0)
    rig->world().Insert(1, Tag{0});
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    CHECK_MESSAGE(Join(Log()).find("I2 tag-on-1=200") != std::string::npos, Join(Log()));
    REQUIRE(rig->world().Get<Tag>(1) != nullptr);
    CHECK(rig->world().Get<Tag>(1)->t == 100);

    SUBCASE("control: one queue for every level: the unique-key GYO_ASSERT") {
        auto single = Make(CaseHData);
        World::SpikeSwitches s;
        s.singleQueue = true;
        single->world().SpikeSetSwitches(s);
        single->world().Insert(1, Tag{0});
        GYO_CHECK_ASSERTS(single->Run());
    }
}

namespace {
void CaseSplitData(Registrar& r) {
    Data(r);
    r.Schedule(Plain("Inner", {"I1"}));
    r.AddSystem<&OuterRemovesTag>(B("OuterRemovesTag", "A", {"X"}));
    r.AddSystem<&RunInner>(B("X", "A"));
    r.AddSystem<&InnerInsertsTag>(In("InnerInsertsTag", Zone::B, "Inner", "I1"));
}
} // namespace

TEST_CASE("nested spike extra: an outer remove and an inner insert of the same cell: the order of F.2 is reversed") {
    Fresh fresh;
    SUBCASE("nested: inner insert first, outer remove later: no Tag") {
        auto rig = Make(CaseSplitData);
        rig->world().Insert(1, Tag{0});
        KERNEL_REQUIRE_RUN_OK(rig->Run());
        MESSAGE("split nested: Tag on 1 = " << (rig->world().Get<Tag>(1) ? std::to_string(rig->world().Get<Tag>(1)->t) : "none"));
        CHECK(rig->world().Get<Tag>(1) == nullptr);
    }
    SUBCASE("not nested (same window): remove then insert: Tag 7") {
        auto rig = Make([](Registrar& r) {
            Data(r);
            r.AddSystem<&OuterRemovesTag>(B("OuterRemovesTag", "A"));
            r.AddSystem<&InnerInsertsTag>(B("InnerInsertsTag", "A", {}, {"OuterRemovesTag"}));
        });
        rig->world().Insert(1, Tag{0});
        KERNEL_REQUIRE_RUN_OK(rig->Run());
        REQUIRE(rig->world().Get<Tag>(1) != nullptr);
        CHECK(rig->world().Get<Tag>(1)->t == 7);
    }
}

// ---- Rough cost (skipped by default; run with --no-skip --test-case="nested spike cost*")

namespace {

struct CostKnobs {
    std::uint32_t n = 0;
    std::uint32_t reps = 0;
    std::string inner;
    std::vector<double> ns;
};
CostKnobs& CK() {
    static CostKnobs knobs;
    return knobs;
}

SystemResult CostFill(CommandsFor<Inserts<Pos>, Removes<>> commands) {
    for (std::uint32_t i = 0; i < CK().n; ++i) commands.Insert(100000 + i, Pos{static_cast<std::int32_t>(i)});
    return Ok();
}
SystemResult CostRun(ExclusiveWorld world) {
    for (std::uint32_t i = 0; i < CK().reps; ++i) {
        const auto t0 = std::chrono::steady_clock::now();
        auto r = world.RunSchedule(CK().inner);
        const auto t1 = std::chrono::steady_clock::now();
        if (!r) return r;
        CK().ns.push_back(static_cast<double>(std::chrono::duration_cast<std::chrono::nanoseconds>(t1 - t0).count()));
    }
    return Ok();
}
SystemResult CostNoop(Query<Read<Tag>>) { return Ok(); }
SystemResult CostDespawn(Despawn despawn) { return despawn.Entity(999999); }

double Median(std::vector<double> v) {
    std::sort(v.begin(), v.end());
    return v.empty() ? 0.0 : v[v.size() / 2];
}

} // namespace

TEST_CASE("nested spike cost: entering and leaving a nested run, and the Z5 recheck over the stack" * doctest::skip()) {
    for (const std::string& inner : {std::string("CostEmpty"), std::string("CostZ5")}) {
        for (const std::uint32_t n : {0U, 100U, 10000U}) {
            std::vector<double> medians;
            for (int trial = 0; trial < 5; ++trial) {
                CK() = CostKnobs{n, 200, inner, {}};
                auto rig = MakeRig([](Registrar& r) {
                    Data(r);
                    r.Schedule(Plain("CostEmpty", {"E1"}));
                    r.Schedule(Plain("CostZ5", {"Z1"}));
                    r.AddSystem<&CostFill>(C("CostFill", "A", {"X"}));
                    r.AddSystem<&CostRun>(B("X", "A"));
                    r.AddSystem<&CostNoop>(In("CostNoop", Zone::B, "CostEmpty", "E1"));
                    r.AddSystem<&CostDespawn>(In("CostDespawn", Zone::B, "CostZ5", "Z1"));
                }, false);
                KERNEL_REQUIRE_RUN_OK(rig->Run());
                medians.push_back(Median(CK().ns));
            }
            MESSAGE("COST inner=" << inner << " N=" << n << " median-of-5-trials(median of 200 nested runs) ns="
                                  << Median(medians));
        }
    }
}

// =====================================================================
// Cases J to T (added by the coordinator from the read-only scan
// scan-c-assumptions-opus.md). Each records the nested result as observed and
// the same-window result (no nesting, both Systems in one stage) beside it.
// =====================================================================

namespace {

struct AReq { std::int32_t v; };     // a request of Tgt (lower ComponentId)
struct BReq { std::int32_t v; };     // another request of Tgt
struct Tgt { std::int32_t v; };      // the funnel's target

Tgt TgtFromA(const AReq& r) { return Tgt{r.v * 10}; }
Tgt TgtFromB(const BReq& r) { return Tgt{r.v * 100}; }

std::string ValueText(const World& world, EntityId e, int which) {
    World& w = const_cast<World&>(world);
    if (which == 0) { const Tgt* t = w.Get<Tgt>(e); return t ? std::to_string(t->v) : "none"; }
    if (which == 1) { const AReq* t = w.Get<AReq>(e); return t ? std::to_string(t->v) : "none"; }
    const Tag* t = w.Get<Tag>(e);
    return t ? std::to_string(t->t) : "none";
}

SystemResult HookOnAddTgt(HookCtx ctx, Query<Read<Tgt>> t) {
    const Tgt* v = t.Get<Tgt>(ctx.Entity());
    Log().push_back("OnAdd(Tgt)=" + (v ? std::to_string(v->v) : std::string("none")) +
                    " depth=" + std::to_string(KeptWorld()->SpikeNestedDepth()));
    return Ok();
}

void FunnelData(Registrar& r) {
    Data(r);
    r.Component<AReq>({.name = "AReq", .zone = Zone::B, .writePolicy = WritePolicy::Shared});
    r.Component<BReq>({.name = "BReq", .zone = Zone::B, .writePolicy = WritePolicy::Shared});
    r.Component<Tgt>({.name = "Tgt", .zone = Zone::B});
    r.InitialValue<Tgt, &TgtFromA>();
    r.InitialValue<Tgt, &TgtFromB>();
    r.Hook<Tgt, &HookOnAddTgt>(HookTrigger::OnAdd, {.name = "HookOnAddTgt", .zone = Zone::B});
    r.Schedule(Plain("Inner", {"I1", "I2"}));
}

SystemResult OuterReqA3(Commands c) { return c.Insert(1, AReq{3}); }
SystemResult InnerReqA5(Commands c) { return c.Insert(1, AReq{5}); }
SystemResult InnerReqB4(Commands c) { return c.Insert(1, BReq{4}); }
SystemResult InnerTgt7(CommandsFor<Inserts<Tgt>, Removes<>> c) {
    c.Insert(1, Tgt{7});
    return Ok();
}
SystemResult ReadTgtI1(Query<Read<Tgt>> t) {
    Log().push_back("I1 Tgt=" + (t.Get<Tgt>(1) ? std::to_string(t.Get<Tgt>(1)->v) : std::string("none")));
    return Ok();
}
SystemResult ReadTgtI2(Query<Read<Tgt>> t) {
    Log().push_back("I2 Tgt=" + (t.Get<Tgt>(1) ? std::to_string(t.Get<Tgt>(1)->v) : std::string("none")));
    return Ok();
}

// Nested: Outer before X in Tick stage A, InnerFn in Inner I1 (readers in I1 and I2).
// Same window: Outer then InnerFn, both in Tick stage A.
template <auto Outer, auto InnerFn>
std::unique_ptr<Rig> FunnelRig(bool nested, bool readers) {
    return Make([nested, readers](Registrar& r) {
        FunnelData(r);
        if (nested) {
            r.AddSystem<Outer>(B("Outer", "A", {"X"}));
            r.AddSystem<&RunInner>(B("X", "A"));
            r.AddSystem<InnerFn>(In("InnerFn", Zone::B, "Inner", "I1", {}, readers ? std::vector<std::string>{"ReadTgtI1"} : std::vector<std::string>{}));
            if (readers) {
                r.AddSystem<&ReadTgtI1>(In("ReadTgtI1", Zone::B, "Inner", "I1"));
                r.AddSystem<&ReadTgtI2>(In("ReadTgtI2", Zone::B, "Inner", "I2"));
            }
        } else {
            r.AddSystem<Outer>(B("Outer", "A"));
            r.AddSystem<InnerFn>(B("InnerFn", "A", {}, {"Outer"}));
        }
    });
}

SystemResult NoopB(Query<Read<Mode>>) { return Ok(); }

} // namespace

TEST_CASE("nested spike J: funnel 1: an outer request; the inner schedule reads the target") {
    Fresh fresh;
    // Expected: the inner schedule never sees Tgt; the outer sync point fills Tgt = 30.
    auto rig = FunnelRig<&OuterReqA3, &NoopB>(true, true);
    rig->world().Insert(1, Mode{0});
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    MESSAGE("J nested log: " << Join(Log()) << " | final Tgt=" << ValueText(rig->world(), 1, 0));
    CHECK(Join(Log()).find("I1 Tgt=none") != std::string::npos);
    CHECK(Join(Log()).find("I2 Tgt=none") != std::string::npos);
    CHECK(Join(Log()).find("OnAdd(Tgt)=30 depth=0") != std::string::npos);
    CHECK(ValueText(rig->world(), 1, 0) == "30");
    Log().clear();
    auto same = FunnelRig<&OuterReqA3, &NoopB>(false, false);
    same->world().Insert(1, Mode{0});
    KERNEL_REQUIRE_RUN_OK(same->Run());
    MESSAGE("J same window log: " << Join(Log()) << " | final Tgt=" << ValueText(same->world(), 1, 0));
    CHECK(ValueText(same->world(), 1, 0) == "30");
}

TEST_CASE("nested spike K: funnel 2: an outer request; the inner schedule inserts the target explicitly") {
    Fresh fresh;
    // Expected: Tgt = 7; OnAdd(Tgt) once, at the inner sync point (depth 1), seeing 7.
    auto rig = FunnelRig<&OuterReqA3, &InnerTgt7>(true, true);
    rig->world().Insert(1, Mode{0});
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    MESSAGE("K nested log: " << Join(Log()) << " | final Tgt=" << ValueText(rig->world(), 1, 0));
    CHECK(ValueText(rig->world(), 1, 0) == "7");
    CHECK(std::count_if(Log().begin(), Log().end(), [](const std::string& s) { return s.rfind("OnAdd", 0) == 0; }) == 1);
    CHECK(Join(Log()).find("OnAdd(Tgt)=7 depth=1") != std::string::npos);
    Log().clear();
    auto same = FunnelRig<&OuterReqA3, &InnerTgt7>(false, false);
    same->world().Insert(1, Mode{0});
    KERNEL_REQUIRE_RUN_OK(same->Run());
    MESSAGE("K same window log: " << Join(Log()) << " | final Tgt=" << ValueText(same->world(), 1, 0));
}

TEST_CASE("nested spike L: funnel 3: outer AReq=3, inner AReq=5 (record what happens)") {
    Fresh fresh;
    auto rig = FunnelRig<&OuterReqA3, &InnerReqA5>(true, false);
    rig->world().Insert(1, Mode{0});
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    const std::string nested = "AReq=" + ValueText(rig->world(), 1, 1) + " Tgt=" + ValueText(rig->world(), 1, 0);
    MESSAGE("L nested: " << nested << " log: " << Join(Log()));
    Log().clear();
    auto same = FunnelRig<&OuterReqA3, &InnerReqA5>(false, false);
    same->world().Insert(1, Mode{0});
    KERNEL_REQUIRE_RUN_OK(same->Run());
    const std::string flat = "AReq=" + ValueText(same->world(), 1, 1) + " Tgt=" + ValueText(same->world(), 1, 0);
    MESSAGE("L same window: " << flat << " log: " << Join(Log()));
    CHECK(nested == "AReq=3 Tgt=50");  // the scan's prediction
    CHECK(flat == "AReq=5 Tgt=50");
}

TEST_CASE("nested spike M: funnel 4: outer AReq (lower id), inner BReq, both requests of Tgt") {
    Fresh fresh;
    auto rig = FunnelRig<&OuterReqA3, &InnerReqB4>(true, false);
    const ComponentId a = Detail::ComponentIdOf(rig->world(), KeyOf<AReq>());
    const ComponentId b = Detail::ComponentIdOf(rig->world(), KeyOf<BReq>());
    REQUIRE(a < b);
    rig->world().Insert(1, Mode{0});
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    MESSAGE("M nested: Tgt=" << ValueText(rig->world(), 1, 0) << " log: " << Join(Log()));
    CHECK(ValueText(rig->world(), 1, 0) == "400");  // the scan's prediction: BReq decides
    Log().clear();
    auto same = FunnelRig<&OuterReqA3, &InnerReqB4>(false, false);
    same->world().Insert(1, Mode{0});
    KERNEL_REQUIRE_RUN_OK(same->Run());
    MESSAGE("M same window: Tgt=" << ValueText(same->world(), 1, 0) << " log: " << Join(Log()));
    CHECK(ValueText(same->world(), 1, 0) == "30");
}

// N is the extra case above (outer remove, inner insert); its same-window control is there too.

namespace {
SystemResult OuterTag1(Commands c) { return c.Insert(1, Tag{1}); }
SystemResult InnerTag2(Commands c) { return c.Insert(1, Tag{2}); }
template <auto Outer, auto InnerFn>
std::unique_ptr<Rig> PairRig(bool nested) {
    return Make([nested](Registrar& r) {
        Data(r);
        r.Schedule(Plain("Inner", {"I1"}));
        if (nested) {
            r.AddSystem<Outer>(B("Outer", "A", {"X"}));
            r.AddSystem<&RunInner>(B("X", "A"));
            r.AddSystem<InnerFn>(In("InnerFn", Zone::B, "Inner", "I1"));
        } else {
            r.AddSystem<Outer>(B("Outer", "A"));
            r.AddSystem<InnerFn>(B("InnerFn", "A", {}, {"Outer"}));
        }
    });
}
} // namespace

TEST_CASE("nested spike O: insert against insert: outer Tag=1, inner Tag=2") {
    Fresh fresh;
    auto rig = PairRig<&OuterTag1, &InnerTag2>(true);
    rig->world().Insert(1, Mode{0});
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    auto same = PairRig<&OuterTag1, &InnerTag2>(false);
    same->world().Insert(1, Mode{0});
    KERNEL_REQUIRE_RUN_OK(same->Run());
    MESSAGE("O nested Tag=" << ValueText(rig->world(), 1, 2) << " ; same window Tag=" << ValueText(same->world(), 1, 2));
    CHECK(ValueText(rig->world(), 1, 2) == "1");
    CHECK(ValueText(same->world(), 1, 2) == "2");
}

namespace {
SystemResult OuterAllots(Spawn<Bundle<Tag>> spawn, ResMut<Out> out) {
    auto id = spawn.New(Tag{1});
    if (!id) return Engine::Base::Err(std::move(id).error());
    out->value = static_cast<std::int64_t>(*id);
    return Ok();
}
SystemResult OuterSpawnsWithId(SpawnWithId<Bundle<Tag>> spawn, ResMut<Out> out) {
    spawn.New(700, Tag{1});
    out->value = 700;
    return Ok();
}
SystemResult InnerInsertsModeIntoOut(Res<Out> out, CommandsFor<Inserts<Mode>, Removes<>> c) {
    c.Insert(static_cast<EntityId>((*out).value), Mode{9});
    return Ok();
}
template <auto Outer>
std::unique_ptr<Rig> SpawnRig(bool nested, bool allotter) {
    auto rig = Make([nested, allotter](Registrar& r) {
        Data(r, allotter);
        r.Schedule(Plain("Inner", {"I1"}));
        if (nested) {
            r.AddSystem<Outer>(B("Outer", "A", {"X"}));
            r.AddSystem<&RunInner>(B("X", "A"));
            r.AddSystem<&InnerInsertsModeIntoOut>(In("InnerFn", Zone::B, "Inner", "I1"));
        } else {
            r.AddSystem<Outer>(B("Outer", "A"));
            r.AddSystem<&InnerInsertsModeIntoOut>(B("InnerFn", "A", {}, {"Outer"}));
        }
    });
    rig->world().SetResource(Out{0});
    if (allotter) rig->world().SetResource(RangeAllotter::Of(1000, 2000));
    return rig;
}
std::string SpawnResult(Rig& rig) {
    const auto id = static_cast<EntityId>(rig.world().Resource<Out>()->value);
    return "N=" + std::to_string(id) + " alive=" + std::to_string(rig.world().Alive(id)) +
           " Mode=" + std::string(rig.world().Get<Mode>(id) ? "yes" : "no") +
           " dropped=" + std::to_string(rig.world().DroppedMissingEntity());
}
} // namespace

TEST_CASE("nested spike P: an inner insert into an entity the outer level spawned but has not applied") {
    Fresh fresh;
    SUBCASE("allotter Spawn") {
        auto rig = SpawnRig<&OuterAllots>(true, true);
        KERNEL_REQUIRE_RUN_OK(rig->Run());
        auto same = SpawnRig<&OuterAllots>(false, true);
        KERNEL_REQUIRE_RUN_OK(same->Run());
        MESSAGE("P allotter nested: " << SpawnResult(*rig) << " ; same window: " << SpawnResult(*same));
        CHECK(SpawnResult(*rig) == "N=1000 alive=1 Mode=no dropped=1");
        CHECK(SpawnResult(*same) == "N=1000 alive=1 Mode=yes dropped=0");
    }
    SUBCASE("SpawnWithId") {
        auto rig = SpawnRig<&OuterSpawnsWithId>(true, false);
        KERNEL_REQUIRE_RUN_OK(rig->Run());
        auto same = SpawnRig<&OuterSpawnsWithId>(false, false);
        KERNEL_REQUIRE_RUN_OK(same->Run());
        MESSAGE("P SpawnWithId nested: " << SpawnResult(*rig) << " ; same window: " << SpawnResult(*same));
        CHECK(SpawnResult(*rig) == "N=700 alive=1 Mode=no dropped=1");
        CHECK(SpawnResult(*same) == "N=700 alive=1 Mode=yes dropped=0");
    }
}

namespace {
SystemResult HookAddTagQ(HookCtx) { Log().push_back("OnAdd(Tag)"); return Ok(); }
SystemResult HookRemoveTagQ(HookCtx) { Log().push_back("OnRemove(Tag)"); return Ok(); }
SystemResult HookRemoveModeQ(HookCtx) { Log().push_back("OnRemove(Mode)"); return Ok(); }
SystemResult InnerTag5(Commands c) { return c.Insert(1, Tag{5}); }
template <auto Outer, auto InnerFn>
std::unique_ptr<Rig> HookedPairRig(bool nested) {
    return Make([nested](Registrar& r) {
        Data(r);
        r.Schedule(Plain("Inner", {"I1"}));
        r.Hook<Tag, &HookAddTagQ>(HookTrigger::OnAdd, {.name = "HookAddTagQ", .zone = Zone::B});
        r.Hook<Tag, &HookRemoveTagQ>(HookTrigger::OnRemove, {.name = "HookRemoveTagQ", .zone = Zone::B});
        r.Hook<Mode, &HookRemoveModeQ>(HookTrigger::OnRemove, {.name = "HookRemoveModeQ", .zone = Zone::B});
        if (nested) {
            r.AddSystem<Outer>(B("Outer", "A", {"X"}));
            r.AddSystem<&RunInner>(B("X", "A"));
            r.AddSystem<InnerFn>(In("InnerFn", Zone::B, "Inner", "I1"));
        } else {
            r.AddSystem<Outer>(B("Outer", "A"));
            r.AddSystem<InnerFn>(B("InnerFn", "A", {}, {"Outer"}));
        }
    });
}
std::string Hooks() {
    std::vector<std::string> only;
    for (const std::string& s : Log()) if (s.rfind("On", 0) == 0) only.push_back(s);
    return Join(only);
}
} // namespace

TEST_CASE("nested spike Q: outer zone B despawn, inner zone B insert into the same entity") {
    Fresh fresh;
    auto rig = HookedPairRig<&OuterZoneBDespawn, &InnerTag5>(true);
    rig->world().Insert(1, Mode{0});
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    const std::string nested = "alive=" + std::to_string(rig->world().Alive(1)) + " dropped=" +
                               std::to_string(rig->world().DroppedMissingEntity()) + " hooks=[" + Hooks() + "]";
    Log().clear();
    auto same = HookedPairRig<&OuterZoneBDespawn, &InnerTag5>(false);
    same->world().Insert(1, Mode{0});
    KERNEL_REQUIRE_RUN_OK(same->Run());
    const std::string flat = "alive=" + std::to_string(same->world().Alive(1)) + " dropped=" +
                             std::to_string(same->world().DroppedMissingEntity()) + " hooks=[" + Hooks() + "]";
    MESSAGE("Q nested: " << nested << " ; same window: " << flat);
    // (First written as OnRemove(Mode) before OnRemove(Tag): my guess of the order; a despawn runs
    // OnRemove in ascending ComponentId and Tag's id is lower. The set of calls was as expected.)
    CHECK(nested == "alive=0 dropped=0 hooks=[OnAdd(Tag) | OnRemove(Tag) | OnRemove(Mode)]");
    CHECK(flat == "alive=0 dropped=1 hooks=[OnRemove(Mode)]");
}

TEST_CASE("nested spike N (with hooks): outer remove Tag, inner insert Tag") {
    Fresh fresh;
    auto rig = HookedPairRig<&OuterRemovesTag, &InnerInsertsTag>(true);
    rig->world().Insert(1, Tag{0});
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    const std::string nested = "Tag=" + ValueText(rig->world(), 1, 2) + " hooks=[" + Hooks() + "]";
    Log().clear();
    auto same = HookedPairRig<&OuterRemovesTag, &InnerInsertsTag>(false);
    same->world().Insert(1, Tag{0});
    KERNEL_REQUIRE_RUN_OK(same->Run());
    const std::string flat = "Tag=" + ValueText(same->world(), 1, 2) + " hooks=[" + Hooks() + "]";
    MESSAGE("N nested: " << nested << " ; same window: " << flat);
    CHECK(nested == "Tag=none hooks=[OnRemove(Tag)]");
    CHECK(flat == "Tag=7 hooks=[OnRemove(Tag) | OnAdd(Tag)]");
}

namespace {
SystemResult OuterZoneCSpawns500(SpawnWithId<Bundle<Pos>> spawn) {
    spawn.New(500, Pos{5});
    return Ok();
}
SystemResult InnerDespawns500(Despawn despawn) { return despawn.Entity(500); }
} // namespace

TEST_CASE("nested spike R: outer zone C SpawnWithId(500), inner zone B despawn of 500: Z5 at the inner sync point") {
    Fresh fresh;
    auto rig = Make([](Registrar& r) {
        Data(r);
        r.Schedule(Plain("Inner", {"I1"}));
        r.AddSystem<&OuterZoneCSpawns500>(C("Outer", "A", {"X"}));
        r.AddSystem<&RunInner>(B("X", "A"));
        r.AddSystem<&InnerDespawns500>(In("InnerFn", Zone::B, "Inner", "I1"));
    });
    const auto result = rig->Run();
    CHECK(HasCode(result, KernelErrorCode::ZoneCDespawn));
    CHECK_MESSAGE((!result && result.error().Text().find("schedule 'Inner'") != std::string::npos), Text(result));
    auto same = Make([](Registrar& r) {
        Data(r);
        r.AddSystem<&OuterZoneCSpawns500>(C("Outer", "A"));
        r.AddSystem<&InnerDespawns500>(B("InnerFn", "A", {}, {"Outer"}));
    });
    const auto flat = same->Run();
    CHECK(HasCode(flat, KernelErrorCode::ZoneCDespawn));
    MESSAGE("R nested: " << Text(result) << "\nR same window: " << Text(flat));
}

namespace {
SystemResult SRecords(SpawnWithId<Bundle<Tag>> spawn, Commands c) {
    spawn.New(10, Tag{10});
    return c.Insert(1, Tag{1});
}
std::string QueueText(const char* where) {
    Detail::SystemContext* call = Detail::CurrentThreadCall();
    return std::string(where) + " queue=" + std::to_string(reinterpret_cast<std::uintptr_t>(call->queue) % 100000) +
           " size=" + std::to_string(call->queue->size());
}
SystemResult RunInnerThenInner2(ExclusiveWorld world) {
    Detail::SystemContext* self = Detail::CurrentThreadCall();
    std::vector<Detail::Record>* mine = self->queue;
    Log().push_back(QueueText("X0"));
    if (auto r = world.RunSchedule("Inner"); !r) return r;
    Log().push_back(QueueText("X1") + (self->queue == mine ? " same-pointer" : " moved"));
    if (auto r = world.RunSchedule("Inner2"); !r) return r;
    Log().push_back(QueueText("X2") + (self->queue == mine ? " same-pointer" : " moved"));
    return Ok();
}
SystemResult SInnerSee(Query<Read<Tag>> tags) {
    Log().push_back(QueueText("Inner") + " tags=" + std::to_string(tags.Count()) + " depth=" +
                    std::to_string(KeptWorld()->SpikeNestedDepth()));
    return Ok();
}
SystemResult SInner2See(Query<Read<Tag>> tags) {
    Log().push_back(QueueText("Inner2") + " tags=" + std::to_string(tags.Count()) + " depth=" +
                    std::to_string(KeptWorld()->SpikeNestedDepth()));
    return Ok();
}
SystemResult SInnerRecords(Commands c) { return c.Insert(2, Tag{2}); }
} // namespace

TEST_CASE("nested spike S: the level stack reused: A runs Inner, returns, runs Inner2; the queue pointers") {
    Fresh fresh;
    auto rig = Make([](Registrar& r) {
        Data(r);
        r.Schedule(Plain("Inner", {"I1"}));
        r.Schedule(Plain("Inner2", {"J1", "J2"}));
        r.AddSystem<&SRecords>(B("SRecords", "A", {"X"}));
        r.AddSystem<&RunInnerThenInner2>(B("X", "A"));
        r.AddSystem<&SInnerRecords>(In("SInnerRecords", Zone::B, "Inner", "I1", {"SInnerSee"}));
        r.AddSystem<&SInnerSee>(In("SInnerSee", Zone::B, "Inner", "I1"));
        r.AddSystem<&SInner2See>(In("SInner2See", Zone::B, "Inner2", "J2"));
        r.AddSystem<&AOuterSee>(B("AOuterSee", "B"));
    });
    rig->world().Insert(1, Mode{0});
    rig->world().Insert(2, Mode{0});
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    MESSAGE("S log: " << Join(Log()));
    const std::string log = Join(Log());
    CHECK(log.find("X0 queue=") != std::string::npos);
    CHECK(log.find("size=2 same-pointer") != std::string::npos);  // X1: the restored outer window
    CHECK(log.find("Inner2 queue=") != std::string::npos);
    // Inner applied only its own Tag into 2; Inner2 sees 1 Tag, not A's.
    CHECK(log.find("tags=1 depth=1") != std::string::npos);
    CHECK(log.find("B tags=3") != std::string::npos);
    CHECK(ValueText(rig->world(), 1, 2) == "1");
    CHECK(rig->world().Alive(10));
}

namespace {
SystemResult TSpawnsVel(SpawnWithId<Bundle<Vel>> spawn) {
    spawn.New(2, Vel{2});
    return Ok();
}
SystemResult TDespawns1(Despawn despawn) { return despawn.Entity(1); }
std::string TResult(Rig& rig, const Engine::Base::Result<void, KernelError>& result) {
    return std::string(result ? "ok" : "err") + " alive(1)=" + std::to_string(rig.world().Alive(1)) +
           " pending=" + std::to_string(rig.world().SpikePendingRecordCount()) +
           " dropped=" + std::to_string(rig.world().DroppedMissingEntity());
}
} // namespace

TEST_CASE("nested spike T: hook queue scope: an inner (c) hook at its last sync point, then an outer (b) despawn") {
    Fresh fresh;
    // Not nested: the Host runs Inner, then Tick.
    auto flat = Make([](Registrar& r) {
        Data(r);
        r.Schedule(Plain("Inner", {"I1"}));
        r.AddSystem<&TSpawnsVel>(In("TSpawnsVel", Zone::C, "Inner", "I1"));
        r.Hook<Vel, &ZoneCHookInsertsPos>(HookTrigger::OnAdd, {.name = "ZoneCHookInsertsPos", .zone = Zone::C});
        r.AddSystem<&TDespawns1>(B("TDespawns1", "A"));
    });
    flat->world().Insert(1, Tag{1});
    KERNEL_REQUIRE_RUN_OK(flat->Run("Inner"));
    const auto flatResult = flat->Run("Tick");
    const std::string a = TResult(*flat, flatResult);
    // Nested: X runs Inner in Tick stage A, then the despawn after X.
    auto nested = Make([](Registrar& r) {
        Data(r);
        r.Schedule(Plain("Inner", {"I1"}));
        r.AddSystem<&TSpawnsVel>(In("TSpawnsVel", Zone::C, "Inner", "I1"));
        r.Hook<Vel, &ZoneCHookInsertsPos>(HookTrigger::OnAdd, {.name = "ZoneCHookInsertsPos", .zone = Zone::C});
        r.AddSystem<&RunInner>(B("X", "A"));
        r.AddSystem<&TDespawns1>(B("TDespawns1", "A", {}, {"X"}));
    });
    nested->world().Insert(1, Tag{1});
    const auto nestedResult = nested->Run("Tick");
    const std::string b = TResult(*nested, nestedResult);
    MESSAGE("T not nested: " << a << " ; nested: " << b);
    CHECK(a == b);
    CHECK(a == "ok alive(1)=0 pending=1 dropped=0");
}
