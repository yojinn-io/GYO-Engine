// The replication of relationships (net-relationship declaration section 8.1, group net.relationship): a server and a
// client over memory links. A script at the server makes the game's moves by tick (spawns, moves of an item between
// holders, a holder leaving the Peer's sight, despawns); the cases read the client's World after each frame. The
// relationships are the test's own (TestItemIn: Detach, many per holder; TestSeat: One) and the kernel's ChildOf.
#include <doctest/doctest.h>

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <random>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "GameTestSupport.hpp"
#include "NetTestSupport.hpp"
#include "engine/base/Fnv1a.hpp"
#include "engine/net/Handshake.hpp"
#include "engine/net/MemoryLink.hpp"
#include "engine/rollback/Inbox.hpp"
#include "engine/rollback/Registrations.hpp"
#include "engine/rollback/StateRollbackStrategy.hpp"

namespace N = GYO::Engine::Net;
namespace R = GYO::Engine::Rollback;
using namespace GYO::Test::Net;

namespace {

struct TestItemIn {
    K::EntityId holder = 0;
    std::int32_t slot = 0;
    static constexpr K::RelationshipKind kRelationship{.source = "TestItemIn", .target = "TestHeld"};
    static K::EntityId TargetOf(const TestItemIn& v) noexcept { return v.holder; }
    friend bool operator==(const TestItemIn&, const TestItemIn&) = default;
};
void HashValue(K::Hasher& h, const TestItemIn& v) {
    HashValue(h, v.holder);
    HashValue(h, v.slot);
}
using TestHeld = K::RelationshipTarget<TestItemIn>;

struct TestSeat {
    K::EntityId vehicle = 0;
    static constexpr K::RelationshipKind kRelationship{.source = "TestSeat", .target = "TestSeated", .sources = K::SourcesPerTarget::One};
    static K::EntityId TargetOf(const TestSeat& v) noexcept { return v.vehicle; }
};
void HashValue(K::Hasher& h, const TestSeat& v) { HashValue(h, v.vehicle); }
using TestSeated = K::RelationshipTarget<TestSeat>;
// The same names as TestItemIn, one source a target (the protocol hash case: only the kind differs).
struct OneItemIn {
    K::EntityId holder = 0;
    std::int32_t slot = 0;
    static constexpr K::RelationshipKind kRelationship{.source = "TestItemIn", .target = "TestHeld", .sources = K::SourcesPerTarget::One};
    static K::EntityId TargetOf(const OneItemIn& v) noexcept { return v.holder; }
};
void HashValue(K::Hasher& h, const OneItemIn& v) {
    HashValue(h, v.holder);
    HashValue(h, v.slot);
}

// A private component (C-VIS2), and one only the client has (never replicated).
struct Secret {
    std::int32_t value = 0;
};
void HashValue(K::Hasher& h, const Secret& v) { HashValue(h, v.value); }
struct Local {
    std::int32_t value = 0;
};
void HashValue(K::Hasher& h, const Local& v) { HashValue(h, v.value); }

N::Codec<TestItemIn> ItemCodec() {
    return {[](N::NetWriter& w, const TestItemIn& v) {
                w.Value(v.holder);
                w.Value(v.slot);
            },
            [](N::NetReader& r, TestItemIn& v) { return r.Value(v.holder) && r.Value(v.slot); }, 1};
}
N::Codec<K::ChildOf> ChildCodec() {
    return {[](N::NetWriter& w, const K::ChildOf& v) { w.Value(v.parent); }, [](N::NetReader& r, K::ChildOf& v) { return r.Value(v.parent); }, 1};
}
N::Codec<TestSeat> SeatCodec() {
    return {[](N::NetWriter& w, const TestSeat& v) { w.Value(v.vehicle); }, [](N::NetReader& r, TestSeat& v) { return r.Value(v.vehicle); }, 1};
}
N::Codec<Secret> SecretCodec() {
    return {[](N::NetWriter& w, const Secret& v) { w.Value(v.value); }, [](N::NetReader& r, Secret& v) { return r.Value(v.value); }, 1};
}

// The ids the script uses: outside both allotter ranges (SpawnWithId).
constexpr K::EntityId kItem = 300'005;
constexpr K::EntityId kHolder = 300'010;
constexpr K::EntityId kA = 300'020;
constexpr K::EntityId kB = 300'030;
constexpr K::EntityId kQ = 300'040;
constexpr K::EntityId kChild = 300'050;
constexpr K::EntityId kBox = 300'060;
constexpr K::EntityId kAmmo = 300'003;
constexpr K::EntityId kDoor = 300'070;
constexpr K::EntityId kSeat1 = 300'080;
constexpr K::EntityId kSeat2 = 300'081;
constexpr K::EntityId kServerOnly = 300'090;
constexpr K::EntityId kE = 300'100;

// How the test registers its relationships (the same at both ends).
struct Options {
    N::ReplicateOptions item = {};
    N::ReplicateOptions child = {};
    N::ReplicateOptions seat = {};
    // K3: the client simulates and rolls back; rollItem: TestItemIn and its target side roll back.
    bool k3 = false;
    bool rollItem = false;
    std::string decideStage = R::RollbackOptions{}.decideStage;
    // The server's spawn bytes per tick and Peer (I4-net N2; 0: no limit).
    std::uint32_t spawnBytes = 0;
};

// The script: what the server does at each tick, and what user 1's Peer sees (nullopt: no PeerVisibility).
using Script = std::function<void(K::ExclusiveWorld<>&, std::uint64_t tick)>;
using Sight = std::function<std::optional<N::PeerVisibility>(K::ExclusiveWorld<>&, std::uint64_t tick)>;
struct Scripted {
    Script script;
    Sight sight;
};
Scripted& Current() {
    static Scripted current;
    return current;
}

// The OnAdd and OnRemove of TestItemIn and ChildOf in one World.
struct HookLog {
    static constexpr bool kInSummary = false;
    std::uint64_t itemAdded = 0, itemRemoved = 0, childAdded = 0, childRemoved = 0;
};
K::SystemResult ItemAdded(K::HookCtx, K::ResMut<HookLog> log) {
    ++log->itemAdded;
    return {};
}
K::SystemResult ItemRemoved(K::HookCtx, K::ResMut<HookLog> log) {
    ++log->itemRemoved;
    return {};
}
K::SystemResult ChildAdded(K::HookCtx, K::ResMut<HookLog> log) {
    ++log->childAdded;
    return {};
}
K::SystemResult ChildRemoved(K::HookCtx, K::ResMut<HookLog> log) {
    ++log->childRemoved;
    return {};
}

std::uint64_t TickOf(K::ExclusiveWorld<>& world) { return world.Read<W::Tick>([](const W::Tick& t) { return t.value; })->value_or(0); }

K::SystemResult RunScript(K::ExclusiveWorld<> world) {
    const std::uint64_t tick = TickOf(world);
    const Scripted& current = Current();
    if (current.script) current.script(world, tick);
    for (const K::EntityId peer : world.Entities()) {
        auto user = world.Read<N::Peer>(peer, [](const N::Peer& p) { return p.userId; });
        if (!user || !user->has_value()) continue;
        std::optional<N::PeerVisibility> sight = current.sight ? current.sight(world, tick) : std::nullopt;
        if (sight) {
            if (auto inserted = world.Insert(peer, std::move(*sight)); !inserted) return GYO::Engine::Base::Err(std::move(inserted).error());
        } else {
            (void)world.Remove<N::PeerVisibility>(peer);
        }
    }
    return {};
}

// The steps the client ran again, and the steps (of either end, run the first time or again) that saw kItem without its
// relationship. Zeroed by Reset.
struct StepsSeen {
    int again = 0;
    int itemAlone = 0;
};
StepsSeen& Steps() {
    static StepsSeen steps;
    return steps;
}
K::SystemResult WatchSteps(K::ExclusiveWorld<> world) {
    if (world.Read<W::Resimulation>([](const W::Resimulation& r) { return r.active; })->value_or(0) != 0) ++Steps().again;
    const auto position = world.Read<Position>(kItem, [](const Position&) {});
    const auto in = world.Read<TestItemIn>(kItem, [](const TestItemIn&) {});
    if (position && *position && !(in && *in)) ++Steps().itemAlone;
    return {};
}

void Register(O::WorldSetup& s, const Options& options) {
    auto& r = s.Registrar();
    // K3: Position is decision data (the authority registers it, and it rolls back).
    if (!options.k3) r.Component<Position>({.name = "Position"});
    r.Component<Secret>({.name = "Secret"});
    r.Component<Local>({.name = "Local"});
    r.Relationship<TestItemIn>();
    r.Relationship<TestSeat>();
    r.Resource<HookLog>({.name = "HookLog"});
    if (!options.k3) {
        r.Hook<TestItemIn, &ItemAdded>(K::HookTrigger::OnAdd, {.name = "ItemAdded"});
        r.Hook<TestItemIn, &ItemRemoved>(K::HookTrigger::OnRemove, {.name = "ItemRemoved"});
        r.Hook<K::ChildOf, &ChildAdded>(K::HookTrigger::OnAdd, {.name = "ChildAdded"});
        r.Hook<K::ChildOf, &ChildRemoved>(K::HookTrigger::OnRemove, {.name = "ChildRemoved"});
    }
    if (options.k3) {
        A::AuthorityEntry authority(s);
        authority.Component<Position>("Position");
        if (options.rollItem) {
            // A relationship rolls back with its target side (R-2 premise 8).
            R::RollbackEntry rollback(s);
            rollback.Component<TestItemIn>();
            rollback.Component<TestHeld>();
        }
        R::RollbackEntry(s).StepSchedule();
    }
    N::NetEntry net(s);
    net.SpawnBytesPerTick(options.spawnBytes);
    net.Replicate<Position>("Position", PositionCodec());
    net.Replicate<TestItemIn>("TestItemIn", ItemCodec(), options.item);
    net.Replicate<K::ChildOf>("ChildOf", ChildCodec(), options.child);
    net.Replicate<TestSeat>("TestSeat", SeatCodec(), options.seat);
    net.Replicate<Secret>("Secret", SecretCodec(), {.privateComponent = true});
    K::SystemOptions script = Fixed("RunScript", true);
    script.mounts.front().stage = "PostUpdate";
    r.AddSystem<&RunScript>(std::move(script));
    if (options.k3) r.AddSystem<&WatchSteps>(Fixed("WatchSteps", false));
    s.Prepare([](K::World& world) -> GYO::Engine::Base::Result<void, O::OrchestrationError> {
        world.SetResource(W::TimeSampling{15'625'000, W::SamplingMode::ManualDelta});
        world.SetResource(HookLog{});
        return {};
    });
}

// A link at the server that can change what it sends (the malformed case) or drop it (the K3 case).
class Tap final : public N::Link {
public:
    explicit Tap(N::MemoryLink end) : end_(std::move(end)) {}
    std::function<bool(std::vector<std::byte>&)> edit;  // false: the datagram is dropped
    N::NetResult<void> Send(const N::Endpoint to, const std::span<const std::byte> datagram) override {
        if (!edit) return end_.Send(to, datagram);
        std::vector<std::byte> copy(datagram.begin(), datagram.end());
        if (!edit(copy)) return {};
        return end_.Send(to, copy);
    }
    N::NetResult<std::optional<N::ReceivedDatagram>> Receive(const std::span<std::byte> buffer) override { return end_.Receive(buffer); }

private:
    N::MemoryLink end_;
};

// Where a replication message of kind (1 structure, 5 values) for tick starts in a datagram (its head: kind, the
// generation, the epoch 0, the tick), or npos.
std::size_t FindMessage(const std::vector<std::byte>& datagram, const std::uint8_t kind, const std::uint32_t tick) {
    for (std::size_t at = 0; at + 13 <= datagram.size(); ++at) {
        if (std::to_integer<std::uint8_t>(datagram[at]) != kind) continue;
        bool match = true;
        for (std::size_t i = 0; i < 4 && match; ++i) match = std::to_integer<std::uint8_t>(datagram[at + 5 + i]) == 0;
        for (std::size_t i = 0; i < 4 && match; ++i) {
            match = std::to_integer<std::uint8_t>(datagram[at + 9 + i]) == ((tick >> (8 * i)) & 0xFFu);
        }
        if (match) return at;
    }
    return std::string::npos;
}

struct Rig {
    std::shared_ptr<N::NetTime> clock = std::make_shared<N::NetTime>(0);
    std::shared_ptr<N::NetTime> serverAhead = std::make_shared<N::NetTime>(0);
    std::pair<N::MemoryLink, N::MemoryLink> links;
    std::shared_ptr<Tap> tap;
    std::unique_ptr<O::Product> server, client;

