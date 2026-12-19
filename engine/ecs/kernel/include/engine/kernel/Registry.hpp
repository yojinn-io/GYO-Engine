#pragma once

#include "engine/base/Result.hpp"
#include "engine/kernel/Declarations.hpp"
#include "engine/kernel/Hash.hpp"
#include "engine/kernel/KernelError.hpp"
#include "engine/kernel/Plan.hpp"
#include "engine/kernel/Relationship.hpp"
#include "engine/kernel/SystemTraits.hpp"
#include "engine/kernel/TypeKey.hpp"
#include "engine/kernel/detail/RelationshipOps.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <source_location>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

// Registry (spec C; target/kernel DI-KS 3, 4, 5, 6, 8, 15, 25, 26).
//
// Registration has two steps that may repeat (declaration
// v8-arch-gyo2-kernel-subtract-structure 3.2): Register opens a Registrar for
// one owner, hands it to a build callable and closes it when the callable
// returns; BuildPlans resolves what was registered, runs every startup check,
// builds one Plan per schedule (Scheduler.cpp), and raises
// the version. Every startup error is collected and returned at once (spec
// D.2, D-5). The first round writes the tables directly (version 0); after the
// first successful BuildPlans, a round writes a
// pending copy whose contents replace the tables, in the same object, only when
// its BuildPlans succeeds; a failed or discarded round leaves the Registry and
// its Worlds on the previous version. A World attaches to a new version the
// next time it is used (World.hpp).
//
// Registration units (Module, Plugin), their lifecycle, the runner and the
// game initialization belong to the orchestration layer (engine/orchestration;
// v8-arch-gyo2-orchestration-skeleton): the kernel only keeps who registered
// (RegistrationOwner), never what kind of unit it was (DI-KS 15).
//
// The WorldExecutor type (GYO::Kernel::WorldExecutor: one World, its Registry, its
// schedules and their executor policy; kernel HANDOFF v8-arch-kernel-app-name,
// v8-arch-gyo2-kernel-world-exec-type) runs a Registry's schedules
// (WorldExecutor.hpp).

namespace GYO::Kernel {

class FrozenRegistry;
class Registrar;
class Registry;

// A run condition (spec E.4): a function or captureless lambda returning bool
// with read-only parameters (S-5). Its reads join the System's reads (S-4).
// Made only by Condition<>: its access comes from the condition's signature,
// never written by hand (DI-KS 1: no second, hand-written access declaration).
//
// A condition may carry one value given at its registration (Condition<&Fn>(name,
// value); the user's decision U2, mode-config declaration section 12): Fn's first
// parameter is const V&, the value, copied once and never written; the callable
// itself still captures nothing (DI-KS 1). Bevy's resource_equals captures the
// value it compares with (bevy_ecs/src/schedule/condition.rs:728); here only that
// one fixed value, never state. The value's hash is part of the condition's
// identity, so two Worlds whose conditions have one name and other values have
// other consistency fingerprints (authority Module). The value's HashValue is the author's: one that writes
// nothing gives every value one identity.
class ConditionRef {
public:
    [[nodiscard]] const std::string& Name() const noexcept { return name_; }
    // What a fingerprint takes: the name, and with a value "name=<its hash, 16 hex digits>".
    [[nodiscard]] std::string Identity() const;
    [[nodiscard]] Detail::ResolveFn Resolver() const noexcept { return resolve_; }
    // The condition's function, to tell which function a condition is (each Fn has one); it needs the condition's value
    // to be called, so a run goes through Evaluate.
    [[nodiscard]] Detail::ConditionFn Evaluator() const noexcept { return evaluate_; }
    [[nodiscard]] bool Evaluate(Detail::SystemContext& call) const { return evaluate_(call, value_.get()); }

private:
    template <auto Fn>
    friend ConditionRef Condition(std::string name);
    template <class F>
    friend ConditionRef Condition(std::string name);
    template <auto Fn, class V>
    friend ConditionRef Condition(std::string name, V value);
    ConditionRef(std::string name, Detail::ResolveFn resolve, Detail::ConditionFn evaluate,
                 std::shared_ptr<const void> value = nullptr, std::uint64_t valueHash = 0)
        : name_(std::move(name)), resolve_(resolve), evaluate_(evaluate), value_(std::move(value)), valueHash_(valueHash) {}

