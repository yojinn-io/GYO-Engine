// Spec J-20 to J-25, J-27 (D-E17 half), J-44, the
// scheduler half of J-24 and the Plan fingerprint goldens (declaration judgement 4).
// target/kernel DI-KS 3, 5, 7; spec D.1 to D.3, X-2, H-1.

#include "KernelTestSupport.hpp"
#include "RegistryFingerprint.hpp"

#include <array>
#include <concepts>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace {

using namespace GYO::Test::Kernel;

// Zone C columns that allow several writers, so ambiguity cases do not also
// trip D-E2.
struct SharedA { std::int32_t v; };
struct SharedB { std::int32_t v; };
struct SharedC { std::int32_t v; };

void SharedData(Registrar& r) {
    r.Component<SharedA>({.name = "SharedA"});
    r.Component<SharedB>({.name = "SharedB"});
    r.Component<SharedC>({.name = "SharedC"});
}

SystemResult WriteA(Query<Write<SharedA>>) { return Ok(); }
SystemResult ReadA(Query<Read<SharedA>>) { return Ok(); }
SystemResult InsertA(CommandsFor<Inserts<SharedA>, Removes<>>) { return Ok(); }
SystemResult InsertA2(CommandsFor<Inserts<SharedA>, Removes<>>) { return Ok(); }
SystemResult FilterA(Query<Write<SharedB>, With<SharedA>>) { return Ok(); }
SystemResult WriteAWithB(Query<Write<SharedA>, With<SharedB>>) { return Ok(); }
SystemResult WriteAWithoutB(Query<Write<SharedA>, Without<SharedB>>) { return Ok(); }
SystemResult SendEvent(MessageWriter<TestEvent>) { return Ok(); }
SystemResult SendEvent2(MessageWriter<TestEvent>) { return Ok(); }
SystemResult ReadB(Query<Read<SharedB>>) { return Ok(); }
SystemResult WriteC(Query<Write<SharedC>>) { return Ok(); }
SystemResult ReadAB(Query<Read<SharedA>, Read<SharedB>>) { return Ok(); }
SystemResult WriteMarker(Query<Write<TestMarker>>) { return Ok(); }
SystemResult ReadMarker(Query<Read<TestMarker>>) { return Ok(); }
SystemResult Nothing() { return Ok(); }
SystemResult ReadPos(Query<Read<TestPos>>) { return Ok(); }
SystemResult SpawnPos(Spawn<Bundle<TestPos>>) { return Ok(); }
SystemResult ExtractPos(Extract<Read<TestPos>>) { return Ok(); }

std::vector<Mount> Sim(std::vector<OrderTarget> before = {}, std::vector<OrderTarget> after = {}) {
    return {At("FixedUpdate", "Simulate", std::move(before), std::move(after))};
}

Built WithShared(std::function<void(Registrar&)> extra) {
    return FinishOne([extra = std::move(extra)](Registrar& r) {
        SharedData(r);
        extra(r);
    });
}

} // namespace

// ---- J-20 (D-1)

