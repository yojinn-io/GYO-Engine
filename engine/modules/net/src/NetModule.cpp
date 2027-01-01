#include "engine/net/NetModule.hpp"

#include <algorithm>
#include <cmath>
#include <random>
#include <string>
#include <utility>

#include "engine/authority/AuthorityStrategy.hpp"
#include "engine/authority/Consistency.hpp"
#include "engine/authority/Registrations.hpp"
#include "engine/base/Fnv1a.hpp"
#include "engine/entity_ids/RangeAllotter.hpp"
#include "engine/kernel/Params.hpp"
#include "engine/kernel/World.hpp"
#include "engine/net/UdpLink.hpp"
#include "engine/orchestration/ScheduleSkeleton.hpp"
#include "engine/orchestration/WorldSwap.hpp"
#include "engine/rollback/Registrations.hpp"
#include "engine/rollback/RollbackStrategy.hpp"
#include "engine/rollback/Runtime.hpp"
#include "engine/world_time/TimeTypes.hpp"
#include "engine/world_time/WorldTimeModule.hpp"

#include "ServerReady.hpp"

namespace GYO::Engine::Net {
namespace {

// The net Module's own Systems that its other Systems order against.
struct ReceiveNetSystem final {
    static constexpr std::string_view kName = "ReceiveNet";
};
struct SendNetSystem final {
    static constexpr std::string_view kName = "SendNet";
};
struct SendInputsSystem final {
    static constexpr std::string_view kName = "SendInputs";
};
struct TakeJoinSystem final {
    static constexpr std::string_view kName = "TakeJoin";
};

using Detail::SystemResult;

std::uint64_t RandomSeed() {
    std::random_device device;
    return (static_cast<std::uint64_t>(device()) << 32) ^ device();
}

// Main/First (the apply point "in", O-12): every waiting datagram into the connection layer; every connection has
// its Peer entity (spawned with PeerConnected; after the server's World was replaced, the open connections get new
// ones and an empty ledger, paused until their client World asks for this World), and one that ended is despawned
// with PeerDisconnected. A Link failure since the last frame is told with NetLinkFailed. Only a World in its place
// (Orchestration's WorldSwap) touches the connection layer (revision 2, 2.1a); every other net System follows what
// this one read.
SystemResult ReceiveNet(Kernel::ResMut<NetWorldLink> link, Kernel::Res<NetConnectTarget> target, Kernel::Res<Orchestration::WorldSwap> swap,
                        Kernel::Spawn<Kernel::Bundle<Peer, PeerLedger>> spawn, Kernel::Despawn despawn,
                        Kernel::MessageWriter<PeerConnected> connected, Kernel::MessageWriter<PeerReady> ready,
                        Kernel::MessageWriter<PeerDisconnected> disconnected, Kernel::MessageWriter<NetLinkFailed> failed) {
    const bool swappedIn = swap.Present() && swap->swappedIn;
    if (link.Read().swappedIn != swappedIn) link->swappedIn = swappedIn;
    if (!swappedIn) return {};
    NetWorldLink& world = *link;
    NetService& service = *world.service;
    if (world.role == NetRole::Server) {
        // The first server World in its place makes the host; each one, at its first frame there, is the one the
        // connections are told of (2.1b): what the one before held for them is lost.
        service.StartServer();
        if (!world.announced) {
            world.announced = true;
            service.AnnounceServerWorld(world.generation);
        }
    }
    if (world.targetPending) {
        // A client World's first frame (D-8): its connection. The same live one goes on; another, or none, ends it.
        // Every client World asks for the server World it mirrors with a resync (ApplyReplication).
        world.targetPending = false;
        service.SetTarget(target.Present() ? &*target : nullptr, service.Now());
    }
    service.Pump(service.Now());
    if (service.LinkFailures() > world.reportedLinkFailures) {
        world.reportedLinkFailures = service.LinkFailures();
        const auto& last = service.LastLinkFailure();
        failed.Send(NetLinkFailed{service.LinkFailures(), last ? last->code : NetFailureCode::LinkFailed,
                                  last ? Base::Describe(*last) : std::string{}});
    }
    if (ServerHost* server = service.Server()) {
        for (const HostEvent& event : server->TakeEvents()) {
            if (event.kind != HostEventKind::Disconnected) continue;
            const auto found = world.peers.find(event.connectionId);
            Kernel::EntityId entity = 0;
            if (found != world.peers.end()) {
                entity = found->second;
                despawn.Entity(entity);
                world.peers.erase(found);
            }
            world.ready.erase(event.connectionId);
            world.untold.erase(event.connectionId);
            disconnected.Send(PeerDisconnected{entity, event.userId, event.reason, {}});
        }
        for (const std::uint32_t id : server->ConnectionIds()) {
            if (world.peers.count(id) != 0) continue;
            const std::uint64_t userId = server->UserIdOf(id);
            // The connection's epoch (R2): a new connection's, or the one a client World set with its resync before
            // this server World was made.
            PeerLedger ledger;
            ledger.epoch = server->EpochOf(id);
            // The World generation gate: nothing of this World is sent to the Peer until its client World asks for
            // this World with a resync (ReplicateOut).
            auto peer = spawn.New(Peer{id, userId, {}}, std::move(ledger));
            if (!peer) return Base::Err(std::move(peer).error());
            world.peers[id] = *peer;
            // The connection is told of this server World (2.2), after whatever the one before sent it.
            world.untold.insert(id);
            connected.Send(PeerConnected{*peer, userId});
        }
        for (auto it = world.untold.begin(); it != world.untold.end();) {
            Connection* connection = server->Find(*it);
            if (connection == nullptr || Detail::TellServerWorld(*connection, world.generation)) {
                it = world.untold.erase(it);
            } else {
                ++it;
            }
        }
        // Each Peer whose client World asked for this server World and was not refused (its resync, read at the end of
        // a frame): from now on what this World writes to it is sent. Once per client World (its epoch) in this World;
        // a replacing World has its own (2.4).
        for (const auto& [id, peer] : world.peers) {
            if (!Detail::ReadyFor(*server, id, world.generation)) continue;
            const std::uint32_t epoch = server->EpochOf(id);
            const auto told = world.ready.find(id);
            if (told != world.ready.end() && told->second == epoch) continue;
            world.ready[id] = epoch;
            ready.Send(PeerReady{peer, server->UserIdOf(id), epoch});
        }
        return {};
    }
    const ClientSession* client = service.Client();
    if (client == nullptr) {
        // The connection was ended for another World (a replacement's beforeSwap ran this World's frame, then the
        // replacement failed and this World stayed): its Peer goes, as for any end.
        if (world.clientPeer != 0) {
            despawn.Entity(world.clientPeer);
            disconnected.Send(PeerDisconnected{world.clientPeer, 0, DisconnectReason::Closed, "the connection was ended for another World"});
            world.clientPeer = 0;
        }
        return {};
    }
    const ClientState state = client->State();
    if ((state == ClientState::Connected || state == ClientState::Interrupted) && world.clientPeer == 0) {
        auto peer = spawn.New(Peer{client->Accepted()->connectionId, client->Request().userId, {}}, PeerLedger{});
        if (!peer) return Base::Err(std::move(peer).error());
        world.clientPeer = *peer;
        world.clientEndReported = false;
        connected.Send(PeerConnected{*peer, client->Request().userId});
    } else if (state == ClientState::Disconnected && !world.clientEndReported) {
        const Kernel::EntityId entity = world.clientPeer;
        if (entity != 0) despawn.Entity(entity);
        world.clientPeer = 0;
        world.clientEndReported = true;
        disconnected.Send(PeerDisconnected{entity, client->Request().userId, client->Ended()->reason, client->Ended()->detail});
    }
    return {};
}

// A K3 client's decide stage, before RunRollback: the client's own Peer entity gets KeepThroughRollback.
SystemResult KeepPeerInBeing(Kernel::ExclusiveWorld<> world) {
    auto peer = world.Read<NetWorldLink>([](const NetWorldLink& link) { return link.clientPeer; });
    if (!peer || !peer->has_value() || **peer == 0) return {};
    auto marked = world.Read<Rollback::KeepThroughRollback>(**peer, [](const Rollback::KeepThroughRollback&) { return true; });
    if (marked && marked->has_value()) return {};
    auto inserted = world.Insert(**peer, Rollback::KeepThroughRollback{});
    if (!inserted) return Base::Err(std::move(inserted).error());
    return {};
}

// Main/Last (the apply point "out", O-12): the connection layer's datagrams, stamped with the World's tick and, at the
// server, its own generation (2.1b); then the Peers' drop counts. Nothing from a World not in its place (2.1a).
SystemResult SendNet(Kernel::ResMut<NetWorldLink> link, Kernel::Res<WorldTime::Tick> tick, Kernel::Query<Kernel::Write<Peer>> peers) {
    if (!link.Read().swappedIn) return {};
    NetWorldLink& world = *link;
    NetService& service = *world.service;
    const NetTime now = service.Now();
    const std::uint32_t generation = world.role == NetRole::Server ? world.generation : 0;
    service.Flush(now, Stamp{static_cast<std::uint32_t>(tick->value), generation});
    if (ServerHost* server = service.Server()) {
        for (const auto& [id, entity] : world.peers) {
            const Connection* connection = server->Find(id);
            auto peer = peers.GetMut<Peer>(entity);
            if (connection != nullptr && peer) peer->drops = connection->Stats().drops;
        }
    } else if (ClientSession* client = service.Client(); client != nullptr && world.clientPeer != 0) {
        auto peer = peers.GetMut<Peer>(world.clientPeer);
        if (const Connection* connection = client->Transport(); connection != nullptr && peer) peer->drops = connection->Stats().drops;
    }
    return {};
}

} // namespace

void NetModule::Configure(Orchestration::ProductSetup& setup) {
    const NetProductOptions* given = setup.Options<NetProductOptions>();
    if (given == nullptr) return; // G-1: no settings, nothing made, no socket opened
    NetProductOptions options = *given;
    // The product's channels (NT-E8): a name each, not empty, not twice, a resend factor finite and not negative; with
    // the net Module's four, at most kMaxChannels (the channel is a byte on the wire). Refused like NT-E4: no NetService
    // is made, and the Product is not built.
    if (kFirstProductChannel + options.channels.size() > kMaxChannels) {
        setup.Report("NT-E8", "the net Module's channels: " + std::to_string(options.channels.size()) + " product channels and its own " +
                                  std::to_string(kFirstProductChannel) + " are more than " + std::to_string(kMaxChannels));
        return;
    }
    for (std::size_t i = 0; i < options.channels.size(); ++i) {
        const std::string& name = options.channels[i].name;
        if (name.empty()) {
            setup.Report("NT-E8", "the net Module's channels: product channel " + std::to_string(i) + " has no name");
            return;
        }
        for (std::size_t j = 0; j < i; ++j) {
            if (options.channels[j].name == name) {
                setup.Report("NT-E8", "the net Module's channels: the name '" + name + "' is given twice");
                return;
            }
        }
        const double factor = options.channels[i].resendFactor;
        if (!std::isfinite(factor) || factor < 0.0) {
            setup.Report("NT-E8", "the net Module's channels: the channel '" + name + "' has a resendFactor that is not a finite, "
                                  "non-negative number");
            return;
        }
    }
    // NT-E8: a connection-scoped message's name is its identity, given once. NT-E7: its channel is one of the
    // product's, and carries messages from the server.
    for (std::size_t i = 0; i < options.connectionMessages.size(); ++i) {
        const auto& message = options.connectionMessages[i];
        for (std::size_t j = 0; j < i; ++j) {
            if (options.connectionMessages[j]->name == message->name) {
                setup.Report("NT-E8", "the net Module's connection-scoped messages: the name '" + message->name + "' is given twice");
                return;
            }
        }
        const auto channel = std::find_if(options.channels.begin(), options.channels.end(),
                                          [&](const NetChannel& c) { return c.name == message->channel; });
        if (channel == options.channels.end() || channel->direction == ChannelDirection::ClientToServer) {
            setup.Report("NT-E7", "the connection-scoped message '" + message->name + "' is on the channel '" + message->channel + "', which " +
                                      (channel == options.channels.end() ? "is not one of the Product's (NetProductOptions::channels)"
                                                                         : "does not carry messages from the server"));
            return;
        }
    }
    // The transport's channels are the net Module's: its own four (kStructureChannel to kInputsChannel), then the
    // product's in their order.
    const auto sync = SyncChannelSettings();
    std::vector<ChannelSettings> channels(sync.begin(), sync.end());
    for (const NetChannel& channel : options.channels) {
        ChannelSettings settings{channel.kind, channel.priority};
        settings.resendFactor = channel.resendFactor;
        settings.resendMinDelay = channel.resendMinDelay;
        channels.push_back(settings);
    }
    options.session.transport.channels = std::move(channels);
    std::shared_ptr<Link> link = options.link;
    // A server listens from the start; a client's socket opens with its first NetConnectTarget (net-connect-target
    // 4.5: a Product whose client Worlds never name a server never opens one).
    if (!link && options.role == NetRole::Server) {
        auto opened = UdpLink::Open(options.bind);
        if (!opened) {
            setup.Report("NT-E4", "the net Module could not open its UDP socket: " + Base::Describe(opened.error()));
            return;
        }
        link = std::make_shared<UdpLink>(std::move(*opened));
    }
    const std::uint64_t seed = options.seed.value_or(RandomSeed());
    setup.Buffer().Create<NetService>(std::move(options), std::move(link), seed, seed ^ 0xA0761D6478BD642Full);
}

void NetModule::Build(Orchestration::WorldSetup& setup) {
    // The table NetEntry appends to, in every World the Module is built into (it registers nothing in the kernel).
    NetRegistrations& table = setup.Buffer().Create<NetRegistrations>();
    const NetWorldOptions* role = setup.Options<NetWorldOptions>();
    if (role == nullptr) return; // G-1: a World without a role registers nothing
    Kernel::Registrar& r = setup.Registrar();
    r.Component<Peer>({.name = "Peer"});
    r.Component<PeerLedger>({.name = "PeerLedger"});
    r.Component<PeerControls>({.name = "PeerControls"});
    r.Component<PeerVisibility>({.name = "PeerVisibility"});
    r.Component<NetPriority>({.name = "NetPriority"});
    r.Component<Placed>({.name = "Placed"});
    r.Component<WhenHidden>({.name = "WhenHidden"});
    r.Component<NotReceiving>({.name = "NotReceiving"});
    table.role = role->role;
    r.Resource<NetWorldLink>({.name = "NetWorldLink"});
    r.Resource<NetWorldRole>({.name = "NetWorldRole"});
    r.Message<PeerConnected>({.name = "PeerConnected"});
    r.Message<PeerReady>({.name = "PeerReady"});
    r.Message<PeerDisconnected>({.name = "PeerDisconnected"});
    r.Message<NetLinkFailed>({.name = "NetLinkFailed"});
    // A client World's connection (D-8): put by the product's prepare function or a replacement's extra.
    r.Resource<NetConnectTarget>({.name = "NetConnectTarget"});
    r.AddSystem<&ReceiveNet>(Detail::MountedAt(std::string(ReceiveNetSystem::kName), Orchestration::DefaultSchedules::first));
    r.AddSystem<&SendNet>(Detail::MountedAt(std::string(SendNetSystem::kName), Orchestration::DefaultSchedules::last));
    const std::string reason = "the net Module's apply point: each end runs its own connection layer";
    Detail::MarkOneEnd(setup, "ReceiveNet", reason);
    Detail::MarkOneEnd(setup, "SendNet", reason);
    if (role->role == NetRole::Server) {
        r.Resource<NetOutbox>({.name = "NetOutbox"});
        r.Resource<NetPlacedRecord>({.name = "NetPlacedRecord"});
        r.Resource<NetInbox>({.name = "NetInbox"});
        Kernel::SystemOptions out = Detail::MountedAt("ReplicateOut", Orchestration::DefaultSchedules::last);
        out.mounts.front().before.push_back(SendNetSystem{});
        r.AddSystem<&Detail::ReplicateOut>(std::move(out));
        Detail::MarkOneEnd(setup, "ReplicateOut", "the net Module reads the server's World for its clients");
        Kernel::SystemOptions inputs = Detail::MountedAt("ReceiveInputs", Orchestration::DefaultSchedules::first);
        inputs.mounts.front().after.push_back(ReceiveNetSystem{});
        r.AddSystem<&Detail::ReceiveInputs>(std::move(inputs));
        Detail::MarkOneEnd(setup, "ReceiveInputs", "the net Module fills the Peers' input buffers at the server");
        Kernel::SystemOptions clientMessages = Detail::MountedAt("ReceiveClientMessages", Orchestration::DefaultSchedules::first);
        clientMessages.mounts.front().after.push_back(ReceiveNetSystem{});
        r.AddSystem<&Detail::ReceiveClientMessages>(std::move(clientMessages));
        Detail::MarkOneEnd(setup, "ReceiveClientMessages", "the net Module reads the clients' messages at the server");
    } else {
        r.Resource<NetReplicaState>({.name = "NetReplicaState"});
        r.Message<ServerWorldReplaced>({.name = "ServerWorldReplaced"});
        r.Message<ServerWorldRefused>({.name = "ServerWorldRefused"});
        r.Message<JoinServerWorld>({.name = "JoinServerWorld"});
        Kernel::SystemOptions apply = Detail::MountedAt("ApplyReplication", Orchestration::DefaultSchedules::first);
        apply.mounts.front().after.push_back(ReceiveNetSystem{});
        // A rollback that decides in this stage too decides with this frame's confirmed point (WriteWaiting, after it,
        // takes that point as decided).
        apply.mounts.front().before.push_back(Rollback::RunRollbackSystem{});
        r.AddSystem<&Detail::ApplyReplication>(std::move(apply));
        r.AddSystem<&Detail::NotifyReplica>(Detail::MountedAt("NotifyReplica", Orchestration::DefaultSchedules::preUpdate));
        r.AddSystem<&Detail::TakeJoin>(Detail::MountedAt(std::string(TakeJoinSystem::kName), Orchestration::DefaultSchedules::last));
        Detail::MarkOneEnd(setup, "TakeJoin", "the net Module reads the client World's join at the client");
        // The join's resync in the frame the author wrote it (revision 2, 2.5): after TakeJoin, out with this frame's
        // datagrams.
        Kernel::SystemOptions sendJoin = Detail::MountedAt("SendJoin", Orchestration::DefaultSchedules::last);
        sendJoin.mounts.front().after.push_back(TakeJoinSystem{});
        sendJoin.mounts.front().before.push_back(SendNetSystem{});
        r.AddSystem<&Detail::SendJoin>(std::move(sendJoin));
        Detail::MarkOneEnd(setup, "SendJoin", "the net Module sends the client World's join at the client");
        // The clock sync (D-9): a Tick writer of the time Module's list (WT-5), at the client only.
        r.Resource<ClockSync>({.name = "ClockSync"});
        Kernel::SystemOptions clock = Detail::MountedAt("SyncClock", Orchestration::DefaultSchedules::last);
        clock.mounts.front().before.push_back(SendInputsSystem{});
        r.AddSystem<&Detail::SyncClock>(std::move(clock));
        WorldTime::WorldTimeModule::AddTickWriter(setup, "SyncClock");
        Detail::MarkOneEnd(setup, "SyncClock", "the net Module's clock sync moves the client's Tick toward the Match's");
        Kernel::SystemOptions inputs = Detail::MountedAt(std::string(SendInputsSystem::kName), Orchestration::DefaultSchedules::last);
        inputs.mounts.front().before.push_back(SendNetSystem{});
        r.AddSystem<&Detail::SendInputs>(std::move(inputs));
        Detail::MarkOneEnd(setup, "SendInputs", "the net Module sends the client's inputs");
        // It writes the replicated components (decision data at K2) at the client only.
        Detail::MarkOneEnd(setup, "ApplyReplication", "the net Module writes the server's values at the client");
        // K3: the client's own Peer entity is the connection's, made outside the step; a rollback leaves it in being
        // (the rollback Module's KeepThroughRollback), or the first rollback to a point before it connected removes it.
        const auto* k3 = setup.Options<Rollback::RollbackOptions>();
        if (k3 != nullptr && k3->strategy != nullptr) {
            // The schedule of RunRollback (RollbackOptions::frameSchedule).
            const auto* time = setup.Options<WorldTime::WorldTimeOptions>();
            const auto besideRollback = [&](const std::string_view name) {
                Kernel::SystemOptions options = Detail::MountedAt(std::string(name), k3->decideStage);
                if (!k3->frameSchedule.empty()) {
                    options.mounts.front().schedule = k3->frameSchedule;
                } else if (time != nullptr) {
                    options.mounts.front().schedule = time->frameSchedule;
                }
                return options;
            };
            // In the rollback's decide stage, before it decides: the Peer ReceiveNet spawned is there after First's
            // sync point.
            Kernel::SystemOptions keep = besideRollback("KeepPeerInBeing");
            keep.mounts.front().before.push_back(Rollback::RunRollbackSystem{});
            r.AddSystem<&KeepPeerInBeing>(std::move(keep));
            Detail::MarkOneEnd(setup, "KeepPeerInBeing", "the net Module keeps the client's own Peer out of its rollbacks");
            // The values that wait for an entity a rollback brings back: in the rollback, before the steps run again
            // (they see the entity whole), and after the decision for a confirmed point that needed no rollback.
            Kernel::SystemOptions write = besideRollback("WriteWaiting");
            write.mounts.front().after.push_back(Rollback::RunRollbackSystem{});
            write.mounts.push_back(Kernel::Mount{.schedule = std::string(Rollback::kRollbackRestoredSchedule),
                                                 .stage = std::string(Rollback::kRollbackRestoredStage)});
            r.AddSystem<&Detail::WriteWaiting>(std::move(write));
            Detail::MarkOneEnd(setup, "WriteWaiting", "the net Module writes the server's values at the client");
        }
    }

    NetService* service = setup.ProductBuffer().Find<NetService>();
    // The Product's connection-scoped messages (revision 2, 2.3): every World with a net role gets them alike.
    if (service != nullptr) {
        for (const auto& message : service->ConnectionMessages()) message->Install(setup, role->role);
    }
    const NetRole worldRole = role->role;
    const std::optional<IdRange> givenRange = role->idRange;
    const NetJoin join = role->join;
    const auto* authority = setup.Options<Authority::AuthorityOptions>();
    const bool strategy = authority != nullptr && authority->strategy != nullptr;
    // K3 (D-5): a client World with a rollback strategy writes what rolls back into the rollback Module's inbox.
    const auto* rollbackOptions = setup.Options<Rollback::RollbackOptions>();
    const std::shared_ptr<Rollback::RollbackStrategy> rollbackStrategy =
        worldRole == NetRole::Client && rollbackOptions != nullptr ? rollbackOptions->strategy : nullptr;
    setup.Prepare([service, worldRole, givenRange, join, strategy, rollbackStrategy, &table](Kernel::World& world)
                      -> Base::Result<void, Orchestration::OrchestrationError> {
        // Check reported a World with a role and no NetService (NT-E1): no World is built then.
        NetWorldLink link;
        link.service = service;
        link.role = worldRole;
        link.idRange = givenRange;
        link.join = join;
        link.registry = std::make_shared<const NetRegistry>(table.registry);
        link.valueBytesPerTick = table.valueBytesPerTick;
        link.spawnBytesPerTick = table.spawnBytesPerTick;
        if (rollbackStrategy) {
            link.rollsBack = true;
            link.rollbackDepth = rollbackStrategy->DefaultInputLength();
            const auto* rollback = world.Resource<Rollback::RollbackRegistry>();
            for (const auto& entry : link.registry->components) {
                const Rollback::DataRecord* record = rollback != nullptr ? rollback->Data(entry->key) : nullptr;
                link.rollbackComponents.push_back(record != nullptr && record->kind == Rollback::DataKind::Component);
            }
            for (const auto& entry : link.registry->resources) {
                const Rollback::DataRecord* record = rollback != nullptr ? rollback->Data(entry->key) : nullptr;
                link.rollbackResources.push_back(record != nullptr && record->kind == Rollback::DataKind::Resource);
            }
        }
        if (strategy) {
            auto fingerprint = Authority::ConsistencyFingerprintOf(world);
            if (fingerprint) link.fingerprint = fingerprint->Text();
        }
        world.SetResource(NetWorldRole{worldRole});
        if (service != nullptr) {
            if (worldRole == NetRole::Server) {
                // Its own generation from now on, whether it takes its place or not (2.1b).
                link.generation = service->BeginServerWorld();
                world.SetResource(NetOutbox{});
                world.SetResource(NetPlacedRecord{});
                world.SetResource(NetInbox{});
            } else {
                NetReplicaState state;
                // B1, R2: the epoch grows with every client World of the Product. The World tells it with its resync,
                // on a new connection or on one made for an earlier World (ApplyReplication, SendJoin).
                const std::uint32_t clientWorlds = service->BeginClientWorld();
                state.epoch = clientWorlds - 1;
                world.SetResource(std::move(state));
                world.SetResource(ClockSync{});
            }
            if (worldRole == NetRole::Client) {
                // Whom it connects to is the World's NetConnectTarget, which the product's prepare functions and a
                // replacement's extra put after this one: read at the World's first frame (ReceiveNet).
                link.targetPending = true;
            }
        }
        world.SetResource(std::move(link));
        return {};
    });
}

void NetModule::Check(const Kernel::FrozenRegistry&, Orchestration::WorldCheck& context) {
    const NetWorldOptions* role = context.Options<NetWorldOptions>();
    if (role == nullptr) return;
    NetService* service = context.ProductBuffer().Find<NetService>();
    if (service == nullptr) {
        context.Report("NT-E1", "World '" + context.WorldName() +
                                    "' has a net role (NetWorldOptions) but the Product has no net settings (NetProductOptions)");
        return;
    }
    if (service->Role() != role->role) {
        context.Report("NT-E2", "World '" + context.WorldName() + "' has another net role than the Product's NetProductOptions");
        return;
    }
    if (!service->Bind(context.WorldName())) {
        context.Report("NT-E3", "World '" + context.WorldName() + "' has a net role, but another World of the Product has one");
    }
    // NT-E7: a message's channel is one of the product's, and carries the message's way.
    if (const NetRegistrations* table = context.Buffer().Find<NetRegistrations>(); table != nullptr) {
        auto check = [&](const MessageEntryBase& entry, const ChannelDirection way, const char* what) {
            // Resolved once, when the message was registered (NetEntry): the transport index the senders use.
            const std::optional<std::size_t> index = entry.channelIndex;
            if (!index) {
                context.Report("NT-E7", "World '" + context.WorldName() + "': the " + what + " '" + entry.name + "' is on the channel '" +
                                            entry.channel + "', which is not one of the Product's (NetProductOptions::channels)");
                return;
            }
            const ChannelDirection direction = service->Options().channels[*index - kFirstProductChannel].direction;
            if (direction != way && direction != ChannelDirection::Both) {
                context.Report("NT-E7", "World '" + context.WorldName() + "': the " + what + " '" + entry.name + "' is on the channel '" +
                                            entry.channel + "', which does not carry messages that way");
            }
        };
        for (const auto& entry : table->registry.messages) check(*entry, ChannelDirection::ServerToClient, "server message");
        for (const auto& entry : table->registry.clientMessages) check(*entry, ChannelDirection::ClientToServer, "client message");
    }
    // K3 (B2 of PR-2's review; the user's U2 (a)): a replicated Resource that rolls back reaches the rollback Module
    // only as ResourceValue<R>, which needs the value type to be the Resource. With another value type its apply
    // would write it in First (R-2 premise 5): refused, as K3 was before step 4.
    const auto* rollback = context.Options<Rollback::RollbackOptions>();
    const NetRegistrations* net = context.Buffer().Find<NetRegistrations>();
    const Rollback::RollbackRegistrations* rollbackTable = context.Buffer().Find<Rollback::RollbackRegistrations>();
    if (role->role == NetRole::Client && rollback != nullptr && rollback->strategy != nullptr && net != nullptr && rollbackTable != nullptr) {
        const Rollback::RollbackRegistry registry = Rollback::Resolve(*rollbackTable).registry;
        for (const auto& entry : net->registry.resources) {
            const Rollback::DataRecord* record = registry.Data(entry->key);
            if (record == nullptr || record->kind != Rollback::DataKind::Resource || entry->toInbox) continue;
            context.Report("NT-E6", "World '" + context.WorldName() + "' is a client with a rollback strategy (K3): the replicated Resource '" +
                                        entry->name + "' rolls back, and its value type is not the Resource (ReplicateResource<R, V>); "
                                        "K3 writes a rolling-back Resource only into the rollback inbox, as the Resource itself");
        }
    }
}

} // namespace GYO::Engine::Net