    std::string name_;
    Detail::ResolveFn resolve_ = nullptr;
    Detail::ConditionFn evaluate_ = nullptr;
    std::shared_ptr<const void> value_;
    std::uint64_t valueHash_ = 0;
};

namespace Detail {
// The hash of a condition's value (its HashValue through the Kernel's Hasher).
[[nodiscard]] std::uint64_t ConditionValueHash(const Hasher& hasher);
} // namespace Detail

template <auto Fn>
[[nodiscard]] ConditionRef Condition(std::string name) {
    Detail::RequireAccepted<ConditionRejectionOfFunction<Fn>()>();
    if constexpr (ConditionRejectionOfFunction<Fn>() == Rejection::None) {
        using Pointer = typename Detail::Signature<decltype(Fn)>::Pointer;
        return ConditionRef{std::move(name), Detail::ResolverOf<Pointer>::value,
                            &Detail::InvokerOf<Pointer>::template CallCondition<Fn>};
    } else {
        return ConditionRef{std::move(name), nullptr, nullptr};
    }
}

template <class F>
[[nodiscard]] ConditionRef Condition(std::string name) {
    Detail::RequireAccepted<ConditionRejectionOf<F>()>();
    if constexpr (ConditionRejectionOf<F>() == Rejection::None) {
        using Pointer = typename Detail::Signature<decltype(&F::operator())>::Pointer;
        return ConditionRef{std::move(name), Detail::ResolverOf<Pointer>::value,
                            &Detail::InvokerOf<Pointer>::template CallLambdaCondition<F>};
    } else {
        return ConditionRef{std::move(name), nullptr, nullptr};
    }
}

// A condition with a value: Fn is bool(const V&, P...), called with the value given here (copied once).
template <auto Fn, class V>
[[nodiscard]] ConditionRef Condition(std::string name, V value) {
    Detail::RequireAccepted<ValuedConditionRejectionOf<Fn>()>();
    if constexpr (ValuedConditionRejectionOf<Fn>() == Rejection::None) {
        using Valued = Detail::ValuedCondition<typename Detail::Signature<decltype(Fn)>::Pointer>;
        using Value = typename Valued::Value;
        static_assert(std::is_same_v<std::remove_cvref_t<V>, Value>,
                      "Condition<&Fn>(name, value): the value is of Fn's first parameter's type");
        static_assert(Hashable<Value>, "Condition<&Fn>(name, value): the value has a HashValue (it is in the fingerprints)");
        auto held = std::make_shared<const Value>(std::move(value));
        Hasher hasher;
        HashValue(hasher, *held);
        return ConditionRef{std::move(name), Detail::ResolverOf<typename Valued::Rest>::value,
                            &Detail::InvokerOf<typename Valued::Rest>::template CallValuedCondition<Fn, Value>, std::move(held),
                            Detail::ConditionValueHash(hasher)};
    } else {
        return ConditionRef{std::move(name), nullptr, nullptr};
    }
}

// One place a System runs (spec B.1 mounts): a schedule and stage, with its
// own order targets, sets and run conditions. One System may have several
// mounts, at most one per schedule (D-E19).
struct Mount {
    std::string schedule{};
    std::string stage{};
    // Systems, sets or sync points of the same schedule. A target the schedule
    // does not have makes no edge (FrozenRegistry::UnresolvedOrders).
    std::vector<OrderTarget> before{};
    std::vector<OrderTarget> after{};
    // Sets of the same schedule to join (set labels only); one the schedule does
    // not declare makes no member (FrozenRegistry::UnresolvedOrders).
    std::vector<SetTarget> sets{};
    std::vector<ConditionRef> conditions{};
};

struct SystemOptions {
    std::string name{};
    // Effect names registered with Registrar::Effect. "Diagnostics" cannot be
    // written here; it comes only from DiagnosticsWriter<T> (spec S-8).
    std::vector<std::string> effects{};
    std::vector<Mount> mounts{};
};

enum class HookTrigger : std::uint8_t {
    OnAdd,
    OnRemove,
};

struct HookOptions {
    std::string name;
};

enum class StagePlace : std::uint8_t {
    Before,
    After,
};

namespace Detail {
struct RegistryData;

// What a registration keeps of a type: its layout and whether World::Summary hashes its values. One place for
// every registration, the kernel's own included, so the check below holds for all of them.
struct TypeShape {
    std::size_t size;
    std::size_t align;
    bool trivialRelocate;
    // Whether World::Summary hashes the type's values (Hash.hpp, kInSummary).
    bool inSummary;

    template <class T>
    static TypeShape Of() noexcept {
        static_assert(!(ExcludedFromSummary<T> && Hashable<T>),
                      "GYO_KERNEL_REJECT_SUMMARY_EXCLUDED_HASHED: a type that declares kInSummary = false has no "
                      "HashValue: the World summary and the authority digest hash through the same function (DI-KS 27)");
        return TypeShape{.size = sizeof(T),
                         .align = alignof(T),
                         .trivialRelocate = std::is_trivially_copyable_v<T>,
                         .inSummary = !ExcludedFromSummary<T>};
    }
};
} // namespace Detail

// Who registers (the orchestration layer gives it; declaration 3.2): the kernel
// only stores it, compares two for equality and prints the name. The first
// Register of each owner fixes its place in the owner list.
struct RegistrationOwner {
    std::string name;
    std::uint32_t seq = 0;

    friend bool operator==(const RegistrationOwner&, const RegistrationOwner&) = default;
};

// Handed to the build callable of Registry::Register only.
// Not copyable or movable, and every registration asserts that the Registry is
// in a Register call, so a Registrar kept past it (a copy is impossible, a
// pointer is caught) cannot register (GYO_ASSERT: a Programmer Error).
class Registrar {
public:
    Registrar(const Registrar&) = delete;
    Registrar& operator=(const Registrar&) = delete;

    template <class T>
    ComponentId Component(ComponentOptions options) {
        static_assert(std::is_object_v<T> && !std::is_const_v<T>, "a component is a non-const object type");
        // Spec W-8, plus move assignment: a column is a std::vector of cells kept
        // in key order by engine/entity_store (target/world section 6, layout 2).
        static_assert(Detail::kStorable<T>,
                      "a component is nothrow move constructible, move assignable and destructible (spec W-8)");
        static_assert(!kRelationshipSource<T> && !kRelationshipTarget<T>,
                      "GYO_KERNEL_REJECT_RELATIONSHIP_COMPONENT: a relationship's source and target are registered "
                      "together, with Registrar::Relationship<Source>() (DI-KS 29)");
        return RegisterComponent(KeyOf<T>(), Shape::Of<T>(), std::move(options), &Detail::MakeColumn<T>);
    }

