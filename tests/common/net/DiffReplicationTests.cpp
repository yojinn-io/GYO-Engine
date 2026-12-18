// Changes inside one replicated component (net-sync-diff declaration, section 6.1): a server writes a Diffable
// component Trail through Net::ApplyDiff (and now and then directly), a client follows it over a MemoryLink that loses,
// duplicates and reorders. Each client frame, every Trail the client World has must be the server's Trail at the tick
// the client last wrote it (DI-1; the server keeps its Trails by tick for this). Synthetic data only.
#include <doctest/doctest.h>

#include <algorithm>
#include <any>
#include <bit>
#include <cmath>
#include <cstdint>
#include <map>
#include <tuple>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "GameTestSupport.hpp"
#include "NetTestSupport.hpp"
#include "OrderName.hpp"
#include "engine/base/Fnv1a.hpp"
#include "engine/net/Diff.hpp"
#include "engine/net/MemoryLink.hpp"
#include "engine/rollback/Inbox.hpp"
#include "engine/rollback/Registrations.hpp"
#include "engine/rollback/StateRollbackStrategy.hpp"

using GYO::Test::OrderName;
namespace N = GYO::Engine::Net;
namespace R = GYO::Engine::Rollback;
using namespace GYO::Test::Net;

namespace {

// ---- The test type: a list of numbers with four operations (append, take from the front, write in place, empty).

struct Trail {
    std::vector<std::int32_t> items;
    struct Diff {
        enum class Op : std::uint8_t { Push, PopFront, Set, Clear };
        Op op = Op::Push;
        std::int32_t a = 0;
        std::int32_t b = 0;
    };
    static bool ApplyDiff(Trail& trail, const Diff& diff);
    static constexpr std::uint16_t kHistoryLength = 8;
    friend bool operator==(const Trail&, const Trail&) = default;
};
inline void HashValue(K::Hasher& h, const Trail& v) {
    HashValue(h, static_cast<std::uint64_t>(v.items.size()));
    for (const std::int32_t item : v.items) HashValue(h, item);
}

// Another replicated component, put on and taken off (T19).
struct Mark {
    std::int32_t value = 0;
};
inline void HashValue(K::Hasher& h, const Mark& v) { HashValue(h, v.value); }

// The client's ApplyDiff refuses this many Set operations (T20: a client that cannot apply what the server sends).
int& ClientRefusals() {
    static int refusals = 0;
    return refusals;
}
// Whether the clients' frames are running (Trails::ClientFrame): the server's ApplyDiff never refuses.
bool& AtClient() {
    static bool at = false;
    return at;
}

bool Trail::ApplyDiff(Trail& trail, const Diff& diff) {
    if (AtClient() && diff.op == Diff::Op::Set && ClientRefusals() > 0) {
        --ClientRefusals();
        return false;
    }
    switch (diff.op) {
    case Diff::Op::Push:
        trail.items.push_back(diff.a);
        return true;
    case Diff::Op::PopFront:
        if (diff.a < 0 || static_cast<std::size_t>(diff.a) > trail.items.size()) return false;
        trail.items.erase(trail.items.begin(), trail.items.begin() + diff.a);
        return true;
    case Diff::Op::Set:
        if (diff.a < 0 || static_cast<std::size_t>(diff.a) >= trail.items.size()) return false;
        trail.items[static_cast<std::size_t>(diff.a)] = diff.b;
        return true;
    case Diff::Op::Clear:
        trail.items.clear();
        return true;
    }
    return false;
}

// The codecs the net Module makes from Trail's fields (net-sync-diff-eb declaration 3.1): what ReplicateDiff uses,
// and what Replicate<Trail> is given here.
N::Codec<Trail> TrailCodec() { return N::FieldCodec<Trail>(); }
N::Codec<Trail::Diff> TrailDiffCodec() { return N::FieldCodec<Trail::Diff>(); }

// ---- The server's script, by tick

struct Script {
    // The server writes from tick 1 through lastTick, then stops (the client catches up).
    std::uint64_t lastTick = 150;
    // Ticks with a direct write (no ApplyDiff) in a System before the one that records (T5; with T6 the recording
    // System writes through ApplyDiff in the same tick).
    std::set<std::uint64_t> direct;
    // Ticks the recording System writes nothing (T5: only the direct write between two sends).
    std::set<std::uint64_t> quiet;
    // Ticks the recording System pushes this many items onto each Trail instead (the window's edge).
    std::map<std::uint64_t, int> burst;
    // Ticks with a direct write followed by an operation ApplyDiff refuses (T21).
    std::set<std::uint64_t> refusedAfterDirect;
    // T22 (v8-arch-gyo2-diff-write-detection): ticks the recording System writes a Trail without ApplyDiff in the
    // same call as ApplyDiff, by SameCall form.
    std::map<std::uint64_t, int> sameCall;
    // T22e: the tick the first Trail is taken off and put back at one sync point, its Remove observer recording
    // through ApplyDiff and its Add observer writing directly.
    std::uint64_t swapWithObserversAt = 0;
    // T19: the first Trail is taken off and put back in one tick; taken off at one tick and put back at the next.
    std::set<std::uint64_t> removeAndAdd;
    std::set<std::uint64_t> removeOnly;
    std::set<std::uint64_t> addOnly;
    // T19: every Trail gets a Mark (a structure change that carries the Trail whole) and loses it; the last Trail ends.
    std::uint64_t markAt = 0;
    std::uint64_t unmarkAt = 0;
    std::uint64_t despawnLastAt = 0;
    // T9: the first Trail (or the Placed one) is hidden from every Peer in [hideFrom, hideTo).
    std::uint64_t hideFrom = 0;
    std::uint64_t hideTo = 0;
    bool hidePlaced = false;
};
Script& Scripted() {
    static Script script;
    return script;
}

// The server's Trails by tick (filled by RecordTrails), and the ticks' entities, for DI-1.
std::map<std::uint64_t, std::map<K::EntityId, Trail>>& ServerTrails() {
    static std::map<std::uint64_t, std::map<K::EntityId, Trail>> trails;
    return trails;
}

// A Trail both ends put in (net Placed): outside the clients' id ranges.
constexpr K::EntityId kPlacedTrail = 900'101;

bool Writing(const W::Tick& tick) { return tick.value >= 1 && tick.value <= Scripted().lastTick; }

// T22: the ways the recording System writes a Trail without ApplyDiff in the same call.
enum SameCall : int {
    AfterEntry = 1,          // T22a: ApplyDiff, then a direct write
    BetweenEntries = 2,      // T22b: ApplyDiff, a direct write, ApplyDiff
    RefBetweenEntries = 3,   // T22c: ApplyDiff, a reference taken, ApplyDiff, a write through the reference
    RefBeforeEntry = 4,      // T22d: a reference taken, ApplyDiff, a write through the reference
    MutableReadAfterEntry = 6,  // T22f: ApplyDiff, then a read through the non-const -> (taking it for writing)
};

// T22e: set by the server's ReshapeTrails for the sync point its commands are applied at, so the observers act at
// the server only (an observer has no run condition).
struct ObserverSwap {
    bool remove = false;
    bool add = false;
};
ObserverSwap& Swap() {
    static ObserverSwap swap;
    return swap;
}

K::SystemResult SpawnTrails(K::Res<W::Tick> tick, K::Spawn<K::Bundle<Trail>> spawn) {
    if (tick->value != 1) return {};
    for (int i = 0; i < 3; ++i) {
        if (auto id = spawn.New(Trail{}); !id) return GYO::Engine::Base::Err(std::move(id).error());
    }
    return {};
}

K::SystemResult DirectWrites(K::Res<W::Tick> tick, K::Query<K::Write<Trail>> trails) {
    const Script& script = Scripted();
    const bool direct = script.direct.count(tick->value) != 0 || script.refusedAfterDirect.count(tick->value) != 0;
    if (!Writing(*tick) || !direct) return {};
    trails.ForEach([&](K::EntityId, K::Mut<Trail> trail) { trail->items = {static_cast<std::int32_t>(tick->value), 7, 7}; });
    return {};
}

K::SystemResult WriteTrails(K::Res<W::Tick> tick, K::Query<K::Write<Trail>> trails, K::Query<K::Write<N::DiffHistory<Trail>>> histories) {
    const Script& script = Scripted();
    const std::uint64_t t = tick->value;
    if (!Writing(*tick) || script.quiet.count(t) != 0) return {};
    if (const auto burst = script.burst.find(t); burst != script.burst.end()) {
        for (const K::EntityId id : trails.Entities()) {
            for (int i = 0; i < burst->second; ++i) {
                (void)N::ApplyDiff(trails.GetMut<Trail>(id), histories.GetMut<N::DiffHistory<Trail>>(id),
                                   Trail::Diff{Trail::Diff::Op::Push, static_cast<std::int32_t>(t * 100) + i});
            }
        }
        return {};
    }
    std::int32_t index = 0;
    for (const K::EntityId id : trails.Entities()) {
        auto apply = [&](const Trail::Diff diff) { return N::ApplyDiff(trails.GetMut<Trail>(id), histories.GetMut<N::DiffHistory<Trail>>(id), diff); };
        if (script.refusedAfterDirect.count(t) != 0) {
            CHECK_FALSE(apply(Trail::Diff{Trail::Diff::Op::PopFront, 100}));
            continue;
        }
        if (const auto same = script.sameCall.find(t); same != script.sameCall.end()) {
            const Trail::Diff push{Trail::Diff::Op::Push, static_cast<std::int32_t>(t * 10) + index};
            switch (same->second) {
            case AfterEntry:
                (void)apply(push);
                trails.GetMut<Trail>(id)->items.push_back(-555);
                break;
            case BetweenEntries:
                (void)apply(push);
                trails.GetMut<Trail>(id)->items.push_back(-555);
                (void)apply(Trail::Diff{Trail::Diff::Op::Push, 4242});
                break;
            case RefBetweenEntries: {
                (void)apply(push);
                Trail& held = *trails.GetMut<Trail>(id);
                (void)apply(Trail::Diff{Trail::Diff::Op::Push, 4242});
                held.items.push_back(-555);
                break;
            }
            case RefBeforeEntry: {
                Trail& held = *trails.GetMut<Trail>(id);
                (void)apply(push);
                held.items.push_back(-555);
                break;
            }
            case MutableReadAfterEntry: {
                (void)apply(push);
                K::Mut<Trail> trail = trails.GetMut<Trail>(id);
                CHECK(!trail->items.empty());  // a read, through the non-const ->
                break;
            }
            default: FAIL("unknown SameCall form " << same->second);
            }
            ++index;
            continue;
        }
        (void)apply(Trail::Diff{Trail::Diff::Op::Push, static_cast<std::int32_t>(t * 10) + index});
        if (t % 10 == 0) (void)apply(Trail::Diff{Trail::Diff::Op::PopFront, 2});
        if (t % 7 == 0) (void)apply(Trail::Diff{Trail::Diff::Op::Set, 0, -static_cast<std::int32_t>(t)});
        if (t % 45 == 0) (void)apply(Trail::Diff{Trail::Diff::Op::Clear});
        ++index;
    }
    return {};
}

K::SystemResult ReshapeTrails(K::Res<W::Tick> tick, K::Query<K::Read<Trail>> trails,
                              K::CommandsFor<K::Inserts<Trail, Mark>, K::Removes<Trail, Mark>> commands, K::Despawn despawn) {
    const Script& script = Scripted();
    const std::uint64_t t = tick->value;
    const auto ids = trails.Entities();
    if (ids.empty()) return {};
    const K::EntityId first = ids.front();
    for (const K::EntityId id : ids) {
        if (t == script.markAt) commands.Insert(id, Mark{static_cast<std::int32_t>(t)});
        if (t == script.unmarkAt) commands.Remove<Mark>(id);
    }
    if (t == script.despawnLastAt) despawn.Entity(ids.back());
    if (script.removeAndAdd.count(t) != 0) {
        commands.Remove<Trail>(first);
        commands.Insert(first, Trail{{static_cast<std::int32_t>(t), 19}});
    }
    if (script.removeOnly.count(t) != 0) commands.Remove<Trail>(first);
    if (t == script.swapWithObserversAt) {
        Swap() = ObserverSwap{true, true};
        commands.Remove<Trail>(first);
        commands.Insert(first, Trail{{static_cast<std::int32_t>(t), 22}});
    }
    return {};
}

// T22e: the Trail about to go records one operation through ApplyDiff; the one put back is then written directly.
K::SystemResult RecordOnRemove(K::On<K::Remove<Trail>> on, K::Query<K::Write<Trail>> trails,
                               K::Query<K::Write<N::DiffHistory<Trail>>> histories) {
    if (!Swap().remove) return {};
    Swap().remove = false;
    const K::EntityId id = *on.Target();
    (void)N::ApplyDiff(trails.GetMut<Trail>(id), histories.GetMut<N::DiffHistory<Trail>>(id), Trail::Diff{Trail::Diff::Op::Push, 2201});
    return {};
}
K::SystemResult WriteOnAdd(K::On<K::Add<Trail>> on, K::Query<K::Write<Trail>> trails) {
    if (!Swap().add) return {};
    Swap().add = false;
    trails.GetMut<Trail>(*on.Target())->items.push_back(-2202);
    return {};
}
// The Trail taken off at removeOnly goes back on at addOnly (the entity no longer matches a Trail query).
K::SystemResult PutTrailBack(K::Res<W::Tick> tick, K::Query<K::Read<N::DiffHistory<Trail>>, K::Without<Trail>> bare,
                             K::CommandsFor<K::Inserts<Trail>, K::Removes<>> commands) {
    if (Scripted().addOnly.count(tick->value) == 0) return {};
    for (const K::EntityId id : bare.Entities()) commands.Insert(id, Trail{{static_cast<std::int32_t>(tick->value), 23}});
    return {};
}

// T9: the server's Peers see every Trail but the first one in [hideFrom, hideTo).
K::SystemResult HideFirstTrail(K::ExclusiveWorld<> world) {
    const Script& script = Scripted();
    if (script.hideTo == 0) return {};
    const std::uint64_t t = world.Read<W::Tick>([](const W::Tick& tick) { return tick.value; })->value_or(0);
    const bool hide = t >= script.hideFrom && t < script.hideTo;
    std::vector<K::EntityId> trails;
    world.ReadColumn<Trail>([&](K::EntityId id, K::ChangeStamp, K::ChangeStamp, const Trail&) { trails.push_back(id); });
    for (const K::EntityId peer : world.Entities()) {
        auto isPeer = world.Read<N::Peer>(peer, [](const N::Peer&) { return true; });
        if (!isPeer || !isPeer->has_value()) continue;
        N::PeerVisibility visibility;
        visibility.everything = !hide;
        if (hide) {
            for (std::size_t i = 0; i < trails.size(); ++i) {
                const bool hidden = script.hidePlaced ? trails[i] == kPlacedTrail : i == 0;
                if (!hidden) visibility.Show(trails[i]);
            }
        }
        if (auto inserted = world.Insert(peer, std::move(visibility)); !inserted) return GYO::Engine::Base::Err(std::move(inserted).error());
    }
    return {};
}

// The client's FixedUpdate steps, re-run ones (a rollback's) included.
std::uint64_t& ClientSteps() {
    static std::uint64_t steps = 0;
    return steps;
}
K::SystemResult CountClientSteps(K::Res<W::Tick>) {
    ++ClientSteps();
    return {};
}

K::SystemResult RecordTrails(K::Res<W::Tick> tick, K::Query<K::Read<Trail>> trails) {
    auto& at = ServerTrails()[tick->value];
    at.clear();
    trails.ForEach([&](K::EntityId id, const Trail& trail) { at[id] = trail; });
    return {};
}

K::SystemOptions FixedAt(std::string name, std::vector<K::OrderTarget> after, const bool onServer = true) {
    K::SystemOptions options;
    options.name = std::move(name);
    K::Mount mount;
    mount.schedule = "FixedUpdate";
    mount.stage = "Update";
    mount.after = std::move(after);
    if (onServer) mount.conditions.push_back(N::OnServer());
    options.mounts.push_back(std::move(mount));
    return options;
}

enum class Replicated { Diff, Whole };

struct Options {
    Replicated replicated = Replicated::Diff;
    // K3: the client rolls back (Trail is the authority's, so it goes to the inbox).
    bool rollsBack = false;
    // The server's value bytes per tick and Peer (0: no limit).
    std::uint32_t valueBudget = 0;
    // T9: a Placed Trail at both ends, with this rule when hidden.
    std::optional<N::HiddenRule> placed = std::nullopt;
};

// The server's end of the memory link, counting the bytes it sends (T15).
class CountingLink final : public N::Link {
public:
    CountingLink(std::shared_ptr<N::Link> inner, std::shared_ptr<std::uint64_t> bytes, std::shared_ptr<std::vector<std::uint64_t>> pieces)
        : inner_(std::move(inner)), bytes_(std::move(bytes)), pieces_(std::move(pieces)) {}
    N::NetResult<void> Send(const N::Endpoint to, const std::span<const std::byte> datagram) override {
        *bytes_ += datagram.size();
        // The pieces sent on each channel (NT-12 (5)).
        if (const auto summary = N::Connection::Inspect(datagram)) {
            if (pieces_->size() < summary->piecesPerChannel.size()) pieces_->resize(summary->piecesPerChannel.size());
            for (std::size_t c = 0; c < summary->piecesPerChannel.size(); ++c) (*pieces_)[c] += summary->piecesPerChannel[c];
        }
        return inner_->Send(to, datagram);
    }
    N::NetResult<std::optional<N::ReceivedDatagram>> Receive(const std::span<std::byte> buffer) override { return inner_->Receive(buffer); }

private:
    std::shared_ptr<N::Link> inner_;
    std::shared_ptr<std::uint64_t> bytes_;
    std::shared_ptr<std::vector<std::uint64_t>> pieces_;
};

void RegisterTrails(O::WorldSetup& s, const Options options) {
    auto& r = s.Registrar();
    if (options.rollsBack) {
        GYO::Engine::Authority::AuthorityEntry authority(s);
        authority.Component<Trail>("Trail");
    } else {
        r.Component<Trail>({.name = "Trail"});
    }
    r.Component<Mark>({.name = "Mark"});
    N::NetEntry net(s);
    net.Replicate<Mark>("Mark", {[](N::NetWriter& w, const Mark& v) { w.Value(v.value); }, [](N::NetReader& r, Mark& v) { return r.Value(v.value); }, 1});
    if (options.replicated == Replicated::Diff) {
        net.ReplicateDiff<Trail>("Trail");
    } else {
        net.Replicate<Trail>("Trail", TrailCodec());
        N::RegisterDiffHistory<Trail>(r, "Trail");
    }
    net.ValueBytesPerTick(options.valueBudget);
    if (options.rollsBack) R::RollbackEntry(s).StepSchedule();
    r.AddSystem<&SpawnTrails>(FixedAt("SpawnTrails", {}));
    r.AddSystem<&DirectWrites>(FixedAt("DirectWrites", {OrderName<"SpawnTrails">{}}));
    r.AddSystem<&WriteTrails>(FixedAt("WriteTrails", {OrderName<"DirectWrites">{}}));
    r.AddSystem<&ReshapeTrails>(FixedAt("ReshapeTrails", {OrderName<"WriteTrails">{}}));
    r.AddSystem<&PutTrailBack>(FixedAt("PutTrailBack", {OrderName<"ReshapeTrails">{}}));
    r.AddSystem<&HideFirstTrail>(FixedAt("HideFirstTrail", {OrderName<"PutTrailBack">{}}));
    r.Observer<K::Remove<Trail>, &RecordOnRemove>({.name = "RecordOnRemove"});
    r.Observer<K::Add<Trail>, &WriteOnAdd>({.name = "WriteOnAdd"});
    K::SystemOptions count;
    count.name = "CountClientSteps";
    K::Mount counted;
    counted.schedule = "FixedUpdate";
    counted.stage = "Update";
    counted.conditions.push_back(N::OnClient());
    count.mounts.push_back(std::move(counted));
    r.AddSystem<&CountClientSteps>(std::move(count));
    // After the sync point that applies ReshapeTrails' commands: the stage after Update.
    K::SystemOptions record;
    record.name = "RecordTrails";
    K::Mount mount;
    mount.schedule = "FixedUpdate";
    mount.stage = "PostUpdate";
    mount.conditions.push_back(N::OnServer());
    record.mounts.push_back(std::move(mount));
    r.AddSystem<&RecordTrails>(std::move(record));
    s.Prepare([options](K::World& world) -> GYO::Engine::Base::Result<void, O::OrchestrationError> {
        world.SetResource(W::TimeSampling{15'625'000, W::SamplingMode::ManualDelta});
        if (options.placed) {
            world.Insert(kPlacedTrail, N::Placed{});
            world.Insert(kPlacedTrail, Trail{});
            world.Insert(kPlacedTrail, N::WhenHidden{*options.placed});
        }
        return {};
    });
}

// The server's end of several memory links: client i is reached at Endpoint{100 + i}; one link is reached directly.
class HubLink final : public N::Link {
public:
    explicit HubLink(std::vector<N::MemoryLink> ends) : ends_(std::move(ends)) {}
    N::NetResult<void> Send(const N::Endpoint to, const std::span<const std::byte> datagram) override {
        if (ends_.size() == 1) return ends_[0].Send(to, datagram);
        const std::size_t index = static_cast<std::size_t>(to.value - 100);
        if (to.value < 100 || index >= ends_.size()) {
            return GYO::Engine::Base::Err(N::NetFailure::Make(N::NetFailureCode::LinkFailed, "no such client"));
        }
        return ends_[index].Send(ends_[index].Remote(), datagram);
    }
    N::NetResult<std::optional<N::ReceivedDatagram>> Receive(const std::span<std::byte> buffer) override {
        if (ends_.size() == 1) return ends_[0].Receive(buffer);
        for (std::size_t i = 0; i < ends_.size(); ++i) {
            auto received = ends_[i].Receive(buffer);
            if (!received) return received;
            if (received->has_value()) return std::optional<N::ReceivedDatagram>{N::ReceivedDatagram{(*received)->size, N::Endpoint{100 + i}}};
        }
        return std::optional<N::ReceivedDatagram>{};
    }

private:
    std::vector<N::MemoryLink> ends_;
};

// DI-1's tally over a run.
struct Tally {
    std::uint64_t checks = 0;
    std::uint64_t failures = 0;
    std::string firstFailure;
    void Fail(const std::string& what) {
        ++failures;
        if (firstFailure.empty()) firstFailure = what;
    }
};

std::string Text(const Trail& t) {
    std::string out = "[";
    for (const std::int32_t i : t.items) out += std::to_string(i) + " ";
    return out + "]";
}

std::uint16_t TrailWire(K::World& world) {
    const auto& registry = *world.Resource<N::NetWorldLink>()->registry;
    for (const auto& entry : registry.components) {
        if (entry->key == K::KeyOf<Trail>()) return entry->wire;
    }
    return 0;
}

// DI-1: every Trail a client World has is the server's at the tick the client last wrote it.
void CheckWritten(K::World& world, Tally& tally) {
    const N::NetReplicaState& replica = *world.Resource<N::NetReplicaState>();
    const std::uint16_t wire = TrailWire(world);
    for (const K::EntityId id : world.Entities()) {
        const Trail* trail = world.Get<Trail>(id);
        if (trail == nullptr) continue;
        const auto written = replica.written.find({id, wire});
        if (written == replica.written.end()) continue;
        ++tally.checks;
        const auto at = ServerTrails().find(written->second);
        if (at == ServerTrails().end() || at->second.count(id) == 0) {
            tally.Fail("no server Trail of " + std::to_string(id) + " at tick " + std::to_string(written->second));
            continue;
        }
        if (!(at->second.at(id) == *trail)) {
            tally.Fail("Trail of " + std::to_string(id) + " differs at tick " + std::to_string(written->second) + ": server " +
                       Text(at->second.at(id)) + " client " + Text(*trail));
        }
    }
}

// K3 (DI-1 for the inbox): every (tick, value) the inbox took is the server's Trail at that tick. The inbox gives the last
// value at or before a tick, so a tick where it differs from the tick before is one it took a value at (the server
// writes every Trail every tick, so two ticks' values differ); a tick it took nothing at (lost, sent again later) is
// not checked.
void CheckInbox(K::World& world, Tally& tally) {
    const auto* inbox = world.Resource<R::RollbackInbox>();
    if (inbox == nullptr || inbox->Values<Trail>() == nullptr) return;
    const auto& column = *inbox->Values<Trail>();
    for (const auto& [tick, trails] : ServerTrails()) {
        for (const auto& [id, trail] : trails) {
            const auto value = column.At(id, tick);
            if (!value || !value->has_value()) continue;
            const auto before = column.At(id, tick - 1);
            if (before && *before == *value) continue;
            ++tally.checks;
            if (!(**value == trail)) {
                tally.Fail("inbox Trail of " + std::to_string(id) + " differs at tick " + std::to_string(tick) + ": server " + Text(trail) +
                           " inbox " + Text(**value));
            }
        }
    }
}

struct Trails {
    std::shared_ptr<N::NetTime> clock = std::make_shared<N::NetTime>(0);
    std::vector<std::pair<N::MemoryLink, N::MemoryLink>> links;
    End server;
    std::vector<End> clients;
    std::unique_ptr<O::Product> serverProduct;
    std::vector<std::unique_ptr<O::Product>> clientProducts;
    bool rollsBack = false;
    std::shared_ptr<std::uint64_t> serverBytes = std::make_shared<std::uint64_t>(0);
    // The pieces the server sent, by channel.
    std::shared_ptr<std::vector<std::uint64_t>> serverPieces = std::make_shared<std::vector<std::uint64_t>>();
    // DI-1 over every client, and each client's own.
    std::uint64_t checks = 0;
    std::uint64_t failures = 0;
    std::string firstFailure;
    std::vector<Tally> tallies;
    // The server's Trail bytes by history index, each frame (one step a frame), and the indexes found naming two values.
    std::map<K::EntityId, std::map<std::uint32_t, std::vector<std::byte>>> indexed;
    std::uint64_t indexesReused = 0;
    std::uint64_t basesChecked = 0;
    // Each Peer's cursors (by Peer, entity, wire) the frame before, and the times one went back (confirmations take the
    // newest: a later confirmation of an older part leaves the cursor where it is).
    std::map<std::tuple<K::EntityId, K::EntityId, std::uint16_t>, std::uint32_t> cursors;
    std::uint64_t cursorsBack = 0;
    // DI-1 is not checked while paused (T10: the client World still has the old server World's Trails).
    bool paused = false;