namespace {

void MixedRegistry(Registrar& r) {
    // Golden registry 1: (c) and (b) mixed, a declared order, a (b) tie.
    RegisterCommonData(r);
    SharedData(r);
    r.Schedule(UpdateSchedule());
    r.Schedule(FixedSchedule());
    r.AddSystem<&WriteA>(Sys("StepA", Sim({OrderName<"StepB">{}})));
    r.AddSystem<&FilterA>(Sys("StepB", Sim()));
    r.AddSystem<&ReadAB>(Sys("CheckAB", Sim({}, {OrderName<"StepB">{}})));
    r.AddSystem<&ReadA>(Sys("ShowA", {At("FixedUpdate", "Present")}));
    r.AddSystem<&WriteMarker>(Sys("MarkLate", {At("Update", "First")}));
    r.AddSystem<&ReadMarker>(Sys("ShowMark", {At("Update", "First")}));
    r.AddSystem<&Nothing>(Sys("Idle", {At("Update", "Second")}));
    // Two (c) Systems with no conflict and no declared order: their order comes only from the tie key
    // (registrationSeq), so a key that depends on container order changes this Plan under the shuffle.
    const auto first = [](Query<Read<SharedC>>) -> SystemResult { return {}; };
    const auto second = [](Query<Read<SharedC>>) -> SystemResult { return {}; };
    r.AddSystem<decltype(first)>(Sys("FreeFirst", {At("FixedUpdate", "Present")}));
    r.AddSystem<decltype(second)>(Sys("FreeSecond", {At("FixedUpdate", "Present")}));
}

void DeferredRegistry(Registrar& r) {
    // Golden registry 2: deferred writes, a named sync point, a spawner.
    RegisterCommonData(r);
    SharedData(r);
    r.Resource<TestAllotter>({.name = "TestAllotter"});
    r.Allotter<TestAllotter>();
    r.Schedule(UpdateSchedule());
    ScheduleOptions fixed = FixedSchedule();
    fixed.syncPoints = {{"AfterInsert", "Simulate"}};
    r.Schedule(fixed);
    r.AddSystem<&InsertA>(Sys("InsertA", Sim({OrderName<"AfterInsert">{}, OrderName<"InsertA2">{}})));
    r.AddSystem<&InsertA2>(Sys("InsertA2", Sim({OrderName<"AfterInsert">{}})));
    r.AddSystem<&ReadA>(Sys("SeeInserted", Sim({}, {OrderName<"AfterInsert">{}})));
    r.AddSystem<&SpawnPos>(Sys("SpawnPos", {At("FixedUpdate", "Present")}));
}

void EventRegistry(Registrar& r) {
    // Golden registry 3: event writers and readers.
    RegisterCommonData(r);
    SharedData(r);
    r.Schedule(UpdateSchedule());
    r.Schedule(FixedSchedule());
    r.AddSystem<&SendEvent>(Sys("SendFirst", Sim({OrderName<"SendSecond">{}})));
    r.AddSystem<&SendEvent2>(Sys("SendSecond", Sim()));
    const auto reader = [](MessageReader<TestEvent>) -> SystemResult { return {}; };
    r.AddSystem<decltype(reader)>(Sys("ReadEvents", {At("FixedUpdate", "Present")}));
}

struct Golden {
    const char* name;
    void (*build)(Registrar&);
    const char* fixedPlan;
    const char* registry;
};

// Plan fingerprints of FixedUpdate and Registry fingerprints of the three golden
// registries; the same on every L1 platform (declaration judgement 4). The
// fingerprints are the kernel tests' own (RegistryFingerprint.hpp); the values
// were re-taken when they left the kernel (v8-arch-gyo2-registry-fingerprint):
// the judgement is unchanged. The registry values were re-taken again when the
// fingerprint began to record whether an order's target is a set label
// (v8-arch-gyo2-typed-order-targets); the Plan values did not change.
constexpr std::array<Golden, 3> kGoldens{{
    {"mixed", &MixedRegistry, "1a3e1145d7c8a650624c6947240a87a9f61b13f0a165b30c2e05ed06a2c4ceed",
     "7438192915b3ac69166ebf6a287e9a25608200306aa162a1f69ec8080f329b53"},
    {"deferred", &DeferredRegistry, "d9a03867ccc6955fa8ccee0c91d9588a4048a0c8edf58d34bbce9bab0f1ca082",
     "06e1bf8807d794837d5af7432ca4dea15a503b23e0c8dfbc74ede70f7bd242ea"},
    {"events", &EventRegistry, "482b82493bb865fbee38384c166b1f41230cb928fe4ab46429b450e8fd3f8186",
     "6590efc2593ba1ee2bb18fadfa3d68dd68382573ff6465dd4904fad6ff3d244d"},
}};

Built BuildGolden(const Golden& golden, std::uint32_t shuffle = 0) {
    Built built{std::make_unique<Registry>(), {}};
    if (shuffle != 0) SchedulerShuffleProbe::Set(*built.registry, shuffle);
    built.result = RegisterAll(*built.registry, {{"golden", golden.build}});
    return built;
}

} // namespace

TEST_CASE("J-20: the Plan is built the same twice and with shuffled internal containers; golden fingerprints") {
    for (const Golden& golden : kGoldens) {
        CAPTURE(std::string(golden.name));
        Built first = BuildGolden(golden);
        Built second = BuildGolden(golden);
        KERNEL_REQUIRE_OK(first);
        KERNEL_REQUIRE_OK(second);
        const Plan* plan = first.registry->Frozen().PlanOf("FixedUpdate");
        REQUIRE(plan != nullptr);
        CHECK(PlanFingerprintOf(*plan) == PlanFingerprintOf(*second.registry->Frozen().PlanOf("FixedUpdate")));
        for (std::uint32_t seed : {1U, 2U, 7U}) {
            Built shuffled = BuildGolden(golden, seed);
            KERNEL_REQUIRE_OK(shuffled);
            CHECK(PlanFingerprintOf(*shuffled.registry->Frozen().PlanOf("FixedUpdate")) == PlanFingerprintOf(*plan));
            CHECK(PlanFingerprintOf(*shuffled.registry->Frozen().PlanOf("Update")) ==
                  PlanFingerprintOf(*first.registry->Frozen().PlanOf("Update")));
            CHECK(RegistryFingerprintOf(shuffled.registry->Frozen()) == RegistryFingerprintOf(first.registry->Frozen()));
        }
        MESSAGE(std::string(golden.name) << " FixedUpdate plan " << PlanFingerprintOf(*plan) << " registry "
                            << RegistryFingerprintOf(first.registry->Frozen()));
        CHECK(PlanFingerprintOf(*plan) == golden.fixedPlan);
        CHECK(RegistryFingerprintOf(first.registry->Frozen()) == golden.registry);
    }
}

TEST_CASE("J-20: the golden Plans' step order") {
    Built mixed = BuildGolden(kGoldens[0]);
    KERNEL_REQUIRE_OK(mixed);
    CHECK(SystemSteps(*mixed.registry->Frozen().PlanOf("FixedUpdate")) ==
          std::vector<std::string>{"StepA", "StepB", "CheckAB", "ShowA", "FreeFirst", "FreeSecond"});
    CHECK(SystemSteps(*mixed.registry->Frozen().PlanOf("Update")) ==
          std::vector<std::string>{"MarkLate", "ShowMark", "Idle"});
    Built deferred = BuildGolden(kGoldens[1]);
    KERNEL_REQUIRE_OK(deferred);
    const Plan& plan = *deferred.registry->Frozen().PlanOf("FixedUpdate");
    CHECK(PositionOf(plan, "InsertA") < PositionOf(plan, "InsertA2"));
    CHECK(PositionOf(plan, "InsertA2") < PositionOf(plan, "AfterInsert"));
    CHECK(PositionOf(plan, "AfterInsert") < PositionOf(plan, "SeeInserted"));
    CHECK(PositionOf(plan, "SeeInserted") < PositionOf(plan, "Simulate"));
    // The Plan ends with its last stage end (the message trim is not a Plan step: v8-arch-gyo2-time-events step 3).
    CHECK(plan.steps.back().kind == StepKind::SyncPoint);
    CHECK(plan.steps.back().name == "Present");
}