    // A relationship (Relationship.hpp; DI-KS 29, 34): R declares it on the type (R::kRelationship, R::TargetOf).
    // Registers its two components, R and RelationshipTarget<R>, in that order, owned by this owner and named by
    // R::kRelationship, and appends a row to the relationship table (the table's order is the order of these
    // calls). A second registration of R is R-E2. A later round may register a new relationship (DI-KS 26).
    template <class R>
    void Relationship() {
        static_assert(kRelationshipSource<R>,
                      "GYO_KERNEL_REJECT_RELATIONSHIP_DECLARATION: Relationship<R> takes a type that declares its "
                      "relationship: static constexpr RelationshipKind kRelationship and static EntityId "
                      "TargetOf(const R&) (DI-KS 29)");
        if constexpr (kRelationshipSource<R>) {
            static_assert(Detail::kStorable<R> && Detail::kStorable<RelationshipTarget<R>>,
                          "a component is nothrow move constructible, move assignable and destructible (spec W-8)");
            RegisterRelationship(KeyOf<R>(), Shape::Of<R>(), &Detail::MakeColumn<R>, KeyOf<RelationshipTarget<R>>(),
                                 Shape::Of<RelationshipTarget<R>>(), &Detail::MakeColumn<RelationshipTarget<R>>,
                                 R::kRelationship, Detail::RelationshipOpsOf<R>());
        }
    }

    template <class T>
    ResourceId Resource(ResourceOptions options) {
        static_assert(std::is_object_v<T> && !std::is_const_v<T>, "a resource is a non-const object type");
        return RegisterResource(KeyOf<T>(), Shape::Of<T>(), std::move(options), &Detail::MakeResource<T>);
    }

    template <class E>
    MessageTypeId Message(MessageOptions options) {
        static_assert(std::is_object_v<E> && !std::is_const_v<E>, "an event is a non-const object type");
        return RegisterMessage(KeyOf<E>(), Shape::Of<E>(), std::move(options), &Detail::MakeMessages<E>);
    }

    // A pushed event type (event cursor declaration 3.3, 5.2): Trigger runs its
    // observers; nothing is kept. Add<T> and Remove<T> are the kernel's own.
    // E::PropagateAlong, when E declares it, names the source type R of a
    // relationship registered by this round (kernel event propagation
    // declaration 5.1; R-E4 when it is not): a targeted trigger then goes up
    // along R after its target's observers.
    template <class E>
    EventTypeId Event(EventOptions options) {
        static_assert(std::is_object_v<E> && !std::is_const_v<E>, "an event is a non-const object type");
        static_assert(Detail::ObservedOf<E>::trigger == ObserverTrigger::Event,
                      "Add<T>, Remove<T> and TargetDespawned<R> are the kernel's own events; they are not registered");
        if constexpr (Detail::PropagationOf<E>::kDeclared) {
            using Along = typename Detail::PropagationOf<E>::Along;
            static_assert(kRelationshipSource<Along>,
                          "GYO_KERNEL_REJECT_EVENT_PROPAGATE_ALONG: E::PropagateAlong names a relationship's source "
                          "type (static constexpr RelationshipKind kRelationship and static EntityId TargetOf(const R&), "
                          "registered with Registrar::Relationship<R>)");
            if constexpr (kRelationshipSource<Along>) {
                return RegisterEvent(KeyOf<E>(), Shape::Of<E>(), std::move(options), KeyOf<Along>(), Along::kRelationship.source);
            }
        }
        return RegisterEvent(KeyOf<E>(), Shape::Of<E>(), std::move(options), std::nullopt, "");
    }

    // An observer of E (event cursor declaration 3.3, 5.2): an event type
    // (Registrar::Event), Add<T> / Remove<T> of a component T, or TargetDespawned<R> of a relationship whose
    // source type is R (kernel-follow-target declaration 3.5.3). Fn is a
    // System function (its access derived from its signature and verified)
    // with exactly one On<E>; it may hold MessageReader (it is a reader with a
    // cursor of its own) and Commands, never ExclusiveWorld (so it runs no
    // schedule either). Not a Plan step: it runs where E is triggered, and an
    // Add / Remove observer at the sync point that adds or removes the cell
    // (after the OnAdd hooks, before the OnRemove hooks). Its deferred records
    // go the way of a hook's (F-12).
    template <class E, auto Fn>
    void Observer(ObserverOptions options, std::source_location source = std::source_location::current()) {
        Detail::RequireAccepted<SystemRejectionOfFunction<Fn>()>();
        static_assert(!Detail::ObserverHoldsExclusiveWorld<Fn>(),
                      "GYO_KERNEL_REJECT_OBSERVER_EXCLUSIVE_WORLD: an observer holds no ExclusiveWorld and runs no "
                      "schedule (event cursor declaration 3.3)");
        static_assert(Detail::ObserverTakesOwnEvent<E, Fn>(),
                      "GYO_KERNEL_REJECT_OBSERVER_ON: an observer of E has exactly one On<E> parameter");
        constexpr bool kOfRelationship = Detail::ObservedOf<E>::trigger != ObserverTrigger::TargetDespawned ||
                                         kRelationshipSource<typename Detail::ObservedOf<E>::Type>;
        static_assert(kOfRelationship,
                      "GYO_KERNEL_REJECT_TARGET_DESPAWNED_NOT_RELATIONSHIP: TargetDespawned<R> names a relationship's "
                      "source type (static constexpr RelationshipKind kRelationship and static EntityId TargetOf(const R&), "
                      "registered with Registrar::Relationship<R>)");
        if constexpr (SystemRejectionOfFunction<Fn>() == Rejection::None && !Detail::ObserverHoldsExclusiveWorld<Fn>() &&
                      Detail::ObserverTakesOwnEvent<E, Fn>() && kOfRelationship) {
            using Pointer = typename Detail::Signature<decltype(Fn)>::Pointer;
            RegisterObserver(KeyOf<E>(), Detail::ObservedOf<E>::trigger, KeyOf<typename Detail::ObservedOf<E>::Type>(),
                             std::move(options), Detail::ResolverOf<Pointer>::value,
                             &Detail::InvokerOf<Pointer>::template CallFunction<Fn>, source);
        }
    }