    // One client per link setting.
    explicit Trails(const N::MemoryLinkSettings& link = {}, const Options options = {}, const Script script = {},
                    const std::vector<N::MemoryLinkSettings>& more = {})
        : rollsBack(options.rollsBack) {
        Scripted() = script;
        ServerTrails().clear();
        ClientRefusals() = 0;
        ClientSteps() = 0;
        std::vector<N::MemoryLinkSettings> settings{link};
        settings.insert(settings.end(), more.begin(), more.end());
        std::vector<N::MemoryLink> serverEnds;
        for (const N::MemoryLinkSettings& one : settings) {
            links.push_back(N::MemoryLink::Pair(one));
            serverEnds.push_back(links.back().first);
        }
        tallies.resize(settings.size());
        auto reader = [now = clock] { return *now; };
        server = GameEnd(N::NetRole::Server, {});
        server.build = [options](O::WorldSetup& s) { RegisterTrails(s, options); };
        if (options.rollsBack) server.authority = std::make_shared<GYO::Engine::Authority::ServerAuthorityStrategy>();
        server.net.link = std::make_shared<CountingLink>(std::make_shared<HubLink>(std::move(serverEnds)), serverBytes, serverPieces);
        server.net.clock = reader;
        server.net.seed = 17;
        auto s = O::Product::Build(Describe(server), Units(true));
        REQUIRE_MESSAGE(static_cast<bool>(s), Reported(s));
        serverProduct = std::move(*s);
        for (std::size_t i = 0; i < settings.size(); ++i) {
            End client = GameEnd(N::NetRole::Client, {});
            client.build = [options](O::WorldSetup& setup) { RegisterTrails(setup, options); };
            if (options.rollsBack) client.authority = std::make_shared<GYO::Engine::Authority::ServerAuthorityStrategy>();
            client.range = E::EntityIdsOptions{static_cast<K::EntityId>(200'001 + i * 100'000), static_cast<K::EntityId>(300'000 + i * 100'000)};
            client.net.link = std::make_shared<N::MemoryLink>(links[i].second);
            client.target.server = N::MemoryLink::EndpointA();
            client.target.userId = 3 + i;
            client.net.clock = reader;
            auto description = Describe(client);
            if (options.rollsBack) description.worlds[0].options.Set(R::RollbackOptions{std::make_shared<R::StateRollbackStrategy>()});
            auto c = O::Product::Build(std::move(description), Units(true));
            REQUIRE_MESSAGE(static_cast<bool>(c), Reported(c));
            clients.push_back(std::move(client));
            clientProducts.push_back(std::move(*c));
        }
    }
    O::Product& ClientProduct(const std::size_t i = 0) { return *clientProducts[i]; }
    K::World& ServerWorld() { return serverProduct->World("Net").GetWorld(); }
    std::uint64_t ServerTick() { return ServerWorld().Resource<W::Tick>()->value; }
    K::World& ClientWorld(const std::size_t i = 0) { return clientProducts[i]->World("Net").GetWorld(); }
    const N::NetReplicaState& Replica(const std::size_t i = 0) { return *ClientWorld(i).Resource<N::NetReplicaState>(); }
    N::NetService& ServerService() { return *serverProduct->Buffer().Find<N::NetService>(); }
    N::NetService& ClientService(const std::size_t i = 0) { return *clientProducts[i]->Buffer().Find<N::NetService>(); }
    // The server's ledgers, by the Peer's userId order (one per client).
    std::vector<N::PeerLedger> Ledgers() {
        std::map<std::uint64_t, N::PeerLedger> byUser;
        for (const K::EntityId id : ServerWorld().Entities()) {
            const auto* ledger = ServerWorld().Get<N::PeerLedger>(id);
            const auto* peer = ServerWorld().Get<N::Peer>(id);
            if (ledger != nullptr && peer != nullptr) byUser[peer->userId] = *ledger;
        }
        std::vector<N::PeerLedger> out;
        for (auto& [user, ledger] : byUser) out.push_back(std::move(ledger));
        return out;
    }
    N::PeerLedger Ledger() {
        auto all = Ledgers();
        return all.empty() ? N::PeerLedger{} : all.front();
    }
    std::uint16_t TrailWire() { return ::TrailWire(ClientWorld()); }
    void ServerFrame() {
        REQUIRE(static_cast<bool>(serverProduct->RunFrame()));
        K::World& world = ServerWorld();
        for (const K::EntityId id : world.Entities()) {
            const Trail* trail = world.Get<Trail>(id);
            const auto* history = world.Get<N::DiffHistory<Trail>>(id);
            if (trail == nullptr || history == nullptr || !history->lastWrite) continue;
            std::vector<std::byte> bytes;
            N::NetWriter writer(bytes);
            TrailCodec().encode(writer, *trail);
            auto [at, added] = indexed[id].emplace(history->index, bytes);
            if (!added && at->second != bytes) ++indexesReused;
        }
        for (const K::EntityId peer : world.Entities()) {
            const auto* ledger = world.Get<N::PeerLedger>(peer);
            if (ledger == nullptr) continue;
            for (const auto& [entity, known] : ledger->entities) {
                for (const N::DiffCursor& cursor : known.cursors) {
                    auto [at, added] = cursors.emplace(std::tuple{peer, entity, cursor.wire}, cursor.index);
                    if (added) continue;
                    if (cursor.index < at->second) ++cursorsBack;
                    at->second = cursor.index;
                }
            }
        }
    }
    // The server's World was replaced: its Trails and indexes start again.
    void ServerReplaced() {
        ServerTrails().clear();
        indexed.clear();
        cursors.clear();
    }
    // DI-1 on the client's value of each Trail: its bytes are the server's at its index, byte for byte.
    void CheckBases(const std::size_t i, Tally& tally) {
        const std::uint16_t wire = ::TrailWire(ClientWorld(i));
        for (const auto& [key, base] : Replica(i).diffBases) {
            if (key.second != wire) continue;
            const auto entity = indexed.find(key.first);
            if (entity == indexed.end()) continue;
            const auto at = entity->second.find(base.index);
            if (at == entity->second.end()) continue;
            ++basesChecked;
            ++tally.checks;
            // The client's T, written by the same codec: equal bytes are the server's value (the codec is lossless).
            const Trail* value = std::any_cast<Trail>(&base.value);
            std::vector<std::byte> bytes;
            if (value != nullptr) {
                N::NetWriter writer(bytes);
                TrailCodec().encode(writer, *value);
            }
            if (value == nullptr || at->second != bytes) tally.Fail("the base of " + std::to_string(key.first) + " at index " + std::to_string(base.index) + " differs");
        }
    }
    void ClientFrame() {
        {
            struct AtClientScope {
                AtClientScope() { AtClient() = true; }
                ~AtClientScope() { AtClient() = false; }
                AtClientScope(const AtClientScope&) = delete;
                AtClientScope& operator=(const AtClientScope&) = delete;
            } scope;
            for (auto& product : clientProducts) REQUIRE(static_cast<bool>(product->RunFrame()));
        }
        for (auto& pair : links) pair.first.Advance();
        *clock += Ms(16);
        Check();
    }
    void Frames(const int count) {
        for (int i = 0; i < count; ++i) {
            ServerFrame();
            ClientFrame();
        }
    }
    void Check() {
        if (paused) return;
        for (std::size_t i = 0; i < clientProducts.size(); ++i) {
            Tally& tally = tallies[i];
            const std::uint64_t before = tally.failures;
            const std::uint64_t checked = tally.checks;
            if (rollsBack) {
                CheckInbox(ClientWorld(i), tally);
            } else {
                CheckWritten(ClientWorld(i), tally);
            }
            CheckBases(i, tally);
            checks += tally.checks - checked;
            failures += tally.failures - before;
            if (firstFailure.empty() && !tally.firstFailure.empty()) firstFailure = "client " + std::to_string(i) + ": " + tally.firstFailure;
        }
    }
    std::map<K::EntityId, Trail> TrailsOf(K::World& world) {
        std::map<K::EntityId, Trail> out;
        for (const K::EntityId id : world.Entities()) {
            if (const Trail* t = world.Get<Trail>(id)) out[id] = *t;
        }
        return out;
    }
    std::string Ends() {
        std::string out = "server:";
        for (const auto& [id, t] : TrailsOf(ServerWorld())) out += " " + std::to_string(id) + "=" + Text(t);
        for (std::size_t i = 0; i < clientProducts.size(); ++i) {
            out += " client " + std::to_string(i) + ":";
            for (const auto& [id, t] : TrailsOf(ClientWorld(i))) out += " " + std::to_string(id) + "=" + Text(t);
        }
        return out;
    }
    // Every client's Trails against the server's now (after the server stopped writing and the clients caught up).
    bool Converged() {
        const auto serverTrails = TrailsOf(ServerWorld());
        if (serverTrails.empty()) return false;
        for (std::size_t i = 0; i < clientProducts.size(); ++i) {
            if (TrailsOf(ClientWorld(i)) != serverTrails) return false;
        }
        return true;
    }
};

N::MemoryLinkSettings Impaired(const std::uint32_t loss, const std::uint32_t duplicate, const std::uint32_t delay) {
    N::MemoryLinkSettings settings;
    settings.seed = 0x5EED0D1Fu;
    settings.aToB = {loss, duplicate, delay, 4, 0};
    settings.bToA = {loss, duplicate, delay, 4, 0};
    return settings;
}

std::uint64_t Whole(const N::PeerLedger& ledger, const N::DiffWhole reason) { return ledger.diffWholes[static_cast<std::size_t>(reason)]; }
std::uint64_t Dropped(const N::NetReplicaState& replica, const N::ReplicaDrop reason) { return replica.drops[static_cast<std::size_t>(reason)]; }

// The end of a run: DI-1 held at every check, no gap, and the client ends with the server's Trails.
void CheckEnd(Trails& run) {
    CHECK_MESSAGE(run.checks > 0, "DI-1 was checked");
    CHECK_MESSAGE(run.basesChecked > 0, "the client's values were checked byte for byte");
    CHECK_MESSAGE(run.indexesReused == 0, "an index of the server's history names one value");
    CHECK_MESSAGE(run.cursorsBack == 0, "[sd-cursor-forward] a Peer's cursor does not go back");
    CHECK_MESSAGE(run.failures == 0, "DI-1: " << run.firstFailure << " (" << run.failures << " of " << run.checks << ")");
    for (std::size_t i = 0; i < run.clientProducts.size(); ++i) {
        CHECK_MESSAGE(run.Replica(i).diffGaps == 0, "DI-4: no operations start after client " << i << "'s value");
        // The client keeps a value (and K3 kept values) only of a Trail it has.
        for (const auto& [key, base] : run.Replica(i).diffBases) {
            CHECK_MESSAGE(run.ClientWorld(i).Get<Trail>(key.first) != nullptr, "a client value of " << key.first << " without its Trail");
        }
        for (const auto& [key, kept] : run.Replica(i).diffKept) {
            CHECK_MESSAGE(run.Replica(i).diffBases.count(key) == 1, "a kept value of " << key.first << " without its value");
        }
    }
    CHECK_MESSAGE(run.Converged(), "the clients end with the server's Trails: " << run.Ends());
}

} // namespace

