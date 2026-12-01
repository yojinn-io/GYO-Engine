#include "Snapshot.hpp"

#include "engine/base/Assert.hpp"
#include "engine/kernel/Registry.hpp"
#include "engine/logging/Record.hpp"
#include "engine/logging/RecordBuilder.hpp"
#include "engine/logging/Write.hpp"
#include "engine/world_inspection/Inspect.hpp"

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace GYO::Engine::WorldInspection::Detail {

namespace K = Kernel;

namespace {

// The records of one snapshot: they share the World's name, the level, the registry version and one count.
class SnapshotWriter final {
public:
    SnapshotWriter(const K::World& world, const Logging::Level level)
        : world_(world.Name()), level_(level), version_(world.Types().Version()) {}

    // Writes one record of the section: the shared fields, then what fill adds.
    template <class Fill>
    void Record(const std::string_view section, Fill&& fill) {
        builder_.Clear();
        builder_.Text(section);
        builder_.Add("contract", kContract);
        builder_.Add("version", version_);
        builder_.Add("n", written_);
        fill(builder_);
        Logging::Write(Logging::Entry{.level = level_,
                                      .category = kCategory,
                                      .text = builder_.TextView(),
                                      .fields = builder_.Fields(),
                                      .world = world_});
        ++written_;
    }

    [[nodiscard]] std::uint64_t Written() const noexcept { return written_; }

private:
    std::string_view world_;
    Logging::Level level_;
    std::uint64_t version_;
    std::uint64_t written_ = 0;
    Logging::RecordBuilder builder_;
};

// A whole snapshot: "begin", what body writes, "end" with how many records the snapshot has (itself included).
template <class Body>
void WriteSnapshot(const K::World& world, const Logging::Level level, const std::string_view kind, Body&& body) {
    SnapshotWriter out(world, level);
    out.Record("begin", [&](Logging::RecordBuilder& r) { r.Add("kind", kind); });
    body(out);
    const std::uint64_t records = out.Written() + 1;
    out.Record("end", [&](Logging::RecordBuilder& r) {
        r.Add("kind", kind);
        r.Add("records", records);
    });
}

std::string_view ToText(const K::ExecutorKind kind) {
    switch (kind) {
    case K::ExecutorKind::Serial: return "serial";
    case K::ExecutorKind::Parallel: return "parallel";
    }
    GYO_UNREACHABLE();
}

std::string_view ToText(const K::HookTrigger trigger) {
    switch (trigger) {
    case K::HookTrigger::OnAdd: return "on_add";
    case K::HookTrigger::OnRemove: return "on_remove";
    }
    GYO_UNREACHABLE();
}

std::string_view ToText(const K::ObserverTrigger trigger) {
    switch (trigger) {
    case K::ObserverTrigger::Event: return "event";
    case K::ObserverTrigger::Add: return "add";
    case K::ObserverTrigger::Remove: return "remove";
    }
    GYO_UNREACHABLE();
}

std::string_view ToText(const K::OnTargetDespawn action) {
    switch (action) {
    case K::OnTargetDespawn::Detach: return "detach";
    case K::OnTargetDespawn::Despawn: return "despawn";
    }
    GYO_UNREACHABLE();
}

std::string_view ToText(const K::SourcesPerTarget sources) {
    switch (sources) {
    case K::SourcesPerTarget::Many: return "many";
    case K::SourcesPerTarget::One: return "one";
    }
    GYO_UNREACHABLE();
}

std::string_view ToText(const K::OrderSource source) {
    switch (source) {
    case K::OrderSource::Stage: return "stage";
    case K::OrderSource::Declared: return "declared";
    case K::OrderSource::SyncPoint: return "sync_point";
    case K::OrderSource::TieBreak: return "tie_break";
    }
    GYO_UNREACHABLE();
}

std::string_view ToText(const K::AccessKind kind) {
    switch (kind) {
    case K::AccessKind::Component: return "component";
    case K::AccessKind::Resource: return "resource";
    case K::AccessKind::Message: return "message";
    }
    GYO_UNREACHABLE();
}

std::string_view ToText(const K::WorldState state) {
    switch (state) {
    case K::WorldState::Ready: return "ready";
    case K::WorldState::Running: return "running";
    case K::WorldState::Applying: return "applying";
    case K::WorldState::Interrupted: return "interrupted";
    }
    GYO_UNREACHABLE();
}

template <class Info>
const std::string& NameAt(const std::span<const Info> infos, const std::uint32_t id) {
    GYO_ASSERT(id < infos.size());
    return infos[id].name;
}

// Turns the ids and names the read surface hands out into what the records refer to (Data Contract, "references").
class Names final {
public:
    explicit Names(const K::FrozenRegistry& types) : types_(types) {}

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
        GYO_UNREACHABLE();
    }

    // The registration sequence of the System a name of the read surface means: the Kernel's SystemNamed, which
    // takes the live System over a tombstone that gave the name back. Every such name names a live System.
    K::RegistrationSeq System(const std::string_view name) const {
        const K::SystemInfo* system = types_.SystemNamed(name);
        GYO_ASSERT(system != nullptr && !system->removed);
        return system->registrationSeq;
    }

private:
    const K::FrozenRegistry& types_;
};

void AddFlags(Logging::RecordBuilder& r, const K::AccessSet& access) {
    r.Add("change_filters", access.changeFilters);
    r.Add("local", access.local);
    r.Add("exclusive", access.exclusive);
    r.Add("diagnostics", access.diagnostics);
    r.Add("despawn", access.despawn);
    r.Add("spawn", access.spawn);
    r.Add("untyped_commands", access.untypedCommands);
}

// One "access" record per item of an access set. holder: who holds it, as the key and value records refer to it by
// ("system" and its sequence, "hook" and its place in Hooks(), "observer" and its name).
void WriteAccess(SnapshotWriter& out, const Names& names, const Logging::Field holder, const K::AccessSet& access,
                 const std::string_view sourceWorld) {
    const auto emit = [&](const std::string_view mode, const std::string_view kind, const std::string_view name) {
        out.Record("access", [&](Logging::RecordBuilder& r) {
            r.Add(holder.key, holder.value);
            r.Add("mode", mode);
            r.Add("kind", kind);
            r.Add("name", name);
        });
    };
    for (const K::AccessKey& key : access.reads) emit("read", ToText(key.kind), names.Of(key));
    for (const K::AccessKey& key : access.writes) emit("write", ToText(key.kind), names.Of(key));
    const std::string_view component = ToText(K::AccessKind::Component);
    for (const K::ComponentId id : access.membershipReads) emit("membership", component, names.Component(id));
    for (const K::ComponentId id : access.deferredWrites) emit("deferred_write", component, names.Component(id));
    for (const K::ComponentId id : access.deferredInserts) emit("deferred_insert", component, names.Component(id));
    for (const K::SetId set : access.setReads) emit("set_read", "named_set", names.NamedSet(set));
    // Ids of the extract source's registry: the source World's own snapshot names them.
    for (const K::AccessKey& key : access.extractReads) {
        out.Record("access", [&](Logging::RecordBuilder& r) {
            r.Add(holder.key, holder.value);
            r.Add("mode", "extract_read");
            r.Add("kind", ToText(key.kind));
            r.Add("id", key.id);
            r.Add("source_world", sourceWorld);
        });
    }
    for (const K::AccessKey& key : access.annotatedWrites) emit("annotated_write", ToText(key.kind), names.Of(key));
}

void WriteTypes(SnapshotWriter& out, const K::FrozenRegistry& types, const Names& names) {
    const auto components = types.Components();
    for (std::size_t id = 0; id < components.size(); ++id) {
        out.Record("component", [&](Logging::RecordBuilder& r) {
            r.Add("id", id);
            r.Add("name", components[id].name);
            r.Add("size", components[id].size);
            r.Add("align", components[id].align);
            r.Add("trivial_relocate", components[id].trivialRelocate);
            r.Add("owner", components[id].owner);
        });
    }
    const auto resources = types.Resources();
    for (std::size_t id = 0; id < resources.size(); ++id) {
        out.Record("resource", [&](Logging::RecordBuilder& r) {
            r.Add("id", id);
            r.Add("name", resources[id].name);
            r.Add("size", resources[id].size);
            r.Add("align", resources[id].align);
            r.Add("thread_bound", resources[id].threadBound);
            r.Add("owner", resources[id].owner);
        });
    }
    const auto messages = types.Messages();
    for (std::size_t id = 0; id < messages.size(); ++id) {
        const K::MessageInfo& info = messages[id];
        out.Record("message", [&](Logging::RecordBuilder& r) {
            r.Add("id", id);
            r.Add("name", info.name);
            r.Add("owner", info.owner);
            r.Add("capacity", info.capacity);
        });
    }
    for (const K::MessageInfo& info : messages) {
        for (const K::MessageReaderInfo& reader : info.readers) {
            out.Record("message_reader", [&](Logging::RecordBuilder& r) {
                r.Add("message", info.name);
                if (reader.observer) {
                    r.Add("observer", reader.system);
                } else {
                    r.Add("system", names.System(reader.system));
                    r.Add("schedule", reader.schedule);
                }
                if (!reader.condition.empty()) r.Add("condition", reader.condition);
            });
        }
        for (const K::MessageWriterInfo& writer : info.writers) {
            // A hook that writes the message is in its own "access" records, by its place in Hooks(); the writer
            // list names it by a name that need not be unique, so it is not repeated here.
            if (writer.hook) continue;
            out.Record("message_writer", [&](Logging::RecordBuilder& r) {
                r.Add("message", info.name);
                if (writer.observer) {
                    r.Add("observer", writer.system);
                } else {
                    r.Add("system", names.System(writer.system));
                    r.Add("schedule", writer.schedule);
                }
            });
        }
    }
    const auto events = types.Events();
    for (std::size_t id = 0; id < events.size(); ++id) {
        out.Record("event", [&](Logging::RecordBuilder& r) {
            r.Add("id", id);
            r.Add("name", events[id].name);
            r.Add("owner", events[id].owner);
        });
    }
    const auto effects = types.Effects();
    for (std::size_t id = 0; id < effects.size(); ++id) {
        out.Record("effect", [&](Logging::RecordBuilder& r) {
            r.Add("id", id);
            r.Add("name", effects[id].name);
            r.Add("owner", effects[id].owner);
        });
    }
    const auto namedSets = types.NamedSets();
    for (std::size_t id = 0; id < namedSets.size(); ++id) {
        out.Record("named_set", [&](Logging::RecordBuilder& r) {
            r.Add("id", id);
            r.Add("name", namedSets[id].name);
            r.Add("owner", namedSets[id].owner);
        });
    }
    for (std::size_t id = 0; id < namedSets.size(); ++id) {
        for (const K::ComponentId member : types.SetMembers(static_cast<K::SetId>(id))) {
            out.Record("named_set_member", [&](Logging::RecordBuilder& r) {
                r.Add("set", namedSets[id].name);
                r.Add("component", names.Component(member));
            });
        }
    }
    if (const auto allotter = types.Allotter()) {
        out.Record("allotter", [&](Logging::RecordBuilder& r) { r.Add("resource", names.Resource(*allotter)); });
    }
    for (const K::RelationshipInfo& info : types.Relationships()) {
        out.Record("relationship", [&](Logging::RecordBuilder& r) {
            r.Add("source", names.Component(info.source));
            r.Add("target", names.Component(info.target));
            r.Add("on_target_despawn", ToText(info.onTargetDespawn));
            r.Add("sources", ToText(info.sources));
        });
    }
}

void WriteSchedules(SnapshotWriter& out, const K::FrozenRegistry& types) {
    for (const K::ScheduleInfo& info : types.Schedules()) {
        const K::ScheduleOptions& options = info.options;
        out.Record("schedule", [&](Logging::RecordBuilder& r) {
            r.Add("name", options.name);
            r.Add("owner", info.owner);
            r.Add("extract", options.extract);
            r.Add("executor", ToText(options.executor));
            if (options.hookRoundLimit) r.Add("hook_round_limit", *options.hookRoundLimit);
        });
        for (std::size_t index = 0; index < options.stages.size(); ++index) {
            out.Record("schedule_stage", [&](Logging::RecordBuilder& r) {
                r.Add("schedule", options.name);
                r.Add("index", index);
                r.Add("name", options.stages[index]);
            });
        }
        for (const K::SyncPointOptions& point : options.syncPoints) {
            out.Record("sync_point", [&](Logging::RecordBuilder& r) {
                r.Add("schedule", options.name);
                r.Add("name", point.name);
                r.Add("stage", point.stage);
            });
        }
    }
    for (const K::SetInfo& info : types.Sets()) {
        const K::SetOptions& options = info.options;
        out.Record("set", [&](Logging::RecordBuilder& r) {
            r.Add("schedule", options.schedule);
            r.Add("name", options.name);
            r.Add("owner", info.owner);
        });
        const auto order = [&](const std::string_view relation, const std::vector<std::string>& targets) {
            for (const std::string& target : targets) {
                out.Record("set_order", [&](Logging::RecordBuilder& r) {
                    r.Add("schedule", options.schedule);
                    r.Add("set", options.name);
                    r.Add("relation", relation);
                    r.Add("name", target);
                });
            }
        };
        order("before", options.before);
        order("after", options.after);
        for (const std::string& identity : info.conditions) {
            out.Record("set_condition", [&](Logging::RecordBuilder& r) {
                r.Add("schedule", options.schedule);
                r.Add("set", options.name);
                r.Add("identity", identity);
            });
        }
    }
}

void WriteMounts(SnapshotWriter& out, const K::SystemInfo& info) {
    for (std::size_t index = 0; index < info.mounts.size(); ++index) {
        const K::Mount& mount = info.mounts[index];
        out.Record("mount", [&](Logging::RecordBuilder& r) {
            r.Add("system", info.registrationSeq);
            r.Add("index", index);
            r.Add("schedule", mount.schedule);
            r.Add("stage", mount.stage);
        });
        const auto order = [&](const std::string_view relation, const std::vector<std::string>& targets) {
            for (const std::string& target : targets) {
                out.Record("mount_order", [&](Logging::RecordBuilder& r) {
                    r.Add("system", info.registrationSeq);
                    r.Add("mount", index);
                    r.Add("relation", relation);
                    r.Add("name", target);
                });
            }
        };
        order("before", mount.before);
        order("after", mount.after);
        for (const std::string& set : mount.sets) {
            out.Record("mount_set", [&](Logging::RecordBuilder& r) {
                r.Add("system", info.registrationSeq);
                r.Add("mount", index);
                r.Add("set", set);
            });
        }
        for (const K::ConditionRef& condition : mount.conditions) {
            out.Record("mount_condition", [&](Logging::RecordBuilder& r) {
                r.Add("system", info.registrationSeq);
                r.Add("mount", index);
                r.Add("identity", condition.Identity());
            });
        }
    }
}

void WriteSystems(SnapshotWriter& out, const K::FrozenRegistry& types, const Names& names,
                  const std::string_view sourceWorld) {
    for (const K::SystemInfo& info : types.Systems()) {
        out.Record("system", [&](Logging::RecordBuilder& r) {
            r.Add("seq", info.registrationSeq);
            r.Add("name", info.name);
            r.Add("owner", info.owner);
            r.Add("registered_at", info.source);
            r.Add("removed", info.removed);
            AddFlags(r, info.access);
        });
    }
    for (const K::SystemInfo& info : types.Systems()) {
        for (const K::EffectId effect : info.effects) {
            out.Record("system_effect", [&](Logging::RecordBuilder& r) {
                r.Add("system", info.registrationSeq);
                r.Add("effect", names.Effect(effect));
            });
        }
        WriteMounts(out, info);
        WriteAccess(out, names, Logging::Field{"system", info.registrationSeq}, info.access, sourceWorld);
    }
    const auto hooks = types.Hooks();
    for (std::size_t index = 0; index < hooks.size(); ++index) {
        const K::HookInfo& info = hooks[index];
        out.Record("hook", [&](Logging::RecordBuilder& r) {
            r.Add("index", index);
            r.Add("name", info.name);
            r.Add("trigger", ToText(info.trigger));
            r.Add("component", names.Component(info.component));
            r.Add("owner", info.owner);
            r.Add("registered_at", info.source);
            AddFlags(r, info.access);
        });
        WriteAccess(out, names, Logging::Field{"hook", index}, info.access, sourceWorld);
    }
    for (const K::ObserverInfo& info : types.Observers()) {
        out.Record("observer", [&](Logging::RecordBuilder& r) {
            r.Add("name", info.name);
            r.Add("trigger", ToText(info.trigger));
            r.Add("target", info.trigger == K::ObserverTrigger::Event ? names.Event(info.id) : names.Component(info.id));
            r.Add("owner", info.owner);
            r.Add("registered_at", info.source);
            AddFlags(r, info.access);
        });
        WriteAccess(out, names, Logging::Field{"observer", std::string_view(info.name)}, info.access, sourceWorld);
    }
    for (const K::InitialValueInfo& info : types.InitialValues()) {
        out.Record("initial_value", [&](Logging::RecordBuilder& r) {
            r.Add("target", names.Component(info.target));
            r.Add("request", names.Component(info.request));
            r.Add("owner", info.owner);
            r.Add("registered_at", info.source);
        });
    }
}

void WritePlans(SnapshotWriter& out, const K::FrozenRegistry& types, const Names& names) {
    for (const K::Plan& plan : types.Plans()) {
        out.Record("plan", [&](Logging::RecordBuilder& r) {
            r.Add("schedule", plan.schedule);
            r.Add("steps", plan.steps.size());
            if (plan.hookRoundLimit) r.Add("hook_round_limit", *plan.hookRoundLimit);
        });
        for (std::size_t index = 0; index < plan.steps.size(); ++index) {
            const K::Step& step = plan.steps[index];
            out.Record("plan_step", [&](Logging::RecordBuilder& r) {
                r.Add("schedule", plan.schedule);
                r.Add("index", index);
                if (step.kind == K::StepKind::System) {
                    r.Add("kind", "system");
                    r.Add("system", step.system);
                } else {
                    r.Add("kind", "sync_point");
                    r.Add("name", step.name);
                }
            });
        }
    }
    for (const K::Plan& plan : types.Plans()) {
        for (const K::OrderEdge& edge : types.OrderGraph(plan.schedule)) {
            out.Record("order_edge", [&](Logging::RecordBuilder& r) {
                r.Add("schedule", plan.schedule);
                r.Add("first", names.System(edge.first));
                r.Add("second", names.System(edge.second));
                r.Add("order_source", ToText(edge.source));
            });
        }
    }
    for (const K::TieBreak& tie : types.TieBreaks()) {
        out.Record("tie_break", [&](Logging::RecordBuilder& r) {
            r.Add("schedule", tie.schedule);
            r.Add("first", names.System(tie.first));
            r.Add("second", names.System(tie.second));
        });
    }
}

} // namespace