// ---- J-21 (D-2)

TEST_CASE("J-21: every conflict edge has a fixed order in the Plan") {
    Built built = FinishOne([](Registrar& r) {
        r.AddSystem<&WriteMarker>(Sys("W1", {At("Update", "First")}));
        r.AddSystem<&ReadMarker>(Sys("R1", {At("Update", "First")}));
        const auto w2 = [](Query<Write<TestMarker>>) -> SystemResult { return {}; };
        r.AddSystem<decltype(w2)>(Sys("W2", {At("Update", "First", {OrderName<"W1">{}})}));
        const auto r2 = [](Query<Read<TestMarker>>) -> SystemResult { return {}; };
        r.AddSystem<decltype(r2)>(Sys("R2", {At("Update", "First")}));
    });
    KERNEL_REQUIRE_OK(built);
    const Plan& plan = *built.registry->Frozen().PlanOf("Update");
    // W2 before W1 (declared); every other conflicting pair by registration order.
    CHECK(SystemSteps(plan) == std::vector<std::string>{"W2", "W1", "R1", "R2"});
    // Conflicting pairs: W1-R1, W1-W2, W1-R2, R1-W2, W2-R2. All have distinct positions in order.
    CHECK(built.registry->Frozen().TieBreaks().size() == 2);  // W1-R1 and W1-R2; the rest have a path
}

// ---- J-22 (D-3)

// No ambiguity detection (v8-arch-gyo2-no-ambiguity-detection): a conflicting pair
// with no order is tied by registration order and listed, zone C or not. Which
// pairs conflict is still guarded: each registry lists exactly its one pair.
TEST_CASE("J-22: conflicting pairs with no order are tied by registration: immediate writes, deferred-deferred "
          "writes, event writes") {
    Built immediate = WithShared([](Registrar& r) {
        r.AddSystem<&WriteA>(Sys("WriteA", Sim()));
        r.AddSystem<&ReadA>(Sys("ReadA", Sim()));
    });
    KERNEL_REQUIRE_OK(immediate);
    CHECK_MESSAGE(Ties(immediate) == std::vector<std::string>{"FixedUpdate: WriteA > ReadA"},
                  "J-22 tie: an immediate write against a read is one tie");
    CHECK(SystemSteps(*immediate.registry->Frozen().PlanOf("FixedUpdate")) == std::vector<std::string>{"WriteA", "ReadA"});

    Built deferred = WithShared([](Registrar& r) {
        r.AddSystem<&InsertA>(Sys("InsertA", Sim()));
        r.AddSystem<&InsertA2>(Sys("InsertA2", Sim()));
    });
    KERNEL_REQUIRE_OK(deferred);
    CHECK_MESSAGE(Ties(deferred) == std::vector<std::string>{"FixedUpdate: InsertA > InsertA2"},
                  "J-22 tie: two deferred writes of one component are one tie");
    CHECK(SystemSteps(*deferred.registry->Frozen().PlanOf("FixedUpdate")) ==
          std::vector<std::string>{"InsertA", "InsertA2"});

    Built events = WithShared([](Registrar& r) {
        r.AddSystem<&SendEvent>(Sys("SendEvent", Sim()));
        r.AddSystem<&SendEvent2>(Sys("SendEvent2", Sim()));
    });
    KERNEL_REQUIRE_OK(events);
    CHECK_MESSAGE(Ties(events) == std::vector<std::string>{"FixedUpdate: SendEvent > SendEvent2"},
                  "J-22 tie: two writers of one event are one tie");

    // (b) reading (c) data with no order to its (c) writer conflicts too (scheduler section 2).
    Built presentation = WithShared([](Registrar& r) {
        r.AddSystem<&WriteA>(Sys("WriteA", Sim()));
        r.AddSystem<&ReadA>(Sys("ShowA", Sim()));
    });
    KERNEL_REQUIRE_OK(presentation);
    CHECK_MESSAGE(Ties(presentation) == std::vector<std::string>{"FixedUpdate: WriteA > ShowA"},
                  "J-22 tie: a (b) read of (c) data against its (c) writer is one tie");
}

