#pragma once

// The kernel tests' fingerprint of a frozen Registry and of a Plan: a SHA-256 over
// what FrozenRegistry shows to every reader, so "the same Registry" can be checked
// across runs, link orders and platforms (spec R-1 / J-18, D-1 / J-20; DI-KS 3, 4,
// 26). Test code only: the kernel keeps no fingerprint of its own
// (v8-arch-gyo2-registry-fingerprint). It reads public reads only and has no format
// version: a value is compared with a golden of the same commit.
//
// Left out: registration sites (file paths differ per checkout), the order of the
// owner list (each entry's owner is in), the relationship table (user's decision
// for #387 Q2 B), and the functions of declarations (addresses differ per build).
// Sizes are hashed as the platform reports them (the kernel tests use fixed-width
// types).

#include "engine/base/Sha256.hpp"
#include "engine/kernel/Registry.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace GYO::Test::Kernel {

namespace FingerprintDetail {

using namespace ::GYO::Kernel;

class Bytes {
public:
    void U8(std::uint8_t value) { bytes_.push_back(static_cast<std::byte>(value)); }
    void Flag(bool value) { U8(value ? 1U : 0U); }
    template <class E>
    void Enum(E value) {
        U8(static_cast<std::uint8_t>(value));
    }
    void U32(std::uint64_t value) {
        for (int shift = 0; shift < 32; shift += 8) U8(static_cast<std::uint8_t>((value >> shift) & 0xFFU));
    }
    void Str(const std::string& text) {
        U32(text.size());
        for (char c : text) U8(static_cast<std::uint8_t>(c));
    }
    void Strings(const std::vector<std::string>& texts) {
        U32(texts.size());
        for (const std::string& text : texts) Str(text);
    }
    void Targets(const std::vector<OrderTarget>& targets) {
        U32(targets.size());
        for (const OrderTarget& target : targets) {
            Str(target.Name());
            Flag(target.IsSet());
        }
    }
    void Sets(const std::vector<SetTarget>& sets) {
        U32(sets.size());
        for (const SetTarget& set : sets) Str(set.Name());
    }
    template <class T>
    void Ids(const std::vector<T>& ids) {
        U32(ids.size());
        for (T id : ids) U32(id);
    }
    void Keys(const std::vector<AccessKey>& keys) {
        U32(keys.size());
        for (const AccessKey& key : keys) {
            Enum(key.kind);
            U32(key.id);
        }
    }
    [[nodiscard]] std::string Finish() const { return ::GYO::Engine::Base::Sha256(bytes_); }

private:
    std::vector<std::byte> bytes_;
};

inline void Access(Bytes& out, const AccessSet& access) {
    out.Keys(access.reads);
    out.Keys(access.writes);
    out.Ids(access.membershipReads);
    out.Ids(access.deferredWrites);
    out.Ids(access.deferredInserts);
    out.Ids(access.setReads);
    out.Keys(access.extractReads);
    out.Keys(access.annotatedWrites);
    out.Flag(access.changeFilters);
    out.Flag(access.local);
    out.Flag(access.exclusive);
    out.Flag(access.diagnostics);
    out.Flag(access.despawn);
    out.Flag(access.spawn);
    out.Flag(access.untypedCommands);
}

inline void MountBytes(Bytes& out, const Mount& mount) {
    out.Str(mount.schedule);
    out.Str(mount.stage);
    out.Targets(mount.before);
    out.Targets(mount.after);
    out.Sets(mount.sets);
    out.U32(mount.conditions.size());
    for (const ConditionRef& condition : mount.conditions) out.Str(condition.Identity());
}

inline void LimitBytes(Bytes& out, const std::optional<std::uint32_t>& limit) {
    out.Flag(limit.has_value());
    if (limit) out.U32(*limit);
}

} // namespace FingerprintDetail

// A Plan: its schedule, each step's kind and name, the hook round limit.
[[nodiscard]] inline std::string PlanFingerprintOf(const ::GYO::Kernel::Plan& plan) {
    FingerprintDetail::Bytes out;
    out.Str("gyo.test.plan");
    out.Str(plan.schedule);
    out.U32(plan.steps.size());
    for (const ::GYO::Kernel::Step& step : plan.steps) {
        out.Enum(step.kind);
        out.Str(step.name);
    }
    FingerprintDetail::LimitBytes(out, plan.hookRoundLimit);
    return out.Finish();
}

