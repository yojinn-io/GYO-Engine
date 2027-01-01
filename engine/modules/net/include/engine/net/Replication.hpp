#pragma once

// Replication from the server to clients (declaration D-4, D-5, D-13, C-MS1; Design Invariants draft in
// docs/architecture/target/v2/net.zh-Hant.md, section 8).
//
//   NetEntry(setup).Replicate<T>(name, codec)        a component the server sends (the author registers T itself)
//   NetEntry(setup).ServerMessage<M>(name, codec)    a World message the server sends, bound to a structure tick
//   NetEntry(setup).ReplicateResource<R, V>(name, {codec, read, apply})
//                                                    a Resource the server sends as a value V (Q8 (b)); the client
//                                                    writes it with apply (by default SetResource<R>)
//   OnServer(), OnClient()                           run conditions for logic of one end (D-13)
//
// The wire id is the registration order; the protocol hash (compared in the handshake) is made of the names, the
// order and the codec versions, so two ends that register differently do not connect (ProtocolMismatch).
//
// Every tick and every Peer the server sends (ReplicateOut, Main/Last):
//   - one structure update when something changed (spawn, despawn, a component added or removed; the values of an
//     entity whose structure changed go with it), Ordered Reliable, applied whole;
//   - the values changed since that Peer last confirmed them, Unreliable, in parts of whole entities, each with the
//     tick, "parts of this tick" and the structure tick it needs; an empty part when nothing changed (C-RP4).
// The client (ApplyReplication, Main/First) applies a structure update whole, writes values once the structure they
// need is applied, and confirms each value part it processed (Ordered Reliable). Only that confirmation moves the
// Peer's ledger on; the packet acks do not.

#include <algorithm>
#include <any>
#include <array>
#include <concepts>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

#include "engine/authority/AuthorityStrategy.hpp"
#include "engine/authority/Registrations.hpp"
#include "engine/base/Assert.hpp"
#include "engine/base/Result.hpp"
#include "engine/kernel/Hash.hpp"
#include "engine/kernel/Params.hpp"
#include "engine/kernel/Registry.hpp"
#include "engine/kernel/Relationship.hpp"
#include "engine/kernel/TypeKey.hpp"
#include "engine/kernel/World.hpp"
#include "engine/net/Codec.hpp"
#include "engine/net/Diff.hpp"
#include "engine/net/FlatMap.hpp"
#include "engine/net/NetService.hpp"
#include "engine/orchestration/ScheduleSkeleton.hpp"
#include "engine/orchestration/Setup.hpp"
#include "engine/rollback/Inbox.hpp"
#include "engine/world_time/TimeTypes.hpp"

namespace GYO::Engine::Net {

using ReplicaWorld = Kernel::ExclusiveWorld<>;

// How a client World joins a server World (revision 2, 2.5). Automatic: it asks for the server World the connection
// was told of (ServerWorld) as soon as it is told, and again for a newer one while it mirrors none. Manual: it asks
// only when the author writes JoinServerWorld (Unity's AutomaticStateReplication off; bevy_replicon's own
// authorization). A server World ignores it.
enum class NetJoin : std::uint8_t { Automatic, Manual };

// A World message a client World with NetJoin::Manual writes: ask for the server World of this generation (a resync).
struct JoinServerWorld final {
    std::uint32_t generation = 0;
};
inline void HashValue(Kernel::Hasher& h, const JoinServerWorld& v) { HashValue(h, v.generation); }

// The World's net role, for the run conditions (registered only in a World with a role).
struct NetWorldRole final {
    NetRole role = NetRole::Server;
};
inline void HashValue(Kernel::Hasher& h, const NetWorldRole& v) { HashValue(h, v.role); }

// What applying one received value did.
// Unchanged: the value is the one the World has (compared through the codec's bytes; not written, so the cell's
// changed stamp stays: CCR-8).
enum class ApplyOutcome : std::uint8_t { Applied = 1, Malformed, Rejected, Missing, Failed, Unchanged };
enum class ApplyMode : std::uint8_t {
    // SpawnWithId with this value (the first component of a spawn).
    Spawn = 1,
    // Overwrite when present, insert when not (a structure update).
    Set,
    // Overwrite when present only (a value message: the structure decides what an entity has).
    SetIfPresent,
};

// One replicated component, type-erased where its type is known (Replicate<T>).
struct ComponentEntry final {
    std::string name;
    std::uint32_t version = 1;
    std::uint16_t wire = 0;
    Kernel::TypeKey key;
    // Every cell of the type: (entity, changed stamp).
    std::function<void(ReplicaWorld&, const std::function<void(Kernel::EntityId, Kernel::ChangeStamp)>&)> visit;
    // Writes the entity's value; false when it has none.
    std::function<bool(ReplicaWorld&, Kernel::EntityId, NetWriter&)> encode;
    // Decodes the value and writes it into the World.
    std::function<ApplyOutcome(ReplicaWorld&, Kernel::EntityId, std::span<const std::byte>, ApplyMode)> apply;
    // Removes the entity's component; false when it had none.
    std::function<bool(ReplicaWorld&, Kernel::EntityId)> remove;
    // Private data (C-VIS2): sent only to a Peer whose PeerVisibility shows it for that entity.
    bool privateComponent = false;
    // K3 (D-5): decodes the value and writes it into the rollback Module's inbox at tick (RollbackInbox::Value);
    // false when the bytes are not a T.
    std::function<bool(ReplicaWorld&, Kernel::EntityId, std::span<const std::byte>, std::uint64_t tick)> toInbox;
    // K3: the entity certainly has no T from tick on (RollbackInbox::Removed).
    std::function<void(ReplicaWorld&, Kernel::EntityId, std::uint64_t tick)> removedToInbox;
    // A relationship's source side (Kernel::kRelationshipSource<T>; net-relationship declaration 6.2): what the
    // protocol hash takes of its declaration, how the server sends it, and its target read from the World or the wire.
    struct Source {
        Kernel::RelationshipKind kind;
        // The source's visibility is its target's (ReplicateOptions::visibility).
        bool follow = false;
        // When the target is not at a client, the whole source entity is withheld there (else only this component).
        bool withholdEntity = true;
        // The entity's target now; nullopt when it has no T.
        std::function<std::optional<Kernel::EntityId>(ReplicaWorld&, Kernel::EntityId)> targetOf;
        // The target the bytes name; nullopt when they are not a T.
        std::function<std::optional<Kernel::EntityId>(std::span<const std::byte>)> targetOfBytes;
        // Every (source entity, target) of the World.
        std::function<void(ReplicaWorld&, const std::function<void(Kernel::EntityId, Kernel::EntityId)>&)> visitTargets;
        // The sources the target lists, in the kernel's order (its RelationshipTarget<T>); none when it lists none.
        std::function<std::vector<Kernel::EntityId>(ReplicaWorld&, Kernel::EntityId)> sourcesOf;
    };
    std::optional<Source> source;
    // A Diffable type (NetEntry::ReplicateDiff; net-sync-diff declaration 4.4-4.7). Its encode writes the whole value
    // with its index (DiffForm::Whole); the operations go on the wire as DiffForm::Operations.
    struct Diff {
        // What the protocol hash takes in place of the codec's version (net-sync-diff-eb declaration 3.3): T's
        // signature and kNetVersion, and T::Diff's signature.
        std::string hashText;
        // Server, once a frame before any Peer is sent: puts a history on every entity with T that has none, and
        // clears the history of one whose T was written without ApplyDiff.
        std::function<void(ReplicaWorld&)> check;
        // Server: the entity's history now; nullopt when it has none.
        struct State {
            std::uint32_t index = 0;
            std::uint32_t base = 0;
            std::uint32_t held = 0;
        };
        std::function<std::optional<State>(ReplicaWorld&, Kernel::EntityId)> state;
        // Server: writes the newest count operations of the entity's history, the oldest of them first.
        std::function<void(ReplicaWorld&, Kernel::EntityId, std::uint32_t count, NetWriter&)> encodeNewest;
        // Client: its value is a T (std::any holding T), so applying operations never goes through T's codec.
        // Decodes a whole value (T's codec bytes) into value; false, value untouched: the bytes are not a T.
        std::function<bool(std::span<const std::byte> whole, std::any& value)> decode;
        // Reads count operations and applies all but the first skip of them to value, in place. false: an operation
        // cannot be read or one does not apply (value may then hold some of them).
        std::function<bool(std::any& value, NetReader& operations, std::uint16_t count, std::uint32_t skip)> applyOperations;
        // Writes value as T's codec bytes into out (what the World and the rollback inbox are written from).
        std::function<void(const std::any& value, std::vector<std::byte>& out)> encode;
    };
    std::optional<Diff> diff;
};

// How a Diffable component's value goes on the wire (net-sync-diff declaration 4.6): the first byte of its bytes.
//   Whole:      u32 index, then T's codec bytes
//   Operations: u32 to, u16 count (at least 1), then count operations (the operation codec's bytes), from to - count
enum class DiffForm : std::uint8_t { Whole = 0, Operations = 1 };

// One replicated Resource (Q8 (b)), type-erased where its types are known (ReplicateResource<R, V>).
struct ResourceEntry final {
    std::string name;
    std::uint32_t version = 1;
    std::uint16_t wire = 0;
    Kernel::TypeKey key;
    // Server: the Resource's changed stamp; nullopt when it is absent.
    std::function<std::optional<Kernel::ChangeStamp>(ReplicaWorld&)> stamp;
    // Server: writes the value to send; false when there is none (absent, or the read gave none).
    std::function<bool(ReplicaWorld&, NetWriter&)> encode;
    // Client: decodes the value and writes it with the registration's apply.
    std::function<Base::Result<ApplyOutcome, Kernel::KernelError>(ReplicaWorld&, std::span<const std::byte>)> apply;
    // K3 (D-5, Q8 (b)): decodes the value and writes it into the inbox at tick (RollbackInbox::ResourceValue); only
    // when the value is the Resource itself (V = R); false when the bytes are not an R.
    std::function<bool(ReplicaWorld&, std::span<const std::byte>, std::uint64_t tick)> toInbox;
};

struct MessageEntryBase {
    std::string name;
    std::uint32_t version = 1;
    std::uint16_t wire = 0;
    Kernel::TypeKey key;
    // The product channel it goes on (NetProductOptions::channels, by name), and that channel's transport index;
    // nullopt when the Product has no such channel (NT-E7: the World is not built).
    std::string channel;
    std::optional<std::size_t> channelIndex;
    virtual ~MessageEntryBase() = default;
};

template <class M>
struct MessageEntry final : MessageEntryBase {
    Codec<M> codec;
    // The Peer entity to send one message to; nullopt: every Peer.
    std::function<std::optional<Kernel::EntityId>(const M&)> recipient;
};

// A server message of the connection, not of a server World (revision 2, 2.3): registered once, in the Product's
// NetProductOptions (AddConnectionMessage), never in a World, so every World of the Product and both ends of a
// connection read it alike. Part of the transport hash, compared at the handshake. The server sends it on its channel
// as soon as it is written, whether the Peer is ready or not, under the generation of the World that wrote it; the
// client hands it out as FromServerWorld<M> in whichever client World runs, bound or not, refused or not.
struct ConnectionMessageEntryBase {
    std::string name;
    std::uint32_t version = 1;
    Kernel::TypeKey key;
    // The product channel it goes on (NetProductOptions::channels, by name; NT-E7 when there is none, or it does not
    // carry messages from the server).
    std::string channel;
    // Registers it in a World with a net role: M, FromServerWorld<M>, and the System that sends M (server) or hands out
    // FromServerWorld<M> (client). The World's author registers neither message.
    virtual void Install(Orchestration::WorldSetup& setup, NetRole role) const = 0;
    virtual ~ConnectionMessageEntryBase() = default;
};

template <class M>
struct ConnectionMessageEntry final : ConnectionMessageEntryBase {
    Codec<M> codec;
    // The Peer entity to send one message to; nullopt: every Peer.
    std::function<std::optional<Kernel::EntityId>(const M&)> recipient;
    void Install(Orchestration::WorldSetup& setup, NetRole role) const override;
};

// Registers the connection-scoped server message M in the Product (revision 2, 2.3): name, channel and codec, once,
// at both ends alike (the transport hash compares them). The order does not matter: its name is its identity, and its
// wire id is its place among them by name (NetService::ConnectionMessages). A name given twice: NT-E8.
template <class M>
void AddConnectionMessage(NetProductOptions& options, std::string name, std::string channel, Codec<M> codec,
                          std::function<std::optional<Kernel::EntityId>(const M&)> recipient = {}) {
    GYO_ASSERT(codec.encode && codec.decode && "AddConnectionMessage<M>: give M's codec (encode and decode)");
    auto entry = std::make_shared<ConnectionMessageEntry<M>>();
    entry->name = std::move(name);
    entry->version = codec.version;
    entry->key = Kernel::KeyOf<M>();
    entry->channel = std::move(channel);
    entry->codec = std::move(codec);
    entry->recipient = std::move(recipient);
    options.connectionMessages.push_back(std::move(entry));
}

// What a server World receives for a client message M (NetEntry::ClientMessage<M>): the message, the Peer entity of the
// connection it came on, and that Peer's userId (P12: the product maps it to its player).
template <class M>
struct FromPeer final {
    // FromPeer<M> follows M: in the World summary when M is, left out when M is.
    static constexpr bool kInSummary = !Kernel::ExcludedFromSummary<M>;

