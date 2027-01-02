#include "engine/net/Replication.hpp"

#include <algorithm>
#include <any>
#include <limits>
#include <bit>
#include <cmath>
#include <map>
#include <span>
#include <vector>
#include <string>
#include <utility>

#include "engine/authority/AuthorityStrategy.hpp"
#include "engine/authority/Registrations.hpp"
#include "engine/base/Fnv1a.hpp"
#include "engine/entity_ids/RangeAllotter.hpp"
#include "engine/net/NetModule.hpp"
#include "engine/rollback/Inbox.hpp"
#include "engine/world_time/FixedStep.hpp"
#include "engine/world_time/TimeTypes.hpp"

#include "ServerReady.hpp"

namespace GYO::Engine::Net {

std::uint64_t NetRegistry::Hash() const {
    // /3: the value parts carry the replicated Resources (Q8 (b)).
    std::string text = "gyo.net.registrations/3;";
    for (const auto& entry : components) {
        // A Diffable type (net-sync-diff-eb declaration 3.3): the shapes of T and T::Diff and T's kNetVersion in place
        // of the codec's version; a registry without one hashes as before.
        text += "c:" + entry->name + ":" + (entry->diff ? entry->diff->hashText : std::to_string(entry->version));
        if (entry->source) {
            // A relationship's source: its declaration (net-relationship declaration 6.5, Q-B (A)); how the server
            // sends it (follow, withhold) is not what the client reads, so it is not taken.
            const Kernel::RelationshipKind& kind = entry->source->kind;
            text += std::string(":rel=") + kind.target + "," +
                    (kind.onTargetDespawn == Kernel::OnTargetDespawn::Despawn ? "despawn" : "detach") + "," +
                    (kind.sources == Kernel::SourcesPerTarget::One ? "one" : "many");
        }
        text += ";";
    }
    for (const auto& entry : resources) text += "r:" + entry->name + ":" + std::to_string(entry->version) + ";";
    // A message's channel (by name; net channels declaration 4.6), and a server message of the connection: both
    // change what the other end reads.
    for (const auto& entry : messages) {
        text += "m:" + entry->name + ":" + std::to_string(entry->version) + ":ch=" + entry->channel + ";";
    }
    // The client's messages (save-loadout declaration 5.2): their own prefix, so a server and a client message of one
    // name are told apart, and a registry without them hashes as before.
    for (const auto& entry : clientMessages) text += "cm:" + entry->name + ":" + std::to_string(entry->version) + ":ch=" + entry->channel + ";";
    for (const auto& entry : inputs) {
        text += "i:" + entry->name + ":" + std::to_string(entry->version) + ":" + std::to_string(entry->redundancy) + ";";
    }
    return Base::Fnv1a64(text);
}

namespace Detail {
void MarkOneEnd(Orchestration::WorldSetup& setup, const std::string& system, const std::string& reason) {
    const auto* authority = setup.Options<Authority::AuthorityOptions>();
    if (authority == nullptr || authority->strategy == nullptr) return; // K1: the authority Module is not touched
    if (setup.Buffer().Find<Authority::AuthorityRegistrations>() == nullptr) return;
    Authority::AuthorityEntry(setup).OneEndOnly(system, reason);
}
} // namespace Detail

NetEntry::NetEntry(Orchestration::WorldSetup& setup) : setup_(&setup), table_(setup.Buffer().Find<NetRegistrations>()) {
    GYO_ASSERT(table_ != nullptr && "NetEntry: the net Module is not built into this World");
}

namespace Detail {

bool IsServer(Kernel::Res<NetWorldRole> role) { return role->role == NetRole::Server; }
bool IsClient(Kernel::Res<NetWorldRole> role) { return role->role == NetRole::Client; }

namespace {

// The kinds of replication's messages: the first byte of each. Each goes on one channel (NT-12 (1)): Structure on
// kStructureChannel, Values on kValuesChannel, Confirm, Resync and DiffReset on kConfirmChannel (in the order the
// client wrote them, NT-12 (6)), Inputs on kInputsChannel, ServerMessage and ClientMessage on the product channel their
// registration names. DiffReset (a client asks for Diffable values whole: net-sync-diff declaration 4.6, 4.7) is sent
// only between two ends that both register a Diffable component (the same protocol hash). After the kind: the server
// World's generation and the client's resync epoch (u32 each).
enum class Kind : std::uint8_t {
    Structure = 1,
    Confirm = 2,
    ServerMessage = 3,
    Resync = 4,
    Values = 5,
    Inputs = 6,
    ClientMessage = 7,
    DiffReset = 8,
    // Revision 2: the server World a connection meets (2.2, the structure channel, no payload), the refusal of a
    // resync (2.7, the confirmations' channel: reason and detail), a connection-scoped server message (2.3, its
    // product channel: wire, length, bytes).
    ServerWorld = 9,
    ResyncRefused = 10,
    ConnectionMessage = 11,
};
// The operations of a structure update, one per entity, its result at the update's tick against what the client was
// sent before (net-relationship declaration 6.4, 6.11): Change (components added or taken off), Spawn, Despawn, for a
// Placed entity (interact-door declaration 4.3) Attach (the whole set written on the client's own entity) and Hide
// (its Peer no longer sees it; the HiddenRule follows), and Replace (the client's Placed copy despawned and an ordinary
// entity spawned under its id, with its whole set). Any other value is Malformed.
enum class StructureOp : std::uint8_t { Change = 0, Spawn = 1, Despawn = 2, Attach = 3, Hide = 4, Replace = 5 };

// A value part's payload budget: one part fits one packet without fragments at the default mtu (1170 bytes).
constexpr std::size_t kValuePartBudget = 1100;
// Value parts kept unconfirmed per Peer, by tick: older ones are forgotten (their entities are sent again).
constexpr std::uint32_t kPendingTicks = 256;

void Head(NetWriter& writer, const Kind kind, const std::uint32_t generation, const std::uint32_t epoch) {
    writer.Value(static_cast<std::uint8_t>(kind));
    writer.Value(generation);
    writer.Value(epoch);
}

// A text on the wire: its length (u16, at most 512 bytes kept) and its bytes.
void Text(NetWriter& writer, const std::string& text) {
    const std::string kept = text.substr(0, 512);
    writer.Value(static_cast<std::uint16_t>(kept.size()));
    writer.Bytes(std::as_bytes(std::span(kept.data(), kept.size())));
}
bool ReadText(NetReader& reader, std::string& text) {
    std::uint16_t length = 0;
    std::span<const std::byte> bytes;
    if (!reader.Value(length) || !reader.Bytes(length, bytes)) return false;
    text.assign(reinterpret_cast<const char*>(bytes.data()), bytes.size());
    return true;
}

// The World's facts (revision 2, 2.7): its registrations, its fixed step, its allotter range (the one the author gave,
// else entity_ids' RangeAllotter) and its consistency fingerprint, read when they are compared.
WorldFacts WorldFactsOf(ReplicaWorld& world, const NetRegistry& registry, const std::optional<IdRange>& givenRange,
                        const std::optional<std::string>& fingerprint) {
    WorldFacts facts;
    facts.registrationHash = registry.Hash();
    facts.stepNanoseconds =
        world.Read<WorldTime::FixedTime>([](const WorldTime::FixedTime& fixed) { return fixed.accumulator.Step(); })->value_or(0);
    // RangeAllotter need not be registered when the author gives the range (NetWorldOptions::idRange).
    facts.idRange = givenRange ? *givenRange
                                 : world.Read<EntityIds::RangeAllotter>([](const EntityIds::RangeAllotter& allotter) {
                                       return IdRange{allotter.first, allotter.last};
                                   })->value_or(IdRange{});
    facts.fingerprint = fingerprint;
    return facts;
}
void WriteWorldFacts(NetWriter& writer, const WorldFacts& facts) {
    writer.Value(facts.registrationHash);
    writer.Value(facts.stepNanoseconds);
    writer.Value(facts.idRange.first);
    writer.Value(facts.idRange.last);
    writer.Value(facts.fingerprint.has_value());
    Text(writer, facts.fingerprint.value_or(std::string{}));
}
bool ReadWorldFacts(NetReader& reader, WorldFacts& facts) {
    bool hasFingerprint = false;
    std::string fingerprint;
    if (!reader.Value(facts.registrationHash) || !reader.Value(facts.stepNanoseconds) || !reader.Value(facts.idRange.first) ||
        !reader.Value(facts.idRange.last) || !reader.Value(hasFingerprint) || !ReadText(reader, fingerprint)) {
        return false;
    }
    if (hasFingerprint) facts.fingerprint = std::move(fingerprint);
    return true;
}

// The replicated components of the World this frame (taken once, read for every Peer): the entities by id, each with
// its mask and the change stamp of each of its components, in contiguous arrays. A component's value is encoded the
// first time a Peer needs it and the bytes are shared by every Peer of the frame (the World does not change while
// ReplicateOut runs), so what goes on the wire is what encoding it for each Peer would give.
struct Snapshot {
    struct Entity {
        Kernel::EntityId id = 0;
        std::uint64_t mask = 0;
        // The index of its first slot: one slot per component it has, in wire order.
        std::uint32_t first = 0;
    };
    enum class Encoding : std::uint8_t { NotYet, Absent, Done };
    std::vector<Entity> entities;
    // The relationship sources of the entities: (entity, wire, target), by entity then wire.
    struct Link {
        Kernel::EntityId entity = 0;
        std::uint16_t wire = 0;
        Kernel::EntityId target = 0;
    };
    std::vector<Link> links;
    std::vector<Kernel::ChangeStamp> stamps;
    std::vector<Encoding> encoding;
    std::vector<std::uint32_t> offsets;
    std::vector<std::uint32_t> lengths;
    std::vector<std::byte> bytes;