    // An effect id (spec C.1 effects): an opaque side-effect class such as
    // "IO:file". Two Systems declaring the same effect conflict (spec D.1).
    EffectId Effect(std::string name);

    // A named component set (spec C.1 namedSets, S13), owned by this owner.
    // Other owners add members with AddToSet; SetRead<SetTag> reads them all.
    template <class SetTag>
    SetId NamedSet(std::string name) {
        return RegisterNamedSet(KeyOf<SetTag>(), std::move(name));
    }

    // Removes the System of that name from the next BuildPlans on (declaration
    // 3.2 rule 7): it leaves a tombstone (its registrationSeq is not reused;
    // SystemInfo::removed) and its name may be registered again. False, and
    // nothing recorded, when no System of that name is in the table.
    bool RemoveSystem(std::string_view name);

    template <class SetTag, class T>
    void AddToSet() {
        AddSetMember(KeyOf<SetTag>(), KeyOf<T>());
    }

    // Declares resource T as the World's entity allotter (spec A.1): Spawn
    // writes it; without one, a Spawn parameter is D-E3.
    template <class T>
    void Allotter() {
        static_assert(EntityAllotter<T>, "an allotter has std::optional<EntityId> Allot() and bool Owns(EntityId) const");
        DeclareAllotter(KeyOf<T>(), Detail::AllotterOps{&Detail::AllotIn<T>, &Detail::OwnsIn<T>});
    }

    void Schedule(ScheduleOptions options);
    // Inserts a stage before or after an existing stage of a schedule (spec C.2 point 2).
    void InsertStage(std::string_view schedule, std::string_view anchor, StagePlace place, std::string stage);
    void Set(SetOptions options, std::vector<ConditionRef> conditions = {});

    template <auto Fn>
    RegistrationSeq AddSystem(SystemOptions options, std::source_location source = std::source_location::current()) {
        Detail::RequireAccepted<SystemRejectionOfFunction<Fn>()>();
        if constexpr (SystemRejectionOfFunction<Fn>() == Rejection::None) {
            using Pointer = typename Detail::Signature<decltype(Fn)>::Pointer;
            using Resolver = Detail::ResolverOf<Pointer>;
            return RegisterSystem(std::move(options), Resolver::value, Resolver::extractOnly,
                                  &Detail::InvokerOf<Pointer>::template CallFunction<Fn>, source);
        } else {
            return 0;
        }
    }

    template <class F>
    RegistrationSeq AddSystem(SystemOptions options, std::source_location source = std::source_location::current()) {
        Detail::RequireAccepted<SystemRejectionOf<F>()>();
        if constexpr (SystemRejectionOf<F>() == Rejection::None) {
            using Pointer = typename Detail::Signature<decltype(&F::operator())>::Pointer;
            using Resolver = Detail::ResolverOf<Pointer>;
            return RegisterSystem(std::move(options), Resolver::value, Resolver::extractOnly,
                                  &Detail::InvokerOf<Pointer>::template CallLambda<F>, source);
        } else {
            return 0;
        }
    }

    // Hooks (spec F.4): OnAdd / OnRemove of component T, run at sync points in
    // registration order (DI-KS 11).
    template <class T, auto Fn>
    void Hook(HookTrigger trigger, HookOptions options, std::source_location source = std::source_location::current()) {
        Detail::RequireAccepted<SystemRejectionOfFunction<Fn>()>();
        static_assert(!Detail::HookHoldsMessageReader<Fn>(),
                      "GYO_KERNEL_REJECT_HOOK_MESSAGE_READER: a hook is not a message reader; it has no cursor (event "
                      "cursor declaration 3.2)");
        if constexpr (SystemRejectionOfFunction<Fn>() == Rejection::None) {
            RegisterHook(KeyOf<T>(), trigger, std::move(options), Detail::ResolverOf<typename Detail::Signature<decltype(Fn)>::Pointer>::value,
                         &Detail::InvokerOf<typename Detail::Signature<decltype(Fn)>::Pointer>::template CallFunction<Fn>, source);
        }
    }

    // The initial value of component Target, declared by the owner that registered
    // Target: when a cell of Request appears on an entity at a sync point (a
    // spawn bundle, or an insert onto an entity that had none) and the entity
    // has no Target, the kernel puts Fn(request) there at that same sync point,
    // before the OnAdd hooks. Fn is a function `Target Fn(const Request&)`.
    //
    // This is how a component gets its first value from other Systems: they
    // spawn or insert Request, and the kernel fills Target. A Target the
    // entity already has is left as it is; overwriting an existing Request cell
    // does nothing; the Request cell stays on the entity. A Target that is
    // itself the Request of another declaration is filled at the same sync
    // point too. Several Requests may name one Target: on an entity that gets
    // more than one of them in one round, the Request with the lower
    // ComponentId gives the value; a Request that appears through a chain is
    // looked at in the next round, after the direct ones.
    //
    // The kernel counts it as nobody's write (no writer rules); a Module that
    // looks at what writes what (the authority Module's checks) reads the
    // declarations from the read-only registry (InitialValues).
    template <class Target, auto Fn>
    void InitialValue(std::source_location source = std::source_location::current()) {
        using Signature = Detail::InitialValueRequest<Target, decltype(Fn)>;
        static_assert(Signature::valid, "InitialValue<Target, Fn>: Fn is a function `Target Fn(const Request&)`");
        static_assert(!kKeptByKernel<Target>,
                      "GYO_KERNEL_REJECT_RELATIONSHIP_INITIAL_VALUE: a relationship's target is kept by the kernel from "
                      "its sources (DI-KS 29)");
        // The user's Q4 (A): step 5a comes after step 5b, so a source it put would never be checked or attached (DI-KS 30).
        static_assert(!kRelationshipSource<Target>,
                      "GYO_KERNEL_REJECT_RELATIONSHIP_SOURCE_INITIAL_VALUE: a relationship's source is not an initial "
                      "value target; insert or spawn it (DI-KS 29)");
        if constexpr (Signature::valid) {
            using Request = typename Signature::Type;
            static_assert(!std::is_same_v<Target, Request>, "a component is not its own initial value request");
            RegisterInitialValue(KeyOf<Target>(), KeyOf<Request>(), &Detail::PutInitialValue<Target, Request, Fn>, source);
        }
    }

private:
    friend class Registry;
    friend struct TypeKeyCollisionProbe;