    Kernel::EntityId peer = 0;
    std::uint64_t userId = 0;
    M message{};
};
// What a client World receives for a connection-scoped server message M (AddConnectionMessage<M>): the message
// and the generation of the server World that wrote it (revision 2, 2.3). Handed out by whichever client World runs
// when it arrives, bound or not; the newest is the author's to keep (a value carried over).
template <class M>
struct FromServerWorld final {
    static constexpr bool kInSummary = !Kernel::ExcludedFromSummary<M>;

    std::uint32_t generation = 0;
    M message{};
};
template <Kernel::Hashable M>
void HashValue(Kernel::Hasher& h, const FromServerWorld<M>& v) {
    HashValue(h, v.generation);
    HashValue(h, v.message);
}

template <Kernel::Hashable M>
void HashValue(Kernel::Hasher& h, const FromPeer<M>& v) {
    HashValue(h, v.peer);
    HashValue(h, v.userId);
    HashValue(h, v.message);
}

// One input type (D-11), type-erased where its type is known (NetEntry::Input<T>).
struct InputEntry final {
    std::string name;
    std::uint32_t version = 1;
    std::uint16_t wire = 0;
    Kernel::TypeKey key;
    std::uint16_t redundancy = 5;
    // Client: writes the Peer's last `redundancy` slots up to its newest tick into one input message; false when the
    // Peer has no input yet.
    std::function<bool(ReplicaWorld&, Kernel::EntityId peer, NetWriter&)> encodeRecent;
    // Server: reads one input message into the Peer's buffer, within the window of the server's tick.
    // false when the message cannot be read (counted Malformed on the Peer's ledger).
    std::function<bool(ReplicaWorld&, Kernel::EntityId peer, NetReader&, std::uint32_t serverTick)> fill;
    // Server: gives the Peer its buffer of T when it has none (from the first frame of the connection, so every step
    // the entry runs is counted, consumed or missing).
    std::function<void(ReplicaWorld&, Kernel::EntityId peer)> ensure;
    // The InputOptions<T> given (read back by ApplyInput<T>).
    std::shared_ptr<const void> options;
};

// The registrations of one World, in registration order.
struct NetRegistry final {
    std::vector<std::shared_ptr<const ComponentEntry>> components;
    std::vector<std::shared_ptr<const ResourceEntry>> resources;
    std::vector<std::shared_ptr<const MessageEntryBase>> messages;
    // The messages a client sends to the server (NetEntry::ClientMessage<M>); their wire ids are their own.
    std::vector<std::shared_ptr<const MessageEntryBase>> clientMessages;
    std::vector<std::shared_ptr<const InputEntry>> inputs;