TEST_CASE("diff: T1 without losses the Trails go as operations, whole only with the structure") {
    Trails run;
    run.Frames(170);
    CheckEnd(run);
    const N::PeerLedger ledger = run.Ledger();
    CHECK(ledger.diffMessages > 0);
    CHECK(ledger.diffOps >= ledger.diffMessages);
    CHECK_MESSAGE(Whole(ledger, N::DiffWhole::Structure) == 3, "each Trail went whole once, with its spawn");
    CHECK(Whole(ledger, N::DiffWhole::NoCursor) == 0);
    CHECK(Whole(ledger, N::DiffWhole::AfterDirectWrite) == 0);
    CHECK(Whole(ledger, N::DiffWhole::OutOfWindow) == 0);
    CHECK(run.Replica().diffMessagesApplied > 0);
    CHECK(run.Replica().diffResetsSent == 0);
}

TEST_CASE("diff: T2 T3 losses, duplicates and reordering keep DI-1 and make no gap") {
    Trails run(Impaired(3000, 1500, 3000));
    run.Frames(260);
    CheckEnd(run);
    CHECK_MESSAGE(Dropped(run.Replica(), N::ReplicaDrop::StaleValue) > 0, "late values are dropped as stale");
    CHECK(run.Replica().diffResetsSent == 0);
}