    using Shape = Detail::TypeShape;

    Registrar(Detail::RegistryData& data, std::uint32_t owner) : data_(&data), owner_(owner) {}

    ComponentId RegisterComponent(TypeKey key, Shape shape, ComponentOptions options, Detail::MakeColumnFn make);
    void RegisterRelationship(TypeKey source, Shape sourceShape, Detail::MakeColumnFn makeSource, TypeKey target,
                              Shape targetShape, Detail::MakeColumnFn makeTarget, RelationshipKind kind,
                              Detail::RelationshipOps ops);
    ResourceId RegisterResource(TypeKey key, Shape shape, ResourceOptions options, Detail::MakeResourceFn make);
    MessageTypeId RegisterMessage(TypeKey key, Shape shape, MessageOptions options, Detail::MakeMessagesFn make);
    // along, alongName: E::PropagateAlong's key and R::kRelationship.source (none and "" when E does not propagate).
    EventTypeId RegisterEvent(TypeKey key, Shape shape, EventOptions options, std::optional<TypeKey> along,
                              const char* alongName);
    void RegisterObserver(TypeKey event, ObserverTrigger trigger, TypeKey observed, ObserverOptions options,
                          Detail::ResolveFn resolve, Detail::RunFn run, std::source_location source);
    SetId RegisterNamedSet(TypeKey key, std::string name);
    void AddSetMember(TypeKey set, TypeKey component);
    void DeclareAllotter(TypeKey resource, Detail::AllotterOps ops);
    RegistrationSeq RegisterSystem(SystemOptions options, Detail::ResolveFn resolve, bool extractOnly, Detail::RunFn run,
                                   std::source_location source);
    void RegisterHook(TypeKey component, HookTrigger trigger, HookOptions options, Detail::ResolveFn resolve,
                      Detail::RunFn run, std::source_location source);
    void RegisterInitialValue(TypeKey target, TypeKey request, Detail::InitialValueFn put, std::source_location source);

    Detail::RegistryData* data_;
    // Index in the Registry's owner list.
    std::uint32_t owner_;
};

// Test seam for R-E5 (spec C.4: TypeKey address collision). A linker that
// folds two types' anchors gives them one key; a test cannot make a linker do
// that, so it registers a second shape under an existing key through this.
struct TypeKeyCollisionProbe {
    static ComponentId RegisterComponent(Registrar& registrar, TypeKey key, std::size_t size, std::size_t align,
                                         ComponentOptions options);
};

// Test seam for spec J-20 ("in a test build, shuffling the internal containers
// gives the same Plan"): a non-zero seed makes the Scheduler scan Systems in
// reverse and rotate every successor list before it orders anything. The Plan
// must not change; a Plan that changes depends on container order.
struct SchedulerShuffleProbe {
    static void Set(Registry& registry, std::uint32_t seed);
};

// The kernel's own resource (spec section "reading" / A.6; DI-KS 24): the
// access verification switch, breakOnKernelError and the product's default hook
// round limit (spec F-12). Development and tuning settings only: the Host, a
// System (Res / ResMut), a hook, a run condition and ExclusiveWorld may read
// and write it, at any time. The kernel reads it once, when each
// WorldExecutor::Run call starts, so a change counts from the next Run (a nested
// RunSchedule does not read it again). Without it the defaults below are used.
// One per World. Registered by the Registry before any owner (ResourceId 0).
// hookRoundLimit is in no fingerprint; 0 is a GYO_ASSERT when a Run starts.
struct KernelSettings {
    // Not simulation data (LIM-6: in no digest): left out of World::Summary, so
    // the summary does not depend on the verification switch.
    static constexpr bool kInSummary = false;

    bool accessVerification = false;
    bool breakOnKernelError = false;
    std::uint32_t hookRoundLimit = 8;
};

enum class AccessKind : std::uint8_t {
    Component,
    Resource,
    Message,
};

struct AccessKey {
    AccessKind kind;
    std::uint32_t id;