TEST_CASE("J-22: adding before or after orders the cases and leaves no tie") {
    // Each declared order is against registration order, so a tie edge in its place would show in the Plan.
    Built immediate = WithShared([](Registrar& r) {
        r.AddSystem<&ReadA>(Sys("ReadA", Sim()));
        r.AddSystem<&WriteA>(Sys("WriteA", Sim({OrderName<"ReadA">{}})));
    });
    KERNEL_REQUIRE_OK(immediate);
    CHECK_MESSAGE(Ties(immediate).empty(), "J-22 declared: a before leaves no tie");
    CHECK(SystemSteps(*immediate.registry->Frozen().PlanOf("FixedUpdate")) == std::vector<std::string>{"WriteA", "ReadA"});
    Built deferred = WithShared([](Registrar& r) {
        r.AddSystem<&InsertA>(Sys("InsertA", Sim({}, {OrderName<"InsertA2">{}})));
        r.AddSystem<&InsertA2>(Sys("InsertA2", Sim()));
    });
    KERNEL_REQUIRE_OK(deferred);
    CHECK_MESSAGE(Ties(deferred).empty(), "J-22 declared: an after leaves no tie");
    CHECK(SystemSteps(*deferred.registry->Frozen().PlanOf("FixedUpdate")) ==
          std::vector<std::string>{"InsertA2", "InsertA"});
    Built events = WithShared([](Registrar& r) {
        r.AddSystem<&SendEvent>(Sys("SendEvent", Sim()));
        r.AddSystem<&SendEvent2>(Sys("SendEvent2", Sim({OrderName<"SendEvent">{}})));
    });
    KERNEL_REQUIRE_OK(events);
    CHECK_MESSAGE(Ties(events).empty(), "J-22 declared: an event writers' before leaves no tie");
    CHECK(SystemSteps(*events.registry->Frozen().PlanOf("FixedUpdate")) ==
          std::vector<std::string>{"SendEvent2", "SendEvent"});
}

TEST_CASE("J-22: pairs that do not conflict give no tie (deferred write against immediate read, immediate write, With)") {
    const auto noTie = [](const Built& built, const char* what) {
        REQUIRE_MESSAGE(static_cast<bool>(built.result), Describe(built));
        CHECK_MESSAGE(Ties(built).empty(), "J-22 no conflict: " << std::string(what));
    };
    noTie(WithShared([](Registrar& r) {
              r.AddSystem<&InsertA>(Sys("InsertA", Sim()));
              r.AddSystem<&ReadA>(Sys("ReadA", Sim()));
          }),
          "a deferred write against an immediate read");
    noTie(WithShared([](Registrar& r) {
              r.AddSystem<&InsertA>(Sys("InsertA", Sim()));
              r.AddSystem<&WriteA>(Sys("WriteA", Sim()));
          }),
          "a deferred write against an immediate write");
    noTie(WithShared([](Registrar& r) {
              r.AddSystem<&InsertA>(Sys("InsertA", Sim()));
              r.AddSystem<&FilterA>(Sys("FilterA", Sim()));
          }),
          "a deferred write against a With");
    // Systems in different stages are ordered by the stage end.
    noTie(WithShared([](Registrar& r) {
              r.AddSystem<&WriteA>(Sys("WriteA", Sim()));
              r.AddSystem<&ReadA>(Sys("ReadA", {At("FixedUpdate", "Present")}));
          }),
          "two stages");
}

// ---- J-23 (D-4, D-10)

TEST_CASE("J-23: ties follow registrationSeq, not names") {
    Built built = FinishOne([](Registrar& r) {
        r.AddSystem<&WriteMarker>(Sys("Zeta", {At("Update", "First")}));
        r.AddSystem<&ReadMarker>(Sys("Alpha", {At("Update", "First")}));
        const auto third = [](Query<Write<TestMarker>>) -> SystemResult { return {}; };
        r.AddSystem<decltype(third)>(Sys("Mid", {At("Update", "First")}));
    });
    KERNEL_REQUIRE_OK(built);
    CHECK(SystemSteps(*built.registry->Frozen().PlanOf("Update")) == std::vector<std::string>{"Zeta", "Alpha", "Mid"});
    const auto ties = built.registry->Frozen().TieBreaks();
    REQUIRE(ties.size() == 3);
    CHECK(ties[0].first == "Zeta");
    CHECK(ties[0].second == "Alpha");
    // Systems with no conflict are not ties; they still follow registrationSeq.
    Built free = FinishOne([](Registrar& r) {
        r.AddSystem<&Nothing>(Sys("Zeta", {At("Update", "First")}));
        const auto other = []() -> SystemResult { return {}; };
        r.AddSystem<decltype(other)>(Sys("Alpha", {At("Update", "First")}));
    });
    KERNEL_REQUIRE_OK(free);
    CHECK(SystemSteps(*free.registry->Frozen().PlanOf("Update")) == std::vector<std::string>{"Zeta", "Alpha"});
    CHECK(free.registry->Frozen().TieBreaks().empty());
}