    explicit Rig(const Options& options, const N::MemoryLinkSettings& link = {}) : links(N::MemoryLink::Pair(link)) {
        auto reader = [now = clock] { return *now; };
        auto serverReader = [now = clock, ahead = serverAhead] { return *now + *ahead; };
        tap = std::make_shared<Tap>(links.first);
        End s = GameEnd(N::NetRole::Server, {});
        s.build = [options](O::WorldSetup& setup) { Register(setup, options); };
        s.net.link = tap;
        s.net.clock = serverReader;
        s.net.seed = 17;
        End c = GameEnd(N::NetRole::Client, {});
        c.build = [options](O::WorldSetup& setup) { Register(setup, options); };
        c.net.link = std::make_shared<N::MemoryLink>(links.second);
        c.target.server = N::MemoryLink::EndpointA();
        c.target.userId = 1;
        c.net.clock = reader;
        if (options.k3) {
            s.authority = std::make_shared<A::ServerAuthorityStrategy>();
            c.authority = std::make_shared<A::ServerAuthorityStrategy>();
        }
        auto builtServer = O::Product::Build(Describe(s), Units(true));
        REQUIRE_MESSAGE(static_cast<bool>(builtServer), Reported(builtServer));
        server = std::move(*builtServer);
        auto description = Describe(c);
        if (options.k3) description.worlds[0].options.Set(R::RollbackOptions{.strategy = std::make_shared<R::StateRollbackStrategy>(), .decideStage = options.decideStage});
        auto builtClient = O::Product::Build(std::move(description), Units(true));
        REQUIRE_MESSAGE(static_cast<bool>(builtClient), Reported(builtClient));
        client = std::move(*builtClient);
    }
    void Frame() {
        REQUIRE(static_cast<bool>(server->RunFrame()));
        REQUIRE(static_cast<bool>(client->RunFrame()));
        links.first.Advance();
        *clock += Ms(16);
    }
    // Two server frames (two ticks) before the client's next one.
    void ServerTwiceThenClient() {
        REQUIRE(static_cast<bool>(server->RunFrame()));
        *serverAhead += Ms(16);
        REQUIRE(static_cast<bool>(server->RunFrame()));
        REQUIRE(static_cast<bool>(client->RunFrame()));
        links.first.Advance();
        *clock += Ms(16);
    }
    K::World& Client() { return client->World("Net").GetWorld(); }
    K::World& Server() { return server->World("Net").GetWorld(); }
    std::uint64_t ServerTick() { return Server().Resource<W::Tick>()->value; }
    const N::NetReplicaState& Replica() { return *Client().Resource<N::NetReplicaState>(); }
    const N::PeerLedger* Ledger() {
        for (const K::EntityId id : Server().Entities()) {
            if (const auto* ledger = Server().Get<N::PeerLedger>(id)) return ledger;
        }
        return nullptr;
    }
    std::uint64_t Dropped(const N::ReplicaDrop reason) { return Replica().drops[static_cast<std::size_t>(reason)]; }
    const HookLog& Hooks(K::World& world) { return *world.Resource<HookLog>(); }
    // The values of the 16 ticks from from on are lost, not their structure (each values message is made one of tick 2,
    // long confirmed), until LoseValues(0): what these ticks spawn waits for its confirmed point.
    void LoseValues(const std::uint32_t from) {
        tap->edit = {};
        if (from == 0) return;
        tap->edit = [from](std::vector<std::byte>& datagram) {
            for (std::uint32_t tick = from; tick < from + 16; ++tick) {
                if (const std::size_t at = FindMessage(datagram, 5, tick); at != std::string::npos) datagram[at + 9] = std::byte{2};
            }
            return true;
        };
    }
    // Frames until the server's tick reaches tick.
    void RunTo(const std::uint64_t tick, const std::function<void()>& each = {}) {
        for (int i = 0; i < 2000 && ServerTick() < tick; ++i) {
            Frame();
            if (each) each();
        }
    }
};

// Read helpers.
std::optional<TestItemIn> ItemOf(K::World& world, const K::EntityId id) {
    if (const TestItemIn* item = world.Get<TestItemIn>(id)) return *item;
    return std::nullopt;
}
std::optional<K::EntityId> ParentOf(K::World& world, const K::EntityId id) {
    if (const K::ChildOf* child = world.Get<K::ChildOf>(id)) return child->parent;
    return std::nullopt;
}
std::set<K::EntityId> HeldBy(K::World& world, const K::EntityId holder) {
    std::set<K::EntityId> held;
    if (const TestHeld* list = world.Get<TestHeld>(holder)) held.insert(list->begin(), list->end());
    return held;
}
// How many holders list the item (0 or 1 for an item that is in one place at a time).
int Listings(K::World& world, const K::EntityId item) {
    int count = 0;
    for (const K::EntityId id : world.Entities()) {
        if (const TestHeld* list = world.Get<TestHeld>(id)) count += static_cast<int>(std::count(list->begin(), list->end(), item));
    }
    return count;
}
bool HasPosition(K::ExclusiveWorld<>& world, const K::EntityId id) {
    const auto read = world.Read<Position>(id, [](const Position&) {});
    return read && *read;
}
void Spawn(K::ExclusiveWorld<>& world, const K::EntityId id, const std::int32_t x = 0) { (void)world.SpawnWithId(id, Position{x, 0}); }
void Put(K::ExclusiveWorld<>& world, const K::EntityId item, const K::EntityId holder, const std::int32_t slot = 0) {
    (void)world.Insert(item, TestItemIn{holder, slot});
}
N::PeerVisibility Showing(std::initializer_list<K::EntityId> hidden, K::ExclusiveWorld<>& world) {
    N::PeerVisibility visibility;
    visibility.everything = false;
    for (const K::EntityId id : world.Entities()) {
        if (std::find(hidden.begin(), hidden.end(), id) == hidden.end()) visibility.Show(id);
    }
    return visibility;
}
N::ReplicateOptions Follow() { return N::ReplicateOptions{.visibility = N::RelationshipVisibility::FollowTarget}; }
// Following alone, a target not at the client withholding only the component (so a case of following is not also
// decided by the withholding).
N::ReplicateOptions FollowOnly() {
    return N::ReplicateOptions{.visibility = N::RelationshipVisibility::FollowTarget, .whenTargetAbsent = N::WhenTargetAbsent::WithholdComponent};
}
N::ReplicateOptions WithholdComponent() { return N::ReplicateOptions{.whenTargetAbsent = N::WhenTargetAbsent::WithholdComponent}; }

void Reset() {
    Current() = Scripted{};
    Steps() = StepsSeen{};
}

} // namespace

TEST_CASE("relationship: an item's holder is its relationship at the client, the holder's list kept by the kernel [nr-basic] [nr-same-update-order]") {
    for (const bool itemFirst : {false, true}) {
        Reset();
        const K::EntityId item = itemFirst ? kItem : kItem + 20;  // kItem < kHolder < kItem + 20
        Current().script = [item](K::ExclusiveWorld<>& world, const std::uint64_t tick) {
            if (tick != 5) return;
            Spawn(world, kHolder);
            Spawn(world, item);
            Put(world, item, kHolder, 2);
        };
        Rig rig(Options{});
        rig.RunTo(30);
        K::World& client = rig.Client();
        CHECK_MESSAGE((ItemOf(client, item) == TestItemIn{kHolder, 2}),
                      (itemFirst ? "[nr-same-update-order]" : "[nr-basic]") << " the item is in its holder at the client");
        CHECK_MESSAGE(HeldBy(client, kHolder) == std::set<K::EntityId>{item}, "the holder's list is the kernel's, from the source");
        CHECK(rig.Dropped(N::ReplicaDrop::RelationshipRejected) == 0);
        CHECK(rig.Dropped(N::ReplicaDrop::SpawnRejected) == 0);
        CHECK(rig.Dropped(N::ReplicaDrop::MissingTarget) == 0);
    }
}

TEST_CASE("relationship: an entity whose one replicated component is a relationship's source [nr-only-relationship]") {
    Reset();
    Current().script = [](K::ExclusiveWorld<>& world, const std::uint64_t tick) {
        if (tick == 5) Spawn(world, kHolder);
        if (tick == 8) (void)world.SpawnWithId(kItem, TestItemIn{kHolder, 1});
    };
    Rig rig(Options{});
    rig.RunTo(30);
    CHECK_MESSAGE((ItemOf(rig.Client(), kItem) == TestItemIn{kHolder, 1}), "[nr-only-relationship] spawned with its relationship");
    CHECK(rig.Dropped(N::ReplicaDrop::RelationshipRejected) == 0);
}

TEST_CASE("relationship: a move between holders is one step at the client, in one list at a time [nr-move]") {
    Reset();
    Current().script = [](K::ExclusiveWorld<>& world, const std::uint64_t tick) {
        if (tick == 5) {
            Spawn(world, kA);
            Spawn(world, kB);
            Spawn(world, kItem);
            Put(world, kItem, kA);
        }
        if (tick == 20) Put(world, kItem, kB);
        if (tick == 40) Put(world, kItem, kA, 3);
    };
    Rig rig(Options{});
    int notOnce = 0;
    rig.RunTo(70, [&] {
        if (rig.Client().Alive(kItem) && rig.Client().Get<TestItemIn>(kItem) != nullptr && Listings(rig.Client(), kItem) != 1) ++notOnce;
    });
    CHECK_MESSAGE((ItemOf(rig.Client(), kItem) == TestItemIn{kA, 3}), "[nr-move] the client has the server's last move");
    CHECK_MESSAGE(notOnce == 0, "[nr-move] the item is listed by one holder in every frame: " << notOnce);
    CHECK(rig.Dropped(N::ReplicaDrop::RelationshipRejected) == 0);
}

TEST_CASE("relationship: an item handed to a holder there while the old one leaves the Peer's sight [nr-move-old-leaves]") {
    for (const bool hideOld : {true, false}) {
        Reset();
        Current().script = [hideOld](K::ExclusiveWorld<>& world, const std::uint64_t tick) {
            if (tick == 5) {
                Spawn(world, kA);
                Spawn(world, kB);
                Spawn(world, kItem);
                Spawn(world, kChild);
                Put(world, kItem, kA);
                (void)world.Insert(kChild, K::ChildOf{kA});
            }
            if (tick == 20) {
                Put(world, kItem, kB);
                (void)world.Insert(kChild, K::ChildOf{kB});
                if (!hideOld) (void)world.Despawn(kA);
            }
        };
        Current().sight = [hideOld](K::ExclusiveWorld<>& world, const std::uint64_t tick) -> std::optional<N::PeerVisibility> {
            if (!hideOld || tick < 20) return std::nullopt;
            return Showing({kA}, world);
        };
        Rig rig(Options{});
        rig.RunTo(50);
        K::World& client = rig.Client();
        CHECK_MESSAGE((ItemOf(client, kItem) == TestItemIn{kB, 0}), "[nr-move-old-leaves] the item is in B at the client");
        CHECK_MESSAGE(ParentOf(client, kChild) == std::optional<K::EntityId>{kB}, "[nr-move-old-leaves] the child is B's, not despawned with A");
        CHECK_MESSAGE(!client.Alive(kA), "A is gone at the client");
        CHECK_MESSAGE(rig.Hooks(client).itemRemoved == rig.Hooks(rig.Server()).itemRemoved,
                      "[nr-move-old-leaves] the item's OnRemove ran as often as at the server: " << rig.Hooks(client).itemRemoved << " vs "
                                                                                                 << rig.Hooks(rig.Server()).itemRemoved);
        CHECK(rig.Dropped(N::ReplicaDrop::RelationshipRejected) == 0);
    }
}

TEST_CASE("relationship: the old holder leaves while the new one comes in the same update (B2) [nr-move-to-new-old-leaves]") {
    // Three ways: B spawned that tick; B coming into sight that tick; A despawned and a container Q spawned that tick.
    for (int way = 0; way < 3; ++way) {
        Reset();
        Current().script = [way](K::ExclusiveWorld<>& world, const std::uint64_t tick) {
            if (tick == 5) {
                Spawn(world, kA);
                Spawn(world, kItem);
                Spawn(world, kChild);
                Put(world, kItem, kA);
                (void)world.Insert(kChild, K::ChildOf{kA});
                if (way == 1) Spawn(world, kB);
            }
            if (tick == 20) {
                const K::EntityId next = way == 2 ? kQ : kB;
                if (way != 1) Spawn(world, next);
                Put(world, kItem, next);
                (void)world.Insert(kChild, K::ChildOf{next});
                if (way == 2) (void)world.Despawn(kA);
            }
        };
        Current().sight = [way](K::ExclusiveWorld<>& world, const std::uint64_t tick) -> std::optional<N::PeerVisibility> {
            if (way == 2) return std::nullopt;
            if (tick < 20) return way == 1 ? std::optional<N::PeerVisibility>(Showing({kB}, world)) : std::nullopt;
            return Showing({kA}, world);
        };
        Rig rig(Options{});
        rig.RunTo(50);
        K::World& client = rig.Client();
        const K::EntityId next = way == 2 ? kQ : kB;
        CHECK_MESSAGE((ItemOf(client, kItem) == TestItemIn{next, 0}), "[nr-move-to-new-old-leaves] way " << way << ": the item is in its new holder");
        CHECK_MESSAGE(ParentOf(client, kChild) == std::optional<K::EntityId>{next},
                      "[nr-move-to-new-old-leaves] way " << way << ": the child moved, not despawned with its old parent");
        CHECK(!client.Alive(kA));
        CHECK(rig.Dropped(N::ReplicaDrop::RelationshipRejected) == 0);
        CHECK(rig.Dropped(N::ReplicaDrop::SpawnRejected) == 0);
    }
}

TEST_CASE("relationship: two seats of a One relationship swap in one update [nr-seat-swap]") {
    Reset();
    constexpr K::EntityId kX = 300'200, kY = 300'210;
    Current().script = [](K::ExclusiveWorld<>& world, const std::uint64_t tick) {
        if (tick == 5) {
            Spawn(world, kX);
            Spawn(world, kY);
            Spawn(world, kSeat1);
            Spawn(world, kSeat2);
            (void)world.Insert(kSeat1, TestSeat{kX});
            (void)world.Insert(kSeat2, TestSeat{kY});
        }
        if (tick == 20) {
            (void)world.Remove<TestSeat>(kSeat2);
            (void)world.Insert(kSeat1, TestSeat{kY});
            (void)world.Insert(kSeat2, TestSeat{kX});
        }
    };
    Rig rig(Options{});
    rig.RunTo(50);
    K::World& client = rig.Client();
    CHECK_MESSAGE(client.Get<TestSeat>(kSeat1) != nullptr, "[nr-seat-swap] seat 1 keeps a vehicle");
    CHECK_MESSAGE(client.Get<TestSeat>(kSeat2) != nullptr, "[nr-seat-swap] seat 2 keeps a vehicle");
    if (client.Get<TestSeat>(kSeat1) && client.Get<TestSeat>(kSeat2)) {
        CHECK((client.Get<TestSeat>(kSeat1)->vehicle == kY && client.Get<TestSeat>(kSeat2)->vehicle == kX));
    }
    std::uint64_t displaced = 0;
    for (const K::RejectedRelationship& rejected : client.Diagnostics<K::RejectedRelationship>()) {
        displaced += rejected.reason == K::RelationshipRejectReason::Displaced ? 1 : 0;
    }
    CHECK_MESSAGE(displaced == 0, "[nr-seat-swap] no seat displaced at the client: " << displaced);
}

TEST_CASE("relationship: a follower goes and comes with its holder [nr-follow-hidden] [nr-follow-wins] [nr-follow-everything]") {
    for (int way = 0; way < 3; ++way) {
        Reset();
        Current().script = [](K::ExclusiveWorld<>& world, const std::uint64_t tick) {
            if (tick == 5) {
                Spawn(world, kHolder);
                Spawn(world, kItem);
                Put(world, kItem, kHolder);
            }
        };
        // way 0: the holder hidden in [20, 40), the item in the Peer's list; way 1: the same, only the item listed
        // (Q-A1 (i)); way 2: everything seen.
        Current().sight = [way](K::ExclusiveWorld<>& world, const std::uint64_t tick) -> std::optional<N::PeerVisibility> {
            if (way == 2 || tick < 20 || tick >= 40) return std::nullopt;
            N::PeerVisibility visibility = Showing({kHolder}, world);
            if (way == 1) {
                visibility.entities.clear();
                visibility.Show(kItem);
            }
            return visibility;
        };
        Rig rig(Options{.item = FollowOnly()});
        // While hidden: the client has applied the structure of tick 20 or later, and the server has not reached 40
        // (where the holder is seen again), so no later structure can have reached it.
        bool itemWhileHidden = false, holderWhileHidden = false, bothAlways = true;
        int framesHidden = 0;
        rig.RunTo(70, [&] {
            if (rig.Replica().appliedStructureTick.value_or(0) >= 20 && rig.ServerTick() < 40) {
                ++framesHidden;
                itemWhileHidden |= rig.Client().Alive(kItem);
                holderWhileHidden |= rig.Client().Alive(kHolder);
            }
            if (rig.ServerTick() >= 15) bothAlways &= rig.Client().Alive(kItem) && rig.Client().Alive(kHolder);
        });
        if (way < 2) {
            CHECK_MESSAGE(framesHidden > 10, "frames observed while the holder is hidden: " << framesHidden);
            CHECK_MESSAGE(!holderWhileHidden, "the hidden holder is not at the client");
            CHECK_MESSAGE(!itemWhileHidden, (way == 0 ? "[nr-follow-hidden]" : "[nr-follow-wins]") << " the item is not there while its holder is not");
        } else {
            CHECK_MESSAGE(bothAlways, "[nr-follow-everything] everything seen: both there in every frame");
        }
        CHECK_MESSAGE((ItemOf(rig.Client(), kItem) == TestItemIn{kHolder, 0}), "both back together, the item in its holder");
        CHECK(rig.Dropped(N::ReplicaDrop::RelationshipRejected) == 0);
    }
}

TEST_CASE("relationship: following up two levels to the root [nr-follow-chain]") {
    Reset();
    Current().script = [](K::ExclusiveWorld<>& world, const std::uint64_t tick) {
        if (tick == 5) {
            Spawn(world, kHolder);
            Spawn(world, kBox);
            Spawn(world, kAmmo);
            Put(world, kBox, kHolder);
            Put(world, kAmmo, kBox);
        }
    };
    Current().sight = [](K::ExclusiveWorld<>& world, const std::uint64_t tick) -> std::optional<N::PeerVisibility> {
        if (tick < 20 || tick >= 40) return std::nullopt;
        return Showing({kHolder}, world);
    };
    Rig rig(Options{.item = FollowOnly()});
    bool anyWhileHidden = false;
    int framesHidden = 0;
    rig.RunTo(70, [&] {
        if (rig.Replica().appliedStructureTick.value_or(0) >= 20 && rig.ServerTick() < 40) {
            ++framesHidden;
            anyWhileHidden |= rig.Client().Alive(kBox) || rig.Client().Alive(kAmmo);
        }
    });
    CHECK_MESSAGE(framesHidden > 10, "frames observed while the root is hidden: " << framesHidden);
    CHECK_MESSAGE(!anyWhileHidden, "[nr-follow-chain] the box and the ammo are not there while the root is not");
    CHECK_MESSAGE((ItemOf(rig.Client(), kAmmo) == TestItemIn{kBox, 0}), "[nr-follow-chain] back: the ammo in the box");
    CHECK((ItemOf(rig.Client(), kBox) == TestItemIn{kHolder, 0}));
}