TEST_CASE("diff: T4 a client that confirms nothing for longer than the history gets the Trail whole") {
    Trails run;
    run.Frames(30);
    for (int i = 0; i < 12; ++i) run.ServerFrame();  // the client does not run: nothing confirmed
    run.Frames(160);
    CheckEnd(run);
    CHECK(Whole(run.Ledger(), N::DiffWhole::OutOfWindow) >= 1);
}

TEST_CASE("diff: T4 exactly as many operations as the history holds still go as operations; one more goes whole") {
    Script script;
    // Quiet before each burst (the cursor reaches the index) and after it (nothing else is added before it is confirmed).
    for (std::uint64_t t = 30; t < 50; ++t) script.quiet.insert(t);
    for (std::uint64_t t = 60; t < 80; ++t) script.quiet.insert(t);
    script.quiet.erase(40);
    script.quiet.erase(70);
    script.burst = {{40, static_cast<int>(Trail::kHistoryLength)}};
    Trails run({}, {}, script);
    while (run.ServerTick() < 60) run.Frames(1);
    CHECK_MESSAGE(Whole(run.Ledger(), N::DiffWhole::OutOfWindow) == 0, "[sd-window-edge] as many as held go as operations");
    Scripted().burst = {{70, static_cast<int>(Trail::kHistoryLength) + 1}};
    run.Frames(120);
    CheckEnd(run);
    CHECK_MESSAGE(Whole(run.Ledger(), N::DiffWhole::OutOfWindow) == 3, "one more than held goes whole, once a Trail");
}

