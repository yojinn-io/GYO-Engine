// Spec J-18, J-19 and the registry half of J-24 (target/kernel DI-KS 4;
// spec R-1 to R-6, C.4). Moved and rewritten from
// spikes/kernel/tests/RegistryWorldTests.cpp (ci-readiness section 2.2): ids
// follow registration order (J-18), lookup does not create ids and a type
// registers once (J-19); "unregistered type" is reported at Finish, all at
// once, instead of asserting when the System is made.

#include "KernelTestSupport.hpp"
#include "RegistryFingerprint.hpp"

namespace {

using namespace GYO::Test::Kernel;

SystemResult ReadPos(Query<Read<TestPos>>) { return Ok(); }
SystemResult ReadVel(Query<Read<TestVel>>) { return Ok(); }
SystemResult WriteHealth(Query<Write<TestHealth>>) { return Ok(); }

void Movement(Registrar& r) {
    r.Component<TestPos>({.name = "TestPos"});
    r.Component<TestVel>({.name = "TestVel"});
    r.Resource<TestRes>({.name = "TestRes"});
    r.Message<TestEvent>({.name = "TestEvent"});
}

void Life(Registrar& r) {
    r.Component<TestHealth>({.name = "TestHealth"});
    r.Resource<TestOtherRes>({.name = "TestOtherRes"});
    r.Message<TestOtherEvent>({.name = "TestOtherEvent"});
}

void Schedules(Registrar& r) {
    r.Schedule(FixedSchedule());
}

} // namespace

// The Registry fingerprint golden of the J-18 registry (movement, life, host in
// this order). Same value on linux-x64, windows-x64 and macos-arm64
// (declaration judgement 4); gyo_kernel_tests_reversed checks it too (link order).
inline constexpr const char* kJ18RegistryGolden =
    "3d370f83d05c46a6c6d1f62ec97659df462bc5f95d78c57914bffc497429742a";

TEST_CASE("J-18: ids follow the Host's plugin order and the order inside each plugin") {
    Built built = Finish({{"movement", Movement}, {"life", Life}, {"host", [](Registrar& r) {
                              Schedules(r);
                              r.AddSystem<&ReadPos>(Sys("ReadPos", {At("FixedUpdate", "Simulate")}));
                              r.AddSystem<&WriteHealth>(Sys("WriteHealth", {At("FixedUpdate", "Simulate")}));
                          }}});
    KERNEL_REQUIRE_OK(built);
    const FrozenRegistry& frozen = built.registry->Frozen();
    CHECK(frozen.ComponentIdOf<TestPos>() == kFirstOwnerComponent + 0U);
    CHECK(frozen.ComponentIdOf<TestVel>() == kFirstOwnerComponent + 1U);
    CHECK(frozen.ComponentIdOf<TestHealth>() == kFirstOwnerComponent + 2U);
    // ResourceId 0 is the kernel's KernelSettings, registered before any plugin.
    CHECK(frozen.ResourceIdOf<KernelSettings>() == 0U);
    CHECK(frozen.ResourceIdOf<TestRes>() == 1U);
    CHECK(frozen.ResourceIdOf<TestOtherRes>() == 2U);
    CHECK(frozen.MessageIdOf<TestEvent>() == 0U);
    CHECK(frozen.MessageIdOf<TestOtherEvent>() == 1U);
    REQUIRE(frozen.SystemNamed("ReadPos") != nullptr);
    CHECK(frozen.SystemNamed("ReadPos")->registrationSeq == 0U);
    CHECK(frozen.SystemNamed("WriteHealth")->registrationSeq == 1U);
    MESSAGE("J-18 registry fingerprint: " << RegistryFingerprintOf(frozen));
    CHECK(RegistryFingerprintOf(frozen) == kJ18RegistryGolden);
}

TEST_CASE("J-18: swapping two plugins gives ids in the new order") {
    Built swapped = Finish({{"life", Life}, {"movement", Movement}, {"host", Schedules}});
    KERNEL_REQUIRE_OK(swapped);
    const FrozenRegistry& frozen = swapped.registry->Frozen();
    CHECK(frozen.ComponentIdOf<TestHealth>() == kFirstOwnerComponent + 0U);
    CHECK(frozen.ComponentIdOf<TestPos>() == kFirstOwnerComponent + 1U);
    CHECK(frozen.ComponentIdOf<TestVel>() == kFirstOwnerComponent + 2U);
    CHECK(frozen.ResourceIdOf<TestOtherRes>() == 1U);
    CHECK(frozen.ResourceIdOf<TestRes>() == 2U);
    CHECK(frozen.MessageIdOf<TestOtherEvent>() == 0U);
    Built original = Finish({{"movement", Movement}, {"life", Life}, {"host", Schedules}});
    KERNEL_REQUIRE_OK(original);
    CHECK(RegistryFingerprintOf(original.registry->Frozen()) != RegistryFingerprintOf(frozen));
}