    // The protocol hash: names, order and codec versions.
    [[nodiscard]] std::uint64_t Hash() const;
    template <class M>
    [[nodiscard]] const MessageEntry<M>* Message() const {
        for (const auto& entry : messages) {
            if (entry->key == Kernel::KeyOf<M>()) return static_cast<const MessageEntry<M>*>(entry.get());
        }
        return nullptr;
    }
    template <class M>
    [[nodiscard]] const MessageEntry<M>* ClientMessage() const {
        for (const auto& entry : clientMessages) {
            if (entry->key == Kernel::KeyOf<M>()) return static_cast<const MessageEntry<M>*>(entry.get());
        }
        return nullptr;
    }
};

// The table of one World build (in that build's ModuleBuffer; NetModule makes it in every World it is built into).
struct NetRegistrations final {
    std::optional<NetRole> role;
    NetRegistry registry;
    // The server's value bytes per tick and Peer (0: no limit; NetEntry::ValueBytesPerTick).
    std::uint32_t valueBytesPerTick = 0;
    // The server's spawn bytes per tick and Peer (0: no limit; NetEntry::SpawnBytesPerTick).
    std::uint32_t spawnBytesPerTick = 0;
};

// A connection whose Peer was ready for a server message, and the epoch of the client World it was ready for.
struct ReadyConnection final {
    std::uint32_t connectionId = 0;
    std::uint32_t epoch = 0;
};
// A message the server collected this frame (CollectServerMessages<M>), sent by ReplicateOut after the structure.
struct OutgoingServerMessage final {
    std::uint16_t wire = 0;
    std::optional<Kernel::EntityId> recipient;
    std::vector<std::byte> bytes;
    // The connections it is for, fixed when CollectServerMessage takes it: those whose Peer was ready then, each
    // with the epoch of the client World it was ready for, in ascending connection id (Q3 = A: a Peer not ready then
    // is not sent it later; bevy_replicon's MessageBuffer::exclude_client). Filled by CollectServerMessage.
    std::vector<ReadyConnection> readyConnections{};
};
struct NetOutbox final {
    static constexpr bool kInSummary = false;
    // Kept until a frame whose tick ReplicateOut has not sent yet takes them (B2: a frame without a fixed step sends
    // nothing, and its messages wait for the next tick).
    std::vector<OutgoingServerMessage> messages;
    // The tick the messages last went out with, one for the whole World (R1: a Peer that connects in a frame
    // without a step sends its own structure and values that frame, but no messages).
    std::optional<std::uint32_t> sentTick;
};

// A client message the server read (ReceiveClientMessages), kept until DeliverClientMessages hands it to the World in
// the same frame: the Peer it came from, that Peer's userId and the payload.
struct IncomingClientMessage final {
    Kernel::EntityId peer = 0;
    std::uint64_t userId = 0;
    std::vector<std::byte> bytes;
};
struct NetInbox final {
    static constexpr bool kInSummary = false;
    // By the client message's wire id.
    std::vector<std::vector<IncomingClientMessage>> byWire;
    // Handed to the World as FromPeer<M>.
    std::uint64_t delivered = 0;
    // Payloads M's codec could not read, by Peer: counted Malformed on the Peer by the next ReceiveClientMessages.
    std::map<Kernel::EntityId, std::uint64_t> undecoded;
};

// Why a replication message or value was dropped (D-12): at the client (NetReplicaState), and at the server for what
// a client sent (PeerLedger: Malformed, StaleEpoch, StaleGeneration).
enum class ReplicaDrop : std::uint8_t {
    // Of an older server World (generation; at the server, a resync for one not yet in its place too).
    StaleGeneration = 0,
    // Of another resync of this client than the one in effect (at the server, a newer one too: no client World sends
    // under it).
    StaleEpoch,
    // Cannot be read.
    Malformed,
    // SpawnWithId refused the id (it is in this World's own range, or alive).
    SpawnRejected,
    // A value for an entity or component this World does not have.
    MissingTarget,
    // A value older than one already written for that entity and component.
    StaleValue,
    // K3: a value older than the confirmed point by more than the rollback depth (D-7: dropped, counted).
    BeyondDepth,
    // A relationship's source whose target is not alive at this client: not inserted (the kernel would take the
    // relationship the entity has off), the one it has kept (net-relationship declaration 6.2).
    RelationshipRejected,
    // Of a server World newer than the one this client World mirrors: not written into it (the World generation gate).
    NewerGeneration,
};
inline constexpr std::size_t kReplicaDropCount = static_cast<std::size_t>(ReplicaDrop::NewerGeneration) + 1;

// The ledger of one Peer (declaration D-5; on the Peer entity, NT-10): what that client has been sent and has
// confirmed. It decides what to send; it is not a copy of the game's state.
// What a client confirmed of one Diffable component of one entity (net-sync-diff declaration 4.5): the index of the
// newest value of it the client has (sent reliably with the structure, or confirmed in a value part).
struct DiffCursor final {
    std::uint16_t wire = 0;
    std::uint32_t index = 0;
};
struct LedgerEntity final {
    // The replicated components the client has (bit = wire id).
    std::uint64_t mask = 0;
    // The World stamp of the newest snapshot of this entity the client confirmed (or that went reliably).
    Kernel::ChangeStamp confirmedStamp = 0;
    // The World stamp when its relationship sources last went reliably: a source changed after it sends the
    // entity's structure again (a relationship never goes as a value: net-relationship declaration 6.2).
    Kernel::ChangeStamp relationshipStamp = 0;
    // One per Diffable component in mask the client has a value of, by wire.
    std::vector<DiffCursor> cursors{};
    // The Diffable components the client asked to be sent whole (DiffReset), until it confirms one (bit = wire id).
    std::uint64_t askedWhole = 0;
};
// A Diffable component's value a value part carried: the index it brings the client to.
struct DiffSent final {
    Kernel::EntityId entity = 0;
    std::uint16_t wire = 0;
    std::uint32_t index = 0;
    // The whole value (its confirmation gives the client a cursor), or operations (theirs only moves one it has on: the
    // client may have dropped them for want of a value to apply them to).
    bool whole = true;
};
struct PendingPart final {
    Kernel::ChangeStamp stamp = 0;
    std::vector<Kernel::EntityId> entities;
    // The wire ids of the Resources this part carried.
    std::vector<std::uint16_t> resources{};
    std::vector<DiffSent> diffs{};
};
// Why a Diffable component went whole (net-sync-diff declaration 4.10).
enum class DiffWhole : std::uint8_t {
    // With the structure (spawn, attach, replace, a component added or taken off, seen again).
    Structure = 0,
    // The client has no value of it the server knows of.
    NoCursor,
    // Written without ApplyDiff since the client's value.
    AfterDirectWrite,
    // The client's value is older than the operations the server keeps.
    OutOfWindow,
    // The client asked for it (it could not apply the operations).
    ClientAsked,
};
inline constexpr std::size_t kDiffWholeCount = 5;
struct PeerLedger final {
    static constexpr bool kInSummary = false;
    FlatMap<Kernel::EntityId, LedgerEntity> entities;
    // Value parts sent and not confirmed, by (tick << 16) | part.
    FlatMap<std::uint64_t, PendingPart> pending;
    // Per replicated Resource (by wire id): the World stamp of the newest value the client confirmed; nullopt before.
    std::vector<std::optional<Kernel::ChangeStamp>> resources;
    // The tick of the newest structure update sent; nullopt before the first (S1: tick 0 is a structure tick too).
    std::optional<std::uint32_t> lastStructureTick;
    std::optional<std::uint32_t> lastSentTick;
    // A structure update was refused (its queue full): the server messages of its tick need that tick (NT-12 (4)), so
    // a later tick sends one even when nothing is left to change (its changes may have undone themselves).
    bool structureOwed = false;
    // The client World's epoch, set by its resync (its World was replaced): older messages are dropped there.
    std::uint32_t epoch = 0;
    // A refusal of the client World's resync (ResyncRefused, 2.7) the connection did not take (queue full): sent again
    // before the next read, until taken or a later resync of the client takes its place. Empty: none waiting.
    std::vector<std::byte> refusalUnsent;
    // Counts (G-5 item 4).
    std::uint64_t structuresSent = 0;
    std::uint64_t valuePartsSent = 0;
    std::uint64_t serverMessagesSent = 0;
    // Server messages for this Peer while its client World had not asked for this server World (not yet, or for another
    // one; the World generation gate): not sent, not kept for later.
    std::uint64_t serverMessagesWithheld = 0;
    std::uint64_t confirmationsReceived = 0;
    // Client messages read from this client (NetEntry::ClientMessage; ReceiveClientMessages), before they are decoded.
    std::uint64_t clientMessagesReceived = 0;
    // Replicated Resource values sent (Q8 (b)).
    std::uint64_t resourceValuesSent = 0;
    // Reliable sends the connection refused (queue full, too large): the ledger did not move on for them.
    std::uint64_t reliableRejected = 0;
    // Step 5: the accumulated priority of the entities whose changed values waited for a later tick (not in the
    // map: none waiting), and the counts of entities sent and deferred over the budget.
    FlatMap<Kernel::EntityId, std::uint64_t> waiting;
    std::uint64_t valuesDeferred = 0;
    // The ticks in a row each waiting entity has waited, and the longest wait so far (diagnostics).
    FlatMap<Kernel::EntityId, std::uint32_t> waitedTicks;
    // The Placed entities hidden at this client (not in entities): a despawn still goes to them; seen again, attached.
    std::vector<Kernel::EntityId> hidden;
    // How many of the server's removed Placed entities (NetPlacedRecord::gone) this client was sent the despawn of.
    std::size_t placedGoneSent = 0;
    std::uint32_t longestWait = 0;
    // I4-net N2: the accumulated priority and the ticks in a row of each new entity waiting for the spawn budget (not
    // in the maps: none waiting), the count of entities deferred so (one per entity and tick) and the longest wait.
    FlatMap<Kernel::EntityId, std::uint64_t> spawnWaiting;
    FlatMap<Kernel::EntityId, std::uint32_t> spawnWaitedTicks;
    std::uint64_t spawnsDeferred = 0;
    std::uint32_t longestSpawnWait = 0;
    // Relationship sources whose target is not at this client (net-relationship declaration 6.4, Q-A2): the entities
    // withheld whole and the (entity, wire) withheld alone last tick, ascending, and each count of the moments one
    // went from sent to withheld.
    std::vector<Kernel::EntityId> withheldEntities;
    std::vector<std::pair<Kernel::EntityId, std::uint16_t>> withheldComponents;
    std::uint64_t relationshipsWithheld = 0;
    std::uint64_t componentsWithheld = 0;
    // The cycles of followed relationships seen last tick (each by its smallest entity), and the count of the ticks
    // one was first seen in.
    std::vector<Kernel::EntityId> cycles;
    std::uint64_t followCycles = 0;
    // What this client sent that the server dropped (confirmations, resyncs, inputs), by reason.
    std::array<std::uint64_t, kReplicaDropCount> drops{};
    // Diffable components (net-sync-diff declaration 4.10): sent whole, by reason; sent as operations (values, and the
    // operations in them); the client's requests for a whole value.
    std::array<std::uint64_t, kDiffWholeCount> diffWholes{};
    std::uint64_t diffMessages = 0;
    std::uint64_t diffOps = 0;
    std::uint64_t diffResetsReceived = 0;
};

// At the server: its Placed entities of the last frame, and every one it removed since (in order): a client puts its
// own copy in, so a Placed entity removed before its Peer was sent it is removed there by this record (interact-door
// declaration 4.3).
struct NetPlacedRecord final {
    static constexpr bool kInSummary = false;
    std::vector<Kernel::EntityId> live;
    std::vector<Kernel::EntityId> gone;
};

// A client message written before its client World mirrored a server World (NetReplicaState::waitingClientMessages).
struct WaitingClientMessage final {
    std::uint16_t wire = 0;
    std::vector<std::byte> bytes;
};
// A connection-scoped server message that arrived (AddConnectionMessage): its wire id, the generation of the
// server World that wrote it, and its payload; handed out this frame.
struct ConnectionMessage final {
    std::uint16_t wire = 0;
    std::uint32_t generation = 0;
    std::vector<std::byte> bytes;
};

// A retained message on a client: the server World of generation refused this client World (its World facts differ
// from the server World's: reason and detail say which; revision 2, 2.7). Nothing of that server World is sent to it;
// the connection goes on, and another client World may ask.
struct ServerWorldRefused final {
    std::uint32_t generation = 0;
    DisconnectReason reason = DisconnectReason::ProtocolMismatch;
    std::string detail;
};
inline void HashValue(Kernel::Hasher& h, const ServerWorldRefused& v) {
    HashValue(h, v.generation);
    HashValue(h, v.reason);
    HashValue(h, v.detail);
}

// The client's receiving side (a Resource of a client World).
struct NetReplicaState final {
    static constexpr bool kInSummary = false;
    // The server World this client World mirrors: the generation of the first message of its own epoch; nullopt
    // before. A newer generation's messages are not written into it.
    std::optional<std::uint32_t> generation;
    // The generation this World last asked the server for with a resync (none: it has not asked yet).
    std::optional<std::uint32_t> askedGeneration;
    // The newest server World the connection was told of when this World last read (its ServerWorld messages; 0: none
    // yet): an author who joins by hand (NetJoin::Manual) asks for it (revision 2, 2.2, 2.5).
    std::uint32_t announcedGeneration = 0;
    // NetJoin::Manual: the generation the author asked for with JoinServerWorld, not asked yet.
    std::optional<std::uint32_t> joinRequested;
    // Resyncs sent.
    std::uint64_t resyncsSent = 0;
    // This client World's epoch: the NetService's count of client Worlds minus one (B1: it grows with every client
    // World of the Product and is never taken from a message).
    std::uint32_t epoch = 0;
    // The tick of the last structure update applied (they arrive in order); nullopt before the first.
    std::optional<std::uint32_t> appliedStructureTick;
    struct Part {
        std::uint32_t tick = 0;
        std::optional<std::uint32_t> requiredStructure;
        std::uint16_t part = 0;
        std::uint16_t partCount = 0;
        std::vector<std::byte> entries;
    };
    std::vector<Part> pendingValues;
    struct TickParts {
        std::uint16_t count = 0;
        std::uint16_t received = 0;
    };
    std::map<std::uint32_t, TickParts> ticks;
    // The newest value or structure tick written into the World.
    std::uint32_t maxAppliedTick = 0;
    // The newest tick C for which D-7's two conditions hold (every value part of C processed, the structure they
    // need applied); nullopt before the first.
    std::optional<std::uint32_t> latestConfirmed;
    std::uint64_t confirmedTicks = 0;
    // The tick of the newest value or structure written per (entity, wire).
    std::map<std::pair<Kernel::EntityId, std::uint16_t>, std::uint32_t> written;
    // The tick of the newest value written per replicated Resource (wire).
    std::map<std::uint16_t, std::uint32_t> resourcesWritten;
    struct Ready {
        std::uint16_t wire = 0;
        std::vector<std::byte> bytes;
    };
    std::vector<Ready> readyMessages;
    // Server messages that arrived before the structure tick they need (kept until it is applied).
    struct Held {
        std::optional<std::uint32_t> requiredStructure;
        Ready message;
    };
    std::vector<Held> heldMessages;
    std::vector<std::uint32_t> replacedGenerations;
    // The refusals of the server World this World asked for (its World facts differ), until NotifyReplica tells them.
    std::vector<ServerWorldRefused> refusals;
    // The connection-scoped server messages that arrived this frame (DeliverConnectionMessages hands them out).
    std::vector<ConnectionMessage> connectionMessages;
    // Counts (G-5 item 4).
    std::uint64_t structuresApplied = 0;
    std::uint64_t valuePartsProcessed = 0;
    std::uint64_t valuePartsReceived = 0;
    std::uint64_t serverMessagesReceived = 0;
    std::uint64_t serverMessagesDelivered = 0;
    std::uint64_t confirmationsSent = 0;
    // Client messages (NetEntry::ClientMessage): handed to the connection, written while there was none (not sent),
    // and refused by the connection (queue full, too large; not sent again: the product sends again if it must).
    std::uint64_t clientMessagesSent = 0;
    std::uint64_t clientMessagesUnsent = 0;
    std::uint64_t clientMessagesRejected = 0;
    // Client messages written while connected before this World mirrored a server World (the World generation gate:
    // it sends nothing before): sent in order once it does, with the generation it mirrors.
    std::vector<WaitingClientMessage> waitingClientMessages;
    // The client's tick of its last input message (one a tick).
    std::optional<std::uint64_t> lastInputTick;
    // Values that were the World's already: not written (CCR-8).
    std::uint64_t unchangedNotWritten = 0;
    // Replicated Resource values handed to their apply (Q8 (b)), and of those the default apply found unchanged.
    std::uint64_t resourceValuesApplied = 0;
    std::uint64_t resourceValuesUnchanged = 0;
    // K3 (D-5): what went into the rollback Module's inbox: values (components and Resources), removals, entries,
    // exits, and the confirmed point last written.
    std::uint64_t inboxValues = 0;
    std::uint64_t inboxRemovals = 0;
    std::uint64_t inboxEntries = 0;
    std::uint64_t inboxExits = 0;
    std::uint64_t inboxNotSent = 0;
    // K3 spawns that came while the entity was still in the World (its exit not yet at the confirmed point).
    std::uint64_t entriesWhileAlive = 0;
    // Placed entities (interact-door declaration 4): attached (written whole on the client's entity) and hidden.
    std::uint64_t attaches = 0;
    std::uint64_t hides = 0;
    // The Placed entities receiving now: attached and not hidden since, under this server World (the others carry
    // NotReceiving), ascending.
    std::vector<Kernel::EntityId> receiving;
    // The Placed entities hidden now (K3: each value tick says they are not carried, NotSent), ascending.
    std::vector<Kernel::EntityId> hiddenPlaced;
    std::optional<std::uint32_t> inboxConfirmed;
    // K3: the values of components that do not roll back for an entity the World does not have yet as the server
    // means it (it comes with the rollback that puts it back, R-8 A), written once it is there; by entity.
    struct WaitingDirect {
        // A spawn's: written only once the rollback has decided at a confirmed point at or after the spawn's tick,
        // so not on the entity of before that a rollback to a point before the spawn may still remove (S1 b of
        // PR-2's review). 0: once the entity is in the World.
        std::uint32_t notBefore = 0;
        // A spawn's values are the whole set: the components that do not roll back and are not among them are taken
        // off the entity when they are written (an entity of before kept them, B1 of PR-2's review).
        bool whole = false;
        // (wire, bytes), the newest per wire.
        std::vector<std::pair<std::uint16_t, std::vector<std::byte>>> values;
    };
    std::map<Kernel::EntityId, WaitingDirect> waitingDirect;
    // K3: a relationship's source that does not roll back, for a source or a target not in the World yet as the server
    // means it (net-relationship declaration 6.4): by (entity, wire), the newest bytes; written once both are.
    std::map<std::pair<Kernel::EntityId, std::uint16_t>, std::vector<std::byte>> waitingRelationships;
    std::uint64_t relationshipsWaiting = 0;
    // Replacements applied (an entity's old copy despawned and a new one made in one structure update).
    std::uint64_t replaces = 0;
    std::array<std::uint64_t, kReplicaDropCount> drops{};
    // Diffable components (net-sync-diff declaration 4.7): per (entity, wire), the newest value the server sent whole
    // or as operations that this client has (its index and the T itself; the server's value, not the World's).
    struct DiffBase {
        std::uint32_t index = 0;
        std::any value;
    };
    std::map<std::pair<Kernel::EntityId, std::uint16_t>, DiffBase> diffBases;
    // K3, a component that rolls back: the values it had, by index, back to one older than the rollback depth (a late
    // value part of an older tick is applied to one of them, not to the newest: MC-1).
    struct DiffKept {
        std::uint32_t index = 0;
        std::uint32_t tick = 0;
        std::any value;
    };
    std::map<std::pair<Kernel::EntityId, std::uint16_t>, std::vector<DiffKept>> diffKept;
    // The values this client asked the server for whole (DiffReset), until one comes; and the requests not sent yet.
    std::vector<std::pair<Kernel::EntityId, std::uint16_t>> diffAsked;
    std::vector<std::pair<Kernel::EntityId, std::uint16_t>> diffResets;
    std::uint64_t diffWholesApplied = 0;
    std::uint64_t diffMessagesApplied = 0;
    std::uint64_t diffOpsApplied = 0;
    // Operations that start after the value here (none by design: DI-4), and the requests sent.
    std::uint64_t diffGaps = 0;
    std::uint64_t diffResetsSent = 0;
    // K3: late values of an older tick made from a kept value.
    std::uint64_t diffHistoryRebuilt = 0;
};

// A retained message on a client: the server's World was replaced (a new generation). The client World receives
// nothing of the new one (the World generation gate); a new client World on the same connection asks the server for
// everything of it again.
struct ServerWorldReplaced final {
    std::uint32_t generation = 0;
};
inline void HashValue(Kernel::Hasher& h, const ServerWorldReplaced& v) { HashValue(h, v.generation); }


// A retained message: the Link failed (E2; the World goes on). failures is the running count.
struct NetLinkFailed final {
    std::uint64_t failures = 0;
    NetFailureCode code = NetFailureCode::LinkFailed;
    std::string message;
};
inline void HashValue(Kernel::Hasher& h, const NetLinkFailed& v) {
    HashValue(h, v.failures);
    HashValue(h, v.code);
    HashValue(h, v.message);
}

// The World's way to the Product's NetService, the registrations and the World side of the connections (a
// Resource the prepare function puts there: O-15).
struct NetWorldLink final {
    static constexpr bool kInSummary = false;
    NetService* service = nullptr;
    NetRole role = NetRole::Server;
    std::shared_ptr<const NetRegistry> registry;
    std::optional<std::string> fingerprint;
    std::optional<IdRange> idRange;
    // Server: connection id -> Peer entity. Client: its one Peer entity (0: none yet) and whether its end was
    // reported.
    std::map<std::uint32_t, Kernel::EntityId> peers;
    // Server: connection id -> the client World epoch told with PeerReady (its client World asked for this server World
    // under that epoch; revision 2, 2.4).
    std::map<std::uint32_t, std::uint32_t> ready;
    // Server: this World's own generation (its prepare function's; revision 2, 2.1b), what it stamps, sends and
    // compares with; and whether the connections were told of it.
    std::uint32_t generation = 0;
    bool announced = false;
    // Server: the connections not yet told of this World (its ServerWorld, 2.2; the connection did not take it, queue
    // full): told again each frame until taken.
    std::set<std::uint32_t> untold;
    // Whether the World is in its place (Orchestration's WorldSwap, read by ReceiveNet each frame): a World built aside
    // does not touch the connection layer (revision 2, 2.1a). Every net System that does reads this first.
    bool swappedIn = false;
    // Client: how this World joins a server World (NetWorldOptions::join).
    NetJoin join = NetJoin::Automatic;
    Kernel::EntityId clientPeer = 0;
    bool clientEndReported = false;
    // A client World: its NetConnectTarget is read at its first frame (targetPending); it asks for everything under its
    // epoch with a resync (ApplyReplication, R2).
    bool targetPending = false;
    std::uint64_t reportedLinkFailures = 0;
    // K3 (D-5): a client World with a rollback strategy. The replicated types the rollback Module rolls back (by wire
    // id) go into its inbox; the others are written directly, as at K1. depth: the strategy's DefaultInputLength (the
    // official strategy's depth), for dropping a value older than the confirmed point by more (0: none dropped).
    bool rollsBack = false;
    // Server: the value bytes per tick and Peer (step 5; 0: no limit), and the spawn bytes (I4-net N2; 0: no limit).
    std::uint32_t valueBytesPerTick = 0;
    std::uint32_t spawnBytesPerTick = 0;
    std::vector<bool> rollbackComponents;
    std::vector<bool> rollbackResources;
    std::uint32_t rollbackDepth = 0;
};

// The time the player saw when it gave an input (C-IN2): a Match tick and the fraction towards the next one. The
// fraction is one byte, as lightyear's Overstep goes on the wire (crates/core/core/src/time.rs:25-33, 90-104: a
// U0F16 kept, a U0F8 sent; its note: about 0.2 % quantization for one byte).
struct ViewTime final {
    std::uint32_t tick = 0;
    std::uint8_t overstep = 0;
    friend constexpr bool operator==(const ViewTime&, const ViewTime&) noexcept = default;
};

// The counts of one Peer's input buffer (D-12; G-6).
struct InputCounts final {
    // Slots read from input messages, and what became of each.
    std::uint64_t slotsReceived = 0;
    std::uint64_t stored = 0;
    std::uint64_t duplicates = 0;
    // At or before the tick already consumed.
    std::uint64_t late = 0;
    // Beyond the server's tick + window.
    std::uint64_t outsideWindow = 0;
    // Steps the entry ran: with the slot of that tick, or holding the last one (missing).
    std::uint64_t consumed = 0;
    std::uint64_t missing = 0;
    // Stored and passed by the server's tick without the entry consuming them (no controlled entity yet).
    std::uint64_t expired = 0;
    // Input messages sent (client) or read (server).
    std::uint64_t messages = 0;
};

// One Peer's inputs of type T by tick (D-11; on the Peer entity at both ends: NT-10). The client's product puts its
// local input in with Set; the server fills it from the client's messages. The entry writes slot n into the
// controlled entity's T in step n. lightyear's InputBuffer (crates/inputs/inputs/src/input_buffer.rs) is the shape.
template <class T>
struct PeerInput final {
    static constexpr bool kInSummary = false;
    struct Slot {
        T value{};
        ViewTime view;
    };
    FlatMap<std::uint32_t, Slot> slots;
    // The newest tick consumed (the server's window starts after it), and the last value written (held when a
    // slot is missing).
    std::optional<std::uint32_t> consumedThrough;
    std::optional<T> last;
    ViewTime lastView;
    std::uint32_t lastSentTick = 0;
    InputCounts counts;

