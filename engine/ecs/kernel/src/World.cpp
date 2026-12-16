// World (spec A, F): storage, the checks of every access, the sync point's
// application of deferred records (spec F.2), hooks, the message cursors and
// trim (event cursor declaration 3.2), the boundary comparison (spec A.6 layer
// 2) and the World summary (spec D-9).

#include "engine/kernel/World.hpp"

#include "engine/kernel/detail/RegistryData.hpp"

#include "engine/base/Assert.hpp"
#include "engine/base/IdIssuer.hpp"
#include "engine/base/Sha256.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <iterator>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

namespace GYO::Kernel {

namespace {

bool SameError(const KernelError& a, const KernelError& b) {
    return a.code == b.code && a.rule == b.rule && a.message == b.message && a.detail == b.detail;
}

// Whether error, or any of its siblings at any depth, is the same error as wanted.
bool ContainsError(const KernelError& error, const KernelError& wanted) {
    if (SameError(error, wanted)) return true;
    return std::any_of(error.siblings.begin(), error.siblings.end(),
                       [&](const KernelError& sibling) { return ContainsError(sibling, wanted); });
}

// A hook names the sync point step that ran it, or the step of the exclusive
// System whose immediate change ran it; an observer is named as one.
std::string CallText(const Detail::SystemContext& call) {
    const bool syncPoint = call.hook && !call.immediateChange;
    return std::string(call.hook ? "hook '" : call.observer ? "observer '" : "System '") + std::string(call.name) + "' (schedule '" +
           std::string(call.schedule) + "', " + (syncPoint ? "sync point " : "") + "step " +
           std::to_string(call.planPos) + (call.immediateChange ? ", an immediate change" : "") + ")";
}

} // namespace

// ---- Construction

World::World(const Registry& registry, std::string name, WorldOptions options)
    : registry_(&registry), frozen_(&registry.Frozen()), data_(registry.data_.get()), name_(std::move(name)),
      options_(options) {
    // DI-KS 26: not while a round is pending (it would attach to a version it
    // never saw registered).
    GYO_ASSERT(registry.pending_ == nullptr);
    AttachVersion();
    // The kernel's own resource is present from the start (the Host or a System may overwrite it),
    // put in like the Host's SetResource: a mount's first run sees it changed (DI-KS 28).
    auto& settings = static_cast<Detail::ResourceSlot<KernelSettings>&>(*resources_[data_->kernelSettings]);
    settings.value = KernelSettings{};
    settings.changed = WriteStamp();
    ++data_->liveWorlds;
    if (!options_.dynamicInsert) ++data_->refusingWorlds;
}

void World::Sync() const {
    if (version_ != data_->version) const_cast<World&>(*this).AttachVersion();
}

// Declaration 3.2 rule 5: ids only grow, so new storage is appended; the hooks'
// access descriptions are all made again (a later round changes no existing
// one, rule 6, but nothing here relies on it). Made while no hook records, so
// a hook queue's address never changes while a hook records into it.
void World::AttachVersion() {
    GYO_ASSERT(state_ != WorldState::Running && state_ != WorldState::Applying);
    const Detail::RegistryData& data = *data_;
    GYO_ASSERT(data.columnMakers.size() == data.components.size());
    GYO_ASSERT(data.resourceMakers.size() == data.resources.size());
    GYO_ASSERT(data.messageMakers.size() == data.messages.size());
    for (std::size_t c = columns_.size(); c < data.columnMakers.size(); ++c) {
        GYO_ASSERT(data.columnMakers[c] != nullptr);
        columns_.push_back(data.columnMakers[c]());
    }
    for (std::size_t r = resources_.size(); r < data.resourceMakers.size(); ++r) resources_.push_back(data.resourceMakers[r]());
    for (std::size_t e = messages_.size(); e < data.messageMakers.size(); ++e) {
        messages_.push_back(data.messageMakers[e]());
        GYO_ASSERT(data.messages[e].capacity >= 1);
        messages_.back()->capacity = data.messages[e].capacity;
    }
    droppedEntry_.resize(messages_.size());
    // Event cursor declaration 3.2 (L5): a removed System's readers are gone
    // with the version that removed it.
    std::erase_if(cursors_, [&](const Detail::MessageCursor& cursor) {
        // An observer's cursor stays: observers are not removed.
        if (cursor.mount == Detail::kObserverMount) return false;
        return cursor.system >= data.systems.size() || data.systems[cursor.system].removed;
    });
    excluded_.resize(columns_.size(), false);
    hookAccess_.clear();
    for (const Detail::HookRecord& hook : data.hooks) hookAccess_.push_back(Detail::MakeAccessDesc(hook.access));
    observerAccess_.clear();
    for (const Detail::ObserverRecord& observer : data.observers) {
        observerAccess_.push_back(Detail::MakeAccessDesc(observer.access));
    }
    observerState_.resize(data.observers.size());
    for (const Detail::ScheduleRecord& schedule : data.schedules) {
        const bool known = std::any_of(hookQueues_.begin(), hookQueues_.end(),
                                       [&](const HookQueue& queue) { return queue.schedule == schedule.options.name; });
        if (!known) hookQueues_.push_back(HookQueue{schedule.options.name, {}, 0});
    }
    // Every table indexed by a registry id has the new version's size (a missed
    // one would be read past its end later; RC 17).
    GYO_ASSERT(messages_.size() == data.messages.size());
    GYO_ASSERT(excluded_.size() == data.components.size());
    GYO_ASSERT(hookAccess_.size() == data.hooks.size());
    GYO_ASSERT(observerAccess_.size() == data.observers.size() && observerState_.size() == data.observers.size());
    GYO_ASSERT(hookQueues_.size() == data.schedules.size());
    version_ = data.version;
}

World::HookQueue& World::HookQueueOf(std::string_view schedule) {
    for (HookQueue& queue : hookQueues_) {
        if (queue.schedule == schedule) return queue;
    }
    GYO_ASSERT(false && "no hook queue for this schedule");
    return hookQueues_.front();
}

// Spec W-7: columns in ascending ComponentId order, each in ascending EntityId order (Column's destructor).
// DI-KS 14: a thread-bound resource's value is destroyed only on its thread.
World::~World() {
    for (std::size_t r = 0; r < resources_.size(); ++r) CheckThread(static_cast<ResourceId>(r));
    for (auto& column : columns_) column.reset();
    --data_->liveWorlds;
    if (!options_.dynamicInsert) --data_->refusingWorlds;
}

void World::CheckThread(ResourceId id) const {
    if (!data_->resources[id].threadBound) return;
    const Detail::ResourceBase& slot = *resources_[id];
    GYO_ASSERT(slot.thread == 0 || slot.thread == Engine::Base::CurrentThreadSerial());
}

void World::BindThread(ResourceId id) {
    if (data_->resources[id].threadBound) resources_[id]->thread = Engine::Base::CurrentThreadSerial();
}

// ---- Public reads and Host writes

bool World::Alive(EntityId id) const {
    Sync();
    if (state_ == WorldState::Running || state_ == WorldState::Applying) {
        GYO_ASSERT(Detail::CurrentCall(const_cast<World&>(*this)) != nullptr);  // W-6
    }
    return std::binary_search(entities_.begin(), entities_.end(), id);
}

std::span<const EntityId> World::Entities() const {
    Sync();
    if (state_ == WorldState::Running || state_ == WorldState::Applying) {
        GYO_ASSERT(Detail::CurrentCall(const_cast<World&>(*this)) != nullptr);  // W-6
    }
    return entities_;
}

bool World::Despawn(EntityId id) {
    GYO_ASSERT(state_ == WorldState::Ready);  // W-3
    Sync();
    if (!std::binary_search(entities_.begin(), entities_.end(), id)) return false;
    const std::vector<Detail::RelationshipRecord>& table = data_->relationships;
    auto alive = [&](EntityId one) { return std::binary_search(entities_.begin(), entities_.end(), one); };
    // DI-KS 32, 34: the entity, then the whole subtree of each source of its Despawn relationships in turn
    // (depth first); then the sources of its Detach relationships lose their relationship (no hook on this path).
    struct Pending {
        EntityId id;
        // Not a despawn: once the subtree of id is done, these sources lose their relationship.
        bool detach = false;
        std::vector<std::pair<const Detail::RelationshipRecord*, EntityId>> detached;
    };
    std::vector<Pending> pending;
    pending.push_back(Pending{id, false, {}});
    while (!pending.empty()) {
        Pending next = std::move(pending.back());
        pending.pop_back();
        const EntityId one = next.id;
        if (next.detach) {
            for (const auto& [row, source] : next.detached) {
                if (!alive(source)) continue;
                Access(Detail::EntryKind::Component, row->source, Detail::kModeWrite, true);
                columns_[row->source]->Erase(source);
            }
            continue;
        }
        if (!alive(one)) continue;
        // What it lists and names, per relationship, read before it is destroyed.
        std::vector<std::vector<EntityId>> listed(table.size());
        std::vector<std::optional<EntityId>> named(table.size());
        for (std::size_t k = 0; k < table.size(); ++k) {
            const Detail::RelationshipRecord& row = table[k];
            named[k] = row.ops.targetOf(*columns_[row.source], one);
            const Detail::TargetCell cell = row.ops.cellOf(*columns_[row.target], one);
            if (cell.list == nullptr) continue;
            for (const EntityId source : *cell.list) {
                if (row.ops.targetOf(*columns_[row.source], source) == one) listed[k].push_back(source);
            }
        }
        for (std::size_t c = 0; c < columns_.size(); ++c) {
            if (columns_[c]->Contains(one)) {
                Access(Detail::EntryKind::Component, static_cast<std::uint32_t>(c), Detail::kModeWrite, true);
                columns_[c]->Erase(one);
            }
        }
        entities_.erase(std::lower_bound(entities_.begin(), entities_.end(), one));
        ++entitiesEpoch_;
        // DI-KS 30: the targets it names forget it (no hook on the Host's path).
        for (std::size_t k = 0; k < table.size(); ++k) {
            if (named[k]) HostDetach(table[k], one, *named[k]);
        }
        Pending detached{one, true, {}};
        std::vector<EntityId> linked;
        for (std::size_t k = 0; k < table.size(); ++k) {
            for (const EntityId source : listed[k]) {
                if (table[k].kind.onTargetDespawn == OnTargetDespawn::Despawn) {
                    linked.push_back(source);
                } else {
                    detached.detached.emplace_back(&table[k], source);
                }
            }
        }
        if (!detached.detached.empty()) pending.push_back(std::move(detached));
        for (auto it = linked.rbegin(); it != linked.rend(); ++it) pending.push_back(Pending{*it, false, {}});
    }
    return true;
}

World::Detached World::DetachSource(const Detail::RelationshipRecord& row, EntityId source, EntityId target,
                                    ChangeStamp stamp) {
    Detail::ColumnBase& targets = *columns_[row.target];
    const Detail::TargetCell cell = row.ops.cellOf(targets, target);
    if (cell.list == nullptr || !Detail::RelationshipStore::Erase(*cell.list, source)) return Detached::No;
    Detail::MarkWritten(targets, *cell.changed, *cell.written, stamp);
    return cell.list->empty() ? Detached::Emptied : Detached::Yes;
}

bool World::AttachSource(const Detail::RelationshipRecord& row, EntityId source, EntityId target, ChangeStamp stamp) {
    Detail::ColumnBase& targets = *columns_[row.target];
    if (const Detail::TargetCell cell = row.ops.cellOf(targets, target); cell.list != nullptr) {
        Detail::RelationshipStore::Append(*cell.list, source);
        Detail::MarkWritten(targets, *cell.changed, *cell.written, stamp);
        return false;
    }
    row.ops.make(targets, target, source, stamp);
    return true;
}

void World::HostDetach(const Detail::RelationshipRecord& row, EntityId source, EntityId target) {
    const Detached detached = DetachSource(row, source, target, WriteStamp());
    if (detached == Detached::No) return;
    MarkApiWritten(Detail::EntryKind::Component, row.target);
    if (detached == Detached::Emptied) columns_[row.target]->Erase(target);
}

RejectedRelationship World::RejectedOf(const Detail::RelationshipRecord& row, EntityId entity, EntityId target,
                                       RelationshipPath path) const {
    RejectedRelationship rejected;
    rejected.entity = entity;
    rejected.target = target;
    rejected.reason = target == entity ? RelationshipRejectReason::SelfReference : RelationshipRejectReason::TargetNotAlive;
    rejected.relationship = data_->components[row.source].name;
    rejected.syncEpoch = syncEpoch_;
    rejected.path = path;
    return rejected;
}

void World::HostInsertSource(ComponentId component, EntityId source, Detail::ValueBox& value) {
    const Detail::RelationshipRecord& row = *Detail::RelationshipOfSource(*data_, component);
    Detail::ColumnBase& sources = *columns_[component];
    const ChangeStamp stamp = WriteStamp();
    const EntityId target = row.ops.targetIn(value);
    const std::optional<EntityId> existing = row.ops.targetOf(sources, source);
    if (target == source || !std::binary_search(entities_.begin(), entities_.end(), target)) {
        // DI-KS 31: the relationship does not hold; one that held before goes (no hook on this path).
        RejectedRelationship rejected = RejectedOf(row, source, target, RelationshipPath::Host);
        rejected.emitter = "Host";
        RecordRejectedRelationship(std::move(rejected));
        if (existing) {
            sources.Erase(source);
            HostDetach(row, source, *existing);
        }
        return;
    }
    if (existing) {
        if (*existing == target) {
            // The same target again: the new value is written, the target's list unchanged (S2).
            value.PutInto(sources, source, stamp);
            return;
        }
        HostDetach(row, source, *existing);
    }
    if (row.kind.sources == SourcesPerTarget::One) {
        // Q1 (A): the new source replaces the one the target lists; no hook runs on this path, so it is recorded.
        const Detail::TargetCell cell = row.ops.cellOf(*columns_[row.target], target);
        if (cell.list != nullptr && !cell.list->empty()) {
            const EntityId old = (*cell.list)[0];
            RejectedRelationship rejected = RejectedOf(row, old, target, RelationshipPath::Host);
            rejected.reason = RelationshipRejectReason::Displaced;
            rejected.emitter = "Host";
            RecordRejectedRelationship(std::move(rejected));
            sources.Erase(old);
            DetachSource(row, old, target, stamp);
        }
    }
    value.PutInto(sources, source, stamp);
    AttachSource(row, source, target, stamp);
    MarkApiWritten(Detail::EntryKind::Component, row.target);
}

bool World::HostRemoveSource(ComponentId component, EntityId source) {
    const Detail::RelationshipRecord& row = *Detail::RelationshipOfSource(*data_, component);
    Detail::ColumnBase& sources = *columns_[component];
    const std::optional<EntityId> existing = row.ops.targetOf(sources, source);
    if (!existing) return false;
    sources.Erase(source);
    HostDetach(row, source, *existing);
    return true;
}

std::uint64_t World::MembershipEpoch() const noexcept {
    std::uint64_t sum = entitiesEpoch_;
    for (const auto& column : columns_) sum += column->epoch;
    return sum;
}

void World::MakeAlive(EntityId id) {
    const auto at = std::lower_bound(entities_.begin(), entities_.end(), id);
    if (at != entities_.end() && *at == id) return;
    entities_.insert(at, id);
    ++entitiesEpoch_;
}

void World::Access(Detail::EntryKind kind, std::uint32_t id, std::uint8_t mode, bool structural) const {
    World& self = const_cast<World&>(*this);
    Detail::SystemContext* call = Detail::CurrentCall(self);
    switch (state_) {
    case WorldState::Running:
    case WorldState::Applying: {
        // W-6: in a run, only a System or hook of this World on this thread touches it.
        GYO_ASSERT(call != nullptr);
        // W-3: membership changes only at sync points.
        GYO_ASSERT(!structural);
        if (!verification_) return;
        const Detail::AccessDesc& access = *call->access;
        bool declared = false;
        // ExclusiveWorld declares every component and resource value (DI-KS 1); events are not in it.
        if (access.wholeWorld && kind != Detail::EntryKind::Message) declared = true;
        const auto entry = std::lower_bound(access.entries.begin(), access.entries.end(), std::make_pair(kind, id),
                                            [](const Detail::AccessEntry& e, const std::pair<Detail::EntryKind, std::uint32_t>& k) {
                                                return e.kind != k.first ? e.kind < k.first : e.id < k.second;
                                            });
        if (entry != access.entries.end() && entry->kind == kind && entry->id == id) {
            // A declared write also allows a read of the same storage.
            if ((entry->modes & mode) == mode || (mode == Detail::kModeRead && (entry->modes & Detail::kModeWrite) != 0)) {
                declared = true;
            }
        }
        if (declared) return;
        const char* what = kind == Detail::EntryKind::Component ? "component"
                           : kind == Detail::EntryKind::Resource ? "resource"
                                                                 : "message";
        const std::string& name = kind == Detail::EntryKind::Component ? data_->components[id].name
                                  : kind == Detail::EntryKind::Resource ? data_->resources[id].name
                                                                        : data_->messages[id].name;
        KernelError error(KernelErrorCode::AccessViolation,
                          std::string(mode == Detail::kModeWrite ? "write" : "read") + " of " + what + " '" + name +
                              "' through the World API, not declared by " + CallText(*call),
                          "id " + std::to_string(id));
        error.rule = "W-5";
        error.world = name_;
        error.Wrap(CallText(*call));
        if (breakOnKernelError_ && breakHook_) breakHook_(error);
        call->errors.push_back(std::move(error));
        return;
    }
    case WorldState::Interrupted:
        // After an Err the Host may read (diagnostics, the summary); writes need a rebuilt World.
        GYO_ASSERT(mode == Detail::kModeRead);
        return;
    case WorldState::Ready:
        if (mode == Detail::kModeRead) return;
        MarkApiWritten(kind, id);
        return;
    }
}

void World::MarkApiWritten(Detail::EntryKind kind, std::uint32_t id) const {
    std::vector<Snapshot>& snapshots = kind == Detail::EntryKind::Component  ? columnSnapshots_
                                       : kind == Detail::EntryKind::Resource ? resourceSnapshots_
                                                                             : messageSnapshots_;
    if (id < snapshots.size()) snapshots[id].apiWritten = true;
}

// ---- Handles' operations (Context.hpp)

namespace Detail {

SystemContext* CurrentCall(World& world) noexcept {
    SystemContext* call = CurrentThreadCall();
    return call != nullptr && call->world == &world ? call : nullptr;
}

SystemContext& RequireCall(World& world) {
    SystemContext* call = CurrentCall(world);
    GYO_ASSERT(call != nullptr);  // W-6
    return *call;
}

// The type lookups are every typed entry's first step (World API and handles),
// so they attach the World to a new Registry version (declaration 3.2 rule 5).
ComponentId ComponentIdOf(const World& world, TypeKey key) {
    world.Sync();
    const TypeEntry* entry = world.data_->FindType(key);
    GYO_ASSERT(entry != nullptr && entry->role == TypeRole::Component);
    return entry->id;
}

ResourceId ResourceIdOf(const World& world, TypeKey key) {
    world.Sync();
    const TypeEntry* entry = world.data_->FindType(key);
    GYO_ASSERT(entry != nullptr && entry->role == TypeRole::Resource);
    return entry->id;
}

MessageTypeId MessageIdOf(const World& world, TypeKey key) {
    world.Sync();
    const TypeEntry* entry = world.data_->FindType(key);
    GYO_ASSERT(entry != nullptr && entry->role == TypeRole::Message);
    return entry->id;
}

EventTypeId EventIdOf(const World& world, TypeKey key) {
    world.Sync();
    const TypeEntry* entry = world.data_->FindType(key);
    GYO_ASSERT(entry != nullptr && entry->role == TypeRole::Event);  // Registrar::Event
    return entry->id;
}

namespace {
void RequireRunningCall(World& world) {
    if (world.State() == WorldState::Running || world.State() == WorldState::Applying) {
        GYO_ASSERT(CurrentCall(world) != nullptr);  // W-6
    }
}
} // namespace

void CheckHandle(World& world, std::uint64_t callSerial, std::uint64_t syncEpoch, std::string_view what) {
    RequireRunningCall(world);
    if (!world.verification_) return;
    SystemContext* call = CurrentCall(world);
    if (call == nullptr) return;  // the Host in Ready: no call to report to; W-6 covers a run
    if (call->callSerial == callSerial && world.syncEpoch_ == syncEpoch) return;
    KernelError error(KernelErrorCode::StaleHandle,
                      std::string(what) + " handle used outside the call that fetched it" +
                          (world.syncEpoch_ != syncEpoch ? " (a sync point has passed since)" : ""),
                      "fetched in call " + std::to_string(callSerial) + ", used in call " +
                          std::to_string(call->callSerial));
    error.rule = "W-4";
    error.world = world.name_;
    error.Wrap(CallText(*call));
    if (world.breakOnKernelError_ && world.breakHook_) world.breakHook_(error);
    call->errors.push_back(std::move(error));
}

ColumnBase& ColumnAt(World& world, ComponentId id) {
    RequireRunningCall(world);
    return *world.columns_[id];
}

ResourceBase& ResourceAt(World& world, ResourceId id) {
    RequireRunningCall(world);
    world.CheckThread(id);
    return *world.resources_[id];
}

// DI-KS 36: an extract source, read through const access while it is Ready.
const ColumnBase& SourceColumnAt(const World& source, ComponentId id) {
    return *source.columns_[id];
}

const ResourceBase& SourceResourceAt(const World& source, ResourceId id) {
    source.CheckThread(id);
    return *source.resources_[id];
}

MessageBufferBase& MessagesAt(World& world, MessageTypeId id) {
    RequireRunningCall(world);
    return *world.messages_[id];
}

ChangeStamp CurrentStamp(const World& world) noexcept {
    return world.stamp_;
}

std::span<const EntityId> AliveEntities(const World& world) noexcept {
    return world.entities_;
}

std::size_t ComponentCount(const World& world) noexcept {
    return world.columns_.size();
}

std::size_t ResourceCount(const World& world) noexcept {
    return world.resources_.size();
}

std::vector<ComponentId> SetMembersOf(const World& world, TypeKey setTag) {
    world.Sync();
    const TypeEntry* entry = world.data_->FindType(setTag);
    GYO_ASSERT(entry != nullptr && entry->role == TypeRole::SetTag);
    return world.data_->namedSets[entry->id].members;
}

namespace {

bool CursorBefore(const MessageCursor& a, const MessageCursor& b) {
    return std::tie(a.message, a.system, a.mount, a.slot) < std::tie(b.message, b.system, b.mount, b.slot);
}

} // namespace

std::uint64_t MessageCursorOf(World& world, const SystemContext& call, MessageTypeId id) {
    RequireRunningCall(world);
    GYO_ASSERT(call.reader.valid);  // a hook is no reader (Registrar::Hook rejects MessageReader)
    const MessageCursor key{id, call.reader.system, call.reader.mount, call.reader.slot, 0};
    const auto at = std::lower_bound(world.cursors_.begin(), world.cursors_.end(), key, CursorBefore);
    if (at != world.cursors_.end() && !CursorBefore(key, *at)) return at->read;
    // The reader's first run: from the oldest record kept (every record before
    // it was trimmed or dropped, so the seq before it is where it stands).
    const MessageBufferBase& buffer = *world.messages_[id];
    const std::uint64_t start = buffer.Size() > 0 ? buffer.SeqAt(0) - 1 : buffer.nextSeq - 1;
    world.cursors_.insert(at, MessageCursor{id, call.reader.system, call.reader.mount, call.reader.slot, start});
    return start;
}

void AdvanceMessageCursor(World& world, const ReaderKey& reader, MessageTypeId id, std::uint64_t read) {
    const MessageCursor key{id, reader.system, reader.mount, reader.slot, 0};
    const auto at = std::lower_bound(world.cursors_.begin(), world.cursors_.end(), key, CursorBefore);
    GYO_ASSERT(at != world.cursors_.end() && !CursorBefore(key, *at));  // made by MessageCursorOf
    if (read > at->read) at->read = read;
}

void RecordDroppedMessage(World& world, MessageTypeId id, std::uint64_t seq) {
    DiagnosticsBase* found = FindDiagnostics(world, KeyOf<DroppedMessages>());
    if (found == nullptr) {
        auto made = std::make_unique<DiagnosticsBuffer<DroppedMessages>>();
        found = made.get();
        AddDiagnostics(world, KeyOf<DroppedMessages>(), std::move(made));
    }
    auto& entries = static_cast<DiagnosticsBuffer<DroppedMessages>*>(found)->entries;
    World::DroppedEntry& dropped = world.droppedEntry_[id];
    std::optional<std::size_t>& entry = dropped.entry;
    if (!entry) {
        DroppedMessages record;
        record.message = world.data_->messages[id].name;
        record.firstSeq = seq;
        // The World's sync point number at the first drop of the Run (L8).
        entries.push_back(DiagnosticsBuffer<DroppedMessages>::Entry{world.syncEpoch_, std::move(record)});
        entry = entries.size() - 1;
    }
    DroppedMessages& record = entries[*entry].record;
    ++record.count;
    record.lastSeq = seq;
    // The readers that held seq unread, merged with this Run's earlier ones in
    // cursor order (registrationSeq, mount, slot).
    for (const MessageCursor& cursor : world.cursors_) {
        if (cursor.message != id || cursor.read >= seq) continue;
        const auto at = std::lower_bound(dropped.readers.begin(), dropped.readers.end(), cursor, CursorBefore);
        if (at == dropped.readers.end() || CursorBefore(cursor, *at)) dropped.readers.insert(at, cursor);
    }
    record.readers.clear();
    for (const MessageCursor& reader : dropped.readers) record.readers.push_back(world.ReaderInfoOf(reader));
}

void Push(SystemContext& call, Record record) {
    World& world = *call.world;
    GYO_ASSERT(world.state_ == WorldState::Running || world.state_ == WorldState::Applying);
    // F-5: while Applying only hooks and observers record (into the next window).
    GYO_ASSERT(world.state_ != WorldState::Applying || call.hook || call.observer);
    record.planPos = call.planPos;
    record.recSeq = (*call.recSeq)++;
    record.emitter = call.name;
    record.emitterHook = call.hook;
    record.emitterKey = call.access;
    // Kernel-follow-target declaration 3.2: a System's records see the World from its level's last sync
    // point on; a hook's or an observer's from the application (or trigger) that runs it.
    GYO_ASSERT(call.hook || call.observer || !world.runStack_.empty());
    record.windowStart = call.hook || call.observer ? world.applicationStart_ : world.runStack_.back().windowStart;
    call.queue->push_back(std::move(record));
}

KernelError CallError(SystemContext& call, KernelErrorCode code, std::string rule, std::string message) {
    World& world = *call.world;
    KernelError error(code, std::move(message));
    error.rule = std::move(rule);
    error.world = world.name_;
    error.Wrap(CallText(call));
    if (world.breakOnKernelError_ && world.breakHook_) world.breakHook_(error);
    call.returned.push_back(error);
    return error;
}

KernelError CallerError(SystemContext& call, KernelErrorCode code, std::string rule, std::string message) {
    KernelError error(code, std::move(message));
    error.rule = std::move(rule);
    error.world = call.world->name_;
    error.Wrap(CallText(call));
    return error;
}

std::uint64_t CurrentSyncEpoch(const World& world) noexcept {
    return world.syncEpoch_;
}

ChangeStamp NextStamp(World& world) noexcept {
    return ++world.stamp_;
}

ResourceBase* AllotterSlot(World& world) noexcept {
    return world.data_->allotter ? world.resources_[*world.data_->allotter].get() : nullptr;
}

std::optional<EntityId> Allot(World& world) {
    ResourceBase* slot = AllotterSlot(world);
    GYO_ASSERT(slot != nullptr && world.data_->allotterOps.allot != nullptr);  // D-E3 at Finish
    slot->changed = world.stamp_;  // W-11: the allotter is written
    return world.data_->allotterOps.allot(*slot);
}

DiagnosticsBase* FindDiagnostics(World& world, TypeKey key) noexcept {
    for (auto& [k, buffer] : world.diagnostics_) {
        if (k == key) return buffer.get();
    }
    return nullptr;
}

void AddDiagnostics(World& world, TypeKey key, std::unique_ptr<DiagnosticsBase> buffer) {
    world.diagnostics_.emplace_back(key, std::move(buffer));
}

// The Executor's merge of one call's errors (spec B.4 point 7, E.2 step 5):
// violations, boundary differences, kernel errors the System dropped and the
// System's own Err, as one sibling list (one error alone is returned as is).
std::optional<KernelError> CombineCall(SystemContext& call, Engine::Base::Result<void, KernelError> result,
                                       const std::vector<std::string>& changed) {
    World& world = *call.world;
    std::vector<KernelError> list = std::move(call.errors);
    for (const std::string& storage : changed) {
        KernelError error(KernelErrorCode::BoundaryChange,
                          "'" + storage + "' changed during " + CallText(call) + ", which does not declare writing it");
        error.rule = "A.6";
        error.world = world.name_;
        error.Wrap(CallText(call));
        if (world.breakOnKernelError_ && world.breakHook_) world.breakHook_(error);
        list.push_back(std::move(error));
    }
    if (result) {
        for (KernelError& dropped : call.returned) list.push_back(std::move(dropped));
    } else {
        KernelError own = std::move(result).error();
        for (KernelError& returned : call.returned) {
            if (!ContainsError(own, returned)) list.push_back(std::move(returned));
        }
        list.push_back(std::move(own));
    }
    if (list.empty()) return std::nullopt;
    if (list.size() == 1) return std::move(list.front());
    KernelError siblings(KernelErrorCode::Siblings, std::to_string(list.size()) + " errors in " + CallText(call));
    siblings.world = world.name_;
    siblings.siblings = std::move(list);
    return siblings;
}

} // namespace Detail

// ---- Hooks (spec F.4)

Engine::Base::Result<void, KernelError> World::RunHook(std::size_t hook, EntityId entity, ComponentId component,
                                                       std::uint32_t planPos, std::string_view schedule, ChangeStamp stamp) {
    const Detail::HookRecord& record = data_->hooks[hook];
    Detail::SystemContext call;
    call.world = this;
    call.executor = executor_;
    call.access = &hookAccess_[hook];
    call.name = record.name;
    call.schedule = schedule;
    call.planPos = planPos;
    call.hook = true;
    call.stamp = stamp;
    call.lastRun = 0;
    call.callSerial = ++callSerial_;
    call.syncEpoch = syncEpoch_;
    // S5: a hook an immediate change ran records into that change's own queue.
    call.immediateChange = hookTarget_ != nullptr;
    HookQueue& queue = hookTarget_ != nullptr ? *hookTarget_ : HookQueueOf(schedule);
    call.queue = &queue.records;
    call.recSeq = &queue.recSeq;
    const std::size_t recordsBefore = queue.records.size();
    call.hookEntity = entity;
    call.hookComponent = component;
    // Layer 2 around a hook (spec A.6): a hook writes no storage directly (its
    // writes are deferred records, events and diagnostics), so every storage but
    // the event buffers it declares must be unchanged by the call.
    if (verification_) TakeSnapshots();
    Engine::Base::Result<void, KernelError> result = [&]() -> Engine::Base::Result<void, KernelError> {
        Detail::CallScope scope(call);
        return record.run(call);
    }();
    if (trackRoundRecorders_ && queue.records.size() > recordsBefore) roundRecorders_.push_back(hook);
    std::vector<std::string> changed;
    if (verification_) changed = CompareAfter(hookAccess_[hook]);
    std::optional<KernelError> error = Detail::CombineCall(call, std::move(result), changed);
    if (!error) return {};
    // One more layer of the context chain (vertical), not a sibling: the leaves keep their codes and rules.
    error->Wrap("hook '" + record.name + "' at " +
                (call.immediateChange ? "step " + std::to_string(planPos) + " (an immediate change)"
                                      : "sync point step " + std::to_string(planPos)) +
                " of schedule '" + std::string(schedule) + "'");
    return Engine::Base::Err(std::move(*error));
}

// Per (entity, component), the lifecycle reactions of one cell (time-events
// declaration 4.2; flecs and Bevy order them so): a new cell's OnAdd hooks,
// then its Add observers; a leaving cell's Remove observers, then its OnRemove
// hooks (the cell still readable by both).
Engine::Base::Result<void, KernelError> World::RunHooks(HookTrigger trigger, EntityId entity, ComponentId component,
                                                        std::uint32_t planPos, std::string_view schedule,
                                                        ChangeStamp stamp) {
    if (trigger == HookTrigger::OnRemove) {
        auto observed = RunObservers(ObserverTrigger::Remove, component, nullptr, entity, planPos, schedule, stamp, false);
        if (!observed) return observed;
    }
    for (std::size_t h = 0; h < data_->hooks.size(); ++h) {
        const Detail::HookRecord& hook = data_->hooks[h];
        if (hook.trigger != trigger || !hook.componentId || *hook.componentId != component) continue;
        auto result = RunHook(h, entity, component, planPos, schedule, stamp);
        if (!result) return result;
    }
    if (trigger == HookTrigger::OnAdd) {
        return RunObservers(ObserverTrigger::Add, component, nullptr, entity, planPos, schedule, stamp, false);
    }
    return {};
}

// ---- Observers (event cursor declaration 3.3)

Engine::Base::Result<void, KernelError> World::RunObservers(ObserverTrigger trigger, std::uint32_t id, const void* payload,
                                                            std::optional<EntityId> target, std::uint32_t planPos,
                                                            std::string_view schedule, ChangeStamp stamp, bool ownStamp,
                                                            EventHop* hop) {
    for (const std::uint32_t index : data_->observerOrder) {
        const Detail::ObserverRecord& record = data_->observers[index];
        if (record.trigger != trigger || !record.observedId || *record.observedId != id) continue;
        ObserverState& state = observerState_[index];
        Detail::SystemContext call;
        call.world = this;
        call.executor = executor_;
        call.access = &observerAccess_[index];
        call.name = record.name;
        call.schedule = schedule;
        call.planPos = planPos;
        call.observer = true;
        call.immediateChange = (hookTarget_ != nullptr);
        call.eventKey = record.event;
        call.eventPayload = payload;
        call.eventTarget = target;
        call.eventOriginalTarget = hop != nullptr ? hop->origin : target;
        call.eventStop = hop != nullptr ? &hop->stop : nullptr;
        call.stamp = ownStamp ? ++stamp_ : stamp;
        call.lastRun = state.lastRun;
        call.callSerial = ++callSerial_;
        call.syncEpoch = syncEpoch_;
        // An observer is a reader of its own (event cursor declaration 3.2).
        call.reader = Detail::ReaderKey{index, Detail::kObserverMount, 0, true};
        call.locals = &state.locals;
        HookQueue& into = call.immediateChange ? *hookTarget_ : HookQueueOf(schedule);
        call.queue = &into.records;
        call.recSeq = &into.recSeq;
        const std::size_t recordsBefore = into.records.size();
        // Layer 2 around the call (spec A.6), like a hook's.
        if (verification_) TakeSnapshots();
        Engine::Base::Result<void, KernelError> result = [&]() -> Engine::Base::Result<void, KernelError> {
            Detail::CallScope scope(call);
            return record.run(call);
        }();
        state.lastRun = call.stamp;
        if (trackRoundRecorders_ && into.records.size() > recordsBefore) roundObserverRecorders_.push_back(index);
        std::vector<std::string> changed;
        if (verification_) changed = CompareAfter(observerAccess_[index]);
        std::optional<KernelError> error = Detail::CombineCall(call, std::move(result), changed);
        if (!error) continue;
        const char* what = trigger == ObserverTrigger::Add               ? "Add of component '"
                           : trigger == ObserverTrigger::Remove          ? "Remove of component '"
                           : trigger == ObserverTrigger::TargetDespawned ? "TargetDespawned of relationship '"
                                                                         : "event '";
        const std::string& subject =
            trigger == ObserverTrigger::Event ? data_->events[id].name : data_->components[id].name;
        error->Wrap("observer '" + record.name + "' of " + what + subject + "' at " +
                    (call.immediateChange ? "step " + std::to_string(planPos) + " (outside a sync point)"
                                          : "sync point step " + std::to_string(planPos)) +
                    " of schedule '" + std::string(schedule) + "'");
        return Engine::Base::Err(std::move(*error));
    }
    return {};
}

Engine::Base::Result<void, KernelError> World::DeliverEvent(EventTypeId id, const void* payload,
                                                            std::optional<EntityId> target, TriggerOptions options,
                                                            std::uint32_t planPos, std::string_view schedule,
                                                            ChangeStamp stamp, bool ownStamp, std::string_view emitter,
                                                            bool emitterIsHook) {
    const std::optional<std::uint32_t> row = data_->eventPropagation[id].row;
    EventHop hop{target, false};
    if (!options.propagate || !target || !row) {
        return RunObservers(ObserverTrigger::Event, id, payload, target, planPos, schedule, stamp, ownStamp, &hop);
    }
    const Detail::RelationshipRecord& along = data_->relationships[*row];
    // The entities this propagation has passed: each has the event once (declaration 5.7).
    std::vector<EntityId> passed;
    for (EntityId at = *target;;) {
        Engine::Base::Result<void, KernelError> observed =
            RunObservers(ObserverTrigger::Event, id, payload, at, planPos, schedule, stamp, ownStamp, &hop);
        if (!observed) {
            KernelError error = std::move(observed).error();
            error.Wrap("propagation of event '" + data_->events[id].name + "' along '" +
                       data_->components[along.source].name + "' at entity " + std::to_string(at) +
                       ", triggered on entity " + std::to_string(*target));
            return Engine::Base::Err(std::move(error));
        }
        if (hop.stop) return {};
        const std::optional<EntityId> next = along.ops.targetOf(*columns_[along.source], at);
        if (!next) return {};
        passed.push_back(at);
        if (std::find(passed.begin(), passed.end(), *next) != passed.end()) {
            PropagationCycle cycle;
            cycle.event = data_->events[id].name;
            cycle.origin = *target;
            cycle.revisited = *next;
            cycle.emitter = std::string(emitter);
            cycle.emitterIsHook = emitterIsHook;
            cycle.schedule = std::string(schedule);
            cycle.step = planPos;
            cycle.syncEpoch = syncEpoch_;
            RecordKernelDiagnostics(std::move(cycle));
            return {};
        }
        at = *next;
    }
}

// ---- The sync point (spec F.2)

namespace {

struct NewCell {
    EntityId entity;
    ComponentId component;
};

// The net result of one application of records (DI-KS 9; v8-arch-gyo2-kernel-net-result): each entity's
// Spawn, Despawn, Insert and Remove records are walked in (planPos, recSeq) order from the state step 2
// leaves, so a cell keeps what its last record says and an entity spawned and despawned in one
// application never exists. Steps 3 to 5 apply what the walk keeps; a record it voids is never applied.
struct NetReject {
    const Detail::Record* record;
    SpawnRejectReason reason;
    std::string_view other;
};
struct NetSpawn {
    Detail::Record* record;
    // Components of the bundle whose last record is a Remove: not written.
    std::vector<ComponentId> taken;
};
struct NetResult {
    // Step 3, (EntityId, ComponentId) ascending: the cells taken off or replaced.
    std::vector<std::pair<EntityId, ComponentId>> removes;
    // Step 4: the dropped spawns (spec F-13) in (EntityId, planPos, recSeq) order; the spawns kept, by EntityId.
    std::vector<NetReject> rejects;
    std::vector<NetSpawn> spawns;
    // Step 5, (EntityId, ComponentId) ascending: the insert each cell keeps.
    std::vector<Detail::Record*> inserts;
    // The inserts that found no entity when the walk reached them.
    std::uint64_t droppedMissingEntity = 0;
    // Ascending: the ids whose walk made an identity with a Spawn that a later record despawned, none alive
    // at the end (E5: never existed; kernel-follow-target 3.2, a target that lived in the window).
    std::vector<EntityId> ghosts;
};

// What the walk reads of the World.
struct NetWorld {
    // E1: alive before step 2, and not despawned there by another entity's Despawn relationship alone.
    std::function<bool(EntityId)> aliveAtStart;
    // After step 2.
    std::function<bool(EntityId)> aliveNow;
    std::function<bool(EntityId, ComponentId)> has;
    // A record's id is in this World's allotter range and the record is checked for it.
    std::function<bool(const Detail::Record&)> inAllotterRange;
    // Who spawned the id at this sync point's earlier application (step 0), when one did and it is alive.
    std::function<std::optional<std::string_view>(EntityId)> spawnedHere;
};

NetResult NetOf(std::vector<Detail::Record>& records, const NetWorld& world) {
    using Detail::Record;
    using Detail::RecordKind;
    using Dropped = std::optional<std::pair<SpawnRejectReason, std::string_view>>;
    NetResult net;
    std::vector<Record*> walk;
    for (Record& r : records) {
        if (r.kind == RecordKind::Spawn || r.kind == RecordKind::Despawn || r.kind == RecordKind::Insert ||
            r.kind == RecordKind::Remove) {
            walk.push_back(&r);
        }
    }
    auto key = [](const Record* r) { return std::make_tuple(r->entity, r->planPos, r->recSeq); };
    std::sort(walk.begin(), walk.end(), [&](const Record* a, const Record* b) { return key(a) < key(b); });
    for (std::size_t i = 1; i < walk.size(); ++i) {
        GYO_ASSERT(key(walk[i - 1]) != key(walk[i]));  // the key is unique in an application (F.1)
    }
    struct Cell {
        // The identity had the cell when it began (the entity before step 2, or the spawn's bundle).
        bool before = false;
        // A Remove was reached.
        bool removed = false;
        // The last Insert reached, when no Remove came after it.
        Record* insert = nullptr;
    };
    for (std::size_t first = 0; first < walk.size();) {
        const EntityId id = walk[first]->entity;
        std::size_t end = first + 1;
        while (end < walk.size() && walk[end]->entity == id) ++end;
        const std::span<Record* const> of(walk.data() + first, end - first);
        first = end;

        // Spec F-13 before the walk: a SpawnWithId in the allotter range; and every spawn of an id two or
        // more emitters spawn, so the result never depends on the registration order of Systems or hooks
        // that do not conflict. The reasons are those of the state step 2 leaves.
        std::vector<Dropped> dropped(of.size());
        std::vector<std::size_t> candidates;
        for (std::size_t i = 0; i < of.size(); ++i) {
            if (of[i]->kind != RecordKind::Spawn) continue;
            if (world.inAllotterRange(*of[i])) {
                dropped[i].emplace(SpawnRejectReason::IdInAllotterRange, std::string_view{});
            } else {
                candidates.push_back(i);
            }
        }
        const bool emitters = std::any_of(candidates.begin(), candidates.end(), [&](std::size_t c) {
            return of[c]->emitterKey != of[candidates.front()]->emitterKey;
        });
        if (emitters) {
            const std::optional<std::string_view> here = world.spawnedHere(id);
            for (std::size_t c : candidates) {
                if (world.aliveNow(id)) {
                    dropped[c].emplace(here ? SpawnRejectReason::IdSpawnedTwice : SpawnRejectReason::IdAlive,
                                       here.value_or(std::string_view{}));
                    continue;
                }
                std::string_view other;
                for (std::size_t o : candidates) {
                    if (of[o]->emitterKey != of[c]->emitterKey) {
                        other = of[o]->emitter;
                        break;
                    }
                }
                dropped[c].emplace(SpawnRejectReason::IdSpawnedTwice, other);
            }
        }

        // The walk (E1 to E5): which identity of the id is alive after each record.
        enum class Who : std::uint8_t { Nobody, Before, Spawned };
        Who who = world.aliveAtStart(id) ? Who::Before : Who::Nobody;
        Record* spawn = nullptr;
        bool spawnedOnce = false;
        std::map<ComponentId, Cell> cells;
        auto cellOf = [&](ComponentId component) -> Cell& {
            auto [at, made] = cells.try_emplace(component);
            if (made) {
                at->second.before = who == Who::Before
                                        ? world.has(id, component)
                                        : std::any_of(spawn->bundle.begin(), spawn->bundle.end(),
                                                      [&](const Detail::BundleValue& part) {
                                                          return part.component == component;
                                                      });
            }
            return at->second;
        };
        for (std::size_t i = 0; i < of.size(); ++i) {
            Record& r = *of[i];
            switch (r.kind) {
            case RecordKind::Despawn:
                // E2: the identity's records not yet applied go with it; nothing when none is alive.
                who = Who::Nobody;
                spawn = nullptr;
                cells.clear();
                break;
            case RecordKind::Spawn:
                if (dropped[i]) break;
                if (who == Who::Spawned) {
                    dropped[i].emplace(SpawnRejectReason::IdSpawnedTwice, spawn->emitter);
                } else if (who == Who::Before) {
                    const std::optional<std::string_view> here = world.spawnedHere(id);
                    dropped[i].emplace(here ? SpawnRejectReason::IdSpawnedTwice : SpawnRejectReason::IdAlive,
                                       here.value_or(std::string_view{}));
                } else {
                    // E3: a new identity, its cells from the bundle.
                    who = Who::Spawned;
                    spawn = &r;
                    spawnedOnce = true;
                }
                break;
            case RecordKind::Insert:
                if (who == Who::Nobody) {
                    ++net.droppedMissingEntity;  // E4
                    break;
                }
                cellOf(r.id).insert = &r;
                break;
            case RecordKind::Remove:
                if (who == Who::Nobody) break;
                {
                    Cell& cell = cellOf(r.id);
                    cell.removed = true;
                    cell.insert = nullptr;
                }
                break;
            default: break;
            }
        }
        for (std::size_t i = 0; i < of.size(); ++i) {
            if (dropped[i]) net.rejects.push_back(NetReject{of[i], dropped[i]->first, dropped[i]->second});
        }

        // E5: what is left. A spawned identity was never notified, so a cell of its bundle removed and
        // inserted again is an add; one of the entity before step 2 is replaced (OnRemove, then OnAdd).
        if (who == Who::Before) {
            for (const auto& [component, cell] : cells) {
                if (cell.before && cell.removed) net.removes.emplace_back(id, component);
                if (cell.insert != nullptr) net.inserts.push_back(cell.insert);
            }
        } else if (who == Who::Spawned) {
            NetSpawn kept{spawn, {}};
            for (const auto& [component, cell] : cells) {
                if (cell.insert != nullptr) {
                    net.inserts.push_back(cell.insert);
                } else if (cell.before && cell.removed) {
                    kept.taken.push_back(component);
                }
            }
            net.spawns.push_back(std::move(kept));
        } else if (spawnedOnce) {
            net.ghosts.push_back(id);
        }
    }
    return net;
}

} // namespace

Engine::Base::Result<void, KernelError> World::ApplySync(std::uint32_t planPos, std::string_view schedule,
                                                         ChangeStamp stamp, std::vector<Detail::Record>* immediate,
                                                         Detail::Application application) {
    using Detail::Record;
    using Detail::RecordKind;
    using Result = Engine::Base::Result<void, KernelError>;

    // Spec F-13: the ids spawned at this sync point (both phases), ascending, with who spawned each.
    std::vector<std::pair<EntityId, std::string_view>> spawnedHere;
    // The trigger records of both phases, in order (delivered by the last step).
    std::vector<Detail::Record*> triggers;
    // Kernel-follow-target declaration 3.5.3: the TargetDespawned<R> notices of both phases, in order.
    struct Notice {
        EntityId source;
        ComponentId relationship;
        EntityId target;
    };
    std::vector<Notice> notices;

    // K0: the running level's records start at its windowBase; the records
    // before it are the outer levels', applied later at their own sync points.
    const std::size_t base = runStack_.empty() ? 0 : runStack_.back().windowBase;
    GYO_ASSERT(base <= window_.size());
    // The level being applied is the innermost one (its records are the tail).
    GYO_ASSERT(runStack_.empty() || runStack_.back().schedule == schedule);

    // One phase: step 0 applies the hook queue this way, steps 1 to 7 the window's records.
    auto phase = [&](std::vector<Record>& records) -> Result {
        // Kernel-follow-target declaration 3.2: what the hooks and observers of this application record sees
        // the World from here on.
        applicationStart_ = destroyCount_;
        const std::uint64_t phaseStart = destroyCount_;
        // The triggers (Commands::Trigger) wait for the last step, in record order.
        for (Record& r : records) {
            if (r.kind == RecordKind::Trigger) triggers.push_back(&r);
        }
        // Relationships (DI-KS 30 to 34), one state per row of the relationship table, handled in table order.
        struct Attach {
            std::uint32_t planPos;
            std::uint32_t recSeq;
            const Record* record;
        };
        // A target cell as it was when this phase first touched it, with its changed stamp and write number: one
        // that ends the phase as it began keeps both (DI-KS 30: the stamp moves only when the list changes; W-11:
        // the number goes back with it).
        struct TargetBefore {
            ChangeStamp changed;
            std::uint64_t written;
            Detail::SourceList list;
        };
        struct Kind {
            const Detail::RelationshipRecord* row = nullptr;
            // A restore that names its target puts the target back as given: no upkeep (DI-KS 33).
            bool keep = true;
            // The targets whose list became empty in this phase (removed at step 5b if still empty: the net change).
            std::vector<EntityId> emptied;
            // Each target cell this phase touches, as it was when first touched.
            std::map<EntityId, TargetBefore> before;
            // The source cells this phase added or gave a new target, attached at step 5b in (planPos, recSeq)
            // order (the user's Q1 (A')).
            std::map<EntityId, Attach> attaches;
            // The user's Q3: the sources whose relationship this phase removes or replaces.
            std::vector<EntityId> rewired;
        };
        std::vector<Kind> kinds;
        for (const Detail::RelationshipRecord& row : data_->relationships) {
            const bool given = std::find(application.givenTargets.begin(), application.givenTargets.end(),
                                         row.target) != application.givenTargets.end();
            kinds.push_back(Kind{&row, !given, {}, {}, {}, {}});
        }
        auto kindOf = [&](ComponentId component) -> Kind* {
            for (Kind& kind : kinds) {
                if (kind.row->source == component) return &kind;
            }
            return nullptr;
        };
        auto touch = [&](Kind& kind, EntityId target) {
            if (kind.before.contains(target)) return;
            if (const Detail::TargetCell cell = kind.row->ops.cellOf(*columns_[kind.row->target], target); cell.list != nullptr) {
                kind.before.emplace(target, TargetBefore{*cell.changed, *cell.written, *cell.list});
            }
        };
        auto detach = [&](Kind& kind, EntityId source, EntityId target) {
            if (!kind.keep) return;
            touch(kind, target);
            if (DetachSource(*kind.row, source, target, stamp) == Detached::Emptied) kind.emptied.push_back(target);
        };
        auto alive = [&](EntityId id) { return std::binary_search(entities_.begin(), entities_.end(), id); };
        const RelationshipPath path =
            immediate == nullptr                                     ? RelationshipPath::SyncPoint
            : application.kind == Detail::Application::Kind::Restore ? RelationshipPath::Restore
                                                                     : RelationshipPath::ImmediateChange;
        auto rejectRelationship = [&](const Kind& kind, const Record& record, EntityId entity, EntityId target,
                                      std::optional<RelationshipRejectReason> reason = std::nullopt) {
            RejectedRelationship rejected = RejectedOf(*kind.row, entity, target, path);
            if (reason) rejected.reason = *reason;
            rejected.emitter = std::string(record.emitter);
            rejected.emitterIsHook = record.emitterHook;
            rejected.schedule = std::string(schedule);
            rejected.step = record.planPos;
            rejected.appliedAt = planPos;
            RecordRejectedRelationship(std::move(rejected));
        };
        auto holds = [&](EntityId entity, EntityId target) { return target != entity && alive(target); };

        // Kernel-follow-target declaration 3.5.3: what may be a TargetDespawned<R> notice, collected where the
        // kernel takes a source as its target's despawn says (steps 2 and 2b, the followers, steps 5 and 5b), and
        // judged by the three conditions when the application ends. Only of a change, for an observed relationship.
        struct Candidate {
            EntityId source;
            // The identity this application spawns, not the one alive before.
            bool spawned;
            std::size_t kind;
            EntityId target;
            std::uint64_t windowStart;
            // Taken by the kernel when its target was destroyed (steps 2 and 2b), not when it was to be attached.
            bool atDespawn;
        };
        std::vector<Candidate> candidates;
        auto notice = [&](EntityId source, bool spawned, const Kind& kind, EntityId target, std::uint64_t windowStart,
                          bool atDespawn) {
            if (application.kind != Detail::Application::Kind::Change || !kind.row->targetDespawnedObserved) return;
            candidates.push_back(
                Candidate{source, spawned, static_cast<std::size_t>(&kind - kinds.data()), target, windowStart, atDespawn});
        };
        // Condition 1 for a source alive before: its record of the kind in the last net result walked while it
        // lived (no target for a removal), not its cell.
        struct Recorded {
            std::optional<EntityId> target;
            std::uint64_t windowStart;
        };
        std::map<std::pair<EntityId, std::size_t>, Recorded> recorded;

        // The entities with a record that are alive before step 2 (E1 of the net result).
        std::vector<EntityId> aliveBefore;
        for (const Record& r : records) {
            const bool ofEntity = r.kind == RecordKind::Spawn || r.kind == RecordKind::Despawn ||
                                  r.kind == RecordKind::Insert || r.kind == RecordKind::Remove;
            if (ofEntity && alive(r.entity)) aliveBefore.push_back(r.entity);
        }
        std::sort(aliveBefore.begin(), aliveBefore.end());
        aliveBefore.erase(std::unique(aliveBefore.begin(), aliveBefore.end()), aliveBefore.end());

        // Step 2: despawn, ascending EntityId, only entities alive now, idempotent.
        std::vector<EntityId> despawns;
        // The user's Q3: a source whose relationship this phase removes or replaces is left alone by its target's
        // despawn (not despawned with it, not detached); its cell stays until that record is applied (a
        // replacement is then an overwrite). Read on the net result of the source's cell (DI-KS 9), not record by
        // record: a new target and back again is the same target.
        struct Touch {
            Kind* kind;
            const Record* record;
        };
        std::vector<Touch> touches;
        for (const Record& r : records) {
            if (r.kind == RecordKind::Despawn) despawns.push_back(r.entity);
            if (r.kind != RecordKind::Remove && r.kind != RecordKind::Insert) continue;
            if (Kind* kind = kindOf(r.id)) touches.push_back(Touch{kind, &r});
        }
        auto cellKey = [](const Touch& t) {
            return std::make_tuple(t.kind->row->source, t.record->entity, t.record->planPos, t.record->recSeq);
        };
        std::sort(touches.begin(), touches.end(), [&](const Touch& a, const Touch& b) { return cellKey(a) < cellKey(b); });
        for (std::size_t first = 0; first < touches.size();) {
            std::size_t end = first;
            // A remove anywhere in the cell's records makes its net a removal or a replacement.
            bool removed = false;
            while (end < touches.size() && touches[end].kind == touches[first].kind &&
                   touches[end].record->entity == touches[first].record->entity) {
                removed = removed || touches[end].record->kind == RecordKind::Remove;
                ++end;
            }
            Kind& kind = *touches[first].kind;
            const Record& last = *touches[end - 1].record;
            // The same target again is no detach (R-1, the user 2026-11-23): the source goes as its target does.
            const std::optional<EntityId> now = kind.row->ops.targetOf(*columns_[last.id], last.entity);
            const bool sameTarget = !removed && now && kind.row->ops.targetIn(*last.value) == *now;
            if (!sameTarget) kind.rewired.push_back(last.entity);
            first = end;
        }
        std::sort(despawns.begin(), despawns.end());
        despawns.erase(std::unique(despawns.begin(), despawns.end()), despawns.end());
        for (Kind& kind : kinds) std::sort(kind.rewired.begin(), kind.rewired.end());
        const bool expandLinked = application.kind == Detail::Application::Kind::Change;
        // A despawn's work, depth first: despawn id; or (detach), once the subtree of id is done, take the
        // relationship of the sources it listed in its Detach relationships.
        struct Pending {
            EntityId id;
            bool detach = false;
            std::vector<std::pair<Kind*, EntityId>> detached;
        };
        // Step 2 (and step 2b): despawns each root, ascending, with its subtree; a root alive no longer is skipped.
        auto expand = [&](const std::vector<EntityId>& roots) -> Result {
            std::vector<Pending> pending;
            for (EntityId root : roots) {
                // DI-KS 32, 34 (the user's Q4; Bevy's on_despawn before on_discard): an entity, then the whole subtree of
                // each source of its Despawn relationships in turn, depth first; then the sources of its Detach ones.
                pending.assign(1, Pending{root, false, {}});
                while (!pending.empty()) {
                    Pending next = std::move(pending.back());
                    pending.pop_back();
                    const EntityId id = next.id;
                    if (next.detach) {
                        for (const auto& [kind, source] : next.detached) {
                            // One despawned already was notified then, its whole entity readable (B3); a root of this
                            // expansion keeps its relationship for its own despawn (S1).
                            if (!alive(source) || std::binary_search(roots.begin(), roots.end(), source)) continue;
                            auto hooked = RunHooks(HookTrigger::OnRemove, source, kind->row->source, planPos, schedule, stamp);
                            if (!hooked) return hooked;
                            columns_[kind->row->source]->Erase(source);
                            notice(source, false, *kind, id, phaseStart, true);
                        }
                        continue;
                    }
                    if (!alive(id)) continue;
                    // What it lists and names, per relationship, read before it is destroyed.
                    std::vector<std::vector<EntityId>> listed(kinds.size());
                    std::vector<std::optional<EntityId>> named(kinds.size());
                    for (std::size_t k = 0; k < kinds.size(); ++k) {
                        const Detail::RelationshipRecord& row = *kinds[k].row;
                        named[k] = row.ops.targetOf(*columns_[row.source], id);
                        const Detail::TargetCell cell = row.ops.cellOf(*columns_[row.target], id);
                        if (cell.list != nullptr) listed[k].assign(cell.list->begin(), cell.list->end());
                    }
                    // OnRemove for every component first (ascending ComponentId), so each hook still reads the whole
                    // entity; then destroy in ascending ComponentId (W-7). (Decided by the user, v8-arch-gyo2-despawn-notify-all-then-destroy.)
                    for (std::size_t c = 0; c < columns_.size(); ++c) {
                        if (!columns_[c]->Contains(id)) continue;
                        auto hooked = RunHooks(HookTrigger::OnRemove, id, static_cast<ComponentId>(c), planPos, schedule, stamp);
                        if (!hooked) return hooked;
                    }
                    for (std::size_t c = 0; c < columns_.size(); ++c) {
                        columns_[c]->Erase(id);
                    }
                    entities_.erase(std::lower_bound(entities_.begin(), entities_.end(), id));
                    ++entitiesEpoch_;
                    destroyedAt_[id] = ++destroyCount_;  // the destroy log (kernel-follow-target 3.2)
                    for (std::size_t k = 0; k < kinds.size(); ++k) {
                        if (!named[k]) continue;
                        detach(kinds[k], id, *named[k]);
                        notice(id, false, kinds[k], *named[k], phaseStart, true);
                    }
                    std::vector<EntityId> linked;
                    Pending detached{id, true, {}};
                    for (std::size_t k = 0; k < kinds.size(); ++k) {
                        Kind& kind = kinds[k];
                        for (EntityId source : listed[k]) {
                            // Only a source whose cell names this entity (a target a restore gives may say otherwise).
                            if (kind.row->ops.targetOf(*columns_[kind.row->source], source) != id) continue;
                            if (std::binary_search(kind.rewired.begin(), kind.rewired.end(), source)) continue;  // Q3: its record decides
                            // A restore expands no Despawn: its sources lose their relationship, as Detach ones do.
                            if (expandLinked && kind.row->kind.onTargetDespawn == OnTargetDespawn::Despawn) {
                                linked.push_back(source);
                                continue;
                            }
                            detached.detached.emplace_back(&kind, source);
                        }
                    }
                    if (!detached.detached.empty()) pending.push_back(std::move(detached));
                    for (auto it = linked.rbegin(); it != linked.rend(); ++it) pending.push_back(Pending{*it, false, {}});
                }
            }
            return {};
        };
        if (Result expanded = expand(despawns); !expanded) return expanded;

        // The net result (DI-KS 9): what steps 3 to 5 apply.
        auto spawnedAt = [&](EntityId id) {
            return std::lower_bound(spawnedHere.begin(), spawnedHere.end(), id,
                                    [](const std::pair<EntityId, std::string_view>& s, EntityId key) {
                                        return s.first < key;
                                    });
        };
        NetWorld view;
        view.aliveAtStart = [&](EntityId id) {
            // One despawned at step 2 only by another entity's Despawn relationship has no place in the
            // record order: it begins as not alive, as when step 2 came wholly before the spawns.
            return std::binary_search(aliveBefore.begin(), aliveBefore.end(), id) &&
                   (alive(id) || std::binary_search(despawns.begin(), despawns.end(), id));
        };
        view.aliveNow = alive;
        view.has = [&](EntityId id, ComponentId component) { return columns_[component]->Contains(id); };
        view.inAllotterRange = [&](const Record& r) {
            return r.withId && !r.restore && data_->allotter &&
                   data_->allotterOps.owns(*resources_[*data_->allotter], r.entity);
        };
        view.spawnedHere = [&](EntityId id) -> std::optional<std::string_view> {
            const auto here = spawnedAt(id);
            if (here == spawnedHere.end() || here->first != id) return std::nullopt;
            return here->second;
        };
        NetResult net = NetOf(records, view);

        // Kernel-follow-target (declaration 5.2; DI-KS 32): a source whose net target lived in the record's
        // window (destroyed there, a ghost, or a new follower) and is not alive when this application ends goes
        // as its relationship's OnTargetDespawn says, whichever was recorded first (the user's Q1 C). A Despawn
        // source this application spawns is a new follower: never spawned (a ghost, E5), so a source pointing
        // to it follows too. One alive before is an old follower: despawned at step 2b with its subtree, after
        // every root of step 2 (the user's Q3 A), and the net result is walked again (it begins as not alive,
        // E1's exception). A Detach source does not hold, recorded as nothing (the user's Q2 A). A restore
        // puts back what it is given: nothing follows (P5).
        struct Source {
            Kind* kind;
            EntityId entity;
            EntityId target;
            std::uint64_t windowStart;
            // The identity this application spawns, not the one alive before.
            bool spawned;
        };
        std::set<EntityId> newFollowers;
        std::set<std::pair<EntityId, ComponentId>> detachFollowers;
        // Whether the net result spawns id (net.spawns is by EntityId).
        auto spawnOf = [&](EntityId id) {
            const auto at = std::lower_bound(net.spawns.begin(), net.spawns.end(), id,
                                             [](const NetSpawn& kept, EntityId key) { return kept.record->entity < key; });
            return at != net.spawns.end() && at->record->entity == id;
        };
        std::vector<Source> sourceCells;
        // Lived in a record's window (declaration 3.2): destroyed since the window began, a ghost of this
        // application, or a new follower.
        auto livedInWindow = [&](EntityId target, std::uint64_t start) {
            return DestroyedSince(target, start) || std::binary_search(net.ghosts.begin(), net.ghosts.end(), target) ||
                   newFollowers.contains(target);
        };
        if (application.kind == Detail::Application::Kind::Change) {
            for (;;) {
                // Each source cell of the net result: the insert its cell keeps, or the spawn's bundle part.
                sourceCells.clear();
                std::set<std::pair<EntityId, ComponentId>> inserted;
                for (const Record* r : net.inserts) {
                    if (Kind* kind = kindOf(r->id)) {
                        inserted.emplace(r->entity, r->id);
                        const EntityId target = kind->row->ops.targetIn(*r->value);
                        const bool spawned = spawnOf(r->entity);
                        sourceCells.push_back(Source{kind, r->entity, target, r->windowStart, spawned});
                        if (!spawned) recorded[{r->entity, static_cast<std::size_t>(kind - kinds.data())}] = Recorded{target, r->windowStart};
                    }
                }
                for (const auto& [id, component] : net.removes) {
                    const Kind* kind = kindOf(component);
                    if (kind == nullptr || inserted.contains({id, component})) continue;
                    recorded[{id, static_cast<std::size_t>(kind - kinds.data())}] = Recorded{std::nullopt, 0};
                }
                for (const NetSpawn& kept : net.spawns) {
                    const Record& spawn = *kept.record;
                    for (const Detail::BundleValue& part : spawn.bundle) {
                        Kind* kind = kindOf(part.component);
                        if (kind == nullptr || inserted.contains({spawn.entity, part.component}) ||
                            std::find(kept.taken.begin(), kept.taken.end(), part.component) != kept.taken.end()) {
                            continue;
                        }
                        sourceCells.push_back(Source{kind, spawn.entity, kind->row->ops.targetIn(*part.value), spawn.windowStart, true});
                    }
                }
                newFollowers.clear();
                detachFollowers.clear();
                auto aliveAtEnd = [&](EntityId id) { return (alive(id) || spawnOf(id)) && !newFollowers.contains(id); };
                auto follows = [&](const Source& source) {
                    return livedInWindow(source.target, source.windowStart) && !aliveAtEnd(source.target);
                };
                auto despawnsWith = [](const Source& source) {
                    return source.kind->row->kind.onTargetDespawn == OnTargetDespawn::Despawn;
                };
                // The new followers: a worklist over the sources by target, to the closure.
                std::multimap<EntityId, std::size_t> byTarget;
                for (std::size_t i = 0; i < sourceCells.size(); ++i) byTarget.emplace(sourceCells[i].target, i);
                std::vector<EntityId> work;
                auto check = [&](const Source& source) {
                    if (!source.spawned || !despawnsWith(source) || newFollowers.contains(source.entity) || !follows(source)) return;
                    newFollowers.insert(source.entity);
                    work.push_back(source.entity);
                };
                for (const Source& source : sourceCells) check(source);
                while (!work.empty()) {
                    const EntityId next = work.back();
                    work.pop_back();
                    for (auto [at, end] = byTarget.equal_range(next); at != end; ++at) check(sourceCells[at->second]);
                }
                std::vector<EntityId> oldFollowers;
                for (const Source& source : sourceCells) {
                    if (!follows(source)) continue;
                    if (!despawnsWith(source)) {
                        detachFollowers.emplace(source.entity, source.kind->row->source);
                    } else if (!source.spawned) {
                        oldFollowers.push_back(source.entity);
                        notice(source.entity, false, *source.kind, source.target, source.windowStart, false);
                    }
                }
                if (oldFollowers.empty()) break;
                std::sort(oldFollowers.begin(), oldFollowers.end());
                oldFollowers.erase(std::unique(oldFollowers.begin(), oldFollowers.end()), oldFollowers.end());
                // An old follower is the identity alive before, so it is alive here: each round destroys at least
                // one entity, and the loop ends.
                for (EntityId id : oldFollowers) GYO_ASSERT(alive(id));
                // Step 2b: the old followers' destroys go into the log, so the walk is taken again.
                if (Result expanded = expand(oldFollowers); !expanded) return expanded;
                net = NetOf(records, view);
            }
        }
        for (const Source& source : sourceCells) {
            if (source.spawned && newFollowers.contains(source.entity)) {
                notice(source.entity, true, *source.kind, source.target, source.windowStart, false);
            }
        }
        // A new follower's identity is never spawned: its spawn and its inserts go (not DroppedMissingEntity).
        if (!newFollowers.empty()) {
            std::erase_if(net.spawns, [&](const NetSpawn& kept) { return newFollowers.contains(kept.record->entity); });
            std::erase_if(net.inserts, [&](const Record* r) { return newFollowers.contains(r->entity); });
        }

        // Step 3: remove, (EntityId, ComponentId) ascending; OnRemove while the cell is still readable.
        for (const auto& [id, component] : net.removes) {
            auto hooked = RunHooks(HookTrigger::OnRemove, id, component, planPos, schedule, stamp);
            if (!hooked) return hooked;
            Kind* kind = kindOf(component);
            std::optional<EntityId> target;
            if (kind != nullptr) target = kind->row->ops.targetOf(*columns_[component], id);
            columns_[component]->Erase(id);
            if (target) detach(*kind, id, *target);
        }

        std::vector<NewCell> added;

        // Step 4: spawn, ascending EntityId. A record that cannot spawn is dropped
        // and recorded (spec F-13), not an error, with the first reason that holds
        // of: its id is in this World's allotter range (SpawnWithId only); two or
        // more emitters spawn the id (all dropped); the id is alive when the walk
        // reaches the record (spawned twice when this sync point spawned it).
        auto reject = [&](const Record& spawn, SpawnRejectReason reason, std::string_view other) {
            RejectedSpawn rejected;
            rejected.entity = spawn.entity;
            rejected.reason = reason;
            rejected.emitter = std::string(spawn.emitter);
            rejected.emitterIsHook = spawn.emitterHook;
            rejected.fromAllotter = !spawn.withId;
            rejected.schedule = std::string(schedule);
            rejected.step = spawn.planPos;
            rejected.appliedAt = planPos;
            rejected.syncEpoch = syncEpoch_;
            rejected.otherEmitter = std::string(other);
            RecordRejectedSpawn(std::move(rejected));
        };
        for (const NetReject& dropped : net.rejects) reject(*dropped.record, dropped.reason, dropped.other);
        for (const NetSpawn& kept : net.spawns) {
            Record& spawn = *kept.record;
            // An id spawned by step 0 and despawned by this phase is listed already.
            if (const auto here = spawnedAt(spawn.entity); here == spawnedHere.end() || here->first != spawn.entity) {
                spawnedHere.insert(here, {spawn.entity, spawn.emitter});
            }
            MakeAlive(spawn.entity);
            for (Detail::BundleValue& part : spawn.bundle) {
                if (std::find(kept.taken.begin(), kept.taken.end(), part.component) != kept.taken.end()) continue;
                if (part.value->PutInto(*columns_[part.component], spawn.entity, stamp)) {
                    added.push_back(NewCell{spawn.entity, part.component});
                }
                if (Kind* kind = kindOf(part.component)) kind->attaches[spawn.entity] = Attach{spawn.planPos, spawn.recSeq, &spawn};
            }
        }

        // Step 5: insert, (EntityId, ComponentId) ascending: the insert each cell keeps.
        droppedMissingEntity_ += net.droppedMissingEntity;
        for (Record* kept : net.inserts) {
            Record& winner = *kept;
            if (Kind* kind = kindOf(winner.id)) {
                const Detail::RelationshipOps& ops = kind->row->ops;
                Detail::ColumnBase& sources = *columns_[winner.id];
                // DI-KS 31: checked before it is written, so an OnRemove of a replaced source reads its old value.
                const EntityId target = ops.targetIn(*winner.value);
                const std::optional<EntityId> existing = ops.targetOf(sources, winner.entity);
                // Put by this phase's spawn: never notified, not yet attached.
                const bool spawned = kind->attaches.contains(winner.entity);
                if (!holds(winner.entity, target)) {
                    // Kernel-follow-target: a target that lived in the window is no record (the user's Q2 A).
                    if (!detachFollowers.contains({winner.entity, winner.id})) {
                        rejectRelationship(*kind, winner, winner.entity, target);
                    } else {
                        notice(winner.entity, spawnOf(winner.entity), *kind, target, winner.windowStart, false);
                    }
                    if (existing && spawned) {
                        sources.Erase(winner.entity);
                        std::erase_if(added, [&](const NewCell& c) {
                            return c.entity == winner.entity && c.component == winner.id;
                        });
                        kind->attaches.erase(winner.entity);
                    } else if (existing) {
                        // A source that held: removed, as Bevy removes a relationship whose target is gone.
                        auto hooked = RunHooks(HookTrigger::OnRemove, winner.entity, winner.id, planPos, schedule, stamp);
                        if (!hooked) return hooked;
                        sources.Erase(winner.entity);
                        detach(*kind, winner.entity, *existing);
                    }
                    continue;
                }
                if (existing && !spawned) {
                    if (*existing == target) {
                        // The same target again: the new value is written (Changed<R>; its other data may differ),
                        // the target's list unchanged (S2).
                        winner.value->PutInto(sources, winner.entity, stamp);
                        continue;
                    }
                    detach(*kind, winner.entity, *existing);
                }
                kind->attaches[winner.entity] = Attach{winner.planPos, winner.recSeq, &winner};
            }
            if (winner.value->PutInto(*columns_[winner.id], winner.entity, stamp)) {
                added.push_back(NewCell{winner.entity, winner.id});
            }
        }

        const auto byCell = [](const NewCell& a, const NewCell& b) {
            return a.entity != b.entity ? a.entity < b.entity : a.component < b.component;
        };

        // Step 5b: relationships (DI-KS 30, 31, 34), after insert and before the initial values, so an
        // initial value from a source never rests on a source that does not hold, and one from a target
        // sees the target cells made here. A spawned source is checked here (its target may be spawned
        // later in step 4; one that does not hold goes without a hook: nothing saw it); an inserted one was
        // checked before it was written, and nothing since changed who is alive. Attached in (planPos,
        // recSeq) order (Q1 (A')); one relationship after another, in table order.
        for (Kind& kind : kinds) {
            const Detail::RelationshipOps& ops = kind.row->ops;
            Detail::ColumnBase& sources = *columns_[kind.row->source];
            Detail::ColumnBase& targets = *columns_[kind.row->target];
            std::vector<std::tuple<std::uint32_t, std::uint32_t, EntityId>> order;
            for (const auto& [source, attach] : kind.attaches) {
                const std::optional<EntityId> target = ops.targetOf(sources, source);
                GYO_ASSERT(target.has_value());
                if (!holds(source, *target)) {
                    if (!detachFollowers.contains({source, kind.row->source})) {
                        rejectRelationship(kind, *attach.record, source, *target);
                    } else {
                        notice(source, spawnOf(source), kind, *target, attach.record->windowStart, false);
                    }
                    sources.Erase(source);
                    std::erase_if(added, [&](const NewCell& c) { return c.entity == source && c.component == kind.row->source; });
                    continue;
                }
                order.emplace_back(attach.planPos, attach.recSeq, source);
            }
            if (!kind.keep) continue;
            std::sort(order.begin(), order.end());
            for (const auto& [pos, seq, source] : order) {
                const EntityId target = *ops.targetOf(sources, source);
                touch(kind, target);
                if (kind.row->kind.sources == SourcesPerTarget::One) {
                    // Q1 (A), as Bevy's one-to-one: the new source replaces the one the target lists.
                    const Detail::TargetCell cell = ops.cellOf(targets, target);
                    if (cell.list != nullptr && !cell.list->empty()) {
                        const EntityId old = (*cell.list)[0];
                        const auto isOld = [&](const NewCell& c) { return c.entity == old && c.component == kind.row->source; };
                        if (std::any_of(added.begin(), added.end(), isOld)) {
                            // A cell this phase added was never notified (B2): it goes without a hook, recorded.
                            const auto attached = kind.attaches.find(old);
                            GYO_ASSERT(attached != kind.attaches.end());  // a cell this phase added is attached here
                            rejectRelationship(kind, *attached->second.record, old, target,
                                               RelationshipRejectReason::Displaced);
                            std::erase_if(added, isOld);
                        } else {
                            // Its OnRemove reads it still listed, the new one not yet.
                            auto hooked = RunHooks(HookTrigger::OnRemove, old, kind.row->source, planPos, schedule, stamp);
                            if (!hooked) return hooked;
                        }
                        sources.Erase(old);
                        detach(kind, old, target);
                    }
                }
                if (AttachSource(*kind.row, source, target, stamp)) added.push_back(NewCell{target, kind.row->target});
            }
            // The net change: a target that lost its last source and got none back loses its cell.
            std::sort(kind.emptied.begin(), kind.emptied.end());
            kind.emptied.erase(std::unique(kind.emptied.begin(), kind.emptied.end()), kind.emptied.end());
            for (EntityId target : kind.emptied) {
                const Detail::TargetCell cell = ops.cellOf(targets, target);
                if (!alive(target) || cell.list == nullptr || !cell.list->empty()) continue;
                auto hooked = RunHooks(HookTrigger::OnRemove, target, kind.row->target, planPos, schedule, stamp);
                if (!hooked) return hooked;
                targets.Erase(target);
            }
            // A target that ends the phase as it began keeps its changed stamp and write number.
            for (const auto& [target, was] : kind.before) {
                const Detail::TargetCell cell = ops.cellOf(targets, target);
                if (cell.list != nullptr && *cell.list == was.list) {
                    *cell.changed = was.changed;
                    *cell.written = was.written;
                }
            }
        }

        // Step 5a: initial values (Registrar::InitialValue). Every cell added by
        // steps 4 and 5 is looked at once, (EntityId, ComponentId) ascending; a
        // cell this step adds is looked at in the next round, so a chain of
        // declarations completes at this sync point. A Target the entity
        // already has is left as it is, so a round adds each cell at most once
        // and the rounds end. Only a change (a restore derives nothing: DI-KS 12).
        if (application.kind == Detail::Application::Kind::Change && !data_->initialValues.empty()) {
            const auto& rules = data_->initialValues;
            std::vector<NewCell> round = added;
            while (!round.empty()) {
                std::sort(round.begin(), round.end(), byCell);
                std::vector<NewCell> next;
                for (const NewCell& cell : round) {
                    auto rule = std::lower_bound(rules.begin(), rules.end(), cell.component,
                                                 [](const Detail::InitialValueRecord& r, ComponentId request) {
                                                     return r.requestId < request;
                                                 });
                    for (; rule != rules.end() && rule->requestId == cell.component; ++rule) {
                        if (rule->put(*columns_[rule->requestId], *columns_[rule->targetId], cell.entity, stamp)) {
                            next.push_back(NewCell{cell.entity, rule->targetId});
                        }
                    }
                }
                added.insert(added.end(), next.begin(), next.end());
                round = std::move(next);
            }
        }

        // Step 6: OnAdd for new cells, (EntityId, ComponentId) ascending; an overwrite is not an add.
        std::sort(added.begin(), added.end(), byCell);
        for (const NewCell& cell : added) {
            auto hooked = RunHooks(HookTrigger::OnAdd, cell.entity, cell.component, planPos, schedule, stamp);
            if (!hooked) return hooked;
        }

        // Step 7: resource operations, (ResourceId, planPos, recSeq) ascending.
        std::vector<Record*> resourceOps;
        for (Record& r : records) {
            if (r.kind == RecordKind::ResourceInsert || r.kind == RecordKind::ResourceRemove) resourceOps.push_back(&r);
        }
        std::sort(resourceOps.begin(), resourceOps.end(), [](const Record* a, const Record* b) {
            return std::make_tuple(a->id, a->planPos, a->recSeq) < std::make_tuple(b->id, b->planPos, b->recSeq);
        });
        for (Record* op : resourceOps) {
            Detail::ResourceBase& slot = *resources_[op->id];
            CheckThread(op->id);
            if (op->kind == RecordKind::ResourceInsert) {
                op->value->PutInto(slot);
                BindThread(op->id);
            } else {
                slot.Reset();
                slot.thread = 0;
            }
            slot.changed = stamp;
        }

        // TargetDespawned<R> (declaration 3.5.3): one notice per (source identity, kind) whose three conditions
        // hold, in (EntityId, relationship table) order, the identity alive before first.
        std::map<std::tuple<EntityId, std::size_t, bool>, EntityId> chosen;
        for (Candidate candidate : candidates) {
            if (!candidate.spawned) {
                // Condition 3: not despawned by its own record.
                if (std::binary_search(despawns.begin(), despawns.end(), candidate.source)) continue;
                // Condition 1: the net result's record, when it has one.
                if (const auto at = recorded.find({candidate.source, candidate.kind}); at != recorded.end()) {
                    if (!at->second.target) continue;
                    candidate.target = *at->second.target;
                    candidate.windowStart = at->second.windowStart;
                }
            }
            // Condition 2 (revision 5): a source the kernel took when its target was destroyed is told if the
            // target was destroyed in this application, whatever the id is when it ends (as Bevy's on_despawn
            // and on_discard, flecs' OnDeleteTarget); one to be attached, if the target lived in the window and
            // is not alive when the application ends (a target spawned again with its id takes the source).
            const bool told = candidate.atDespawn
                                  ? DestroyedSince(candidate.target, phaseStart)
                                  : livedInWindow(candidate.target, candidate.windowStart) && !alive(candidate.target);
            if (!told) continue;
            const auto [at, made] = chosen.try_emplace({candidate.source, candidate.kind, candidate.spawned}, candidate.target);
            GYO_ASSERT(made || at->second == candidate.target);  // one target per key (declaration 10, stop 8)
        }
        for (const auto& [key, target] : chosen) {
            notices.push_back(Notice{std::get<0>(key), kinds[std::get<1>(key)].row->source, target});
        }
        return {};
    };

    // The last step (time-events declaration 4.2): the observers of every
    // trigger record, step 0's first, each phase's in record order, after the
    // resource step and before the sync epoch moves, so they see every change
    // of this sync point. What they record goes to the next window.
    auto deliver = [&]() -> Result {
        // Kernel-follow-target declaration 3.2: what the observers record sees the World from this step on
        // (as in a hook round, whose application starts after the one that ran it).
        applicationStart_ = destroyCount_;
        // Kernel-follow-target declaration 3.5.3: the kernel's TargetDespawned<R> first, then Commands::Trigger.
        for (const Notice& sent : notices) {
            auto observed = RunObservers(ObserverTrigger::TargetDespawned, sent.relationship, &sent.target, sent.source,
                                         planPos, schedule, stamp, false);
            if (!observed) return observed;
        }
        for (const Record* r : triggers) {
            auto observed = DeliverEvent(r->id, r->value->Payload(),
                                         r->hasTarget ? std::optional<EntityId>(r->entity) : std::nullopt, r->options,
                                         planPos, schedule, stamp, false, r->emitter, r->emitterHook);
            if (!observed) return observed;
        }
        return {};
    };

    // S5 (declaration 3.5 point 1): an immediate change, or one round of what
    // the hooks it ran recorded; only those records. This level's window and the
    // schedule's hook queue wait for their sync point (DI-KS 19).
    if (immediate != nullptr) {
        if (Result applied = phase(*immediate); !applied) return applied;
        // Kernel-follow-target declaration 5.2: a restore puts back the whole alive set; what was destroyed
        // before it lived in no window that follows.
        if (application.kind == Detail::Application::Kind::Restore) destroyedAt_.clear();
        return deliver();
    }

    // Step 0: the previous window's hook records first; hooks they trigger record into the next window.
    HookQueue& queue = HookQueueOf(schedule);
    std::vector<Record> hookRecords = std::move(queue.records);
    queue.records.clear();
    queue.recSeq = 0;
    std::vector<Record> windowRecords(std::make_move_iterator(window_.begin() + static_cast<std::ptrdiff_t>(base)),
                                      std::make_move_iterator(window_.end()));
    window_.erase(window_.begin() + static_cast<std::ptrdiff_t>(base), window_.end());
    if (Result step0 = phase(hookRecords); !step0) return step0;
    // Steps 1 to 7.
    if (Result rest = phase(windowRecords); !rest) return rest;
    // The triggers.
    if (Result delivered = deliver(); !delivered) return delivered;
    // Step 8.
    ++syncEpoch_;
    return {};
}

template <class R>
void World::RecordKernelDiagnostics(R record) {
    Detail::DiagnosticsBase* found = Detail::FindDiagnostics(*this, KeyOf<R>());
    if (found == nullptr) {
        auto made = std::make_unique<Detail::DiagnosticsBuffer<R>>();
        found = made.get();
        Detail::AddDiagnostics(*this, KeyOf<R>(), std::move(made));
    }
    const std::uint64_t epoch = record.syncEpoch;
    static_cast<Detail::DiagnosticsBuffer<R>*>(found)->entries.push_back(
        typename Detail::DiagnosticsBuffer<R>::Entry{epoch, std::move(record)});
}

void World::RecordRejectedSpawn(RejectedSpawn rejected) {
    ++rejectedSpawns_;
    RecordKernelDiagnostics(std::move(rejected));
}

void World::RecordRejectedRelationship(RejectedRelationship rejected) {
    ++rejectedRelationships_;
    RecordKernelDiagnostics(std::move(rejected));
}

std::optional<std::string> World::RelationshipProblem() const {
    auto alive = [&](EntityId id) { return std::binary_search(entities_.begin(), entities_.end(), id); };
    for (const Detail::RelationshipRecord& row : data_->relationships) {
        const Detail::ColumnBase& sources = *columns_[row.source];
        const Detail::ColumnBase& targets = *columns_[row.target];
        const std::string& source = data_->components[row.source].name;
        const std::string& target = data_->components[row.target].name;
        std::size_t listed = 0;
        for (std::size_t i = 0; i < targets.Size(); ++i) {
            const EntityId id = targets.KeyAt(i);
            const Detail::SourceList& list = row.ops.listAt(targets, i);
            if (list.empty()) return "entity " + std::to_string(id) + " has an empty " + target;
            if (row.kind.sources == SourcesPerTarget::One && list.size() > 1) {
                return "entity " + std::to_string(id) + "'s " + target + " lists " + std::to_string(list.size()) +
                       " sources, and it takes one";
            }
            std::vector<EntityId> sorted(list.begin(), list.end());
            std::sort(sorted.begin(), sorted.end());
            if (const auto twice = std::adjacent_find(sorted.begin(), sorted.end()); twice != sorted.end()) {
                return "entity " + std::to_string(id) + "'s " + target + " lists " + std::to_string(*twice) + " twice";
            }
            for (const EntityId one : sorted) {
                if (!alive(one) || row.ops.targetOf(sources, one) != id) {
                    return "entity " + std::to_string(id) + "'s " + target + " lists " + std::to_string(one) + ", whose " +
                           source + " does not name it";
                }
            }
            listed += list.size();
        }
        // Every source names a live target other than itself; with the checks above (each listed source names
        // that target, no source twice) the counts being equal means each is listed exactly once.
        for (std::size_t i = 0; i < sources.Size(); ++i) {
            const EntityId id = sources.KeyAt(i);
            const EntityId named = row.ops.targetAt(sources, i);
            if (named == id || !alive(named) || !targets.Contains(named)) {
                return "entity " + std::to_string(id) + "'s " + source + " names " + std::to_string(named) +
                       ", which does not list it in " + target;
            }
        }
        if (listed != sources.Size()) return target + " and " + source + " do not count the same entities";
    }
    return std::nullopt;
}

void World::DiscardDeferred() noexcept {
    window_.clear();
    for (HookQueue& queue : hookQueues_) {
        queue.records.clear();
        queue.recSeq = 0;
    }
    destroyedAt_.clear();
}

bool World::DestroyedSince(EntityId id, std::uint64_t start) const {
    const auto at = destroyedAt_.find(id);
    return at != destroyedAt_.end() && at->second > start;
}

MessageReaderInfo World::ReaderInfoOf(const Detail::MessageCursor& cursor) const {
    if (cursor.mount == Detail::kObserverMount) return MessageReaderInfo{data_->observers[cursor.system].name, {}, {}, true};
    const Detail::SystemRecord& system = data_->systems[cursor.system];
    const Mount& mount = system.options.mounts[cursor.mount];
    MessageReaderInfo info{system.options.name, mount.schedule, {}};
    if (cursor.slot == 0) return info;
    // The Executor's evaluation order: the mount's conditions, then each set's (E.4).
    std::uint32_t slot = 0;
    for (const ConditionRef& condition : mount.conditions) {
        if (++slot == cursor.slot) info.condition = condition.Name();
    }
    for (const SetTarget& setTarget : mount.sets) {
        for (const Detail::SetRecord& set : data_->sets) {
            if (set.options.name != setTarget.Name() || set.options.schedule != mount.schedule) continue;
            for (const ConditionRef& condition : set.conditions) {
                if (++slot == cursor.slot) info.condition = condition.Name();
            }
        }
    }
    return info;
}

std::optional<std::string> World::StructureProblem() const {
    for (std::size_t i = 1; i < entities_.size(); ++i) {
        if (entities_[i - 1] >= entities_[i]) return std::string("the entity list is not strictly ascending");
    }
    for (std::size_t c = 0; c < columns_.size(); ++c) {
        const Detail::ColumnBase& column = *columns_[c];
        if (!column.StrictlyAscending()) {
            return "column '" + data_->components[c].name + "' is not strictly ascending";
        }
        for (std::size_t i = 0; i < column.Size(); ++i) {
            if (!std::binary_search(entities_.begin(), entities_.end(), column.KeyAt(i))) {
                return "column '" + data_->components[c].name + "' has entity " + std::to_string(column.KeyAt(i)) +
                       ", which is not alive";
            }
        }
    }
    // DI-KS 30 (declaration v8-arch-gyo2-kernel-relationship 10.2 item 8).
    return RelationshipProblem();
}

// ---- Boundary comparison (spec A.6 layer 2)

namespace {

void Take(Detail::Snapshot& snapshot, std::span<const std::byte> bytes) {
    snapshot.bytes.assign(bytes.begin(), bytes.end());
    snapshot.valid = true;
    snapshot.apiWritten = false;
}

bool Differs(const Detail::Snapshot& snapshot, std::span<const std::byte> bytes) {
    return !std::equal(snapshot.bytes.begin(), snapshot.bytes.end(), bytes.begin(), bytes.end());
}

} // namespace

void World::TakeSnapshots() {
    columnSnapshots_.resize(columns_.size());
    resourceSnapshots_.resize(resources_.size());
    messageSnapshots_.resize(messages_.size());
    for (std::size_t c = 0; c < columns_.size(); ++c) {
        if (!excluded_[c]) Take(columnSnapshots_[c], columns_[c]->StorageBytes());
    }
    for (std::size_t r = 0; r < resources_.size(); ++r) Take(resourceSnapshots_[r], resources_[r]->StorageBytes());
    for (std::size_t e = 0; e < messages_.size(); ++e) Take(messageSnapshots_[e], messages_[e]->StorageBytes());
}

void World::TrimMessages() {
    for (std::size_t e = 0; e < messages_.size(); ++e) {
        Detail::MessageBufferBase& buffer = *messages_[e];
        // Nobody holds a record no reader has run for: all are trimmed then.
        std::uint64_t upTo = buffer.nextSeq - 1;
        for (const Detail::MessageCursor& cursor : cursors_) {
            if (cursor.message == e && cursor.read < upTo) upTo = cursor.read;
        }
        if (!buffer.TrimThrough(upTo) || !verification_) continue;
        messageSnapshots_.resize(messages_.size());
        Take(messageSnapshots_[e], buffer.StorageBytes());
    }
}

void World::DropSnapshots() noexcept {
    columnSnapshots_.clear();
    resourceSnapshots_.clear();
    messageSnapshots_.clear();
}

std::vector<std::string> World::CompareBefore() {
    std::vector<std::string> changed;
    columnSnapshots_.resize(columns_.size());
    resourceSnapshots_.resize(resources_.size());
    messageSnapshots_.resize(messages_.size());
    auto check = [&changed](Snapshot& snapshot, std::span<const std::byte> bytes, const std::string& name) {
        if (snapshot.valid && !snapshot.apiWritten && Differs(snapshot, bytes)) changed.push_back(name);
        Take(snapshot, bytes);
    };
    for (std::size_t c = 0; c < columns_.size(); ++c) {
        if (!excluded_[c]) check(columnSnapshots_[c], columns_[c]->StorageBytes(), "component " + data_->components[c].name);
    }
    for (std::size_t r = 0; r < resources_.size(); ++r) {
        check(resourceSnapshots_[r], resources_[r]->StorageBytes(), "resource " + data_->resources[r].name);
    }
    for (std::size_t e = 0; e < messages_.size(); ++e) {
        check(messageSnapshots_[e], messages_[e]->StorageBytes(), "message " + data_->messages[e].name);
    }
    return changed;
}

std::vector<std::string> World::CompareAfter(const Detail::AccessDesc& access) {
    std::vector<std::string> changed;
    auto declaredWrite = [&](Detail::EntryKind kind, std::uint32_t id) {
        // ExclusiveWorld declares every component and resource value (DI-KS 1); events are not in it.
        if (access.wholeWorld && kind != Detail::EntryKind::Message) return true;
        for (const Detail::AccessEntry& entry : access.entries) {
            if (entry.kind == kind && entry.id == id && (entry.modes & Detail::kModeWrite) != 0) return true;
        }
        return false;
    };
    auto check = [&](Snapshot& snapshot, std::span<const std::byte> bytes, Detail::EntryKind kind, std::uint32_t id,
                     const std::string& name) {
        if (!declaredWrite(kind, id) && snapshot.valid && Differs(snapshot, bytes)) changed.push_back(name);
        Take(snapshot, bytes);
    };
    for (std::size_t c = 0; c < columns_.size(); ++c) {
        if (!excluded_[c]) {
            check(columnSnapshots_[c], columns_[c]->StorageBytes(), Detail::EntryKind::Component,
                  static_cast<std::uint32_t>(c), "component " + data_->components[c].name);
        }
    }
    for (std::size_t r = 0; r < resources_.size(); ++r) {
        check(resourceSnapshots_[r], resources_[r]->StorageBytes(), Detail::EntryKind::Resource,
              static_cast<std::uint32_t>(r), "resource " + data_->resources[r].name);
    }
    for (std::size_t e = 0; e < messages_.size(); ++e) {
        check(messageSnapshots_[e], messages_[e]->StorageBytes(), Detail::EntryKind::Message, static_cast<std::uint32_t>(e),
              "message " + data_->messages[e].name);
    }
    return changed;
}

// ---- Summary (spec D-9)

namespace {

void SummaryText(Hasher& h, std::string_view text) {
    h.U64(text.size());
    h.Bytes(std::as_bytes(std::span<const char>(text.data(), text.size())));
}

// 2: message records with their seq, each type's next write sequence number,
// and the message cursors (v8-arch-gyo2-time-events step 3).
// 3: each value through its type's hash function (Hash.hpp), no longer its
// object bytes (v8-arch-gyo2-authority-rollback step 1, declaration section 3).
// 4: no write sequence number or record seq (counts of the history: one more
// record written once changed every later summary) and no cursor table (whether
// a reader has run and where it read to are state, left out knowingly: the keys
// follow the registration order; kernel RC 25); v8-arch-gyo2-kernel-summary-messages,
// the user's (b).
// 5: a type that declares kInSummary = false leaves nothing (no cell count, key,
// present flag or record count; version 4 hashed those for a type with an empty
// HashValue), and the column, resource and buffer counts are of the types in the
// summary; KernelSettings is left out by the same declaration
// (v8-arch-gyo2-summary-exclude).
constexpr std::uint32_t kSummaryVersion = 5;

} // namespace

// Format "gyo.kernel.world-summary" version 5, every number as 8 bytes
// little-endian (Hasher::U64): the format string (length, bytes) and version;
// the alive entities (count, each id); the columns in the summary (count, then
// in ComponentId order the cell count, then each key and the value through
// HashValue); the resources in the summary (count, then in ResourceId order the
// present flag, then the value through HashValue when present); the message
// buffers in the summary (count, then in MessageTypeId order the record count,
// then each record's payload through HashValue, in write order). A type is in
// the summary unless it declares kInSummary = false. No stamp, tick, Plan
// position, message sequence number or cursor is hashed.
// A type in the summary with no HashValue that has a value in the World (a
// cell, a present resource, a message record) makes the call an Err naming
// every such type; with no value it is not hashed and not reported
// (declaration 3.3).
Engine::Base::Result<Fingerprint, KernelError> World::Summary() const {
    GYO_ASSERT(state_ == WorldState::Ready || state_ == WorldState::Interrupted);
    Sync();
    std::vector<std::size_t> columns;
    std::vector<std::size_t> resources;
    std::vector<std::size_t> messages;
    for (std::size_t c = 0; c < columns_.size(); ++c)
        if (data_->components[c].inSummary) columns.push_back(c);
    for (std::size_t r = 0; r < resources_.size(); ++r)
        if (data_->resources[r].inSummary) resources.push_back(r);
    for (std::size_t m = 0; m < messages_.size(); ++m)
        if (data_->messages[m].inSummary) messages.push_back(m);
    std::vector<std::string> missing;
    for (std::size_t c : columns)
        if (columns_[c]->Size() > 0 && !columns_[c]->HasHash()) missing.push_back("component " + data_->components[c].name);
    for (std::size_t r : resources) {
        CheckThread(static_cast<ResourceId>(r));
        if (resources_[r]->Present() && !resources_[r]->HasHash()) missing.push_back("resource " + data_->resources[r].name);
    }
    for (std::size_t m : messages)
        if (messages_[m]->Size() > 0 && !messages_[m]->HasHash()) missing.push_back("message " + data_->messages[m].name);
    if (!missing.empty()) {
        std::string names;
        for (const std::string& name : missing) names += (names.empty() ? "" : ", ") + name;
        KernelError error(KernelErrorCode::HashMissing,
                          "World::Summary: a type with a value in the World has no HashValue", names);
        error.world = name_;
        return Engine::Base::Err(std::move(error));
    }
    Hasher h;
    SummaryText(h, "gyo.kernel.world-summary");
    h.U64(kSummaryVersion);
    h.U64(entities_.size());
    for (EntityId id : entities_) h.U64(id);
    h.U64(columns.size());
    for (std::size_t c : columns) {
        const Detail::ColumnBase& column = *columns_[c];
        h.U64(column.Size());
        for (std::size_t i = 0; i < column.Size(); ++i) {
            h.U64(column.KeyAt(i));
            column.HashAt(h, i);
        }
    }
    h.U64(resources.size());
    for (std::size_t r : resources) {
        const bool present = resources_[r]->Present();
        h.U64(present ? 1U : 0U);
        if (present) resources_[r]->Hash(h);
    }
    h.U64(messages.size());
    for (std::size_t m : messages) {
        const Detail::MessageBufferBase& buffer = *messages_[m];
        h.U64(buffer.Size());
        for (std::size_t i = 0; i < buffer.Size(); ++i) buffer.HashAt(h, i);
    }
    return Fingerprint{kSummaryVersion, Engine::Base::Sha256(h.Data())};
}

} // namespace GYO::Kernel