    [[nodiscard]] const Entity* Find(const Kernel::EntityId id) const {
        const auto it = std::lower_bound(entities.begin(), entities.end(), id,
                                         [](const Entity& entity, const Kernel::EntityId key) { return entity.id < key; });
        return it != entities.end() && it->id == id ? &*it : nullptr;
    }
    [[nodiscard]] std::size_t IndexOf(const Entity& entity) const { return static_cast<std::size_t>(&entity - entities.data()); }
    [[nodiscard]] std::span<const Link> LinksOf(const Kernel::EntityId id) const {
        const auto first = std::lower_bound(links.begin(), links.end(), id, [](const Link& link, const Kernel::EntityId key) { return link.entity < key; });
        auto last = first;
        while (last != links.end() && last->entity == id) ++last;
        return {links.data() + (first - links.begin()), static_cast<std::size_t>(last - first)};
    }
    [[nodiscard]] static std::uint32_t Slot(const Entity& entity, const std::uint16_t wire) {
        const std::uint64_t below = wire == 0 ? 0 : (entity.mask & (~std::uint64_t{0} >> (64 - wire)));
        return entity.first + static_cast<std::uint32_t>(std::popcount(below));
    }
    // The encoded value of one component of one entity; false when the entity does not have it (nothing is sent).
    bool Encode(ReplicaWorld& world, const ComponentEntry& entry, const Entity& entity) {
        if (((entity.mask >> entry.wire) & 1u) == 0) return false;
        const std::uint32_t slot = Slot(entity, entry.wire);
        if (encoding[slot] == Encoding::NotYet) {
            const std::size_t start = bytes.size();
            NetWriter writer(bytes);
            if (entry.encode(world, entity.id, writer)) {
                encoding[slot] = Encoding::Done;
                offsets[slot] = static_cast<std::uint32_t>(start);
                lengths[slot] = static_cast<std::uint32_t>(bytes.size() - start);
            } else {
                encoding[slot] = Encoding::Absent;
                bytes.resize(start);
            }
        }
        return encoding[slot] == Encoding::Done;
    }
};

Snapshot Take(ReplicaWorld& world, const NetRegistry& registry) {
    struct Visited {
        Kernel::EntityId id;
        std::uint16_t wire;
        Kernel::ChangeStamp stamp;
    };
    std::vector<Visited> visited;
    for (const auto& entry : registry.components) {
        entry->visit(world, [&](const Kernel::EntityId id, const Kernel::ChangeStamp stamp) {
            visited.push_back(Visited{id, entry->wire, stamp});
        });
    }
    std::sort(visited.begin(), visited.end(),
              [](const Visited& a, const Visited& b) { return a.id != b.id ? a.id < b.id : a.wire < b.wire; });
    Snapshot snapshot;
    snapshot.stamps.reserve(visited.size());
    for (const Visited& one : visited) {
        if (snapshot.entities.empty() || snapshot.entities.back().id != one.id) {
            snapshot.entities.push_back(Snapshot::Entity{one.id, 0, static_cast<std::uint32_t>(snapshot.stamps.size())});
        }
        snapshot.entities.back().mask |= std::uint64_t{1} << one.wire;
        snapshot.stamps.push_back(one.stamp);
    }
    for (const auto& entry : registry.components) {
        if (!entry->source) continue;
        entry->source->visitTargets(world, [&](const Kernel::EntityId id, const Kernel::EntityId target) {
            snapshot.links.push_back(Snapshot::Link{id, entry->wire, target});
        });
    }
    std::sort(snapshot.links.begin(), snapshot.links.end(),
              [](const Snapshot::Link& a, const Snapshot::Link& b) { return a.entity != b.entity ? a.entity < b.entity : a.wire < b.wire; });
    snapshot.encoding.assign(snapshot.stamps.size(), Snapshot::Encoding::NotYet);
    snapshot.offsets.assign(snapshot.stamps.size(), 0);
    snapshot.lengths.assign(snapshot.stamps.size(), 0);
    return snapshot;
}

// How one Diffable component of one entity goes to one Peer in a value part (net-sync-diff declaration 4.4).
struct DiffChoice {
    DiffSent sent;
    // Operations: the newest `operations` of the history; else the whole value, for reason.
    bool whole = true;
    DiffWhole reason = DiffWhole::NoCursor;
    std::uint32_t operations = 0;
};

// The cursor of wire in a ledger entity; nullptr when it has none.
DiffCursor* CursorOf(std::vector<DiffCursor>& cursors, const std::uint16_t wire) {
    for (DiffCursor& cursor : cursors) {
        if (cursor.wire == wire) return &cursor;
    }
    return nullptr;
}

// The cursors of an entity sent whole (with the structure): each Diffable component of mask at its index now.
std::vector<DiffCursor> CursorsOf(ReplicaWorld& world, const NetRegistry& registry, const Kernel::EntityId entity, const std::uint64_t mask) {
    std::vector<DiffCursor> cursors;
    for (const auto& entry : registry.components) {
        if (!entry->diff || ((mask >> entry->wire) & 1u) == 0) continue;
        if (const auto state = entry->diff->state(world, entity)) cursors.push_back(DiffCursor{entry->wire, state->index});
    }
    return cursors;
}

// One entity's components of mask as (wire u16, length u32, bytes) after a count u8. A Diffable component goes whole
// (the frame's bytes, shared by every Peer) unless choices sends it to this Peer as its newest operations.
void Components(ReplicaWorld& world, const NetRegistry& registry, Snapshot& snapshot, const Snapshot::Entity& entity, const std::uint64_t mask,
                NetWriter& writer, std::span<const DiffChoice> choices = {}, std::vector<std::byte>* scratch = nullptr) {
    std::uint8_t count = 0;
    for (const auto& entry : registry.components) {
        if (((mask >> entry->wire) & 1u) == 0) continue;
        if (snapshot.Encode(world, *entry, entity)) ++count;
    }
    writer.Value(count);
    for (const auto& entry : registry.components) {
        if (((mask >> entry->wire) & 1u) == 0 || ((entity.mask >> entry->wire) & 1u) == 0) continue;
        const std::uint32_t slot = Snapshot::Slot(entity, entry->wire);
        if (snapshot.encoding[slot] != Snapshot::Encoding::Done) continue;
        const auto choice = std::find_if(choices.begin(), choices.end(), [&](const DiffChoice& c) { return c.sent.wire == entry->wire; });
        writer.Value(entry->wire);
        if (choice != choices.end() && !choice->whole) {
            scratch->clear();
            NetWriter operations(*scratch);
            operations.Value(static_cast<std::uint8_t>(DiffForm::Operations));
            operations.Value(choice->sent.index);
            operations.Value(static_cast<std::uint16_t>(choice->operations));
            entry->diff->encodeNewest(world, entity.id, choice->operations, operations);
            writer.Value(static_cast<std::uint32_t>(scratch->size()));
            writer.Bytes(*scratch);
            continue;
        }
        writer.Value(snapshot.lengths[slot]);
        writer.Bytes(std::span<const std::byte>(snapshot.bytes.data() + snapshot.offsets[slot], snapshot.lengths[slot]));
    }
}

void DropAt(PeerLedger& ledger, const ReplicaDrop reason) { ++ledger.drops[static_cast<std::size_t>(reason)]; }

// The structure update a message needs, on the wire: 0 when none was sent yet, else its tick + 1 (S1: tick 0 is a
// structure tick like any other).
std::uint32_t StructureOnWire(const std::optional<std::uint32_t> tick) { return tick ? *tick + 1 : 0; }
std::optional<std::uint32_t> StructureFromWire(const std::uint32_t value) {
    if (value == 0) return std::nullopt;
    return value - 1;
}
// Whether the structure a message needs is applied.
bool StructureApplied(const std::optional<std::uint32_t> needed, const std::optional<std::uint32_t> applied) {
    return !needed || (applied && *needed <= *applied);
}

// One Peer's share of this frame's server messages (Q3 = A): into sending, in the order written, those whose
// connections had it ready for the client World it is ready for now (epoch); the others for it are counted withheld,
// not kept for later. Each one held for the connection leaves the session's count of what the World holds (2.6).
std::uint64_t ShareOf(const std::vector<OutgoingServerMessage>& outgoing, const Kernel::EntityId peer,
                      const std::uint32_t connectionId, const std::optional<std::uint32_t> readyEpoch, NetService& service,
                      std::vector<std::size_t>& sending) {
    sending.clear();
    std::uint64_t withheld = 0;
    for (std::size_t i = 0; i < outgoing.size(); ++i) {
        const OutgoingServerMessage& message = outgoing[i];
        if (message.recipient && *message.recipient != peer) continue;
        const auto held = std::lower_bound(message.readyConnections.begin(), message.readyConnections.end(), connectionId,
                                           [](const ReadyConnection& ready, const std::uint32_t id) { return ready.connectionId < id; });
        const bool wasReady = held != message.readyConnections.end() && held->connectionId == connectionId;
        if (wasReady) service.ReleaseServerMessage(connectionId);
        if (wasReady && readyEpoch == held->epoch) {
            sending.push_back(i);
        } else {
            ++withheld;
        }
    }
    return withheld;
}

// The client's messages on the confirmations' channel: confirmations, resyncs and requests for whole values, read by the
// server before it sends, in the order the client wrote them (NT-12 (6)). What cannot be read, is of another kind,
// generation or epoch is dropped and counted on the Peer (D-12).
void ReadClient(PeerLedger& ledger, Connection& connection, const std::uint32_t serverGeneration, ServerHost& server,
                const std::uint32_t connectionId, const WorldFacts& serverFacts, NetService& service) {
    if (!ledger.refusalUnsent.empty() && connection.Send(kConfirmChannel, ledger.refusalUnsent)) ledger.refusalUnsent.clear();
    while (auto message = connection.Pop(kConfirmChannel)) {
        NetReader reader(*message);
        std::uint8_t kind = 0;
        std::uint32_t generation = 0, epoch = 0;
        if (!reader.Value(kind) || !reader.Value(generation) || !reader.Value(epoch)) {
            DropAt(ledger, ReplicaDrop::Malformed);
            continue;
        }
        if (kind == static_cast<std::uint8_t>(Kind::Resync)) {
            // A later resync of the client takes the place of a refusal still waiting to be sent.
            ledger.refusalUnsent.clear();
            // A client World asks for a server World. For one before this (it was told of it before this World was in
            // its place): recorded on the connection, not compared with this World's facts, nothing of this World sent
            // to it. Not a drop: the connection's latest ask.
            if (generation < serverGeneration) {
                server.SetResync(connectionId, generation, epoch, false);
                continue;
            }
            // For one not yet in its place (no server World told of it): dropped, counted. The connection asks for no
            // World, so the one it names, once in its place, takes nothing it has not compared (revision 2, 2.7).
            if (generation > serverGeneration) {
                DropAt(ledger, ReplicaDrop::StaleGeneration);
                server.SetResync(connectionId, 0, epoch, false);
                continue;
            }
            WorldFacts facts;
            if (!ReadWorldFacts(reader, facts)) {
                DropAt(ledger, ReplicaDrop::Malformed);
                continue;
            }
            // Its World's facts differ from this World's (revision 2, 2.7): the World is refused, not the connection;
            // the client World is told, and another one may ask on the same connection.
            if (const std::optional<Rejection> mismatch = CompareWorldFacts(facts, serverFacts)) {
                std::vector<std::byte> body;
                NetWriter writer(body);
                Head(writer, Kind::ResyncRefused, generation, epoch);
                writer.Value(static_cast<std::uint8_t>(mismatch->reason));
                Text(writer, mismatch->detail);
                if (!connection.Send(kConfirmChannel, body)) ledger.refusalUnsent = std::move(body);
                service.CountRefusal(connectionId);
                server.SetResync(connectionId, generation, epoch, true);
                continue;
            }
            // The client's World was replaced: everything is sent again, under the new epoch.
            ledger.entities.clear();
            ledger.hidden.clear();
            ledger.placedGoneSent = 0;
            ledger.pending.clear();
            ledger.resources.clear();
            ledger.lastStructureTick.reset();
            ledger.structureOwed = false; // everything is sent again
            // What waited is sent with the structure again: no accumulated priority carries over (M1 of PR-2's review).
            ledger.waiting.clear();
            ledger.waitedTicks.clear();
            ledger.spawnWaiting.clear();
            ledger.spawnWaitedTicks.clear();
            ledger.epoch = epoch;
            // The World generation gate: the server World the client World asked for, and its epoch (a later server
            // World's ledger starts with it, R2). From now on this World's messages go to it (ReplicateOut), and
            // ReceiveNet tells PeerReady.
            server.SetResync(connectionId, generation, epoch, false);
            continue;
        }
        if (kind != static_cast<std::uint8_t>(Kind::Confirm) && kind != static_cast<std::uint8_t>(Kind::DiffReset)) {
            DropAt(ledger, ReplicaDrop::Malformed);
            continue;
        }
        if (generation != serverGeneration) {
            DropAt(ledger, ReplicaDrop::StaleGeneration);
            continue;
        }
        if (epoch != ledger.epoch) {
            DropAt(ledger, ReplicaDrop::StaleEpoch);
            continue;
        }
        if (kind == static_cast<std::uint8_t>(Kind::DiffReset)) {
            // The client could not apply operations to its value (net-sync-diff declaration 4.7): it dropped its value,
            // so its cursor goes and that value goes again whole. The entity's confirmed point stays: confirmations of
            // parts sent before the request still arrive after it, and the request alone keeps the value a candidate.
            std::uint32_t count = 0;
            if (!reader.Value(count)) {
                DropAt(ledger, ReplicaDrop::Malformed);
                continue;
            }
            for (std::uint32_t i = 0; i < count; ++i) {
                Kernel::EntityId entity = 0;
                std::uint16_t wire = 0;
                if (!reader.Value(entity) || !reader.Value(wire) || wire >= 64) {
                    DropAt(ledger, ReplicaDrop::Malformed);
                    break;
                }
                ++ledger.diffResetsReceived;
                auto known = ledger.entities.find(entity);
                if (known == ledger.entities.end() || ((known->second.mask >> wire) & 1u) == 0) continue;
                std::erase_if(known->second.cursors, [wire](const DiffCursor& cursor) { return cursor.wire == wire; });
                known->second.askedWhole |= std::uint64_t{1} << wire;
            }
            continue;
        }
        std::uint32_t count = 0;
        if (!reader.Value(count)) {
            DropAt(ledger, ReplicaDrop::Malformed);
            continue;
        }
        for (std::uint32_t i = 0; i < count; ++i) {
            std::uint32_t tick = 0;
            std::uint16_t part = 0;
            if (!reader.Value(tick) || !reader.Value(part)) {
                DropAt(ledger, ReplicaDrop::Malformed);
                break;
            }
            ++ledger.confirmationsReceived;
            const auto pending = ledger.pending.find((std::uint64_t{tick} << 16) | part);
            if (pending == ledger.pending.end()) continue;
            for (const Kernel::EntityId entity : pending->second.entities) {
                auto known = ledger.entities.find(entity);
                if (known != ledger.entities.end()) {
                    known->second.confirmedStamp = std::max(known->second.confirmedStamp, pending->second.stamp);
                }
            }
            // The Diffable values the part carried (net-sync-diff declaration 4.5): the client has them, for a component
            // it still has.
            for (const DiffSent& sent : pending->second.diffs) {
                auto known = ledger.entities.find(sent.entity);
                if (known == ledger.entities.end() || ((known->second.mask >> sent.wire) & 1u) == 0) continue;
                if (DiffCursor* cursor = CursorOf(known->second.cursors, sent.wire)) {
                    cursor->index = std::max(cursor->index, sent.index);
                } else if (sent.whole) {
                    known->second.cursors.push_back(DiffCursor{sent.wire, sent.index});
                    known->second.askedWhole &= ~(std::uint64_t{1} << sent.wire);
                }
            }
            for (const std::uint16_t wire : pending->second.resources) {
                if (ledger.resources.size() <= wire) ledger.resources.resize(wire + std::size_t{1});
                auto& confirmed = ledger.resources[wire];
                confirmed = std::max(confirmed.value_or(0), pending->second.stamp);
            }
            ledger.pending.erase(pending);
        }
    }
}

// The Placed entities of the server's World this frame with their rule (WhenHidden, or Detach), ascending: read once a
// frame, as the snapshot is.
using PlacedRules = std::vector<std::pair<Kernel::EntityId, HiddenRule>>;
PlacedRules TakePlaced(ReplicaWorld& world) {
    PlacedRules placed;
    world.ReadColumn<Placed>([&](const Kernel::EntityId id, auto, auto, const Placed&) { placed.emplace_back(id, HiddenRule::Detach); });
    for (auto& [id, rule] : placed) {
        const auto given = world.Read<WhenHidden>(id, [](const WhenHidden& w) { return w.rule; });
        if (given && given->has_value()) rule = **given;
    }
    return placed;
}
std::optional<HiddenRule> RuleOf(const PlacedRules& placed, const Kernel::EntityId entity) {
    const auto at = std::lower_bound(placed.begin(), placed.end(), entity, [](const auto& p, const Kernel::EntityId id) { return p.first < id; });
    if (at == placed.end() || at->first != entity) return std::nullopt;
    return at->second;
}

// One entity's operation in a structure update that carries its components: the id, the op, the wires removed, then
// the components of mask with their values.
void WriteEntityOp(ReplicaWorld& world, const NetRegistry& registry, Snapshot& snapshot, const Snapshot::Entity& taken, const StructureOp op,
                   const std::uint64_t removed, const std::uint64_t mask, NetWriter& ops) {
    ops.Value(taken.id);
    ops.Value(static_cast<std::uint8_t>(op));
    ops.Value(static_cast<std::uint8_t>(std::popcount(removed)));
    for (std::uint16_t wire = 0; wire < 64; ++wire) {
        if ((removed >> wire) & 1u) ops.Value(wire);
    }
    Components(world, registry, snapshot, taken, mask, ops);
}

// One despawn in a structure update.
void WriteDespawn(NetWriter& ops, const Kernel::EntityId entity) {
    ops.Value(entity);
    ops.Value(static_cast<std::uint8_t>(StructureOp::Despawn));
    ops.Value(std::uint8_t{0});
    ops.Value(std::uint8_t{0});
}

// The relationship sources a registration follows (bit = wire id) and every relationship source's.
struct SourceMasks {
    std::uint64_t follow = 0;
    std::uint64_t all = 0;
};
SourceMasks SourcesOf(const NetRegistry& registry) {
    SourceMasks masks;
    for (const auto& entry : registry.components) {
        if (!entry->source) continue;
        masks.all |= std::uint64_t{1} << entry->wire;
        if (entry->source->follow) masks.follow |= std::uint64_t{1} << entry->wire;
    }
    return masks;
}

// The cycles of followed relationships this frame (net-relationship declaration 6.4; the kernel does not refuse
// them, a game rule may make one): the snapshot entities on one or following one, ascending, and each cycle by its
// smallest entity. Such an entity has its own visibility. The same for every Peer.
struct FollowCycles {
    std::vector<Kernel::EntityId> entities;
    std::vector<Kernel::EntityId> keys;
};
FollowCycles FindFollowCycles(const Snapshot& snapshot, const std::uint64_t follow) {
    FollowCycles cycles;
    if (follow == 0) return cycles;
    const std::size_t count = snapshot.entities.size();
    // Each entity's followed targets in the snapshot (an entity outside it follows nothing).
    std::vector<std::vector<std::size_t>> next(count);
    for (const Snapshot::Link& link : snapshot.links) {
        if (((follow >> link.wire) & 1u) == 0) continue;
        const Snapshot::Entity* from = snapshot.Find(link.entity);
        const Snapshot::Entity* to = snapshot.Find(link.target);
        if (from != nullptr && to != nullptr) next[snapshot.IndexOf(*from)].push_back(snapshot.IndexOf(*to));
    }
    // Tarjan's strongly connected components, iteratively (a long chain does not grow the call stack).
    constexpr std::size_t kNone = ~std::size_t{0};
    std::vector<std::size_t> index(count, kNone), low(count, 0), component(count, kNone);
    std::vector<bool> onStack(count, false);
    std::vector<std::size_t> stack;
    std::vector<std::pair<std::size_t, std::size_t>> walk;
    std::size_t counter = 0, components = 0;
    std::vector<bool> cyclic;
    for (std::size_t start = 0; start < count; ++start) {
        if (index[start] != kNone || next[start].empty()) continue;
        walk.emplace_back(start, 0);
        while (!walk.empty()) {
            auto& [node, edge] = walk.back();
            if (edge == 0 && index[node] == kNone) {
                index[node] = low[node] = counter++;
                stack.push_back(node);
                onStack[node] = true;
            }
            if (edge < next[node].size()) {
                const std::size_t to = next[node][edge++];
                if (index[to] == kNone) {
                    walk.emplace_back(to, 0);
                } else if (onStack[to]) {
                    low[node] = std::min(low[node], index[to]);
                }
                continue;
            }
            if (low[node] == index[node]) {
                std::size_t size = 0;
                Kernel::EntityId key = ~Kernel::EntityId{0};
                std::size_t member = kNone;
                do {
                    member = stack.back();
                    stack.pop_back();
                    onStack[member] = false;
                    component[member] = components;
                    key = std::min(key, snapshot.entities[member].id);
                    ++size;
                } while (member != node);
                cyclic.push_back(size > 1);
                if (size > 1) cycles.keys.push_back(key);
                ++components;
            }
            const std::size_t done = node;
            walk.pop_back();
            if (!walk.empty()) low[walk.back().first] = std::min(low[walk.back().first], low[done]);
        }
    }
    // An entity that follows one on a cycle has its own visibility too: marked until nothing changes.
    std::vector<bool> marked(count, false);
    for (std::size_t i = 0; i < count; ++i) marked[i] = component[i] != kNone && cyclic[component[i]];
    for (bool changed = true; changed;) {
        changed = false;
        for (std::size_t i = 0; i < count; ++i) {
            if (marked[i]) continue;
            for (const std::size_t to : next[i]) {
                if (!marked[to]) continue;
                marked[i] = true;
                changed = true;
                break;
            }
        }
    }
    for (std::size_t i = 0; i < count; ++i) {
        if (marked[i]) cycles.entities.push_back(snapshot.entities[i].id);
    }
    std::sort(cycles.keys.begin(), cycles.keys.end());
    return cycles;
}

// What one Peer is sent of the snapshot this tick (C-VIS1, C-VIS2; net-relationship declaration 6.4): an entity it
// does not see has no components for it, a private component only when its PeerVisibility shows it. An entity that
// follows its relationship targets is seen when every target it follows is seen and at that client, up to the roots,
// and the PeerVisibility does not hide it (Q-A1 (i): being shown does not make it seen; I4-net N1: being hidden keeps
// it away, and what follows it with it). A relationship's source whose target is not at that
// client is withheld (Q-A2 (a'')): the whole entity, or that component. A target is at the client when it is a live
// Placed entity, or seen with a replicated component other than a relationship's source left in what it is sent.
// The relationships may form cycles (the kernel does not refuse them), so the answer is the greatest fixed point:
// every entity starts as sent whole, and what a rule takes away is taken until nothing changes. It does not depend on
// the order the entities are looked at.
class PeerView {
public:
    // deferred (ascending): the new entities that wait for the spawn budget (I4-net N2), not seen this tick.
    PeerView(const NetRegistry& registry, const Snapshot& snapshot, const PlacedRules& placed, const SourceMasks& sources,
             const FollowCycles& cycles, const std::optional<PeerVisibility>& visibility, const std::uint64_t privateMask,
             const std::span<const Kernel::EntityId> deferred = {})
        : snapshot_(snapshot), placed_(placed), sources_(sources), visibility_(visibility) {
        const std::size_t count = snapshot.entities.size();
        visible_.assign(count, false);
        follows_.assign(count, false);
        followFailed_.assign(count, false);
        mask_.assign(count, 0);
        for (std::size_t i = 0; i < count; ++i) {
            const Snapshot::Entity& taken = snapshot.entities[i];
            // Following through what this Peer is sent: a private relationship it is not shown is not followed.
            const std::uint64_t filtered = Filtered(registry, taken, privateMask);
            follows_[i] = (filtered & sources.follow) != 0 &&
                          !std::binary_search(cycles.entities.begin(), cycles.entities.end(), taken.id);
            visible_[i] = follows_[i] ? !Hides(taken.id) : Sees(taken.id);
            if (std::binary_search(deferred.begin(), deferred.end(), taken.id)) visible_[i] = false;
            mask_[i] = visible_[i] ? filtered : 0;
        }
        for (bool changed = true; changed;) {
            changed = false;
            for (std::size_t i = 0; i < count; ++i) {
                if (mask_[i] == 0) continue;
                const Snapshot::Entity& taken = snapshot.entities[i];
                if ((taken.mask & sources.all) == 0) continue;
                std::uint64_t mask = mask_[i];
                for (const Snapshot::Link& link : snapshot.LinksOf(taken.id)) {
                    if (((mask >> link.wire) & 1u) == 0) continue;
                    const bool followed = follows_[i] && ((sources.follow >> link.wire) & 1u) != 0;
                    if (AtClient(link.target) && (!followed || Visible(link.target))) continue;
                    if (followed) {
                        followFailed_[i] = true;
                        mask = 0;
                        break;
                    }
                    if (registry.components[link.wire]->source->withholdEntity) {
                        mask = 0;
                        break;
                    }
                    mask &= ~(std::uint64_t{1} << link.wire);
                }
                if (mask == mask_[i]) continue;
                mask_[i] = mask;
                changed = true;
            }
        }
        // The withheld sources, from the result: whole entities and components alone.
        for (std::size_t i = 0; i < count; ++i) {
            const Snapshot::Entity& taken = snapshot.entities[i];
            if (!visible_[i] || followFailed_[i]) continue;
            const std::uint64_t filtered = Filtered(registry, taken, privateMask);
            if (filtered == 0 || (filtered & sources.all) == 0) continue;
            if (mask_[i] == 0) {
                withheldEntities.push_back(taken.id);
                continue;
            }
            for (const Snapshot::Link& link : snapshot.LinksOf(taken.id)) {
                if (((filtered >> link.wire) & 1u) != 0 && ((mask_[i] >> link.wire) & 1u) == 0) withheldComponents.emplace_back(taken.id, link.wire);
            }
        }
    }

    // Whether this Peer sees the entity (its effective visibility).
    [[nodiscard]] bool Visible(const Kernel::EntityId id) const {
        const Snapshot::Entity* taken = snapshot_.Find(id);
        if (taken == nullptr) return Sees(id);
        const std::size_t at = snapshot_.IndexOf(*taken);
        return visible_[at] && !followFailed_[at];
    }
    // The components this Peer is sent of the entity (bit = wire id).
    [[nodiscard]] std::uint64_t Mask(const Snapshot::Entity& taken) const { return mask_[snapshot_.IndexOf(taken)]; }
    // This tick's withheld sources, ascending.
    std::vector<Kernel::EntityId> withheldEntities;
    std::vector<std::pair<Kernel::EntityId, std::uint16_t>> withheldComponents;

private:
    [[nodiscard]] bool Sees(const Kernel::EntityId id) const { return !visibility_ || visibility_->Sees(id); }
    [[nodiscard]] bool Hides(const Kernel::EntityId id) const { return visibility_ && visibility_->Hides(id); }
    // Whether the target is at this Peer's client.
    [[nodiscard]] bool AtClient(const Kernel::EntityId target) const {
        if (RuleOf(placed_, target)) return true;
        const Snapshot::Entity* taken = snapshot_.Find(target);
        return taken != nullptr && (mask_[snapshot_.IndexOf(*taken)] & ~sources_.all) != 0;
    }
    // The entity's components less the private ones this Peer is not shown.
    [[nodiscard]] std::uint64_t Filtered(const NetRegistry& registry, const Snapshot::Entity& taken, const std::uint64_t privateMask) const {
        std::uint64_t mask = taken.mask;
        const std::uint64_t hidden = mask & privateMask;
        if (hidden == 0) return mask;
        for (const auto& entry : registry.components) {
            if (((hidden >> entry->wire) & 1u) == 0) continue;
            if (!visibility_ || !visibility_->SeesPrivate(taken.id, entry->key)) mask &= ~(std::uint64_t{1} << entry->wire);
        }
        return mask;
    }