    // The client's product: the input of tick (a Match tick) and the time the player saw.
    void Set(const std::uint32_t tick, T value, const ViewTime view = {}) { slots[tick] = Slot{std::move(value), view}; }
};
static_assert(Kernel::Detail::kStorable<PeerInput<int>>, "PeerInput<T> is an ECS component: nothrow movable (W-8)");

// What a Peer sees (C-VIS1, C-VIS2; step 5): on the Peer entity at the server, written by the product (its own rule
// decides; a System that fills it each tick, as replicon's ClientVisibility is filled). Without it the Peer sees every
// replicated entity and no private component. An entity the Peer stops seeing is removed at that client (only
// WhileVisible: replicon's ScopeLifetime::WhileVisible); seen again, it is sent whole under the same id.
// Each entity is in one of three states for the Peer: shown (Show), unsaid (neither), hidden (Hide); the later call
// wins. An entity that follows its relationship targets reads only the hidden state (I4-net N1): shown does not make
// it come before its holder (net-relationship Q-A1 (i)), hidden keeps it away in both modes.
struct PeerVisibility final {
    static constexpr bool kInSummary = false;
    // false: only the shown entities are seen; true: every entity not hidden.
    bool everything = true;
    // The shown and the hidden entities, each ascending and never both holding one (Show and Hide keep them so).
    std::vector<Kernel::EntityId> entities;
    std::vector<Kernel::EntityId> hidden;
    // The private components this Peer sees, (entity, type), in no order (C-VIS2: replicon's visibility scoped to
    // components).
    std::vector<std::pair<Kernel::EntityId, Kernel::TypeKey>> privateComponents;

