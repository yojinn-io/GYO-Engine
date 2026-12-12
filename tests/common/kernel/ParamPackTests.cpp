// System parameter packs (target/kernel DI-KS 1; v8-arch-gyo2-kernel-systemparam, declaration section 7.1):
// ParamTuple, a named struct with ParamFields, and ParamSet. Each case is marked [pk-tN] after the
// declaration's case number, so a mutant's expected message names the case that kills it.

#include "WorldTestSupport.hpp"

#include <algorithm>
#include <cstdint>
#include <optional>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

namespace {

using namespace GYO::Test::Kernel;

template <class P>
using AccessOf = typename ParamTraits<P>::Contribution;

// ---- Named structs.

// Fields listed in order; a member function; a field that is no parameter, not listed, last, with a default.
struct Ledger {
    using ParamFields = TypeList<Res<TestRes>, ResMut<TestOtherRes>, Query<Read<TestPos>>>;
    Res<TestRes> rules;
    ResMut<TestOtherRes> record;
    Query<Read<TestPos>> items;
    std::int32_t scratch = 0;

    [[nodiscard]] bool RulesPresent() const { return rules.Present(); }
};

struct ReadOnlyPair {
    using ParamFields = TypeList<Res<TestRes>, Query<Read<TestPos>>>;
    Res<TestRes> rules;
    Query<Read<TestPos>> items;
};

struct WithSet {
    using ParamFields = TypeList<ParamSet<Query<Write<TestPos>>, Query<Read<TestPos>>>, Res<TestRes>>;
    ParamSet<Query<Write<TestPos>>, Query<Read<TestPos>>> positions;
    Res<TestRes> rules;
};

struct WithHealthSet {
    using ParamFields = TypeList<ParamSet<Query<Write<TestHealth>>, Query<Read<TestHealth>>>>;
    ParamSet<Query<Write<TestHealth>>, Query<Read<TestHealth>>> health;
};

// S-2 on a leaf: a field is taken by value.
struct ConstRefField {
    using ParamFields = TypeList<Res<TestRes>>;
    const Res<TestRes>& rules;
};
struct RvalueRefField {
    using ParamFields = TypeList<Res<TestRes>>;
    Res<TestRes>&& rules;
};
struct ListsReference {
    using ParamFields = TypeList<const Res<TestRes>&>;
    Res<TestRes> rules;
};
struct ListsWrongOrder {
    using ParamFields = TypeList<Query<Read<TestPos>>, Res<TestRes>>;
    Res<TestRes> rules;
    Query<Read<TestPos>> items;
};
struct ListsTooMany {
    using ParamFields = TypeList<Res<TestRes>, Res<TestOtherRes>>;
    Res<TestRes> rules;
};
struct ListsNoTypeList {
    using ParamFields = Res<TestRes>;
    Res<TestRes> rules;
};

// ---- Signatures.

SystemResult UseTuple(ParamTuple<Res<TestRes>, Query<Write<TestPos>>>) { return Ok(); }
SystemResult UseLedger(Ledger) { return Ok(); }
SystemResult UseNested(ParamTuple<Ledger, WithHealthSet>, ParamSet<ParamTuple<Query<Write<TestVel>>>, Query<Read<TestVel>>>) {
    return Ok();
}
// The same, but the set writes a resource the tuple reads: S-3 between the outer parameters.
SystemResult NestedConflict(ParamTuple<Ledger>, ParamSet<ParamTuple<ResMut<TestRes>>, Res<TestRes>>) { return Ok(); }

// T4: S-3 through a pack.
SystemResult TupleInsideConflict(ParamTuple<Query<Read<TestPos>>, Query<Write<TestPos>>>) { return Ok(); }
SystemResult TupleOutsideConflict(ParamTuple<Res<TestRes>>, ResMut<TestRes>) { return Ok(); }
SystemResult LedgerOutsideConflict(Ledger, Query<Write<TestPos>>) { return Ok(); }
SystemResult TupleReadsTwice(ParamTuple<Query<Read<TestPos>>>, Query<Read<TestPos>, Read<TestVel>>) { return Ok(); }

// T5: ParamSet.
SystemResult SetReadWrite(ParamSet<Query<Write<TestPos>>, Query<Read<TestPos>>>) { return Ok(); }
SystemResult SetWritesTwice(ParamSet<Query<Write<TestPos>>, Query<Write<TestPos>>>) { return Ok(); }
SystemResult SetResources(ParamSet<ResMut<TestRes>, Res<TestRes>>) { return Ok(); }
SystemResult SetOutsideConflict(ParamSet<Query<Write<TestPos>>, Query<Read<TestPos>>>, Query<Read<TestPos>>) {
    return Ok();
}
SystemResult SetMemberConflict(ParamSet<Query<Read<TestPos>, Write<TestPos>>, Res<TestRes>>) { return Ok(); }
SystemResult SetMemberTupleConflict(ParamSet<ParamTuple<ResMut<TestRes>, ResMut<TestRes>>>) { return Ok(); }
SystemResult SetInSetConflict(ParamSet<ParamSet<Query<Read<TestPos>, Write<TestPos>>>>) { return Ok(); }

// T6, T19: S-10 on the leaves.
SystemResult WorldInTupleBeside(ParamTuple<ExclusiveWorld<>, Res<TestRes>>) { return Ok(); }
SystemResult WorldInSetBeside(ParamSet<ExclusiveWorld<>, Res<TestRes>>) { return Ok(); }
SystemResult WorldBesideTuple(ExclusiveWorld<>, ParamTuple<Res<TestRes>>) { return Ok(); }
SystemResult WorldInTupleAlone(ParamTuple<ExclusiveWorld<>>) { return Ok(); }
SystemResult WorldBesideEmptyTuple(ExclusiveWorld<>, ParamTuple<>) { return Ok(); }

// T8: run conditions.
bool ConditionPackReads(ParamTuple<Res<TestRes>, Query<Read<TestPos>>>, ReadOnlyPair) { return true; }
bool ConditionPackWrites(ParamTuple<Res<TestRes>, ResMut<TestOtherRes>>) { return true; }
bool ConditionLedgerWrites(Ledger) { return true; }
bool ConditionSetWrites(ParamSet<Res<TestRes>, ResMut<TestRes>>) { return true; }

// T9: extract parameters.
SystemResult ExtractInTuple(ParamTuple<Extract<Read<TestPos>>>) { return Ok(); }

// T14, T15: a member that is not a parameter.
SystemResult TupleWithInt(ParamTuple<Res<TestRes>, int>) { return Ok(); }
SystemResult SetWithReference(ParamSet<const Res<TestRes>&>) { return Ok(); }
SystemResult UseConstRefField(ConstRefField) { return Ok(); }
SystemResult UseRvalueRefField(RvalueRefField) { return Ok(); }
SystemResult UseListsReference(ListsReference) { return Ok(); }
SystemResult UseListsWrongOrder(ListsWrongOrder) { return Ok(); }
SystemResult UseListsTooMany(ListsTooMany) { return Ok(); }
SystemResult UseListsNoTypeList(ListsNoTypeList) { return Ok(); }

// T16: one member reads a message another writes.
SystemResult SetReadsAndWritesMessage(ParamSet<MessageReader<TestEvent>, MessageWriter<TestEvent>>) { return Ok(); }
SystemResult SetReadsAndWritesMessageInTuple(ParamSet<ParamTuple<MessageReader<TestEvent>>, MessageWriter<TestEvent>>) {
    return Ok();
}
SystemResult SetWritesMessageTwice(ParamSet<MessageWriter<TestEvent>, MessageWriter<TestEvent>>) { return Ok(); }

// T17: a ParamSet inside a tuple or a named struct keeps its overlap.
SystemResult SetInTuple(ParamTuple<ParamSet<Query<Write<TestPos>>, Query<Read<TestPos>>>, Res<TestRes>>) {
    return Ok();
}
SystemResult SetInNamed(WithSet) { return Ok(); }

// T7: hooks and observers through packs.
SystemResult HookReaderInTuple(ParamTuple<MessageReader<TestEvent>>) { return Ok(); }
SystemResult HookReaderInSet(ParamSet<MessageReader<TestEvent>>) { return Ok(); }
SystemResult HookNoReader(ParamTuple<Res<TestRes>>) { return Ok(); }

struct Doorbell {
    std::uint32_t n;
};
struct Knock {
    std::uint32_t n;
};
SystemResult ObserverWorldInTuple(On<Doorbell>, ParamTuple<ExclusiveWorld<>>) { return Ok(); }
SystemResult ObserverOnInTuple(ParamTuple<On<Doorbell>, Res<TestRes>>) { return Ok(); }
SystemResult ObserverTwoOn(On<Doorbell>, ParamTuple<On<Doorbell>>) { return Ok(); }
SystemResult ObserverOtherOnInTuple(On<Doorbell>, ParamTuple<On<Knock>>) { return Ok(); }

} // namespace