// From StrictOrderTests (v8-arch-gyo2-strict-order), without RequireExplicitOrder,
// which went with the ambiguity detection (v8-arch-gyo2-no-ambiguity-detection):
// zone B data that allows several writers, as a product that never uses zones.
namespace {

struct OrderPos { std::int32_t x; };
struct OrderCounter { std::int64_t value; };

SystemResult WriteFirst(Query<Write<OrderPos>>) { return Ok(); }
SystemResult WriteSecond(Query<Write<OrderPos>>) { return Ok(); }
SystemResult WriteThird(Query<Write<OrderPos>>) { return Ok(); }
SystemResult CountFirst(ResMut<OrderCounter>) { return Ok(); }
SystemResult CountSecond(ResMut<OrderCounter>) { return Ok(); }

ScheduleOptions OrderTick() {
    ScheduleOptions s;
    s.name = "Tick";
    s.stages = {"Simulate", "Present"};
    return s;
}

ScheduleOptions OrderStep() {
    ScheduleOptions s;
    s.name = "Step";
    s.stages = {"Simulate"};
    return s;
}

// A System with no zone (zone B by default), mounted once.
SystemOptions OrderIn(std::string name, std::string schedule, std::string stage, std::vector<OrderTarget> before = {},
                      std::vector<OrderTarget> after = {}, std::vector<SetTarget> sets = {}) {
    SystemOptions o;
    o.name = std::move(name);
    Mount m = At(std::move(schedule), std::move(stage), std::move(before), std::move(after));
    m.sets = std::move(sets);
    o.mounts.push_back(std::move(m));
    return o;
}

// One plugin "game": Shared data (two writers are allowed), the two schedules, the given Systems.
Built OrderGame(const std::function<void(Registrar&)>& systems) {
    return GYO::Test::Kernel::Finish({{"game", [systems](Registrar& r) {
                                    r.Component<OrderPos>({.name = "Pos"});
                                    r.Resource<OrderCounter>({.name = "Counter"});
                                    r.Schedule(OrderTick());
                                    r.Schedule(OrderStep());
                                    systems(r);
                                }}});
}

} // namespace

TEST_CASE("J-23: a declared before, after or set order leaves no tie and sets the order") {
    // Every declared order is against registration order, so a tie in its place would show in the Plan.
    Built before = OrderGame([](Registrar& r) {
        r.AddSystem<&WriteFirst>(OrderIn("WriteFirst", "Tick", "Simulate"));
        r.AddSystem<&WriteSecond>(OrderIn("WriteSecond", "Tick", "Simulate", {OrderName<"WriteFirst">{}}));
    });
    KERNEL_REQUIRE_OK(before);
    CHECK_MESSAGE(Ties(before).empty(), "J-23 declared: a before leaves no tie");
    CHECK(SystemSteps(*before.registry->Frozen().PlanOf("Tick")) == std::vector<std::string>{"WriteSecond", "WriteFirst"});

    Built after = OrderGame([](Registrar& r) {
        r.AddSystem<&WriteFirst>(OrderIn("WriteFirst", "Tick", "Simulate", {}, {OrderName<"WriteSecond">{}}));
        r.AddSystem<&WriteSecond>(OrderIn("WriteSecond", "Tick", "Simulate"));
    });
    KERNEL_REQUIRE_OK(after);
    CHECK_MESSAGE(Ties(after).empty(), "J-23 declared: an after leaves no tie");
    CHECK(SystemSteps(*after.registry->Frozen().PlanOf("Tick")) == std::vector<std::string>{"WriteSecond", "WriteFirst"});

    Built set = OrderGame([](Registrar& r) {
        r.Set({.name = "Late", .schedule = "Tick", .after = {OrderName<"WriteSecond">{}}});
        r.AddSystem<&WriteFirst>(OrderIn("WriteFirst", "Tick", "Simulate", {}, {}, {SetName<"Late">{}}));
        r.AddSystem<&WriteSecond>(OrderIn("WriteSecond", "Tick", "Simulate"));
    });
    KERNEL_REQUIRE_OK(set);
    CHECK_MESSAGE(Ties(set).empty(), "J-23 declared: a set's after leaves no tie");
    CHECK(SystemSteps(*set.registry->Frozen().PlanOf("Tick")) == std::vector<std::string>{"WriteSecond", "WriteFirst"});
}

TEST_CASE("J-23: every tie of every schedule is listed, in schedule then registration order, with its schedule") {
    Built built = OrderGame([](Registrar& r) {
        r.AddSystem<&WriteFirst>(OrderIn("WriteFirst", "Tick", "Simulate"));
        r.AddSystem<&WriteSecond>(OrderIn("WriteSecond", "Tick", "Simulate"));
        r.AddSystem<&WriteThird>(OrderIn("WriteThird", "Tick", "Simulate"));
        r.AddSystem<&CountFirst>(OrderIn("CountFirst", "Step", "Simulate"));
        r.AddSystem<&CountSecond>(OrderIn("CountSecond", "Step", "Simulate"));
    });
    KERNEL_REQUIRE_OK(built);
    // WriteSecond > WriteThird is a tie of its own: the first two ties give no path between them.
    const std::vector<std::string> expected{
        "Tick: WriteFirst > WriteSecond",
        "Tick: WriteFirst > WriteThird",
        "Tick: WriteSecond > WriteThird",
        "Step: CountFirst > CountSecond",
    };
    CHECK_MESSAGE(Ties(built) == expected, "J-23 all ties: every pair of both schedules, each with its schedule");
    CHECK(SystemSteps(*built.registry->Frozen().PlanOf("Tick")) ==
          std::vector<std::string>{"WriteFirst", "WriteSecond", "WriteThird"});
    CHECK(SystemSteps(*built.registry->Frozen().PlanOf("Step")) == std::vector<std::string>{"CountFirst", "CountSecond"});
}