    void Show(Kernel::EntityId entity) {
        Insert(entities, entity);
        Erase(hidden, entity);
    }
    void Hide(Kernel::EntityId entity) {
        Erase(entities, entity);
        Insert(hidden, entity);
    }
    [[nodiscard]] bool Hides(Kernel::EntityId entity) const { return std::binary_search(hidden.begin(), hidden.end(), entity); }
    [[nodiscard]] bool Sees(Kernel::EntityId entity) const {
        return !Hides(entity) && (everything || std::binary_search(entities.begin(), entities.end(), entity));
    }
    template <class T>
    void ShowPrivate(Kernel::EntityId entity) {
        if (!SeesPrivate(entity, Kernel::KeyOf<T>())) privateComponents.emplace_back(entity, Kernel::KeyOf<T>());
    }
    template <class T>
    void HidePrivate(Kernel::EntityId entity) {
        std::erase(privateComponents, std::pair<Kernel::EntityId, Kernel::TypeKey>{entity, Kernel::KeyOf<T>()});
    }
    [[nodiscard]] bool SeesPrivate(Kernel::EntityId entity, Kernel::TypeKey key) const {
        return std::find(privateComponents.begin(), privateComponents.end(), std::pair<Kernel::EntityId, Kernel::TypeKey>{entity, key}) !=
               privateComponents.end();
    }

private:
    static void Insert(std::vector<Kernel::EntityId>& ids, Kernel::EntityId entity) {
        const auto at = std::lower_bound(ids.begin(), ids.end(), entity);
        if (at == ids.end() || *at != entity) ids.insert(at, entity);
    }
    static void Erase(std::vector<Kernel::EntityId>& ids, Kernel::EntityId entity) {
        const auto at = std::lower_bound(ids.begin(), ids.end(), entity);
        if (at != ids.end() && *at == entity) ids.erase(at);
    }
};

// An entity each end puts in under the same id before the first step (a scene's object: interact-door declaration
// 4; the id is the identity, both ends allot it the same way, P1). Put by the product at both ends; not decision data,
// not replicated. The server sends its replicated components as it does any entity's, but the first time a Peer sees
// it, and every time again, the client's entity is attached (the whole set written on it), never spawned; a Peer that
// stops seeing it does not lose it: it is hidden at that client by the entity's WhenHidden rule. Only a despawn at
// the server removes it at the client (sent to every Peer that has it, seen or not).
struct Placed final {
    static constexpr bool kInSummary = false;
};

// What a client does with a Placed entity its Peer stops seeing (the two defaults of P2). Detach: the replicated
// components are taken off, the entity and its own components stay (replicon's WhileVisible, its scope the replicated
// components, since the entity is the scene's). Retain: the last values stay (replicon's AfterFirstVisibility). Either
// way the entity carries NotReceiving until it is attached again, and no value reaches it while hidden.
enum class HiddenRule : std::uint8_t { Detach = 0, Retain = 1 };
// The author's rule for one Placed entity, on it at the server (without it: Detach). An author's own rule is built
// on these: a rule per entity, a System on NotReceiving, or a PeerVisibility that keeps the entity seen.
struct WhenHidden final {
    HiddenRule rule = HiddenRule::Detach;
};
inline void HashValue(Kernel::Hasher& h, const WhenHidden& v) { HashValue(h, static_cast<std::uint8_t>(v.rule)); }

// At a client: this Placed entity receives nothing from the server now (not attached yet, or hidden). Put and taken
// off by the net Module; a local component, not decision data, not rolled back.
struct NotReceiving final {
    static constexpr bool kInSummary = false;
};

// How much an entity's values matter when a tick's values do not fit the Peer's budget (step 5; author's, on the
// entity at the server; without it 1). Each tick an entity's changed values wait, its accumulated priority grows by
// its weight; the tick sends the highest first, and a sent entity starts again from 0 (the idea of lightyear's
// accumulated priority, crates/transport/transport/src/channel/send_reliable.rs, kept per entity here, not per
// message until its ack).
struct NetPriority final {
    std::uint32_t weight = 1;
};
inline void HashValue(Kernel::Hasher& h, const NetPriority& v) { HashValue(h, v.weight); }

// The entity a Peer controls (written by the product; the network does not know the player, P12).
struct PeerControls final {
    Kernel::EntityId entity = 0;
};
inline void HashValue(Kernel::Hasher& h, const PeerControls& v) { HashValue(h, v.entity); }

// W-8 for every ECS component of the net Module, checked where they are defined. libc++ and libstdc++ move std::map
// without throwing and MSVC does not, so a node container in a component compiles here and fails only on Windows:
// the components hold FlatMap and std::vector instead (FlatMap.hpp), and these asserts keep the rule visible.
static_assert(Kernel::Detail::kStorable<PeerLedger>, "PeerLedger is an ECS component: nothrow movable (W-8)");
static_assert(Kernel::Detail::kStorable<PeerControls>, "PeerControls is an ECS component: nothrow movable (W-8)");
static_assert(Kernel::Detail::kStorable<PeerVisibility>, "PeerVisibility is an ECS component: nothrow movable (W-8)");
static_assert(Kernel::Detail::kStorable<NetPriority>, "NetPriority is an ECS component: nothrow movable (W-8)");
static_assert(Kernel::Detail::kStorable<Placed>, "Placed is an ECS component: nothrow movable (W-8)");
static_assert(Kernel::Detail::kStorable<WhenHidden>, "WhenHidden is an ECS component: nothrow movable (W-8)");
static_assert(Kernel::Detail::kStorable<NotReceiving>, "NotReceiving is an ECS component: nothrow movable (W-8)");
static_assert(Kernel::Detail::kStorable<FlatMap<std::uint32_t, int>>, "FlatMap must stay nothrow movable (W-8)");

// The options of an input type.
template <class T>
struct InputOptions final {
    Codec<T> codec = DefaultCodec<T>();
    // Slots repeated in each message (lightyear crates/inputs/inputs/src/config.rs:16-19, 50: packet_redundancy 5).
    std::uint16_t redundancy = 5;
    // The server takes slots in (consumed, tick + window] (the rollback Module's InputHistoryLength::Long; lightyear
    // keeps +-64 ticks).
    std::uint32_t window = 64;
    // Applied to the last value when a slot is missing and it is held: clears the one-shot fields (a press) so a
    // held input does not fire again (C-IN3). None: held as it is.
    std::function<void(T&)> held;
};

namespace Detail {

using SystemResult = Base::Result<void, Kernel::KernelError>;

// Prunes a buffer to the window behind its newest slot (both ends).
template <class T>
void PruneInputs(PeerInput<T>& input, const std::uint32_t keep) {
    if (input.slots.empty()) return;
    const std::uint32_t newest = input.slots.rbegin()->first;
    while (!input.slots.empty() && input.slots.begin()->first + keep < newest) input.slots.erase(input.slots.begin());
}

// The entry System of input T (D-11): the same name, access and mount at both ends (so the consistency fingerprints
// agree). In step n it writes each Peer's slot n into the entity the Peer controls; a missing slot holds the last
// value (counted). Added through authority.Ingress where the World has an authority strategy (it is skipped while
// resimulating; the rollback Module writes the recorded inputs back), with AddSystem otherwise (K1).
template <class T>
SystemResult ApplyInput(Kernel::Query<Kernel::Write<PeerInput<T>>, Kernel::Read<PeerControls>> peers,
                        Kernel::Query<Kernel::Write<T>> targets, Kernel::Res<WorldTime::Tick> tick,
                        Kernel::Res<NetWorldLink> link) {
    const auto now = static_cast<std::uint32_t>(tick->value);
    const InputOptions<T>* options = nullptr;
    for (const auto& input : link->registry->inputs) {
        if (input->key == Kernel::KeyOf<T>()) options = static_cast<const InputOptions<T>*>(input->options.get());
    }
    peers.ForEach([&](Kernel::EntityId, Kernel::Mut<PeerInput<T>> input, const PeerControls& controls) {
        if (controls.entity == 0 || !targets.Contains(controls.entity)) return;
        auto& buffer = input.Get();
        T value{};
        const auto slot = buffer.slots.find(now);
        if (slot != buffer.slots.end()) {
            value = slot->second.value;
            buffer.lastView = slot->second.view;
            ++buffer.counts.consumed;
        } else {
            // Hold the last value, its one-shot fields cleared (a press fires once: C-IN3).
            if (buffer.last) value = *buffer.last;
            if (options != nullptr && options->held) options->held(value);
            ++buffer.counts.missing;
        }
        buffer.last = value;
        buffer.consumedThrough = now;
        *targets.template GetMut<T>(controls.entity) = value;
    });
    return {};
}


inline Kernel::SystemOptions MountedAt(std::string name, const std::string_view stage) {
    Kernel::SystemOptions options;
    options.name = std::move(name);
    Kernel::Mount mount;
    mount.schedule = std::string(Orchestration::DefaultSchedules::frame);
    mount.stage = std::string(stage);
    options.mounts.push_back(std::move(mount));
    return options;
}

// Server: one World message written (its outbox entry made): counted for the connections it is for (2.6) and queued.
void CollectServerMessage(const NetWorldLink& link, OutgoingServerMessage out, NetOutbox& outbox);

// Server, Main/PostUpdate: reads the World's M with its own cursor and queues each for ReplicateOut.
template <class M>
SystemResult CollectServerMessages(Kernel::MessageReader<M> reader, Kernel::Res<NetWorldLink> link,
                                   Kernel::ResMut<NetOutbox> outbox) {
    const MessageEntry<M>* entry = link->registry->template Message<M>();
    for (const M* message : reader.Read()) {
        OutgoingServerMessage out;
        out.wire = entry->wire;
        if (entry->recipient) out.recipient = entry->recipient(*message);
        NetWriter writer(out.bytes);
        entry->codec.encode(writer, *message);
        CollectServerMessage(*link, std::move(out), *outbox);
    }
    return {};
}

// Server: sends one connection-scoped message (its wire id, its bytes) to the connections it is for, at once (2.3);
// from a World not in its place, counted and not sent (2.1a).
void SendConnectionMessage(const NetWorldLink& link, const ConnectionMessageEntryBase& entry, std::uint16_t wire,
                           std::optional<Kernel::EntityId> recipient, const std::vector<std::byte>& bytes);

// The Product's entry for the connection-scoped message M and its wire id (its place in the Product's table).
template <class M>
struct FoundConnectionMessage {
    const ConnectionMessageEntry<M>* entry = nullptr;
    std::uint16_t wire = 0;
};
template <class M>
FoundConnectionMessage<M> FindConnectionMessage(const NetService* service) {
    if (service == nullptr) return {};
    const auto& table = service->ConnectionMessages();
    for (std::size_t i = 0; i < table.size(); ++i) {
        if (table[i]->key == Kernel::KeyOf<M>()) {
            return {static_cast<const ConnectionMessageEntry<M>*>(table[i].get()), static_cast<std::uint16_t>(i)};
        }
    }
    return {};
}

// Server, Main/PostUpdate: sends each connection-scoped M written this frame (revision 2, 2.3).
template <class M>
SystemResult SendConnectionMessages(Kernel::MessageReader<M> reader, Kernel::Res<NetWorldLink> link) {
    const FoundConnectionMessage<M> found = FindConnectionMessage<M>(link->service);
    for (const M* message : reader.Read()) {
        if (found.entry == nullptr) continue;
        std::vector<std::byte> bytes;
        NetWriter writer(bytes);
        found.entry->codec.encode(writer, *message);
        SendConnectionMessage(*link, *found.entry, found.wire, found.entry->recipient ? found.entry->recipient(*message) : std::nullopt, bytes);
    }
    return {};
}

// Client, Main/PreUpdate: hands out the connection-scoped M that arrived this frame as FromServerWorld<M>, bound to a
// server World or not (revision 2, 2.3); once each.
template <class M>
SystemResult DeliverConnectionMessages(Kernel::MessageWriter<FromServerWorld<M>> writer, Kernel::Res<NetWorldLink> link,
                                       Kernel::ResMut<NetReplicaState> state) {
    const FoundConnectionMessage<M> found = FindConnectionMessage<M>(link->service);
    const ConnectionMessageEntry<M>* entry = found.entry;
    if (entry == nullptr) return {};
    auto& arrived = state->connectionMessages;
    for (auto it = arrived.begin(); it != arrived.end();) {
        if (it->wire != found.wire) {
            ++it;
            continue;
        }
        M message{};
        NetReader reader(it->bytes);
        if (entry->codec.decode(reader, message) && reader.Remaining() == 0) {
            writer.Send(FromServerWorld<M>{it->generation, std::move(message)});
            ++state->serverMessagesDelivered;
        } else {
            ++state->drops[static_cast<std::size_t>(ReplicaDrop::Malformed)];
        }
        it = arrived.erase(it);
    }
    return {};
}

// Client, Main/PreUpdate: writes the M that arrived (after the structure they need) into the World's Message<M>.
template <class M>
SystemResult DeliverServerMessages(Kernel::MessageWriter<M> writer, Kernel::Res<NetWorldLink> link,
                                   Kernel::ResMut<NetReplicaState> state) {
    const MessageEntry<M>* entry = link->registry->template Message<M>();
    auto& ready = state->readyMessages;
    for (auto it = ready.begin(); it != ready.end();) {
        if (it->wire != entry->wire) {
            ++it;
            continue;
        }
        M message{};
        NetReader reader(it->bytes);
        if (entry->codec.decode(reader, message) && reader.Remaining() == 0) {
            writer.Send(std::move(message));
            ++state->serverMessagesDelivered;
        } else {
            ++state->drops[static_cast<std::size_t>(ReplicaDrop::Malformed)];
        }
        it = ready.erase(it);
    }
    return {};
}

// Client: hands one client message's bytes to the connection on its channel (under the server World's generation and
// this client World's epoch, as the inputs go), counting what happened.
void SendClientMessage(const NetWorldLink& link, NetReplicaState& state, std::uint16_t wire, std::span<const std::byte> bytes);

// Client, Main/PostUpdate: reads the World's M with its own cursor and sends each to the server.
template <class M>
SystemResult CollectClientMessages(Kernel::MessageReader<M> reader, Kernel::Res<NetWorldLink> link,
                                   Kernel::ResMut<NetReplicaState> state) {
    const MessageEntry<M>* entry = link->registry->template ClientMessage<M>();
    std::vector<std::byte> bytes;
    for (const M* message : reader.Read()) {
        bytes.clear();
        NetWriter writer(bytes);
        entry->codec.encode(writer, *message);
        SendClientMessage(*link, state.Get(), entry->wire, bytes);
    }
    return {};
}

// Server, Main/PreUpdate: writes the M the clients sent (read by ReceiveClientMessages this frame) into the World's
// Message<FromPeer<M>>; a payload M's codec cannot read is noted for its Peer's Malformed count.
template <class M>
SystemResult DeliverClientMessages(Kernel::MessageWriter<FromPeer<M>> writer, Kernel::Res<NetWorldLink> link,
                                   Kernel::ResMut<NetInbox> inbox) {
    const MessageEntry<M>* entry = link->registry->template ClientMessage<M>();
    const auto& buckets = inbox.Read().byWire;
    if (entry->wire >= buckets.size() || buckets[entry->wire].empty()) return {};
    std::vector<IncomingClientMessage> taken;
    taken.swap(inbox->byWire[entry->wire]);
    for (IncomingClientMessage& message : taken) {
        FromPeer<M> received{message.peer, message.userId, M{}};
        NetReader reader(message.bytes);
        if (entry->codec.decode(reader, received.message) && reader.Remaining() == 0) {
            writer.Send(std::move(received));
            ++inbox->delivered;
        } else {
            ++inbox->undecoded[message.peer];
        }
    }
    return {};
}

// Server, Main/First after ReceiveNet: reads the clients' messages (the product's channels) into NetInbox.
SystemResult ReceiveClientMessages(ReplicaWorld world);

// Marks a System authority.OneEndOnly in a World with an authority strategy; nothing in one without (K1).
void MarkOneEnd(Orchestration::WorldSetup& setup, const std::string& system, const std::string& reason);

bool IsServer(Kernel::Res<NetWorldRole> role);
bool IsClient(Kernel::Res<NetWorldRole> role);
// Whether a value part's entries can be read whole: every length, wire id and Diffable form (net-sync-diff declaration
// 4.7). The client applies and confirms only a part that can.
bool ReadableValuePart(const NetRegistry& registry, std::span<const std::byte> entries);

inline constexpr std::string_view kApplyInputPrefix = "ApplyInput:";
inline constexpr std::string_view kPeerInputPrefix = "PeerInput:";

// Prefix followed by T::kName, joined at compile time: an explicit name made from explicit names.
template <const std::string_view& Prefix, class T>
struct PrefixedName final {
private:
    static constexpr std::string_view kTail{T::kName};
    static constexpr auto kChars = [] {
        std::array<char, Prefix.size() + kTail.size()> chars{};
        std::copy(Prefix.begin(), Prefix.end(), chars.begin());
        std::copy(kTail.begin(), kTail.end(), chars.begin() + static_cast<std::ptrdiff_t>(Prefix.size()));
        return chars;
    }();

public:
    static constexpr std::string_view kName{kChars.data(), kChars.size()};
};

} // namespace Detail

// An input type (NetEntry::Input<T>) names itself: T::kName is the input's name on the wire and in the fingerprints.
template <class T>
concept NamedInput = requires {
    { T::kName } -> std::convertible_to<std::string_view>;
};

// The entry System of input T (NetEntry::Input<T>) as an order target: the System that writes the client's own
// PeerInput<T> orders itself `before` it.
template <NamedInput T>
using ApplyInputSystem = Detail::PrefixedName<Detail::kApplyInputPrefix, T>;

// D-13: the run conditions of logic that runs at one end. Register the same System at both ends with the condition,
// so the consistency fingerprints stay the same; it does not run at the other end. Only in a World with a net role.
[[nodiscard]] inline Kernel::ConditionRef OnServer() { return Kernel::Condition<&Detail::IsServer>("net.OnServer"); }
[[nodiscard]] inline Kernel::ConditionRef OnClient() { return Kernel::Condition<&Detail::IsClient>("net.OnClient"); }

// Whose visibility a relationship's source has at a Peer (net-relationship declaration 6.4, Q-A (A)).
enum class RelationshipVisibility : std::uint8_t {
    // Its own (the Peer's PeerVisibility).
    Own,
    // Its target's, up to the first entity that follows nothing: seen when every such root is seen and at that client.
    FollowTarget,
};
// What the server does with a relationship's source whose target is not at a client (Q-A2 (a'')).
enum class WhenTargetAbsent : std::uint8_t {
    // The whole source entity is not sent (removed there when it was).
    WithholdEntity,
    // The entity is sent without this component.
    WithholdComponent,
};

// The options of NetEntry::Replicate<T> (step 5).
struct ReplicateOptions final {
    // Private data (C-VIS2): sent only to a Peer whose PeerVisibility shows it (ShowPrivate<T>) for that entity.
    bool privateComponent = false;
    // A relationship's source only (Kernel::kRelationshipSource<T>).
    RelationshipVisibility visibility = RelationshipVisibility::Own;
    WhenTargetAbsent whenTargetAbsent = WhenTargetAbsent::WithholdEntity;
};

// The author's way in: made from the WorldSetup of any Build of a World the net Module is built into (the
// product's own included); without the Module it is a GYO_ASSERT. Registers at both ends the same way.
class NetEntry final {
public:
    explicit NetEntry(Orchestration::WorldSetup& setup);