TEST_CASE("diff: T5 a direct write between two sends sends the Trail whole once") {
    Script script;
    script.direct = {40};
    script.quiet = {40};
    Trails run({}, {}, script);
    run.Frames(170);
    CheckEnd(run);
    CHECK(Whole(run.Ledger(), N::DiffWhole::AfterDirectWrite) == 3);
    const K::EntityId first = run.ServerWorld().Entities().empty() ? 0 : [&] {
        for (const K::EntityId id : run.ServerWorld().Entities()) {
            if (run.ServerWorld().Get<Trail>(id) != nullptr) return id;
        }
        return K::EntityId{0};
    }();
    REQUIRE(first != 0);
    CHECK(run.ServerWorld().Get<N::DiffHistory<Trail>>(first)->directWrites == 1);
}

TEST_CASE("diff: T6 a direct write and then ApplyDiff in one tick is found when recording") {
    Script script;
    script.direct = {40, 80};
    Trails run({}, {}, script);
    run.Frames(170);
    CheckEnd(run);
    CHECK(Whole(run.Ledger(), N::DiffWhole::AfterDirectWrite) == 6);
}

TEST_CASE("diff: T7 two Peers, one over a lossy link: each keeps DI-1, both from one history per Trail") {
    Trails run({}, {}, {}, {Impaired(3000, 1000, 3000)});
    run.Frames(260);
    CheckEnd(run);
    CHECK_MESSAGE(run.tallies[0].checks > 0, "client 0 was checked");
    CHECK_MESSAGE(run.tallies[1].checks > 0, "client 1 was checked");
    const auto ledgers = run.Ledgers();
    REQUIRE(ledgers.size() == 2);
    CHECK(ledgers[0].diffMessages > 0);
    CHECK(ledgers[1].diffMessages > 0);
    CHECK_MESSAGE(Dropped(run.Replica(1), N::ReplicaDrop::StaleValue) > 0, "the lossy client takes late values");
    std::size_t histories = 0;
    for (const K::EntityId id : run.ServerWorld().Entities()) histories += run.ServerWorld().Get<N::DiffHistory<Trail>>(id) != nullptr ? 1 : 0;
    CHECK_MESSAGE(histories == 3, "one history per Trail, whatever the number of Peers");
}

TEST_CASE("diff: T21 a direct write and then an operation ApplyDiff refuses is still found") {
    Script script;
    script.refusedAfterDirect = {40};
    Trails run({}, {}, script);
    run.Frames(170);
    CheckEnd(run);
    CHECK(Whole(run.Ledger(), N::DiffWhole::AfterDirectWrite) == 3);
}

TEST_CASE("diff: T8 a replaced client World (resync) and a reconnect get the Trails again") {
    Script script;
    script.lastTick = 220;
    Trails run(Impaired(1000, 500, 1000), {}, script);
    run.Frames(50);
    REQUIRE(static_cast<bool>(run.ClientProduct().ReplaceWorld("Net", {})));
    run.Frames(60);
    // The client closes; the product replaces its World at once and connects again (a new connection, a new ledger).
    run.ClientService().Close();
    REQUIRE(static_cast<bool>(run.ClientProduct().ReplaceWorld("Net", {})));
    run.Frames(200);
    CheckEnd(run);
    CHECK_MESSAGE(Whole(run.Ledger(), N::DiffWhole::Structure) == 3, "the new connection's Peer got each Trail whole with its structure");
    CHECK(run.Ledger().diffMessages > 0);
}

TEST_CASE("diff: T9 a Trail hidden and seen again comes whole; values after the hiding are not gaps") {
    Script script;
    script.hideFrom = 40;
    script.hideTo = 60;
    Trails run(Impaired(1000, 1000, 3000), {}, script);
    run.Frames(200);
    CheckEnd(run);
    CHECK(Whole(run.Ledger(), N::DiffWhole::Structure) >= 4);
}

TEST_CASE("diff: T9 operations that arrive after the Trail was hidden are MissingTarget, not a gap") {
    Script script;
    script.hideFrom = 40;
    script.hideTo = 60;
    Trails run({}, {}, script);
    while (run.ServerTick() < 38) run.Frames(1);
    // The datagram of tick 39 is held back past the hiding at 40.
    run.links[0].first.SetOutgoingImpairment({0, 0, 0, 0, 6});
    run.Frames(1);
    run.links[0].first.SetOutgoingImpairment({});
    run.Frames(160);
    CheckEnd(run);
    CHECK_MESSAGE(Dropped(run.Replica(), N::ReplicaDrop::MissingTarget) > 0, "the late operations are MissingTarget");
}

TEST_CASE("diff: K1 a whole Trail older than the client's value is not taken") {
    Script script;
    script.direct = {40};
    script.quiet = {40};
    Trails run({}, {}, script);
    while (run.ServerTick() < 39) run.Frames(1);
    // The whole Trails of tick 40 (after the direct write) arrive after those of tick 41, which the client confirms.
    run.links[0].first.SetOutgoingImpairment({0, 0, 0, 0, 6});
    run.Frames(1);
    run.links[0].first.SetOutgoingImpairment({});
    run.Frames(130);
    CheckEnd(run);
    CHECK_MESSAGE(Dropped(run.Replica(), N::ReplicaDrop::StaleValue) > 0, "the late whole Trails are stale");
}

TEST_CASE("diff: a Trail taken off for good leaves no client value; a whole of it that comes late is not taken") {
    Script script;
    script.markAt = 50;  // the entity keeps a Mark: it stays at the client without its Trail
    script.direct = {69};
    script.quiet = {69};
    script.removeOnly = {70};
    Trails run({}, {}, script);
    while (run.ServerTick() < 68) run.Frames(1);
    // The whole Trails of tick 69 (after the direct write) arrive after the Trail was taken off at 70.
    run.links[0].first.SetOutgoingImpairment({0, 0, 0, 0, 6});
    run.Frames(1);
    run.links[0].first.SetOutgoingImpairment({});
    run.Frames(130);
    CheckEnd(run);
    CHECK_MESSAGE(Dropped(run.Replica(), N::ReplicaDrop::MissingTarget) > 0, "the late whole of the Trail taken off is MissingTarget");
    std::size_t marked = 0;
    for (const K::EntityId id : run.ClientWorld().Entities()) {
        if (run.ClientWorld().Get<Mark>(id) != nullptr && run.ClientWorld().Get<Trail>(id) == nullptr) ++marked;
    }
    CHECK_MESSAGE(marked == 1, "[sd-removed] one entity is at the client without its Trail");
}

TEST_CASE("diff: T9 a Placed Trail hidden and seen again (Detach, Retain) keeps DI-1") {
    for (const N::HiddenRule rule : {N::HiddenRule::Detach, N::HiddenRule::Retain}) {
        CAPTURE(static_cast<int>(rule));
        Script script;
        script.hideFrom = 40;
        script.hideTo = 60;
        script.hidePlaced = true;
        Trails run(Impaired(1000, 1000, 3000), {.placed = rule}, script);
        run.Frames(200);
        CheckEnd(run);
        CHECK_MESSAGE(run.TrailsOf(run.ClientWorld()).count(kPlacedTrail) == 1, "the Placed Trail is at the client");
    }
}

TEST_CASE("diff: T10 a replaced server World starts the indexes again; the client uses no value of the old one") {
    // A link with latency (three steps each way): the old World's values still on the way reach the new client World.
    N::MemoryLinkSettings slow;
    slow.aToB.fixedDelaySteps = 3;
    slow.bToA.fixedDelaySteps = 3;
    Trails run(slow);
    run.Frames(40);
    REQUIRE(static_cast<bool>(run.serverProduct->ReplaceWorld("Net", {})));
    run.ServerReplaced();
    // The client World is replaced too (one that stays gets nothing of the new server World: the World generation
    // gate); DI-1 is checked once the new World's structure has come, a few frames on.
    REQUIRE(static_cast<bool>(run.ClientProduct().ReplaceWorld("Net", {})));
    run.paused = true;
    run.Frames(5);
    run.paused = false;
    run.Frames(200);
    CHECK(run.checks > 0);
    REQUIRE_MESSAGE(run.Replica().drops[static_cast<std::size_t>(N::ReplicaDrop::StaleEpoch)] > 0,
                    "the old World's values on the way reached the new client World (and were dropped)");
    CHECK_MESSAGE(run.failures == 0, "DI-1: " << run.firstFailure);
    CHECK(run.Replica().diffGaps == 0);
    // The new World's entities reuse ids the old one had: their Trails are the new World's (no old value is used).
    std::size_t same = 0;
    for (const K::EntityId id : run.ServerWorld().Entities()) {
        const Trail* server = run.ServerWorld().Get<Trail>(id);
        if (server == nullptr) continue;
        const Trail* client = run.ClientWorld().Get<Trail>(id);
        CHECK_MESSAGE((client != nullptr && *client == *server), "entity " << id << ": " << run.Ends());
        ++same;
    }
    CHECK(same == 3);
    // The client's values are the new World's only.
    for (const auto& [key, base] : run.Replica().diffBases) {
        CHECK_MESSAGE(run.ServerWorld().Get<Trail>(key.first) != nullptr, "[sd-generation] a client value of " << key.first << " of the old World");
    }
}

TEST_CASE("diff: T11 K3 the inbox takes the server's Trail at each tick, late older ticks made from a kept value") {
    Trails run(Impaired(1000, 1000, 4000), {.rollsBack = true});
    run.Frames(260);
    CHECK_MESSAGE(run.checks > 0, "the inbox's values were checked");
    CHECK_MESSAGE(run.failures == 0, "DI-1 (inbox): " << run.firstFailure << " (" << run.failures << " of " << run.checks << ")");
    CHECK(run.Replica().diffGaps == 0);
    CHECK_MESSAGE(run.Replica().diffHistoryRebuilt > 0, "a late older tick was made from a kept value");
    CHECK(run.basesChecked > 0);
    CHECK(run.indexesReused == 0);
    CHECK_MESSAGE(run.Converged(), "the client ends with the server's Trails");
}

