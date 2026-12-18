#include "engine/net/NetService.hpp"

#include <algorithm>
#include <string>
#include <utility>

#include "engine/base/Fnv1a.hpp"

#include "engine/net/Replication.hpp"
#include "engine/net/UdpLink.hpp"
#include "engine/time/MonotonicClock.hpp"

namespace GYO::Engine::Net {
namespace {

// The receive buffer: larger than any datagram this protocol sends (the mtu), so a longer one is not ours.
constexpr std::size_t kReceiveBuffer = 2048;
// Datagrams taken per Pump at most, so a flood cannot hold a frame forever; the rest wait for the next frame.
constexpr std::size_t kMaxDatagramsPerPump = 4096;

} // namespace

NetService::NetService(NetProductOptions options, std::shared_ptr<Link> link, const std::uint64_t secret,
                       const std::uint64_t idSeed)
    : options_(std::move(options)), link_(std::move(link)), secret_(secret), idSeed_(idSeed) {
    // The connection-scoped messages by name, whatever order they were registered in: a name is the identity, the
    // place in this order the wire id, and the transport hash takes them in it.
    std::stable_sort(options_.connectionMessages.begin(), options_.connectionMessages.end(),
                     [](const auto& a, const auto& b) { return a->name < b->name; });
}

std::optional<std::size_t> NetService::ChannelIndex(const std::string_view name) const {
    for (std::size_t i = 0; i < options_.channels.size(); ++i) {
        if (options_.channels[i].name == name) return kFirstProductChannel + i;
    }
    return std::nullopt;
}

NetSessionRecord NetService::Session(const std::uint32_t connectionId) const {
    if (options_.role == NetRole::Client) return clientSession_;
    const auto found = sessions_.find(connectionId);
    return found == sessions_.end() ? NetSessionRecord{} : found->second;
}

void NetService::ReleaseServerMessage(const std::uint32_t connectionId) {
    const auto held = heldServerMessages_.find(connectionId);
    if (held != heldServerMessages_.end() && held->second > 0) --held->second;
}

void NetService::AnnounceServerWorld(const std::uint32_t generation) {
    announced_ = generation;
    for (auto& [connectionId, held] : heldServerMessages_) {
        sessions_[connectionId].serverMessagesLost += held;
        held = 0;
    }
}

HandshakeFacts NetService::ConnectionFacts() const {
    HandshakeFacts facts;
    facts.transportHash = TransportHash();
    return facts;
}

void NetService::StartServer() {
    if (options_.role == NetRole::Server && !server_) server_.emplace(options_.session, ConnectionFacts(), secret_, idSeed_, options_.admission);
}

std::uint64_t NetService::TransportHash() const {
    std::string text = "gyo.net.transport/1;";
    for (const NetChannel& channel : options_.channels) {
        text += "pc:" + channel.name + ":" + std::to_string(static_cast<int>(channel.kind)) + ":" +
                std::to_string(static_cast<int>(channel.direction)) + ";";
    }
    for (const auto& message : options_.connectionMessages) {
        text += "conn:" + message->name + ":" + std::to_string(message->version) + ":ch=" + message->channel + ";";
    }
    const ConnectionSettings& transport = options_.session.transport;
    text += "t:" + std::to_string(transport.mtu) + ":" + std::to_string(transport.maxMessageBytes) + ":" +
            std::to_string(transport.reliableWindow) + ";";
    return Base::Fnv1a64(text);
}

NetTime NetService::Now() const {
    if (options_.clock) return options_.clock();
    return NetTime{Time::NowNs()};
}

void NetService::EndClient(const NetTime now) {
    if (!client_) return;
    client_->Close(now);
    if (target_) {
        for (auto& datagram : client_->Collect(now, {})) {
            if (auto sent = link_->Send(target_->endpoint, datagram); !sent) Failed(std::move(sent).error());
        }
    }
    client_.reset();
}

void NetService::SetTarget(const NetConnectTarget* target, const NetTime now, const std::uint32_t epoch) {
    targetEpoch_ = epoch;
    // A new client World in its place: what the one before kept for a server World is gone with it (2.6).
    clientSession_.clientMessagesLost += heldClientMessages_;
    heldClientMessages_ = 0;
    std::optional<Target> wanted;
    if (target != nullptr) {
        // The server of this transport's kind: an address over the UDP socket the Module opened, an Endpoint over a
        // Link the product gave.
        if (const auto* address = std::get_if<OS::SocketAddress>(&target->server); address != nullptr && !options_.link) {
            wanted = Target{UdpLink::ToEndpoint(*address), target->userId, target->token};
        } else if (const auto* endpoint = std::get_if<Endpoint>(&target->server); endpoint != nullptr && options_.link) {
            wanted = Target{*endpoint, target->userId, target->token};
        } else if (!std::holds_alternative<std::monostate>(target->server)) {
            Failed(NetFailure::Make(NetFailureCode::LinkFailed,
                                    options_.link ? "a NetConnectTarget over a given Link names an address, not an Endpoint"
                                                  : "a NetConnectTarget over UDP names an Endpoint, not an address"));
        }
    }
    // A client's UDP socket opens with its first target (a World without one never opens it; net-connect-target 4.5).
    if (wanted && !link_) {
        auto opened = UdpLink::Open(options_.bind);
        if (!opened) {
            Failed(std::move(opened).error());
            wanted.reset();
        } else {
            link_ = std::make_shared<UdpLink>(std::move(*opened));
        }
    }
    const bool live = client_ && client_->State() != ClientState::Disconnected;
    if (wanted && target_ && *wanted == *target_ && live) return;  // the same connection goes on into the new World
    // Not kept: its last datagrams go to the old target now (a live one's Disconnect; one closed just before the
    // replacement still has its Disconnect packets to send), and a new one is opened.
    EndClient(now);
    target_ = std::move(wanted);
    // A client World that connects to nothing closes the socket the Module opened (a Product back in a World that
    // names no server holds no port; it opens again with the next target). A Link the product gave stays its.
    if (!target_) {
        if (!options_.link) link_.reset();
        return;
    }
    // A salt per handshake, larger than the one before (D-8, S2): the IO layer's monotonic time in nanoseconds, or one
    // more than the last when the clock has not moved. Limit: the monotonic clock is comparable only within one
    // process, so a client started again may draw a smaller salt than its previous process; its handshake is then taken
    // as an old one and dropped until the old connection times out (timeoutAfter, 10 s, shorter than the handshake
    // timeout of 15 s).
    lastSalt_ = std::max(lastSalt_ + 1, static_cast<std::uint64_t>(std::max<NetTime::rep>(now.count(), 0)));
    // The epoch of the client World that asked for it goes with the connection (R2).
    client_.emplace(options_.session, ConnectRequest{ConnectionFacts(), target_->userId, target_->token, lastSalt_, targetEpoch_}, now);
}

void NetService::Failed(NetFailure failure) {
    ++linkFailures_;
    lastLinkFailure_ = std::move(failure);
}

void NetService::Pump(const NetTime now) {
    std::vector<std::byte> buffer(kReceiveBuffer);
    // A client's UDP socket opens with its first target (SetTarget): until then nothing can arrive.
    for (std::size_t i = 0; link_ && i < kMaxDatagramsPerPump; ++i) {
        auto received = link_->Receive(buffer);
        if (!received) {
            // A datagram too large was dropped and the next may be fine; any other failure lasts, and this frame's
            // receiving stops (small thing 3: a broken socket is not tried kMaxDatagramsPerPump times a frame).
            const bool tooLarge = received.error().code == NetFailureCode::DatagramTooLarge;
            Failed(std::move(received).error());
            if (tooLarge) continue;
            break;
        }
        if (!received->has_value()) break;
        const auto datagram = std::span<const std::byte>(buffer).first((*received)->size);
        if (server_) {
            server_->Receive((*received)->from, datagram, now);
        } else if (client_) {
            if (!target_ || (*received)->from != target_->endpoint) {
                ++drops_[static_cast<std::size_t>(DropReason::UnknownSource)];
                continue;
            }
            client_->Receive(datagram, now);
        } else {
            ++drops_[static_cast<std::size_t>(DropReason::UnknownSource)];
        }
    }
    if (server_) server_->Update(now);
    if (client_) client_->Update(now);
}

void NetService::Flush(const NetTime now, Stamp stamp) {
    if (!link_) return;  // a client that has had no target: no socket, nothing to send
    if (server_) {
        for (auto& [to, datagram] : server_->Collect(now, stamp)) {
            if (auto sent = link_->Send(to, datagram); !sent) Failed(std::move(sent).error());
        }
    }
    if (client_ && target_) {
        for (auto& datagram : client_->Collect(now, stamp)) {
            if (auto sent = link_->Send(target_->endpoint, datagram); !sent) Failed(std::move(sent).error());
        }
    }
}

void NetService::Close() {
    if (client_) client_->Close(Now());
    // A server closes every open connection (their Disconnect packets go out on the next Flush).
    if (server_) {
        for (const std::uint32_t id : server_->ConnectionIds()) server_->Close(id);
    }
}

std::optional<OS::SocketAddress> NetService::UdpAddress() const {
    if (options_.link || !link_) return std::nullopt;  // a given Link, or a client's socket not opened yet
    const auto* udp = static_cast<const UdpLink*>(link_.get());
    auto address = udp->LocalAddress();
    if (!address) return std::nullopt;
    return *address;
}

bool NetService::Bind(const std::string& world) {
    if (boundWorld_ && *boundWorld_ != world) return false;
    boundWorld_ = world;
    return true;
}

} // namespace GYO::Engine::Net