TEST_CASE("relationship: two followed relationships, one root seen and one not [nr-follow-two-kinds]") {
    Reset();
    Current().script = [](K::ExclusiveWorld<>& world, const std::uint64_t tick) {
        if (tick == 5) {
            Spawn(world, kA);
            Spawn(world, kB);
            Spawn(world, kItem);
            Put(world, kItem, kB);
            (void)world.Insert(kItem, K::ChildOf{kA});
        }
    };
    // B, not seen, is the item's holder (Detach), so the item is not taken away with B at the client: only following
    // removes it.
    Current().sight = [](K::ExclusiveWorld<>& world, const std::uint64_t tick) -> std::optional<N::PeerVisibility> {
        if (tick < 20) return std::nullopt;
        return Showing({kB}, world);
    };
    Rig rig(Options{.item = FollowOnly(), .child = FollowOnly()});
    rig.RunTo(19);
    CHECK_MESSAGE(rig.Client().Alive(kItem), "both roots seen: the item is there");
    rig.RunTo(50);
    CHECK_MESSAGE(!rig.Client().Alive(kItem), "[nr-follow-two-kinds] every root must be seen: the item is not sent");
    CHECK(rig.Client().Alive(kA));
}

TEST_CASE("relationship: a cycle of followed relationships has its own visibility, counted once [nr-follow-cycle]") {
    Reset();
    constexpr K::EntityId kX = 300'300;
    Current().script = [](K::ExclusiveWorld<>& world, const std::uint64_t tick) {
        if (tick == 5) {
            Spawn(world, kA);
            Spawn(world, kB);
            Spawn(world, kX);
            Put(world, kA, kB);
            Put(world, kB, kA);
            Put(world, kX, kA);
        }
    };
    Current().sight = [](K::ExclusiveWorld<>& world, const std::uint64_t tick) -> std::optional<N::PeerVisibility> {
        if (tick < 20) return std::nullopt;
        return Showing({kB}, world);
    };
    // A points at B, not seen: A goes without its relationship (the author's (a)).
    Rig rig(Options{.item = FollowOnly()});
    rig.RunTo(50);
    CHECK_MESSAGE(rig.Client().Alive(kA), "[nr-follow-cycle] A on the cycle: its own visibility, seen");
    CHECK_MESSAGE(!rig.Client().Alive(kB), "[nr-follow-cycle] B on the cycle: its own visibility, not seen");
    CHECK_MESSAGE(rig.Client().Alive(kX), "[nr-follow-cycle] X following the cycle: its own visibility, seen");
    REQUIRE(rig.Ledger() != nullptr);
    CHECK_MESSAGE(rig.Ledger()->followCycles == 1, "[nr-follow-cycle] counted the tick it was first seen: " << rig.Ledger()->followCycles);
}

TEST_CASE("relationship: relationships that point at each other, not followed, give one answer every tick [nr-cycle-own-stable]") {
    Reset();
    // B (the smaller id) is in A and sits in C; A is in B. C is not seen: B is withheld (its seat's vehicle is not
    // there), so A is too (its holder is not there). The answer does not depend on what was sent the tick before.
    constexpr K::EntityId kCycleB = 300'400, kCycleA = 300'410, kCycleC = 300'420;
    Current().script = [](K::ExclusiveWorld<>& world, const std::uint64_t tick) {
        if (tick != 5) return;
        Spawn(world, kCycleB);
        Spawn(world, kCycleA);
        Spawn(world, kCycleC);
        Put(world, kCycleB, kCycleA);
        Put(world, kCycleA, kCycleB);
        (void)world.Insert(kCycleB, TestSeat{kCycleC});
    };
    Current().sight = [](K::ExclusiveWorld<>& world, const std::uint64_t) -> std::optional<N::PeerVisibility> {
        return Showing({kCycleC}, world);
    };
    Rig rig(Options{});
    rig.RunTo(20);
    REQUIRE(rig.Ledger() != nullptr);
    const std::uint64_t before = rig.Ledger()->structuresSent;
    bool aEver = false;
    rig.RunTo(60, [&] { aEver |= rig.Client().Alive(kCycleA) || rig.Client().Alive(kCycleB); });
    CHECK_MESSAGE(!aEver, "[nr-cycle-own-stable] neither is at the client");
    CHECK_MESSAGE(rig.Ledger()->structuresSent == before, "[nr-cycle-own-stable] no structure goes in 40 quiet ticks: "
                                                              << rig.Ledger()->structuresSent - before);
    CHECK(rig.Dropped(N::ReplicaDrop::RelationshipRejected) == 0);
}

TEST_CASE("relationship: an item dropped is judged by its own visibility from that tick, not removed and made again [nr-follow-drop]") {
    for (const bool seenAfter : {true, false}) {
        Reset();
        Current().script = [](K::ExclusiveWorld<>& world, const std::uint64_t tick) {
            if (tick == 5) {
                Spawn(world, kHolder);
                Spawn(world, kItem);
                Put(world, kItem, kHolder);
            }
            if (tick == 20) (void)world.Remove<TestItemIn>(kItem);
        };
        Current().sight = [seenAfter](K::ExclusiveWorld<>& world, const std::uint64_t tick) -> std::optional<N::PeerVisibility> {
            if (seenAfter || tick < 20) return std::nullopt;
            return Showing({kItem}, world);
        };
        Rig rig(Options{.item = Follow()});
        rig.RunTo(50);
        K::World& client = rig.Client();
        CHECK_MESSAGE(client.Alive(kItem) == seenAfter, "[nr-follow-drop] dropped: there exactly when its own rule sees it");
        if (seenAfter) {
            CHECK_MESSAGE(client.Get<TestItemIn>(kItem) == nullptr, "[nr-follow-drop] it is in no holder");
            CHECK_MESSAGE(rig.Hooks(client).itemAdded == 1, "[nr-follow-drop] not made again (one OnAdd): " << rig.Hooks(client).itemAdded);
        }
    }
}

TEST_CASE("relationship: a Placed entity that follows a root not seen is hidden, not stripped [nr-follow-placed]") {
    Reset();
    Current().script = [](K::ExclusiveWorld<>& world, const std::uint64_t tick) {
        if (tick == 5) {
            Spawn(world, kHolder);
            Put(world, kDoor, kHolder);
        }
    };
    Current().sight = [](K::ExclusiveWorld<>& world, const std::uint64_t tick) -> std::optional<N::PeerVisibility> {
        if (tick < 20) return std::nullopt;
        return Showing({kHolder}, world);
    };
    Options options{.item = Follow()};
    Rig rig(options);
    // The door is put in at both ends before the first step.
    for (K::World* world : {&rig.Server(), &rig.Client()}) {
        world->Insert(kDoor, N::Placed{});
        world->Insert(kDoor, Position{7, 7});
    }
    rig.RunTo(50);
    CHECK_MESSAGE(rig.Replica().hides >= 1, "[nr-follow-placed] the door is hidden at the client: " << rig.Replica().hides);
    CHECK_MESSAGE(rig.Client().Alive(kDoor), "the door stays at the client");
    CHECK_MESSAGE(rig.Client().Get<N::NotReceiving>(kDoor) != nullptr, "[nr-follow-placed] it carries NotReceiving");
}

TEST_CASE("relationship: a follower's private component follows its own ShowPrivate [nr-follow-private]") {
    Reset();
    Current().script = [](K::ExclusiveWorld<>& world, const std::uint64_t tick) {
        if (tick == 5) {
            Spawn(world, kHolder);
            Spawn(world, kItem);
            Put(world, kItem, kHolder);
            (void)world.Insert(kItem, Secret{4});
            (void)world.Insert(kHolder, Secret{5});
        }
    };
    Current().sight = [](K::ExclusiveWorld<>& world, const std::uint64_t) -> std::optional<N::PeerVisibility> {
        N::PeerVisibility visibility = Showing({}, world);
        visibility.ShowPrivate<Secret>(kHolder);
        return visibility;
    };
    Rig rig(Options{.item = Follow()});
    rig.RunTo(40);
    CHECK(rig.Client().Alive(kItem));
    CHECK_MESSAGE(rig.Client().Get<Secret>(kHolder) != nullptr, "the holder's private component is shown");
    CHECK_MESSAGE(rig.Client().Get<Secret>(kItem) == nullptr, "[nr-follow-private] the item's is not: its own ShowPrivate");
}

TEST_CASE("relationship: a followed relationship the Peer is not shown (private) does not make its entity seen [nr-follow-private-source]") {
    Reset();
    Current().script = [](K::ExclusiveWorld<>& world, const std::uint64_t tick) {
        if (tick == 5) {
            Spawn(world, kA);
            Spawn(world, kHolder);
            Spawn(world, kItem);
            Put(world, kItem, kHolder);
        }
    };
    // Only A is seen; the item's relationship is private and not shown.
    Current().sight = [](K::ExclusiveWorld<>& world, const std::uint64_t) -> std::optional<N::PeerVisibility> {
        return Showing({kHolder, kItem}, world);
    };
    Rig rig(Options{.item = N::ReplicateOptions{.privateComponent = true, .visibility = N::RelationshipVisibility::FollowTarget}});
    bool itemEver = false;
    rig.RunTo(40, [&] { itemEver |= rig.Client().Alive(kItem); });
    CHECK_MESSAGE(rig.Client().Alive(kA), "A, seen, is there");
    CHECK_MESSAGE(!rig.Client().Alive(kHolder), "the holder is not seen");
    CHECK_MESSAGE(!itemEver, "[nr-follow-private-source] the item, not seen, its relationship not shown, is never sent");
}

// I4-net N1 (i4-net declaration 4, 8.1): the author hides an entity that follows its holder, in both modes. Hidden
// keeps it and what follows it away; shown still does not make it come before its holder (Q-A1 (i)).
namespace {

// A PeerVisibility that sees every entity of the World (whitelist: each one shown; everything: none listed) except
// the hidden ones.
N::PeerVisibility Hiding(std::initializer_list<K::EntityId> hidden, const bool everything, K::ExclusiveWorld<>& world) {
    N::PeerVisibility visibility;
    visibility.everything = everything;
    if (!everything) {
        for (const K::EntityId id : world.Entities()) visibility.Show(id);
    }
    for (const K::EntityId id : hidden) visibility.Hide(id);
    return visibility;
}

} // namespace

TEST_CASE("relationship: a follower the author hides is not sent, shown again it comes back [nr-hide-follower]") {
    for (const bool everything : {false, true}) {
        Reset();
        Current().script = [](K::ExclusiveWorld<>& world, const std::uint64_t tick) {
            if (tick == 5) {
                Spawn(world, kHolder);
                Spawn(world, kItem);
                Put(world, kItem, kHolder);
            }
        };
        // Hidden in [20, 40); from 40 hidden and then shown in the same build (the later call wins). Observed while the
        // server's tick is in [25, 40): the structure of 20 has reached the client by then.
        Current().sight = [everything](K::ExclusiveWorld<>& world, const std::uint64_t tick) -> std::optional<N::PeerVisibility> {
            if (tick < 20) return Hiding({}, everything, world);
            N::PeerVisibility visibility = Hiding({kItem}, everything, world);
            if (tick >= 40) visibility.Show(kItem);
            return visibility;
        };
        Rig rig(Options{.item = FollowOnly()});
        rig.RunTo(19);
        REQUIRE(rig.Client().Alive(kItem));
        bool itemWhileHidden = false, holderAlways = true;
        int framesHidden = 0;
        rig.RunTo(70, [&] {
            if (rig.ServerTick() >= 25 && rig.ServerTick() < 40) {
                ++framesHidden;
                itemWhileHidden |= rig.Client().Alive(kItem);
                holderAlways &= rig.Client().Alive(kHolder);
            }
        });
        INFO("everything " << everything);
        CHECK_MESSAGE(framesHidden > 10, "frames observed while the item is hidden: " << framesHidden);
        CHECK_MESSAGE(!itemWhileHidden, "[nr-hide-follower] the hidden follower is not at the client");
        CHECK_MESSAGE(holderAlways, "[nr-hide-follower] its holder stays");
        CHECK_MESSAGE((ItemOf(rig.Client(), kItem) == TestItemIn{kHolder, 0}),
                      "[nr-hide-follower] shown again: back under the same id, in its holder");
        CHECK(rig.Dropped(N::ReplicaDrop::RelationshipRejected) == 0);
    }
}

TEST_CASE("relationship: hiding a follower takes what follows it too; hiding the inner one keeps the outer [nr-hide-nested] [nr-hide-inner]") {
    for (const bool inner : {false, true}) {
        Reset();
        // The ammo in the box, the box in the holder.
        Current().script = [](K::ExclusiveWorld<>& world, const std::uint64_t tick) {
            if (tick == 5) {
                Spawn(world, kHolder);
                Spawn(world, kBox);
                Spawn(world, kAmmo);
                Put(world, kBox, kHolder);
                Put(world, kAmmo, kBox);
            }
        };
        Current().sight = [inner](K::ExclusiveWorld<>& world, const std::uint64_t tick) -> std::optional<N::PeerVisibility> {
            if (tick < 20 || tick >= 40) return Hiding({}, true, world);
            return Hiding({inner ? kAmmo : kBox}, true, world);
        };
        Rig rig(Options{.item = FollowOnly()});
        bool boxWhileHidden = false, ammoWhileHidden = false, holderAlways = true, boxAlways = true;
        int framesHidden = 0;
        rig.RunTo(70, [&] {
            if (rig.ServerTick() >= 25 && rig.ServerTick() < 40) {
                ++framesHidden;
                boxWhileHidden |= rig.Client().Alive(kBox);
                ammoWhileHidden |= rig.Client().Alive(kAmmo);
                holderAlways &= rig.Client().Alive(kHolder);
                boxAlways &= rig.Client().Alive(kBox);
            }
        });
        CHECK_MESSAGE(framesHidden > 10, "frames observed while hidden: " << framesHidden);
        CHECK(holderAlways);
        if (inner) {
            CHECK_MESSAGE(!ammoWhileHidden, "[nr-hide-inner] the hidden ammo is not at the client");
            CHECK_MESSAGE(boxAlways, "[nr-hide-inner] the box it is in stays");
        } else {
            CHECK_MESSAGE(!boxWhileHidden, "[nr-hide-nested] the hidden box is not at the client");
            CHECK_MESSAGE(!ammoWhileHidden, "[nr-hide-nested] the ammo in it is not either");
        }
        CHECK_MESSAGE((ItemOf(rig.Client(), kAmmo) == TestItemIn{kBox, 0}), "back together: the ammo in the box");
        CHECK((ItemOf(rig.Client(), kBox) == TestItemIn{kHolder, 0}));
        CHECK(rig.Dropped(N::ReplicaDrop::RelationshipRejected) == 0);
    }
}

