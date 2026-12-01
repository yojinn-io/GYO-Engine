#include "Snapshot.hpp"

#include "engine/base/Assert.hpp"
#include "engine/kernel/Registry.hpp"
#include "engine/logging/RecordBuilder.hpp"
#include "engine/logging/Write.hpp"
#include "engine/world_inspection/Inspect.hpp"

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace GYO::Engine::WorldInspection::Detail {

namespace K = Kernel;

namespace {

// One snapshot: its records share the World's name, the level, the registry version and one count.
class SnapshotWriter final {
public:
    SnapshotWriter(const K::World& world, const Logging::Level level, const std::string_view kind)
        : world_(world.Name()), level_(level), version_(world.Types().Version()), kind_(kind) {
        Begin("begin").Add("kind", kind_);
        Write();
    }

    // Starts the next record of the given section; add its own fields to the builder returned, then call Write.
    Logging::RecordBuilder& Begin(const std::string_view section) {
        builder_.Clear();
        builder_.Text(section);
        builder_.Add("contract", kContract);
        builder_.Add("version", version_);
        builder_.Add("n", next_);
        return builder_;
    }

    void Write() {
        Logging::Write(Logging::Entry{.level = level_,
                                      .category = kCategory,
                                      .text = builder_.TextView(),
                                      .fields = builder_.Fields(),
                                      .world = world_});
        ++next_;
    }

    // The "end" record: how many records the snapshot has, itself included.
    void End() {
        Begin("end").Add("kind", kind_);
        builder_.Add("records", next_ + 1);
        Write();
    }

private:
    std::string_view world_;
    Logging::Level level_;
    std::uint64_t version_;
    std::string_view kind_;
    std::uint64_t next_ = 0;
    Logging::RecordBuilder builder_;
};

std::string_view ToText(const K::ExecutorKind kind) {
    switch (kind) {
    case K::ExecutorKind::Serial: return "serial";
    case K::ExecutorKind::Parallel: return "parallel";
    }
    return "unknown";
}

std::string_view ToText(const K::HookTrigger trigger) {
    switch (trigger) {
    case K::HookTrigger::OnAdd: return "on_add";
    case K::HookTrigger::OnRemove: return "on_remove";
    }
    return "unknown";
}

std::string_view ToText(const K::ObserverTrigger trigger) {
    switch (trigger) {
    case K::ObserverTrigger::Event: return "event";
    case K::ObserverTrigger::Add: return "add";
    case K::ObserverTrigger::Remove: return "remove";
    }
    return "unknown";
}

std::string_view ToText(const K::OnTargetDespawn action) {
    switch (action) {
    case K::OnTargetDespawn::Detach: return "detach";
    case K::OnTargetDespawn::Despawn: return "despawn";
    }
    return "unknown";
}

std::string_view ToText(const K::SourcesPerTarget sources) {
    switch (sources) {
    case K::SourcesPerTarget::Many: return "many";
    case K::SourcesPerTarget::One: return "one";
    }
    return "unknown";
}

std::string_view ToText(const K::OrderSource source) {
    switch (source) {
    case K::OrderSource::Stage: return "stage";
    case K::OrderSource::Declared: return "declared";
    case K::OrderSource::SyncPoint: return "sync_point";
    case K::OrderSource::TieBreak: return "tie_break";
    }
    return "unknown";
}

std::string_view ToText(const K::AccessKind kind) {
    switch (kind) {
    case K::AccessKind::Component: return "component";
    case K::AccessKind::Resource: return "resource";
    case K::AccessKind::Message: return "message";
    }
    return "unknown";
}

std::string_view ToText(const K::WorldState state) {
    switch (state) {
    case K::WorldState::Ready: return "ready";
    case K::WorldState::Running: return "running";
    case K::WorldState::Applying: return "applying";
    case K::WorldState::Interrupted: return "interrupted";
    }
    return "unknown";
}

template <class Info>
const std::string& NameAt(const std::span<const Info> infos, const std::uint32_t id) {
    GYO_ASSERT(id < infos.size());
    return infos[id].name;
}

// Turns the ids and names the read surface hands out into what the records refer to: names, unique where they are
// used (Data Contract, "references"), and a live System's registration sequence for a System's name.
class Names final {
public:
    explicit Names(const K::FrozenRegistry& types) : types_(types) {
        for (const K::SystemInfo& system : types.Systems()) {
            // A tombstone gives its name back (a later System may take it): a name refers to the live System.
            if (!system.removed) seqByName_.emplace(system.name, system.registrationSeq);
        }
    }

    const std::string& Component(const K::ComponentId id) const { return NameAt(types_.Components(), id); }
    const std::string& Resource(const K::ResourceId id) const { return NameAt(types_.Resources(), id); }
    const std::string& Message(const K::MessageTypeId id) const { return NameAt(types_.Messages(), id); }
    const std::string& Event(const K::EventTypeId id) const { return NameAt(types_.Events(), id); }
    const std::string& Effect(const K::EffectId id) const { return NameAt(types_.Effects(), id); }
    const std::string& NamedSet(const K::SetId id) const { return NameAt(types_.NamedSets(), id); }

    const std::string& Of(const K::AccessKey key) const {
        switch (key.kind) {
        case K::AccessKind::Component: return Component(key.id);
        case K::AccessKind::Resource: return Resource(key.id);
        case K::AccessKind::Message: return Message(key.id);
        }
        GYO_ASSERT(false);
        return Component(key.id);
    }

    // The live System of that name (every System name the read surface hands out names one).
    K::RegistrationSeq System(const std::string& name) const {
        const auto found = seqByName_.find(name);
        GYO_ASSERT(found != seqByName_.end());
        return found->second;
    }

private:
    const K::FrozenRegistry& types_;
    std::unordered_map<std::string, K::RegistrationSeq> seqByName_;
};

// Who holds an access set: exactly one of the keys "system" (its registration sequence), "hook" (its place in
// Hooks()) and "observer" (its name, unique among observers).
struct Holder final {
    std::string_view key;
    std::uint64_t index = 0;
    std::string_view name;

    void AddTo(Logging::RecordBuilder& out) const {
        if (key == "observer") {
            out.Add(key, name);
        } else {
            out.Add(key, index);
        }
    }
};

void AddFlags(Logging::RecordBuilder& out, const K::AccessSet& access) {
    out.Add("change_filters", access.changeFilters);
    out.Add("local", access.local);
    out.Add("exclusive", access.exclusive);
    out.Add("diagnostics", access.diagnostics);
    out.Add("despawn", access.despawn);
    out.Add("spawn", access.spawn);
    out.Add("untyped_commands", access.untypedCommands);
}

void WriteAccess(SnapshotWriter& out, const Names& names, const Holder& holder, const K::AccessSet& access,
                 const std::string_view sourceWorld) {
    const auto keyed = [&](const std::string_view mode, const std::vector<K::AccessKey>& keys) {
        for (const K::AccessKey& key : keys) {
            Logging::RecordBuilder& record = out.Begin("access");
            holder.AddTo(record);
            record.Add("mode", mode);
            record.Add("kind", ToText(key.kind));
            record.Add("name", names.Of(key));
            out.Write();
        }
    };
    const auto components = [&](const std::string_view mode, const std::vector<K::ComponentId>& ids) {
        for (const K::ComponentId id : ids) {
            Logging::RecordBuilder& record = out.Begin("access");
            holder.AddTo(record);
            record.Add("mode", mode);
            record.Add("kind", "component");
            record.Add("name", names.Component(id));
            out.Write();
        }
    };
    keyed("read", access.reads);
    keyed("write", access.writes);
    components("membership", access.membershipReads);
    components("deferred_write", access.deferredWrites);
    components("deferred_insert", access.deferredInserts);
    for (const K::SetId set : access.setReads) {
        Logging::RecordBuilder& record = out.Begin("access");
        holder.AddTo(record);
        record.Add("mode", "set_read");
        record.Add("kind", "named_set");
        record.Add("name", names.NamedSet(set));
        out.Write();
    }
    // Ids of the extract source's registry: the source World's own snapshot names them.
    for (const K::AccessKey& key : access.extractReads) {
        Logging::RecordBuilder& record = out.Begin("access");
        holder.AddTo(record);
        record.Add("mode", "extract_read");
        record.Add("kind", ToText(key.kind));
        record.Add("id", key.id);
        record.Add("source_world", sourceWorld);
        out.Write();
    }
    keyed("annotated_write", access.annotatedWrites);
}

void WriteTypes(SnapshotWriter& out, const K::FrozenRegistry& types, const Names& names) {
    const auto components = types.Components();
    for (std::size_t id = 0; id < components.size(); ++id) {
        const K::ColumnInfo& info = components[id];
        Logging::RecordBuilder& record = out.Begin("component");
        record.Add("id", id);
        record.Add("name", info.name);
        record.Add("size", info.size);
        record.Add("align", info.align);
        record.Add("trivial_relocate", info.trivialRelocate);
        record.Add("owner", info.owner);
        out.Write();
    }
    const auto resources = types.Resources();
    for (std::size_t id = 0; id < resources.size(); ++id) {
        const K::ResourceInfo& info = resources[id];
        Logging::RecordBuilder& record = out.Begin("resource");
        record.Add("id", id);
        record.Add("name", info.name);
        record.Add("size", info.size);
        record.Add("align", info.align);
        record.Add("thread_bound", info.threadBound);
        record.Add("owner", info.owner);
        out.Write();
    }
    const auto messages = types.Messages();
    for (std::size_t id = 0; id < messages.size(); ++id) {
        const K::MessageInfo& info = messages[id];
        Logging::RecordBuilder& record = out.Begin("message");
        record.Add("id", id);
        record.Add("name", info.name);
        record.Add("owner", info.owner);
        record.Add("capacity", info.capacity);
        out.Write();
    }
    for (const K::MessageInfo& info : messages) {
        for (const K::MessageReaderInfo& reader : info.readers) {
            Logging::RecordBuilder& record = out.Begin("message_reader");
            record.Add("message", info.name);
            if (reader.observer) {
                record.Add("observer", reader.system);
            } else {
                record.Add("system", names.System(reader.system));
                record.Add("schedule", reader.schedule);
            }
            if (!reader.condition.empty()) record.Add("condition", reader.condition);
            out.Write();
        }
        for (const K::MessageWriterInfo& writer : info.writers) {
            Logging::RecordBuilder& record = out.Begin("message_writer");
            record.Add("message", info.name);
            if (writer.observer) {
                record.Add("observer", writer.system);
            } else if (writer.hook) {
                // The writer list names a hook by its name only, and hook names need not be unique.
                record.Add("hook_name", writer.system);
            } else {
                record.Add("system", names.System(writer.system));
                record.Add("schedule", writer.schedule);
            }
            out.Write();
        }
    }
    const auto events = types.Events();
    for (std::size_t id = 0; id < events.size(); ++id) {
        Logging::RecordBuilder& record = out.Begin("event");
        record.Add("id", id);
        record.Add("name", events[id].name);
        record.Add("owner", events[id].owner);
        out.Write();
    }
    const auto effects = types.Effects();
    for (std::size_t id = 0; id < effects.size(); ++id) {
        Logging::RecordBuilder& record = out.Begin("effect");
        record.Add("id", id);
        record.Add("name", effects[id].name);
        record.Add("owner", effects[id].owner);
        out.Write();
    }
    const auto namedSets = types.NamedSets();
    for (std::size_t id = 0; id < namedSets.size(); ++id) {
        Logging::RecordBuilder& record = out.Begin("named_set");
        record.Add("id", id);
        record.Add("name", namedSets[id].name);
        record.Add("owner", namedSets[id].owner);
        out.Write();
    }
    for (std::size_t id = 0; id < namedSets.size(); ++id) {
        for (const K::ComponentId member : types.SetMembers(static_cast<K::SetId>(id))) {
            Logging::RecordBuilder& record = out.Begin("named_set_member");
            record.Add("set", namedSets[id].name);
            record.Add("component", names.Component(member));
            out.Write();
        }
    }
    if (const auto allotter = types.Allotter()) {
        out.Begin("allotter").Add("resource", names.Resource(*allotter));
        out.Write();
    }
    for (const K::RelationshipInfo& info : types.Relationships()) {
        Logging::RecordBuilder& record = out.Begin("relationship");
        record.Add("source", names.Component(info.source));
        record.Add("target", names.Component(info.target));
        record.Add("on_target_despawn", ToText(info.onTargetDespawn));
        record.Add("sources", ToText(info.sources));
        out.Write();
    }
}

void WriteSchedules(SnapshotWriter& out, const K::FrozenRegistry& types) {
    for (const K::ScheduleInfo& info : types.Schedules()) {
        const K::ScheduleOptions& options = info.options;
        Logging::RecordBuilder& record = out.Begin("schedule");
        record.Add("name", options.name);
        record.Add("owner", info.owner);
        record.Add("extract", options.extract);
        record.Add("executor", ToText(options.executor));
        if (options.hookRoundLimit) record.Add("hook_round_limit", *options.hookRoundLimit);
        out.Write();
        for (std::size_t index = 0; index < options.stages.size(); ++index) {
            Logging::RecordBuilder& stage = out.Begin("schedule_stage");
            stage.Add("schedule", options.name);
            stage.Add("index", index);
            stage.Add("name", options.stages[index]);
            out.Write();
        }
        for (const K::SyncPointOptions& point : options.syncPoints) {
            Logging::RecordBuilder& sync = out.Begin("sync_point");
            sync.Add("schedule", options.name);
            sync.Add("name", point.name);
            sync.Add("stage", point.stage);
            out.Write();
        }
    }
    for (const K::SetInfo& info : types.Sets()) {
        const K::SetOptions& options = info.options;
        Logging::RecordBuilder& record = out.Begin("set");
        record.Add("schedule", options.schedule);
        record.Add("name", options.name);
        record.Add("owner", info.owner);
        out.Write();
        const auto order = [&](const std::string_view relation, const std::vector<std::string>& targets) {
            for (const std::string& target : targets) {
                Logging::RecordBuilder& edge = out.Begin("set_order");
                edge.Add("schedule", options.schedule);
                edge.Add("set", options.name);
                edge.Add("relation", relation);
                edge.Add("name", target);
                out.Write();
            }
        };
        order("before", options.before);
        order("after", options.after);
        for (const std::string& identity : info.conditions) {
            Logging::RecordBuilder& condition = out.Begin("set_condition");
            condition.Add("schedule", options.schedule);
            condition.Add("set", options.name);
            condition.Add("identity", identity);
            out.Write();
        }
    }
}

void WriteSystems(SnapshotWriter& out, const K::FrozenRegistry& types, const Names& names,
                  const std::string_view sourceWorld) {
    for (const K::SystemInfo& info : types.Systems()) {
        Logging::RecordBuilder& record = out.Begin("system");
        record.Add("seq", info.registrationSeq);
        record.Add("name", info.name);
        record.Add("owner", info.owner);
        record.Add("source", info.source);
        record.Add("removed", info.removed);
        AddFlags(record, info.access);
        out.Write();
    }
    for (const K::SystemInfo& info : types.Systems()) {
        for (const K::EffectId effect : info.effects) {
            Logging::RecordBuilder& record = out.Begin("system_effect");
            record.Add("system", info.registrationSeq);
            record.Add("effect", names.Effect(effect));
            out.Write();
        }
        for (std::size_t index = 0; index < info.mounts.size(); ++index) {
            const K::Mount& mount = info.mounts[index];
            Logging::RecordBuilder& record = out.Begin("mount");
            record.Add("system", info.registrationSeq);
            record.Add("index", index);
            record.Add("schedule", mount.schedule);
            record.Add("stage", mount.stage);
            out.Write();
            const auto order = [&](const std::string_view relation, const std::vector<std::string>& targets) {
                for (const std::string& target : targets) {
                    Logging::RecordBuilder& edge = out.Begin("mount_order");
                    edge.Add("system", info.registrationSeq);
                    edge.Add("mount", index);
                    edge.Add("relation", relation);
                    edge.Add("name", target);
                    out.Write();
                }
            };
            order("before", mount.before);
            order("after", mount.after);
            for (const std::string& set : mount.sets) {
                Logging::RecordBuilder& member = out.Begin("mount_set");
                member.Add("system", info.registrationSeq);
                member.Add("mount", index);
                member.Add("set", set);
                out.Write();
            }
            for (const K::ConditionRef& condition : mount.conditions) {
                Logging::RecordBuilder& run = out.Begin("mount_condition");
                run.Add("system", info.registrationSeq);
                run.Add("mount", index);
                run.Add("identity", condition.Identity());
                out.Write();
            }
        }
        WriteAccess(out, names, Holder{.key = "system", .index = info.registrationSeq, .name = {}}, info.access,
                    sourceWorld);
    }
    const auto hooks = types.Hooks();
    for (std::size_t index = 0; index < hooks.size(); ++index) {
        const K::HookInfo& info = hooks[index];
        Logging::RecordBuilder& record = out.Begin("hook");
        record.Add("index", index);
        record.Add("name", info.name);
        record.Add("trigger", ToText(info.trigger));
        record.Add("component", names.Component(info.component));
        record.Add("owner", info.owner);
        record.Add("source", info.source);
        AddFlags(record, info.access);
        out.Write();
        WriteAccess(out, names, Holder{.key = "hook", .index = index, .name = {}}, info.access, sourceWorld);
    }
    for (const K::ObserverInfo& info : types.Observers()) {
        Logging::RecordBuilder& record = out.Begin("observer");
        record.Add("name", info.name);
        record.Add("trigger", ToText(info.trigger));
        record.Add("target", info.trigger == K::ObserverTrigger::Event ? names.Event(info.id) : names.Component(info.id));
        record.Add("owner", info.owner);
        record.Add("source", info.source);
        AddFlags(record, info.access);
        out.Write();
        WriteAccess(out, names, Holder{.key = "observer", .index = 0, .name = info.name}, info.access, sourceWorld);
    }
    for (const K::InitialValueInfo& info : types.InitialValues()) {
        Logging::RecordBuilder& record = out.Begin("initial_value");
        record.Add("target", names.Component(info.target));
        record.Add("request", names.Component(info.request));
        record.Add("owner", info.owner);
        record.Add("source", info.source);
        out.Write();
    }
}

void WritePlans(SnapshotWriter& out, const K::FrozenRegistry& types, const Names& names) {
    for (const K::Plan& plan : types.Plans()) {
        Logging::RecordBuilder& record = out.Begin("plan");
        record.Add("schedule", plan.schedule);
        record.Add("steps", plan.steps.size());
        if (plan.hookRoundLimit) record.Add("hook_round_limit", *plan.hookRoundLimit);
        out.Write();
        for (std::size_t index = 0; index < plan.steps.size(); ++index) {
            const K::Step& step = plan.steps[index];
            Logging::RecordBuilder& line = out.Begin("plan_step");
            line.Add("schedule", plan.schedule);
            line.Add("index", index);
            if (step.kind == K::StepKind::System) {
                line.Add("kind", "system");
                line.Add("system", step.system);
            } else {
                line.Add("kind", "sync_point");
                line.Add("name", step.name);
            }
            out.Write();
        }
    }
    for (const K::Plan& plan : types.Plans()) {
        for (const K::OrderEdge& edge : types.OrderGraph(plan.schedule)) {
            Logging::RecordBuilder& record = out.Begin("order_edge");
            record.Add("schedule", plan.schedule);
            record.Add("first", names.System(edge.first));
            record.Add("second", names.System(edge.second));
            record.Add("source", ToText(edge.source));
            out.Write();
        }
    }
    for (const K::TieBreak& tie : types.TieBreaks()) {
        Logging::RecordBuilder& record = out.Begin("tie_break");
        record.Add("schedule", tie.schedule);
        record.Add("first", names.System(tie.first));
        record.Add("second", names.System(tie.second));
        out.Write();
    }
}

} // namespace

void WriteRegistrySnapshot(const K::World& world, const Logging::Level level, const std::string_view sourceWorld) {
    const K::FrozenRegistry& types = world.Types();
    const Names names(types);
    SnapshotWriter out(world, level, "registry");
    WriteTypes(out, types, names);
    WriteSchedules(out, types);
    WriteSystems(out, types, names, sourceWorld);
    WritePlans(out, types, names);
    out.End();
}

void WriteWorldSnapshot(const K::World& world, const Logging::Level level) {
    SnapshotWriter out(world, level, "world");
    Logging::RecordBuilder& record = out.Begin("world");
    record.Add("state", ToText(world.State()));
    record.Add("has_run", world.HasRun());
    record.Add("dynamic_insert", world.Options().dynamicInsert);
    record.Add("entities", world.Entities().size());
    record.Add("stamp", world.Stamp());
    record.Add("sync_epoch", world.SyncEpoch());
    record.Add("dropped_missing_entity", world.DroppedMissingEntity());
    record.Add("rejected_spawns", world.RejectedSpawns());
    record.Add("rejected_relationships", world.RejectedRelationships());
    const K::KernelSettings* settings = world.Resource<K::KernelSettings>();
    record.Add("kernel_settings", settings != nullptr);
    if (settings != nullptr) {
        record.Add("access_verification", settings->accessVerification);
        record.Add("break_on_kernel_error", settings->breakOnKernelError);
        record.Add("hook_round_limit", settings->hookRoundLimit);
    }
    out.Write();
    out.End();
}

} // namespace GYO::Engine::WorldInspection::Detail
