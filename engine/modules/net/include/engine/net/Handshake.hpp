#pragma once

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "engine/net/Connection.hpp"
#include "engine/net/Link.hpp"
#include "engine/net/NetFailure.hpp"
#include "engine/net/PacketHeader.hpp"

// The handshake and the connection settings above the transport (declaration D-6, D-8). The payloads of the
// five handshake kinds and what both ends compare. Genealogy: netcode.io's request, challenge, response
// (lightyear's netcode crate), made stateless on the server like netcode's challenge token: the challenge is a
// keyed hash the server can recompute, so it keeps nothing for a handshake that is not finished.

namespace GYO::Engine::Net {

// The net Module's own protocol version (what the messages above the header mean), compared in the handshake.
// The header's kProtocolVersion is the framing; a datagram of another framing cannot be read at all.
// 2: the accept carries the handshake's salt (S2), the request the client World's epoch (R2); not released between.
// 3: every value part carries the list of entities whose values wait for a later tick (step 5 of PR-2, read by a
// simulating client as NotSent); PR-1 (2) is in gyo2, so a PR-1 client is told ProtocolMismatch (M2 of PR-2's review).
// 4: a structure update has two more operations, attach (3) and hide (4, with the Placed entity's HiddenRule): a
// client of 3 would read them as changes (interact-door declaration 4.3).
// 5: a structure update has a replace (5: the entity's old copy despawned and a new one spawned or attached, one
// result per entity and tick; net-relationship declaration 6.11), and a relationship's source goes with the
// structure.
// 6: the reliable channel carries the product's client messages (ClientMessage, kind 7; save-loadout declaration 5.2).
// 7: the channels (net channels declaration 4.3): structure on 0, values on 1, confirmations, resyncs and DiffReset on
// 2, inputs on 3, the product's messages on the product's channels from 4 (a client of 6 reads them on others).
// 8: the World transition protocol (world-generation-gate declaration revision 2): the handshake compares only the
// connection's facts (version, transport) and the accept carries no World fact; a server World tells each connection
// of itself (ServerWorld) and sends it nothing until its client World asks with a resync that carries the client
// World's facts, refused (ResyncRefused) when they differ; connection-scoped server messages (a client of 7 would
// wait for a replication that never comes).
inline constexpr std::uint32_t kNetProtocolVersion = 8;

// Why a connection ended or was never made. Zero is not a reason.
enum class DisconnectReason : std::uint8_t {
    // This end closed it.
    Closed = 1,
    // Nothing arrived for longer than SessionSettings::timeoutAfter.
    Timeout,
    // The remote end closed it (a Disconnect packet arrived).
    ClosedByRemote,
    // The net protocol version or the protocol hash differs (the detail says which).
    ProtocolMismatch,
    StepLengthMismatch,
    // The two Worlds' allotter ranges overlap (the detail gives both).
    IdRangeOverlap,
    // The client sent a consistency fingerprint the server does not have, or a different one.
    FingerprintMismatch,
    // The response did not carry the challenge the server would give for that request from that endpoint.
    ChallengeFailed,
    // The handshake did not finish within SessionSettings::handshakeTimeout.
    HandshakeTimeout,
    // The server's product refused the client (the detail is the product's text).
    Refused,
};

[[nodiscard]] const char* ToString(DisconnectReason reason) noexcept;

// An allotter range [first, last] (entity_ids' RangeAllotter, or one the author gives).
struct IdRange final {
    std::uint64_t first = 0;
    std::uint64_t last = 0;

    [[nodiscard]] bool Overlaps(const IdRange& other) const noexcept { return first <= other.last && other.first <= last; }
    [[nodiscard]] std::string Text() const;
    friend constexpr bool operator==(const IdRange&, const IdRange&) noexcept = default;
};

// What one end brings to the handshake (declaration D-6, F15): the connection's facts, the same for every World of
// the Product (revision 2, 2.7).
struct HandshakeFacts final {
    std::uint32_t protocolVersion = kNetProtocolVersion;
    // The product's channels and the wire settings (NetService::TransportHash).
    std::uint64_t transportHash = 0;

    friend bool operator==(const HandshakeFacts&, const HandshakeFacts&) = default;
};

// What a client World and a server World compare when the client World asks for that server World (its resync;
// revision 2, 2.7): each World's own, compared again for every World.
struct WorldFacts final {
    // The hash of the World's net registrations (NetRegistry::Hash).
    std::uint64_t registrationHash = 0;
    // The World's fixed step length.
    std::int64_t stepNanoseconds = 0;
    IdRange idRange;
    // The consistency fingerprint's text, when the World has an authority strategy (K2, K3); none for K1.
    std::optional<std::string> fingerprint;