TEST_CASE("J-23: a pair with no order is tied by registration, listed with its schedule, and the Plan follows") {
    Built built = OrderGame([](Registrar& r) {
        r.AddSystem<&WriteFirst>(OrderIn("WriteFirst", "Tick", "Simulate"));
        r.AddSystem<&WriteSecond>(OrderIn("WriteSecond", "Tick", "Simulate"));
    });
    KERNEL_REQUIRE_OK(built);
    const auto ties = built.registry->Frozen().TieBreaks();
    REQUIRE(ties.size() == 1);
    CHECK_MESSAGE(ties[0].schedule == "Tick", "J-23 tie: TieBreak::schedule names the schedule");
    CHECK(ties[0].first == "WriteFirst");
    CHECK(ties[0].second == "WriteSecond");
    CHECK(SystemSteps(*built.registry->Frozen().PlanOf("Tick")) == std::vector<std::string>{"WriteFirst", "WriteSecond"});
}

// ---- J-25 (D-8)

TEST_CASE("J-25: With and Without do not remove a conflict") {
    Built built = WithShared([](Registrar& r) {
        r.AddSystem<&WriteAWithB>(Sys("WithB", Sim()));
        r.AddSystem<&WriteAWithoutB>(Sys("WithoutB", Sim()));
    });
    KERNEL_REQUIRE_OK(built);
    CHECK_MESSAGE(Ties(built) == std::vector<std::string>{"FixedUpdate: WithB > WithoutB"},
                  "J-25: With and Without still conflict (one tie)");
}

// ---- J-27 (D-E17 half; LIM-2)

TEST_CASE("J-27: any Parallel schedule fails in v1, whatever its Systems") {
    Built bOnly = FinishOne([](Registrar& r) {
        ScheduleOptions s;
        s.name = "Ui";
        s.stages = {"Draw"};
        s.executor = ExecutorKind::Parallel;
        r.Schedule(s);
        r.AddSystem<&ReadMarker>(Sys("Draw", {At("Ui", "Draw")}));
    });
    CHECK(GYO::Test::Kernel::ErrorCount(bOnly, StartupCode::DE17) == 1);
    REQUIRE_FALSE(static_cast<bool>(bOnly.result));
    Built c = WithShared([](Registrar& r) {
        ScheduleOptions s;
        s.name = "FixedParallel";
        s.stages = {"Run"};
        s.executor = ExecutorKind::Parallel;
        r.Schedule(s);
        r.AddSystem<&WriteA>(Sys("WriteA", {At("FixedParallel", "Run")}));
    });
    CHECK(GYO::Test::Kernel::HasError(c, StartupCode::DE17));
    REQUIRE_FALSE(static_cast<bool>(c.result));
}

// ---- J-44 (D-9)

namespace {

using Registration = void (*)(Registrar&);

// Five (c) Systems; in the ordered set every conflicting pair has a declared order.
constexpr std::array<Registration, 5> kOrdered{{
    [](Registrar& r) { r.AddSystem<&WriteA>(Sys("P0", Sim({OrderName<"P1">{}, OrderName<"P3">{}}))); },
    [](Registrar& r) { r.AddSystem<&FilterA>(Sys("P1", Sim({OrderName<"P2">{}}))); },
    [](Registrar& r) { r.AddSystem<&ReadB>(Sys("P2", Sim())); },
    [](Registrar& r) { r.AddSystem<&WriteC>(Sys("P3", Sim({OrderName<"P4">{}}))); },
    [](Registrar& r) { r.AddSystem<&ReadAB>(Sys("P4", Sim({}, {OrderName<"P1">{}}))); },
}};

Built Permuted(const std::array<Registration, 5>& systems, const std::array<int, 5>& order) {
    return WithShared([&](Registrar& r) {
        for (int index : order) systems[static_cast<std::size_t>(index)](r);
    });
}

} // namespace

TEST_CASE("J-44: 20 registration orders of Systems: every conflicting pair keeps its declared order") {
    std::array<int, 5> order{0, 1, 2, 3, 4};
    std::vector<std::array<int, 5>> orders;
    // 20 permutations: every 6th of the 120, in lexicographic order, so first and last positions both vary.
    int index = 0;
    do {
        if (index % 6 == 0) orders.push_back(order);
        ++index;
    } while (std::next_permutation(order.begin(), order.end()));
    REQUIRE(orders.size() == 20);

    const std::vector<std::pair<std::string, std::string>> conflicting{
        {"P0", "P1"}, {"P0", "P4"}, {"P1", "P2"}, {"P1", "P4"}, {"P3", "P4"}};
    std::vector<bool> reference;
    for (const auto& permutation : orders) {
        Built built = Permuted(kOrdered, permutation);
        KERNEL_REQUIRE_OK(built);
        const Plan& plan = *built.registry->Frozen().PlanOf("FixedUpdate");
        std::vector<bool> firstBeforeSecond;
        for (const auto& [a, b] : conflicting) firstBeforeSecond.push_back(PositionOf(plan, a) < PositionOf(plan, b));
        if (reference.empty()) reference = firstBeforeSecond;
        CHECK(firstBeforeSecond == reference);
    }
    CHECK(reference == std::vector<bool>{true, true, true, true, true});
}

// ---- J-24 (scheduler and composition codes; D-5: each from a minimal Registry, names both sides)

TEST_CASE("J-24: D-E1 (missing schedule or stage), D-E19 (two mounts in one schedule)") {
    Built missing = FinishOne([](Registrar& r) {
        r.AddSystem<&ReadPos>(Sys("NoSchedule", {At("Nowhere", "Run")}));
        r.AddSystem<&ReadMarker>(Sys("NoStage", {At("Update", "Nowhere")}));
    });
    CHECK(GYO::Test::Kernel::ErrorCount(missing, StartupCode::DE1) == 2);
    Built twice = FinishOne([](Registrar& r) {
        r.AddSystem<&ReadMarker>(Sys("Twice", {At("Update", "First"), At("Update", "Second")}));
    });
    CHECK(GYO::Test::Kernel::ErrorCount(twice, StartupCode::DE19) == 1);
}