TEST_CASE("relationship: a shown follower whose holder is hidden is not sent [nr-hide-show-holder-hidden]") {
    Reset();
    Current().script = [](K::ExclusiveWorld<>& world, const std::uint64_t tick) {
        if (tick == 5) {
            Spawn(world, kHolder);
            Spawn(world, kItem);
            Put(world, kItem, kHolder);
        }
    };
    Current().sight = [](K::ExclusiveWorld<>& world, const std::uint64_t tick) -> std::optional<N::PeerVisibility> {
        N::PeerVisibility visibility = Hiding(tick >= 20 ? std::initializer_list<K::EntityId>{kHolder} : std::initializer_list<K::EntityId>{}, true, world);
        visibility.Show(kItem);
        return visibility;
    };
    Rig rig(Options{.item = FollowOnly()});
    rig.RunTo(19);
    REQUIRE(rig.Client().Alive(kItem));
    bool itemLater = false;
    rig.RunTo(50, [&] {
        if (rig.ServerTick() >= 25) itemLater |= rig.Client().Alive(kItem);
    });
    CHECK_MESSAGE(!rig.Client().Alive(kHolder), "the hidden holder is not at the client");
    CHECK_MESSAGE(!itemLater, "[nr-hide-show-holder-hidden] shown, its holder hidden: the item is not sent (Q-A1 (i))");
}

TEST_CASE("relationship: a source that is not a follower, pointing at a hidden follower, is withheld [nr-hide-withholds]") {
    Reset();
    // The item follows the holder; A sits in the item (TestSeat, not followed, withheld whole when its target is
    // not there).
    Current().script = [](K::ExclusiveWorld<>& world, const std::uint64_t tick) {
        if (tick == 5) {
            Spawn(world, kHolder);
            Spawn(world, kItem);
            Spawn(world, kA);
            Put(world, kItem, kHolder);
            (void)world.Insert(kA, TestSeat{kItem});
        }
    };
    Current().sight = [](K::ExclusiveWorld<>& world, const std::uint64_t tick) -> std::optional<N::PeerVisibility> {
        if (tick < 20 || tick >= 40) return Hiding({}, true, world);
        return Hiding({kItem}, true, world);
    };
    Rig rig(Options{.item = FollowOnly()});
    rig.RunTo(19);
    REQUIRE(rig.Client().Alive(kA));
    bool aWhileHidden = false;
    rig.RunTo(35, [&] {
        if (rig.ServerTick() >= 25) aWhileHidden |= rig.Client().Alive(kA);
    });
    CHECK_MESSAGE(!aWhileHidden, "[nr-hide-withholds] A, its target hidden, is withheld whole");
    REQUIRE(rig.Ledger() != nullptr);
    CHECK_MESSAGE(rig.Ledger()->relationshipsWithheld == 1, "[nr-hide-withholds] counted once: " << rig.Ledger()->relationshipsWithheld);
    rig.RunTo(70);
    CHECK_MESSAGE(rig.Client().Alive(kA), "the item shown again: A back");
    CHECK(rig.Dropped(N::ReplicaDrop::RelationshipRejected) == 0);
}

TEST_CASE("relationship: a Placed follower the author hides is hidden, not stripped [nr-hide-placed]") {
    Reset();
    Current().script = [](K::ExclusiveWorld<>& world, const std::uint64_t tick) {
        if (tick == 5) {
            Spawn(world, kHolder);
            Put(world, kDoor, kHolder);
        }
    };
    Current().sight = [](K::ExclusiveWorld<>& world, const std::uint64_t tick) -> std::optional<N::PeerVisibility> {
        if (tick < 20) return Hiding({}, true, world);
        return Hiding({kDoor}, true, world);
    };
    Rig rig(Options{.item = Follow()});
    for (K::World* world : {&rig.Server(), &rig.Client()}) {
        world->Insert(kDoor, N::Placed{});
        world->Insert(kDoor, Position{7, 7});
    }
    rig.RunTo(50);
    CHECK_MESSAGE(rig.Replica().hides >= 1, "[nr-hide-placed] the door is hidden at the client: " << rig.Replica().hides);
    CHECK_MESSAGE(rig.Client().Alive(kDoor), "[nr-hide-placed] the door stays at the client");
    CHECK_MESSAGE(rig.Client().Get<N::NotReceiving>(kDoor) != nullptr, "[nr-hide-placed] it carries NotReceiving");
    CHECK_MESSAGE(rig.Client().Alive(kHolder), "its holder stays");
}

TEST_CASE("relationship: an entity on a cycle of followed relationships the author hides is not sent [nr-hide-cycle]") {
    Reset();
    constexpr K::EntityId kX = 300'300;
    Current().script = [](K::ExclusiveWorld<>& world, const std::uint64_t tick) {
        if (tick == 5) {
            Spawn(world, kA);
            Spawn(world, kB);
            Spawn(world, kX);
            Put(world, kA, kB);
            Put(world, kB, kA);
            Put(world, kX, kA);
        }
    };
    Current().sight = [](K::ExclusiveWorld<>& world, const std::uint64_t tick) -> std::optional<N::PeerVisibility> {
        if (tick < 20) return Hiding({}, true, world);
        return Hiding({kA}, true, world);
    };
    Rig rig(Options{.item = FollowOnly()});
    rig.RunTo(19);
    REQUIRE(rig.Client().Alive(kA));
    rig.RunTo(50);
    CHECK_MESSAGE(!rig.Client().Alive(kA), "[nr-hide-cycle] A on the cycle, hidden: not sent");
    CHECK_MESSAGE(rig.Client().Alive(kB), "[nr-hide-cycle] B on the cycle: its own visibility, seen");
    CHECK_MESSAGE(rig.Client().Alive(kX), "[nr-hide-cycle] X following the cycle: its own visibility, seen");
}

namespace {

// What the server sends over a run (bytes counted per datagram, each replication message's bytes from its head): a
// run with no Hide must send exactly what the program before N1 sent.
struct Sent {
    std::uint64_t hash = 14695981039346656037ULL;
    std::uint64_t bytes = 0;
    void Fold(const std::byte value) {
        hash ^= std::to_integer<std::uint8_t>(value);
        hash *= 1099511628211ULL;
    }
    void Fold(const std::uint32_t value) {
        for (int i = 0; i < 4; ++i) Fold(static_cast<std::byte>((value >> (8 * i)) & 0xFFu));
    }
};

// Taken from the program before N1 (the branch at bbde6236, gyo2 00ea7671, with this test added) on macOS x64, then
// taken again when every client World came to ask for its server World with a resync, the server sending a Peer
// nothing before (the World generation gate, explicit resync; the join one round trip later): the program before it
// (370488c04) still sent the bytes taken before N1. Taken again with the World transition protocol (revision 2: each
// Peer is told its server World on the structure channel, the resync carries the client World's facts, the accept no
// longer does): the program before it (e04c572d8) still sent the bytes above. The bytes counted do not depend on the
// client's random seed: the datagram sizes, and each message from its head.
constexpr std::uint64_t kSentBefore[3] = {1464040410275945377ULL, 7823153707982888119ULL, 7823153707982888119ULL};

Sent RunWithoutHide(const int way, const std::uint32_t spawnBytes = 0) {
    Reset();
    Current().script = [](K::ExclusiveWorld<>& world, const std::uint64_t tick) {
        if (tick == 5) {
            Spawn(world, kHolder);
            Spawn(world, kItem, 1);
            Spawn(world, kBox, 2);
            Spawn(world, kAmmo, 3);
            Spawn(world, kA, 4);
            Put(world, kItem, kHolder);
            Put(world, kBox, kHolder, 1);
            Put(world, kAmmo, kBox);
            Put(world, kDoor, kHolder, 2);
        }
        if (tick == 30) Put(world, kItem, kA);
        if (tick == 45) (void)world.Remove<TestItemIn>(kBox);
    };
    // way 0: a whitelist (A not shown over [20, 50)); way 1: everything; way 2: no PeerVisibility.
    Current().sight = [way](K::ExclusiveWorld<>& world, const std::uint64_t tick) -> std::optional<N::PeerVisibility> {
        if (way == 2) return std::nullopt;
        if (way == 1) return N::PeerVisibility{};
        return Showing(tick >= 20 && tick < 50 ? std::initializer_list<K::EntityId>{kA} : std::initializer_list<K::EntityId>{}, world);
    };
    Rig rig(Options{.item = Follow(), .spawnBytes = spawnBytes});
    for (K::World* world : {&rig.Server(), &rig.Client()}) {
        world->Insert(kDoor, N::Placed{});
        world->Insert(kDoor, Position{7, 7});
    }
    Sent sent;
    std::uint32_t lastTick = 0;
    rig.tap->edit = [&](std::vector<std::byte>& datagram) {
        sent.bytes += datagram.size();
        sent.Fold(static_cast<std::uint32_t>(datagram.size()));
        for (std::uint32_t tick = lastTick; tick <= lastTick + 2; ++tick) {
            std::size_t at = FindMessage(datagram, 1, tick);
            if (at == std::string::npos) at = FindMessage(datagram, 5, tick);
            if (at == std::string::npos) continue;
            for (std::size_t i = at; i < datagram.size(); ++i) sent.Fold(datagram[i]);
            break;
        }
        return true;
    };
    rig.RunTo(80, [&] { lastTick = static_cast<std::uint32_t>(rig.ServerTick()); });
    rig.tap->edit = {};
    Reset();
    return sent;
}

} // namespace

TEST_CASE("relationship: without Hide every Peer is sent what it was sent before N1 [nr-hide-none-same]") {
    for (int way = 0; way < 3; ++way) {
        const Sent sent = RunWithoutHide(way);
        MESSAGE("way " << way << ": " << sent.bytes << " bytes, hash " << sent.hash);
        CHECK_MESSAGE(sent.hash == kSentBefore[way], "[nr-hide-none-same] way " << way << ": the same bytes as before N1");
    }
}

TEST_CASE("relationship: a hidden Placed child stays when its parent leaves the Peer's sight [nr-placed-hidden-child]") {
    // way 0: the door and its parent hidden in the same tick; way 1: the door hidden first, its parent later.
    for (int way = 0; way < 2; ++way) {
        Reset();
        Current().script = [](K::ExclusiveWorld<>& world, const std::uint64_t tick) {
            if (tick == 5) {
                Spawn(world, kHolder);
                (void)world.Insert(kDoor, K::ChildOf{kHolder});
            }
        };
        Current().sight = [way](K::ExclusiveWorld<>& world, const std::uint64_t tick) -> std::optional<N::PeerVisibility> {
            if (tick < 20 || tick >= 40) return std::nullopt;
            if (way == 1 && tick < 25) return Showing({kDoor}, world);
            return Showing({kDoor, kHolder}, world);
        };
        Rig rig(Options{});
        for (K::World* world : {&rig.Server(), &rig.Client()}) {
            world->Insert(kDoor, N::Placed{});
            world->Insert(kDoor, Position{7, 7});
        }
        rig.RunTo(19);
        REQUIRE(ParentOf(rig.Client(), kDoor) == std::optional<K::EntityId>{kHolder});
        bool doorLost = false;
        rig.RunTo(70, [&] { doorLost |= !rig.Client().Alive(kDoor); });
        INFO("way " << way);
        CHECK_MESSAGE(!doorLost, "[nr-placed-hidden-child] the Placed door is never despawned at the client");
        CHECK_MESSAGE(ParentOf(rig.Client(), kDoor) == std::optional<K::EntityId>{kHolder}, "[nr-placed-hidden-child] seen again: back on its parent");
        CHECK(rig.Dropped(N::ReplicaDrop::MissingTarget) == 0);
    }
}

TEST_CASE("relationship: a source whose target is not at the client is withheld, whole or alone [nr-withhold-entity] [nr-withhold-component]") {
    for (const bool whole : {true, false}) {
        Reset();
        Current().script = [](K::ExclusiveWorld<>& world, const std::uint64_t tick) {
            if (tick == 5) {
                Spawn(world, kHolder);
                Spawn(world, kItem);
                Put(world, kItem, kHolder);
            }
        };
        Current().sight = [](K::ExclusiveWorld<>& world, const std::uint64_t tick) -> std::optional<N::PeerVisibility> {
            if (tick >= 40) return std::nullopt;
            return Showing({kHolder}, world);
        };
        Rig rig(Options{.item = whole ? N::ReplicateOptions{} : WithholdComponent()});
        bool itemThere = false, looseThere = false;
        rig.RunTo(35, [&] {
            itemThere |= rig.Client().Alive(kItem);
            looseThere |= rig.Client().Alive(kItem) && rig.Client().Get<TestItemIn>(kItem) == nullptr;
        });
        if (whole) {
            CHECK_MESSAGE(!itemThere, "[nr-withhold-entity] the item is not at the client while its holder is not");
        } else {
            CHECK_MESSAGE(looseThere, "[nr-withhold-component] the item is there without its relationship");
        }
        REQUIRE(rig.Ledger() != nullptr);
        const std::uint64_t counted = whole ? rig.Ledger()->relationshipsWithheld : rig.Ledger()->componentsWithheld;
        CHECK_MESSAGE(counted == 1, "withheld counted once: " << counted);
        rig.RunTo(70);
        CHECK_MESSAGE((ItemOf(rig.Client(), kItem) == TestItemIn{kHolder, 0}), "the holder back: the item and its relationship with it");
        CHECK(rig.Dropped(N::ReplicaDrop::RelationshipRejected) == 0);
    }
}

TEST_CASE("relationship: a ChildOf whose parent is not seen, the author's (a) [nr-childof-parent-hidden]") {
    Reset();
    Current().script = [](K::ExclusiveWorld<>& world, const std::uint64_t tick) {
        if (tick == 5) {
            Spawn(world, kA);
            Spawn(world, kChild);
            (void)world.Insert(kChild, K::ChildOf{kA});
        }
    };
    Current().sight = [](K::ExclusiveWorld<>& world, const std::uint64_t tick) -> std::optional<N::PeerVisibility> {
        if (tick >= 40) return std::nullopt;
        return Showing({kA}, world);
    };
    Rig rig(Options{.child = WithholdComponent()});
    rig.RunTo(35);
    CHECK_MESSAGE(rig.Client().Alive(kChild), "[nr-childof-parent-hidden] the child is there");
    CHECK_MESSAGE(rig.Client().Get<K::ChildOf>(kChild) == nullptr, "[nr-childof-parent-hidden] without ChildOf");
    rig.RunTo(70);
    CHECK_MESSAGE(ParentOf(rig.Client(), kChild) == std::optional<K::EntityId>{kA}, "the parent back: ChildOf back");
}

TEST_CASE("relationship: a target whose components are all private and not shown is not at the client [nr-target-private-only]") {
    Reset();
    Current().script = [](K::ExclusiveWorld<>& world, const std::uint64_t tick) {
        if (tick == 5) {
            (void)world.SpawnWithId(kHolder, Secret{1});
            Spawn(world, kItem);
            Put(world, kItem, kHolder);
        }
    };
    Rig rig(Options{});
    rig.RunTo(40);
    CHECK_MESSAGE(!rig.Client().Alive(kHolder), "the holder has nothing this Peer is shown");
    CHECK_MESSAGE(!rig.Client().Alive(kItem), "[nr-target-private-only] the item is withheld (its target is not there)");
    CHECK(rig.Dropped(N::ReplicaDrop::RelationshipRejected) == 0);
}

TEST_CASE("relationship: a despawned holder: Detach keeps the item, Despawn takes the child [nr-target-despawn-detach] [nr-target-despawn-linked]") {
    Reset();
    Current().script = [](K::ExclusiveWorld<>& world, const std::uint64_t tick) {
        if (tick == 5) {
            Spawn(world, kHolder);
            Spawn(world, kItem);
            Spawn(world, kChild);
            Put(world, kItem, kHolder);
            (void)world.Insert(kChild, K::ChildOf{kHolder});
        }
        if (tick == 20) (void)world.Despawn(kHolder);
    };
    Rig rig(Options{});
    rig.RunTo(50);
    K::World& client = rig.Client();
    CHECK_MESSAGE(client.Alive(kItem), "[nr-target-despawn-detach] the item stays");
    CHECK_MESSAGE(client.Get<TestItemIn>(kItem) == nullptr, "[nr-target-despawn-detach] without its relationship");
    CHECK(!client.Alive(kHolder));
    CHECK_MESSAGE(!client.Alive(kChild), "[nr-target-despawn-linked] the child went with its parent, at both ends");
    CHECK(!rig.Server().Alive(kChild));
    CHECK(rig.Dropped(N::ReplicaDrop::MissingTarget) == 0);
    CHECK(rig.Dropped(N::ReplicaDrop::RelationshipRejected) == 0);
}