    friend bool operator==(const WorldFacts&, const WorldFacts&) = default;
};

struct ConnectRequest final {
    HandshakeFacts facts;
    // Opaque to the Engine: the product maps it to its own player (P12).
    std::uint64_t userId = 0;
    // Carried, not checked (Q7: no authentication in this line).
    std::vector<std::byte> token;
    // Drawn per handshake by the client, larger than the one before (S2): a second response of the same handshake
    // (its Accepted was lost) carries the same salt, a newer handshake from the same endpoint (a reconnect) a larger
    // one, a late copy of an older handshake a smaller one (dropped, it does not end the newer connection) (D-8).
    std::uint64_t salt = 0;
    // The client World's epoch (R2): the server's ledgers for this connection start with it, also after the server
    // replaces its World; a client World made later on the same connection changes it with a resync.
    std::uint32_t epoch = 0;

    friend bool operator==(const ConnectRequest&, const ConnectRequest&) = default;
};

// The connection's, nothing of a World: a World's facts are compared at its resync, and the server World a connection
// meets tells it of itself (revision 2, 2.7).
struct ConnectAccepted final {
    std::uint32_t connectionId = 0;
    // The salt of the handshake it answers: a client takes only the accept of its own handshake (S2).
    std::uint64_t salt = 0;

    friend bool operator==(const ConnectAccepted&, const ConnectAccepted&) = default;
};

struct Rejection final {
    DisconnectReason reason = DisconnectReason::Refused;
    std::string detail;
};

// The thresholds of a connection (all settings; the defaults and their genealogy in net.zh-Hant.md).
struct SessionSettings final {
    // An idle end sends a keepalive when nothing was sent for longer than this; a connecting client resends its
    // request or response at the same rate (lightyear crates/connection/netcode/src/lib.rs:116,
    // PACKET_SEND_RATE_SEC = 1/10).
    NetTime keepaliveInterval = std::chrono::milliseconds(100);
    // A client hears nothing for longer than this: Interrupted (ten keepalive intervals; set by the card).
    NetTime interruptAfter = std::chrono::seconds(1);
    // Nothing for longer than this: the connection ends with Timeout (lightyear netcode server.rs:34,
    // CLIENT_TIMEOUT_SECS = 10).
    NetTime timeoutAfter = std::chrono::seconds(10);
    // A handshake not finished after this long ends with HandshakeTimeout (lightyear netcode lib.rs:115,
    // CONNECTION_TIMEOUT_SEC = 15).
    NetTime handshakeTimeout = std::chrono::seconds(15);
    // The transport of every connection; connectionId is set by the handshake.
    ConnectionSettings transport;
};

// The first mismatch between a client's connection facts and the server's, version then transport; nullopt when they
// agree.
[[nodiscard]] std::optional<Rejection> CompareFacts(const HandshakeFacts& client, const HandshakeFacts& server);
// The first mismatch between a client World's facts and a server World's, in the order registrations, step length,
// id ranges, fingerprint; nullopt when they agree. A client World without a fingerprint (K1) is not compared on it;
// one with a fingerprint needs the server World to have the same.
[[nodiscard]] std::optional<Rejection> CompareWorldFacts(const WorldFacts& client, const WorldFacts& server);

namespace Detail {

// The challenge: a keyed hash of the request's bytes and the endpoint it came from (the first 64 bits of a
// SHA-256 over the secret, the endpoint and the bytes).
[[nodiscard]] std::uint64_t ChallengeOf(std::uint64_t secret, Endpoint from, std::span<const std::byte> requestBody);

// The payloads after the header. Requests are padded to at least kMinRequestDatagram bytes, so a server never
// answers a request with more bytes than it got (the challenge is smaller).
inline constexpr std::size_t kChallengeDatagram = kPacketHeaderSize + 8;
inline constexpr std::size_t kMinRequestDatagram = kChallengeDatagram;

void EncodeRequestBody(const ConnectRequest& request, std::vector<std::byte>& out);
[[nodiscard]] NetResult<ConnectRequest> DecodeRequestBody(std::span<const std::byte> body, std::size_t& used);
void EncodeAccepted(const ConnectAccepted& accepted, std::vector<std::byte>& out);
[[nodiscard]] NetResult<ConnectAccepted> DecodeAccepted(std::span<const std::byte> body);
void EncodeRejection(const Rejection& rejection, std::vector<std::byte>& out);
[[nodiscard]] NetResult<Rejection> DecodeRejection(std::span<const std::byte> body);

// A handshake datagram: the header (packet id and acks 0) and the payload.
[[nodiscard]] std::vector<std::byte> HandshakeDatagram(PacketKind kind, std::uint32_t connectionId, Stamp stamp,
                                                       std::span<const std::byte> payload);

} // namespace Detail

} // namespace GYO::Engine::Net