TEST_CASE("PK-T1: a ParamTuple derives its members' access; Get and structured bindings reach them") {
    CHECK_MESSAGE(SystemRejectionOfFunction<&UseTuple>() == Rejection::None, "[pk-t1] tuple rejected");
    CHECK_MESSAGE((SameSet<AccessOf<ParamTuple<Res<TestRes>, Query<Write<TestPos>>>>,
                           TypeList<Access::ResourceRead<TestRes>, Access::ComponentWrite<TestPos>>>),
                  "[pk-t1] tuple Contribution is not its members'");
    CHECK_MESSAGE((SameSet<AccessOf<ParamTuple<Res<TestRes>, Query<Write<TestPos>>>>,
                           Concat<AccessOf<Res<TestRes>>, AccessOf<Query<Write<TestPos>>>>>),
                  "[pk-t1] tuple Contribution differs from the flat signature's");
    CHECK((std::is_same_v<decltype(std::declval<ParamTuple<Res<TestRes>, Query<Write<TestPos>>>&>().Get<1>()),
                          Query<Write<TestPos>>&>));
    CHECK(std::tuple_size_v<ParamTuple<Res<TestRes>, Res<TestOtherRes>>> == 2);
    CHECK((std::is_same_v<std::tuple_element_t<1, ParamTuple<Res<TestRes>, Res<TestOtherRes>>>, Res<TestOtherRes>>));
    static_assert(!std::is_copy_constructible_v<ParamTuple<Res<TestRes>>>);
    static_assert(!std::is_move_constructible_v<ParamTuple<Res<TestRes>>>);
    static_assert(!std::is_move_constructible_v<ParamSet<Res<TestRes>>>);
    static_assert(!std::is_move_constructible_v<Ledger>);
}