    const Snapshot& snapshot_;
    const PlacedRules& placed_;
    const SourceMasks& sources_;
    const std::optional<PeerVisibility>& visibility_;
    std::vector<bool> visible_;
    std::vector<bool> follows_;
    std::vector<bool> followFailed_;
    std::vector<std::uint64_t> mask_;
};

// The ids of `now` not in `before` (both ascending).
template <class T>
std::size_t NewIn(const std::vector<T>& before, const std::vector<T>& now) {
    std::size_t count = 0;
    for (const T& one : now) count += std::binary_search(before.begin(), before.end(), one) ? 0 : 1;
    return count;
}

// The spawn budget (I4-net N2, i4-net declaration 5): which of the entities this Peer would be spawned this tick
// (seen, not at its client, not Placed, not a replace) wait for a later tick, and the accumulated priority the ledger
// keeps for them. Taken by the caller only once the structure update is sent.
struct SpawnSelection {
    std::vector<Kernel::EntityId> deferred;  // ascending
    FlatMap<Kernel::EntityId, std::uint64_t> waiting;
    FlatMap<Kernel::EntityId, std::uint32_t> waitedTicks;
    std::uint32_t longestWait = 0;
};

// Under the budget none waits. Over it the highest accumulated priority goes first (the value budget's way: score =
// what it waited + NetPriority::weight, ties by id; the first chosen always goes), each taken with the new entities its
// relationships point at, so a target is never left behind its source (P3). A new entity that something already at
// the client (in the ledger, Placed, or replacing a Placed copy) follows or withholds itself for goes whatever the
// budget (Q3 A: else that one would be removed and spawned again), with what it points at in turn.
SpawnSelection SelectSpawns(ReplicaWorld& world, const NetRegistry& registry, Snapshot& snapshot, const SourceMasks& sources, const PeerView& view,
                            const PlacedRules& placed, std::span<const Kernel::EntityId> placedGoneUnsent, const PeerLedger& ledger,
                            const std::uint32_t budget) {
    struct Spawn {
        const Snapshot::Entity* taken;
        std::size_t size;
        std::uint64_t score;
        bool chosen;
    };
    std::vector<Spawn> spawns;   // by id (the snapshot's order)
    std::vector<const Snapshot::Entity*> atClient;  // seen and already at the client: the roots of the exception
    std::vector<std::byte> op;
    std::size_t total = 0;
    for (const Snapshot::Entity& taken : snapshot.entities) {
        const std::uint64_t mask = view.Mask(taken);
        if (mask == 0) continue;
        // In the ledger, Placed (attached to the client's copy), or replacing a Placed copy the client still has.
        if (ledger.entities.find(taken.id) != ledger.entities.end() || RuleOf(placed, taken.id) ||
            std::binary_search(ledger.hidden.begin(), ledger.hidden.end(), taken.id) ||
            std::find(placedGoneUnsent.begin(), placedGoneUnsent.end(), taken.id) != placedGoneUnsent.end()) {
            atClient.push_back(&taken);
            continue;
        }
        op.clear();
        NetWriter writer(op);
        WriteEntityOp(world, registry, snapshot, taken, StructureOp::Spawn, 0, mask, writer);
        spawns.push_back(Spawn{&taken, op.size(), 0, false});
        total += op.size();
    }
    SpawnSelection selection;
    if (total <= budget) return selection;
    const auto find = [&](const Kernel::EntityId id) -> Spawn* {
        const auto at = std::lower_bound(spawns.begin(), spawns.end(), id, [](const Spawn& one, const Kernel::EntityId key) { return one.taken->id < key; });
        return at != spawns.end() && at->taken->id == id ? &*at : nullptr;
    };
    // The links of an entity this Peer is sent, whose target is a new entity (filter: which wires count).
    const auto newTargets = [&](const Snapshot::Entity& taken, const std::uint64_t wires, const auto& each) {
        const std::uint64_t mask = view.Mask(taken) & wires;
        for (const Snapshot::Link& link : snapshot.LinksOf(taken.id)) {
            if (((mask >> link.wire) & 1u) == 0) continue;
            if (Spawn* target = find(link.target); target != nullptr && !target->chosen) each(*target);
        }
    };
    // One spawn and the new entities its relationships point at, up to the end (chosen; added to members).
    std::vector<Spawn*> stack, members;
    const auto group = [&](Spawn& from) {
        stack.assign(1, &from);
        while (!stack.empty()) {
            Spawn* one = stack.back();
            stack.pop_back();
            if (one->chosen) continue;
            one->chosen = true;
            members.push_back(one);
            newTargets(*one->taken, ~std::uint64_t{0}, [&](Spawn& target) { stack.push_back(&target); });
        }
    };
    // The exception: what the entities at the client follow, or are withheld whole for, among the new ones.
    std::uint64_t holding = sources.follow;
    for (const auto& entry : registry.components) {
        if (entry->source && entry->source->withholdEntity) holding |= std::uint64_t{1} << entry->wire;
    }
    for (const Snapshot::Entity* taken : atClient) newTargets(*taken, holding, [&](Spawn& target) { group(target); });
    std::size_t used = 0;
    for (const Spawn* member : members) used += member->size;
    for (Spawn& spawn : spawns) {
        std::uint32_t weight = NetPriority{}.weight;
        (void)world.Read<NetPriority>(spawn.taken->id, [&](const NetPriority& p) { weight = p.weight; });
        const auto waited = ledger.spawnWaiting.find(spawn.taken->id);
        spawn.score = (waited != ledger.spawnWaiting.end() ? waited->second : 0) + weight;
    }
    std::vector<Spawn*> order;
    for (Spawn& spawn : spawns) order.push_back(&spawn);
    std::stable_sort(order.begin(), order.end(), [](const Spawn* a, const Spawn* b) { return a->score > b->score; });
    bool first = true;
    for (Spawn* spawn : order) {
        if (spawn->chosen) continue;
        members.clear();
        group(*spawn);
        std::size_t size = 0;
        for (const Spawn* member : members) size += member->size;
        if (first || used + size <= budget) {
            first = false;
            used += size;
            continue;
        }
        for (Spawn* member : members) member->chosen = false;
    }
    for (const Spawn& spawn : spawns) {
        if (spawn.chosen) continue;
        const Kernel::EntityId id = spawn.taken->id;
        selection.deferred.push_back(id);
        selection.waiting[id] = spawn.score;
        const auto before = ledger.spawnWaitedTicks.find(id);
        const std::uint32_t ticks = (before != ledger.spawnWaitedTicks.end() ? before->second : 0) + 1;
        selection.waitedTicks[id] = ticks;
        selection.longestWait = std::max(selection.longestWait, ticks);
    }
    return selection;
}

} // namespace

SystemResult ReplicateOut(ReplicaWorld world) {
    NetService* service = nullptr;
    std::shared_ptr<const NetRegistry> registry;
    std::map<std::uint32_t, Kernel::EntityId> peers;
    std::uint32_t valueBudget = 0, spawnBudget = 0;
    std::uint32_t generation = 0;
    bool swappedIn = false;
    std::optional<IdRange> givenRange;
    std::optional<std::string> fingerprint;
    (void)world.Read<NetWorldLink>([&](const NetWorldLink& link) {
        service = link.service;
        registry = link.registry;
        peers = link.peers;
        valueBudget = link.valueBytesPerTick;
        spawnBudget = link.spawnBytesPerTick;
        generation = link.generation;
        swappedIn = link.swappedIn;
        givenRange = link.idRange;
        fingerprint = link.fingerprint;
    });
    ServerHost* server = service != nullptr ? service->Server() : nullptr;
    if (!swappedIn || server == nullptr || !registry) return {};
    const WorldFacts facts = WorldFactsOf(world, *registry, givenRange, fingerprint);
    // The private components' bits (C-VIS2).
    std::uint64_t privateMask = 0;
    for (const auto& entry : registry->components) {
        if (entry->privateComponent) privateMask |= std::uint64_t{1} << entry->wire;
    }
    const auto tick = static_cast<std::uint32_t>(
        world.Read<WorldTime::Tick>([](const WorldTime::Tick& t) { return t.value; })->value_or(0));
    // The server messages go out with a tick the World has not sent them with yet (B2, R1): in a frame without a
    // fixed step they stay in the outbox for the next tick, also when a Peer connects in that frame (it sends its own
    // structure and values now; the messages reach it with the others at the next tick).
    std::vector<OutgoingServerMessage> outgoing;
    bool newTick = false;
    (void)world.Modify<NetOutbox>([&](NetOutbox& box) {
        newTick = box.sentTick != tick;
        if (!newTick) return;
        outgoing = std::move(box.messages);
        box.messages.clear();
        box.sentTick = tick;
    });

    // The Diffable components' histories, before anything is encoded (net-sync-diff declaration 4.4).
    for (const auto& entry : registry->components) {
        if (entry->diff) entry->diff->check(world);
    }
    Snapshot snapshot = Take(world, *registry);
    // The Placed entities now, and those the server removed since it started (each Peer is sent their despawn once).
    const PlacedRules placedNow = TakePlaced(world);
    std::vector<Kernel::EntityId> placedGone;
    (void)world.Modify<NetPlacedRecord>([&](NetPlacedRecord& record) {
        for (const Kernel::EntityId was : record.live) {
            if (!RuleOf(placedNow, was)) record.gone.push_back(was);
        }
        record.live.clear();
        for (const auto& [id, rule] : placedNow) record.live.push_back(id);
        placedGone = record.gone;
    });
    const Kernel::ChangeStamp now = world.Stamp();
    const SourceMasks sources = SourcesOf(*registry);
    const FollowCycles cycles = FindFollowCycles(snapshot, sources.follow);
    // Buffers kept across the Peers of this frame (their capacity is reused, their content is not).
    std::vector<std::byte> structure, ops, current, one, body;
    std::vector<Kernel::EntityId> restructured, currentEntities, despawned, hiddenNow, goneHidden, replaced, lostPlaced;
    std::vector<LedgerEntity> restructuredAs;
    std::vector<std::vector<std::byte>> parts;
    std::vector<std::vector<Kernel::EntityId>> partEntities;
    // The Diffable values of the candidates (by candidate range), of the part being made, and of each part.
    std::vector<DiffChoice> candidateDiffs;
    std::vector<DiffSent> currentDiffs;
    std::vector<std::vector<DiffSent>> partDiffs;
    std::vector<std::byte> diffScratch;
    // The replicated Resources this frame (Q8 (b)): changed stamp and encoded value, shared by every Peer.
    struct TakenResource {
        std::optional<Kernel::ChangeStamp> stamp;
        bool sendable = false;
        std::vector<std::byte> bytes;
    };
    std::vector<TakenResource> resourcesNow(registry->resources.size());
    for (std::size_t r = 0; r < registry->resources.size(); ++r) {
        TakenResource& taken = resourcesNow[r];
        taken.stamp = registry->resources[r]->stamp(world);
        if (!taken.stamp) continue;
        NetWriter resourceWriter(taken.bytes);
        taken.sendable = registry->resources[r]->encode(world, resourceWriter);
    }
    std::vector<std::byte> resourceBytes;
    std::vector<std::uint16_t> firstPartResources;
    // Step 5: one Peer's entities with changed values (their bytes in candidateBytes) and the ones that wait.
    struct Candidate {
        Kernel::EntityId entity;
        std::size_t offset;
        std::size_t size;
        std::uint64_t score;
        bool sent;
        std::size_t firstDiff;
        std::size_t diffCount;
    };
    std::vector<Candidate> candidates;
    std::vector<std::byte> candidateBytes;
    std::vector<Kernel::EntityId> deferred;
    // One Peer's share of this frame's server messages (indexes into outgoing, in the order written).
    std::vector<std::size_t> sending;

    for (const auto& [connectionId, peerEntity] : peers) {
        Connection* connection = server->Find(connectionId);
        if (connection == nullptr) continue;
        bool hasLedger = false;
        PeerLedger ledger;
        (void)world.Modify<PeerLedger>(peerEntity, [&](PeerLedger& kept) {
            ledger = std::move(kept);
            hasLedger = true;
        });
        if (!hasLedger) continue;
        ReadClient(ledger, *connection, generation, *server, connectionId, facts, *service);
        // This frame's server messages for the Peer (PeerReady says from when they go).
        const bool ready = Detail::ReadyFor(*server, connectionId, generation);
        const std::optional<std::uint32_t> readyEpoch = ready ? std::optional<std::uint32_t>(server->EpochOf(connectionId)) : std::nullopt;
        ledger.serverMessagesWithheld += ShareOf(outgoing, peerEntity, connectionId, readyEpoch, *service, sending);
        if (!ready) {
            // The World generation gate: nothing of this World goes to a Peer whose client World has not asked for it
            // (yet, or asked for another one) or was refused.
            (void)world.Modify<PeerLedger>(peerEntity, [&](PeerLedger& kept) { kept = std::move(ledger); });
            continue;
        }
        // What this Peer sees (C-VIS1, C-VIS2): an entity it does not see has no components for it, and a private
        // component only when its PeerVisibility shows it.
        std::optional<PeerVisibility> visibility;
        (void)world.Read<PeerVisibility>(peerEntity, [&](const PeerVisibility& kept) { visibility = kept; });
        PeerView firstView(*registry, snapshot, placedNow, sources, cycles, visibility, privateMask);
        // Over the spawn budget (I4-net N2), the spawns that wait are not seen this tick: the view is taken again
        // without them, so what follows them or is withheld for them waits with them.
        std::optional<SpawnSelection> spawnSelection;
        std::optional<PeerView> budgetedView;
        if (spawnBudget > 0 && ledger.lastSentTick != tick) {
            const auto unsent = std::span<const Kernel::EntityId>(placedGone).subspan(std::min(ledger.placedGoneSent, placedGone.size()));
            spawnSelection = SelectSpawns(world, *registry, snapshot, sources, firstView, placedNow, unsent, ledger, spawnBudget);
            if (!spawnSelection->deferred.empty()) {
                budgetedView.emplace(*registry, snapshot, placedNow, sources, cycles, visibility, privateMask, spawnSelection->deferred);
            }
        }
        PeerView& view = budgetedView ? *budgetedView : firstView;
        // The spawn budget's waiting entities, once this tick's structure update is taken (or none was to be sent).
        const auto settleSpawns = [&] {
            if (!spawnSelection) return;
            ledger.spawnsDeferred += spawnSelection->deferred.size();
            ledger.longestSpawnWait = std::max(ledger.longestSpawnWait, spawnSelection->longestWait);
            ledger.spawnWaiting = std::move(spawnSelection->waiting);
            ledger.spawnWaitedTicks = std::move(spawnSelection->waitedTicks);
        };
        // A relationship's source changed since it last went reliably: its entity's structure goes again.
        const auto sourceChanged = [&](const Snapshot::Entity& taken, const std::uint64_t mask, const LedgerEntity& known) {
            if ((mask & sources.all) == 0) return false;
            for (const Snapshot::Link& link : snapshot.LinksOf(taken.id)) {
                if (((mask >> link.wire) & 1u) == 0) continue;
                if (snapshot.stamps[Snapshot::Slot(taken, link.wire)] > known.relationshipStamp) return true;
            }
            return false;
        };

        if (ledger.lastSentTick != tick) {
            // The structure update: what this client has against what the World has.
            structure.clear();
            NetWriter writer(structure);
            Head(writer, Kind::Structure, generation, ledger.epoch);
            writer.Value(tick);
            ops.clear();
            NetWriter opWriter(ops);
            std::uint32_t opCount = 0;
            // Ascending: the snapshot is walked by id. The ledger takes the changes only once the connection took the
            // update (S3: a refused reliable send does not move the ledger on; the update is made again next tick).
            restructured.clear();
            despawned.clear();
            restructuredAs.clear();
            hiddenNow.clear();
            goneHidden.clear();
            replaced.clear();
            // The Placed entities the server took off since this Peer was last sent the record (removed, or no longer
            // Placed): one still seen is replaced at the client (one result per entity: net-relationship 6.11).
            lostPlaced.assign(placedGone.begin() + static_cast<std::ptrdiff_t>(std::min(ledger.placedGoneSent, placedGone.size())),
                              placedGone.end());
            std::sort(lostPlaced.begin(), lostPlaced.end());
            const auto seenNow = [&](const Kernel::EntityId entity) {
                const Snapshot::Entity* taken = snapshot.Find(entity);
                return taken != nullptr && view.Mask(*taken) != 0;
            };
            for (auto it = ledger.entities.begin(); it != ledger.entities.end(); ++it) {
                const Snapshot::Entity* still = snapshot.Find(it->first);
                if (const std::optional<HiddenRule> rule = RuleOf(placedNow, it->first)) {
                    // A Placed entity (interact-door declaration 4.3): hidden when its Peer no longer sees it, by its
                    // WhenHidden rule; seen with nothing replicated left, its components are taken off and it stays.
                    if (!view.Visible(it->first)) {
                        opWriter.Value(it->first);
                        opWriter.Value(static_cast<std::uint8_t>(StructureOp::Hide));
                        opWriter.Value(std::uint8_t{0});
                        opWriter.Value(std::uint8_t{0});
                        opWriter.Value(static_cast<std::uint8_t>(*rule));
                        ++opCount;
                        hiddenNow.push_back(it->first);
                        continue;
                    }
                    if ((still != nullptr && view.Mask(*still) != 0) || it->second.mask == 0) continue;
                    opWriter.Value(it->first);
                    opWriter.Value(static_cast<std::uint8_t>(StructureOp::Change));
                    std::uint8_t removedCount = 0;
                    for (std::uint16_t wire = 0; wire < 64; ++wire) removedCount += ((it->second.mask >> wire) & 1u) ? 1 : 0;
                    opWriter.Value(removedCount);
                    for (std::uint16_t wire = 0; wire < 64; ++wire) {
                        if ((it->second.mask >> wire) & 1u) opWriter.Value(wire);
                    }
                    opWriter.Value(std::uint8_t{0});
                    ++opCount;
                    restructured.push_back(it->first);
                    restructuredAs.push_back(LedgerEntity{0, now, now});
                    continue;
                }
                // Gone from the World, or no longer seen by this Peer (only WhileVisible): removed at that client.
                if (still != nullptr && view.Mask(*still) != 0) continue;
                WriteDespawn(opWriter, it->first);
                ++opCount;
                despawned.push_back(it->first);
            }
            // A hidden Placed entity the server removed: its client still has it, so the despawn goes there too.
            for (const Kernel::EntityId entity : ledger.hidden) {
                if (RuleOf(placedNow, entity)) continue;
                if (seenNow(entity)) {
                    replaced.push_back(entity);
                    continue;
                }
                WriteDespawn(opWriter, entity);
                ++opCount;
                goneHidden.push_back(entity);
            }
            // A Placed entity the server removed before this Peer was ever sent it: the client put it in itself, so it
            // is removed there too (the server's record of the Placed entities it removed, sent to each Peer once).
            for (std::size_t i = ledger.placedGoneSent; i < placedGone.size(); ++i) {
                const Kernel::EntityId entity = placedGone[i];
                // Placed again (its copy at the client is the one to attach), already handled for this Peer, or named
                // twice in the record (taken off, put back and taken off again): one result per entity.
                if (RuleOf(placedNow, entity) || ledger.entities.find(entity) != ledger.entities.end() ||
                    std::binary_search(ledger.hidden.begin(), ledger.hidden.end(), entity) ||
                    std::find(placedGone.begin() + static_cast<std::ptrdiff_t>(ledger.placedGoneSent),
                              placedGone.begin() + static_cast<std::ptrdiff_t>(i), entity) != placedGone.begin() + static_cast<std::ptrdiff_t>(i)) {
                    continue;
                }
                if (seenNow(entity)) {
                    replaced.push_back(entity);
                    continue;
                }
                WriteDespawn(opWriter, entity);
                ++opCount;
            }
            std::sort(replaced.begin(), replaced.end());
            for (const Snapshot::Entity& taken : snapshot.entities) {
                const Kernel::EntityId entity = taken.id;
                const std::uint64_t mask = view.Mask(taken);
                if (mask == 0) continue;
                auto known = ledger.entities.find(entity);
                const bool spawn = known == ledger.entities.end();
                const bool isPlaced = RuleOf(placedNow, entity).has_value();
                // Replaced: the Placed copy the client has is despawned there and this ordinary one spawned, in one
                // operation (a Placed entity now is attached to the client's copy, never replaced).
                const bool replace = !isPlaced && ((spawn && std::binary_search(replaced.begin(), replaced.end(), entity)) ||
                                                   (!spawn && std::binary_search(lostPlaced.begin(), lostPlaced.end(), entity)));
                if (!spawn && !replace && known->second.mask == mask && !sourceChanged(taken, mask, known->second)) continue;
                // A Placed entity is already at the client: attached, never spawned.
                const bool attach = spawn && isPlaced;
                const StructureOp op = replace ? StructureOp::Replace : attach ? StructureOp::Attach : spawn ? StructureOp::Spawn : StructureOp::Change;
                const std::uint64_t removed = spawn || replace ? 0 : (known->second.mask & ~mask);
                // The values of an entity whose structure changed go with the structure (all of its components).
                WriteEntityOp(world, *registry, snapshot, taken, op, removed, mask, opWriter);
                restructuredAs.push_back(LedgerEntity{mask, now, now, CursorsOf(world, *registry, entity, mask)});
                restructured.push_back(entity);
                ++opCount;
            }
            // The structure update of this tick refused by the connection (its queue full): its changes stay on the
            // ledger and go with a later tick's update.
            bool structureRefused = false;
            if (opCount > 0 || ledger.structureOwed) {
                writer.Value(opCount);
                writer.Bytes(ops);
                if (connection->Send(kStructureChannel, structure)) {
                    // An entity removed at the client, or sent whole with its structure, waits no more: its accumulated
                    // priority does not carry over to a later change (M1 of PR-2's review).
                    for (const Kernel::EntityId gone : despawned) {
                        ledger.entities.erase(gone);
                        ledger.waiting.erase(gone);
                        ledger.waitedTicks.erase(gone);
                    }
                    for (const Kernel::EntityId hid : hiddenNow) {
                        ledger.entities.erase(hid);
                        ledger.waiting.erase(hid);
                        ledger.waitedTicks.erase(hid);
                        ledger.hidden.insert(std::lower_bound(ledger.hidden.begin(), ledger.hidden.end(), hid), hid);
                    }
                    for (const Kernel::EntityId gone : goneHidden) std::erase(ledger.hidden, gone);
                    ledger.placedGoneSent = placedGone.size();
                    for (std::size_t i = 0; i < restructured.size(); ++i) {
                        ledger.diffWholes[static_cast<std::size_t>(DiffWhole::Structure)] += restructuredAs[i].cursors.size();
                        ledger.entities[restructured[i]] = restructuredAs[i];
                        ledger.waiting.erase(restructured[i]);
                        ledger.waitedTicks.erase(restructured[i]);
                        std::erase(ledger.hidden, restructured[i]);
                    }
                    ledger.lastStructureTick = tick;
                    ledger.structureOwed = false;
                    ++ledger.structuresSent;
                    settleSpawns();
                } else {
                    ++ledger.reliableRejected;
                    restructured.clear();
                    structureRefused = true;
                    ledger.structureOwed = true;
                }
            } else {
                ledger.placedGoneSent = placedGone.size();  // every removed Placed entity was already handled
                settleSpawns();
            }
            // The withheld sources and the cycles that are new this tick (counted once each time one starts).
            auto& withheld = view.withheldEntities;
            std::sort(withheld.begin(), withheld.end());
            withheld.erase(std::unique(withheld.begin(), withheld.end()), withheld.end());
            auto& withheldOne = view.withheldComponents;
            std::sort(withheldOne.begin(), withheldOne.end());
            withheldOne.erase(std::unique(withheldOne.begin(), withheldOne.end()), withheldOne.end());
            ledger.relationshipsWithheld += NewIn(ledger.withheldEntities, withheld);
            ledger.componentsWithheld += NewIn(ledger.withheldComponents, withheldOne);
            ledger.withheldEntities = std::move(withheld);
            ledger.withheldComponents = std::move(withheldOne);
            ledger.followCycles += NewIn(ledger.cycles, cycles.keys);
            ledger.cycles = cycles.keys;

            // The server messages of this frame, each on its channel, after the structure they may point into: they
            // need the structure the client has once this tick's update is applied. When this tick's update was
            // refused, its changes go with a later tick's, so the message needs this tick (NT-12 (4)).
            const std::optional<std::uint32_t> needed = structureRefused ? std::optional<std::uint32_t>(tick) : ledger.lastStructureTick;
            for (const std::size_t index : sending) {
                const OutgoingServerMessage& message = outgoing[index];
                const MessageEntryBase& entry = *registry->messages[message.wire];
                std::vector<std::byte> messageBody;
                NetWriter messageWriter(messageBody);
                Head(messageWriter, Kind::ServerMessage, generation, ledger.epoch);
                messageWriter.Value(message.wire);
                messageWriter.Value(StructureOnWire(needed));
                messageWriter.Value(static_cast<std::uint32_t>(message.bytes.size()));
                messageWriter.Bytes(message.bytes);
                if (connection->Send(*entry.channelIndex, messageBody)) {
                    ++ledger.serverMessagesSent;
                } else {
                    ++ledger.reliableRejected;
                }
            }

            // The values changed since the client last confirmed them, in parts of whole entities.
            // The Resources written since this Peer last confirmed them go in the first part (before its entities).
            resourceBytes.clear();
            firstPartResources.clear();
            NetWriter resourceWriter(resourceBytes);
            for (std::size_t r = 0; r < resourcesNow.size(); ++r) {
                const TakenResource& taken = resourcesNow[r];
                if (!taken.sendable) continue;
                const auto wire = static_cast<std::uint16_t>(r);
                const bool confirmed = wire < ledger.resources.size() && ledger.resources[wire] && *taken.stamp <= *ledger.resources[wire];
                if (confirmed) continue;
                resourceWriter.Value(wire);
                resourceWriter.Value(static_cast<std::uint32_t>(taken.bytes.size()));
                resourceWriter.Bytes(taken.bytes);
                firstPartResources.push_back(wire);
                ++ledger.resourceValuesSent;
            }
            std::size_t partCountSoFar = 0;
            current.clear();
            currentEntities.clear();
            partEntities.clear();
            currentDiffs.clear();
            partDiffs.clear();
            std::uint32_t currentCount = 0;
            auto close = [&] {
                if (parts.size() == partCountSoFar) parts.emplace_back();
                const std::size_t partIndex = partCountSoFar++;
                std::vector<std::byte>& part = parts[partIndex];
                part.clear();
                NetWriter partWriter(part);
                // Each part: the Resources (only the first has any), then the entities.
                if (partIndex == 0) {
                    partWriter.Value(static_cast<std::uint8_t>(firstPartResources.size()));
                    partWriter.Bytes(resourceBytes);
                } else {
                    partWriter.Value(std::uint8_t{0});
                }
                // Then the entities whose changed values wait for a later tick (only the first part has any; step 5:
                // a simulating client writes NotSent for them).
                if (partIndex == 0) {
                    partWriter.Value(static_cast<std::uint16_t>(deferred.size()));
                    for (const Kernel::EntityId waits : deferred) partWriter.Value(waits);
                } else {
                    partWriter.Value(std::uint16_t{0});
                }
                partWriter.Value(currentCount);
                partWriter.Bytes(current);
                partEntities.push_back(std::move(currentEntities));
                currentEntities = {};
                partDiffs.push_back(std::move(currentDiffs));
                currentDiffs = {};
                current.clear();
                currentCount = 0;
            };
            // The entities with values changed since the client confirmed them, each encoded once into candidates.
            candidates.clear();
            candidateBytes.clear();
            candidateDiffs.clear();
            for (auto& [entity, known] : ledger.entities) {
                if (std::binary_search(restructured.begin(), restructured.end(), entity)) continue;
                const Snapshot::Entity* taken = snapshot.Find(entity);
                if (taken == nullptr) continue;
                std::uint64_t changedMask = 0;
                for (const auto& entry : registry->components) {
                    // A relationship's source goes with the structure only (sourceChanged above).
                    if (entry->source) continue;
                    if (((known.mask >> entry->wire) & 1u) == 0 || ((taken->mask >> entry->wire) & 1u) == 0) continue;
                    // A Diffable value the client asked for whole goes whatever its stamp, until a whole one is confirmed.
                    const bool asked = entry->diff && ((known.askedWhole >> entry->wire) & 1u) != 0;
                    if (asked || snapshot.stamps[Snapshot::Slot(*taken, entry->wire)] > known.confirmedStamp) {
                        changedMask |= std::uint64_t{1} << entry->wire;
                    }
                }
                // A Diffable component (net-sync-diff declaration 4.4): the operations after this client's value when the
                // history still has them; nothing when the client has the value now; else the whole value.
                const std::size_t firstDiff = candidateDiffs.size();
                for (const auto& entry : registry->components) {
                    if (!entry->diff || ((changedMask >> entry->wire) & 1u) == 0) continue;
                    const auto state = entry->diff->state(world, entity);
                    const DiffCursor* cursor = CursorOf(known.cursors, entry->wire);
                    if (state && cursor != nullptr && cursor->index == state->index) {
                        changedMask &= ~(std::uint64_t{1} << entry->wire);
                        continue;
                    }
                    DiffChoice choice{DiffSent{entity, entry->wire, state ? state->index : 0}};
                    if (state && cursor != nullptr && cursor->index < state->index && state->index - cursor->index <= state->held) {
                        choice.whole = false;
                        choice.sent.whole = false;
                        choice.operations = state->index - cursor->index;
                    } else {
                        choice.reason = cursor == nullptr && ((known.askedWhole >> entry->wire) & 1u) != 0 ? DiffWhole::ClientAsked
                                        : cursor == nullptr || !state                                 ? DiffWhole::NoCursor
                                        : cursor->index < state->base ? DiffWhole::AfterDirectWrite
                                                                      : DiffWhole::OutOfWindow;
                    }
                    candidateDiffs.push_back(choice);
                }
                if (changedMask == 0) continue;
                const std::size_t start = candidateBytes.size();
                NetWriter oneWriter(candidateBytes);
                oneWriter.Value(entity);
                const auto choices = std::span<const DiffChoice>(candidateDiffs).subspan(firstDiff);
                Components(world, *registry, snapshot, *taken, changedMask, oneWriter, choices, &diffScratch);
                candidates.push_back(Candidate{entity, start, candidateBytes.size() - start, 0, true, firstDiff, candidateDiffs.size() - firstDiff});
            }
            // Over the Peer's budget (step 5): the highest accumulated priority first (lightyear's accumulator: each
            // tick an entity waits, its weight is added); the others wait, their accumulated priority grows.
            deferred.clear();
            if (valueBudget > 0 && candidateBytes.size() > valueBudget) {
                for (Candidate& candidate : candidates) {
                    std::uint32_t weight = 1;
                    (void)world.Read<NetPriority>(candidate.entity, [&](const NetPriority& p) { weight = p.weight; });
                    const auto waited = ledger.waiting.find(candidate.entity);
                    candidate.score = (waited != ledger.waiting.end() ? waited->second : 0) + weight;
                }
                std::vector<std::size_t> order(candidates.size());
                for (std::size_t i = 0; i < order.size(); ++i) order[i] = i;
                std::stable_sort(order.begin(), order.end(),
                                 [&](std::size_t a, std::size_t b) { return candidates[a].score > candidates[b].score; });
                std::size_t used = 0;
                for (const std::size_t i : order) {
                    Candidate& candidate = candidates[i];
                    candidate.sent = used + candidate.size <= valueBudget || used == 0;
                    if (candidate.sent) used += candidate.size;
                }
                for (Candidate& candidate : candidates) {
                    if (candidate.sent) {
                        ledger.waiting.erase(candidate.entity);
                        ledger.waitedTicks.erase(candidate.entity);
                    } else {
                        ledger.waiting[candidate.entity] = candidate.score;
                        deferred.push_back(candidate.entity);
                        ++ledger.valuesDeferred;
                        const std::uint32_t waited = ++ledger.waitedTicks[candidate.entity];
                        ledger.longestWait = std::max(ledger.longestWait, waited);
                    }
                }
            } else {
                for (const Candidate& candidate : candidates) {
                    ledger.waiting.erase(candidate.entity);
                    ledger.waitedTicks.erase(candidate.entity);
                }
            }
            for (const Candidate& candidate : candidates) {
                if (!candidate.sent) continue;
                const std::span<const std::byte> entityData(candidateBytes.data() + candidate.offset, candidate.size);
                // An entity's data is never split: a part closes before an entity that would not fit.
                const std::size_t resourcesHere = partCountSoFar == 0 ? resourceBytes.size() + 2 + 8 * deferred.size() : 0;
                if ((currentCount > 0 || resourcesHere > 0) && current.size() + resourcesHere + entityData.size() > kValuePartBudget) close();
                current.insert(current.end(), entityData.begin(), entityData.end());
                currentEntities.push_back(candidate.entity);
                for (std::size_t d = candidate.firstDiff; d < candidate.firstDiff + candidate.diffCount; ++d) {
                    const DiffChoice& choice = candidateDiffs[d];
                    currentDiffs.push_back(choice.sent);
                    if (choice.whole) {
                        ++ledger.diffWholes[static_cast<std::size_t>(choice.reason)];
                    } else {
                        ++ledger.diffMessages;
                        ledger.diffOps += choice.operations;
                    }
                }
                ++currentCount;
            }
            // A tick with nothing changed still sends one empty part (C-RP4).
            if (currentCount > 0 || partCountSoFar == 0) close();
            const auto partCount = static_cast<std::uint16_t>(partCountSoFar);
            for (std::uint16_t index = 0; index < partCount; ++index) {
                body.clear();
                NetWriter valueWriter(body);
                Head(valueWriter, Kind::Values, generation, ledger.epoch);
                valueWriter.Value(tick);
                valueWriter.Value(StructureOnWire(ledger.lastStructureTick));
                valueWriter.Value(index);
                valueWriter.Value(partCount);
                valueWriter.Bytes(parts[index]);
                (void)connection->Send(kValuesChannel, body);
                ledger.pending[(std::uint64_t{tick} << 16) | index] = PendingPart{now, std::move(partEntities[index]), {}, std::move(partDiffs[index])};
                if (index == 0) ledger.pending[std::uint64_t{tick} << 16].resources = firstPartResources;
                ++ledger.valuePartsSent;
            }
            while (!ledger.pending.empty() && (ledger.pending.begin()->first >> 16) + kPendingTicks < tick) {
                ledger.pending.erase(ledger.pending.begin());
            }
            ledger.lastSentTick = tick;
        }
        (void)world.Modify<PeerLedger>(peerEntity, [&](PeerLedger& kept) { kept = std::move(ledger); });
    }
    return {};
}

namespace {

void Drop(NetReplicaState& state, const ReplicaDrop reason) { ++state.drops[static_cast<std::size_t>(reason)]; }

// Applies one structure update whole; Err only for a kernel error (the World cannot go on).
// K3 (D-5): what a client World with a rollback strategy needs to know of the rollback Module (nullptr: K1, K2).
struct RollingBack {
    const std::vector<bool>* components = nullptr;
    const std::vector<bool>* resources = nullptr;
    std::uint32_t depth = 0;
    // The entities alive now (ascending; K3 neither spawns nor despawns in First, so it stays right).
    const std::vector<Kernel::EntityId>* alive = nullptr;
    [[nodiscard]] bool Alive(const Kernel::EntityId entity) const { return std::binary_search(alive->begin(), alive->end(), entity); }
    [[nodiscard]] bool Component(const std::uint16_t wire) const { return wire < components->size() && (*components)[wire]; }
    [[nodiscard]] bool Resource(const std::uint16_t wire) const { return wire < resources->size() && (*resources)[wire]; }
};

void Inbox(ReplicaWorld& world, const std::function<void(Rollback::RollbackInbox&)>& write) {
    (void)world.Modify<Rollback::RollbackInbox>([&](Rollback::RollbackInbox& inbox) { write(inbox); });
}

// K3: a value of a component that does not roll back for an entity not in the World yet waits for it (newest per wire).
void Wait(NetReplicaState& state, const Kernel::EntityId entity, const std::uint16_t wire, std::span<const std::byte> bytes) {
    auto& waiting = state.waitingDirect[entity].values;
    for (auto& [kept, value] : waiting) {
        if (kept == wire) {
            value.assign(bytes.begin(), bytes.end());
            return;
        }
    }
    waiting.emplace_back(wire, std::vector<std::byte>(bytes.begin(), bytes.end()));
}

// ---- Diffable components at the client (net-sync-diff declaration 4.7)

using DiffKey = std::pair<Kernel::EntityId, std::uint16_t>;

// The client's value of key is gone (the component taken off, the entity gone or hidden, or dropped to ask for it).
void ForgetDiff(NetReplicaState& state, const DiffKey key) {
    state.diffBases.erase(key);
    state.diffKept.erase(key);
    std::erase(state.diffAsked, key);
}
void ForgetDiffs(NetReplicaState& state, const Kernel::EntityId entity) {
    for (auto it = state.diffBases.lower_bound({entity, std::uint16_t{0}}); it != state.diffBases.end() && it->first.first == entity;) {
        it = state.diffBases.erase(it);
    }
    for (auto it = state.diffKept.lower_bound({entity, std::uint16_t{0}}); it != state.diffKept.end() && it->first.first == entity;) {
        it = state.diffKept.erase(it);
    }
    std::erase_if(state.diffAsked, [entity](const DiffKey& key) { return key.first == entity; });
}

// K3, a component that rolls back: the client's value of key at tick is kept (a copy of the T).
void KeepDiff(NetReplicaState& state, const DiffKey key, const NetReplicaState::DiffBase& base, const std::uint32_t tick,
              const RollingBack* rolling) {
    if (rolling != nullptr && rolling->Component(key.second)) {
        state.diffKept[key].push_back(NetReplicaState::DiffKept{base.index, tick, base.value});
    }
}

// The client's value of key is now the whole value bytes (T's codec bytes) at index, at tick. false, nothing changed:
// the bytes are not a T.
bool SetDiff(const ComponentEntry& entry, NetReplicaState& state, const DiffKey key, const std::uint32_t index, std::span<const std::byte> bytes,
             const std::uint32_t tick, const RollingBack* rolling) {
    std::any value;
    if (!entry.diff->decode(bytes, value)) return false;
    NetReplicaState::DiffBase& base = state.diffBases[key];
    base.index = index;
    base.value = std::move(value);
    KeepDiff(state, key, base, tick, rolling);
    return true;
}

// The operations cannot be applied to the value here: it is dropped and the server is asked for it whole.
void AskWhole(NetReplicaState& state, const DiffKey key) {
    ForgetDiff(state, key);
    if (std::find(state.diffAsked.begin(), state.diffAsked.end(), key) == state.diffAsked.end()) state.diffAsked.push_back(key);
    state.diffResets.push_back(key);
}

// A Diffable component's bytes as the server sent them: the form and its index (or the operations' end and count),
// and what follows; false when they cannot be read.
struct DiffBytes {
    DiffForm form = DiffForm::Whole;
    std::uint32_t index = 0;
    std::uint16_t count = 0;
    std::span<const std::byte> rest;
};
bool ReadDiff(std::span<const std::byte> bytes, DiffBytes& read) {
    NetReader reader(bytes);
    std::uint8_t form = 0;
    if (!reader.Value(form) || form > static_cast<std::uint8_t>(DiffForm::Operations) || !reader.Value(read.index)) return false;
    read.form = static_cast<DiffForm>(form);
    if (read.form == DiffForm::Operations && (!reader.Value(read.count) || read.count == 0 || read.count > read.index)) return false;
    return reader.Bytes(reader.Remaining(), read.rest);
}

// A Diffable component's value in a value part, as T's codec bytes into out, the client's value moved on first (before
// any other reason not to write it: the part is confirmed, so the server's cursor moves on). false: nothing to write
// (counted).
bool ResolveDiff(const ComponentEntry& entry, NetReplicaState& state, const Kernel::EntityId entity, std::span<const std::byte> bytes,
                 const std::uint32_t tick, const RollingBack* rolling, std::vector<std::byte>& out) {
    const DiffKey key{entity, entry.wire};
    DiffBytes read;
    if (!ReadDiff(bytes, read)) {
        Drop(state, ReplicaDrop::Malformed);
        return false;
    }
    const bool kept = rolling != nullptr && rolling->Component(entry.wire);
    const auto base = state.diffBases.find(key);
    if (base == state.diffBases.end()) {
        // The client's value comes with the structure; one it asked for comes whole as a value too. Else the entity or
        // the component is no longer here (gone, hidden, taken off): not a gap.
        const auto asked = std::find(state.diffAsked.begin(), state.diffAsked.end(), key);
        if (read.form != DiffForm::Whole || asked == state.diffAsked.end()) {
            Drop(state, ReplicaDrop::MissingTarget);
            return false;
        }
        state.diffAsked.erase(asked);
        if (!SetDiff(entry, state, key, read.index, read.rest, tick, rolling)) {
            Drop(state, ReplicaDrop::Malformed);
            AskWhole(state, key);
            return false;
        }
        ++state.diffWholesApplied;
        out.assign(read.rest.begin(), read.rest.end());
        return true;
    }
    if (read.form == DiffForm::Whole) {
        if (read.index <= base->second.index) {
            // Older than the value here: K3 still takes it at its tick (MC-1), K1 and K2 drop it.
            if (!kept) {
                Drop(state, ReplicaDrop::StaleValue);
                return false;
            }
            out.assign(read.rest.begin(), read.rest.end());
            return true;
        }
        if (!SetDiff(entry, state, key, read.index, read.rest, tick, rolling)) {
            Drop(state, ReplicaDrop::Malformed);
            AskWhole(state, key);
            return false;
        }
        ++state.diffWholesApplied;
        out.assign(read.rest.begin(), read.rest.end());
        return true;
    }
    const std::uint32_t to = read.index;
    const std::uint32_t from = to - read.count;
    NetReader operations(read.rest);
    if (to <= base->second.index) {
        if (!kept) {
            Drop(state, ReplicaDrop::StaleValue);
            return false;
        }
        // K3: the value at `to` from the newest kept value the operations start at or after (the server's cursor
        // was a value this client had, so one is kept unless it is older than the rollback depth).
        const auto history = state.diffKept.find(key);
        const NetReplicaState::DiffKept* start = nullptr;
        if (history != state.diffKept.end()) {
            for (const NetReplicaState::DiffKept& one : history->second) {
                if (one.index >= from && one.index <= to && (start == nullptr || one.index > start->index)) start = &one;
            }
        }
        if (start == nullptr) {
            Drop(state, ReplicaDrop::BeyondDepth);
            return false;
        }
        std::any value = start->value;
        if (!entry.diff->applyOperations(value, operations, read.count, start->index - from)) {
            Drop(state, ReplicaDrop::Malformed);
            return false;
        }
        entry.diff->encode(value, out);
        ++state.diffHistoryRebuilt;
        return true;
    }
    if (from > base->second.index) {
        ++state.diffGaps;
        AskWhole(state, key);
        return false;
    }
    const std::uint32_t skip = base->second.index - from;
    // On a copy of the client's T, kept only when every operation applied: a refused one leaves the base as it was.
    // No operation goes through T's codec, so the value never drifts from the server's by the codec (only the
    // World's copy is written from T's codec bytes).
    std::any value = base->second.value;
    if (!entry.diff->applyOperations(value, operations, read.count, skip)) {
        Drop(state, ReplicaDrop::Malformed);
        AskWhole(state, key);
        return false;
    }
    base->second.value = std::move(value);
    base->second.index = to;
    KeepDiff(state, key, base->second, tick, rolling);
    entry.diff->encode(base->second.value, out);
    ++state.diffMessagesApplied;
    state.diffOpsApplied += read.count - skip;
    return true;
}

// K3: the kept values older than the rollback depth go, except the newest of them (a late part of a tick within the
// depth may start at it).
void PruneKept(NetReplicaState& state, const RollingBack& rolling) {
    if (!state.latestConfirmed) return;
    const std::uint32_t cutoff = *state.latestConfirmed > rolling.depth ? *state.latestConfirmed - rolling.depth : 0;
    for (auto& [key, kept] : state.diffKept) {
        std::size_t drop = 0;
        while (drop + 1 < kept.size() && kept[drop + 1].tick <= cutoff) ++drop;
        kept.erase(kept.begin(), kept.begin() + static_cast<std::ptrdiff_t>(drop));
    }
}

} // namespace

// Declared in Replication.hpp (Net::Detail): whether a value part can be read whole; a part that cannot is not applied and
// not confirmed (the server sends its values again).
bool ReadableValuePart(const NetRegistry& registry, std::span<const std::byte> entries) {
    NetReader reader(entries);
    const auto skipValue = [&](const std::size_t wires) {
        std::uint16_t wire = 0;
        std::uint32_t length = 0;
        std::span<const std::byte> bytes;
        return reader.Value(wire) && reader.Value(length) && reader.Bytes(length, bytes) && wire < wires;
    };
    std::uint8_t resources = 0;
    if (!reader.Value(resources)) return false;
    for (std::uint8_t r = 0; r < resources; ++r) {
        if (!skipValue(registry.resources.size())) return false;
    }
    std::uint16_t deferred = 0;
    if (!reader.Value(deferred)) return false;
    for (std::uint16_t d = 0; d < deferred; ++d) {
        Kernel::EntityId waits = 0;
        if (!reader.Value(waits)) return false;
    }
    std::uint32_t count = 0;
    if (!reader.Value(count)) return false;
    for (std::uint32_t i = 0; i < count; ++i) {
        Kernel::EntityId entity = 0;
        std::uint8_t components = 0;
        if (!reader.Value(entity) || !reader.Value(components)) return false;
        for (std::uint8_t c = 0; c < components; ++c) {
            std::uint16_t wire = 0;
            std::uint32_t length = 0;
            std::span<const std::byte> bytes;
            if (!reader.Value(wire) || !reader.Value(length) || !reader.Bytes(length, bytes) || wire >= registry.components.size()) return false;
            DiffBytes read;
            if (registry.components[wire]->diff && !ReadDiff(bytes, read)) return false;
        }
    }
    return reader.Remaining() == 0;
}

namespace {


bool IsPlaced(ReplicaWorld& world, const Kernel::EntityId entity) {
    const auto placed = world.Read<Placed>(entity, [](const Placed&) {});
    return placed && *placed;
}

// A Placed entity of this client that receives nothing now carries NotReceiving (interact-door declaration 4.1).
SystemResult MarkNotReceiving(ReplicaWorld& world, const Kernel::EntityId entity) {
    auto marked = world.Insert(entity, NotReceiving{});
    if (!marked) return Base::Err(std::move(marked).error());
    return {};
}

// Every Placed entity not receiving (not attached since it was put in, since it was hidden, or under this server
// World; or no connection) carries NotReceiving.
SystemResult MarkNotReceivingAll(ReplicaWorld& world, const std::vector<Kernel::EntityId>& receiving) {
    std::vector<Kernel::EntityId> placed;
    world.ReadColumn<Placed>([&](const Kernel::EntityId id, auto, auto, const Placed&) { placed.push_back(id); });
    for (const Kernel::EntityId entity : placed) {
        if (std::binary_search(receiving.begin(), receiving.end(), entity)) continue;
        const auto marked = world.Read<NotReceiving>(entity, [](const NotReceiving&) {});
        if (marked && *marked) continue;
        if (SystemResult result = MarkNotReceiving(world, entity); !result) return result;
    }
    return {};
}

// One replicated component the server took off entity at tick: K3 sends one that rolls back to the inbox and drops a
// waiting value of one that does not (S1 a of PR-2's review); a written tick keeps an older value from coming back.
void TakeOffWire(ReplicaWorld& world, const NetRegistry& registry, NetReplicaState& state, const Kernel::EntityId entity,
                 const std::uint16_t wire, const std::uint32_t tick, const RollingBack* rolling) {
    if (rolling != nullptr && rolling->Component(wire)) {
        registry.components[wire]->removedToInbox(world, entity, tick);
        ++state.inboxRemovals;
    } else if (wire < registry.components.size()) {
        if (rolling != nullptr) {
            if (const auto waiting = state.waitingDirect.find(entity); waiting != state.waitingDirect.end()) {
                std::erase_if(waiting->second.values, [wire](const auto& value) { return value.first == wire; });
            }
            state.waitingRelationships.erase({entity, wire});
            if (rolling->Alive(entity)) (void)registry.components[wire]->remove(world, entity);
        } else {
            (void)registry.components[wire]->remove(world, entity);
        }
    }
    state.written[{entity, wire}] = tick;
}

// Every replicated component of entity but the keep mask's (bit = wire id) taken off at this client.
void TakeOffReplicated(ReplicaWorld& world, const NetRegistry& registry, NetReplicaState& state, const Kernel::EntityId entity,
                       const std::uint32_t tick, const RollingBack* rolling, const std::uint64_t keep) {
    for (std::uint16_t wire = 0; wire < registry.components.size(); ++wire) {
        if (((keep >> wire) & 1U) == 0) TakeOffWire(world, registry, state, entity, wire, tick, rolling);
    }
}

void InsertSorted(std::vector<Kernel::EntityId>& ids, const Kernel::EntityId id) {
    const auto at = std::lower_bound(ids.begin(), ids.end(), id);
    if (at == ids.end() || *at != id) ids.insert(at, id);
}

// One entity's operation in a structure update: its result at the update's tick (net-relationship declaration 6.4).
struct ParsedOp {
    Kernel::EntityId entity = 0;
    StructureOp op = StructureOp::Change;
    std::uint8_t rule = 0;
    std::vector<std::uint16_t> removed;
    std::vector<std::pair<std::uint16_t, std::span<const std::byte>>> sets;
    // The Diffable components of sets (each sent whole; sets holds T's bytes) with their index.
    std::vector<std::pair<std::uint16_t, std::uint32_t>> diffs;
    // An attach or a hide for an entity this client did not put in (MissingTarget): nothing of it is applied.
    bool missing = false;
    // A spawn whose every component is a relationship's source: spawned with its first one (C4).
    bool spawnWithSource = false;
};

// Reads a whole structure update; false when any of it cannot be read (nothing is applied then, N9): a wire id out of
// range, a despawn or hide that carries components, a relationship's source whose target cannot be read, or an entity
// named twice (one result per entity).
bool ParseStructure(NetReader& reader, const NetRegistry& registry, std::uint32_t& tick, std::vector<ParsedOp>& ops) {
    std::uint32_t opCount = 0;
    if (!reader.Value(tick) || !reader.Value(opCount)) return false;
    for (std::uint32_t i = 0; i < opCount; ++i) {
        ParsedOp parsed;
        std::uint8_t flags = 0, removedCount = 0, setCount = 0;
        if (!reader.Value(parsed.entity) || !reader.Value(flags) || flags > static_cast<std::uint8_t>(StructureOp::Replace)) return false;
        parsed.op = static_cast<StructureOp>(flags);
        if (!reader.Value(removedCount)) return false;
        parsed.removed.resize(removedCount);
        for (auto& wire : parsed.removed) {
            if (!reader.Value(wire) || wire >= registry.components.size()) return false;
        }
        if (!reader.Value(setCount)) return false;
        const bool ends = parsed.op == StructureOp::Despawn || parsed.op == StructureOp::Hide;
        if (ends && (removedCount != 0 || setCount != 0)) return false;
        for (std::uint8_t c = 0; c < setCount; ++c) {
            std::uint16_t wire = 0;
            std::uint32_t length = 0;
            std::span<const std::byte> bytes;
            if (!reader.Value(wire) || !reader.Value(length) || !reader.Bytes(length, bytes) || wire >= registry.components.size()) return false;
            const auto& source = registry.components[wire]->source;
            if (source && !source->targetOfBytes(bytes)) return false;
            if (registry.components[wire]->diff) {
                // A Diffable component goes whole with the structure.
                DiffBytes read;
                if (!ReadDiff(bytes, read) || read.form != DiffForm::Whole) return false;
                parsed.diffs.emplace_back(wire, read.index);
                bytes = read.rest;
            }
            parsed.sets.emplace_back(wire, bytes);
        }
        if (parsed.op == StructureOp::Hide && (!reader.Value(parsed.rule) || parsed.rule > static_cast<std::uint8_t>(HiddenRule::Retain))) {
            return false;
        }
        ops.push_back(std::move(parsed));
    }
    std::vector<Kernel::EntityId> named;
    for (const ParsedOp& parsed : ops) named.push_back(parsed.entity);
    std::sort(named.begin(), named.end());
    return std::adjacent_find(named.begin(), named.end()) == named.end();
}

bool IsSource(const NetRegistry& registry, const std::uint16_t wire) {
    return wire < registry.components.size() && registry.components[wire]->source.has_value();
}

// Whether the entity is in an ascending list.
bool In(const std::vector<Kernel::EntityId>& ids, const Kernel::EntityId id) { return std::binary_search(ids.begin(), ids.end(), id); }

// K3: whether a target's spawn is not decided yet (its exit at the confirmed point may still remove the entity of
// before: net-relationship declaration 6.4, B1).
bool SpawnUndecided(const NetReplicaState& state, const Kernel::EntityId target) {
    const auto waiting = state.waitingDirect.find(target);
    return waiting != state.waitingDirect.end() && waiting->second.notBefore != 0;
}

// K3: whether a relationship's source that does not roll back waits, until the source and its target are in the World
// as the server means them (net-relationship declaration 6.4).
bool SourceWaits(const NetReplicaState& state, const RollingBack& rolling, const Kernel::EntityId entity, const Kernel::EntityId target) {
    return !rolling.Alive(entity) || state.waitingDirect.count(entity) != 0 || !rolling.Alive(target) || SpawnUndecided(state, target);
}

// Writes one relationship's source received for entity (alive), after checking its target is alive here (a refused
// insert would take the relationship the entity has off: net-relationship declaration 6.2). Err only for a kernel error.
SystemResult WriteSource(ReplicaWorld& world, const NetRegistry& registry, NetReplicaState& state, const Kernel::EntityId entity,
                         const std::uint16_t wire, std::span<const std::byte> bytes, const ApplyMode mode,
                         const std::vector<Kernel::EntityId>& alive) {
    const ComponentEntry& entry = *registry.components[wire];
    const std::optional<Kernel::EntityId> target = entry.source->targetOfBytes(bytes);
    if (!target) {
        Drop(state, ReplicaDrop::Malformed);
        return {};
    }
    if (!In(alive, *target)) {
        Drop(state, ReplicaDrop::RelationshipRejected);
        return {};
    }
    const ApplyOutcome outcome = entry.apply(world, entity, bytes, mode);
    if (outcome == ApplyOutcome::Failed) {
        return Base::Err(Kernel::KernelError(Kernel::KernelErrorCode::SystemFailed, "the net Module could not apply a relationship"));
    }
    if (outcome == ApplyOutcome::Rejected) Drop(state, ReplicaDrop::SpawnRejected);
    if (outcome == ApplyOutcome::Missing) Drop(state, ReplicaDrop::MissingTarget);
    if (outcome == ApplyOutcome::Malformed) Drop(state, ReplicaDrop::Malformed);
    if (outcome == ApplyOutcome::Unchanged) ++state.unchangedNotWritten;
    return {};
}

// One relationship's source received for entity: K3 sends one the author rolls back to the inbox, and keeps one that
// does not until the source and its target are in the World as the server means them (a target's undecided spawn:
// the entity of before may still be removed, net-relationship declaration 6.4, B1); K1, K2 write it now.
SystemResult ReceiveSource(ReplicaWorld& world, const NetRegistry& registry, NetReplicaState& state, const Kernel::EntityId entity,
                           const std::uint16_t wire, std::span<const std::byte> bytes, const std::uint32_t tick,
                           const RollingBack* rolling, const ApplyMode mode, const std::vector<Kernel::EntityId>& alive) {
    state.written[{entity, wire}] = tick;
    if (rolling != nullptr && rolling->Component(wire)) {
        if (!registry.components[wire]->toInbox(world, entity, bytes, tick)) {
            Drop(state, ReplicaDrop::Malformed);
        } else {
            ++state.inboxValues;
        }
        return {};
    }
    if (rolling != nullptr) {
        const std::optional<Kernel::EntityId> target = registry.components[wire]->source->targetOfBytes(bytes);
        if (!target) {
            Drop(state, ReplicaDrop::Malformed);
            return {};
        }
        if (SourceWaits(state, *rolling, entity, *target)) {
            auto [kept, added] = state.waitingRelationships.try_emplace({entity, wire});
            kept->second.assign(bytes.begin(), bytes.end());
            if (added) ++state.relationshipsWaiting;
            return {};
        }
        // Written now: an older value that still waits (for another target) must not come after it.
        state.waitingRelationships.erase({entity, wire});
    }
    return WriteSource(world, registry, state, entity, wire, bytes, mode, alive);
}

// One component that is not a relationship's source, of an entity alive or waiting (the old per-component write).
SystemResult WriteComponent(ReplicaWorld& world, const NetRegistry& registry, NetReplicaState& state, const Kernel::EntityId entity,
                            const std::uint16_t wire, std::span<const std::byte> bytes, const std::uint32_t tick,
                            const RollingBack* rolling, const ApplyMode mode, std::vector<std::uint16_t>* spawnedRolling) {
    if (rolling != nullptr) {
        // K3: a component that rolls back goes to the inbox (not written in First: R-2 premise 5); one that does not
        // is written directly, or waits until the entity is in the World.
        if (rolling->Component(wire)) {
            if (!registry.components[wire]->toInbox(world, entity, bytes, tick)) {
                Drop(state, ReplicaDrop::Malformed);
            } else {
                ++state.inboxValues;
            }
            if (spawnedRolling != nullptr) spawnedRolling->push_back(wire);
        } else if (!rolling->Alive(entity) || state.waitingDirect.count(entity) != 0) {
            Wait(state, entity, wire, bytes);
        } else {
            const ApplyOutcome direct = registry.components[wire]->apply(world, entity, bytes, ApplyMode::Set);
            if (direct == ApplyOutcome::Failed) {
                return Base::Err(Kernel::KernelError(Kernel::KernelErrorCode::SystemFailed, "the net Module could not apply a structure update"));
            }
            if (direct == ApplyOutcome::Malformed) Drop(state, ReplicaDrop::Malformed);
        }
        state.written[{entity, wire}] = tick;
        return {};
    }
    const ApplyOutcome outcome = registry.components[wire]->apply(world, entity, bytes, mode);
    if (outcome == ApplyOutcome::Failed) {
        return Base::Err(Kernel::KernelError(Kernel::KernelErrorCode::SystemFailed, "the net Module could not apply a structure update"));
    }
    if (outcome == ApplyOutcome::Rejected) Drop(state, ReplicaDrop::SpawnRejected);
    if (outcome == ApplyOutcome::Malformed) Drop(state, ReplicaDrop::Malformed);
    if (outcome == ApplyOutcome::Missing) Drop(state, ReplicaDrop::MissingTarget);
    if (outcome == ApplyOutcome::Unchanged) ++state.unchangedNotWritten;
    state.written[{entity, wire}] = tick;
    return {};
}

// The end of an entity at this client: K1, K2 despawn it now; K3 tells the rollback Module (Exited, R-8 A), which
// removes it at the confirmed point.
SystemResult EndEntity(ReplicaWorld& world, NetReplicaState& state, const Kernel::EntityId entity, const std::uint32_t tick,
                       const RollingBack* rolling) {
    std::erase(state.receiving, entity);
    std::erase(state.hiddenPlaced, entity);
    if (rolling != nullptr) {
        Inbox(world, [&](Rollback::RollbackInbox& inbox) { inbox.Exited(entity, tick); });
        ++state.inboxExits;
        state.waitingDirect.erase(entity);
        for (auto it = state.waitingRelationships.lower_bound({entity, std::uint16_t{0}});
             it != state.waitingRelationships.end() && it->first.first == entity;) {
            it = state.waitingRelationships.erase(it);
        }
    } else {
        auto despawned = world.Despawn(entity);
        if (!despawned) return Base::Err(std::move(despawned).error());
    }
    for (auto it = state.written.lower_bound({entity, std::uint16_t{0}}); it != state.written.end() && it->first.first == entity;) {
        it = state.written.erase(it);
    }
    return {};
}

// A spawn (or a replace's new copy): K1, K2 spawn the entity with its first component that is not a relationship's
// source and write the others of them (an entity of only sources is spawned in C4); K3 tells the rollback Module
// (Entered), which puts it back at the confirmed point.
SystemResult MakeEntity(ReplicaWorld& world, const NetRegistry& registry, NetReplicaState& state, ParsedOp& parsed,
                        const std::uint32_t tick, const RollingBack* rolling) {
    const Kernel::EntityId entity = parsed.entity;
    if (rolling != nullptr) {
        bool knownBefore = false;
        Inbox(world, [&](Rollback::RollbackInbox& inbox) {
            knownBefore = inbox.AliveAt(entity, std::numeric_limits<std::uint64_t>::max()).has_value();
            inbox.Entered(entity, tick);
        });
        ++state.inboxEntries;
        if (rolling->Alive(entity)) ++state.entriesWhileAlive;
        // Its components that do not roll back wait for the entity of this spawn (S1 b, B1 of PR-2's review).
        auto& waiting = state.waitingDirect[entity];
        waiting = NetReplicaState::WaitingDirect{};
        waiting.notBefore = tick;
        waiting.whole = true;
        std::vector<std::uint16_t> spawnedRolling;
        for (const auto& [wire, bytes] : parsed.sets) {
            if (IsSource(registry, wire) && !rolling->Component(wire)) continue; // C4
            if (SystemResult written = WriteComponent(world, registry, state, entity, wire, bytes, tick, rolling, ApplyMode::Set, &spawnedRolling);
                !written) {
                return written;
            }
        }
        if (knownBefore) {
            // K3, an entity seen again (B1 of PR-2's review): a spawn is the whole set, so a rolling-back component it
            // does not carry was taken off while the entity was away; the inbox's older value must not put it back.
            for (std::uint16_t wire = 0; wire < registry.components.size(); ++wire) {
                if (!rolling->Component(wire) || std::find(spawnedRolling.begin(), spawnedRolling.end(), wire) != spawnedRolling.end()) continue;
                registry.components[wire]->removedToInbox(world, entity, tick);
                ++state.inboxRemovals;
            }
        }
        return {};
    }
    bool first = true;
    for (const auto& [wire, bytes] : parsed.sets) {
        if (IsSource(registry, wire)) continue;
        if (SystemResult written = WriteComponent(world, registry, state, entity, wire, bytes, tick, nullptr,
                                                  first ? ApplyMode::Spawn : ApplyMode::Set, nullptr);
            !written) {
            return written;
        }
        first = false;
    }
    parsed.spawnWithSource = first;
    return {};
}

// An attach (interact-door declaration 4.3): the whole set is on the client's entity now, what the server's set does
// not carry was taken off at the server while the Peer did not see it (P3 (a)); the entity receives again.
SystemResult FinishAttach(ReplicaWorld& world, const NetRegistry& registry, NetReplicaState& state, const ParsedOp& parsed,
                          const std::uint32_t tick, const RollingBack* rolling) {
    std::uint64_t attachedWires = 0;
    for (const auto& set : parsed.sets) {
        if (set.first < 64) attachedWires |= std::uint64_t{1} << set.first;
    }
    TakeOffReplicated(world, registry, state, parsed.entity, tick, rolling, attachedWires);
    if (auto unmarked = world.Remove<NotReceiving>(parsed.entity); !unmarked) return Base::Err(std::move(unmarked).error());
    InsertSorted(state.receiving, parsed.entity);
    std::erase(state.hiddenPlaced, parsed.entity);
    ++state.attaches;
    return {};
}

// Applies one structure update whole as one result (net-relationship declaration 6.4, Q-E (A)): read first, then
// put into the World so that the kernel's handling of a despawned target (a source detached or despawned with it)
// reaches only what the result does not have either. Err only for a kernel error (the World cannot go on).
SystemResult ApplyStructure(ReplicaWorld& world, const NetRegistry& registry, NetReplicaState& state, NetReader& reader,
                            const RollingBack* rolling) {
    std::uint32_t tick = 0;
    std::vector<ParsedOp> ops;
    if (!ParseStructure(reader, registry, tick, ops)) {
        Drop(state, ReplicaDrop::Malformed);
        return {};
    }
    // The entities whose copy here goes (despawned, or replaced), and each entity's operation.
    std::vector<Kernel::EntityId> going;
    std::vector<std::pair<Kernel::EntityId, std::size_t>> opOf;
    for (std::size_t i = 0; i < ops.size(); ++i) {
        ParsedOp& parsed = ops[i];
        opOf.emplace_back(parsed.entity, i);
        if (parsed.op == StructureOp::Despawn || parsed.op == StructureOp::Replace) going.push_back(parsed.entity);
        // An attach or a hide needs the entity the client put in itself (the values of a missing one are dropped).
        if ((parsed.op == StructureOp::Attach || parsed.op == StructureOp::Hide) && !IsPlaced(world, parsed.entity)) {
            parsed.missing = true;
            Drop(state, ReplicaDrop::MissingTarget);
        }
        // The client's Diffable values (net-sync-diff declaration 4.7): an entity that ends or is sent whole drops
        // them, a component taken off drops its own; each one the structure carries is the value now (whole, in
        // order: never older than one already here).
        if (parsed.op != StructureOp::Change) ForgetDiffs(state, parsed.entity);
        for (const std::uint16_t wire : parsed.removed) ForgetDiff(state, {parsed.entity, wire});
        if (parsed.missing) continue;
        for (const auto& [wire, index] : parsed.diffs) {
            const auto set = std::find_if(parsed.sets.begin(), parsed.sets.end(), [wire](const auto& one) { return one.first == wire; });
            const DiffKey key{parsed.entity, wire};
            std::erase(state.diffAsked, key);
            // Bytes that are not a T are not the client's value: it asks for one (the World's write counts them).
            if (!SetDiff(*registry.components[wire], state, key, index, set->second, tick, rolling)) {
                AskWhole(state, key);
                continue;
            }
            ++state.diffWholesApplied;
        }
    }
    std::sort(going.begin(), going.end());
    std::sort(opOf.begin(), opOf.end());
    const auto opFor = [&](const Kernel::EntityId entity) -> const ParsedOp* {
        const auto at = std::lower_bound(opOf.begin(), opOf.end(), std::pair<Kernel::EntityId, std::size_t>{entity, 0});
        return at != opOf.end() && at->first == entity ? &ops[at->second] : nullptr;
    };
    const auto setOf = [](const ParsedOp* parsed, const std::uint16_t wire) -> const std::span<const std::byte>* {
        if (parsed == nullptr) return nullptr;
        for (const auto& [kept, bytes] : parsed->sets) {
            if (kept == wire) return &bytes;
        }
        return nullptr;
    };

    // C1 (K1, K2; K3's ends go to the rollback Module): a source that points at an entity whose copy goes and stays in
    // the result is moved now to a target that stays, taken off now (its relationship is not in the result), or taken
    // off and put back in C4.
    struct PutBack {
        Kernel::EntityId entity;
        std::uint16_t wire;
        std::vector<std::byte> bytes;
    };
    std::vector<PutBack> putBack;
    std::vector<std::pair<Kernel::EntityId, std::uint16_t>> movedNow;
    if (rolling == nullptr && !going.empty()) {
        std::vector<Kernel::EntityId> alive = world.Entities();
        struct Pointing {
            Kernel::EntityId entity;
            std::uint16_t wire;
            Kernel::EntityId target;
        };
        std::vector<Pointing> pointing;
        for (const auto& entry : registry.components) {
            if (!entry->source) continue;
            for (const Kernel::EntityId target : going) {
                for (const Kernel::EntityId entity : entry->source->sourcesOf(world, target)) {
                    if (!In(going, entity)) pointing.push_back(Pointing{entity, entry->wire, target});
                }
            }
        }
        for (const Pointing& one : pointing) {
            const ParsedOp* parsed = opFor(one.entity);
            const ComponentEntry& entry = *registry.components[one.wire];
            if (parsed != nullptr && std::find(parsed->removed.begin(), parsed->removed.end(), one.wire) != parsed->removed.end()) {
                // Taken off in the result: now, so a Despawn relationship does not take the source with its target.
                TakeOffWire(world, registry, state, one.entity, one.wire, tick, rolling);
                continue;
            }
            if (const std::span<const std::byte>* bytes = setOf(parsed, one.wire)) {
                const std::optional<Kernel::EntityId> next = entry.source->targetOfBytes(*bytes);
                if (next && In(alive, *next) && !In(going, *next)) {
                    if (SystemResult moved = WriteSource(world, registry, state, one.entity, one.wire, *bytes, ApplyMode::Set, alive); !moved) {
                        return moved;
                    }
                    state.written[{one.entity, one.wire}] = tick;
                    movedNow.emplace_back(one.entity, one.wire);
                } else {
                    (void)entry.remove(world, one.entity);
                }
                continue;
            }
            // Not changed by this update (a hidden Placed copy, or not in it): it stays in the result, its target does
            // not. A despawned target's is taken off now, so the kernel does not take the entity with it; a replaced
            // one's is put back on the new copy in C4.
            const ParsedOp* target = opFor(one.target);
            if (target == nullptr || target->op != StructureOp::Replace) {
                TakeOffWire(world, registry, state, one.entity, one.wire, tick, rolling);
                continue;
            }
            PutBack back{one.entity, one.wire, {}};
            NetWriter writer(back.bytes);
            if (!entry.encode(world, one.entity, writer)) continue;
            (void)entry.remove(world, one.entity);
            putBack.push_back(std::move(back));
        }
    }

    std::sort(movedNow.begin(), movedNow.end());

    // C2: the spawns.
    for (ParsedOp& parsed : ops) {
        if (parsed.op != StructureOp::Spawn) continue;
        if (SystemResult made = MakeEntity(world, registry, state, parsed, tick, rolling); !made) return made;
    }

    // C3: the despawns, and each replace's old copy then its new one.
    for (ParsedOp& parsed : ops) {
        if (parsed.op != StructureOp::Despawn && parsed.op != StructureOp::Replace) continue;
        if (SystemResult ended = EndEntity(world, state, parsed.entity, tick, rolling); !ended) return ended;
        if (parsed.op == StructureOp::Despawn) continue;
        ++state.replaces;
        if (SystemResult made = MakeEntity(world, registry, state, parsed, tick, rolling); !made) return made;
    }

    // C4: the relationships' sources. Taken off first, then set in the order of the operations. Two sources of a One
    // relationship that swap targets need nothing more: the kernel's insert takes the one the target lists off with
    // its hook, and the other's insert puts it back.
    std::vector<Kernel::EntityId> alive = rolling != nullptr ? *rolling->alive : world.Entities();
    for (const ParsedOp& parsed : ops) {
        if (parsed.missing || parsed.op == StructureOp::Despawn || parsed.op == StructureOp::Hide) continue;
        for (const std::uint16_t wire : parsed.removed) {
            if (IsSource(registry, wire)) TakeOffWire(world, registry, state, parsed.entity, wire, tick, rolling);
        }
    }
    for (ParsedOp& parsed : ops) {
        if (parsed.missing || parsed.op == StructureOp::Despawn || parsed.op == StructureOp::Hide) continue;
        const bool made = parsed.op == StructureOp::Spawn || parsed.op == StructureOp::Replace;
        for (const auto& set : parsed.sets) {
            const std::uint16_t wire = set.first;
            if (!IsSource(registry, wire) || std::binary_search(movedNow.begin(), movedNow.end(), std::pair{parsed.entity, wire})) continue;
            // K3: a spawn's sources the author rolls back went to the inbox with it (MakeEntity).
            if (made && rolling != nullptr && rolling->Component(wire)) continue;
            const ApplyMode mode = parsed.spawnWithSource ? ApplyMode::Spawn : ApplyMode::Set;
            if (SystemResult written = ReceiveSource(world, registry, state, parsed.entity, wire, set.second, tick, rolling, mode, alive);
                !written) {
                return written;
            }
            // Spawned with it, or not (its target refused): the next source spawns it then.
            if (mode == ApplyMode::Spawn && registry.components[wire]->source->targetOf(world, parsed.entity)) {
                parsed.spawnWithSource = false;
                InsertSorted(alive, parsed.entity);
            }
        }
    }
    for (const PutBack& back : putBack) {
        if (SystemResult written = WriteSource(world, registry, state, back.entity, back.wire, back.bytes, ApplyMode::Set, alive); !written) {
            return written;
        }
    }

    // C5: the other components of the changes and attaches, the attaches, and the hides.
    for (const ParsedOp& parsed : ops) {
        if (parsed.missing) continue;
        if (parsed.op == StructureOp::Hide) {
            // A Placed entity this client's Peer stopped seeing (interact-door declaration 4.3): hidden by its rule.
            if (SystemResult marked = MarkNotReceiving(world, parsed.entity); !marked) return marked;
            std::erase(state.receiving, parsed.entity);
            InsertSorted(state.hiddenPlaced, parsed.entity);
            ++state.hides;
            if (static_cast<HiddenRule>(parsed.rule) == HiddenRule::Detach) {
                TakeOffReplicated(world, registry, state, parsed.entity, tick, rolling, 0);
                state.waitingDirect.erase(parsed.entity);
                for (auto it = state.written.lower_bound({parsed.entity, std::uint16_t{0}});
                     it != state.written.end() && it->first.first == parsed.entity;) {
                    it = state.written.erase(it);
                }
            }
            continue;
        }
        const bool attach = parsed.op == StructureOp::Attach;
        if (parsed.op != StructureOp::Change && !attach) continue;
        for (const std::uint16_t wire : parsed.removed) {
            if (!IsSource(registry, wire)) TakeOffWire(world, registry, state, parsed.entity, wire, tick, rolling);
        }
        for (const auto& [wire, bytes] : parsed.sets) {
            if (IsSource(registry, wire)) continue;
            if (SystemResult written = WriteComponent(world, registry, state, parsed.entity, wire, bytes, tick, rolling, ApplyMode::Set, nullptr);
                !written) {
                return written;
            }
        }
        if (attach) {
            if (SystemResult attached = FinishAttach(world, registry, state, parsed, tick, rolling); !attached) return attached;
        }
    }
    state.appliedStructureTick = tick;
    state.maxAppliedTick = std::max(state.maxAppliedTick, tick);
    ++state.structuresApplied;
    return {};
}

SystemResult ApplyValues(ReplicaWorld& world, const NetRegistry& registry, NetReplicaState& state, const NetReplicaState::Part& part,
                        const RollingBack* rolling) {
    // K3: a value older than the confirmed point by more than the rollback depth cannot be compared: dropped, counted.
    const bool beyondDepth = rolling != nullptr && rolling->depth > 0 && state.latestConfirmed &&
                             part.tick + rolling->depth < *state.latestConfirmed;
    NetReader reader(part.entries);
    // The replicated Resources (Q8 (b)), written with their registration's apply.
    std::uint8_t resourceCount = 0;
    if (!reader.Value(resourceCount)) {
        Drop(state, ReplicaDrop::Malformed);
        return {};
    }
    for (std::uint8_t r = 0; r < resourceCount; ++r) {
        std::uint16_t wire = 0;
        std::uint32_t length = 0;
        std::span<const std::byte> bytes;
        if (!reader.Value(wire) || !reader.Value(length) || !reader.Bytes(length, bytes) || wire >= registry.resources.size()) {
            Drop(state, ReplicaDrop::Malformed);
            return {};
        }
        if (rolling != nullptr && rolling->Resource(wire) && registry.resources[wire]->toInbox) {
            // K3: a Resource that rolls back goes to the inbox at the part's tick (late ones too: MC-1).
            if (beyondDepth) {
                Drop(state, ReplicaDrop::BeyondDepth);
            } else if (!registry.resources[wire]->toInbox(world, bytes, part.tick)) {
                Drop(state, ReplicaDrop::Malformed);
            } else {
                ++state.inboxValues;
            }
            continue;
        }
        const auto written = state.resourcesWritten.find(wire);
        if (written != state.resourcesWritten.end() && written->second > part.tick) {
            Drop(state, ReplicaDrop::StaleValue);
            continue;
        }
        auto outcome = registry.resources[wire]->apply(world, bytes);
        if (!outcome) return Base::Err(std::move(outcome).error());
        if (*outcome == ApplyOutcome::Failed) {
            return Base::Err(Kernel::KernelError(Kernel::KernelErrorCode::SystemFailed, "the net Module could not apply a Resource"));
        }
        if (*outcome == ApplyOutcome::Malformed) {
            Drop(state, ReplicaDrop::Malformed);
            continue;
        }
        ++state.resourceValuesApplied;
        if (*outcome == ApplyOutcome::Unchanged) ++state.resourceValuesUnchanged;
        state.resourcesWritten[wire] = part.tick;
    }
    // The entities whose changed values wait for a later tick (step 5): the snapshot of this tick does not carry them.
    // K3 writes NotSent (R-8's third state: not compared at that C, not inferred unchanged); K1 and K2 wait.
    std::uint16_t deferredCount = 0;
    if (!reader.Value(deferredCount)) {
        Drop(state, ReplicaDrop::Malformed);
        return {};
    }
    for (std::uint16_t d = 0; d < deferredCount; ++d) {
        Kernel::EntityId waits = 0;
        if (!reader.Value(waits)) {
            Drop(state, ReplicaDrop::Malformed);
            return {};
        }
        if (rolling != nullptr) {
            Inbox(world, [&](Rollback::RollbackInbox& inbox) { inbox.NotSent(waits, part.tick); });
            ++state.inboxNotSent;
        }
    }
    // K3: a hidden Placed entity is carried by no snapshot either (a Retain one keeps its values, which must not be
    // inferred unchanged at the confirmed point: interact-door declaration 4.2).
    if (rolling != nullptr && part.part == 0) {
        for (const Kernel::EntityId hidden : state.hiddenPlaced) {
            Inbox(world, [&](Rollback::RollbackInbox& inbox) { inbox.NotSent(hidden, part.tick); });
            ++state.inboxNotSent;
        }
    }
    std::uint32_t count = 0;
    if (!reader.Value(count)) {
        Drop(state, ReplicaDrop::Malformed);
        return {};
    }
    std::vector<std::byte> resolved;
    for (std::uint32_t i = 0; i < count; ++i) {
        Kernel::EntityId entity = 0;
        std::uint8_t components = 0;
        if (!reader.Value(entity) || !reader.Value(components)) {
            Drop(state, ReplicaDrop::Malformed);
            return {};
        }
        for (std::uint8_t c = 0; c < components; ++c) {
            std::uint16_t wire = 0;
            std::uint32_t length = 0;
            std::span<const std::byte> bytes;
            if (!reader.Value(wire) || !reader.Value(length) || !reader.Bytes(length, bytes) || wire >= registry.components.size()) {
                Drop(state, ReplicaDrop::Malformed);
                return {};
            }
            if (IsSource(registry, wire)) {
                // A relationship's source goes with the structure only (net-relationship declaration 6.2).
                Drop(state, ReplicaDrop::Malformed);
                continue;
            }
            if (registry.components[wire]->diff) {
                if (!ResolveDiff(*registry.components[wire], state, entity, bytes, part.tick, rolling, resolved)) continue;
                bytes = resolved;
            }
            if (rolling != nullptr && rolling->Component(wire)) {
                // K3: into the inbox at the part's tick, late ones too (MC-1: the rollback compares the last value at
                // or before C), unless older than the confirmed point by more than the depth.
                if (beyondDepth) {
                    Drop(state, ReplicaDrop::BeyondDepth);
                } else if (!registry.components[wire]->toInbox(world, entity, bytes, part.tick)) {
                    Drop(state, ReplicaDrop::Malformed);
                } else {
                    ++state.inboxValues;
                }
                continue;
            }
            const auto written = state.written.find({entity, wire});
            if (written != state.written.end() && written->second > part.tick) {
                Drop(state, ReplicaDrop::StaleValue);
                continue;
            }
            if (rolling != nullptr && (!rolling->Alive(entity) || state.waitingDirect.count(entity) != 0)) {
                // K3: the entity comes with the rollback that puts it back; the value waits for it.
                Wait(state, entity, wire, bytes);
                state.written[{entity, wire}] = part.tick;
                continue;
            }
            const ApplyOutcome outcome = registry.components[wire]->apply(world, entity, bytes, ApplyMode::SetIfPresent);
            if (outcome == ApplyOutcome::Failed) {
                return Base::Err(Kernel::KernelError(Kernel::KernelErrorCode::SystemFailed, "the net Module could not apply a value"));
            }
            if (outcome == ApplyOutcome::Missing) Drop(state, ReplicaDrop::MissingTarget);
            if (outcome == ApplyOutcome::Malformed) Drop(state, ReplicaDrop::Malformed);
            if (outcome == ApplyOutcome::Unchanged) ++state.unchangedNotWritten;
            if (outcome == ApplyOutcome::Applied || outcome == ApplyOutcome::Unchanged) state.written[{entity, wire}] = part.tick;
        }
    }
    return {};
}

// Reads the generation and epoch after the kind; false when the message is to be dropped (counted). A client World
// mirrors one server World (the World generation gate): the one it asked for with its last resync, bound by the first
// message of that generation under its own epoch (B1, R2: the epoch is never taken from a message). Before, a message
// of another generation or epoch is of no resync of this World; after, one of another generation is of a server World
// it does not mirror (revision 2, 2.5).
bool Current(NetReplicaState& state, NetReader& reader) {
    std::uint32_t generation = 0, epoch = 0;
    if (!reader.Value(generation) || !reader.Value(epoch)) {
        Drop(state, ReplicaDrop::Malformed);
        return false;
    }
    const std::optional<std::uint32_t> mirrored = state.generation ? state.generation : state.askedGeneration;
    if (!mirrored || generation < *mirrored) {
        Drop(state, ReplicaDrop::StaleGeneration);
        return false;
    }
    if (generation > *mirrored) {
        Drop(state, ReplicaDrop::NewerGeneration);
        return false;
    }
    if (epoch != state.epoch) {
        Drop(state, ReplicaDrop::StaleEpoch);
        return false;
    }
    if (!state.generation) state.generation = generation;
    return true;
}

// A client's connection to send on (none: not connected or no Peer yet).
Connection* UplinkOf(NetService* service, const Kernel::EntityId peer) {
    ClientSession* client = service != nullptr ? service->Client() : nullptr;
    Connection* connection = client != nullptr && client->State() != ClientState::Disconnected ? client->Transport() : nullptr;
    return peer == 0 ? nullptr : connection;
}

// One client message of a client World that mirrors a server World, for that generation and the World's epoch.
void SendMirroredClientMessage(Connection& connection, const NetRegistry& registry, NetReplicaState& state, const std::uint16_t wire,
            std::span<const std::byte> bytes) {
    std::vector<std::byte> body;
    NetWriter writer(body);
    Head(writer, Kind::ClientMessage, *state.generation, state.epoch);
    writer.Value(wire);
    writer.Bytes(bytes);
    if (connection.Send(*registry.clientMessages[wire]->channelIndex, body)) {
        ++state.clientMessagesSent;
    } else {
        ++state.clientMessagesRejected;
    }
}

} // namespace

namespace {

// The World generation gate (2.5): a client World asks for a server World with a resync under its epoch and with its
// World's facts; the server sends it nothing before. Automatic: the newest the connection was told of, again for a
// newer one while it mirrors none. Manual: the one the author named (JoinServerWorld). A World that mirrors one asks
// for no other.
void AskForServerWorld(ReplicaWorld& world, const NetRegistry& registry, NetReplicaState& state, const ClientSession& client,
                       Connection& connection, const NetJoin join, const std::optional<IdRange>& givenRange,
                       const std::optional<std::string>& fingerprint) {
    state.announcedGeneration = client.Announced();
    if (state.generation) state.joinRequested.reset();
    std::optional<std::uint32_t> ask;
    if (!state.generation) {
        if (join == NetJoin::Automatic) {
            if (state.announcedGeneration != 0 && (!state.askedGeneration || state.announcedGeneration > *state.askedGeneration)) {
                ask = state.announcedGeneration;
            }
        } else {
            ask = state.joinRequested;
        }
    }
    if (!ask) return;
    std::vector<std::byte> body;
    NetWriter writer(body);
    Head(writer, Kind::Resync, *ask, state.epoch);
    WriteWorldFacts(writer, WorldFactsOf(world, registry, givenRange, fingerprint));
    // Refused (the queue is full): asked again next frame. Lost, the server would never reach this World's epoch.
    if (connection.Send(kConfirmChannel, body)) {
        state.askedGeneration = *ask;
        state.joinRequested.reset();
        ++state.resyncsSent;
    }
}

} // namespace

SystemResult ApplyReplication(ReplicaWorld world) {
    NetService* service = nullptr;
    std::shared_ptr<const NetRegistry> registry;
    RollingBack rollingBack;
    std::vector<bool> rollbackComponents, rollbackResources;
    bool rollsBack = false;
    bool swappedIn = false;
    NetJoin join = NetJoin::Automatic;
    std::optional<IdRange> givenRange;
    std::optional<std::string> fingerprint;
    (void)world.Read<NetWorldLink>([&](const NetWorldLink& link) {
        service = link.service;
        registry = link.registry;
        rollsBack = link.rollsBack;
        rollbackComponents = link.rollbackComponents;
        rollbackResources = link.rollbackResources;
        rollingBack.depth = link.rollbackDepth;
        swappedIn = link.swappedIn;
        join = link.join;
        givenRange = link.idRange;
        fingerprint = link.fingerprint;
    });
    // A client World built aside takes nothing from the connection (revision 2, 2.1a).
    if (!swappedIn) return {};
    rollingBack.components = &rollbackComponents;
    rollingBack.resources = &rollbackResources;
    std::vector<Kernel::EntityId> alive;
    if (rollsBack) alive = world.Entities();
    rollingBack.alive = &alive;
    const RollingBack* rolling = rollsBack ? &rollingBack : nullptr;
    ClientSession* client = service != nullptr ? service->Client() : nullptr;
    Connection* connection = client != nullptr && client->State() != ClientState::Disconnected ? client->Transport() : nullptr;
    if (connection == nullptr || !registry) {
        // No connection: no Placed entity receives, and the client messages that waited for a server World to mirror
        // are not sent.
        (void)world.Modify<NetReplicaState>([service](NetReplicaState& kept) {
            kept.receiving.clear();
            kept.hiddenPlaced.clear();
            kept.clientMessagesUnsent += kept.waitingClientMessages.size();
            if (service != nullptr) {
                for (std::size_t i = 0; i < kept.waitingClientMessages.size(); ++i) service->ReleaseClientMessage();
            }
            kept.waitingClientMessages.clear();
        });
        return MarkNotReceivingAll(world, {});
    }
    NetReplicaState state;
    (void)world.Modify<NetReplicaState>([&](NetReplicaState& kept) { state = std::move(kept); });
    const bool wasMirroring = state.generation.has_value();

    SystemResult result;
    // The structure channel, in order: structure updates are applied as they come; the server World the connection
    // meets tells of itself on it (ServerWorld, after the last structure of the one before).
    while (auto message = connection->Pop(kStructureChannel)) {
        NetReader reader(*message);
        std::uint8_t kind = 0;
        if (!reader.Value(kind)) {
            Drop(state, ReplicaDrop::Malformed);
            continue;
        }
        if (kind == static_cast<std::uint8_t>(Kind::ServerWorld)) {
            std::uint32_t generation = 0, epoch = 0;
            if (!reader.Value(generation) || !reader.Value(epoch) || reader.Remaining() != 0) {
                Drop(state, ReplicaDrop::Malformed);
                continue;
            }
            // Only a newer one moves the connection on (2.2). A client World that mirrors one is told of each newer
            // one (Q5: it is to be replaced); one that mirrors none asks for it instead (the join below).
            if (client->Announce(generation) && state.generation && generation > *state.generation) {
                state.replacedGenerations.push_back(generation);
            }
            continue;
        }
        if (kind != static_cast<std::uint8_t>(Kind::Structure)) {
            Drop(state, ReplicaDrop::Malformed);
            continue;
        }
        if (!Current(state, reader)) continue;
        if (result = ApplyStructure(world, *registry, state, reader, rolling); !result) break;
    }

    AskForServerWorld(world, *registry, state, *client, *connection, join, givenRange, fingerprint);
    // A server World's refusal of a resync (2.7), on the confirmations' channel: told to the client World that asked
    // (NotifyReplica). Nothing else comes on it from the server.
    while (auto message = connection->Pop(kConfirmChannel)) {
        NetReader reader(*message);
        std::uint8_t kind = 0, reason = 0;
        std::uint32_t generation = 0, epoch = 0;
        std::string detail;
        if (!reader.Value(kind) || kind != static_cast<std::uint8_t>(Kind::ResyncRefused) || !reader.Value(generation) ||
            !reader.Value(epoch) || !reader.Value(reason) || !ReadText(reader, detail) || reader.Remaining() != 0 ||
            reason < static_cast<std::uint8_t>(DisconnectReason::Closed) || reason > static_cast<std::uint8_t>(DisconnectReason::Refused)) {
            Drop(state, ReplicaDrop::Malformed);
            continue;
        }
        // Another client World's (an earlier one on this connection), or an answer to an earlier ask of this one.
        if (epoch != state.epoch) {
            Drop(state, ReplicaDrop::StaleEpoch);
            continue;
        }
        if (state.generation || state.askedGeneration != generation) {
            Drop(state, ReplicaDrop::StaleGeneration);
            continue;
        }
        state.refusals.push_back(ServerWorldRefused{generation, static_cast<DisconnectReason>(reason), std::move(detail)});
    }
    // What came on a channel the server does not send on (the net Module's inputs, a product channel of the client's
    // way): not the server's; read so it does not fill the channel, and counted.
    while (connection->Pop(kInputsChannel)) Drop(state, ReplicaDrop::Malformed);
    // The product's channels from the server: server messages, each kept until the structure it needs is applied
    // (NT-12 (4)), and connection-scoped ones. One on another channel than its registration's is not the server's
    // (Malformed).
    const std::vector<NetChannel>& channels = service->Options().channels;
    for (std::size_t c = 0; c < channels.size() && result; ++c) {
        const std::size_t index = kFirstProductChannel + c;
        if (channels[c].direction == ChannelDirection::ClientToServer) {
            while (connection->Pop(index)) Drop(state, ReplicaDrop::Malformed);
            continue;
        }
        while (auto message = connection->Pop(index)) {
            NetReader reader(*message);
            std::uint8_t kind = 0;
            if (!reader.Value(kind)) {
                Drop(state, ReplicaDrop::Malformed);
                continue;
            }
            if (kind == static_cast<std::uint8_t>(Kind::ConnectionMessage)) {
                // The connection's (2.3): handed out by this World, whichever server World it mirrors, if any.
                std::uint32_t generation = 0, epoch = 0, length = 0;
                std::uint16_t wire = 0;
                std::span<const std::byte> bytes;
                // Read with the Product's table, not this World's registrations (both ends' tables are the same:
                // the transport hash).
                const auto& table = service->ConnectionMessages();
                if (!reader.Value(generation) || !reader.Value(epoch) || !reader.Value(wire) || !reader.Value(length) ||
                    !reader.Bytes(length, bytes) || reader.Remaining() != 0 || wire >= table.size() ||
                    service->ChannelIndex(table[wire]->channel) != std::optional<std::size_t>(index)) {
                    Drop(state, ReplicaDrop::Malformed);
                    continue;
                }
                ++state.serverMessagesReceived;
                state.connectionMessages.push_back({wire, generation, std::vector<std::byte>(bytes.begin(), bytes.end())});
                continue;
            }
            if (kind != static_cast<std::uint8_t>(Kind::ServerMessage)) {
                Drop(state, ReplicaDrop::Malformed);
                continue;
            }
            if (!Current(state, reader)) continue;
            std::uint16_t wire = 0;
            std::uint32_t structureTick = 0, length = 0;
            std::span<const std::byte> bytes;
            if (!reader.Value(wire) || !reader.Value(structureTick) || !reader.Value(length) || !reader.Bytes(length, bytes) ||
                wire >= registry->messages.size() || registry->messages[wire]->channelIndex != index) {
                Drop(state, ReplicaDrop::Malformed);
                continue;
            }
            ++state.serverMessagesReceived;
            state.heldMessages.push_back(
                {StructureFromWire(structureTick), {wire, std::vector<std::byte>(bytes.begin(), bytes.end())}});
        }
    }
    // A server message is handed out once the structure tick it needs is applied (C-MS1).
    for (auto it = state.heldMessages.begin(); it != state.heldMessages.end();) {
        if (!StructureApplied(it->requiredStructure, state.appliedStructureTick)) {
            ++it;
            continue;
        }
        state.readyMessages.push_back(std::move(it->message));
        it = state.heldMessages.erase(it);
    }
    while (auto message = connection->Pop(kValuesChannel)) {
        NetReader reader(*message);
        std::uint8_t kind = 0;
        NetReplicaState::Part part;
        if (!reader.Value(kind) || kind != static_cast<std::uint8_t>(Kind::Values)) {
            Drop(state, ReplicaDrop::Malformed);
            continue;
        }
        if (!Current(state, reader)) continue;
        std::span<const std::byte> rest;
        std::uint32_t structureTick = 0;
        if (!reader.Value(part.tick) || !reader.Value(structureTick) || !reader.Value(part.part) ||
            !reader.Value(part.partCount) || part.partCount == 0 || !reader.Bytes(reader.Remaining(), rest)) {
            Drop(state, ReplicaDrop::Malformed);
            continue;
        }
        part.requiredStructure = StructureFromWire(structureTick);
        part.entries.assign(rest.begin(), rest.end());
        ++state.valuePartsReceived;
        state.pendingValues.push_back(std::move(part));
    }

    // Values whose structure is applied, oldest tick first; the others wait.
    std::stable_sort(state.pendingValues.begin(), state.pendingValues.end(),
                     [](const auto& a, const auto& b) { return a.tick < b.tick; });
    std::vector<std::pair<std::uint32_t, std::uint16_t>> confirmations;
    std::vector<NetReplicaState::Part> waiting;
    for (NetReplicaState::Part& part : state.pendingValues) {
        if (!result || !StructureApplied(part.requiredStructure, state.appliedStructureTick)) {
            waiting.push_back(std::move(part));
            continue;
        }
        // A part that cannot be read whole is not applied and not confirmed: the server sends its values again.
        if (!ReadableValuePart(*registry, part.entries)) {
            Drop(state, ReplicaDrop::Malformed);
            continue;
        }
        if (result = ApplyValues(world, *registry, state, part, rolling); !result) continue;
        ++state.valuePartsProcessed;
        state.maxAppliedTick = std::max(state.maxAppliedTick, part.tick);
        auto& tick = state.ticks[part.tick];
        tick.count = part.partCount;
        ++tick.received;
        confirmations.emplace_back(part.tick, part.part);
    }
    state.pendingValues = std::move(waiting);
    // D-7: a tick whose value parts are all processed (each needed its structure applied first).
    for (auto it = state.ticks.begin(); it != state.ticks.end();) {
        if (it->second.received >= it->second.count) {
            if (!state.latestConfirmed || it->first > *state.latestConfirmed) state.latestConfirmed = it->first;
            ++state.confirmedTicks;
            it = state.ticks.erase(it);
        } else if (state.latestConfirmed && it->first + kPendingTicks < *state.latestConfirmed) {
            it = state.ticks.erase(it);
        } else {
            ++it;
        }
    }
    if (rolling != nullptr) {
        // K3: the confirmed point (D-7: every value part of C processed, the structure they need applied; it falls
        // only on ticks the server sent values for) goes to the rollback Module.
        if (state.latestConfirmed && state.inboxConfirmed != state.latestConfirmed) {
            const std::uint64_t point = *state.latestConfirmed;
            Inbox(world, [point](Rollback::RollbackInbox& inbox) { inbox.ConfirmedThrough(point); });
            state.inboxConfirmed = state.latestConfirmed;
        }
    }
    // The confirmation: only after the parts were processed (written into the World).
    if (!confirmations.empty()) {
        std::vector<std::byte> body;
        NetWriter writer(body);
        Head(writer, Kind::Confirm, *state.generation, state.epoch);
        writer.Value(static_cast<std::uint32_t>(confirmations.size()));
        for (const auto& [tick, index] : confirmations) {
            writer.Value(tick);
            writer.Value(index);
        }
        (void)connection->Send(kConfirmChannel, body);
        state.confirmationsSent += confirmations.size();
    }
    // After the confirmations (the server takes the cursors the parts moved on first, then drops the ones asked for).
    if (!state.diffResets.empty()) {
        std::vector<std::byte> body;
        NetWriter writer(body);
        Head(writer, Kind::DiffReset, *state.generation, state.epoch);
        writer.Value(static_cast<std::uint32_t>(state.diffResets.size()));
        for (const auto& [entity, wire] : state.diffResets) {
            writer.Value(entity);
            writer.Value(wire);
        }
        (void)connection->Send(kConfirmChannel, body);
        state.diffResetsSent += state.diffResets.size();
        state.diffResets.clear();
    }
    if (rolling != nullptr) PruneKept(state, *rolling);
    // The client messages written before this World mirrored a server World, in order, now that it does.
    if (state.generation && !state.waitingClientMessages.empty()) {
        for (const WaitingClientMessage& message : state.waitingClientMessages) {
            SendMirroredClientMessage(*connection, *registry, state, message.wire, message.bytes);
            service->ReleaseClientMessage();
        }
        state.waitingClientMessages.clear();
    }
    // A client World that came to mirror a server World after the connection was told of a newer one (a join the
    // author named): told now, as one that mirrored it before.
    if (!wasMirroring && state.generation && client->Announced() > *state.generation &&
        (state.replacedGenerations.empty() || state.replacedGenerations.back() != client->Announced())) {
        state.replacedGenerations.push_back(client->Announced());
    }
    if (result) result = MarkNotReceivingAll(world, state.receiving);
    (void)world.Modify<NetReplicaState>([&](NetReplicaState& kept) { kept = std::move(state); });
    return result;
}

SystemResult WriteWaiting(ReplicaWorld world) {
    const auto waits = world.Read<NetReplicaState>(
        [](const NetReplicaState& kept) { return !kept.waitingDirect.empty() || !kept.waitingRelationships.empty(); });
    if (!waits || !waits->value_or(false)) return {};
    std::shared_ptr<const NetRegistry> registry;
    std::vector<bool> rollbackComponents;
    (void)world.Read<NetWorldLink>([&](const NetWorldLink& link) {
        registry = link.registry;
        rollbackComponents = link.rollbackComponents;
    });
    const std::vector<Kernel::EntityId> alive = world.Entities();
    RollingBack rolling;
    rolling.components = &rollbackComponents;
    rolling.alive = &alive;
    const std::uint64_t now = world.Read<WorldTime::Tick>([](const WorldTime::Tick& t) { return t.value; })->value_or(0);
    NetReplicaState state;
    (void)world.Modify<NetReplicaState>([&](NetReplicaState& kept) { state = std::move(kept); });
    SystemResult result;
    // The rollback has decided at the confirmed point handed to it, unless the point is ahead of this World's step: it
    // decides at that one only once the step has run.
    const auto decidedSince = [&state, now](const std::uint32_t tick) {
        return state.inboxConfirmed && *state.inboxConfirmed >= tick && *state.inboxConfirmed <= now;
    };
    // The values of components that do not roll back, for entities a rollback has put back since.
    for (auto it = state.waitingDirect.begin(); it != state.waitingDirect.end();) {
        const NetReplicaState::WaitingDirect& direct = it->second;
        if (!rolling.Alive(it->first) || (direct.notBefore != 0 && !decidedSince(direct.notBefore))) {
            ++it;
            continue;
        }
        if (direct.whole) {
            // The spawn's set is whole: a component that does not roll back and is not in it is taken off.
            for (std::uint16_t wire = 0; wire < registry->components.size(); ++wire) {
                if (rolling.Component(wire) || state.waitingRelationships.count({it->first, wire}) != 0) continue;
                const bool carried = std::any_of(direct.values.begin(), direct.values.end(),
                                                 [wire](const auto& value) { return value.first == wire; });
                if (!carried) (void)registry->components[wire]->remove(world, it->first);
            }
        }
        for (const auto& [wire, bytes] : direct.values) {
            if (registry->components[wire]->apply(world, it->first, bytes, ApplyMode::Set) == ApplyOutcome::Failed) {
                result = Base::Err(Kernel::KernelError(Kernel::KernelErrorCode::SystemFailed, "the net Module could not apply a value"));
            }
        }
        it = state.waitingDirect.erase(it);
    }
    // The relationships' sources that waited, once the source and its target are in the World as the server means
    // them (net-relationship declaration 6.4).
    for (auto it = state.waitingRelationships.begin(); it != state.waitingRelationships.end();) {
        const Kernel::EntityId entity = it->first.first;
        const std::uint16_t wire = it->first.second;
        const std::optional<Kernel::EntityId> target = registry->components[wire]->source->targetOfBytes(it->second);
        if (target && SourceWaits(state, rolling, entity, *target)) {
            ++it;
            continue;
        }
        if (!target) {
            Drop(state, ReplicaDrop::Malformed);
        } else if (SystemResult written = WriteSource(world, *registry, state, entity, wire, it->second, ApplyMode::Set, alive); !written) {
            result = written;
        }
        it = state.waitingRelationships.erase(it);
    }
    (void)world.Modify<NetReplicaState>([&](NetReplicaState& kept) { kept = std::move(state); });
    return result;
}

SystemResult NotifyReplica(Kernel::ResMut<NetReplicaState> state, Kernel::MessageWriter<ServerWorldReplaced> replaced,
                           Kernel::MessageWriter<ServerWorldRefused> refused) {
    if (state.Read().replacedGenerations.empty() && state.Read().refusals.empty()) return {};
    for (const std::uint32_t generation : state->replacedGenerations) replaced.Send(ServerWorldReplaced{generation});
    state->replacedGenerations.clear();
    for (ServerWorldRefused& refusal : state->refusals) refused.Send(std::move(refusal));
    state->refusals.clear();
    return {};
}

void CollectServerMessage(const NetWorldLink& link, OutgoingServerMessage out, NetOutbox& outbox) {
    // For the Peers ready now (Q3 = A): held by the World until ReplicateOut sends it, and counted on their connections
    // while the World is in its place, so what it still holds when the next one takes its place is lost (2.6). The
    // others are not sent it, now or later; ReplicateOut counts it withheld for them.
    NetService* service = link.service;
    const ServerHost* server = service != nullptr ? service->Server() : nullptr;
    if (server != nullptr && link.swappedIn) {
        for (const auto& [connectionId, peer] : link.peers) {
            if (out.recipient && *out.recipient != peer) continue;
            if (!Detail::ReadyFor(*server, connectionId, link.generation)) continue;
            out.readyConnections.push_back({connectionId, server->EpochOf(connectionId)});
            service->HoldServerMessage(connectionId);
        }
    }
    outbox.messages.push_back(std::move(out));
}

void SendConnectionMessage(const NetWorldLink& link, const ConnectionMessageEntryBase& entry, const std::uint16_t wire,
                           const std::optional<Kernel::EntityId> recipient, const std::vector<std::byte>& bytes) {
    NetService* service = link.service;
    if (service == nullptr) return;
    // A connection-scoped message from a World not in its place: no connection is its (2.1a); counted, not sent.
    if (!link.swappedIn) {
        service->CountConnectionMessageBeforeSwap();
        return;
    }
    ServerHost* server = service->Server();
    const std::optional<std::size_t> channel = service->ChannelIndex(entry.channel);
    if (server == nullptr || !channel) return;
    std::vector<std::byte> body;
    NetWriter writer(body);
    Head(writer, Kind::ConnectionMessage, link.generation, 0);
    writer.Value(wire);
    writer.Value(static_cast<std::uint32_t>(bytes.size()));
    writer.Bytes(bytes);
    // Sent now to the connections it is for, whatever World their client runs (2.3).
    for (const auto& [connectionId, peer] : link.peers) {
        if (recipient && *recipient != peer) continue;
        Connection* connection = server->Find(connectionId);
        if (connection != nullptr && !connection->Send(*channel, body)) service->CountConnectionMessageRejected(connectionId);
    }
}

} // namespace Detail
} // namespace GYO::Engine::Net