    friend constexpr bool operator==(const AccessKey&, const AccessKey&) = default;
    friend constexpr bool operator<(const AccessKey& a, const AccessKey& b) {
        return a.kind != b.kind ? a.kind < b.kind : a.id < b.id;
    }
};

// The derived half of a SystemDescriptor (spec B.1), in ids, after Finish.
// Vectors are sorted and unique.
struct AccessSet {
    // Immediate reads and writes: components, resources (the allotter included
    // for Spawn), messages. Run-condition reads and SetRead
    // expansions are in reads.
    std::vector<AccessKey> reads;
    std::vector<AccessKey> writes;
    // With / Without / Changed / Added: membership reads, no conflict (spec D.1).
    std::vector<ComponentId> membershipReads;
    // CommandsFor inserts and removes, Spawn / SpawnWithId bundles.
    std::vector<ComponentId> deferredWrites;
    // The part of deferredWrites that can add a cell: CommandsFor inserts and
    // bundle components, not removes. Only these make a sync point fill a
    // component (Registrar::InitialValue).
    std::vector<ComponentId> deferredInserts;
    std::vector<SetId> setReads;
    // Component and resource ids of the extract source Registry.
    std::vector<AccessKey> extractReads;
    // The components and resources an ExclusiveWorld<Writes<T...>> lists
    // (DI-KS 1; components too since v8-arch-gyo2-authority-rollback step 2,
    // authority declaration 5.8): an annotation for the authority Module to
    // read; not a write, no conflict.
    std::vector<AccessKey> annotatedWrites;
    bool changeFilters = false;
    bool local = false;
    bool exclusive = false;
    bool diagnostics = false;
    bool despawn = false;
    bool spawn = false;
    bool untypedCommands = false;
};

struct ColumnInfo {
    std::string name;
    std::size_t size;
    std::size_t align;
    bool trivialRelocate;
    // Whether World::Summary hashes the column (false: the type declares kInSummary = false).
    bool inSummary;
    std::string owner;
};

struct ResourceInfo {
    std::string name;
    std::size_t size;
    std::size_t align;
    bool threadBound;
    // Whether World::Summary hashes the resource (false: the type declares kInSummary = false).
    bool inSummary;
    std::string owner;
};

// One reader of a message type (event cursor declaration 3.2): a System's
// mount, one of that mount's run conditions, or an observer. A hook is never one.
struct MessageReaderInfo {
    // The System's name, or the observer's.
    std::string system;
    // The mount's schedule; empty for an observer.
    std::string schedule;
    // The run condition's name; empty for the System itself.
    std::string condition;
    bool observer = false;

    friend bool operator==(const MessageReaderInfo&, const MessageReaderInfo&) = default;
};

// One writer of a message type (authority-rollback declaration 2.2; the
// rollback Module's cross-schedule message check reads it): a System's mount,
// a hook or an observer, each writing through MessageWriter<M>.
struct MessageWriterInfo {
    // The System's, hook's or observer's name.
    std::string system;
    // The mount's schedule; empty for a hook or an observer.
    std::string schedule;
    bool hook = false;
    bool observer = false;

    friend bool operator==(const MessageWriterInfo&, const MessageWriterInfo&) = default;
};

struct MessageInfo {
    std::string name;
    std::string owner;
    std::uint32_t capacity = 1024;
    // Whether World::Summary hashes the buffer (false: the type declares kInSummary = false).
    bool inSummary = true;
    // Derived at every BuildPlans: every reader, by (registrationSeq, mount,
    // condition) order, then the observers in Registrar::Observer order (DI-KS 25).
    std::vector<MessageReaderInfo> readers;
    // Derived at every BuildPlans, in the same shape: every System mount by
    // (registrationSeq, mount) order, then the hooks in Registrar::Hook order,
    // then the observers in Registrar::Observer order.
    std::vector<MessageWriterInfo> writers;
};

// One pushed event type (Registrar::Event).
struct EventInfo {
    std::string name;
    std::string owner;
    // The source component of the relationship its triggers propagate along
    // (E::PropagateAlong; kernel event propagation declaration 5.1); empty when
    // they do not propagate.
    std::string propagateAlong;
};

// One observer (Registrar::Observer; event cursor declaration 5.2): what it
// watches (trigger and the event type id or component id), its access, who
// registered it.
struct ObserverInfo {
    std::string name;
    ObserverTrigger trigger;
    std::uint32_t id;
    AccessSet access;
    std::string source;
    std::string owner;
};

struct SystemInfo {
    std::string name;
    RegistrationSeq registrationSeq;
    std::vector<Mount> mounts;
    AccessSet access;
    // "file:line" of the registration (spec B.1 source).
    std::string source;
    std::string owner;
    // The effects it declares, as ids (Registrar::Effect), ascending.
    std::vector<EffectId> effects;
    // A tombstone (Registrar::RemoveSystem): it does not run; its
    // registrationSeq is not given to another System.
    bool removed = false;
};

// One hook (Registrar::Hook; declaration 3.3).
struct HookInfo {
    std::string name;
    HookTrigger trigger;
    ComponentId component;
    AccessSet access;
    std::string source;
    std::string owner;
};

// One initial value declaration (Registrar::InitialValue), in the order the
// sync point applies them: (request, target) ascending.
struct InitialValueInfo {
    ComponentId target;
    ComponentId request;
    std::string owner;
    std::string source;
};

// One schedule: its options, stages in their final order (InsertStage applied).
struct ScheduleInfo {
    ScheduleOptions options;
    std::string owner;
};

// One named System set (Registrar::Set): its options (before / after of the
// set included) and its run conditions' identities (ConditionRef::Identity).
struct SetInfo {
    SetOptions options;
    std::vector<std::string> conditions;
    std::string owner;
};

// One effect (Registrar::Effect), indexed by EffectId. Effect 0 is the kernel's
// Diagnostics (spec S-8): no System declares it by name; DiagnosticsWriter<T>
// marks the access set instead.
struct EffectInfo {
    std::string name;
    std::string owner;
};

// One named component set (Registrar::NamedSet; spec S13), indexed by SetId.
// Its members: FrozenRegistry::SetMembers.
struct NamedSetInfo {
    std::string name;
    std::string owner;
};

// One relationship (Registrar::Relationship<R> and the kernel's ChildOf; DI-KS
// 29, 34), in the order of the relationship table: ChildOf first, then the
// order the sync point applies them in.
struct RelationshipInfo {
    ComponentId source;
    ComponentId target;
    OnTargetDespawn onTargetDespawn;
    SourcesPerTarget sources;
};

// Where an edge of a schedule's resolved order comes from (FrozenRegistry::OrderGraph).
enum class OrderSource : std::uint8_t {
    // Stage order alone (through stage ends).
    Stage,
    // A before / after naming the System or one of its sets.
    Declared,
    // A path through sync points with a declared before / after on it (to or
    // from a named sync point).
    SyncPoint,
    // A conflicting pair with no order, ordered by registration (TieBreaks).
    TieBreak,
};

// One edge of a schedule's resolved order, System to System: sets and sync
// points are expanded, so first runs before second in the schedule's Plan.
struct OrderEdge {
    std::string first;
    std::string second;
    OrderSource source;