TEST_CASE("PK-T2: a named struct derives its listed fields' access; it may have member functions and other fields") {
    CHECK_MESSAGE(SystemRejectionOfFunction<&UseLedger>() == Rejection::None, "[pk-t2] named struct rejected");
    CHECK_MESSAGE((SameSet<AccessOf<Ledger>, Concat<AccessOf<Res<TestRes>>, AccessOf<ResMut<TestOtherRes>>, AccessOf<Query<Read<TestPos>>>>>),
                  "[pk-t2] named struct Contribution is not its fields'");
    CHECK_FALSE_MESSAGE(ParamTraits<Ledger>::readOnly, "[pk-t2] a named struct with ResMut is read-only");
    CHECK_MESSAGE(ParamTraits<ReadOnlyPair>::readOnly, "[pk-t2] a named struct of reads is not read-only");
}

TEST_CASE("PK-T3: packs nest") {
    CHECK_MESSAGE(SystemRejectionOfFunction<&UseNested>() == Rejection::None, "[pk-t3] nested packs rejected");
    CHECK_MESSAGE(SystemRejectionOfFunction<&NestedConflict>() == Rejection::SelfConflict,
                  "[pk-t3] a set writing what a nested tuple reads");
    using Nested = ParamTuple<Ledger, WithSet>;
    CHECK_MESSAGE((SameSet<AccessOf<Nested>, TypeList<Access::ResourceRead<TestRes>, Access::ResourceWrite<TestOtherRes>,
                                              Access::ComponentRead<TestPos>, Access::ComponentWrite<TestPos>>>),
                  "[pk-t3] nested Contribution");
    using Leaves = Detail::LeavesOf<Nested>;
    CHECK_MESSAGE(Leaves::size == 6, "[pk-t3] leaves of the nested packs: " << Leaves::size);
}

