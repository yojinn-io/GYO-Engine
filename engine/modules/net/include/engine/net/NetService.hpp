#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "engine/net/ClientSession.hpp"
#include "engine/net/Handshake.hpp"
#include "engine/net/Link.hpp"
#include "engine/net/ServerHost.hpp"
#include "engine/os/SocketAddress.hpp"

// The Product's network object (declaration D-3, the transport object; orchestration O-15): the Link and the
// connection layer, one per Product, in the Product's buffer. NetModule makes it in Configure when the product
// description carries NetProductOptions; without them nothing is made and no socket is opened (G-1). The World's
// receive and send Systems reach it through a Resource NetModule puts there when the World is prepared.

namespace GYO::Engine::Net {

enum class NetRole : std::uint8_t { Server = 1, Client };

// The transport channels of the net Module (both ends; net channels declaration 4.3, after bevy_replicon's
// ServerChannel::{Updates, Mutations} and ClientChannel::MutationAcks, src/shared/backend/channels.rs:38-49), each one
// way; then the product's channels (NetProductOptions::channels) from kFirstProductChannel on.
// Server to client, Ordered Reliable: the structure updates, applied whole and in order.
inline constexpr std::size_t kStructureChannel = 0;
// Server to client, Unreliable: the value parts. Every value and diff of one (entity, wire) goes here, one stream
// (NT-12 (5)).
inline constexpr std::size_t kValuesChannel = 1;
// Client to server, Ordered Reliable: the confirmations, the resyncs and the requests for a whole value (DiffReset),
// read in the order the client wrote them (NT-12 (6)).
inline constexpr std::size_t kConfirmChannel = 2;
// Client to server, Unreliable: the inputs (D-11).
inline constexpr std::size_t kInputsChannel = 3;
inline constexpr std::size_t kFirstProductChannel = 4;

// The priorities of the net Module's own channels: its reliable ones go into a packet before its unreliable ones. A
// product channel compares with them (ChannelSettings::priority).
inline constexpr std::int32_t kSyncReliablePriority = 1;
inline constexpr std::int32_t kSyncUnreliablePriority = 0;

// The settings of the net Module's own channels, by their index (the transport's default resend settings).
[[nodiscard]] inline std::array<ChannelSettings, kFirstProductChannel> SyncChannelSettings() {
    std::array<ChannelSettings, kFirstProductChannel> settings{};
    settings[kStructureChannel] = {ChannelKind::OrderedReliable, kSyncReliablePriority};
    settings[kValuesChannel] = {ChannelKind::Unreliable, kSyncUnreliablePriority};
    settings[kConfirmChannel] = {ChannelKind::OrderedReliable, kSyncReliablePriority};
    settings[kInputsChannel] = {ChannelKind::Unreliable, kSyncUnreliablePriority};
    return settings;
}

// Which way a product channel carries messages: a server message needs ServerToClient or Both, a client message
// ClientToServer or Both (NT-E7). The two directions of a channel are separate streams.
enum class ChannelDirection : std::uint8_t { ServerToClient = 1, ClientToServer, Both };

// One of the product's channels (NetProductOptions::channels; net channels declaration 4.1), after the net Module's
// own four: the messages registered on it (NetEntry::ServerMessage, ClientMessage, by its name) share its kind and its
// order, and wait only behind each other (lightyear crates/transport/transport/src/channel/registry.rs, a channel the
// author registers with its mode, direction and priority).
struct NetChannel final {
    std::string name;
    ChannelKind kind = ChannelKind::OrderedReliable;
    ChannelDirection direction = ChannelDirection::Both;
    // Pieces of a higher priority go into a packet first (ChannelSettings::priority).
    std::int32_t priority = 0;
    // The reliable kinds' resend delay: max(resendFactor x RTT, resendMinDelay) (ChannelSettings).
    double resendFactor = ChannelSettings{}.resendFactor;
    NetTime resendMinDelay = ChannelSettings{}.resendMinDelay;
};

// A connection-scoped server message's registration (Replication.hpp: AddConnectionMessage).
struct ConnectionMessageEntryBase;

// ProductDescription::options.
struct NetProductOptions final {
    NetRole role = NetRole::Server;
    // UDP: the local address to bind (a server's listening port; a client usually any address, port 0).
    OS::SocketAddress bind = OS::SocketAddress::Any(0);
    // Instead of UDP: a Link the product or a test gives (a MemoryLink end).
    std::shared_ptr<Link> link;
    // Whom a client connects to is not here: each client World says it (NetConnectTarget, net page D-8).
    // The thresholds and the transport's settings; its channels are the net Module's (Configure sets them: its own
    // four, then channels below).
    SessionSettings session;
    // The product's channels. Both ends list the same ones in the same order (the protocol hash compares them): a
    // name each, not empty, not twice (NT-E8).
    std::vector<NetChannel> channels;
    // The connection-scoped server messages (revision 2, 2.3), registered here once (AddConnectionMessage), not in the
    // Worlds: both ends list the same ones, in any order (the transport hash compares them, by name); a name each.
    // Every World with a net role gets them (NetModule::Build).
    std::vector<std::shared_ptr<const ConnectionMessageEntryBase>> connectionMessages;
    // A server's product decides before a client is accepted (an Err: Refused).
    ServerHost::Admission admission;
    // The time of the IO layer (liveness and RTT only, never decision data, D-9); none: core/time's monotonic
    // clock.
    std::function<NetTime()> clock;
    // Seeds a server's challenge secret and connection ids; none: std::random_device.
    std::optional<std::uint64_t> seed;
};

// The connection a client World makes (net page D-8, net-connect-target declaration): a Resource of the World, put
// there by a prepare function (WorldDescription::prepare, a unit's) or a replacement's extra (ReplaceRequest::extra).
// The net Module reads it at the World's first frame: a client World without one connects to nothing; a
// new World with the same target as the live connection keeps it (and asks for a resync, R2); another target closes
// the old connection and opens a new one. Like the World's other facts, it is not decided state.
struct NetConnectTarget final {
    // Not in the World summary: where to connect, not decided state.
    static constexpr bool kInSummary = false;