TEST_CASE("relationship: a Placed target not seen, and a target the server keeps to itself [nr-placed-target] [nr-server-only-target]") {
    for (int way = 0; way < 3; ++way) {
        Reset();
        // way 0: the target is Placed and hidden; way 1: the target has no replicated component, withheld whole;
        // way 2: the same, withheld alone.
        Current().script = [way](K::ExclusiveWorld<>& world, const std::uint64_t tick) {
            if (tick != 5) return;
            if (way > 0) (void)world.SpawnWithId(kServerOnly, Local{1});
            Spawn(world, kItem);
            Put(world, kItem, way == 0 ? kDoor : kServerOnly);
        };
        Current().sight = [way](K::ExclusiveWorld<>& world, const std::uint64_t) -> std::optional<N::PeerVisibility> {
            if (way != 0) return std::nullopt;
            return Showing({kDoor}, world);
        };
        Rig rig(Options{.item = way == 2 ? WithholdComponent() : N::ReplicateOptions{}});
        for (K::World* world : {&rig.Server(), &rig.Client()}) {
            world->Insert(kDoor, N::Placed{});
            world->Insert(kDoor, Position{1, 1});
        }
        rig.RunTo(40);
        K::World& client = rig.Client();
        if (way == 0) {
            CHECK_MESSAGE((ItemOf(client, kItem) == TestItemIn{kDoor, 0}), "[nr-placed-target] sent, its relationship holds");
        } else if (way == 1) {
            CHECK_MESSAGE(!client.Alive(kItem), "[nr-server-only-target] (a'): not sent");
        } else {
            CHECK_MESSAGE((client.Alive(kItem) && client.Get<TestItemIn>(kItem) == nullptr), "[nr-server-only-target] (a): sent without it");
        }
        CHECK(rig.Dropped(N::ReplicaDrop::RelationshipRejected) == 0);
    }
}

TEST_CASE("relationship: a source whose target is not alive at the client is not inserted, the one it had kept [nr-rejected-keeps-old]") {
    // Many (TestItemIn) and One (TestSeat).
    for (const bool seat : {false, true}) {
        Reset();
        Current().script = [seat](K::ExclusiveWorld<>& world, const std::uint64_t tick) {
            if (tick == 5) {
                Spawn(world, kA);
                Spawn(world, kB);
                Spawn(world, kItem);
                if (seat) {
                    (void)world.Insert(kItem, TestSeat{kA});
                } else {
                    Put(world, kItem, kA);
                }
            }
            if (tick == 30) {
                if (seat) {
                    (void)world.Insert(kItem, TestSeat{kB});
                } else {
                    Put(world, kItem, kB);
                }
            }
        };
        Rig rig(Options{});
        rig.RunTo(20);
        REQUIRE(rig.Client().Alive(kB));
        // The client's own change (P11: not refused): B gone there, so the server's move names a target not alive.
        REQUIRE(rig.Client().Despawn(kB));
        rig.RunTo(50);
        CHECK_MESSAGE(rig.Dropped(N::ReplicaDrop::RelationshipRejected) >= 1, "[nr-rejected-keeps-old] counted");
        if (seat) {
            const TestSeat* kept = rig.Client().Get<TestSeat>(kItem);
            CHECK_MESSAGE((kept != nullptr && kept->vehicle == kA), "[nr-rejected-keeps-old] One: the relationship it had stays");
        } else {
            CHECK_MESSAGE((ItemOf(rig.Client(), kItem) == TestItemIn{kA, 0}), "[nr-rejected-keeps-old] the relationship it had stays");
        }
    }
}

TEST_CASE("relationship: a structure update that cannot be read is applied not at all [nr-malformed-whole]") {
    Reset();
    Current().script = [](K::ExclusiveWorld<>& world, const std::uint64_t tick) {
        if (tick == 30) {
            Spawn(world, kA);
            Spawn(world, kItem);
            Put(world, kItem, kA);
        }
    };
    Rig rig(Options{});
    rig.RunTo(10);
    bool edited = false;
    rig.tap->edit = [&](std::vector<std::byte>& datagram) {
        const std::size_t at = FindMessage(datagram, 1, 30);
        if (edited || at == std::string::npos || at + 17 > datagram.size()) return true;
        // One operation more than it has: the last one cannot be read.
        datagram[at + 13] = static_cast<std::byte>(std::to_integer<std::uint8_t>(datagram[at + 13]) + 1);
        edited = true;
        return true;
    };
    rig.RunTo(40);
    REQUIRE(edited);
    CHECK_MESSAGE(rig.Dropped(N::ReplicaDrop::Malformed) >= 1, "the update is dropped");
    CHECK_MESSAGE((!rig.Client().Alive(kA) && !rig.Client().Alive(kItem)), "[nr-malformed-whole] none of its operations was applied");
}

TEST_CASE("relationship: a tick where no relationship changed sends no structure [nr-no-resend-unchanged]") {
    Reset();
    Current().script = [](K::ExclusiveWorld<>& world, const std::uint64_t tick) {
        if (tick == 5) {
            Spawn(world, kHolder);
            Spawn(world, kItem);
            Put(world, kItem, kHolder);
        }
        // The item's position changes every tick: values only.
        if (tick > 5) (void)world.Insert(kItem, Position{static_cast<std::int32_t>(tick), 0});
    };
    Rig rig(Options{});
    rig.RunTo(20);
    REQUIRE(rig.Ledger() != nullptr);
    const std::uint64_t before = rig.Ledger()->structuresSent;
    rig.RunTo(60);
    CHECK_MESSAGE(rig.Ledger()->structuresSent == before, "[nr-no-resend-unchanged] structures sent in 40 quiet ticks: "
                                                              << rig.Ledger()->structuresSent - before);
}

TEST_CASE("relationship: the declaration of a replicated relationship is in the protocol hash [nr-protocol-hash]") {
    const auto hashOf = [](const std::function<void(N::NetEntry&)>& registering, const bool one = false) {
        std::uint64_t hash = 0;
        End end = GameEnd(N::NetRole::Server, {});
        end.build = [&](O::WorldSetup& s) {
            s.Registrar().Component<Position>({.name = "Position"});
            if (one) {
                s.Registrar().Relationship<OneItemIn>();
            } else {
                s.Registrar().Relationship<TestItemIn>();
                s.Registrar().Relationship<TestSeat>();
            }
            N::NetEntry net(s);
            registering(net);
        };
        auto built = O::Product::Build(Describe(end), Units(true));
        REQUIRE_MESSAGE(static_cast<bool>(built), Reported(built));
        hash = (*built)->World("Net").GetWorld().Resource<N::NetWorldLink>()->registry->Hash();
        return hash;
    };
    const std::uint64_t item = hashOf([](N::NetEntry& net) { net.Replicate<TestItemIn>("Rel", ItemCodec()); });
    const std::uint64_t one = hashOf(
        [](N::NetEntry& net) {
            net.Replicate<OneItemIn>("Rel", {[](N::NetWriter& w, const OneItemIn& v) {
                                                 w.Value(v.holder);
                                                 w.Value(v.slot);
                                             },
                                             [](N::NetReader& r, OneItemIn& v) { return r.Value(v.holder) && r.Value(v.slot); }, 1});
        },
        true);
    const std::uint64_t followed = hashOf([](N::NetEntry& net) { net.Replicate<TestItemIn>("Rel", ItemCodec(), Follow()); });
    const std::uint64_t plain = hashOf([](N::NetEntry& net) { net.Replicate<Position>("Position", PositionCodec()); });
    CHECK_MESSAGE(item != one, "[nr-protocol-hash] the same names and version, sources per target differ: another hash");
    CHECK_MESSAGE(item == followed, "[nr-protocol-hash] following is how the server sends: not in the hash");
    // gyo.net.registrations/3;c:Position:1; as before this batch (FNV-1a 64).
    CHECK_MESSAGE(plain == GYO::Engine::Base::Fnv1a64("gyo.net.registrations/3;c:Position:1;"),
                  "[nr-protocol-hash] a registration that is no relationship hashes as before");
}

TEST_CASE("relationship: what is spawned and despawned in one tick is not sent; spawn, despawn, despawn sends one despawn [nr-commit-spawn-despawn] [nr-commit-despawn-spawn-despawn]") {
    Reset();
    Current().script = [](K::ExclusiveWorld<>& world, const std::uint64_t tick) {
        if (tick == 5) Spawn(world, kE);
        if (tick == 20) {
            Spawn(world, kA);
            (void)world.Despawn(kA);
            (void)world.Despawn(kE);
            Spawn(world, kE);
            (void)world.Despawn(kE);
        }
    };
    Rig rig(Options{});
    rig.RunTo(15);
    REQUIRE(rig.Client().Alive(kE));
    rig.Client().Insert(kE, Local{3});
    bool aEver = false;
    rig.RunTo(40, [&] { aEver |= rig.Client().Alive(kA); });
    CHECK_MESSAGE(!aEver, "[nr-commit-spawn-despawn] never at the client");
    CHECK_MESSAGE(!rig.Client().Alive(kE), "[nr-commit-despawn-spawn-despawn] gone at the client");
    CHECK(rig.Dropped(N::ReplicaDrop::SpawnRejected) == 0);
    CHECK(rig.Dropped(N::ReplicaDrop::MissingTarget) == 0);
}

TEST_CASE("relationship: a Placed entity that becomes an ordinary one is replaced, seen or hidden [nr-commit-replace] [nr-commit-replace-sources]") {
    for (const bool hidden : {false, true}) {
        Reset();
        Current().script = [](K::ExclusiveWorld<>& world, const std::uint64_t tick) {
            if (tick == 5) {
                Spawn(world, kItem);
                Spawn(world, kChild);
                Put(world, kItem, kDoor);
                (void)world.Insert(kChild, K::ChildOf{kDoor});
            }
            if (tick == 20) {
                // The door becomes an ordinary entity; its item and child are put on it again in the same tick.
                (void)world.Remove<N::Placed>(kDoor);
                Put(world, kItem, kDoor, 1);
                (void)world.Insert(kChild, K::ChildOf{kDoor});
            }
        };
        Current().sight = [hidden](K::ExclusiveWorld<>& world, const std::uint64_t tick) -> std::optional<N::PeerVisibility> {
            // Hidden: seen again at the tick it stops being Placed (one result for that tick: a replace).
            if (!hidden || tick < 10 || tick >= 20) return std::nullopt;
            return Showing({kDoor}, world);
        };
        Rig rig(Options{.item = WithholdComponent(), .child = WithholdComponent()});
        for (K::World* world : {&rig.Server(), &rig.Client()}) {
            world->Insert(kDoor, N::Placed{});
            world->Insert(kDoor, Position{2, 2});
        }
        rig.Client().Insert(kDoor, Local{9});
        rig.RunTo(60);
        K::World& client = rig.Client();
        CHECK_MESSAGE(rig.Replica().replaces == 1, "[nr-commit-replace] one replace (hidden " << hidden << "): " << rig.Replica().replaces);
        CHECK(rig.Dropped(N::ReplicaDrop::SpawnRejected) == 0);
        CHECK(rig.Dropped(N::ReplicaDrop::MissingTarget) == 0);
        CHECK_MESSAGE(client.Alive(kDoor), "the door is there");
        CHECK_MESSAGE(client.Get<N::Placed>(kDoor) == nullptr, "[nr-commit-replace] the client's Placed copy was replaced");
        CHECK_MESSAGE(client.Get<Local>(kDoor) == nullptr, "[nr-commit-replace] a new copy: the old one's own component is gone");
        CHECK_MESSAGE((ItemOf(client, kItem) == TestItemIn{kDoor, 1}), "[nr-commit-replace-sources] the item stays on the door");
        CHECK_MESSAGE(ParentOf(client, kChild) == std::optional<K::EntityId>{kDoor},
                      "[nr-commit-replace-sources] the child stays, not despawned with the old copy");
    }
}

TEST_CASE("relationship: a Placed entity taken off and put back in one tick goes on, seen or hidden [nr-replaced-placed-continues]") {
    for (const bool hidden : {false, true}) {
        Reset();
        Current().script = [](K::ExclusiveWorld<>& world, const std::uint64_t tick) {
            if (tick == 5) {
                Spawn(world, kItem);
                Put(world, kItem, kDoor);
            }
            if (tick == 20) {
                // Placed again in the same tick: one result, the same Placed entity (no replace); its item moves slot.
                (void)world.Remove<N::Placed>(kDoor);
                (void)world.Insert(kDoor, N::Placed{});
                Put(world, kItem, kDoor, 1);
            }
        };
        Current().sight = [hidden](K::ExclusiveWorld<>& world, const std::uint64_t tick) -> std::optional<N::PeerVisibility> {
            // Hidden: not seen over the tick it is Placed again, seen again at 30.
            if (!hidden || tick < 10 || tick >= 30) return std::nullopt;
            return Showing({kDoor}, world);
        };
        Rig rig(Options{.item = WithholdComponent()});
        for (K::World* world : {&rig.Server(), &rig.Client()}) {
            world->Insert(kDoor, N::Placed{});
            world->Insert(kDoor, Position{2, 2});
        }
        rig.Client().Insert(kDoor, Local{9});
        rig.RunTo(60);
        K::World& client = rig.Client();
        INFO("hidden " << hidden);
        CHECK_MESSAGE(rig.Replica().replaces == 0, "[nr-replaced-placed-continues] no replace: " << rig.Replica().replaces);
        CHECK_MESSAGE(client.Get<N::Placed>(kDoor) != nullptr, "[nr-replaced-placed-continues] the client's Placed copy is kept");
        CHECK_MESSAGE(client.Get<Local>(kDoor) != nullptr, "[nr-replaced-placed-continues] the same copy: its own component stays");
        CHECK_MESSAGE((ItemOf(client, kItem) == TestItemIn{kDoor, 1}), "[nr-replaced-placed-continues] the item on the door, moved");
        CHECK(rig.Dropped(N::ReplicaDrop::SpawnRejected) == 0);
        CHECK(rig.Dropped(N::ReplicaDrop::MissingTarget) == 0);
        CHECK(rig.Dropped(N::ReplicaDrop::RelationshipRejected) == 0);
    }
}