TEST_CASE("PK-T4: S-3 sees through a ParamTuple and a named struct") {
    CHECK_MESSAGE(SystemRejectionOfFunction<&TupleInsideConflict>() == Rejection::SelfConflict, "[pk-t4] inside a tuple");
    CHECK_MESSAGE(SystemRejectionOfFunction<&TupleOutsideConflict>() == Rejection::SelfConflict, "[pk-t4] tuple and outside");
    CHECK_MESSAGE(SystemRejectionOfFunction<&LedgerOutsideConflict>() == Rejection::SelfConflict,
                  "[pk-t4] named struct and outside");
    CHECK_MESSAGE(SystemRejectionOfFunction<&TupleReadsTwice>() == Rejection::None, "[pk-t4] reads may repeat");
}

TEST_CASE("PK-T5: a ParamSet's members may overlap; the set conflicts with the rest; a member conflicts with itself") {
    CHECK_MESSAGE(SystemRejectionOfFunction<&SetReadWrite>() == Rejection::None, "[pk-t5] members read and write one key");
    CHECK_MESSAGE(SystemRejectionOfFunction<&SetWritesTwice>() == Rejection::None, "[pk-t5] members write one key twice");
    CHECK_MESSAGE(SystemRejectionOfFunction<&SetResources>() == Rejection::None, "[pk-t5] members ResMut and Res");
    CHECK_MESSAGE(SystemRejectionOfFunction<&SetOutsideConflict>() == Rejection::SelfConflict, "[pk-t5] set and outside");
    CHECK_MESSAGE(SystemRejectionOfFunction<&SetMemberConflict>() == Rejection::SelfConflict, "[pk-t5] member itself");
    CHECK_MESSAGE(SystemRejectionOfFunction<&SetMemberTupleConflict>() == Rejection::SelfConflict,
                  "[pk-t5] member tuple itself");
    CHECK_MESSAGE(SystemRejectionOfFunction<&SetInSetConflict>() == Rejection::SelfConflict, "[pk-t5] set in set itself");
    CHECK_MESSAGE((std::is_same_v<AccessOf<ParamSet<Query<Write<TestPos>>, Query<Read<TestPos>>, Query<Write<TestPos>>>>,
                                  TypeList<Access::ComponentWrite<TestPos>>>),
                  "[pk-t5] the set hands out one write, no read");
    CHECK_MESSAGE((std::is_same_v<AccessOf<ParamSet<Res<TestRes>, Res<TestRes>>>, TypeList<Access::ResourceRead<TestRes>>>),
                  "[pk-t5] the set hands out one read");
}

TEST_CASE("PK-T6: S-10 counts leaves: ExclusiveWorld in a pack beside another leaf is not alone") {
    CHECK_MESSAGE(SystemRejectionOfFunction<&WorldInTupleBeside>() == Rejection::ExclusiveWorldNotAlone, "[pk-t6] in tuple");
    CHECK_MESSAGE(SystemRejectionOfFunction<&WorldInSetBeside>() == Rejection::ExclusiveWorldNotAlone, "[pk-t6] in set");
    CHECK_MESSAGE(SystemRejectionOfFunction<&WorldBesideTuple>() == Rejection::ExclusiveWorldNotAlone, "[pk-t6] beside tuple");
}

TEST_CASE("PK-T7: a hook's MessageReader and an observer's ExclusiveWorld and On<E> are found inside packs") {
    CHECK_MESSAGE(Detail::HookHoldsMessageReader<&HookReaderInTuple>(), "[pk-t7] hook reader in tuple");
    CHECK_MESSAGE(Detail::HookHoldsMessageReader<&HookReaderInSet>(), "[pk-t7] hook reader in set");
    CHECK_FALSE_MESSAGE(Detail::HookHoldsMessageReader<&HookNoReader>(), "[pk-t7] hook without reader");
    CHECK_MESSAGE(Detail::ObserverHoldsExclusiveWorld<&ObserverWorldInTuple>(), "[pk-t7] observer world in tuple");
    CHECK_MESSAGE((Detail::ObserverTakesOwnEvent<Doorbell, &ObserverOnInTuple>()), "[pk-t7] observer On in tuple");
    CHECK_FALSE_MESSAGE((Detail::ObserverTakesOwnEvent<Doorbell, &ObserverTwoOn>()), "[pk-t7] observer two On");
    CHECK_FALSE_MESSAGE((Detail::ObserverTakesOwnEvent<Doorbell, &ObserverOtherOnInTuple>()),
                        "[pk-t7] observer other On in tuple");
}