namespace GYO::Engine::Net::Detail {

// Server, Main/First after ReceiveNet: each Peer's input messages (the inputs' channel) into its buffers, within the
// window of the server's tick.
SystemResult ReceiveInputs(ReplicaWorld world) {
    NetService* service = nullptr;
    std::shared_ptr<const NetRegistry> registry;
    std::map<std::uint32_t, Kernel::EntityId> peers;
    std::uint32_t worldGeneration = 0;
    bool swappedIn = false;
    (void)world.Read<NetWorldLink>([&](const NetWorldLink& link) {
        service = link.service;
        registry = link.registry;
        peers = link.peers;
        worldGeneration = link.generation;
        swappedIn = link.swappedIn;
    });
    ServerHost* server = service != nullptr ? service->Server() : nullptr;
    if (!swappedIn || server == nullptr || !registry) return {};
    const auto tick = static_cast<std::uint32_t>(
        world.Read<WorldTime::Tick>([](const WorldTime::Tick& t) { return t.value; })->value_or(0));
    for (const auto& [connectionId, peer] : peers) {
        Connection* connection = server->Find(connectionId);
        if (connection == nullptr) continue;
        for (const auto& input : registry->inputs) input->ensure(world, peer);
        std::uint32_t ledgerEpoch = 0;
        (void)world.Read<PeerLedger>(peer, [&](const PeerLedger& ledger) { ledgerEpoch = ledger.epoch; });
        // What cannot be read, or is of another server World or client World, is dropped and counted on the Peer
        // (D-12, D-4).
        std::array<std::uint64_t, kReplicaDropCount> dropped{};
        while (auto message = connection->Pop(kInputsChannel)) {
            NetReader reader(*message);
            std::uint8_t kind = 0;
            std::uint32_t generation = 0, epoch = 0;
            std::uint16_t wire = 0;
            if (!reader.Value(kind) || kind != static_cast<std::uint8_t>(Kind::Inputs) || !reader.Value(generation) ||
                !reader.Value(epoch)) {
                ++dropped[static_cast<std::size_t>(ReplicaDrop::Malformed)];
                continue;
            }
            if (generation != worldGeneration) {
                ++dropped[static_cast<std::size_t>(ReplicaDrop::StaleGeneration)];
                continue;
            }
            // Of another client World than the one the Peer's ledger is for (revision 2, 2.8).
            if (epoch != ledgerEpoch) {
                ++dropped[static_cast<std::size_t>(ReplicaDrop::StaleEpoch)];
                continue;
            }
            if (!reader.Value(wire) || wire >= registry->inputs.size()) {
                ++dropped[static_cast<std::size_t>(ReplicaDrop::Malformed)];
                continue;
            }
            if (!registry->inputs[wire]->fill(world, peer, reader, tick)) ++dropped[static_cast<std::size_t>(ReplicaDrop::Malformed)];
        }
        if (dropped != std::array<std::uint64_t, kReplicaDropCount>{}) {
            (void)world.Modify<PeerLedger>(peer, [&](PeerLedger& ledger) {
                for (std::size_t i = 0; i < kReplicaDropCount; ++i) ledger.drops[i] += dropped[i];
            });
        }
    }
    return {};
}

// Server, Main/First after ReceiveNet: each Peer's client messages (the product's channels from the client), kept by
// wire id for DeliverClientMessages in this frame's PreUpdate; what cannot be read, is of another kind, server World or
// another client epoch than the Peer's ledger is dropped and counted on the Peer (a client World sends once it mirrors
// a server World, so after its Resync was read: one of a newer epoch is no client World's). The payloads
// DeliverClientMessages could not decode last frame are counted here.
SystemResult ReceiveClientMessages(ReplicaWorld world) {
    NetService* service = nullptr;
    std::shared_ptr<const NetRegistry> registry;
    std::map<std::uint32_t, Kernel::EntityId> peers;
    std::uint32_t worldGeneration = 0;
    bool swappedIn = false;
    (void)world.Read<NetWorldLink>([&](const NetWorldLink& link) {
        service = link.service;
        registry = link.registry;
        peers = link.peers;
        worldGeneration = link.generation;
        swappedIn = link.swappedIn;
    });
    ServerHost* server = service != nullptr ? service->Server() : nullptr;
    if (!swappedIn || server == nullptr || !registry) return {};
    std::map<Kernel::EntityId, std::uint64_t> undecoded;
    (void)world.Modify<NetInbox>([&](NetInbox& box) {
        undecoded.swap(box.undecoded);
        if (box.byWire.size() < registry->clientMessages.size()) box.byWire.resize(registry->clientMessages.size());
    });
    const std::vector<NetChannel>& channels = service->Options().channels;
    for (const auto& [connectionId, peer] : peers) {
        Connection* connection = server->Find(connectionId);
        std::uint64_t userId = 0;
        (void)world.Read<Peer>(peer, [&](const Peer& kept) { userId = kept.userId; });
        std::array<std::uint64_t, kReplicaDropCount> dropped{};
        if (const auto found = undecoded.find(peer); found != undecoded.end()) {
            dropped[static_cast<std::size_t>(ReplicaDrop::Malformed)] += found->second;
        }
        std::uint32_t epoch = 0;
        (void)world.Read<PeerLedger>(peer, [&](const PeerLedger& ledger) { epoch = ledger.epoch; });
        std::uint64_t received = 0;
        std::vector<std::pair<std::uint16_t, IncomingClientMessage>> taken;
        // What came on a channel the client does not send on (the net Module's server-to-client ones, a product channel
        // of that way): not the client's; read so it does not fill the channel, and counted.
        if (connection != nullptr) {
            for (const std::size_t index : {kStructureChannel, kValuesChannel}) {
                while (connection->Pop(index)) ++dropped[static_cast<std::size_t>(ReplicaDrop::Malformed)];
            }
        }
        for (std::size_t c = 0; c < channels.size() && connection != nullptr; ++c) {
            const std::size_t index = kFirstProductChannel + c;
            if (channels[c].direction == ChannelDirection::ServerToClient) {
                while (connection->Pop(index)) ++dropped[static_cast<std::size_t>(ReplicaDrop::Malformed)];
                continue;
            }
            while (auto message = connection->Pop(index)) {
                NetReader reader(*message);
                std::uint8_t kind = 0;
                std::uint32_t generation = 0, messageEpoch = 0;
                std::uint16_t wire = 0;
                if (!reader.Value(kind) || kind != static_cast<std::uint8_t>(Kind::ClientMessage) || !reader.Value(generation) ||
                    !reader.Value(messageEpoch) || !reader.Value(wire) || wire >= registry->clientMessages.size() ||
                    registry->clientMessages[wire]->channelIndex != index) {
                    ++dropped[static_cast<std::size_t>(ReplicaDrop::Malformed)];
                    continue;
                }
                if (generation != worldGeneration) {
                    ++dropped[static_cast<std::size_t>(ReplicaDrop::StaleGeneration)];
                    continue;
                }
                if (messageEpoch != epoch) {
                    ++dropped[static_cast<std::size_t>(ReplicaDrop::StaleEpoch)];
                    continue;
                }
                std::span<const std::byte> bytes;
                (void)reader.Bytes(reader.Remaining(), bytes);
                taken.emplace_back(wire, IncomingClientMessage{peer, userId, std::vector<std::byte>(bytes.begin(), bytes.end())});
                ++received;
            }
        }
        if (!taken.empty()) {
            (void)world.Modify<NetInbox>([&](NetInbox& box) {
                for (auto& [wire, message] : taken) box.byWire[wire].push_back(std::move(message));
            });
        }
        if (received == 0 && dropped == std::array<std::uint64_t, kReplicaDropCount>{}) continue;
        (void)world.Modify<PeerLedger>(peer, [&](PeerLedger& ledger) {
            ledger.clientMessagesReceived += received;
            for (std::size_t i = 0; i < kReplicaDropCount; ++i) ledger.drops[i] += dropped[i];
        });
    }
    return {};
}

void SendClientMessage(const NetWorldLink& link, NetReplicaState& state, const std::uint16_t wire, std::span<const std::byte> bytes) {
    // A client World built aside has no connection (2.1a).
    Connection* connection = link.swappedIn ? UplinkOf(link.service, link.clientPeer) : nullptr;
    if (connection == nullptr) {
        ++state.clientMessagesUnsent;
        return;
    }
    // The World generation gate: a client World sends nothing before it mirrors a server World; what it writes before
    // waits, in order, and goes with the generation it mirrors (ApplyReplication).
    if (!state.generation) {
        state.waitingClientMessages.push_back(WaitingClientMessage{wire, std::vector<std::byte>(bytes.begin(), bytes.end())});
        link.service->HoldClientMessage();
        return;
    }
    SendMirroredClientMessage(*connection, *link.registry, state, wire, bytes);
}

// Client, Main/Last before SendNet: once a tick, each input's last slots of its own Peer, Unreliable.
SystemResult SendInputs(ReplicaWorld world) {
    NetService* service = nullptr;
    std::shared_ptr<const NetRegistry> registry;
    Kernel::EntityId peer = 0;
    bool swappedIn = false;
    (void)world.Read<NetWorldLink>([&](const NetWorldLink& link) {
        service = link.service;
        registry = link.registry;
        peer = link.clientPeer;
        swappedIn = link.swappedIn;
    });
    if (!swappedIn || !registry) return {};
    // One message a tick (D-11).
    const std::uint64_t tick = world.Read<WorldTime::Tick>([](const WorldTime::Tick& t) { return t.value; })->value_or(0);
    bool due = false;
    Connection* connection = UplinkOf(service, peer);
    std::uint32_t generation = 0, epoch = 0;
    (void)world.Modify<NetReplicaState>([&](NetReplicaState& state) {
        // The World generation gate: no input before this World mirrors a server World (the server counts the ticks
        // it has none for).
        if (connection == nullptr || !state.generation) return;
        due = !state.lastInputTick || *state.lastInputTick != tick;
        state.lastInputTick = tick;
        generation = *state.generation;
        epoch = state.epoch;
    });
    if (!due) return {};
    for (const auto& entry : registry->inputs) {
        std::vector<std::byte> body;
        NetWriter writer(body);
        Head(writer, Kind::Inputs, generation, epoch);
        writer.Value(entry->wire);
        if (entry->encodeRecent(world, peer, writer)) (void)connection->Send(kInputsChannel, body);
    }
    return {};
}

bool TellServerWorld(Connection& connection, const std::uint32_t generation) {
    std::vector<std::byte> body;
    NetWriter writer(body);
    Head(writer, Kind::ServerWorld, generation, 0);
    return static_cast<bool>(connection.Send(kStructureChannel, body));
}

SystemResult TakeJoin(Kernel::MessageReader<JoinServerWorld> join, Kernel::ResMut<NetReplicaState> state) {
    const std::vector<const JoinServerWorld*> asked = join.Read();
    if (asked.empty()) return {};
    // The last one written this frame; ignored by a World that mirrors one (SendJoin, ApplyReplication).
    state->joinRequested = asked.back()->generation;
    return {};
}

SystemResult SendJoin(ReplicaWorld world) {
    NetService* service = nullptr;
    std::shared_ptr<const NetRegistry> registry;
    bool swappedIn = false;
    NetJoin join = NetJoin::Automatic;
    std::optional<IdRange> givenRange;
    std::optional<std::string> fingerprint;
    (void)world.Read<NetWorldLink>([&](const NetWorldLink& link) {
        service = link.service;
        registry = link.registry;
        swappedIn = link.swappedIn;
        join = link.join;
        givenRange = link.idRange;
        fingerprint = link.fingerprint;
    });
    if (!swappedIn || !registry || join != NetJoin::Manual) return {};
    ClientSession* client = service != nullptr ? service->Client() : nullptr;
    Connection* connection = client != nullptr && client->State() != ClientState::Disconnected ? client->Transport() : nullptr;
    if (connection == nullptr) return {};
    NetReplicaState state;
    bool asked = false;
    (void)world.Modify<NetReplicaState>([&](NetReplicaState& kept) {
        asked = kept.joinRequested.has_value() && !kept.generation;
        if (asked) state = std::move(kept);
    });
    if (!asked) return {};
    AskForServerWorld(world, *registry, state, *client, *connection, join, givenRange, fingerprint);
    (void)world.Modify<NetReplicaState>([&](NetReplicaState& kept) { kept = std::move(state); });
    return {};
}

} // namespace GYO::Engine::Net::Detail