TEST_CASE("diff: T11 K3 replicating Trail as a Diffable makes no more client steps (rollbacks) than replicating it whole") {
    std::uint64_t steps[2] = {0, 0};
    for (int i = 0; i < 2; ++i) {
        Trails run(Impaired(1000, 1000, 4000), {.replicated = i == 0 ? Replicated::Whole : Replicated::Diff, .rollsBack = true});
        run.Frames(260);
        CHECK(run.failures == 0);
        CHECK(run.Converged());
        steps[i] = ClientSteps();
    }
    CHECK_MESSAGE(steps[1] <= steps[0], "client steps: whole " << steps[0] << ", Diffable " << steps[1]);
    MESSAGE("T11 client steps: whole " << steps[0] << ", Diffable " << steps[1]);
}

TEST_CASE("diff: T12 a Trail the value budget defers goes from the same cursor later") {
    Trails run(Impaired(1000, 0, 0), {.valueBudget = 40});
    run.Frames(200);
    CheckEnd(run);
    CHECK_MESSAGE(run.Ledger().valuesDeferred > 0, "the budget deferred Trails");
    CHECK(run.Ledger().diffMessages > 0);
}

TEST_CASE("diff: T13 the protocol hash: without a Diffable component it is unchanged; Diffable and whole do not connect") {
    // The hash of a registry without a Diffable component is fixed (a new field must not change it).
    N::NetRegistry plain;
    auto entry = std::make_shared<N::ComponentEntry>();
    entry->name = "Trail";
    entry->version = 1;
    plain.components.push_back(entry);
    const std::uint64_t before = plain.Hash();
    CHECK(before == GYO::Engine::Base::Fnv1a64("gyo.net.registrations/3;c:Trail:1;"));
    // A Diffable component: the shapes of T and T::Diff and T's kNetVersion in place of the codec's version
    // (net-sync-diff-eb declaration 3.3), as text.
    auto diffEntry = std::make_shared<N::ComponentEntry>(*entry);
    diffEntry->diff.emplace();
    diffEntry->diff->hashText = "gen={vec<i32>}:v=1:diff={u8,i32,i32}";
    N::NetRegistry diffed;
    diffed.components.push_back(diffEntry);
    CHECK(diffed.Hash() == GYO::Engine::Base::Fnv1a64("gyo.net.registrations/3;c:Trail:gen={vec<i32>}:v=1:diff={u8,i32,i32};"));
    diffEntry->diff->hashText = "gen={vec<i32>}:v=2:diff={u8,i32,i32}";
    CHECK(diffed.Hash() != GYO::Engine::Base::Fnv1a64("gyo.net.registrations/3;c:Trail:gen={vec<i32>}:v=1:diff={u8,i32,i32};"));
}

TEST_CASE("diff: T13 ReplicateDiff<Trail> hashes Trail's and its operation's shapes and Trail's kNetVersion") {
    Trails run;
    const N::NetRegistry& registry = *run.ClientWorld().Resource<N::NetWorldLink>()->registry;
    const auto trail = std::find_if(registry.components.begin(), registry.components.end(), [](const auto& one) { return one->name == "Trail"; });
    REQUIRE(trail != registry.components.end());
    REQUIRE((*trail)->diff.has_value());
    CHECK((*trail)->diff->hashText == "gen={vec<i32>}:v=1:diff={u8,i32,i32}");
}

TEST_CASE("diff: T13 a server that replicates Trail whole and a client that replicates it as a Diffable: the client World is refused") {
    auto clock = std::make_shared<N::NetTime>(0);
    auto reader = [clock] { return *clock; };
    auto links = N::MemoryLink::Pair({});
    End server = GameEnd(N::NetRole::Server, {});
    End client = GameEnd(N::NetRole::Client, {});
    server.build = [](O::WorldSetup& s) { RegisterTrails(s, {.replicated = Replicated::Whole}); };
    client.build = [](O::WorldSetup& s) { RegisterTrails(s, {}); };
    server.net.link = std::make_shared<N::MemoryLink>(links.first);
    server.net.clock = reader;
    client.net.link = std::make_shared<N::MemoryLink>(links.second);
    client.net.clock = reader;
    client.target.server = N::MemoryLink::EndpointA();
    auto s = O::Product::Build(Describe(server), Units(true));
    REQUIRE(static_cast<bool>(s));
    auto c = O::Product::Build(Describe(client), Units(true));
    REQUIRE(static_cast<bool>(c));
    for (int i = 0; i < 40; ++i) {
        REQUIRE(static_cast<bool>((*s)->RunFrame()));
        REQUIRE(static_cast<bool>((*c)->RunFrame()));
        links.first.Advance();
        *clock += Ms(16);
    }
    const Seen& seen = SeenIn((*c)->World("Net").GetWorld());
    CHECK_MESSAGE(seen.disconnected.empty(), "the connection stays (the World is refused, Q9)");
    REQUIRE(!seen.refused.empty());
    CHECK(seen.refused[0].reason == N::DisconnectReason::ProtocolMismatch);
}

TEST_CASE("diff: T14 T17 the entry: an empty history only applies; a refused operation changes nothing and is not recorded") {
    // The columns a System's Mut would point into, one cell each.
    K::Detail::Column<Trail> trails;
    trails.Put(1, Trail{}, 0);
    K::Detail::Column<N::DiffHistory<Trail>> histories;
    histories.Put(1, N::DiffHistory<Trail>{}, 0);
    K::Detail::Cell<Trail>& trail = *trails.Find(1);
    K::Detail::Cell<N::DiffHistory<Trail>>& history = *histories.Find(1);
    const auto value = [&](K::ChangeStamp stamp) { return K::Mut<Trail>(trails, &trail, stamp); };
    const auto kept = [&](K::ChangeStamp stamp) { return K::Mut<N::DiffHistory<Trail>>(histories, &history, stamp); };
    const Trail::Diff push{Trail::Diff::Op::Push, 4};
    Trail viaType;
    CHECK(Trail::ApplyDiff(viaType, push));
    // No history (a World without the net Module, a client): Net::ApplyDiff is T::ApplyDiff.
    CHECK(N::ApplyDiff(value(5), K::Mut<N::DiffHistory<Trail>>(), push));
    CHECK(trail.value == viaType);
    // With a history that saw the cell last: a refused operation leaves the value and the history as they were.
    history.value.lastWrite = trail.written;
    CHECK_FALSE(N::ApplyDiff(value(6), kept(6), Trail::Diff{Trail::Diff::Op::PopFront, 9}));
    CHECK(trail.value == viaType);
    CHECK(history.value.index == 0);
    CHECK(history.value.Held() == 0);
    CHECK(history.value.directWrites == 0);
    // An applied one is recorded.
    CHECK(N::ApplyDiff(value(7), kept(7), push));
    CHECK(history.value.index == 1);
    CHECK(history.value.Held() == 1);
    // The cell written by someone else since: found, the history cleared, the operation not recorded.
    K::Detail::MarkWritten(trails, trail, 8);
    CHECK(N::ApplyDiff(value(9), kept(9), push));
    CHECK(history.value.index == 3);
    CHECK(history.value.base == 3);
    CHECK(history.value.Held() == 0);
    CHECK(history.value.directWrites == 1);
    // Written by someone else in the same call, with the same stamp: only the write number tells (DI-6).
    CHECK(N::ApplyDiff(value(9), kept(9), push));
    CHECK(history.value.index == 4);
    static_cast<void>(value(9).Get());
    CHECK(trail.changed == 9);
    CHECK(N::ApplyDiff(value(9), kept(9), push));
    CHECK(history.value.index == 6);
    CHECK(history.value.base == 6);
    CHECK(history.value.Held() == 0);
    CHECK(history.value.directWrites == 2);
    // The history keeps the newest kHistoryLength operations, the oldest first.
    for (std::int32_t i = 0; i < 10; ++i) {
        CHECK(N::ApplyDiff(value(9), kept(9), Trail::Diff{Trail::Diff::Op::Push, 100 + i}));
    }
    REQUIRE(history.value.Held() == Trail::kHistoryLength);
    CHECK(history.value.At(0).a == 102);
    CHECK(history.value.At(Trail::kHistoryLength - 1).a == 109);
}

TEST_CASE("diff: T15 the same run replicated whole and as a Diffable ends equal, the Diffable in fewer bytes") {
    std::map<K::EntityId, Trail> ends[2];
    std::uint64_t bytes[2] = {0, 0};
    for (int i = 0; i < 2; ++i) {
        Trails run({}, {.replicated = i == 0 ? Replicated::Whole : Replicated::Diff});
        run.Frames(170);
        for (const K::EntityId id : run.ClientWorld().Entities()) {
            if (const Trail* t = run.ClientWorld().Get<Trail>(id)) ends[i][id] = *t;
        }
        bytes[i] = *run.serverBytes;
        CHECK(run.failures == 0);
    }
    CHECK(ends[0] == ends[1]);
    CHECK_MESSAGE(bytes[1] < bytes[0], "whole " << bytes[0] << " bytes, Diffable " << bytes[1] << " bytes");
    MESSAGE("T15 server bytes sent: whole " << bytes[0] << ", Diffable " << bytes[1]);
}