TEST_CASE("PK-T8: a run condition's packs are read-only when all their leaves are") {
    CHECK_MESSAGE(ConditionRejectionOfFunction<&ConditionPackReads>() == Rejection::None, "[pk-t8] reading packs");
    CHECK_MESSAGE(ConditionRejectionOfFunction<&ConditionPackWrites>() == Rejection::ConditionNotReadOnly,
                  "[pk-t8] tuple with ResMut");
    CHECK_MESSAGE(ConditionRejectionOfFunction<&ConditionLedgerWrites>() == Rejection::ConditionNotReadOnly,
                  "[pk-t8] named struct with ResMut");
    CHECK_MESSAGE(ConditionRejectionOfFunction<&ConditionSetWrites>() == Rejection::ConditionNotReadOnly,
                  "[pk-t8] set with ResMut");
}

TEST_CASE("PK-T9: an Extract parameter in a pack makes the System extract-only") {
    CHECK_MESSAGE((ParamTraits<ParamTuple<Res<TestRes>, Extract<Read<TestPos>>>>::extractOnly), "[pk-t9] tuple");
    CHECK_FALSE(ParamTraits<ParamTuple<Res<TestRes>>>::extractOnly);
    CHECK_MESSAGE((Detail::ResolverOf<SystemResult (*)(ParamTuple<Extract<Read<TestPos>>>)>::extractOnly),
                  "[pk-t9] resolver");
    const Built built = FinishOne([](Registrar& r) {
        r.AddSystem<&ExtractInTuple>(Sys("ExtractInTuple", {At("Update", "First")}));
    });
    CHECK_MESSAGE(HasRule(built, StartupCode::DE7, "H-6"), "[pk-t9] not D-E7 outside an extract schedule: " << Describe(built));
}

namespace {

// ---- T10: three packs run, and give the same access as the flat twin.

struct Counter {
    using ParamFields = TypeList<ResMut<Out>, Res<Flag>>;
    ResMut<Out> out;
    Res<Flag> flag;

    void Add() { out->value += flag->on; }
};

SystemResult PackedMove(ParamTuple<Query<Write<Pos>>, Res<TickCount>> moves, Counter counter,
                        ParamSet<Query<Read<Vel>>>) {
    auto& [positions, tick] = moves;
    for (EntityId id : positions.Entities()) {
        if (Mut<Pos> pos = positions.GetMut<Pos>(id)) pos->x += static_cast<std::int32_t>(tick->value);
    }
    counter.Add();
    return Ok();
}
SystemResult FlatMove(Query<Write<Pos>> positions, Res<TickCount> tick, ResMut<Out> out, Res<Flag> flag,
                      Query<Read<Vel>>) {
    for (EntityId id : positions.Entities()) {
        if (Mut<Pos> pos = positions.GetMut<Pos>(id)) pos->x += static_cast<std::int32_t>(tick->value);
    }
    out->value += flag->on;
    return Ok();
}
SystemResult ReadsPos(Query<Read<Pos>>) { return Ok(); }
SystemResult WritesOut(ResMut<Out>) { return Ok(); }

bool SameAccess(const AccessSet& a, const AccessSet& b) {
    return a.reads == b.reads && a.writes == b.writes && a.membershipReads == b.membershipReads &&
           a.deferredWrites == b.deferredWrites && a.deferredInserts == b.deferredInserts && a.setReads == b.setReads &&
           a.extractReads == b.extractReads && a.annotatedWrites == b.annotatedWrites &&
           a.changeFilters == b.changeFilters && a.local == b.local && a.exclusive == b.exclusive &&
           a.diagnostics == b.diagnostics && a.despawn == b.despawn && a.spawn == b.spawn &&
           a.untypedCommands == b.untypedCommands;
}

template <auto Mover>
Built MoverWithNeighbours() {
    return Finish({{"test", [](Registrar& r) {
                        Data(r);
                        r.AddSystem<Mover>(B("Mover", "A"));
                        r.AddSystem<&ReadsPos>(B("ReadsPos", "A"));
                        r.AddSystem<&WritesOut>(B("WritesOut", "A"));
                    }}});
}

} // namespace