void WriteRegistrySnapshot(const K::World& world, const Logging::Level level, const std::string_view sourceWorld) {
    const K::FrozenRegistry& types = world.Types();
    const Names names(types);
    WriteSnapshot(world, level, "registry", [&](SnapshotWriter& out) {
        WriteTypes(out, types, names);
        WriteSchedules(out, types);
        WriteSystems(out, types, names, sourceWorld);
        WritePlans(out, types, names);
    });
}

void WriteWorldSnapshot(const K::World& world, const Logging::Level level) {
    WriteSnapshot(world, level, "world", [&](SnapshotWriter& out) {
        out.Record("world", [&](Logging::RecordBuilder& r) {
            r.Add("state", ToText(world.State()));
            r.Add("has_run", world.HasRun());
            r.Add("dynamic_insert", world.Options().dynamicInsert);
            r.Add("entities", world.Entities().size());
            r.Add("stamp", world.Stamp());
            r.Add("sync_epoch", world.SyncEpoch());
            r.Add("dropped_missing_entity", world.DroppedMissingEntity());
            r.Add("rejected_spawns", world.RejectedSpawns());
            r.Add("rejected_relationships", world.RejectedRelationships());
            const K::KernelSettings* settings = world.Resource<K::KernelSettings>();
            r.Add("kernel_settings", settings != nullptr);
            if (settings != nullptr) {
                r.Add("access_verification", settings->accessVerification);
                r.Add("break_on_kernel_error", settings->breakOnKernelError);
                r.Add("hook_round_limit", settings->hookRoundLimit);
            }
        });
    });
}

} // namespace GYO::Engine::WorldInspection::Detail