namespace GYO::Engine::Net::Detail {

// Client, Main/Last before SendInputs: the clock sync (D-9; the formulas at ClockSync). The wall clock is read only
// here, in the IO layer, and never written into decision data: what changes the World is Tick (through the time
// Module's JumpFixedSteps) and TimeSyncScale.
SystemResult SyncClock(Kernel::ExclusiveWorld<Kernel::Writes<WorldTime::Tick, WorldTime::FixedTime, WorldTime::TimeSyncScale>> world) {
    NetService* service = nullptr;
    bool swappedIn = false;
    (void)world.Read<NetWorldLink>([&](const NetWorldLink& link) {
        service = link.service;
        swappedIn = link.swappedIn;
    });
    if (!swappedIn) return {};
    // The server World this client World mirrors (revision 2, 2.8): only its stamps say where the Match's time is.
    const std::optional<std::uint32_t> mirrored =
        world.Read<NetReplicaState>([](const NetReplicaState& state) { return state.generation; })->value_or(std::nullopt);
    ClientSession* client = service != nullptr ? service->Client() : nullptr;
    const bool connected = client != nullptr &&
                           (client->State() == ClientState::Connected || client->State() == ClientState::Interrupted);
    ClockSync sync;
    (void)world.Modify<ClockSync>([&](ClockSync& kept) { sync = kept; });
    double scale = 1.0;
    const Connection* connection = connected ? client->Transport() : nullptr;
    // The newest stamp of that server World; a newer World's stamp moves nothing (the offset kept goes on).
    const std::optional<Stamp> stamp = connection != nullptr ? connection->RemoteStamp() : std::nullopt;
    const bool ownStamp = stamp && mirrored && stamp->worldGeneration == *mirrored;
    if (connection == nullptr || !mirrored || connection->RttSamples() < sync.settings.handshakeSamples || (!ownStamp && !sync.haveOffset)) {
        // Not connected, mirroring no server World, before the handshake's RTT samples (an estimate made without the
        // RTT is short by half of it, and the inputs sent on it come late), or no stamp of its server World yet:
        // nothing is estimated; the first sync after it jumps.
        sync.synced = false;
        sync.consecutive = 0;
        sync.haveOffset = false;
    } else {
        const auto fixed = world.Read<WorldTime::FixedTime>([](const WorldTime::FixedTime& t) { return t; })->value_or(WorldTime::FixedTime{});
        const auto step = static_cast<double>(fixed.accumulator.Step());
        const auto overstep = static_cast<double>(fixed.accumulator.Overstep());
        const auto tick = static_cast<double>(world.Read<WorldTime::Tick>([](const WorldTime::Tick& t) { return t.value; })->value_or(0));
        const NetTime now = service->Now();
        const std::uint32_t base = ownStamp ? stamp->tick : sync.lastStampTick;
        const NetTime at = ownStamp ? connection->RemoteStampAt() : sync.lastStampAt;
        const auto rtt = static_cast<double>(connection->SmoothedRtt().count());
        const auto jitter = static_cast<double>(connection->Jitter().count());
        // A newer packet of its server World updates the smoothed offset between the Match's ticks and the local clock.
        if (ownStamp && (!sync.haveOffset || base != sync.lastStampTick || at != sync.lastStampAt)) {
            const double raw = static_cast<double>(base) + rtt / 2.0 / step - static_cast<double>(at.count()) / step;
            const double jitterMs = jitter / 1e6;
            const double position = std::clamp((jitterMs - sync.settings.lowJitterMs) / (sync.settings.highJitterMs - sync.settings.lowJitterMs), 0.0, 1.0);
            const double alpha = sync.settings.maxAlpha - position * (sync.settings.maxAlpha - sync.settings.minAlpha);
            sync.offset = sync.haveOffset ? sync.offset + alpha * (raw - sync.offset) : raw;
            sync.haveOffset = true;
            sync.lastStampTick = base;
            sync.lastStampAt = at;
        }
        const double remote = static_cast<double>(now.count()) / step + sync.offset;
        const double target = remote + (rtt / 2.0 + sync.settings.jitterMultiple * jitter) / step + sync.settings.marginTicks;
        const double error = target - (tick + overstep / step);
        sync.lastTarget = target;
        sync.lastError = error;
        sync.remoteTick = remote;
        sync.rttTicks = rtt / step;
        sync.jitterTicks = jitter / step;
        if (WorldTime::FixedStepSkipped(fixed)) {
            // This frame's time was not stepped (the World generating, or its own condition): its Tick does not follow
            // the time, so it is not in sync and is not moved; the first frame that steps again jumps.
            sync.synced = false;
            sync.consecutive = 0;
        } else if (!sync.synced || std::abs(error) > sync.settings.snapTicks) {
            const auto k = static_cast<std::int64_t>(std::llround(error));
            if (k != 0) WorldTime::JumpFixedSteps(world, k);
            sync.synced = true;
            sync.consecutive = 0;
            ++sync.jumps;
            sync.lastJump = k;
            sync.lastError = error - static_cast<double>(k);
        } else if (std::abs(error) > sync.settings.deadbandTicks) {
            const bool behind = error > 0.0;
            sync.consecutive = behind == sync.previousBehind ? static_cast<std::uint8_t>(sync.consecutive + 1) : 1;
            sync.previousBehind = behind;
            scale = sync.scale;
            if (sync.consecutive >= sync.settings.consecutive) scale = behind ? sync.settings.speedup : 1.0 / sync.settings.speedup;
        } else {
            sync.consecutive = 0;
        }
    }
    if (scale != sync.scale) ++sync.speedChanges;
    sync.scale = scale;
    (void)world.Modify<WorldTime::TimeSyncScale>([scale](WorldTime::TimeSyncScale& kept) { kept.scale = scale; });
    (void)world.Modify<ClockSync>([&](ClockSync& kept) { kept = sync; });
    return {};
}

} // namespace GYO::Engine::Net::Detail