TEST_CASE("J-24: D-E3 (Spawn without an allotter)") {
    Built spawn = FinishOne([](Registrar& r) { r.AddSystem<&SpawnPos>(Sys("SpawnPos", Sim())); });
    CHECK(GYO::Test::Kernel::ErrorCount(spawn, StartupCode::DE3) == 1);
}

// v8-arch-gyo2-typed-order-targets: a target the schedule does not have (its Module was not loaded, or it was
// removed) makes no edge and no startup error; FrozenRegistry::UnresolvedOrders lists the order, a System's set
// memberships first, then its before and after, then the sets' own orders.
// Only a label makes an order target: a name written as text does not compile, nor does a label whose name is not a
// constant.
struct RuntimeNamed final {
    static inline std::string kName = "RuntimeNamed";
};
static_assert(OrderLabel<OrderName<"Constant">>);
static_assert(!OrderLabel<RuntimeNamed>);
static_assert(!std::constructible_from<OrderTarget, std::string>);
static_assert(!std::constructible_from<OrderTarget, const char*>);
static_assert(!std::constructible_from<OrderTarget, std::string_view>);

TEST_CASE("J-24: an order whose target the schedule does not have makes no edge and is listed, not an error") {
    Built built = WithShared([](Registrar& r) {
        r.Set({.name = "Declared", .schedule = "FixedUpdate", .before = {OrderName<"SetGone">{}}});
        r.AddSystem<&WriteA>(Sys("WriteA", Sim({OrderName<"Gone">{}})));
        r.AddSystem<&ReadA>(Sys("ReadA", Sim({}, {OrderName<"WriteA">{}, OrderName<"AlsoGone">{}})));
        Mount member = Sim().front();
        member.sets = {SetName<"Undeclared">{}, SetName<"Declared">{}};
        r.AddSystem<&ReadB>(Sys("ReadB", {member}));
        // Joining an undeclared set makes no member: an order to it is unresolved as well.
        r.AddSystem<&WriteC>(Sys("WriteC", Sim({}, {SetName<"Undeclared">{}})));
    });
    REQUIRE_MESSAGE(static_cast<bool>(built.result), Describe(built));
    CHECK(Unresolved(built) == std::vector<std::string>{"FixedUpdate: WriteA before Gone", "FixedUpdate: ReadA after AlsoGone",
                                                        "FixedUpdate: ReadB in Undeclared",
                                                        "FixedUpdate: WriteC after Undeclared",
                                                        "FixedUpdate: Declared before SetGone"});
    // The target that is there still orders; the undeclared set orders nothing.
    const auto edges = built.registry->Frozen().OrderGraph("FixedUpdate");
    CHECK(std::find(edges.begin(), edges.end(), OrderEdge{"WriteA", "ReadA", OrderSource::Declared}) != edges.end());
    CHECK(std::find(edges.begin(), edges.end(), OrderEdge{"ReadB", "WriteC", OrderSource::Declared}) == edges.end());
    // Each entry says whether its subject and its target are sets.
    const auto listed = built.registry->Frozen().UnresolvedOrders();
    const auto entry = [](std::string subject, bool subjectIsSet, OrderRelation relation, std::string target,
                          bool targetIsSet) {
        return UnresolvedOrder{.schedule = "FixedUpdate",
                               .subject = std::move(subject),
                               .subjectIsSet = subjectIsSet,
                               .relation = relation,
                               .target = std::move(target),
                               .targetIsSet = targetIsSet};
    };
    const std::vector<UnresolvedOrder> expected{entry("WriteA", false, OrderRelation::Before, "Gone", false),
                                                entry("ReadA", false, OrderRelation::After, "AlsoGone", false),
                                                entry("ReadB", false, OrderRelation::InSet, "Undeclared", true),
                                                entry("WriteC", false, OrderRelation::After, "Undeclared", true),
                                                entry("Declared", true, OrderRelation::Before, "SetGone", false)};
    const bool same = std::vector<UnresolvedOrder>(listed.begin(), listed.end()) == expected;
    CHECK_MESSAGE(same, "[ks-c1-unresolved-kinds] each entry, with whether its subject and its target are sets");
}

// E1 of the same batch: a declared set is a target even with no members; it resolves to no node.
TEST_CASE("J-24: an order to a declared set with no members makes no edge and is not listed") {
    Built built = WithShared([](Registrar& r) {
        r.Set({.name = "Empty", .schedule = "FixedUpdate"});
        r.AddSystem<&WriteA>(Sys("WriteA", Sim({SetName<"Empty">{}})));
        r.AddSystem<&ReadB>(Sys("ReadB", Sim({}, {SetName<"Empty">{}})));
    });
    REQUIRE_MESSAGE(static_cast<bool>(built.result), Describe(built));
    CHECK(Unresolved(built).empty());
    for (const OrderEdge& edge : built.registry->Frozen().OrderGraph("FixedUpdate")) {
        CHECK_MESSAGE(edge.source != OrderSource::Declared, edge.first << " > " << edge.second);
    }
}