TEST_CASE("J-18: a type key used before registration does not change ids") {
    // Touch TestVel's key first; ids still follow registration order, not key use.
    const TypeKey first = KeyOf<TestVel>();
    const TypeKey second = KeyOf<TestPos>();
    CHECK(first != second);
    Built built = Finish({{"movement", Movement}, {"host", Schedules}});
    KERNEL_REQUIRE_OK(built);
    CHECK(built.registry->Frozen().ComponentIdOf<TestPos>() == kFirstOwnerComponent + 0U);
    CHECK(built.registry->Frozen().ComponentIdOf<TestVel>() == kFirstOwnerComponent + 1U);
}

TEST_CASE("J-18: two Finishes of the same plugin list give the same fingerprint") {
    Built a = Finish({{"movement", Movement}, {"life", Life}, {"host", Schedules}});
    Built b = Finish({{"movement", Movement}, {"life", Life}, {"host", Schedules}});
    KERNEL_REQUIRE_OK(a);
    KERNEL_REQUIRE_OK(b);
    CHECK(RegistryFingerprintOf(a.registry->Frozen()) == RegistryFingerprintOf(b.registry->Frozen()));
}

// The two fields v8-arch-gyo2-kernel-subtract-structure added to the Registry
// fingerprint (declaration 3.4, 3.11; DI-KS 3): each changes it.
namespace {
SystemResult EditsNothingListed(ExclusiveWorld<>) { return Ok(); }
SystemResult EditsListingOther(ExclusiveWorld<Writes<TestOtherRes>>) { return Ok(); }
Built BoundOrNot(bool threadBound) {
    return Finish({{"test", [threadBound](Registrar& r) {
                        Schedules(r);
                        r.Resource<TestOtherRes>({.name = "TestOtherRes", .threadBound = threadBound});
                    }}});
}
template <auto System>
Built Editing() {
    return Finish({{"test", [](Registrar& r) {
                        r.Schedule(UpdateSchedule());
                        r.Resource<TestOtherRes>({.name = "TestOtherRes"});
                        r.AddSystem<System>(Sys("Edit", {At("Update", "First")}));
                    }}});
}
} // namespace

TEST_CASE("J-18: the Registry fingerprint sees threadBound") {
    const Built plain = BoundOrNot(false);
    const Built bound = BoundOrNot(true);
    KERNEL_REQUIRE_OK(plain);
    KERNEL_REQUIRE_OK(bound);
    CHECK_MESSAGE(RegistryFingerprintOf(plain.registry->Frozen()) != RegistryFingerprintOf(bound.registry->Frozen()),
                  "J-18 threadBound: two Registries that differ only in ResourceOptions::threadBound have one fingerprint");
}

TEST_CASE("J-18: the Registry fingerprint sees annotatedWrites") {
    const Built none = Editing<&EditsNothingListed>();
    const Built listed = Editing<&EditsListingOther>();
    KERNEL_REQUIRE_OK(none);
    KERNEL_REQUIRE_OK(listed);
    CHECK_MESSAGE(RegistryFingerprintOf(none.registry->Frozen()) != RegistryFingerprintOf(listed.registry->Frozen()),
                  "J-18 annotatedWrites: ExclusiveWorld<> and ExclusiveWorld<Writes<R>> give one fingerprint");
}

// The plugin list (build once each, finish after every build in list order,
// R-E1, R-E3) is the orchestration layer's since v8-arch-gyo2-orchestration-skeleton
// (tests/common/orchestration, O-2, O-E1, O-E3).
TEST_CASE("J-19: lookup creates no id; the view after BuildPlans has final ids") {
    Registry registry;
    const auto result = RegisterAll(registry, {{"first", Movement}, {"second", [](Registrar& r) { Life(r); Schedules(r); }}});
    REQUIRE(static_cast<bool>(result));
    CHECK(registry.Frozen().ComponentIdOf<TestHealth>() == kFirstOwnerComponent + 2U);
    CHECK_FALSE(registry.Frozen().ComponentIdOf<TestMarker>().has_value());
    CHECK(registry.Frozen().Components().size() == kFirstOwnerComponent + 3);
    CHECK(registry.IsFrozen());
}

TEST_CASE("J-19: a type registered by two plugins is R-E2") {
    Built built = Finish({{"movement", Movement}, {"again", [](Registrar& r) {
                              r.Component<TestPos>({.name = "TestPosAgain"});
                              Schedules(r);
                          }}});
    CHECK(GYO::Test::Kernel::ErrorCount(built, StartupCode::RE2) == 1);
    REQUIRE_FALSE(static_cast<bool>(built.result));
    const StartupError& error = built.result.error().errors.front();
    CHECK(std::find(error.subjects.begin(), error.subjects.end(), "movement") != error.subjects.end());
    CHECK(std::find(error.subjects.begin(), error.subjects.end(), "again") != error.subjects.end());
}