    // A component the server replicates (T is registered by the author). The codec writes each field; there is no
    // byte copy. A type without a default codec (not a number, an enum or an aggregate the net Module makes a codec
    // for, FieldEncodable) and no codec given is a GYO_ASSERT.
    // The server's value bytes per tick and Peer (step 5; 0: no limit, the default). Over it, the values that do not
    // fit wait for a later tick by accumulated priority (NetPriority); a simulating client is told which (NotSent).
    void ValueBytesPerTick(std::uint32_t bytes) { table_->valueBytesPerTick = bytes; }
    // The server's bytes per tick and Peer of the entities it starts sending (I4-net N2; 0: no limit, the default):
    // the spawn operations of a structure update, each entity's whole. Over it, the new entities that do not fit wait
    // for a later tick by accumulated priority (NetPriority), each with the new entities its relationships point at;
    // they are not seen at that Peer until then. Attach, replace, change and removal are not counted.
    void SpawnBytesPerTick(std::uint32_t bytes) { table_->spawnBytesPerTick = bytes; }
    // A relationship's source (Kernel::kRelationshipSource<T>) is replicated as any component; its target side is
    // not (the client's kernel keeps it from the sources). See the options for its visibility.
    template <class T>
    void Replicate(std::string name, Codec<T> codec = DefaultCodec<T>(), ReplicateOptions options = {}) {
        table_->registry.components.push_back(MakeComponentEntry<T>(std::move(name), std::move(codec), options));
    }

    // A Diffable component (net-sync-diff declaration 4.1): replicated as Replicate<T> does, except that a Peer with
    // a recent value is sent the operations recorded since (Net::ApplyDiff) instead of the whole value. Registers
    // DiffHistory<T> in this World (the author's System that records declares it). Not a relationship's source.
    // T and T::Diff go by the codecs made from their fields (FieldCodec; net-sync-diff-eb declaration 3.1): no codec
    // is taken.
    template <Diffable T>
    void ReplicateDiff(std::string name, ReplicateOptions options = {}) {
        static_assert(!Kernel::kRelationshipSource<T>, "NetEntry::ReplicateDiff<T>: a relationship's source goes whole with the structure");
        const Codec<T> codec = FieldCodec<T>();
        const Codec<typename T::Diff> diffCodec = FieldCodec<typename T::Diff>();
        RegisterDiffHistory<T>(setup_->Registrar(), name);
        auto entry = MakeComponentEntry<T>(std::move(name), codec, options);
        ComponentEntry::Diff diff;
        diff.hashText = "gen=" + FieldHashText<T>() + ":diff=" + FieldSignature<typename T::Diff>();
        diff.check = [](ReplicaWorld& world) {
            std::vector<Kernel::EntityId> ids;
            world.template ReadColumn<T>([&](Kernel::EntityId id, Kernel::ChangeStamp, Kernel::ChangeStamp, const T&) { ids.push_back(id); });
            for (const Kernel::EntityId id : ids) {
                // An earlier id's Insert below runs hooks and observers, which may take T off a later id.
                const auto lastWrite = world.template LastWrite<T>(id);
                if (!lastWrite) continue;
                const std::uint64_t written = *lastWrite;
                const auto seen = world.template Read<DiffHistory<T>>(id, [](const DiffHistory<T>& history) { return history.lastWrite; });
                if (seen && seen->has_value()) {
                    if (**seen == written) continue;
                    // Written without ApplyDiff (or T taken off and put back) since the history last saw it (DI-6).
                    (void)world.template Modify<DiffHistory<T>>(id, [written](DiffHistory<T>& history) {
                        history.Reset(1);
                        history.lastWrite = written;
                    });
                    continue;
                }
                // No Peer was sent T before this: the history starts here.
                DiffHistory<T> history;
                history.lastWrite = written;
                (void)world.Insert(id, std::move(history));
            }
        };
        diff.state = [](ReplicaWorld& world, Kernel::EntityId id) -> std::optional<ComponentEntry::Diff::State> {
            auto read = world.template Read<DiffHistory<T>>(id, [](const DiffHistory<T>& history) {
                return ComponentEntry::Diff::State{history.index, history.base, history.Held()};
            });
            if (!read || !read->has_value()) return std::nullopt;
            return **read;
        };
        diff.encodeNewest = [encode = diffCodec.encode](ReplicaWorld& world, Kernel::EntityId id, std::uint32_t count, NetWriter& writer) {
            (void)world.template Read<DiffHistory<T>>(id, [&](const DiffHistory<T>& history) {
                GYO_ASSERT(count <= history.Held());
                for (std::uint32_t n = history.Held() - count; n < history.Held(); ++n) encode(writer, history.At(n));
            });
        };
        diff.decode = [decode = codec.decode](std::span<const std::byte> whole, std::any& value) {
            T decoded{};
            NetReader reader(whole);
            if (!decode(reader, decoded) || reader.Remaining() != 0) return false;
            value = std::move(decoded);
            return true;
        };
        diff.applyOperations = [decodeDiff = diffCodec.decode](std::any& value, NetReader& operations, std::uint16_t count,
                                                               std::uint32_t skip) {
            T* typed = std::any_cast<T>(&value);
            GYO_ASSERT(typed != nullptr && "NetEntry::ReplicateDiff<T>: the client's value is a T");
            for (std::uint32_t n = 0; n < count; ++n) {
                typename T::Diff one{};
                if (!decodeDiff(operations, one)) return false;
                if (n >= skip && !T::ApplyDiff(*typed, one)) return false;
            }
            return true;
        };
        diff.encode = [encode = codec.encode](const std::any& value, std::vector<std::byte>& out) {
            const T* typed = std::any_cast<T>(&value);
            GYO_ASSERT(typed != nullptr && "NetEntry::ReplicateDiff<T>: the client's value is a T");
            out.clear();
            NetWriter writer(out);
            encode(writer, *typed);
        };
        entry->diff = std::move(diff);
        entry->encode = [encode = codec.encode](ReplicaWorld& world, Kernel::EntityId id, NetWriter& writer) {
            const auto index = world.template Read<DiffHistory<T>>(id, [](const DiffHistory<T>& history) { return history.index; });
            auto read = world.template Read<T>(id, [&](const T& value) {
                writer.Value(static_cast<std::uint8_t>(DiffForm::Whole));
                writer.Value(index && index->has_value() ? **index : std::uint32_t{0});
                encode(writer, value);
            });
            return read.has_value() && *read;
        };
        table_->registry.components.push_back(std::move(entry));
    }

private:
    template <class T>
    std::shared_ptr<ComponentEntry> MakeComponentEntry(std::string name, Codec<T> codec, ReplicateOptions options) {
        static_assert(!Kernel::kRelationshipTarget<T>,
                      "GYO_NET_REJECT_REPLICATE_RELATIONSHIP_TARGET: replicate the relationship's source; its target side "
                      "is kept by the kernel at each end (net-relationship declaration 6.2)");
        GYO_ASSERT(codec.encode && codec.decode && "NetEntry::Replicate<T>: give T's codec (encode and decode); no byte copy");
        if constexpr (!Kernel::kRelationshipSource<T>) {
            GYO_ASSERT(options.visibility == RelationshipVisibility::Own &&
                       options.whenTargetAbsent == WhenTargetAbsent::WithholdEntity &&
                       "NetEntry::Replicate<T>: visibility and whenTargetAbsent are a relationship source's options");
        }
        GYO_ASSERT(table_->registry.components.size() < 64 && "NetEntry::Replicate: at most 64 replicated components");
        auto entry = std::make_shared<ComponentEntry>();
        entry->name = std::move(name);
        entry->version = codec.version;
        entry->wire = static_cast<std::uint16_t>(table_->registry.components.size());
        entry->key = Kernel::KeyOf<T>();
        entry->privateComponent = options.privateComponent;
        if constexpr (Kernel::kRelationshipSource<T>) {
            ComponentEntry::Source source;
            source.kind = T::kRelationship;
            source.follow = options.visibility == RelationshipVisibility::FollowTarget;
            source.withholdEntity = options.whenTargetAbsent == WhenTargetAbsent::WithholdEntity;
            source.targetOf = [](ReplicaWorld& world, Kernel::EntityId id) -> std::optional<Kernel::EntityId> {
                auto read = world.template Read<T>(id, [](const T& value) { return T::TargetOf(value); });
                if (!read) return std::nullopt;
                return *read;
            };
            source.targetOfBytes = [decode = codec.decode](std::span<const std::byte> bytes) -> std::optional<Kernel::EntityId> {
                T value{};
                NetReader reader(bytes);
                if (!decode(reader, value) || reader.Remaining() != 0) return std::nullopt;
                return T::TargetOf(value);
            };
            source.visitTargets = [](ReplicaWorld& world, const std::function<void(Kernel::EntityId, Kernel::EntityId)>& f) {
                world.template ReadColumn<T>(
                    [&f](Kernel::EntityId id, Kernel::ChangeStamp, Kernel::ChangeStamp, const T& value) { f(id, T::TargetOf(value)); });
            };
            source.sourcesOf = [](ReplicaWorld& world, Kernel::EntityId target) {
                auto listed = world.template Read<Kernel::RelationshipTarget<T>>(
                    target, [](const Kernel::RelationshipTarget<T>& list) { return std::vector<Kernel::EntityId>(list.begin(), list.end()); });
                if (!listed || !listed->has_value()) return std::vector<Kernel::EntityId>{};
                return std::move(**listed);
            };
            entry->source = std::move(source);
        }
        entry->visit = [](ReplicaWorld& world, const std::function<void(Kernel::EntityId, Kernel::ChangeStamp)>& f) {
            world.template ReadColumn<T>([&f](Kernel::EntityId id, Kernel::ChangeStamp, Kernel::ChangeStamp changed, const T&) {
                f(id, changed);
            });
        };
        entry->encode = [encode = codec.encode](ReplicaWorld& world, Kernel::EntityId id, NetWriter& writer) {
            auto read = world.template Read<T>(id, [&](const T& value) { encode(writer, value); });
            return read.has_value() && *read;
        };
        entry->apply = [decode = codec.decode, encode = codec.encode](ReplicaWorld& world, Kernel::EntityId id,
                                                                      std::span<const std::byte> bytes, ApplyMode mode) -> ApplyOutcome {
            T value{};
            NetReader reader(bytes);
            if (!decode(reader, value) || reader.Remaining() != 0) return ApplyOutcome::Malformed;
            if (mode != ApplyMode::Spawn) {
                // CCR-8: the same value sent again is not written, so the cell's changed stamp says only that the
                // server changed it. Compared through the codec's bytes: T needs no ==.
                auto same = world.template Read<T>(id, [&](const T& now) {
                    std::vector<std::byte> current;
                    NetWriter currentWriter(current);
                    encode(currentWriter, now);
                    return current.size() == bytes.size() && std::equal(current.begin(), current.end(), bytes.begin());
                });
                if (same && same->has_value() && **same) return ApplyOutcome::Unchanged;
            }
            if (mode == ApplyMode::Spawn) {
                auto spawned = world.SpawnWithId(id, std::move(value));
                if (!spawned) return ApplyOutcome::Failed;
                return spawned->has_value() ? ApplyOutcome::Rejected : ApplyOutcome::Applied;
            }
            if constexpr (Kernel::kRelationshipSource<T>) {
                // A relationship's source is never written in place (DI-KS 29): inserted, which moves it to the new
                // target in one step. The caller checked the target is alive (a refused insert would take the
                // relationship the entity has off). It comes in structure updates only.
                auto inserted = world.Insert(id, std::move(value));
                if (!inserted) return ApplyOutcome::Failed;
                return *inserted ? ApplyOutcome::Applied : ApplyOutcome::Missing;
            } else {
                // Modify sets the cell's changed stamp, so the game's Changed<T> sees the write.
                auto modified = world.template Modify<T>(id, [&value](T& cell) { cell = std::move(value); });
                if (!modified) return ApplyOutcome::Failed;
                if (*modified) return ApplyOutcome::Applied;
                if (mode == ApplyMode::SetIfPresent) return ApplyOutcome::Missing;
                auto inserted = world.Insert(id, std::move(value));
                if (!inserted) return ApplyOutcome::Failed;
                return *inserted ? ApplyOutcome::Applied : ApplyOutcome::Missing;
            }
        };
        entry->remove = [](ReplicaWorld& world, Kernel::EntityId id) {
            auto removed = world.template Remove<T>(id);
            return removed.has_value() && *removed;
        };
        entry->toInbox = [decode = codec.decode](ReplicaWorld& world, Kernel::EntityId id, std::span<const std::byte> bytes,
                                                 std::uint64_t tick) {
            T value{};
            NetReader reader(bytes);
            if (!decode(reader, value) || reader.Remaining() != 0) return false;
            (void)world.template Modify<Rollback::RollbackInbox>(
                [&](Rollback::RollbackInbox& inbox) { inbox.template Value<T>(id, tick, std::move(value)); });
            return true;
        };
        entry->removedToInbox = [](ReplicaWorld& world, Kernel::EntityId id, std::uint64_t tick) {
            (void)world.template Modify<Rollback::RollbackInbox>(
                [&](Rollback::RollbackInbox& inbox) { inbox.template Removed<T>(id, tick); });
        };
        return entry;
    }

public:

    // A Resource R the server replicates as a value V (net-module declaration Q8 (b)); R is registered as a Resource by
    // the author at both ends. Every tick the server sends V when R was written since that Peer last confirmed it
    // (its changed stamp), in the first value part, under the same confirmation as the components. The client
    // writes it with apply once the structure the part needs is applied (K1, K2; K3 is NT-E5 until step 4).
    //   codec  how V goes on the wire (DefaultCodec<V> for a number, an enum or a FieldEncodable aggregate);
    //   read   server: the value of R to send, nullopt for none; empty when V is R (R itself);
    //   apply  client: writes the value; empty when V is R: SetResource<R>, not written when the codec gives the
    //          same bytes as the value there (CCR-8). An apply of the author's own compares first as well (CCR-8).
    // The time Module's Resources are written every frame (their Changed() is always true): they are not replicated
    // and an author does not register them (each end keeps its own time, D-9).
    template <class R, class V = R>
    struct ResourceOptions final {
        Codec<V> codec = DefaultCodec<V>();
        std::function<std::optional<V>(const R&)> read;
        std::function<Kernel::SystemResult(ReplicaWorld&, const V&)> apply;
    };
    template <class R, class V = R>
    void ReplicateResource(std::string name, ResourceOptions<R, V> options = {}) {
        static_assert(std::is_default_constructible_v<V>, "NetEntry::ReplicateResource: the value type is decoded into a V{}");
        GYO_ASSERT(options.codec.encode && options.codec.decode &&
                   "NetEntry::ReplicateResource: give the value's codec (encode and decode); no byte copy");
        if constexpr (!std::is_same_v<R, V>) {
            GYO_ASSERT(options.read && options.apply &&
                       "NetEntry::ReplicateResource<R, V>: a value type other than the Resource needs read and apply");
        }
        GYO_ASSERT(table_->registry.resources.size() < 255 && "NetEntry::ReplicateResource: at most 255 replicated Resources");
        auto entry = std::make_shared<ResourceEntry>();
        entry->name = std::move(name);
        entry->version = options.codec.version;
        entry->wire = static_cast<std::uint16_t>(table_->registry.resources.size());
        entry->key = Kernel::KeyOf<R>();
        entry->stamp = [](ReplicaWorld& world) { return world.template ResourceStamp<R>(); };
        entry->encode = [encode = options.codec.encode, read = options.read](ReplicaWorld& world, NetWriter& writer) {
            auto written = world.template Read<R>([&](const R& resource) {
                if constexpr (std::is_same_v<R, V>) {
                    if (!read) {
                        encode(writer, resource);
                        return true;
                    }
                }
                const std::optional<V> value = read(resource);
                if (!value) return false;
                encode(writer, *value);
                return true;
            });
            return written && written->has_value() && **written;
        };
        entry->apply = [codec = options.codec, apply = options.apply](ReplicaWorld& world, std::span<const std::byte> bytes)
            -> Base::Result<ApplyOutcome, Kernel::KernelError> {
            std::optional<V> value{std::in_place};
            NetReader reader(bytes);
            if (!codec.decode(reader, *value) || reader.Remaining() != 0) return ApplyOutcome::Malformed;
            if (apply) {
                if (auto applied = apply(world, *value); !applied) return Base::Err(std::move(applied).error());
                return ApplyOutcome::Applied;
            }
            if constexpr (std::is_same_v<R, V>) {
                // CCR-8: compared through the codec's bytes, so R needs no ==.
                auto same = world.template Read<R>([&](const R& now) {
                    std::vector<std::byte> current;
                    NetWriter currentWriter(current);
                    codec.encode(currentWriter, now);
                    return current.size() == bytes.size() && std::equal(current.begin(), current.end(), bytes.begin());
                });
                if (!same) return Base::Err(std::move(same).error());
                if (same->has_value() && **same) return ApplyOutcome::Unchanged;
                if (same->has_value()) {
                    auto modified = world.template Modify<R>([&value](R& cell) { cell = std::move(*value); });
                    if (!modified) return Base::Err(std::move(modified).error());
                    return ApplyOutcome::Applied;
                }
                if (auto set = world.SetResource(std::move(*value)); !set) return Base::Err(std::move(set).error());
                return ApplyOutcome::Applied;
            } else {
                return ApplyOutcome::Failed;
            }
        };
        if constexpr (std::is_same_v<R, V>) {
            entry->toInbox = [decode = options.codec.decode](ReplicaWorld& world, std::span<const std::byte> bytes, std::uint64_t tick) {
                std::optional<R> value{std::in_place};
                NetReader reader(bytes);
                if (!decode(reader, *value) || reader.Remaining() != 0) return false;
                (void)world.template Modify<Rollback::RollbackInbox>(
                    [&](Rollback::RollbackInbox& inbox) { inbox.template ResourceValue<R>(tick, std::move(*value)); });
                return true;
            };
        }
        table_->registry.resources.push_back(std::move(entry));
    }

    // A World message M the server sends to every Peer (or to the one recipient names), after the structure update
    // of its tick; the client writes it into its Message<M> once that structure is applied. Not counted for the
    // confirmation point (D-7). M is registered as a Message by the author at both ends.
    // It goes on the product channel named channel (NetProductOptions::channels; NT-E7 when there is none, or it does
    // not carry messages from the server). Messages on one channel keep their order among themselves (a
    // connection-scoped one, AddConnectionMessage, goes at once and may pass them); messages on different channels do
    // not wait for each other, and none waits
    // for the structure on another channel than to be handed out after it.
    template <class M>
    void ServerMessage(std::string name, std::string channel, Codec<M> codec,
                       std::function<std::optional<Kernel::EntityId>(const M&)> recipient = {}) {
        GYO_ASSERT(codec.encode && codec.decode && "NetEntry::ServerMessage<M>: give M's codec (encode and decode)");
        auto entry = std::make_shared<MessageEntry<M>>();
        entry->name = name;
        entry->version = codec.version;
        entry->wire = static_cast<std::uint16_t>(table_->registry.messages.size());
        entry->key = Kernel::KeyOf<M>();
        entry->channelIndex = ChannelIndexOf(channel);
        entry->channel = std::move(channel);
        entry->codec = std::move(codec);
        entry->recipient = std::move(recipient);
        table_->registry.messages.push_back(entry);
        if (table_->role == NetRole::Server) {
            setup_->Registrar().AddSystem<&Detail::CollectServerMessages<M>>(
                Detail::MountedAt("CollectServerMessages:" + name, Orchestration::DefaultSchedules::postUpdate));
        } else if (table_->role == NetRole::Client) {
            setup_->Registrar().AddSystem<&Detail::DeliverServerMessages<M>>(
                Detail::MountedAt("DeliverServerMessages:" + name, Orchestration::DefaultSchedules::preUpdate));
            // It writes the game's message, which may be decision data, at the client only.
            Detail::MarkOneEnd(*setup_, "DeliverServerMessages:" + name, "the net Module writes the server's messages at the client");
        }
    }

    // A World message M a client sends to the server (save-loadout declaration 5.2): the client's product writes M
    // into its Message<M>; the client sends each one on the product channel named channel (NT-E7 when there is none,
    // or it does not carry messages from the client) while it is connected (written with no connection, or refused by
    // it: counted, not sent again); the server writes FromPeer<M> (the message, its
    // Peer and that Peer's userId) into its Message<FromPeer<M>>. Not an input: it is bound to no tick, not predicted,
    // not rolled back. M is registered as a Message by the author at both ends; FromPeer<M> is registered here at both
    // ends (the same registrations at each end).
    template <class M>
    void ClientMessage(std::string name, std::string channel, Codec<M> codec) {
        GYO_ASSERT(codec.encode && codec.decode && "NetEntry::ClientMessage<M>: give M's codec (encode and decode)");
        auto entry = std::make_shared<MessageEntry<M>>();
        entry->name = name;
        entry->version = codec.version;
        entry->wire = static_cast<std::uint16_t>(table_->registry.clientMessages.size());
        entry->key = Kernel::KeyOf<M>();
        entry->channelIndex = ChannelIndexOf(channel);
        entry->channel = std::move(channel);
        entry->codec = std::move(codec);
        table_->registry.clientMessages.push_back(entry);
        setup_->Registrar().Message<FromPeer<M>>({.name = "FromPeer:" + name});
        if (table_->role == NetRole::Server) {
            setup_->Registrar().AddSystem<&Detail::DeliverClientMessages<M>>(
                Detail::MountedAt("DeliverClientMessages:" + name, Orchestration::DefaultSchedules::preUpdate));
            Detail::MarkOneEnd(*setup_, "DeliverClientMessages:" + name, "the net Module writes the clients' messages at the server");
        } else if (table_->role == NetRole::Client) {
            setup_->Registrar().AddSystem<&Detail::CollectClientMessages<M>>(
                Detail::MountedAt("CollectClientMessages:" + name, Orchestration::DefaultSchedules::postUpdate));
            Detail::MarkOneEnd(*setup_, "CollectClientMessages:" + name, "the net Module sends the client's messages");
        }
    }

