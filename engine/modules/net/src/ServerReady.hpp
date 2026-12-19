#pragma once

#include <cstdint>

#include "engine/net/ServerHost.hpp"

// The World generation gate at the server, read where PeerReady is told and where server messages are addressed and
// sent. Internal to the net Module.

namespace GYO::Engine::Net::Detail {

// Whether the client World on the connection asked for the server World of this generation and was not refused: its
// Peer is ready, and what this World writes to it is sent.
inline bool ReadyFor(const ServerHost& server, const std::uint32_t connectionId, const std::uint32_t generation) {
    return server.AskedGenerationOf(connectionId) == generation && !server.RefusedOf(connectionId);
}

} // namespace GYO::Engine::Net::Detail