TEST_CASE("PK-T10: Systems written with packs run, and their access and ties equal the flat twin's") {
    const Built packed = MoverWithNeighbours<&PackedMove>();
    const Built flat = MoverWithNeighbours<&FlatMove>();
    KERNEL_REQUIRE_OK(packed);
    KERNEL_REQUIRE_OK(flat);
    const SystemInfo* packedInfo = packed.registry->Frozen().SystemNamed("Mover");
    const SystemInfo* flatInfo = flat.registry->Frozen().SystemNamed("Mover");
    REQUIRE(packedInfo != nullptr);
    REQUIRE(flatInfo != nullptr);
    CHECK_MESSAGE(SameAccess(packedInfo->access, flatInfo->access), "[pk-t10] the access set differs from the flat twin's");
    CHECK_MESSAGE(Ties(packed) == Ties(flat), "[pk-t10] the ties differ from the flat twin's");
    CHECK_MESSAGE(Ties(packed).size() == 2, "[pk-t10] Mover conflicts with ReadsPos and WritesOut");

    auto rig = MakeRig([](Registrar& r) {
        Data(r);
        r.AddSystem<&PackedMove>(B("PackedMove", "A"));
    });
    rig->world().SetResource(Out{0});
    rig->world().SetResource(Flag{3});
    rig->world().Insert(1, Pos{10});
    rig->world().Insert(2, Pos{20});
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    // TickCount is 1, then 2.
    CHECK_MESSAGE((rig->world().Get<Pos>(1)->x == 13 && rig->world().Get<Pos>(2)->x == 23),
                  "[pk-t10] a member of the tuple did not reach the World");
    CHECK_MESSAGE(rig->world().Resource<Out>()->value == 6, "[pk-t10] a field of the named struct did not reach the World");
}

namespace {

// ---- T11: two queries writing one component, in one ParamSet.

SystemResult ShiftByKind(ParamSet<Query<Write<Pos>, With<Tag>>, Query<Write<Pos>, With<Mode>>> set) {
    auto& tagged = set.Get<0>();
    for (EntityId id : tagged.Entities()) {
        if (Mut<Pos> pos = tagged.GetMut<Pos>(id)) pos->x += 100;
    }
    auto& moded = set.Get<1>();
    for (EntityId id : moded.Entities()) {
        if (Mut<Pos> pos = moded.GetMut<Pos>(id)) pos->x += 1000;
    }
    return Ok();
}
SystemResult LogsPos(Query<Read<Pos>> positions) {
    for (EntityId id : positions.Entities()) Log().push_back("pos:" + std::to_string(positions.Get<Pos>(id)->x));
    return Ok();
}

} // namespace

TEST_CASE("PK-T11: a ParamSet of two queries writing one component writes through both; a reader conflicts with it") {
    Log().clear();
    auto rig = MakeRig([](Registrar& r) {
        Data(r);
        r.AddSystem<&ShiftByKind>(B("ShiftByKind", "A"));
        r.AddSystem<&LogsPos>(B("LogsPos", "A", {}, {OrderName<"ShiftByKind">{}}));
    });
    rig->world().Insert(1, Pos{1});
    rig->world().Insert(1, Tag{0});
    rig->world().Insert(2, Pos{2});
    rig->world().Insert(2, Mode{0});
    rig->world().Insert(3, Pos{3});
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    CHECK_MESSAGE((rig->world().Get<Pos>(1)->x == 101 && rig->world().Get<Pos>(2)->x == 1002 &&
                   rig->world().Get<Pos>(3)->x == 3),
                  "[pk-t11] a member query did not write");
    CHECK_MESSAGE((Log() == std::vector<std::string>{"pos:101", "pos:1002", "pos:3"}),
                  "[pk-t11] the reader did not run after the set's writes");

    const Built tie = Finish({{"test", [](Registrar& r) {
                                   Data(r);
                                   r.AddSystem<&ShiftByKind>(B("ShiftByKind", "A"));
                                   r.AddSystem<&LogsPos>(B("LogsPos", "A"));
                               }}});
    KERNEL_REQUIRE_OK(tie);
    CHECK_MESSAGE(Ties(tie).size() == 1, "[pk-t11] no conflict edge between the set's writer and a reader");
}

namespace {

// ---- T12: 16 parameters of 16 members each (256 leaves).

using R = Res<TestRes>;
using Sixteen = ParamTuple<R, R, R, R, R, R, R, R, R, R, R, R, R, R, R, R>;
SystemResult WideSystem(Sixteen, Sixteen, Sixteen, Sixteen, Sixteen, Sixteen, Sixteen, Sixteen, Sixteen, Sixteen,
                        Sixteen, Sixteen, Sixteen, Sixteen, Sixteen, Sixteen) {
    return Ok();
}

} // namespace

