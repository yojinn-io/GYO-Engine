#include "object_fps_pvp/world/CarriedWire.hpp"

#include "object_fps_pvp/data/Utf8.hpp"
#include "object_fps_pvp/sim/ItemDefinition.hpp"
#include "object_fps_pvp/world/NetChannels.hpp"

#include "engine/net/Replication.hpp"

#include <algorithm>
#include <limits>
#include <span>
#include <string>
#include <string_view>
#include <utility>

namespace object_fps_pvp::world {

namespace N = GYO::Engine::Net;

namespace {

using Count = std::uint16_t;
static_assert(kMaxCarriedItems <= std::numeric_limits<Count>::max(), "a tree's items are counted in a level's Count");

// Text: its length (u16), then its bytes; a reader refuses one longer than maxBytes.
void WriteText(N::NetWriter& w, const std::string_view text) {
    w.Value(static_cast<std::uint16_t>(text.size()));
    w.Bytes(std::as_bytes(std::span(text.data(), text.size())));
}
bool ReadText(N::NetReader& r, std::string& text, const std::size_t maxBytes) {
    std::uint16_t size = 0;
    std::span<const std::byte> bytes;
    if (!r.Value(size) || size > maxBytes || !r.Bytes(size, bytes)) return false;
    text.assign(reinterpret_cast<const char*>(bytes.data()), bytes.size());
    return true;
}

// A list's length: at most the wire's 65535 entries are written.
template <class T>
std::size_t WriteCount(N::NetWriter& w, const std::vector<T>& list) {
    const std::size_t count = std::min<std::size_t>(list.size(), std::numeric_limits<Count>::max());
    w.Value(static_cast<Count>(count));
    return count;
}

// A tree of items (inventory-i4-data declaration 4.10): a level's length, then each item and the level inside it. At
// most budget items are written, the first in pre-order (the wire's 65535 for a whole tree; the rest cut); budget is
// left less what was written.
void WriteItems(N::NetWriter& w, const std::vector<CarriedItem>& items, std::size_t& budget) {
    std::size_t count = 0;
    for (std::size_t start = 0; count < items.size() && start < budget; ++count) start += 1 + CarriedCount(items[count].contents);
    w.Value(static_cast<Count>(count));
    for (std::size_t i = 0; i < count; ++i) {
        const CarriedItem& item = items[i];
        budget -= 1;
        WriteText(w, item.item);
        WriteText(w, item.slot);
        w.Value(item.rounds);
        w.Value(item.count);
        WriteItems(w, item.contents, budget);
    }
}
void WriteItems(N::NetWriter& w, const std::vector<CarriedItem>& items) {
    std::size_t budget = kMaxCarriedItems;
    WriteItems(w, items, budget);
}
// A tree that goes deeper than kMaxCarriedDepth (depth: this level's, the top 1) or holds more than kMaxCarriedItems
// items in all (read: those of the levels before) is not one the wire carries.
bool ReadItems(N::NetReader& r, std::vector<CarriedItem>& items, const std::uint32_t depth, std::size_t& read) {
    Count count = 0;
    if (!r.Value(count)) return false;
    read += count;
    if (read > kMaxCarriedItems || (count > 0 && depth > kMaxCarriedDepth)) return false;
    items.assign(count, CarriedItem{});
    for (CarriedItem& item : items) {
        if (!ReadText(r, item.item, sim::kMaxItemIdBytes) || !ReadText(r, item.slot, sim::kMaxSlotBytes) || !r.Value(item.rounds) ||
            !r.Value(item.count) || !ReadItems(r, item.contents, depth + 1, read)) {
            return false;
        }
    }
    return true;
}
bool ReadItems(N::NetReader& r, std::vector<CarriedItem>& items) {
    std::size_t read = 0;
    return ReadItems(r, items, 1, read);
}

void WriteRefused(N::NetWriter& w, const std::vector<RefusedEntry>& refused) {
    const std::size_t count = WriteCount(w, refused);
    for (std::size_t i = 0; i < count; ++i) {
        w.Value(refused[i].index);
        WriteText(w, data::Utf8Prefix(refused[i].reason, kMaxRefusalReasonBytes));
    }
}
bool ReadRefused(N::NetReader& r, std::vector<RefusedEntry>& refused) {
    Count count = 0;
    if (!r.Value(count)) return false;
    refused.assign(count, RefusedEntry{});
    for (RefusedEntry& entry : refused) {
        if (!r.Value(entry.index) || !ReadText(r, entry.reason, kMaxRefusalReasonBytes)) return false;
    }
    return true;
}

void WriteReport(N::NetWriter& w, const RoundReport& report) {
    w.Value(static_cast<std::uint8_t>(report.cause));
    w.Value(report.seconds);
    w.Value(report.playersKilled);
    WriteItems(w, report.lost);
}
bool ReadReport(N::NetReader& r, RoundReport& report) {
    std::uint8_t cause = 0;
    if (!r.Value(cause) || cause > static_cast<std::uint8_t>(RoundCause::TimeUp)) return false;  // none is given up at a Match
    report.cause = static_cast<RoundCause>(cause);
    return r.Value(report.seconds) && r.Value(report.playersKilled) && ReadItems(r, report.lost);
}

} // namespace

void WriteCarried(N::NetWriter& writer, const std::vector<CarriedItem>& items) { WriteItems(writer, items); }
bool ReadCarried(N::NetReader& reader, std::vector<CarriedItem>& items) { return ReadItems(reader, items); }

N::Codec<HandInCarried> HandInCarriedCodec() {
    return {[](N::NetWriter& w, const HandInCarried& v) {
                w.Value(v.request);
                WriteItems(w, v.items);
            },
            [](N::NetReader& r, HandInCarried& v) { return r.Value(v.request) && ReadItems(r, v.items); }, 2};
}

N::Codec<WearCarried> WearCarriedCodec() {
    return {[](N::NetWriter& w, const WearCarried& v) { WriteItems(w, v.items); }, [](N::NetReader& r, WearCarried& v) { return ReadItems(r, v.items); }, 1};
}

// The Peer is not on the wire (the recipient's); a Client reads 0. Its encoding is version 1's; a refused entry's index
// is now a place in pre-order, read only with HandInCarried's version 2 (one hand-in: the two ends never mix them).
N::Codec<CarriedReceived> CarriedReceivedCodec() {
    return {[](N::NetWriter& w, const CarriedReceived& v) {
                w.Value(v.request);
                w.Value(v.intact);
                WriteRefused(w, v.refused);
            },
            [](N::NetReader& r, CarriedReceived& v) { return r.Value(v.request) && r.Value(v.intact) && ReadRefused(r, v.refused); }, 1};
}

N::Codec<CarriedOut> CarriedOutCodec() {
    return {[](N::NetWriter& w, const CarriedOut& v) {
                w.Value(v.request);
                WriteRefused(w, v.refused);
                WriteItems(w, v.items);
                w.Value(static_cast<std::uint8_t>(v.result));
                WriteReport(w, v.report);
                w.Value(v.world);
                w.Value(v.counted);
                w.Value(v.goesOn);
            },
            [](N::NetReader& r, CarriedOut& v) {
                std::uint8_t result = 0;
                if (!(r.Value(v.request) && ReadRefused(r, v.refused) && ReadItems(r, v.items) && r.Value(result))) return false;
                if (result > static_cast<std::uint8_t>(RoundResult::Failed)) return false;
                v.result = static_cast<RoundResult>(result);
                return ReadReport(r, v.report) && r.Value(v.world) && r.Value(v.counted) && r.Value(v.goesOn);
            },
            5};
}

// Neither has a field on the wire (LeftMatch's Peer is the recipient's; a Client reads 0).
N::Codec<LeaveMatch> LeaveMatchCodec() {
    return {[](N::NetWriter&, const LeaveMatch&) {}, [](N::NetReader&, LeaveMatch&) { return true; }, 1};
}

N::Codec<LeftMatch> LeftMatchCodec() {
    return {[](N::NetWriter&, const LeftMatch&) {}, [](N::NetReader&, LeftMatch&) { return true; }, 1};
}

void RegisterCarriedWire(GYO::Engine::Orchestration::WorldSetup& setup) {
    K::Registrar& r = setup.Registrar();
    r.Message<HandInCarried>({.name = "HandInCarried"});
    r.Message<CarriedReceived>({.name = "CarriedReceived"});
    r.Message<CarriedOut>({.name = "CarriedOut"});
    r.Message<EndRound>({.name = "EndRound"});
    r.Message<LeaveMatch>({.name = "LeaveMatch"});
    r.Message<LeftMatch>({.name = "LeftMatch"});
    N::NetEntry net(setup);
    // One channel for the whole flow: a hand-in is read before a later leave (NetChannels.hpp).
    const std::string channel(kMatchFlowChannel);
    net.ClientMessage<HandInCarried>("HandInCarried", channel, HandInCarriedCodec());
    net.ServerMessage<CarriedReceived>("CarriedReceived", channel, CarriedReceivedCodec(),
                                       [](const CarriedReceived& m) -> std::optional<K::EntityId> { return m.peer; });
    net.ServerMessage<CarriedOut>("CarriedOut", channel, CarriedOutCodec(),
                                  [](const CarriedOut& m) -> std::optional<K::EntityId> { return m.peer; });
    net.ClientMessage<LeaveMatch>("LeaveMatch", channel, LeaveMatchCodec());
    net.ServerMessage<LeftMatch>("LeftMatch", channel, LeftMatchCodec(),
                                 [](const LeftMatch& m) -> std::optional<K::EntityId> { return m.peer; });
}

} // namespace object_fps_pvp::world