TEST_CASE("J-19: removing the owner plugin gives R-E4 to every System that uses its types") {
    const auto host = [](Registrar& r) {
        Schedules(r);
        r.AddSystem<&ReadPos>(Sys("ReadPos", {At("FixedUpdate", "Simulate")}));
        r.AddSystem<&ReadVel>(Sys("ReadVel", {At("FixedUpdate", "Simulate")}));
    };
    Built with = Finish({{"movement", Movement}, {"host", host}});
    KERNEL_REQUIRE_OK(with);
    Built without = Finish({{"host", host}});
    CHECK(GYO::Test::Kernel::ErrorCount(without, StartupCode::RE4) == 2);
    REQUIRE_FALSE(static_cast<bool>(without.result));
    CHECK(without.result.error().detail.find("ReadPos") != std::string::npos);
    CHECK(without.result.error().detail.find("ReadVel") != std::string::npos);
}

// Group H of v8-arch-gyo2-kernel-subtract-structure (declaration 5.1): registering
// again after the Plans are built is Registry::Register's job now
// (RegistrationRoundTests.cpp, DI-KS 26); what stays is that a Registrar exists
// only inside a Register call's build callable.
TEST_CASE("J-19: a Registrar exists only inside Register") {
    // Registrar has no public constructor.
    static_assert(!std::is_constructible_v<Registrar, Registry&>);
    static_assert(!std::is_default_constructible_v<Registrar>);
    static_assert(!std::is_copy_constructible_v<Registry>);
    CHECK(true);
}

TEST_CASE("J-24: R-E5 (two types share one key) is reported") {
    Built collision = Finish({{"movement", Movement}, {"forged", [](Registrar& r) {
                                  TypeKeyCollisionProbe::RegisterComponent(r, KeyOf<TestPos>(), 64, 8,
                                                                           {.name = "Forged"});
                                  Schedules(r);
                              }}});
    CHECK(GYO::Test::Kernel::ErrorCount(collision, StartupCode::RE5) == 1);
    REQUIRE_FALSE(static_cast<bool>(collision.result));
    CHECK(GYO::Test::Kernel::ErrorCount(collision, StartupCode::RE2) == 0);
}

TEST_CASE("J-24: R-E2 and R-E4 each from a minimal Registry, all in one report") {
    Built built = Finish({{"twice", [](Registrar& r) {
                               r.Component<TestPos>({.name = "TestPos"});
                               r.Component<TestPos>({.name = "TestPos2"});
                               Schedules(r);
                               r.AddSystem<&WriteHealth>(Sys("WriteHealth", {At("FixedUpdate", "Simulate")}));
                           }}});
    REQUIRE_FALSE(static_cast<bool>(built.result));
    const StartupReport& report = built.result.error();
    CHECK(report.Has(StartupCode::RE2));
    CHECK(report.Has(StartupCode::RE4));  // TestHealth is registered by no one
    CHECK(report.errors.size() >= 2);
}

// DI-KS 15 (target/kernel.zh-Hant.md): the startup errors are only the kept list
// of the kernel's duties, plus the codes still in transition (taken out by a
// later batch: then they leave this table in the same change). Read through
// ToString: an enum value without a text is "Unknown" and not a code.
TEST_CASE("DI-KS 15: the StartupCode values are the kernel's kept codes plus the codes still in transition") {
    std::vector<std::string> codes;
    for (int value = 0; value <= 255; ++value) {
        const std::string_view text = ToString(static_cast<StartupCode>(value));
        if (text != "Unknown") codes.emplace_back(text);
    }
    std::sort(codes.begin(), codes.end());
    // Kept (integration declaration section 3.1, plus R-E7: a later round registered what only the first round
    // may; declaration v8-arch-gyo2-kernel-subtract-structure 3.2 rule 6, inside duty (12) "registration").
    std::vector<std::string> expected{"D-E1", "D-E3", "D-E5", "D-E6", "D-E7", "D-E14", "D-E17", "D-E19", "D-E20",
                                      "R-E2", "R-E4", "R-E5", "R-E7"};
    // Nothing in transition. (D-E4, an order target the schedule does not have, is no error since
    // v8-arch-gyo2-typed-order-targets: targets are types and an unmatched order is listed, UnresolvedOrders. The
    // ingress check and the Derived order, D-E15 and D-E16, went to the authority and the
    // rollback Modules with batch 4 step 6; the writer count and the zone rules, D-E2, D-E9, D-E11 and X-E1, with
    // batch 4 step 2, v8-arch-gyo2-authority-rollback. Startup and the plugin list, D-E21, R-E1, R-E3,
    // R-E6, left with batch 2, the orchestration layer; the clock and message domains, D-E12 and F-E1, left with
    // batch 3, v8-arch-gyo2-clock-out-of-kernel.)
    std::sort(expected.begin(), expected.end());
    std::string listed;
    for (const std::string& code : codes) listed += (listed.empty() ? "" : " ") + code;
    CHECK_MESSAGE(codes == expected, "DI-KS 15 codes: the StartupCode values are " << listed);
}