    // An input (D-11): T is a component on the player's entity at both ends, named by T::kName, written by the entry
    // System ApplyInputSystem<T> (ApplyInput:<T::kName>) in step n from the slot n of the Peer that controls the entity (PeerControls). The client's
    // product puts its inputs into its own Peer's PeerInput<T> (LocalInput<T>); the client sends one message a tick
    // with the last `redundancy` slots, Unreliable; the server keeps each (Peer, tick) once. T is registered by the
    // author (with authority.Component<T>(name, {.input = true}) for a decision input).
    template <NamedInput T>
    void Input(InputOptions<T> options = {}) {
        const std::string name(T::kName);
        GYO_ASSERT(options.codec.encode && options.codec.decode && "NetEntry::Input<T>: give T's codec (encode and decode)");
        auto shared = std::make_shared<InputOptions<T>>(std::move(options));
        auto entry = std::make_shared<InputEntry>();
        entry->name = name;
        entry->version = shared->codec.version;
        entry->wire = static_cast<std::uint16_t>(table_->registry.inputs.size());
        entry->key = Kernel::KeyOf<T>();
        entry->redundancy = shared->redundancy;
        entry->options = shared;
        const InputOptions<T>* typed = shared.get();
        entry->encodeRecent = [typed](ReplicaWorld& world, Kernel::EntityId peer, NetWriter& writer) {
            auto written = world.template Modify<PeerInput<T>>(peer, [&](PeerInput<T>& input) {
                if (input.slots.empty()) return false;
                const std::uint32_t end = input.slots.rbegin()->first;
                const std::uint16_t count = typed->redundancy;
                writer.Value(end);
                writer.Value(count);
                for (std::uint32_t back = count; back-- > 0;) {
                    const auto slot = input.slots.find(end - back);
                    writer.Value(static_cast<std::uint8_t>(slot != input.slots.end() ? 1 : 0));
                    if (slot == input.slots.end()) continue;
                    writer.Value(slot->second.view.tick);
                    writer.Value(slot->second.view.overstep);
                    std::vector<std::byte> bytes;
                    NetWriter valueWriter(bytes);
                    typed->codec.encode(valueWriter, slot->second.value);
                    writer.Value(static_cast<std::uint16_t>(bytes.size()));
                    writer.Bytes(bytes);
                }
                ++input.counts.messages;
                Detail::PruneInputs(input, 2 * typed->window);
                return true;
            });
            return written.has_value() && written->has_value() && **written;
        };
        entry->ensure = [](ReplicaWorld& world, Kernel::EntityId peer) {
            const auto has = world.template Read<PeerInput<T>>(peer, [](const PeerInput<T>&) {});
            if (!(has && *has)) (void)world.Insert(peer, PeerInput<T>{});
        };
        entry->fill = [typed](ReplicaWorld& world, Kernel::EntityId peer, NetReader& reader, std::uint32_t serverTick) {
            const auto has = world.template Read<PeerInput<T>>(peer, [](const PeerInput<T>&) {});
            if (!(has && *has)) (void)world.Insert(peer, PeerInput<T>{});
            bool readable = true;
            (void)world.template Modify<PeerInput<T>>(peer, [&](PeerInput<T>& input) {
                std::uint32_t end = 0;
                std::uint16_t count = 0;
                if (!reader.Value(end) || !reader.Value(count)) {
                    readable = false;
                    return;
                }
                ++input.counts.messages;
                for (std::uint32_t back = count; back-- > 0;) {
                    std::uint8_t present = 0;
                    if (!reader.Value(present)) {
                        readable = false;
                        return;
                    }
                    if (present == 0) continue;
                    typename PeerInput<T>::Slot slot;
                    std::uint16_t length = 0;
                    std::span<const std::byte> bytes;
                    if (!reader.Value(slot.view.tick) || !reader.Value(slot.view.overstep) || !reader.Value(length) ||
                        !reader.Bytes(length, bytes)) {
                        readable = false;
                        return;
                    }
                    NetReader valueReader(bytes);
                    if (!typed->codec.decode(valueReader, slot.value)) {
                        readable = false;
                        return;
                    }
                    const std::uint32_t tick = end - back;
                    ++input.counts.slotsReceived;
                    // The window (consumed, serverTick + window]; each (Peer, tick) kept once (C-IN1, C-IN3).
                    if (input.consumedThrough && tick <= *input.consumedThrough) {
                        ++input.counts.late;
                    } else if (tick > serverTick + typed->window) {
                        ++input.counts.outsideWindow;
                    } else if (!input.slots.emplace(tick, std::move(slot)).second) {
                        ++input.counts.duplicates;
                    } else {
                        ++input.counts.stored;
                    }
                }
                if (input.consumedThrough) {
                    while (!input.slots.empty() && input.slots.begin()->first <= *input.consumedThrough) {
                        input.slots.erase(input.slots.begin());
                    }
                } else {
                    // Nothing consumed yet (no controlled entity, small thing 1): the slots the server's tick passed
                    // are expired, counted (stored = consumed + expired + still ahead).
                    while (!input.slots.empty() && input.slots.begin()->first <= serverTick) {
                        input.slots.erase(input.slots.begin());
                        ++input.counts.expired;
                    }
                }
            });
            return readable;
        };
        table_->registry.inputs.push_back(std::move(entry));
        if (!table_->role) return;
        setup_->Registrar().Component<PeerInput<T>>({.name = std::string(Detail::kPeerInputPrefix) + name});
        Kernel::SystemOptions apply;
        apply.name = std::string(ApplyInputSystem<T>::kName);
        Kernel::Mount mount;
        mount.schedule = fixedSchedule_;
        mount.stage = std::string(Orchestration::DefaultSchedules::first);
        apply.mounts.push_back(std::move(mount));
        const auto* authority = setup_->Options<Authority::AuthorityOptions>();
        if (authority != nullptr && authority->strategy != nullptr &&
            setup_->Buffer().Find<Authority::AuthorityRegistrations>() != nullptr) {
            Authority::AuthorityEntry(*setup_).Ingress<&Detail::ApplyInput<T>>(std::move(apply));
        } else {
            setup_->Registrar().AddSystem<&Detail::ApplyInput<T>>(std::move(apply));
        }
    }

private:
    // The transport index of the product channel named channel, or nullopt (no NetService, no such channel).
    [[nodiscard]] std::optional<std::size_t> ChannelIndexOf(const std::string& channel) const {
        const NetService* service = setup_->ProductBuffer().Find<NetService>();
        return service != nullptr ? service->ChannelIndex(channel) : std::nullopt;
    }

    Orchestration::WorldSetup* setup_;
    NetRegistrations* table_;
    std::string fixedSchedule_ = std::string(Orchestration::DefaultSchedules::fixed);
};

// The client's own Peer's buffer of input T, made when it is not there yet (between two Runs, or from the product's
// code with the World); nullptr before the client's Peer exists.
template <class T>
[[nodiscard]] PeerInput<T>* LocalInput(Kernel::World& world) {
    const NetWorldLink* link = world.Resource<NetWorldLink>();
    if (link == nullptr || link->clientPeer == 0 || !world.Alive(link->clientPeer)) return nullptr;
    if (world.Get<PeerInput<T>>(link->clientPeer) == nullptr) world.Insert(link->clientPeer, PeerInput<T>{});
    return world.GetMut<PeerInput<T>>(link->clientPeer);
}

// The clock sync of a client World (D-9; 3b). Its constants follow lightyear's SyncConfig defaults
// (crates/core/sync/src/timeline/sync.rs:210-220) and its objective lightyear's input timeline
// (crates/core/sync/src/timeline/input.rs:628-629); the remote estimate is lightyear's RemoteTimeline
// (crates/core/sync/src/timeline/remote.rs:109-221): an offset between the Match's ticks and the local clock,
// smoothed by an EMA whose weight goes from 0.10 (jitter <= 1 ms) down to 0.02 (jitter >= 10 ms):
//   raw     = (Match tick of a newer packet + RTT/2 / step) - its arrival time / step
//   remote  = now / step + offset (offset: raw the first time, then offset + alpha x (raw - offset))
//   target  = remote + (RTT/2 + 4 x jitter) / step + 1 (jitter margin) + 1 + 1 (error margin)  [ticks]
//   error   = target - (Tick + overstep / step)
//   |error| > 10: JumpFixedSteps(round(error)) (also the first sync after connecting);
//   |error| > 1 three times in a row with one sign: speed 1.05 (behind) or 1 / 1.05 (ahead);
//   |error| <= 1: speed 1.
// Nothing is estimated before the connection has handshakeSamples RTT samples (lightyear's handshake_pings,
// sync.rs:85). A frame whose time no fixed step took (WorldTime::FixedStepSkipped: the World generating, or its own
// fixed-step condition) leaves the sync (synced false, Tick not moved); the first frame that steps again jumps to
// the target, as the first sync does. This is GYO's own: lightyear stops its clock while connected only when the
// sync itself asks for it (PredictionWindowWait, sync.rs:375-401, keeping synced); a World held from outside, which
// loses its lead, it does not handle. It reads FixedTime after the fixed-step stage (Main/Last follows
// Main/FixedMainLoop in the default skeleton). A paused World's frame hands no time and counts as stepped.
struct ClockSyncSettings final {
    // The RTT samples the connection has before the first estimate.
    std::uint8_t handshakeSamples = 3;
    double snapTicks = 10.0;
    double deadbandTicks = 1.0;
    std::uint8_t consecutive = 3;
    double speedup = 1.05;
    double jitterMultiple = 4.0;
    // jitter margin (1 tick) + the input's own tick (1) + the error margin (1 tick).
    double marginTicks = 3.0;
    // The EMA weights of the remote estimate and the jitter (ms) they go between.
    double maxAlpha = 0.10;
    double minAlpha = 0.02;
    double lowJitterMs = 1.0;
    double highJitterMs = 10.0;
};
struct ClockSync final {
    static constexpr bool kInSummary = false;
    ClockSyncSettings settings;
    bool synced = false;
    std::uint8_t consecutive = 0;
    bool previousBehind = true;
    double lastError = 0.0;
    double lastTarget = 0.0;
    // The remote estimate at the last SyncClock: the Match's tick now (fractional), and the smoothed RTT and the
    // jitter in ticks. A product times what it shows of the Match with them: the newest state it can have is about
    // remoteTick - rttTicks / 2 (an interpolation timeline; lightyear's InterpolationTimeline follows
    // RemoteTimeline::current_estimate(), crates/replication/interpolation/src/timeline.rs:189-215, and does not take
    // the RTT off). Updated once the handshake is done, also while the World does not step; synced says whether Tick
    // follows them. The last values stay after a disconnect.
    double remoteTick = 0.0;
    double rttTicks = 0.0;
    double jitterTicks = 0.0;
    double scale = 1.0;
    std::uint64_t jumps = 0;
    std::int64_t lastJump = 0;
    std::uint64_t speedChanges = 0;
    // The remote estimate: the smoothed offset (ticks), and the last packet it took.
    bool haveOffset = false;
    double offset = 0.0;
    std::uint32_t lastStampTick = 0;
    NetTime lastStampAt{0};
};

namespace Detail {
// The Systems NetModule registers for replication and inputs.
SystemResult SyncClock(Kernel::ExclusiveWorld<Kernel::Writes<WorldTime::Tick, WorldTime::FixedTime, WorldTime::TimeSyncScale>> world);
SystemResult ReceiveInputs(ReplicaWorld world);
SystemResult SendInputs(ReplicaWorld world);
SystemResult ReplicateOut(ReplicaWorld world);
SystemResult ApplyReplication(ReplicaWorld world);
// K3: writes the values that wait for their entity (waitingDirect, waitingRelationships) once the rollback has decided
// at a confirmed point that has it.
SystemResult WriteWaiting(ReplicaWorld world);
SystemResult NotifyReplica(Kernel::ResMut<NetReplicaState> state, Kernel::MessageWriter<ServerWorldReplaced> replaced,
                           Kernel::MessageWriter<ServerWorldRefused> refused);
// Client, Main/Last: the server World the author asked for with JoinServerWorld (NetJoin::Manual), asked for at the
// next frame.
SystemResult TakeJoin(Kernel::MessageReader<JoinServerWorld> join, Kernel::ResMut<NetReplicaState> state);
// Client, Main/Last after TakeJoin, before SendNet: a manual client World sends the resync for the server World it
// asked for in this same frame, not a frame later in ApplyReplication (Unity sends once NetworkStreamInGame is added;
// bevy_replicon's author Systems run before its send).
SystemResult SendJoin(ReplicaWorld world);
// Server: tells a connection of the server World that met it (its Peer was made; revision 2, 2.2). False: the
// connection did not take it (queue full), to be told again.
[[nodiscard]] bool TellServerWorld(Connection& connection, std::uint32_t generation);
} // namespace Detail

template <class M>
void ConnectionMessageEntry<M>::Install(Orchestration::WorldSetup& setup, const NetRole role) const {
    Kernel::Registrar& r = setup.Registrar();
    r.Message<M>({.name = name});
    r.Message<FromServerWorld<M>>({.name = "FromServerWorld:" + name});
    if (role == NetRole::Server) {
        r.AddSystem<&Detail::SendConnectionMessages<M>>(
            Detail::MountedAt("SendConnectionMessages:" + name, Orchestration::DefaultSchedules::postUpdate));
    } else {
        r.AddSystem<&Detail::DeliverConnectionMessages<M>>(
            Detail::MountedAt("DeliverConnectionMessages:" + name, Orchestration::DefaultSchedules::preUpdate));
        Detail::MarkOneEnd(setup, "DeliverConnectionMessages:" + name, "the net Module writes the server's messages at the client");
    }
}

} // namespace GYO::Engine::Net