    // Over UDP: the server's address. Over a Link the product gave: the server's Endpoint on it. The other kind, or
    // none, connects to nothing (a wrong kind is counted as a link failure: NetFailureCode::LinkFailed).
    std::variant<std::monostate, OS::SocketAddress, Endpoint> server;
    // The client's opaque user id and token (carried, not checked).
    std::uint64_t userId = 0;
    std::vector<std::byte> token;
};

// What became of one connection's messages when the World that held them ended (revision 2, 2.6): kept here, where
// they outlive the World. Counted as they are written and sent; what a World still held when the connection layer
// moved on to the next one (a server World swapped in, a client World swapped in) is lost.
struct NetSessionRecord final {
    // Server: World messages written for this connection that its server World did not send before it ended.
    std::uint64_t serverMessagesLost = 0;
    // Client: client messages a client World kept until it mirrored a server World, gone with it.
    std::uint64_t clientMessagesLost = 0;
    // Server: resyncs of this connection's client Worlds refused (their World facts differ from the server World's).
    std::uint64_t resyncsRefused = 0;
    // Server: connection-scoped server messages for this connection it did not take (queue full, too large): not sent
    // again (2.3).
    std::uint64_t connectionMessagesRejected = 0;
};

class NetService final {
public:
    NetService(NetProductOptions options, std::shared_ptr<Link> link, std::uint64_t secret, std::uint64_t idSeed);

    [[nodiscard]] NetRole Role() const noexcept { return options_.role; }
    [[nodiscard]] NetTime Now() const;

    // The connection's facts (the product's): what every handshake compares (revision 2, 2.7).
    [[nodiscard]] HandshakeFacts ConnectionFacts() const;
    // A server: the host, made by the first server World that takes its place (none before; nothing is received).
    void StartServer();
    // A client World's connection, at its first frame in its place (D-8): none (null, or a server of the other
    // transport's kind) closes a live session and connects to nothing; the target of the live session keeps it;
    // another closes it (its last datagrams go out now) and opens a new one; a session that ended is dropped and a new
    // one opened (a reconnect is a new client World). What the client World before kept for a server World is lost.
    // epoch: the World's (its NetReplicaState::epoch); the new connection's request carries it (R2).
    void SetTarget(const NetConnectTarget* target, NetTime now, std::uint32_t epoch);
    // Takes every waiting datagram into the connection layer, then the liveness at now.
    void Pump(NetTime now);
    // Sends what the connection layer has for now, stamped with the World's tick and generation.
    void Flush(NetTime now, Stamp stamp);

    // The product's handle: a client closes its connection, a server every connection.
    void Close();

    [[nodiscard]] ServerHost* Server() noexcept { return server_ ? &*server_ : nullptr; }
    [[nodiscard]] ClientSession* Client() noexcept { return client_ ? &*client_ : nullptr; }
    [[nodiscard]] const ClientSession* Client() const noexcept { return client_ ? &*client_ : nullptr; }
    [[nodiscard]] const NetProductOptions& Options() const noexcept { return options_; }
    // The transport channel of the product's channel named name (after the net Module's own), or nullopt.
    [[nodiscard]] std::optional<std::size_t> ChannelIndex(std::string_view name) const;
    // The product's channels (name, kind, direction, in order) and the transport's wire settings (mtu,
    // maxMessageBytes, reliableWindow), hashed: what both ends must agree on besides the registrations (NT-12 (2)).
    // Priorities and resend settings are only the sender's: not taken.
    [[nodiscard]] std::uint64_t TransportHash() const;
    // The local address of the UDP socket the Module opened, or nullopt (a Link the product gave, or a client whose
    // socket is not open yet: it opens with the first NetConnectTarget).
    [[nodiscard]] std::optional<OS::SocketAddress> UdpAddress() const;