// A set label is the set's and any other label a System's: a set and a System of one name are two targets.
TEST_CASE("J-24: an order to a set label is to the set's members, not to a System of the same name") {
    Built built = WithShared([](Registrar& r) {
        r.Set({.name = "Twin", .schedule = "FixedUpdate"});
        Mount member = Sim().front();
        member.sets = {SetName<"Twin">{}};
        r.AddSystem<&WriteA>(Sys("Member", {member}));
        r.AddSystem<&ReadA>(Sys("Twin", Sim()));
        r.AddSystem<&ReadB>(Sys("AfterSet", Sim({}, {SetName<"Twin">{}})));
        r.AddSystem<&WriteC>(Sys("AfterSystem", Sim({}, {OrderName<"Twin">{}})));
    });
    REQUIRE_MESSAGE(static_cast<bool>(built.result), Describe(built));
    CHECK(Unresolved(built).empty());
    const auto edges = built.registry->Frozen().OrderGraph("FixedUpdate");
    const auto has = [&](const char* first, const char* second) {
        return std::find(edges.begin(), edges.end(), OrderEdge{first, second, OrderSource::Declared}) != edges.end();
    };
    CHECK_MESSAGE(has("Member", "AfterSet"), "[ks-c1-set-label-members] after the set: after its member");
    CHECK_MESSAGE(!has("Twin", "AfterSet"), "[ks-c1-set-label-not-system] after the set: not after the System named like it");
    CHECK_MESSAGE(has("Twin", "AfterSystem"), "after the System: after it");
    CHECK_MESSAGE(!has("Member", "AfterSystem"), "[ks-c1-system-label-not-set] after the System: not after the set's member");
}

TEST_CASE("J-24: D-E5 (against stage order), D-E6 (cycle)") {
    Built stage = WithShared([](Registrar& r) {
        r.AddSystem<&WriteA>(Sys("Early", Sim()));
        r.AddSystem<&ReadA>(Sys("Late", {At("FixedUpdate", "Present", {OrderName<"Early">{}})}));
    });
    CHECK(GYO::Test::Kernel::ErrorCount(stage, StartupCode::DE5) == 1);
    Built cycle = WithShared([](Registrar& r) {
        r.AddSystem<&WriteA>(Sys("One", Sim({OrderName<"Two">{}})));
        r.AddSystem<&ReadA>(Sys("Two", Sim({OrderName<"Three">{}})));
        r.AddSystem<&ReadB>(Sys("Three", Sim({OrderName<"One">{}})));
    });
    REQUIRE(GYO::Test::Kernel::ErrorCount(cycle, StartupCode::DE6) == 1);
    CHECK(cycle.result.error().errors.front().subjects.size() == 3);
}

TEST_CASE("J-24: D-E14 (extract source not frozen or not set)") {
    const auto build = [](Registrar& r) {
        r.Component<TestMarker>({.name = "TestMarker"});
        ScheduleOptions s;
        s.name = "Extract";
        s.extract = true;
        s.stages = {"Copy"};
        r.Schedule(s);
        r.AddSystem<&ExtractPos>(Sys("ExtractPos", {At("Extract", "Copy")}));
    };
    Built unset = Finish({{"render", build}});
    CHECK(GYO::Test::Kernel::ErrorCount(unset, StartupCode::DE14) == 1);
    Registry source;
    static_cast<void>(source.Register(RegistrationOwner{"source", 0}, [](Registrar& r) {
        r.Component<TestPos>({.name = "TestPos"});
        r.Schedule(FixedSchedule());
    }));
    Registry render;
    render.SetExtractSource(source);  // source has not built its Plans
    const auto result = RegisterAll(render, {{"render", build}});
    CHECK(GYO::Test::Kernel::ErrorCount(result, StartupCode::DE14) == 1);
}

TEST_CASE("J-24: several errors of different codes come back in one report") {
    Built built = WithShared([](Registrar& r) {
        r.AddSystem<&WriteA>(Sys("WriteA", Sim()));
        // D-E5, found by the Plans step after the checks that find the others.
        r.AddSystem<&ReadA>(Sys("ReadA", {At("FixedUpdate", "Present", {OrderName<"WriteA">{}})}));
        r.AddSystem<&SpawnPos>(Sys("SpawnPos", Sim()));
        r.AddSystem<&ReadMarker>(Sys("Twice", {At("Update", "First"), At("Update", "Second")}));
        // D-E7 (S-8): the Diagnostics effect written by hand (the zone rule S-6 used here left in step 2).
        const auto handDiagnostics = [](Query<Read<TestMarker>>) -> SystemResult { return {}; };
        SystemOptions o = Sys("HandDiagnostics", {At("Update", "First")});
        o.effects = {"Diagnostics"};
        r.AddSystem<decltype(handDiagnostics)>(o);
    });
    REQUIRE_FALSE(static_cast<bool>(built.result));
    const StartupReport& report = built.result.error();
    CHECK(report.Has(StartupCode::DE3));
    CHECK(report.Has(StartupCode::DE5));
    CHECK(report.Has(StartupCode::DE7));
    CHECK(report.Has(StartupCode::DE19));
    CHECK(report.errors.size() >= 4);
    CHECK(report.detail.find("D-E5") != std::string::npos);
}