// A frozen Registry, in the order of its public reads.
[[nodiscard]] inline std::string RegistryFingerprintOf(const ::GYO::Kernel::FrozenRegistry& registry) {
    using namespace ::GYO::Kernel;
    FingerprintDetail::Bytes out;
    out.Str("gyo.test.registry");
    out.U32(registry.Components().size());
    for (const ColumnInfo& info : registry.Components()) {
        out.Str(info.name);
        out.U32(info.size);
        out.U32(info.align);
        out.Str(info.owner);
    }
    out.U32(registry.Resources().size());
    for (const ResourceInfo& info : registry.Resources()) {
        out.Str(info.name);
        out.U32(info.size);
        out.U32(info.align);
        out.Flag(info.threadBound);
        out.Str(info.owner);
    }
    out.U32(registry.Messages().size());
    for (const MessageInfo& info : registry.Messages()) {
        out.Str(info.name);
        out.U32(info.capacity);
        out.Str(info.owner);
    }
    out.U32(registry.Effects().size());
    for (const EffectInfo& info : registry.Effects()) {
        out.Str(info.name);
        out.Str(info.owner);
    }
    out.U32(registry.NamedSets().size());
    for (std::size_t id = 0; id < registry.NamedSets().size(); ++id) {
        out.Str(registry.NamedSets()[id].name);
        out.Str(registry.NamedSets()[id].owner);
        out.Ids(registry.SetMembers(static_cast<SetId>(id)));
    }
    out.Flag(registry.Allotter().has_value());
    out.U32(registry.Allotter().value_or(0));
    out.U32(registry.Schedules().size());
    for (const ScheduleInfo& schedule : registry.Schedules()) {
        out.Str(schedule.options.name);
        out.Flag(schedule.options.extract);
        out.Strings(schedule.options.stages);
        out.U32(schedule.options.syncPoints.size());
        for (const SyncPointOptions& sync : schedule.options.syncPoints) {
            out.Str(sync.name);
            out.Str(sync.stage);
        }
        out.Enum(schedule.options.executor);
        FingerprintDetail::LimitBytes(out, schedule.options.hookRoundLimit);
        out.Str(schedule.owner);
    }
    out.U32(registry.Sets().size());
    for (const SetInfo& set : registry.Sets()) {
        out.Str(set.options.name);
        out.Str(set.options.schedule);
        out.Targets(set.options.before);
        out.Targets(set.options.after);
        out.Strings(set.conditions);
        out.Str(set.owner);
    }
    std::size_t live = 0;
    for (const SystemInfo& system : registry.Systems()) live += system.removed ? 0 : 1;
    out.U32(live);
    for (const SystemInfo& system : registry.Systems()) {
        if (system.removed) continue;
        out.Str(system.name);
        out.Ids(system.effects);
        out.U32(system.mounts.size());
        for (const Mount& mount : system.mounts) FingerprintDetail::MountBytes(out, mount);
        FingerprintDetail::Access(out, system.access);
        out.Str(system.owner);
    }
    out.U32(registry.Hooks().size());
    for (const HookInfo& hook : registry.Hooks()) {
        out.Str(hook.name);
        out.U32(hook.component);
        out.Enum(hook.trigger);
        FingerprintDetail::Access(out, hook.access);
        out.Str(hook.owner);
    }
    out.U32(registry.Events().size());
    for (const EventInfo& info : registry.Events()) {
        out.Str(info.name);
        out.Str(info.owner);
        out.Str(info.propagateAlong);
    }
    out.U32(registry.Observers().size());
    for (const ObserverInfo& observer : registry.Observers()) {
        out.Str(observer.name);
        out.Enum(observer.trigger);
        out.U32(observer.id);
        FingerprintDetail::Access(out, observer.access);
        out.Str(observer.owner);
    }
    out.U32(registry.InitialValues().size());
    for (const InitialValueInfo& rule : registry.InitialValues()) {
        out.U32(rule.target);
        out.U32(rule.request);
        out.Str(rule.owner);
    }
    out.U32(registry.Plans().size());
    for (const Plan& plan : registry.Plans()) out.Str(PlanFingerprintOf(plan));
    return out.Finish();
}

} // namespace GYO::Test::Kernel