TEST_CASE("PK-T12: 16 parameters of 16 members each compile; the limit of 16 counts the outer list only") {
    CHECK_MESSAGE(SystemRejectionOfFunction<&WideSystem>() == Rejection::None, "[pk-t12] 256 leaves rejected");
    CHECK(Detail::LeavesOf<Sixteen>::size == 16);
    const auto run = &Detail::InvokerOf<decltype(&WideSystem)>::CallFunction<&WideSystem>;
    CHECK(run != nullptr);
}

namespace {

// ---- T13: Local<T> in a pack and at the top share one value (spec B-12).

SystemResult CountsTwice(Local<std::int32_t> top, ParamTuple<Local<std::int32_t>> packed) {
    *top += 1;
    *packed.Get<0>() += 10;
    Log().push_back("local:" + std::to_string(*top));
    return Ok();
}

} // namespace

TEST_CASE("PK-T13: a Local<T> in a pack shares the value of a Local<T> at the top (spec B-12)") {
    Log().clear();
    auto rig = MakeRig([](Registrar& r) {
        Data(r);
        r.AddSystem<&CountsTwice>(B("CountsTwice", "A"));
    });
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    CHECK_MESSAGE((Log() == std::vector<std::string>{"local:11", "local:22"}), "[pk-t13] the Local values are not shared: " << (Log().empty() ? std::string("(empty)") : Log().back()) << " of " << Log().size());
}

TEST_CASE("PK-T14: a pack with a member that is no parameter is Rejection::Parameter") {
    CHECK_FALSE((ParamTraits<ParamTuple<Res<TestRes>, int>>::valid));
    CHECK_MESSAGE(SystemRejectionOfFunction<&TupleWithInt>() == Rejection::Parameter, "[pk-t14] tuple with int");
    CHECK_MESSAGE(SystemRejectionOfFunction<&SetWithReference>() == Rejection::Parameter, "[pk-t14] set with a reference");
    CHECK_MESSAGE(SystemRejectionOfFunction<&UseListsReference>() == Rejection::Parameter,
                  "[pk-t14] ParamFields lists a reference");
    CHECK_MESSAGE(SystemRejectionOfFunction<&UseListsWrongOrder>() == Rejection::Parameter,
                  "[pk-t14] ParamFields in another order");
    CHECK_MESSAGE(SystemRejectionOfFunction<&UseListsTooMany>() == Rejection::Parameter,
                  "[pk-t14] ParamFields lists more than the fields");
    CHECK_MESSAGE(SystemRejectionOfFunction<&UseListsNoTypeList>() == Rejection::Parameter,
                  "[pk-t14] ParamFields is not a TypeList");
}

TEST_CASE("PK-T15: a named struct's reference field is Rejection::Parameter (spec S-2 on a leaf)") {
    CHECK_MESSAGE(SystemRejectionOfFunction<&UseConstRefField>() == Rejection::Parameter, "[pk-t15] const& field");
    CHECK_MESSAGE(SystemRejectionOfFunction<&UseRvalueRefField>() == Rejection::Parameter, "[pk-t15] && field");
    CHECK_MESSAGE(ParamTraits<Ledger>::valid, "[pk-t15] by-value fields taken for references");
}

TEST_CASE("PK-T16: in a ParamSet one member may not read a message another writes; two writers may share it") {
    CHECK_MESSAGE(SystemRejectionOfFunction<&SetReadsAndWritesMessage>() == Rejection::SelfConflict,
                  "[pk-t16] reader and writer of one message");
    CHECK_MESSAGE(SystemRejectionOfFunction<&SetReadsAndWritesMessageInTuple>() == Rejection::SelfConflict,
                  "[pk-t16] reader in a tuple and writer of one message");
    CHECK_MESSAGE(SystemRejectionOfFunction<&SetWritesMessageTwice>() == Rejection::None, "[pk-t16] two writers");
}

