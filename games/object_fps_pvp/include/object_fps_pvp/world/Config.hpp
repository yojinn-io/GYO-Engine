#pragma once

// The two ends' own settings (save-loadout declaration 17.8; disconnect-keep-seat declaration 4.12): the author's files
// under the content root, read once when the program starts. What only one end uses is here (its seconds: the program
// has no value of its own); what both ends must agree on is a mode's rule table (rulesDigest), never here.
//
//   client/client.json   { "version": 1,
//                          "reconnect": { "retry_seconds", "leave_resend_seconds", "leave_wait_seconds" },
//                          "hand_in":   { "resend_seconds", "give_up_seconds" },
//                          "net":       { "keepalive_seconds", "interrupt_seconds", "timeout_seconds",
//                                         "handshake_timeout_seconds" } }
//   match/match.json     { "version": 2, "hand_in": { "timeout_seconds" }, "net": { as above },
//                          "replication": { "spawn_bytes_per_tick" } }
//
// Every key is required, every value a positive finite number of seconds (spawn_bytes_per_tick: a positive whole number
// of bytes); a key it does not know fails. The net block
// is net's SessionSettings (NetProductOptions::session; its transport stays net's). Whether the two ends' values go
// together (a keepalive below the other end's timeout...) is the author's to keep (the declaration's table), not
// checked here.

#include "engine/net/Handshake.hpp"

#include <cstdint>
#include <optional>
#include <string>

namespace object_fps_pvp::world {

inline constexpr const char* kClientConfigPath = "client/client.json";
inline constexpr const char* kMatchConfigPath = "match/match.json";

// The Client's reconnection (part 3c reads them): how often it tries again, how often it sends its leaving again, how
// long it waits for the Match's answer to it.
struct ReconnectSeconds final {
    double retry = 0.0;
    double leaveResend = 0.0;
    double leaveWait = 0.0;
};

// The Client's hand-in (save-loadout declaration 6.3): how long without a receipt before it sends its list again, and
// before it gives up, from the first send.
struct HandInSeconds final {
    double resend = 0.0;
    double giveUp = 0.0;
};

struct ClientConfig final {
    ReconnectSeconds reconnect;
    HandInSeconds handIn;
    GYO::Engine::Net::SessionSettings net;
};

struct MatchConfig final {
    // How long a connection waits for its hand-in before the Match closes it (WorldOptions::handInTimeoutSeconds).
    double handInTimeoutSeconds = 0.0;
    GYO::Engine::Net::SessionSettings net;
    // How many bytes of entities newly sent the Match starts sending each Peer per tick (WorldOptions::spawnBytesPerTick;
    // net's NetEntry::SpawnBytesPerTick). Required and positive: a limit the author's file turns off would hide in it.
    std::uint32_t spawnBytesPerTick = 0;
};

// The file's text read; nullopt with error naming the file and the key that was wrong.
[[nodiscard]] std::optional<ClientConfig> ParseClientConfig(const std::string& text, const std::string& file, std::string& error);
[[nodiscard]] std::optional<MatchConfig> ParseMatchConfig(const std::string& text, const std::string& file, std::string& error);
// The file under the content root (kClientConfigPath, kMatchConfigPath) read and parsed.
[[nodiscard]] std::optional<ClientConfig> ReadClientConfig(const std::string& root, std::string& error);
[[nodiscard]] std::optional<MatchConfig> ReadMatchConfig(const std::string& root, std::string& error);

} // namespace object_fps_pvp::world