TEST_CASE("diff: T16 a value part is applied and confirmed only when it can be read whole") {
    Trails run;
    const N::NetRegistry& registry = *run.ClientWorld().Resource<N::NetWorldLink>()->registry;
    const std::uint16_t wire = run.TrailWire();
    // A part with one entity whose Trail is given as operations (or whole), then extra bytes when trailing > 0.
    auto part = [&](const std::uint8_t form, const std::uint16_t count, const std::uint16_t partWire, const int trailing) {
        std::vector<std::byte> value;
        N::NetWriter v(value);
        v.Value(form);
        v.Value(std::uint32_t{5});
        if (form == 1) {
            v.Value(count);
            for (std::uint16_t i = 0; i < count; ++i) TrailDiffCodec().encode(v, Trail::Diff{Trail::Diff::Op::Push, 1});
        } else {
            TrailCodec().encode(v, Trail{{1, 2}});
        }
        std::vector<std::byte> entries;
        N::NetWriter w(entries);
        w.Value(std::uint8_t{0});   // no Resources
        w.Value(std::uint16_t{0});  // none deferred
        w.Value(std::uint32_t{1});  // one entity
        w.Value(K::EntityId{1});
        w.Value(std::uint8_t{1});
        w.Value(partWire);
        w.Value(static_cast<std::uint32_t>(value.size()));
        w.Bytes(value);
        for (int i = 0; i < trailing; ++i) w.Value(std::uint8_t{0});
        return entries;
    };
    CHECK(N::Detail::ReadableValuePart(registry, part(0, 0, wire, 0)));
    CHECK(N::Detail::ReadableValuePart(registry, part(1, 2, wire, 0)));
    CHECK_FALSE_MESSAGE(N::Detail::ReadableValuePart(registry, part(1, 0, wire, 0)), "operations with a count of 0");
    CHECK_FALSE_MESSAGE(N::Detail::ReadableValuePart(registry, part(2, 0, wire, 0)), "an unknown form");
    CHECK_FALSE_MESSAGE(N::Detail::ReadableValuePart(registry, part(0, 0, 63, 0)), "a wire this registry does not have");
    CHECK_FALSE_MESSAGE(N::Detail::ReadableValuePart(registry, part(0, 0, wire, 1)), "bytes after the entities");
    std::vector<std::byte> cut = part(1, 2, wire, 0);
    cut.pop_back();
    CHECK_FALSE_MESSAGE(N::Detail::ReadableValuePart(registry, cut), "a value cut short");

    // Over the connection: such a part is dropped Malformed and not confirmed; the run goes on and DI-1 holds.
    run.Frames(30);
    auto* host = run.ServerService().Server();
    REQUIRE(host != nullptr);
    const auto ids = host->ConnectionIds();
    REQUIRE(ids.size() == 1);
    const std::uint32_t tick = 5000;
    std::vector<std::byte> message;
    N::NetWriter m(message);
    m.Value(std::uint8_t{5});  // a value part
    m.Value(run.ServerService().Generation());
    m.Value(run.Ledger().epoch);
    m.Value(tick);
    m.Value(std::uint32_t{0});  // no structure needed
    m.Value(std::uint16_t{0});  // part 0
    m.Value(std::uint16_t{1});  // of 1
    m.Bytes(part(2, 0, wire, 0));
    const auto malformed = Dropped(run.Replica(), N::ReplicaDrop::Malformed);
    const auto processed = run.Replica().valuePartsProcessed;
    REQUIRE(host->Find(ids.front())->Send(N::kValuesChannel, message).has_value());
    run.Frames(3);
    CHECK(Dropped(run.Replica(), N::ReplicaDrop::Malformed) == malformed + 1);
    CHECK_MESSAGE(run.Replica().latestConfirmed < std::optional<std::uint32_t>{tick}, "the part's tick is not confirmed");
    CHECK(run.Replica().valuePartsProcessed > processed);
    run.Frames(150);
    CheckEnd(run);
}

TEST_CASE("diff: T19 a Trail taken off and put back in one tick, or over two ticks, keeps going") {
    Script script;
    script.removeAndAdd = {40};
    script.removeOnly = {70};
    script.addOnly = {71};
    script.markAt = 90;
    script.unmarkAt = 110;
    script.despawnLastAt = 130;
    Trails run(Impaired(1000, 1000, 2000), {}, script);
    run.Frames(200);
    CheckEnd(run);
    CHECK(Whole(run.Ledger(), N::DiffWhole::AfterDirectWrite) >= 1);
}

TEST_CASE("diff: T20 a client that cannot apply the operations asks for the Trail whole, once") {
    // The server writes its last operations at 35 (a Set): the Trail the client asks for does not change after.
    Script script;
    script.lastTick = 35;
    Trails run({}, {}, script);
    run.Frames(30);
    ClientRefusals() = 1;
    for (int i = 0; i < 20 && ClientRefusals() > 0; ++i) run.Frames(1);
    REQUIRE(ClientRefusals() == 0);
    run.Frames(60);
    CheckEnd(run);
    CHECK(Dropped(run.Replica(), N::ReplicaDrop::Malformed) == 1);
    CHECK(run.Replica().diffResetsSent == 1);
    CHECK(run.Ledger().diffResetsReceived == 1);
    CHECK(Whole(run.Ledger(), N::DiffWhole::ClientAsked) == 1);
}

// ---- The net channels (net channels declaration 6.1, C7 and C8): the values and their operations keep one channel,
// the confirmations and the requests for a whole value another, in the client's order.

TEST_CASE("diff: C7 the values and their operations go on the values' channel only (NT-12 (5))") {
    Trails run(Impaired(3000, 1500, 3000));
    auto lost = std::make_shared<std::uint64_t>(0);
    run.links[0].first.SetInjectionObserver([lost](N::MemoryLink::Injection kind, std::span<const std::byte> datagram) {
        if (kind != N::MemoryLink::Injection::Loss) return;
        const auto summary = N::Connection::Inspect(datagram);
        if (summary && summary->piecesPerChannel.size() > N::kValuesChannel) *lost += summary->piecesPerChannel[N::kValuesChannel];
    });
    run.Frames(260);
    CheckEnd(run);
    const std::vector<std::uint64_t>& pieces = *run.serverPieces;
    REQUIRE(pieces.size() > N::kValuesChannel);
    CHECK(pieces[N::kValuesChannel] > 0);
    std::uint64_t elsewhere = 0;
    for (std::size_t c = 0; c < pieces.size(); ++c) {
        if (c != N::kStructureChannel && c != N::kValuesChannel) elsewhere += pieces[c];
    }
    CHECK_MESSAGE(elsewhere == 0, "[nch-c7-one-channel] the server sends on the structure's and the values' channels only");
    // The server keeps sending (its Resources change each tick): what is on the way when it stops reaches the client
    // or is lost before the parts are counted.
    for (int i = 0; i < 60 && run.links[0].second.InFlightToSelf() > 0; ++i) run.ClientFrame();
    REQUIRE(run.links[0].second.InFlightToSelf() == 0);
    const N::PeerLedger ledger = run.Ledger();
    CHECK_MESSAGE(ledger.valuePartsSent == run.Replica().valuePartsReceived + *lost,
                  "[nch-c7-one-channel] every value part sent is received or lost on the values' channel: sent " << ledger.valuePartsSent
                      << ", received " << run.Replica().valuePartsReceived << ", lost " << *lost);
}

TEST_CASE("diff: C8 a request for a whole Trail keeps its place among the confirmations over a reordering link (NT-12 (6))") {
    // The client's datagrams wait kHeld steps (a fixed latency) until it asks for the Trail whole; from the next frame
    // on each frame's wait one step less, so the request arrives in one step with the confirmations written after it
    // (of parts the server sent before it read the request), as a burst after jitter or a resend would bring them.
    constexpr std::uint32_t kHeld = 4;
    Script script;
    script.lastTick = 35;
    Trails run({}, {}, script);
    N::MemoryLink& client = run.links[0].second;
    run.Frames(30);
    ClientRefusals() = 1;
    client.SetOutgoingImpairment({.fixedDelaySteps = kHeld});
    for (int i = 0; i < 20 && ClientRefusals() > 0; ++i) run.Frames(1);
    REQUIRE(ClientRefusals() == 0);
    std::uint64_t readWithRequest = 0;
    for (std::uint32_t frame = 1; frame <= 2 * kHeld; ++frame) {
        client.SetOutgoingImpairment({.fixedDelaySteps = frame < kHeld ? kHeld - frame : 0});
        const std::uint64_t requests = run.Ledger().diffResetsReceived;
        const std::uint64_t confirmations = run.Ledger().confirmationsReceived;
        run.Frames(1);
        if (requests == 0 && run.Ledger().diffResetsReceived == 1) readWithRequest = run.Ledger().confirmationsReceived - confirmations;
    }
    CHECK_MESSAGE(readWithRequest >= kHeld, "[nch-c8-burst] the server read the request with the confirmations after it: " << readWithRequest);
    run.Frames(80);
    CheckEnd(run);
    CHECK_MESSAGE(run.Replica().diffResetsSent == 1, "[nch-c8-order] the client asked once");
    CHECK_MESSAGE(run.Ledger().diffResetsReceived == 1, "[nch-c8-order] the server read it");
    // The whole value goes every tick until it is confirmed (DI-7), so how many times depends on the link.
    CHECK_MESSAGE(Whole(run.Ledger(), N::DiffWhole::ClientAsked) >= 1, "[nch-c8-order] and sent the Trail whole");
}

TEST_CASE("diff: C8b a client that refuses operations in the frame a late whole Trail comes asks after it confirms (NT-12 (6))") {
    // Tick 48 writes the Trails directly, so ticks 48 and 49 send them whole; tick 48's datagram is held back eight
    // steps. The client takes tick 49's whole value and confirms it, the server goes on with operations, and tick 48's
    // whole value comes in the frame of tick 56's operations, whose Set the client refuses. The client confirms both
    // parts and then asks for the Trail again: the server reads them in that order, so the late whole value's
    // confirmation does not make the client's dropped value the server's cursor again.
    constexpr std::uint32_t kLate = 8;
    Script script;
    script.lastTick = 70;
    script.direct = {48};
    Trails run({}, {}, script);
    N::MemoryLink& server = run.links[0].first;
    while (run.ServerTick() < 47) run.Frames(1);
    server.SetOutgoingImpairment({.fixedDelaySteps = kLate});
    run.Frames(1);
    REQUIRE(run.ServerTick() == 48);
    server.SetOutgoingImpairment({});
    while (run.ServerTick() < 48 + kLate - 1) run.Frames(1);
    ClientRefusals() = 1;
    const std::uint64_t received = run.Replica().valuePartsReceived;
    run.Frames(1);
    REQUIRE(run.ServerTick() == 48 + kLate);
    CHECK_MESSAGE(run.Replica().valuePartsReceived - received == 2, "[nch-c8b-one-frame] tick 48's part came with tick 56's");
    CHECK_MESSAGE(ClientRefusals() == 0, "[nch-c8b-one-frame] the client refused tick 56's operation");
    run.Frames(100);
    CheckEnd(run);
    CHECK_MESSAGE(run.Replica().diffResetsSent == 1, "[nch-c8b-order] the client asked once");
    CHECK_MESSAGE(Whole(run.Ledger(), N::DiffWhole::ClientAsked) >= 1, "[nch-c8b-order] the server sent the Trail whole again");
}