    // What the Link reported (E2: kept here and counted, the World goes on), and the service's own drops (a
    // client's datagram from another endpoint: UnknownSource).
    [[nodiscard]] std::uint64_t LinkFailures() const noexcept { return linkFailures_; }
    [[nodiscard]] const std::optional<NetFailure>& LastLinkFailure() const noexcept { return lastLinkFailure_; }
    [[nodiscard]] const std::array<std::uint64_t, kDropReasonCount>& Drops() const noexcept { return drops_; }

    // A server World was built (startup or replacement): its generation (D-5), its own from then on, whether it takes
    // its place or not (revision 2, 2.1b).
    std::uint32_t BeginServerWorld() noexcept { return ++issued_; }
    // A server World took its place (its first frame there): the connections are told of it from now on; what the
    // World before still held for them is lost (2.6).
    void AnnounceServerWorld(std::uint32_t generation);
    // The generation of the server World in its place (0: none yet).
    [[nodiscard]] std::uint32_t Generation() const noexcept { return announced_; }
    // The Product's connection-scoped server messages (NetProductOptions::connectionMessages) sorted by name: the
    // place of each is its wire id.
    [[nodiscard]] const std::vector<std::shared_ptr<const ConnectionMessageEntryBase>>& ConnectionMessages() const noexcept {
        return options_.connectionMessages;
    }
    // A server connection's record (none for an id it does not have), or the client's connection's (connectionId
    // ignored).
    [[nodiscard]] NetSessionRecord Session(std::uint32_t connectionId = 0) const;
    // Counted as written and as sent (2.6): a server World message held for a connection, a client World message held
    // until its World mirrors a server World.
    void HoldServerMessage(std::uint32_t connectionId) { ++heldServerMessages_[connectionId]; }
    void ReleaseServerMessage(std::uint32_t connectionId);
    void HoldClientMessage() noexcept { ++heldClientMessages_; }
    void ReleaseClientMessage() noexcept {
        if (heldClientMessages_ > 0) --heldClientMessages_;
    }
    // A server World refused a client World's resync on this connection (2.7).
    void CountRefusal(std::uint32_t connectionId) { ++sessions_[connectionId].resyncsRefused; }
    // A connection did not take a connection-scoped server message (2.3).
    void CountConnectionMessageRejected(std::uint32_t connectionId) { ++sessions_[connectionId].connectionMessagesRejected; }
    // Connection-scoped server messages a server World wrote before it took its place: not sent (2.3).
    void CountConnectionMessageBeforeSwap() noexcept { ++connectionMessagesBeforeSwap_; }
    [[nodiscard]] std::uint64_t ConnectionMessagesBeforeSwap() const noexcept { return connectionMessagesBeforeSwap_; }
    // A client World was built: how many so far (a second one asks the server for everything again).
    std::uint32_t BeginClientWorld() noexcept { return ++clientWorlds_; }

    // The one World of the Product with a net role (declaration D-3). false when another World holds it.
    [[nodiscard]] bool Bind(const std::string& world);

private:
    void Failed(NetFailure failure);
    // Closes the client session and sends its last datagrams now (to the endpoint it was made for).
    void EndClient(NetTime now);

    struct Target {
        Endpoint endpoint;
        std::uint64_t userId = 0;
        std::vector<std::byte> token;
        friend bool operator==(const Target&, const Target&) = default;
    };

    NetProductOptions options_;
    std::shared_ptr<Link> link_;
    std::optional<Target> target_;
    std::uint32_t targetEpoch_ = 0;
    std::uint64_t secret_;
    std::uint64_t idSeed_;
    std::optional<ServerHost> server_;
    std::optional<ClientSession> client_;
    std::optional<std::string> boundWorld_;
    std::uint32_t issued_ = 0;
    std::uint32_t announced_ = 0;
    std::uint32_t clientWorlds_ = 0;
    std::map<std::uint32_t, NetSessionRecord> sessions_;
    NetSessionRecord clientSession_;
    std::map<std::uint32_t, std::uint64_t> heldServerMessages_;
    std::uint64_t heldClientMessages_ = 0;
    std::uint64_t connectionMessagesBeforeSwap_ = 0;
    std::uint64_t lastSalt_ = 0;
    std::uint64_t linkFailures_ = 0;
    std::optional<NetFailure> lastLinkFailure_;
    std::array<std::uint64_t, kDropReasonCount> drops_{};
};

} // namespace GYO::Engine::Net