namespace {

// The conservation run: random moves of items between holders, holders coming and going and leaving the Peer's
// sight, a holder dying with a container made that tick, over a lossy link (fixed seeds). The server records each
// tick's (item -> holder); every frame each item at the client is where the server had it at some tick the client
// applied, and the client never has an (item, holder) the server never had.
struct Conservation {
    std::uint64_t notAServerState = 0;
    std::uint64_t pairsNeverAtServer = 0;
    std::uint64_t endMismatch = 0;
    std::uint64_t rejected = 0;
    // Frames where an item the author hid is at the client (I4-net N1), and the frames that checked one: K1, hidden at
    // the newest structure applied; K3, hidden over the 30 ticks up to it (an exit takes effect only in the rollback at
    // a confirmed point after it, net page 13).
    std::uint64_t hiddenAtClient = 0;
    std::uint64_t hiddenChecked = 0;
    // The new entities the spawn budget deferred (I4-net N2: the budget did bind).
    std::uint64_t spawnsDeferred = 0;
    // The first mismatch at the end, in words.
    std::string detail;
};

// One conservation run. hideItems: the author also hides and shows items at random (I4-net N1, 8.1; the other runs
// draw as before); spawnBytes: the server's spawn budget (I4-net N2).
struct ConservationRun {
    std::uint64_t seed = 0;
    bool follow = false;
    bool k3 = false;
    bool hideItems = false;
    std::uint32_t spawnBytes = 0;
};

Conservation RunConservation(const ConservationRun& run) {
    const auto [seed, follow, k3, hideItems, spawnBytes] = run;
    Reset();
    constexpr std::uint64_t kQuietFrom = 300;
    std::mt19937_64 random(seed);
    std::vector<K::EntityId> holders, items;
    for (K::EntityId i = 0; i < 6; ++i) holders.push_back(310'000 + i);
    for (K::EntityId i = 0; i < 10; ++i) items.push_back(301'000 + i);
    K::EntityId nextHolder = 310'100;
    std::map<std::uint64_t, std::map<K::EntityId, K::EntityId>> history;  // server tick -> item -> holder (0: none)
    std::set<std::pair<K::EntityId, K::EntityId>> everAtServer;
    std::set<K::EntityId> hiddenHolders, hiddenItems;
    std::map<std::uint64_t, std::set<K::EntityId>> hiddenItemsAt;  // server tick -> the items hidden at it
    Current().script = [&](K::ExclusiveWorld<>& world, const std::uint64_t tick) {
        if (tick == 3) {
            for (const K::EntityId holder : holders) Spawn(world, holder);
            for (const K::EntityId item : items) Spawn(world, item);
        }
        if (tick > 3 && tick < kQuietFrom) {
            std::vector<K::EntityId> alive;
            for (const K::EntityId holder : holders) {
                if (HasPosition(world, holder)) alive.push_back(holder);
            }
            const auto pick = [&](const std::vector<K::EntityId>& from) { return from[random() % from.size()]; };
            for (int move = 0; move < 3 && !alive.empty(); ++move) {
                const K::EntityId item = pick(items);
                switch (random() % 6) {
                case 0:
                case 1:
                case 2: Put(world, item, pick(alive), static_cast<std::int32_t>(random() % 4)); break;
                case 3: (void)world.Remove<TestItemIn>(item); break;
                case 4: {
                    // A holder dies; a container is made that tick and its items moved in.
                    const K::EntityId dying = pick(alive);
                    const K::EntityId container = nextHolder++;
                    Spawn(world, container);
                    holders.push_back(container);
                    for (const K::EntityId one : items) {
                        auto in = world.Read<TestItemIn>(one, [](const TestItemIn& v) { return v.holder; });
                        if (in && in->has_value() && **in == dying) Put(world, one, container);
                    }
                    (void)world.Despawn(dying);
                    break;
                }
                default: {
                    const K::EntityId holder = pick(alive);
                    if (!hiddenHolders.erase(holder)) hiddenHolders.insert(holder);
                    break;
                }
                }
                if (hideItems && random() % 3 == 0) {
                    const K::EntityId toggled = pick(items);
                    if (!hiddenItems.erase(toggled)) hiddenItems.insert(toggled);
                }
            }
        }
        auto& now = history[tick];
        for (const K::EntityId item : items) {
            auto in = world.Read<TestItemIn>(item, [](const TestItemIn& v) { return v.holder; });
            const K::EntityId holder = in && in->has_value() ? **in : 0;
            now[item] = holder;
            everAtServer.insert({item, holder});
        }
    };
    Current().sight = [&](K::ExclusiveWorld<>& world, const std::uint64_t tick) -> std::optional<N::PeerVisibility> {
        N::PeerVisibility visibility;
        visibility.everything = false;
        for (const K::EntityId id : world.Entities()) {
            if (hiddenHolders.count(id) == 0) visibility.Show(id);
        }
        for (const K::EntityId item : hiddenItems) visibility.Hide(item);
        hiddenItemsAt[tick] = hiddenItems;
        if (tick >= kQuietFrom) {
            hiddenHolders.clear();
            hiddenItems.clear();
        }
        return visibility;
    };
    N::MemoryLinkSettings lossy;
    lossy.seed = seed;
    lossy.aToB = N::MemoryLinkImpairment{.lossPer10000 = 1500, .duplicatePer10000 = 300, .delayPer10000 = 1500, .maxDelaySteps = 3};
    lossy.bToA = lossy.aToB;
    Rig rig(Options{.item = follow ? Follow() : N::ReplicateOptions{}, .k3 = k3, .spawnBytes = spawnBytes}, lossy);
    Conservation result;
    const std::uint64_t hiddenOver = k3 ? 30 : 0;
    const auto hiddenThrough = [&](const K::EntityId item, const std::uint64_t until) {
        if (until < hiddenOver) return false;
        for (std::uint64_t tick = until - hiddenOver; tick <= until; ++tick) {
            const auto at = hiddenItemsAt.find(tick);
            if (at == hiddenItemsAt.end() || at->second.count(item) == 0) return false;
        }
        return true;
    };
    const auto check = [&] {
        K::World& client = rig.Client();
        const std::uint64_t applied = rig.Replica().appliedStructureTick.value_or(0);
        for (const K::EntityId item : items) {
            if (!hideItems) break;
            if (!hiddenThrough(item, applied)) continue;
            ++result.hiddenChecked;
            if (client.Alive(item)) ++result.hiddenAtClient;
        }
        for (const K::EntityId item : items) {
            if (!client.Alive(item)) continue;
            const TestItemIn* in = client.Get<TestItemIn>(item);
            const K::EntityId holder = in != nullptr ? in->holder : 0;
            if (everAtServer.count({item, holder}) == 0) ++result.pairsNeverAtServer;
            bool some = false;
            for (const auto& [tick, state] : history) {
                if (tick > applied) break;
                const auto at = state.find(item);
                some |= at != state.end() && at->second == holder;
            }
            if (!some) ++result.notAServerState;
        }
    };
    rig.RunTo(kQuietFrom + 120, check);
    K::World& client = rig.Client();
    for (const K::EntityId item : items) {
        const TestItemIn* server = rig.Server().Get<TestItemIn>(item);
        const TestItemIn* there = client.Get<TestItemIn>(item);
        if (!client.Alive(item)) continue;
        if ((server == nullptr) != (there == nullptr) || (server != nullptr && !(*server == *there))) {
            if (result.endMismatch++ == 0) {
                const auto& waiting = rig.Replica().waitingRelationships;
                result.detail = "item " + std::to_string(item) + " at the server in " + (server ? std::to_string(server->holder) : "none") +
                                ", at the client in " + (there ? std::to_string(there->holder) : "none") + "; waiting " +
                                std::to_string(waiting.size()) + ", relationshipsWaiting " + std::to_string(rig.Replica().relationshipsWaiting) +
                                (server ? ", its holder alive at the client " + std::to_string(client.Alive(server->holder)) : "");
            }
        }
    }
    result.rejected = rig.Dropped(N::ReplicaDrop::RelationshipRejected);
    if (const N::PeerLedger* ledger = rig.Ledger()) result.spawnsDeferred = ledger->spawnsDeferred;
    Reset();
    return result;
}

} // namespace

TEST_CASE("relationship: items are never in two places nor where the server never had them, K1 [nr-conservation]") {
    for (const std::uint64_t seed : {11u, 23u, 47u}) {
        for (const bool follow : {false, true}) {
            const Conservation result = RunConservation({.seed = seed, .follow = follow});
            INFO("seed " << seed << " follow " << follow);
            CHECK_MESSAGE(result.pairsNeverAtServer == 0, "[nr-conservation] an (item, holder) the server never had: " << result.pairsNeverAtServer);
            CHECK_MESSAGE(result.notAServerState == 0, "[nr-conservation] an item where the server had it at no applied tick: " << result.notAServerState);
            CHECK_MESSAGE(result.endMismatch == 0, "[nr-conservation] at the end, a seen item's relationship is the server's: " << result.endMismatch);
            CHECK_MESSAGE(result.rejected == 0, "[nr-conservation] none rejected");
        }
    }
    // The author hides and shows followed items at random (I4-net N1).
    const Conservation result = RunConservation({.seed = 31u, .follow = true, .hideItems = true});
    CHECK_MESSAGE(result.pairsNeverAtServer == 0, "[nr-conservation] hidden items: an (item, holder) the server never had: " << result.pairsNeverAtServer);
    CHECK_MESSAGE(result.notAServerState == 0, "[nr-conservation] hidden items: an item where the server had it at no applied tick: " << result.notAServerState);
    CHECK_MESSAGE(result.endMismatch == 0, "[nr-conservation] hidden items: at the end, a seen item's relationship is the server's: " << result.endMismatch);
    CHECK_MESSAGE(result.rejected == 0, "[nr-conservation] hidden items: none rejected");
    CHECK_MESSAGE(result.hiddenChecked > 100, "hidden items: frames that checked a hidden item: " << result.hiddenChecked);
    CHECK_MESSAGE(result.hiddenAtClient == 0, "[nr-conservation] hidden items: a hidden item at the client: " << result.hiddenAtClient);
}

TEST_CASE("relationship: items are never in two places nor where the server never had them, K3 [nr-conservation]") {
    for (const std::uint64_t seed : {11u, 23u, 47u}) {
        const Conservation result = RunConservation({.seed = seed, .follow = seed == 23u, .k3 = true});
        INFO("seed " << seed);
        CHECK_MESSAGE(result.pairsNeverAtServer == 0, "[nr-conservation] K3: an (item, holder) the server never had: " << result.pairsNeverAtServer);
        CHECK_MESSAGE(result.notAServerState == 0, "[nr-conservation] K3: an item where the server had it at no applied tick: " << result.notAServerState);
        CHECK_MESSAGE(result.endMismatch == 0, "[nr-conservation] K3: at the end, a seen item's relationship is the server's: " << result.endMismatch
                                                                                                                              << " (" << result.detail << ")");
        CHECK_MESSAGE(result.rejected == 0, "[nr-conservation] K3: none rejected");
    }
    // The author hides and shows followed items at random (I4-net N1).
    const Conservation result = RunConservation({.seed = 31u, .follow = true, .k3 = true, .hideItems = true});
    CHECK_MESSAGE(result.pairsNeverAtServer == 0, "[nr-conservation] K3 hidden items: an (item, holder) the server never had: " << result.pairsNeverAtServer);
    CHECK_MESSAGE(result.notAServerState == 0, "[nr-conservation] K3 hidden items: an item where the server had it at no applied tick: " << result.notAServerState);
    CHECK_MESSAGE(result.endMismatch == 0, "[nr-conservation] K3 hidden items: at the end, a seen item's relationship is the server's: " << result.endMismatch
                                                                                                                                       << " (" << result.detail << ")");
    CHECK_MESSAGE(result.rejected == 0, "[nr-conservation] K3 hidden items: none rejected");
    CHECK_MESSAGE(result.hiddenChecked > 50, "K3 hidden items: frames that checked a hidden item: " << result.hiddenChecked);
    CHECK_MESSAGE(result.hiddenAtClient == 0, "[nr-conservation] K3 hidden items: a hidden item at the client: " << result.hiddenAtClient);
}

TEST_CASE("relationship: K3, an item picked up by a holder coming in waits for it, its other values do not [nr-k3-direct-waits] [nr-k3-holder-survives-rollback]") {
    Reset();
    Current().script = [](K::ExclusiveWorld<>& world, const std::uint64_t tick) {
        if (tick == 5) {
            Spawn(world, kHolder);
            Spawn(world, kItem);
        }
        if (tick == 30) {
            Put(world, kItem, kHolder);
            (void)world.Insert(kItem, Secret{2});
        }
    };
    Current().sight = [](K::ExclusiveWorld<>& world, const std::uint64_t tick) -> std::optional<N::PeerVisibility> {
        N::PeerVisibility visibility = tick < 30 ? Showing({kHolder}, world) : Showing({}, world);
        visibility.ShowPrivate<Secret>(kItem);
        return visibility;
    };
    Rig rig(Options{.k3 = true});
    bool secretBeforeItem = false, lost = false, had = false;
    rig.RunTo(29);
    rig.LoseValues(30);
    const auto watch = [&] {
        K::World& client = rig.Client();
        const bool in = client.Get<TestItemIn>(kItem) != nullptr;
        if (!in && client.Get<Secret>(kItem) != nullptr) secretBeforeItem = true;
        if (had && !in) lost = true;
        had |= in;
    };
    rig.RunTo(34, watch);
    REQUIRE(!rig.Client().Alive(kHolder));
    rig.LoseValues(0);
    rig.RunTo(120, watch);
    CHECK_MESSAGE(rig.Replica().relationshipsWaiting >= 1, "[nr-k3-direct-waits] the relationship waited for its holder");
    CHECK_MESSAGE(secretBeforeItem, "[nr-k3-direct-waits] the item's other value that does not roll back was not held back with it");
    CHECK_MESSAGE((ItemOf(rig.Client(), kItem) == TestItemIn{kHolder, 0}), "[nr-k3-direct-waits] written once the holder is there");
    CHECK_MESSAGE(!lost, "[nr-k3-holder-survives-rollback] once written, the relationship stays through the rollbacks");
    CHECK(rig.Dropped(N::ReplicaDrop::RelationshipRejected) == 0);
}

TEST_CASE("relationship: K3, an item and its holder that come in one tick are never seen apart [nt-k3-whole-relationship]") {
    Reset();
    Current().script = [](K::ExclusiveWorld<>& world, const std::uint64_t tick) {
        if (tick != 30) return;
        Spawn(world, kItem);
        Spawn(world, kHolder);
        Put(world, kItem, kHolder);
    };
    Rig rig(Options{.k3 = true});
    int framesAlone = 0;
    rig.RunTo(120, [&] {
        if (rig.Client().Alive(kItem) && !ItemOf(rig.Client(), kItem)) ++framesAlone;
    });
    REQUIRE((ItemOf(rig.Client(), kItem) == TestItemIn{kHolder, 0}));
    REQUIRE(Steps().again > 0);
    CHECK_MESSAGE(Steps().itemAlone == 0, "[nt-k3-whole-relationship] steps that saw the item without its holder: " << Steps().itemAlone);
    CHECK_MESSAGE(framesAlone == 0, "[nt-k3-whole-relationship] frames that ended with the item without its holder: " << framesAlone);
}

namespace {

// The item is not seen at tick 40, and back at 41 with a new private value, a holder, without its seat and (moved) at a
// new place.
void HideItemOnce(const bool moved = false) {
    Current().script = [moved](K::ExclusiveWorld<>& world, const std::uint64_t tick) {
        if (tick == 5) {
            Spawn(world, kHolder);
            Spawn(world, kItem);
            (void)world.Insert(kItem, Secret{1});
            (void)world.Insert(kItem, TestSeat{kHolder});
        }
        if (tick == 41) {
            (void)world.Insert(kItem, Secret{2});
            (void)world.Remove<TestSeat>(kItem);
            if (moved) (void)world.Insert(kItem, Position{9, 0});
            Put(world, kItem, kHolder);
        }
    };
    Current().sight = [](K::ExclusiveWorld<>& world, const std::uint64_t tick) -> std::optional<N::PeerVisibility> {
        N::PeerVisibility visibility = tick == 40 ? Showing({kItem}, world) : Showing({}, world);
        if (tick != 40) visibility.ShowPrivate<Secret>(kItem);
        return visibility;
    };
}
std::int32_t SecretOf(K::World& world, const K::EntityId id) {
    const Secret* secret = world.Get<Secret>(id);
    return secret != nullptr ? secret->value : 0;
}

} // namespace

TEST_CASE("relationship: K3, what waits for a confirmed point that needs no rollback is written in its frame [nt-k3-whole-no-rollback]") {
    Reset();
    HideItemOnce();
    Rig rig(Options{.k3 = true});
    rig.RunTo(39);
    REQUIRE(SecretOf(rig.Client(), kItem) == 1);
    REQUIRE(rig.Client().Get<TestSeat>(kItem) != nullptr);
    // Ticks 40 (the item leaves) and 41 (it is back) reach the client in one frame: the confirmed point is 41, where
    // the client has the item as the server does, so nothing is run again.
    const std::uint64_t waited = rig.Replica().relationshipsWaiting;
    const int again = Steps().again;
    rig.ServerTwiceThenClient();
    REQUIRE(rig.ServerTick() == 41);
    REQUIRE(rig.Replica().relationshipsWaiting == waited + 1);
    REQUIRE(rig.Replica().inboxConfirmed == std::optional<std::uint32_t>(41));
    REQUIRE(Steps().again == again);
    CHECK_MESSAGE(SecretOf(rig.Client(), kItem) == 2, "[nt-k3-whole-no-rollback] the value is written in the frame that decided");
    CHECK_MESSAGE((ItemOf(rig.Client(), kItem) == TestItemIn{kHolder, 0}), "[nt-k3-whole-no-rollback] the relationship too");
    CHECK_MESSAGE(rig.Client().Get<TestSeat>(kItem) == nullptr, "[nt-k3-whole-no-rollback] what it came back without is taken off");
}

TEST_CASE("relationship: K3, a rollback that decides in First decides with its frame's confirmed point [nt-k3-whole-first]") {
    Reset();
    HideItemOnce(true);
    Rig rig(Options{.k3 = true, .decideStage = "First"});
    rig.RunTo(39);
    REQUIRE(SecretOf(rig.Client(), kItem) == 1);
    rig.ServerTwiceThenClient();
    REQUIRE(rig.Replica().inboxConfirmed == std::optional<std::uint32_t>(41));
    REQUIRE(rig.Client().Get<Position>(kItem) != nullptr);
    CHECK_MESSAGE((SecretOf(rig.Client(), kItem) == 2 && *rig.Client().Get<Position>(kItem) == Position{9, 0}), "[nt-k3-whole-first] both values in that frame");
}

TEST_CASE("relationship: K3, a client behind the confirmed point does not write half of what comes back [nt-k3-whole-ahead]") {
    Reset();
    HideItemOnce(true);
    Rig rig(Options{.k3 = true});
    rig.RunTo(39);
    REQUIRE(SecretOf(rig.Client(), kItem) == 1);
    // The server runs on alone until its ticks are ahead of the client's: the rollback waits until the client has run
    // the confirmed step.
    const std::uint64_t behind = rig.Client().Resource<W::Tick>()->value;
    while (rig.ServerTick() <= behind + 5) {
        REQUIRE(static_cast<bool>(rig.server->RunFrame()));
        *rig.serverAhead += Ms(16);
    }
    bool ahead = false;
    int half = 0;
    // Its clock catches up little by little.
    for (int i = 0; i < 1000 && SecretOf(rig.Client(), kItem) != 2; ++i) {
        const std::uint64_t tick = rig.Client().Resource<W::Tick>()->value;
        rig.Frame();
        ahead |= rig.Replica().inboxConfirmed.value_or(0) > tick && rig.Replica().waitingDirect.count(kItem) != 0;
        const Position* position = rig.Client().Get<Position>(kItem);
        if (position != nullptr && (SecretOf(rig.Client(), kItem) == 2) != (*position == Position{9, 0})) ++half;
    }
    CHECK_MESSAGE(half == 0, "[nt-k3-whole-ahead] frames with the new private value and the old place, or the reverse: " << half);
    CHECK_MESSAGE(ahead, "[nt-k3-whole-ahead] the values waited while the confirmed point was ahead of the client");
    CHECK(SecretOf(rig.Client(), kItem) == 2);
}

TEST_CASE("relationship: K3, an older value that waits for a holder coming in is dropped when a newer one is written [nr-k3-older-waiting-dropped]") {
    Reset();
    Current().script = [](K::ExclusiveWorld<>& world, const std::uint64_t tick) {
        if (tick == 5) {
            Spawn(world, kA);
            Spawn(world, kItem);
        }
        if (tick == 30) {
            Spawn(world, kHolder);
            Put(world, kItem, kHolder);
        }
        if (tick == 31) Put(world, kItem, kA, 1);
    };
    Rig rig(Options{.k3 = true});
    rig.RunTo(29);
    rig.LoseValues(30);
    rig.RunTo(30);
    REQUIRE_MESSAGE(rig.Replica().waitingRelationships.size() == 1, "the premise: the older one still waits as the newer one comes");
    rig.RunTo(34);
    REQUIRE(!rig.Client().Alive(kHolder));
    rig.LoseValues(0);
    rig.RunTo(120);
    REQUIRE(rig.Client().Alive(kHolder));
    CHECK_MESSAGE((ItemOf(rig.Client(), kItem) == TestItemIn{kA, 1}),
                  "[nr-k3-older-waiting-dropped] the newer relationship written now stays; the older one that waited does not come after it");
    CHECK(rig.Dropped(N::ReplicaDrop::RelationshipRejected) == 0);
}

TEST_CASE("relationship: K3, a holder that left and came back before the client decided its exit gets the item, not its old copy [nr-k3-target-reenters-before-confirm]") {
    Reset();
    Current().script = [](K::ExclusiveWorld<>& world, const std::uint64_t tick) {
        if (tick == 5) {
            Spawn(world, kHolder);
            Spawn(world, kItem);
        }
        if (tick == 41) Put(world, kItem, kHolder);
    };
    Current().sight = [](K::ExclusiveWorld<>& world, const std::uint64_t tick) -> std::optional<N::PeerVisibility> {
        if (tick != 40) return std::nullopt;
        return Showing({kHolder}, world);
    };
    Rig rig(Options{.k3 = true});
    rig.RunTo(39);
    REQUIRE(rig.Client().Alive(kHolder));
    // Ticks 40 (the holder leaves) and 41 (it is back and takes the item) reach the client in one frame. Only the values
    // of 41 are lost, not its structure (the datagram carries both: its values message is made one of tick 2, long
    // confirmed), so the confirmed point is 40 once both structures are applied: the holder's exit is decided, its
    // return is not, and a relationship written on its copy of before would be taken off by that rollback for good.
    bool dropped = false;
    rig.tap->edit = [&](std::vector<std::byte>& datagram) {
        const std::size_t at = FindMessage(datagram, 5, 41);
        if (dropped || at == std::string::npos) return true;
        dropped = true;
        datagram[at + 9] = std::byte{2};
        return true;
    };
    rig.ServerTwiceThenClient();
    REQUIRE(rig.ServerTick() == 41);
    rig.tap->edit = {};
    rig.RunTo(120);
    CHECK(dropped);
    CHECK_MESSAGE((ItemOf(rig.Client(), kItem) == TestItemIn{kHolder, 0}),
                  "[nr-k3-target-reenters-before-confirm] the item is in the holder that came back");
    CHECK(rig.Dropped(N::ReplicaDrop::RelationshipRejected) == 0);
}

TEST_CASE("relationship: K3, an item and a child put on a Placed door the tick it is replaced wait for its new copy [nr-k3-replaced-target]") {
    Reset();
    Current().script = [](K::ExclusiveWorld<>& world, const std::uint64_t tick) {
        if (tick == 5) {
            Spawn(world, kItem);
            Spawn(world, kChild);
        }
        if (tick == 20) {
            // One update: the door's replace (its old copy exits, the new one enters, neither decided yet at the
            // client) and the relationships that point at it.
            (void)world.Remove<N::Placed>(kDoor);
            Put(world, kItem, kDoor, 1);
            (void)world.Insert(kChild, K::ChildOf{kDoor});
        }
    };
    Rig rig(Options{.k3 = true});
    for (K::World* world : {&rig.Server(), &rig.Client()}) {
        world->Insert(kDoor, N::Placed{});
        world->Insert(kDoor, Position{2, 2});
    }
    rig.RunTo(80);
    K::World& client = rig.Client();
    CHECK(rig.Replica().replaces == 1);
    CHECK_MESSAGE(client.Alive(kChild), "[nr-k3-replaced-target] the child is not taken with the door's old copy");
    CHECK_MESSAGE((ItemOf(client, kItem) == TestItemIn{kDoor, 1}), "[nr-k3-replaced-target] the item is on the door's new copy");
    CHECK_MESSAGE(ParentOf(client, kChild) == std::optional<K::EntityId>{kDoor}, "[nr-k3-replaced-target] the child is on the door's new copy");
    CHECK(rig.Dropped(N::ReplicaDrop::RelationshipRejected) == 0);
}

TEST_CASE("relationship: K3, a relationship the author rolls back goes through the inbox with its target's ends [nr-k3-rolled-back]") {
    Reset();
    Current().script = [](K::ExclusiveWorld<>& world, const std::uint64_t tick) {
        if (tick == 5) {
            Spawn(world, kA);
            Spawn(world, kB);
            Spawn(world, kItem);
            Put(world, kItem, kA);
        }
        if (tick == 30) Put(world, kItem, kB, 1);
        if (tick == 50) (void)world.Despawn(kB);
    };
    Rig rig(Options{.k3 = true, .rollItem = true});
    rig.RunTo(45);
    CHECK_MESSAGE((ItemOf(rig.Client(), kItem) == TestItemIn{kB, 1}), "[nr-k3-rolled-back] moved at the client through the rollback");
    rig.RunTo(90);
    CHECK_MESSAGE((rig.Client().Alive(kItem) && rig.Client().Get<TestItemIn>(kItem) == nullptr),
                  "[nr-k3-rolled-back] its holder gone: the item stays, without a relationship");
    CHECK_MESSAGE(rig.Replica().relationshipsWaiting == 0, "[nr-k3-rolled-back] a rolled-back relationship does not wait");
    CHECK(rig.Dropped(N::ReplicaDrop::RelationshipRejected) == 0);
}

// I4-net N2 (i4-net declaration 5, 8.2; group net.spawn_budget): the bytes per tick and Peer of the entities the server
// starts sending. A spawn of an entity with Position alone is 25 bytes (id 8, op 1, removed 1, count 1, Position 14);
// with a TestItemIn as well, 43.
namespace {

constexpr std::uint32_t kPlainSpawn = 25;
constexpr std::uint32_t kItemSpawn = 43;
constexpr K::EntityId kMany = 400'000;

// How many of the ids [first, first + count) the World has.
int AliveIn(K::World& world, const K::EntityId first, const int count) {
    int alive = 0;
    for (int i = 0; i < count; ++i) alive += world.Alive(first + static_cast<K::EntityId>(i)) ? 1 : 0;
    return alive;
}

} // namespace

TEST_CASE("spawn_budget: over the budget the new entities arrive a budget a tick, all of them [ns-cap]") {
    Reset();
    Current().script = [](K::ExclusiveWorld<>& world, const std::uint64_t tick) {
        if (tick != 5) return;
        for (int i = 0; i < 100; ++i) Spawn(world, kMany + static_cast<K::EntityId>(i), i);
    };
    Rig rig(Options{.spawnBytes = 10 * kPlainSpawn});
    rig.RunTo(4);
    int before = 0, most = 0, frames = 0;
    bool more = false;
    rig.RunTo(40, [&] {
        const int now = AliveIn(rig.Client(), kMany, 100);
        most = std::max(most, now - before);
        more |= now > AliveIn(rig.Server(), kMany, 100);
        if (now < 100) ++frames;
        before = now;
    });
    MESSAGE("ns-cap: at most " << most << " new entities a frame; " << frames << " frames until all 100");
    CHECK_MESSAGE(most <= 10, "[ns-cap] a tick's spawns fit the budget: " << most);
    CHECK_MESSAGE(AliveIn(rig.Client(), kMany, 100) == 100, "[ns-cap] all of them arrive");
    CHECK_MESSAGE(frames <= 5 + 11 + 3, "[ns-cap] within the ticks the budget allows: " << frames);
    CHECK_MESSAGE(!more, "[ns-cap] the client has none the server does not");
    REQUIRE(rig.Ledger() != nullptr);
    CHECK_MESSAGE(rig.Ledger()->spawnsDeferred > 0, "[ns-cap] counted: " << rig.Ledger()->spawnsDeferred);
    CHECK_MESSAGE(rig.Ledger()->spawnWaiting.empty(), "nothing waits at the end");
}

TEST_CASE("spawn_budget: a budget smaller than one entity still spawns one a tick [ns-first-always]") {
    Reset();
    Current().script = [](K::ExclusiveWorld<>& world, const std::uint64_t tick) {
        if (tick != 5) return;
        for (int i = 0; i < 6; ++i) Spawn(world, kMany + static_cast<K::EntityId>(i), i);
    };
    Rig rig(Options{.spawnBytes = 1});
    int before = 0, most = 0;
    rig.RunTo(30, [&] {
        const int now = AliveIn(rig.Client(), kMany, 6);
        most = std::max(most, now - before);
        before = now;
    });
    CHECK_MESSAGE(most == 1, "[ns-first-always] one a tick: " << most);
    CHECK_MESSAGE(AliveIn(rig.Client(), kMany, 6) == 6, "[ns-first-always] all of them arrive");
}

TEST_CASE("spawn_budget: a heavier new entity goes first, a lighter one still goes [ns-priority]") {
    Reset();
    // Ten light ones (weight 1) at 5; from 5 to 59, two heavy ones (weight 5) every tick, the budget two a tick.
    constexpr K::EntityId kHeavy = 410'000;
    Current().script = [](K::ExclusiveWorld<>& world, const std::uint64_t tick) {
        if (tick == 5) {
            for (int i = 0; i < 10; ++i) Spawn(world, kMany + static_cast<K::EntityId>(i), i);
        }
        if (tick >= 5 && tick < 60) {
            for (int i = 0; i < 2; ++i) {
                const K::EntityId id = kHeavy + static_cast<K::EntityId>(tick * 2 + static_cast<std::uint64_t>(i));
                Spawn(world, id);
                (void)world.Insert(id, N::NetPriority{5});
            }
        }
    };
    Rig rig(Options{.spawnBytes = 2 * kPlainSpawn});
    std::uint64_t lightAllAt = 0, firstHeavyAt = 0, firstLightAt = 0;
    rig.RunTo(80, [&] {
        const std::uint64_t tick = rig.ServerTick();
        if (firstLightAt == 0 && AliveIn(rig.Client(), kMany, 10) > 0) firstLightAt = tick;
        if (firstHeavyAt == 0 && AliveIn(rig.Client(), kHeavy + 10, 2) > 0) firstHeavyAt = tick;
        if (lightAllAt == 0 && AliveIn(rig.Client(), kMany, 10) == 10) lightAllAt = tick;
    });
    MESSAGE("ns-priority: first heavy at " << firstHeavyAt << ", first light at " << firstLightAt << ", all light at " << lightAllAt);
    CHECK_MESSAGE((firstHeavyAt != 0 && firstHeavyAt < firstLightAt), "[ns-priority] the heavier goes first");
    CHECK_MESSAGE((lightAllAt != 0 && lightAllAt < 40), "[ns-priority] the lighter ones go too, while heavier ones keep coming: " << lightAllAt);
}

TEST_CASE("spawn_budget: a holder goes with the new entities in it, never after them [ns-holder-first]") {
    for (const bool follow : {true, false}) {
        Reset();
        // The holder's id is above the items' (it would come last by id).
        constexpr K::EntityId kLateHolder = 400'500;
        Current().script = [](K::ExclusiveWorld<>& world, const std::uint64_t tick) {
            if (tick != 5) return;
            Spawn(world, kLateHolder);
            for (int i = 0; i < 20; ++i) {
                Spawn(world, kMany + static_cast<K::EntityId>(i), i);
                Put(world, kMany + static_cast<K::EntityId>(i), kLateHolder, i);
            }
        };
        Rig rig(Options{.item = follow ? FollowOnly() : N::ReplicateOptions{}, .spawnBytes = 3 * kItemSpawn});
        bool itemWithoutHolder = false;
        std::uint64_t allAt = 0;
        rig.RunTo(60, [&] {
            if (AliveIn(rig.Client(), kMany, 20) > 0 && !rig.Client().Alive(kLateHolder)) itemWithoutHolder = true;
            if (allAt == 0 && AliveIn(rig.Client(), kMany, 20) == 20) allAt = rig.ServerTick();
        });
        INFO("follow " << follow);
        CHECK_MESSAGE(!itemWithoutHolder, "[ns-holder-first] no frame has an item and not its holder");
        CHECK_MESSAGE((allAt != 0 && allAt <= 5 + 8 + 3), "[ns-holder-first] the budget goes to what can be sent: all at " << allAt);
        CHECK_MESSAGE((ItemOf(rig.Client(), kMany) == TestItemIn{kLateHolder, 0}), "in its holder");
        REQUIRE(rig.Ledger() != nullptr);
        CHECK_MESSAGE(rig.Ledger()->relationshipsWithheld == 0, "[ns-holder-first] nothing withheld for a holder that waits");
        CHECK(rig.Dropped(N::ReplicaDrop::RelationshipRejected) == 0);
    }
}

TEST_CASE("spawn_budget: a new entity an entity at the client moves into goes whatever the budget [ns-moved-into-new]") {
    Reset();
    // The item, in A, is at the client; at 20 thirty new entities and a new container C come, and the item moves in C.
    constexpr K::EntityId kNewContainer = 400'900;
    Current().script = [](K::ExclusiveWorld<>& world, const std::uint64_t tick) {
        if (tick == 5) {
            Spawn(world, kA);
            Spawn(world, kItem);
            Put(world, kItem, kA);
        }
        if (tick == 20) {
            for (int i = 0; i < 30; ++i) Spawn(world, kMany + static_cast<K::EntityId>(i), i);
            Spawn(world, kNewContainer);
            Put(world, kItem, kNewContainer);
        }
    };
    Rig rig(Options{.item = FollowOnly(), .spawnBytes = 3 * kPlainSpawn});
    rig.RunTo(19);
    REQUIRE((ItemOf(rig.Client(), kItem) == TestItemIn{kA, 0}));
    const std::uint64_t removedBefore = rig.Hooks(rig.Client()).itemRemoved;
    bool itemLost = false, containerLate = false;
    rig.RunTo(40, [&] {
        itemLost |= !rig.Client().Alive(kItem);
        if (rig.Replica().appliedStructureTick.value_or(0) >= 20) containerLate |= !rig.Client().Alive(kNewContainer);
    });
    CHECK_MESSAGE(!containerLate, "[ns-moved-into-new] the container comes with the structure the item moves in");
    CHECK_MESSAGE(!itemLost, "[ns-moved-into-new] the item is never removed at the client");
    CHECK_MESSAGE((ItemOf(rig.Client(), kItem) == TestItemIn{kNewContainer, 0}), "[ns-moved-into-new] in the new container");
    CHECK_MESSAGE(rig.Hooks(rig.Client()).itemRemoved - removedBefore <= 1, "[ns-moved-into-new] moved once, not removed and spawned again");
    CHECK_MESSAGE(AliveIn(rig.Client(), kMany, 30) == 30, "the others arrive too");
}

TEST_CASE("spawn_budget: a budget that never binds sends what was sent before [ns-unlimited-same]") {
    for (int way = 0; way < 3; ++way) {
        const Sent sent = RunWithoutHide(way, 1'000'000);
        CHECK_MESSAGE(sent.hash == kSentBefore[way], "[ns-unlimited-same] way " << way << ": the same bytes as without a budget");
    }
}

TEST_CASE("spawn_budget: a client that asks for everything again gets it a budget a tick [ns-resync]") {
    Reset();
    Current().script = [](K::ExclusiveWorld<>& world, const std::uint64_t tick) {
        if (tick != 5) return;
        for (int i = 0; i < 40; ++i) Spawn(world, kMany + static_cast<K::EntityId>(i), i);
    };
    Rig rig(Options{.spawnBytes = 10 * kPlainSpawn});
    rig.RunTo(30);
    REQUIRE(AliveIn(rig.Client(), kMany, 40) == 40);
    REQUIRE(static_cast<bool>(rig.client->ReplaceWorld("Net", {})));
    int before = 0, most = 0;
    rig.RunTo(70, [&] {
        const int now = AliveIn(rig.Client(), kMany, 40);
        most = std::max(most, now - before);
        before = now;
    });
    CHECK_MESSAGE(most <= 10, "[ns-resync] sent again a budget a tick: " << most);
    CHECK_MESSAGE(AliveIn(rig.Client(), kMany, 40) == 40, "[ns-resync] all of them again");
}

TEST_CASE("spawn_budget: a new entity removed or hidden while it waits never arrives and waits no more [ns-gone-while-waiting]") {
    Reset();
    // Thirty new entities, one a tick; the two with the highest ids (the last by id) go first out of the server's
    // World and out of the Peer's sight.
    constexpr K::EntityId kGone = kMany + 29, kHid = kMany + 28;
    Current().script = [](K::ExclusiveWorld<>& world, const std::uint64_t tick) {
        if (tick == 5) {
            for (int i = 0; i < 30; ++i) Spawn(world, kMany + static_cast<K::EntityId>(i), i);
        }
        if (tick == 8) (void)world.Despawn(kGone);
    };
    Current().sight = [](K::ExclusiveWorld<>&, const std::uint64_t tick) -> std::optional<N::PeerVisibility> {
        N::PeerVisibility visibility;
        if (tick >= 8) visibility.Hide(kHid);
        return visibility;
    };
    Rig rig(Options{.spawnBytes = 1});
    bool ever = false;
    rig.RunTo(7);
    REQUIRE(rig.Ledger() != nullptr);
    REQUIRE(rig.Ledger()->spawnWaiting.find(kGone) != rig.Ledger()->spawnWaiting.end());
    rig.RunTo(60, [&] { ever |= rig.Client().Alive(kGone) || rig.Client().Alive(kHid); });
    CHECK_MESSAGE(!ever, "[ns-gone-while-waiting] neither ever arrives");
    CHECK_MESSAGE(AliveIn(rig.Client(), kMany, 28) == 28, "the others arrive");
    CHECK_MESSAGE(rig.Ledger()->spawnWaiting.empty(), "[ns-gone-while-waiting] nothing waits at the end");
    for (std::size_t reason = 0; reason < N::kReplicaDropCount; ++reason) {
        CHECK_MESSAGE(rig.Replica().drops[reason] == 0, "[ns-gone-while-waiting] no despawn for what never came: drop " << reason);
    }
    // The one that waits is hidden the next tick, and what is left fits: nothing waits from then on.
    Reset();
    Current().script = [](K::ExclusiveWorld<>& world, const std::uint64_t tick) {
        if (tick != 5) return;
        for (int i = 0; i < 3; ++i) Spawn(world, kMany + static_cast<K::EntityId>(i), i);
    };
    Current().sight = [](K::ExclusiveWorld<>&, const std::uint64_t tick) -> std::optional<N::PeerVisibility> {
        N::PeerVisibility visibility;
        if (tick >= 6) visibility.Hide(kMany + 2);
        return visibility;
    };
    Rig fits(Options{.spawnBytes = 2 * kPlainSpawn});
    fits.RunTo(5);
    REQUIRE(fits.Ledger() != nullptr);
    REQUIRE(fits.Ledger()->spawnWaiting.find(kMany + 2) != fits.Ledger()->spawnWaiting.end());
    fits.RunTo(20);
    CHECK(!fits.Client().Alive(kMany + 2));
    CHECK_MESSAGE(fits.Ledger()->spawnWaiting.empty(), "[ns-gone-while-waiting] nothing waits once what is left fits");
}

TEST_CASE("spawn_budget: attaching a Placed entity is not counted [ns-placed-not-counted]") {
    Reset();
    Current().script = [](K::ExclusiveWorld<>& world, const std::uint64_t tick) {
        if (tick != 20) return;
        for (int i = 0; i < 10; ++i) Spawn(world, kMany + static_cast<K::EntityId>(i), i);
    };
    // The door is not seen before 20: it is attached in the same tick the ten new entities come.
    Current().sight = [](K::ExclusiveWorld<>&, const std::uint64_t tick) -> std::optional<N::PeerVisibility> {
        N::PeerVisibility visibility;
        if (tick < 20) visibility.Hide(kDoor);
        return visibility;
    };
    Rig rig(Options{.spawnBytes = 1});
    for (K::World* world : {&rig.Server(), &rig.Client()}) {
        world->Insert(kDoor, N::Placed{});
        world->Insert(kDoor, Position{7, 7});
    }
    rig.RunTo(19);
    const std::uint64_t attachesBefore = rig.Replica().attaches;
    bool late = false;
    rig.RunTo(40, [&] {
        if (rig.Replica().appliedStructureTick.value_or(0) >= 20) late |= rig.Replica().attaches == attachesBefore;
    });
    CHECK_MESSAGE(!late, "[ns-placed-not-counted] the door is attached with the first structure of tick 20");
    CHECK_MESSAGE(AliveIn(rig.Client(), kMany, 10) == 10, "the new entities come one a tick");
}

TEST_CASE("spawn_budget: a new holder a Placed entity follows goes with it, attached or replaced [ns-placed-source]") {
    // way 0: the door, hidden before 20, follows a new holder from 20 (attached that tick); way 1: the door, hidden
    // before 20, stops being Placed at 20 and follows a new holder (replaced that tick). Ten more new entities come at
    // 20, the budget one a tick; the new holder's id is the highest (it would come last by id).
    constexpr K::EntityId kNewHolder = 400'950;
    for (const int way : {0, 1}) {
        Reset();
        Current().script = [way](K::ExclusiveWorld<>& world, const std::uint64_t tick) {
            if (tick != 20) return;
            for (int i = 0; i < 10; ++i) Spawn(world, kMany + static_cast<K::EntityId>(i), i);
            Spawn(world, kNewHolder);
            if (way == 1) (void)world.Remove<N::Placed>(kDoor);
            Put(world, kDoor, kNewHolder);
        };
        Current().sight = [](K::ExclusiveWorld<>&, const std::uint64_t tick) -> std::optional<N::PeerVisibility> {
            N::PeerVisibility visibility;
            if (tick < 20) visibility.Hide(kDoor);
            return visibility;
        };
        Rig rig(Options{.item = FollowOnly(), .spawnBytes = 1});
        for (K::World* world : {&rig.Server(), &rig.Client()}) {
            world->Insert(kDoor, N::Placed{});
            world->Insert(kDoor, Position{7, 7});
        }
        rig.RunTo(19);
        bool doorLost = false, late = false;
        rig.RunTo(40, [&] {
            doorLost |= !rig.Client().Alive(kDoor);
            if (rig.Replica().appliedStructureTick.value_or(0) >= 20) late |= !(ItemOf(rig.Client(), kDoor) == TestItemIn{kNewHolder, 0});
        });
        INFO("way " << way);
        CHECK_MESSAGE(!doorLost, "[ns-placed-source] the door is never removed at the client");
        CHECK_MESSAGE(!late, "[ns-placed-source] the door is in its new holder with the first structure of tick 20");
        CHECK_MESSAGE(rig.Replica().replaces == (way == 1 ? 1u : 0u), "[ns-placed-source] replaced once (way 1), else never: " << rig.Replica().replaces);
        CHECK_MESSAGE(AliveIn(rig.Client(), kMany, 10) == 10, "the others come one a tick");
    }
}

TEST_CASE("spawn_budget: a new target an entity at the client keeps without it does not skip the budget [ns-exception-holding-only]") {
    Reset();
    // A, at the client, sits from 20 in a new vehicle (TestSeat withholds only its own component); thirty new
    // entities come that tick, the budget one a tick, the vehicle's id the highest.
    constexpr K::EntityId kNewVehicle = 400'960;
    Current().script = [](K::ExclusiveWorld<>& world, const std::uint64_t tick) {
        if (tick == 5) Spawn(world, kA);
        if (tick == 20) {
            for (int i = 0; i < 30; ++i) Spawn(world, kMany + static_cast<K::EntityId>(i), i);
            Spawn(world, kNewVehicle);
            (void)world.Insert(kA, TestSeat{kNewVehicle});
        }
    };
    Rig rig(Options{.seat = WithholdComponent(), .spawnBytes = 1});
    rig.RunTo(19);
    REQUIRE(rig.Client().Alive(kA));
    bool aLost = false;
    rig.RunTo(70, [&] { aLost |= !rig.Client().Alive(kA); });
    REQUIRE(rig.Ledger() != nullptr);
    CHECK_MESSAGE(!aLost, "A stays at the client");
    CHECK_MESSAGE(rig.Ledger()->componentsWithheld >= 1, "[ns-exception-holding-only] the seat waits for its vehicle: " << rig.Ledger()->componentsWithheld);
    CHECK_MESSAGE((rig.Client().Get<TestSeat>(kA) != nullptr && rig.Client().Get<TestSeat>(kA)->vehicle == kNewVehicle), "in the vehicle at the end");
}

TEST_CASE("spawn_budget: K3, an entity that waited is entered when it comes, never NotSent [ns-k3]") {
    Reset();
    Current().script = [](K::ExclusiveWorld<>& world, const std::uint64_t tick) {
        if (tick != 5) return;
        for (int i = 0; i < 20; ++i) Spawn(world, kMany + static_cast<K::EntityId>(i), i);
    };
    Rig rig(Options{.k3 = true, .spawnBytes = 2 * kPlainSpawn});
    rig.RunTo(90);
    CHECK_MESSAGE(AliveIn(rig.Client(), kMany, 20) == 20, "[ns-k3] all of them at the client");
    CHECK_MESSAGE(rig.Replica().inboxNotSent == 0, "[ns-k3] none written NotSent: " << rig.Replica().inboxNotSent);
    CHECK_MESSAGE(rig.Replica().inboxEntries >= 20, "[ns-k3] each entered: " << rig.Replica().inboxEntries);
    bool same = true;
    for (int i = 0; i < 20; ++i) {
        const K::EntityId id = kMany + static_cast<K::EntityId>(i);
        const Position* client = rig.Client().Get<Position>(id);
        const Position* server = rig.Server().Get<Position>(id);
        same &= client != nullptr && server != nullptr && client->x == server->x && client->y == server->y;
    }
    CHECK_MESSAGE(same, "[ns-k3] each with the server's values");
    REQUIRE(rig.Ledger() != nullptr);
    CHECK(rig.Ledger()->spawnsDeferred > 0);
}

TEST_CASE("spawn_budget: items are never in two places nor where the server never had them, under a budget [nr-conservation]") {
    for (const bool k3 : {false, true}) {
        const Conservation result = RunConservation({.seed = 41u, .follow = true, .k3 = k3, .spawnBytes = 2 * kItemSpawn});
        INFO("k3 " << k3);
        CHECK_MESSAGE(result.pairsNeverAtServer == 0, "[nr-conservation] budget: an (item, holder) the server never had: " << result.pairsNeverAtServer);
        CHECK_MESSAGE(result.notAServerState == 0, "[nr-conservation] budget: an item where the server had it at no applied tick: " << result.notAServerState);
        CHECK_MESSAGE(result.endMismatch == 0, "[nr-conservation] budget: at the end, a seen item's relationship is the server's: " << result.endMismatch
                                                                                                                                  << " (" << result.detail << ")");
        CHECK_MESSAGE(result.rejected == 0, "[nr-conservation] budget: none rejected");
        CHECK_MESSAGE(result.spawnsDeferred > 0, "the budget bound: " << result.spawnsDeferred);
    }
}