    friend bool operator==(const OrderEdge&, const OrderEdge&) = default;
};

// What an unresolved order asked for (UnresolvedOrder::relation).
enum class OrderRelation : std::uint8_t {
    Before,
    After,
    // Joining a set the schedule does not declare (no Registrar::Set).
    InSet,
};

// One order or set membership whose target the schedule does not have: the
// Module that registers it was not loaded, or the target was removed
// (RemoveSystem). It makes no edge and is no startup error; it is listed for
// diagnosis only (FrozenRegistry::UnresolvedOrders). An order to a declared set
// with no members is resolved: it makes no edge and is not listed.
struct UnresolvedOrder {
    std::string schedule;
    // The System or set that declared the order.
    std::string subject;
    // The subject is a set (SetOptions), not a System.
    bool subjectIsSet;
    OrderRelation relation;
    std::string target;
    // The target is a set label's (always for InSet).
    bool targetIsSet;

    friend bool operator==(const UnresolvedOrder&, const UnresolvedOrder&) = default;
};

// One conflicting pair with no order path that the Scheduler ordered by
// registration (spec D.2 step 10): listed at diagnostic level.
// There is no ambiguity error (v8-arch-gyo2-no-ambiguity-detection): a Serial
// schedule runs the two in some order anyway, and the kernel does not promise
// a result that is the same in every registration order (DI-KS 5).
struct TieBreak {
    std::string schedule;
    std::string first;
    std::string second;
};

// The read-only, versioned view of a Registry (DI-KS 25). The object itself
// stays valid as long as the Registry; the spans and pointers it hands out
// (Systems(), PlanOf, SystemNamed, ...) are valid for the current version only:
// a successful BuildPlans makes them stale. Changes go through Registrar only.
class FrozenRegistry {
public:
    // 0 before the first successful BuildPlans; 1 after it; +1 at every later
    // successful BuildPlans; a failed one keeps it.
    [[nodiscard]] std::uint64_t Version() const noexcept;

    template <class T>
    [[nodiscard]] std::optional<ComponentId> ComponentIdOf() const {
        return FindComponent(KeyOf<T>());
    }
    template <class T>
    [[nodiscard]] std::optional<ResourceId> ResourceIdOf() const {
        return FindResource(KeyOf<T>());
    }
    template <class E>
    [[nodiscard]] std::optional<MessageTypeId> MessageIdOf() const {
        return FindMessage(KeyOf<E>());
    }
    template <class E>
    [[nodiscard]] std::optional<EventTypeId> EventIdOf() const {
        return FindEvent(KeyOf<E>());
    }

    [[nodiscard]] std::span<const ColumnInfo> Components() const noexcept;
    [[nodiscard]] std::span<const ResourceInfo> Resources() const noexcept;
    [[nodiscard]] std::span<const MessageInfo> Messages() const noexcept;
    [[nodiscard]] std::span<const SystemInfo> Systems() const noexcept;
    [[nodiscard]] const SystemInfo* SystemNamed(std::string_view name) const noexcept;
    [[nodiscard]] std::span<const Plan> Plans() const noexcept;
    [[nodiscard]] const Plan* PlanOf(std::string_view schedule) const noexcept;
    [[nodiscard]] std::span<const TieBreak> TieBreaks() const noexcept;
    [[nodiscard]] std::span<const HookInfo> Hooks() const noexcept;
    [[nodiscard]] std::span<const EventInfo> Events() const noexcept;
    // In Registrar::Observer order (not the order they run in).
    [[nodiscard]] std::span<const ObserverInfo> Observers() const noexcept;
    [[nodiscard]] std::span<const InitialValueInfo> InitialValues() const noexcept;
    [[nodiscard]] std::span<const ScheduleInfo> Schedules() const noexcept;
    [[nodiscard]] std::span<const SetInfo> Sets() const noexcept;
    // The resolved order of one schedule, System to System, each edge with its
    // source, in (first, second) registrationSeq order; empty for an unknown
    // schedule. A rollback Module reads it (its Derived order check, R-7) instead
    // of resolving the order rules again.
    [[nodiscard]] std::span<const OrderEdge> OrderGraph(std::string_view schedule) const noexcept;
    // Every order and set membership with no target in its schedule: schedule
    // by schedule in registration order; within one, Systems in registrationSeq
    // order, then sets in registration order. An author's test may require it
    // to be empty.
    [[nodiscard]] std::span<const UnresolvedOrder> UnresolvedOrders() const noexcept;
    // Members of a named set (spec S13), in registration order of the members.
    [[nodiscard]] std::vector<ComponentId> SetMembers(SetId set) const;
    [[nodiscard]] std::span<const EffectInfo> Effects() const noexcept;
    [[nodiscard]] std::span<const NamedSetInfo> NamedSets() const noexcept;
    // The resource declared with Registrar::Allotter<T>(); none when no owner declared one.
    [[nodiscard]] std::optional<ResourceId> Allotter() const noexcept;
    [[nodiscard]] std::span<const RelationshipInfo> Relationships() const noexcept;

private:
    friend class Registry;
    explicit FrozenRegistry(const Detail::RegistryData& data) : data_(&data) {}

