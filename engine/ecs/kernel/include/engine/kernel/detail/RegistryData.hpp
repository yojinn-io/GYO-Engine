#pragma once

// Internal to the kernel (namespace Detail; included only by engine/kernel/src, kept under include/ so the include
// path stays engine/kernel/..., spec J-9 K5): the Registry's tables. Shared by Registry.cpp
// (registration, resolution, startup checks) and Scheduler.cpp (Plans).

#include "engine/kernel/Registry.hpp"
#include "engine/kernel/detail/RelationshipOps.hpp"

#include <cstdint>
#include <optional>
#include <source_location>
#include <string>
#include <vector>

namespace GYO::Kernel::Detail {

// The kernel's own registrations (KernelSettings, effect Diagnostics) belong
// to no registration owner.
inline constexpr std::uint32_t kKernelOwner = 0xFFFFFFFFU;
inline constexpr const char* kKernelOwnerName = "kernel";
inline constexpr const char* kDiagnosticsEffect = "Diagnostics";

enum class TypeRole : std::uint8_t {
    Component,
    Resource,
    Message,
    SetTag,
    Event,
};

struct TypeEntry {
    TypeKey key;
    std::size_t size;
    std::size_t align;
    TypeRole role;
    std::uint32_t id;
    std::uint32_t owner;
};

struct EffectRecord {
    std::string name;
    std::uint32_t owner;
};

struct NamedSetRecord {
    std::string name;
    TypeKey key;
    std::uint32_t owner;
    std::vector<TypeKey> pendingMembers;
    std::vector<std::uint32_t> memberOwners;
    std::vector<ComponentId> members;
};

struct ScheduleRecord {
    ScheduleOptions options;
    std::uint32_t owner;
};

struct SetRecord {
    SetOptions options;
    std::vector<ConditionRef> conditions;
    std::uint32_t owner;
    // Filled at finish: reads of the set's conditions.
    std::vector<AccessKey> conditionReads;
    std::vector<ComponentId> conditionMembership;
};

struct SystemRecord {
    SystemOptions options;
    ResolveFn resolve;
    bool extractOnly;
    RunFn run;
    std::source_location source;
    std::uint32_t owner;
    RegistrationSeq seq;
    // Filled at every BuildPlans (cleared first).
    AccessSet access;
    std::vector<EffectId> effects;
    // Registrar::RemoveSystem: a tombstone. seq stays its index in systems (the
    // Scheduler, the Plans and the Executor index by it); never resolved,
    // checked, planned or hashed.
    bool removed = false;
};

struct HookRecord {
    std::string name;
    TypeKey component;
    HookTrigger trigger;
    ResolveFn resolve;
    RunFn run;
    std::source_location source;
    std::uint32_t owner;
    // Filled at finish.
    std::optional<ComponentId> componentId;
    AccessSet access;
};

// One observer (Registrar::Observer; event cursor declaration 3.3).
struct ObserverRecord {
    std::string name;
    ObserverTrigger trigger;
    // The observer's E (On<E>'s key) and what it names: the event type, or the
    // component of Add<T> / Remove<T>.
    TypeKey event;
    TypeKey observed;
    ResolveFn resolve;
    RunFn run;
    std::source_location source;
    std::uint32_t owner;
    // Filled at finish: the event type id or component id, and the access set.
    std::optional<std::uint32_t> observedId;
    AccessSet access;
};

struct InitialValueRecord {
    TypeKey target;
    TypeKey request;
    InitialValueFn put;
    std::source_location source;
    std::uint32_t owner;
    // Filled at finish.
    ComponentId targetId = 0;
    ComponentId requestId = 0;
};

// One relationship (Registrar::Relationship<R>; DI-KS 29, 34): its source and target components, its
// declaration (R::kRelationship) and the operations on its two columns.
struct RelationshipRecord {
    ComponentId source = 0;
    ComponentId target = 0;
    RelationshipKind kind;
    RelationshipOps ops;
    // An observer of TargetDespawned<R> exists (kernel-follow-target declaration 3.5.3): only then are its
    // notices collected. Resolved every round.
    bool targetDespawnedObserved = false;
};

// One event type's propagation (kernel event propagation declaration 5.1), at the event type id's position:
// the relationship source type its PropagateAlong names, and, resolved every round, that relationship's row
// of the relationship table.
struct EventPropagation {
    std::optional<TypeKey> along;
    // R::kRelationship.source, for the startup error when R is not registered as a relationship.
    std::string alongName;
    std::optional<std::uint32_t> row;
};

// The size of each registration input when the pending copy of a later round
// was made: what is at or past these counts was registered in this round
// (declaration 3.2 rule 6, R-E7).
struct RoundBase {
    std::size_t components = 0;
    std::size_t namedSets = 0;
    std::vector<std::size_t> setMembers;
    std::size_t schedules = 0;
    std::size_t systems = 0;
    std::size_t hooks = 0;
    std::size_t observers = 0;
    std::size_t initialValues = 0;
    std::size_t allotterDeclarations = 0;
};

// One schedule's resolved order (FrozenRegistry::OrderGraph), built with its Plan.
struct ScheduleOrder {
    std::string schedule;
    std::vector<OrderEdge> edges;
};

struct RegistryData {
    // Registration owners in the order of their first Register (the owner
    // index of every record is a position here).
    std::vector<RegistrationOwner> owners;
    std::vector<TypeEntry> types;
    std::vector<ColumnInfo> components;
    std::vector<ResourceInfo> resources;
    std::vector<MessageInfo> messages;
    std::vector<EventInfo> events;
    std::vector<EventPropagation> eventPropagation;
    std::vector<EffectRecord> effects;
    std::vector<NamedSetRecord> namedSets;
    std::vector<ScheduleRecord> schedules;
    std::vector<SetRecord> sets;
    std::vector<SystemRecord> systems;
    std::vector<HookRecord> hooks;
    std::vector<ObserverRecord> observers;
    // After finish: (requestId, targetId) ascending, the order the World applies them in.
    std::vector<InitialValueRecord> initialValues;
    // The World's storage factories, one per component, resource and event id
    // (Detail/Storage.hpp); the World is made from them (World.cpp).
    std::vector<MakeColumnFn> columnMakers;
    std::vector<MakeResourceFn> resourceMakers;
    std::vector<MakeMessagesFn> messageMakers;
    std::vector<TypeKey> allotterDeclarations;
    std::vector<AllotterOps> allotterDeclarationOps;
    AllotterOps allotterOps;
    std::vector<std::uint32_t> allotterOwners;
    std::optional<ResourceId> allotter;
    ResourceId kernelSettings = 0;
    // The relationship table, in registration order: the order every apply step handles several
    // relationships in (DI-KS 34). The kernel's ChildOf is the first row, registered before any owner, so
    // ChildOf and Children are ComponentId 0 and 1 in every Registry; a later round appends rows.
    std::vector<RelationshipRecord> relationships;
    const RegistryData* extractSource = nullptr;
    // Test seam (spec J-20): non-zero reorders the Scheduler's internal containers.
    std::uint32_t schedulerShuffle = 0;
    bool extractSourceSet = false;