// ---- T22 a write without ApplyDiff in the same System call as ApplyDiff (v8-arch-gyo2-diff-write-detection,
// declaration section 5; DI-6). Each is found and sends every Trail whole once.

namespace {

// The server's Trails' directWrites, in EntityId order.
std::vector<std::uint64_t> DirectWritesOf(Trails& run) {
    std::vector<std::uint64_t> counts;
    for (const K::EntityId id : run.ServerWorld().Entities()) {
        if (const auto* history = run.ServerWorld().Get<N::DiffHistory<Trail>>(id)) counts.push_back(history->directWrites);
    }
    return counts;
}

void SameCallRun(const int form) {
    Script script;
    script.sameCall = {{40, form}};
    Trails run({}, {}, script);
    run.Frames(170);
    CheckEnd(run);
    CHECK_MESSAGE(Whole(run.Ledger(), N::DiffWhole::AfterDirectWrite) == 3, "each Trail went whole once, after the write");
    CHECK(DirectWritesOf(run) == std::vector<std::uint64_t>{1, 1, 1});
}

} // namespace

TEST_CASE("diff: T22a a direct write after ApplyDiff in one call is found [sd-write-after-entry]") { SameCallRun(AfterEntry); }
TEST_CASE("diff: T22b a direct write between two ApplyDiff in one call is found [sd-write-between-entries]") { SameCallRun(BetweenEntries); }
TEST_CASE("diff: T22c taking a reference between two ApplyDiff in one call is a write, found [sd-ref-between-entries]") {
    SameCallRun(RefBetweenEntries);
}
TEST_CASE("diff: T22d taking a reference before ApplyDiff is a write, found [sd-ref-before-entry]") { SameCallRun(RefBeforeEntry); }
TEST_CASE("diff: T22f a read through the non-const -> after ApplyDiff counts as a write [sd-mutable-read-after-entry]") {
    SameCallRun(MutableReadAfterEntry);
}

TEST_CASE("diff: T22e a Trail taken off and put back at one sync point, recorded on its way out and written on its way in, is found [sd-swap-with-observers]") {
    Swap() = {};
    Script script;
    script.swapWithObserversAt = 40;
    Trails run({}, {}, script);
    run.Frames(170);
    CHECK_MESSAGE(!Swap().remove, "the Remove observer ran at the server");
    CHECK_MESSAGE(!Swap().add, "the Add observer ran at the server");
    CheckEnd(run);
    CHECK_MESSAGE(Whole(run.Ledger(), N::DiffWhole::AfterDirectWrite) == 1, "the swapped Trail went whole once, after the write");
}

// ---- T23: nothing between the operations and the client's value rounds (net-sync-diff-eb declaration 4, 6.2). The
// codecs are the ones made from the fields (lossless), and the client applies the operations to its T itself, never
// through a codec. Two clients: one loses nothing (one operation a message), one loses half (operations sent again,
// several in one message).
//   Gauge       a float, its operation adds a float: it breaks Diffable's third term (float arithmetic) on purpose,
//               on one platform here so that it rounds alike, to see that net itself rounds nothing.
//   FixedGauge  the same with a precision of its own (Net::Fixed, declaration 3.3a): its operation adds to the
//               integer, as an author who wants hundredths writes it. Every end holds the same integer.

namespace {

struct Gauge {
    float x = 0.0F;
    struct Diff {
        float add = 0.0F;
    };
    static bool ApplyDiff(Gauge& gauge, const Diff& diff) {
        gauge.x = gauge.x + diff.add;
        return true;
    }
    static Diff Step() { return Diff{0.004F}; }
    [[nodiscard]] std::uint64_t Bits() const { return std::bit_cast<std::uint32_t>(x); }
};
inline void HashValue(K::Hasher& h, const Gauge& v) { HashValue(h, v.x); }

struct FixedGauge {
    N::Fixed<std::int32_t, 1000> x;
    struct Diff {
        std::int32_t add = 0;
    };
    static bool ApplyDiff(FixedGauge& gauge, const Diff& diff) {
        gauge.x.raw += diff.add;
        return true;
    }
    static Diff Step() { return Diff{4}; }
    [[nodiscard]] std::uint64_t Bits() const { return static_cast<std::uint32_t>(x.raw); }
};
inline void HashValue(K::Hasher& h, const FixedGauge& v) { HashValue(h, v.x.raw); }

constexpr std::uint64_t kGaugeLastTick = 60;

template <class G>
K::SystemResult SpawnGauge(K::Res<W::Tick> tick, K::Spawn<K::Bundle<G>> spawn) {
    if (tick->value != 1) return {};
    if (auto id = spawn.New(G{}); !id) return GYO::Engine::Base::Err(std::move(id).error());
    return {};
}
template <class G>
K::SystemResult AddGauge(K::Res<W::Tick> tick, K::Query<K::Write<G>> gauges, K::Query<K::Write<N::DiffHistory<G>>> histories) {
    if (tick->value < 1 || tick->value > kGaugeLastTick) return {};
    for (const K::EntityId id : gauges.Entities()) (void)N::ApplyDiff(gauges.template GetMut<G>(id), histories.template GetMut<N::DiffHistory<G>>(id), G::Step());
    return {};
}

template <class G>
void RegisterGauges(O::WorldSetup& s) {
    s.Registrar().Component<G>({.name = "Gauge"});
    N::NetEntry(s).ReplicateDiff<G>("Gauge");
    s.Registrar().AddSystem<&SpawnGauge<G>>(FixedAt("SpawnGauge", {}));
    s.Registrar().AddSystem<&AddGauge<G>>(FixedAt("AddGauge", {OrderName<"SpawnGauge">{}}));
    s.Prepare([](K::World& world) -> GYO::Engine::Base::Result<void, O::OrchestrationError> {
        world.SetResource(W::TimeSampling{15'625'000, W::SamplingMode::ManualDelta});
        return {};
    });
}

template <class G>
struct Gauges {
    std::shared_ptr<N::NetTime> clock = std::make_shared<N::NetTime>(0);
    std::vector<std::pair<N::MemoryLink, N::MemoryLink>> links;
    std::unique_ptr<O::Product> serverProduct;
    std::vector<std::unique_ptr<O::Product>> clientProducts;

    explicit Gauges(const std::vector<N::MemoryLinkSettings>& settings) {
        std::vector<N::MemoryLink> serverEnds;
        for (const auto& one : settings) {
            links.push_back(N::MemoryLink::Pair(one));
            serverEnds.push_back(links.back().first);
        }
        auto reader = [now = clock] { return *now; };
        End server = GameEnd(N::NetRole::Server, {});
        server.build = [](O::WorldSetup& s) { RegisterGauges<G>(s); };
        server.net.link = std::make_shared<HubLink>(std::move(serverEnds));
        server.net.clock = reader;
        server.net.seed = 17;
        auto built = O::Product::Build(Describe(server), Units(true));
        REQUIRE_MESSAGE(static_cast<bool>(built), Reported(built));
        serverProduct = std::move(*built);
        for (std::size_t i = 0; i < settings.size(); ++i) {
            End client = GameEnd(N::NetRole::Client, {});
            client.build = [](O::WorldSetup& s) { RegisterGauges<G>(s); };
            client.range = E::EntityIdsOptions{static_cast<K::EntityId>(200'001 + i * 100'000), static_cast<K::EntityId>(300'000 + i * 100'000)};
            client.net.link = std::make_shared<N::MemoryLink>(links[i].second);
            client.target.server = N::MemoryLink::EndpointA();
            client.target.userId = 3 + i;
            client.net.clock = reader;
            auto c = O::Product::Build(Describe(client), Units(true));
            REQUIRE_MESSAGE(static_cast<bool>(c), Reported(c));
            clientProducts.push_back(std::move(*c));
        }
    }
    K::World& ServerWorld() { return serverProduct->World("Net").GetWorld(); }
    K::World& ClientWorld(const std::size_t i) { return clientProducts[i]->World("Net").GetWorld(); }
    const N::NetReplicaState& Replica(const std::size_t i) { return *ClientWorld(i).template Resource<N::NetReplicaState>(); }
    void Frames(const int count) {
        for (int f = 0; f < count; ++f) {
            REQUIRE(static_cast<bool>(serverProduct->RunFrame()));
            for (auto& product : clientProducts) REQUIRE(static_cast<bool>(product->RunFrame()));
            for (auto& pair : links) pair.first.Advance();
            *clock += Ms(16);
        }
    }
    static const G* Of(K::World& world) {
        for (const K::EntityId id : world.Entities()) {
            if (const G* gauge = world.template Get<G>(id)) return gauge;
        }
        return nullptr;
    }
};

// Each client's own value and its World's are the server's, bit for bit.
template <class G>
void CheckGauges() {
    Gauges<G> run({N::MemoryLinkSettings{}, Impaired(5000, 0, 3000)});
    run.Frames(kGaugeLastTick + 70);
    const G* server = Gauges<G>::Of(run.ServerWorld());
    REQUIRE(server != nullptr);
    CHECK_MESSAGE(server->Bits() != G{}.Bits(), "the server applied operations");
    for (std::size_t i = 0; i < run.clientProducts.size(); ++i) {
        const N::NetReplicaState& replica = run.Replica(i);
        CHECK_MESSAGE(replica.diffMessagesApplied > 0, "client " << i << " applied operations");
        REQUIRE(replica.diffBases.size() == 1);
        const G* value = std::any_cast<G>(&replica.diffBases.begin()->second.value);
        REQUIRE(value != nullptr);
        CHECK_MESSAGE(value->Bits() == server->Bits(), "client " << i << "'s value " << value->Bits() << ", the server's " << server->Bits());
        const G* world = Gauges<G>::Of(run.ClientWorld(i));
        REQUIRE(world != nullptr);
        CHECK_MESSAGE(world->Bits() == server->Bits(), "client " << i << "'s World " << world->Bits() << ", the server's " << server->Bits());
    }
}

} // namespace

TEST_CASE("diff: T23 a float Gauge: the clients' values are the server's, bit for bit") { CheckGauges<Gauge>(); }

TEST_CASE("diff: T23 a Fixed Gauge: every end holds the same integer") { CheckGauges<FixedGauge>(); }