TEST_CASE("PK-T17: a ParamSet inside a ParamTuple or a named struct keeps its members' overlap") {
    CHECK_MESSAGE(SystemRejectionOfFunction<&SetInTuple>() == Rejection::None, "[pk-t17] set in tuple");
    CHECK_MESSAGE(SystemRejectionOfFunction<&SetInNamed>() == Rejection::None, "[pk-t17] set in named struct");
}

namespace {

// ---- T18: a hook and an observer with a ParamSet that reads and writes one resource.

SystemResult HookWithSet(ParamSet<Res<Out>, ResMut<Out>>) { return Ok(); }
SystemResult ObserverWithSet(On<Doorbell>, ParamSet<Res<Out>, ResMut<Out>>) { return Ok(); }

bool WritesOnly(const AccessSet& access, AccessKey key) {
    const bool written = std::find(access.writes.begin(), access.writes.end(), key) != access.writes.end();
    const bool read = std::find(access.reads.begin(), access.reads.end(), key) != access.reads.end();
    return written && !read;
}

} // namespace

TEST_CASE("PK-T18: a hook's and an observer's ParamSet list a write only, not also the read of its key") {
    const Built built = Finish({{"test", [](Registrar& r) {
                                     Data(r);
                                     r.Event<Doorbell>({.name = "Doorbell"});
                                     r.Hook<Tag, &HookWithSet>(HookTrigger::OnAdd, {.name = "HookWithSet"});
                                     r.Observer<Doorbell, &ObserverWithSet>({.name = "ObserverWithSet"});
                                 }}});
    KERNEL_REQUIRE_OK(built);
    const FrozenRegistry& frozen = built.registry->Frozen();
    const std::optional<ResourceId> out = frozen.ResourceIdOf<Out>();
    REQUIRE(out.has_value());
    const AccessKey key{AccessKind::Resource, *out};
    REQUIRE(frozen.Hooks().size() == 1);
    REQUIRE(frozen.Observers().size() == 1);
    CHECK_MESSAGE(WritesOnly(frozen.Hooks()[0].access, key), "[pk-t18] the hook lists the read beside the write");
    CHECK_MESSAGE(WritesOnly(frozen.Observers()[0].access, key), "[pk-t18] the observer lists the read beside the write");
}

TEST_CASE("PK-T19: a pack holding only ExclusiveWorld is ExclusiveWorld alone") {
    CHECK_MESSAGE(SystemRejectionOfFunction<&WorldInTupleAlone>() == Rejection::None, "[pk-t19] alone in a tuple");
    CHECK_MESSAGE(SystemRejectionOfFunction<&WorldBesideEmptyTuple>() == Rejection::None, "[pk-t19] beside an empty tuple");
}

namespace {

// ---- T20: nested packs are fetched: a named struct in a named struct, an empty tuple as a field, a tuple in a set.

struct Moves {
    using ParamFields = TypeList<Counter, ParamTuple<>, ParamTuple<Res<TickCount>>>;
    Counter counter;
    ParamTuple<> nothing;
    ParamTuple<Res<TickCount>> tick;
};

SystemResult NestedRun(ParamTuple<Moves, ParamSet<ParamTuple<Query<Write<Pos>>>, Query<Read<Pos>>>> all) {
    auto& [moves, set] = all;
    moves.counter.Add();
    auto& [positions] = set.Get<0>();
    const auto& [tick] = moves.tick;
    for (EntityId id : positions.Entities()) {
        if (Mut<Pos> pos = positions.GetMut<Pos>(id)) pos->x += static_cast<std::int32_t>(tick->value);
    }
    return Ok();
}

} // namespace

TEST_CASE("PK-T20: nested packs are fetched and reach the World") {
    CHECK_MESSAGE(ParamTraits<Moves>::valid, "[pk-t20] an empty tuple as a field is taken for a reference");
    auto rig = MakeRig([](Registrar& r) {
        Data(r);
        r.AddSystem<&NestedRun>(B("NestedRun", "A"));
    });
    rig->world().SetResource(Out{0});
    rig->world().SetResource(Flag{3});
    rig->world().Insert(1, Pos{10});
    KERNEL_REQUIRE_RUN_OK(rig->Run());
    CHECK_MESSAGE(rig->world().Get<Pos>(1)->x == 11, "[pk-t20] a query in a tuple in a set did not reach the World");
    CHECK_MESSAGE(rig->world().Resource<Out>()->value == 3, "[pk-t20] a named struct in a named struct did not reach the World");
}