    std::vector<StartupError> errors;
    // The first BuildPlans has started: SetExtractSource is closed.
    bool finished = false;
    // True only while a Register call's build callable runs (Registrar asserts it).
    bool building = false;
    // A BuildPlans has succeeded (version >= 1).
    bool frozen = false;
    // The first round failed: the Registry is not usable.
    bool failed = false;
    // The first round has a Register since the Registry was made or discarded.
    bool registered = false;
    // FrozenRegistry::Version (DI-KS 25).
    std::uint64_t version = 0;
    // Set in a later round's pending copy.
    RoundBase base;
    // Derived at every BuildPlans (cleared first; declaration 3.2 rule 2).
    std::vector<Plan> plans;
    std::vector<TieBreak> ties;
    std::vector<SystemInfo> systemInfos;
    std::vector<HookInfo> hookInfos;
    std::vector<ObserverInfo> observerInfos;
    // Every observer index in the order the observers of one trigger run: by
    // name (unique), so the same registrations give the same order and an
    // order of registration gives none (event cursor declaration 3.3).
    std::vector<std::uint32_t> observerOrder;
    std::vector<InitialValueInfo> initialValueInfos;
    std::vector<ScheduleInfo> scheduleInfos;
    std::vector<SetInfo> setInfos;
    std::vector<EffectInfo> effectInfos;
    std::vector<NamedSetInfo> namedSetInfos;
    std::vector<RelationshipInfo> relationshipInfos;
    std::vector<ScheduleOrder> orders;
    std::vector<UnresolvedOrder> unresolvedOrders;
    // The Worlds made from this Registry that are alive, those of them that
    // declare no dynamic insert, and those inside a WorldExecutor::Run (DI-KS
    // 26). The first two are changed by World's constructor and destructor,
    // the third by Run (raised on entry, lowered on every way out; a nested
    // RunSchedule does not count again); all through a const pointer, never
    // copied into or out of a pending round. Not the Worlds themselves: the
    // Registry does not know them. Not atomic (kernel_guard K3): another
    // thread's Run is the caller's rule (CCR-5).
    mutable std::uint32_t liveWorlds = 0;
    mutable std::uint32_t refusingWorlds = 0;
    mutable std::uint32_t runningWorlds = 0;

    [[nodiscard]] std::string OwnerName(std::uint32_t owner) const;
    [[nodiscard]] const TypeEntry* FindType(TypeKey key) const noexcept;
    [[nodiscard]] const ScheduleRecord* FindSchedule(const std::string& name) const noexcept;

    void Error(StartupCode code, std::string rule, std::string message, std::vector<std::string> subjects = {},
               std::vector<std::string> sources = {});
};

[[nodiscard]] std::string SourceText(const std::source_location& source);

// The relationship whose source is component; nullptr when it is no relationship's source.
[[nodiscard]] inline const RelationshipRecord* RelationshipOfSource(const RegistryData& data, ComponentId component) noexcept {
    for (const RelationshipRecord& row : data.relationships) {
        if (row.source == component) return &row;
    }
    return nullptr;
}

// Scheduler.cpp: builds every schedule's Plan into data.plans and its resolved
// order into data.orders and its unresolved orders into data.unresolvedOrders,
// reporting D-E5, D-E6 into data.errors.
// Access sets must be resolved.
void BuildPlans(RegistryData& data);

} // namespace GYO::Kernel::Detail