    [[nodiscard]] std::optional<ComponentId> FindComponent(TypeKey key) const noexcept;
    [[nodiscard]] std::optional<ResourceId> FindResource(TypeKey key) const noexcept;
    [[nodiscard]] std::optional<MessageTypeId> FindMessage(TypeKey key) const noexcept;
    [[nodiscard]] std::optional<EventTypeId> FindEvent(TypeKey key) const noexcept;

    const Detail::RegistryData* data_;
};

class Registry {
public:
    // Registration goes through Register, then BuildPlans.
    Registry();
    ~Registry();
    Registry(const Registry&) = delete;
    Registry& operator=(const Registry&) = delete;

    // The Registry an extract schedule reads from (spec H.6); before the first
    // BuildPlans only. The source must have built its Plans at least once when
    // this Registry builds (D-E14).
    void SetExtractSource(const Registry& source);

    // Step 1 (declaration 3.2): opens a Registrar for owner, calls
    // build(Registrar&) and closes the Registrar when build returns. Ok: what
    // build registered takes effect at the next successful BuildPlans. Err
    // DynamicInsertRefused (a Runtime Error; the Registry and every World are
    // unchanged): a live World made from this Registry declares no dynamic
    // insert. GYO_ASSERT: called inside build, or while a World made from
    // this Registry is inside a Run (from its Systems, hooks, initial value
    // functions or other Worlds they run), or after a failed first round.
    template <class Build>
    Engine::Base::Result<void, KernelError> Register(RegistrationOwner owner, Build&& build) {
        Engine::Base::Result<std::uint32_t, KernelError> opened = OpenRegistrar(std::move(owner));
        if (!opened) return Engine::Base::Err(std::move(opened).error());
        RegistrarScope scope(*this);
        Registrar registrar(Target(), *opened);
        std::forward<Build>(build)(registrar);
        return {};
    }

    // Step 2. Ok: the version +1, the Plans are built again;
    // the Worlds made from this Registry attach the next time they are used.
    // With nothing registered since the last BuildPlans: nothing happens, the
    // version stays. Err: every startup error at once; the round is dropped and
    // the Registry and its Worlds stay on the previous version (a failed first
    // round leaves the Registry unusable).
    Engine::Base::Result<void, StartupReport> BuildPlans();

    // DI-KS 38 (v8-arch-gyo2-sdl-r1b): a later round in which this Registry's
    // extract schedules read source instead of the current one. After the first
    // successful BuildPlans only (before it, SetExtractSource). It takes effect
    // when the round builds (BuildPlans, or StagePlans then CommitPlans): the
    // Extract parameters resolve against source again (D-E14 when source has no
    // Plans, R-E4 when it lacks a type read). Err DynamicInsertRefused, as
    // Register (DI-KS 26): nothing changes. GYO_ASSERT as Register, and with a
    // staged round.
    Engine::Base::Result<void, KernelError> ReplaceExtractSource(const Registry& source);

    // Builds the later round as BuildPlans does but keeps it aside: the Registry
    // and its Worlds stay on the current version until CommitPlans, or
    // DiscardRegistrations drops it. Lets a caller build the rounds of several
    // Registries and take all of them or none (DI-KS 38). Err: as BuildPlans;
    // the round is dropped, as when an exception leaves it. GYO_ASSERT: no later round open, a staged one, or
    // as BuildPlans.
    Engine::Base::Result<void, StartupReport> StagePlans();
    // Takes the staged round in: the version +1, as a successful BuildPlans.
    // Only moves, so it throws nothing (a failed GYO_ASSERT aside: no staged
    // round, or a World made from this Registry inside a Run).
    void CommitPlans();

    // Drops the round registered since the last BuildPlans, staged or not (its ids are void).
    void DiscardRegistrations();

    // Whether a BuildPlans has succeeded.
    [[nodiscard]] bool IsFrozen() const noexcept;
    // The read-only view (DI-KS 25). GYO_ASSERT: only after a successful
    // BuildPlans.
    [[nodiscard]] const FrozenRegistry& Frozen() const;

private:
    friend struct SchedulerShuffleProbe;
    // The World is made from the tables (storage factories, hooks, the
    // allotter), keeps the two World counters and attaches to new versions.
    friend class World;

    // Closes the Registrar on every way out of build (an exception included:
    // what was registered stays in the round, for the caller to drop or keep).
    class RegistrarScope {
    public:
        explicit RegistrarScope(Registry& registry) noexcept : registry_(registry) {}
        ~RegistrarScope() { registry_.CloseRegistrar(); }
        RegistrarScope(const RegistrarScope&) = delete;
        RegistrarScope& operator=(const RegistrarScope&) = delete;

    private:
        Registry& registry_;
    };

    // Ok: the owner's index in the table this round writes (Target()).
    Engine::Base::Result<std::uint32_t, KernelError> OpenRegistrar(RegistrationOwner owner);
    // The checks of a new round and, after the first successful BuildPlans, its
    // pending copy (DI-KS 26). who names the caller in the refusal.
    Engine::Base::Result<void, KernelError> OpenRound(const std::string& who);
    void CloseRegistrar() noexcept;
    // The table the open round writes: the pending copy after the first
    // successful BuildPlans, the tables themselves before it.
    [[nodiscard]] Detail::RegistryData& Target() noexcept;
    // GYO_ASSERT: no World made from this Registry is inside a Run
    // (declaration 3.2 rule 4).
    void RequireNoWorldRunning() const;

    std::unique_ptr<Detail::RegistryData> data_;
    // The round registered after the first successful BuildPlans; null otherwise.
    std::unique_ptr<Detail::RegistryData> pending_;
    // pending_ has built (StagePlans) and waits for CommitPlans.
    bool staged_ = false;
    FrozenRegistry frozen_;
};

} // namespace GYO::Kernel
