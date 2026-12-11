// The two ends' own settings (world/Config.hpp; save-loadout declaration 17.8): the shipped files read with their
// values, and a file that is not right fails, naming the file and the key.

#include <doctest/doctest.h>

#include "object_fps_pvp/world/Config.hpp"

#include <chrono>
#include <string>

namespace {

namespace PW = object_fps_pvp::world;

const std::string kClient = R"({"version": 1,
  "reconnect": {"retry_seconds": 2, "leave_resend_seconds": 1, "leave_wait_seconds": 3},
  "hand_in": {"resend_seconds": 1, "give_up_seconds": 10},
  "net": {"keepalive_seconds": 0.1, "interrupt_seconds": 1, "timeout_seconds": 10, "handshake_timeout_seconds": 15}})";

const std::string kMatch = R"({"version": 2, "hand_in": {"timeout_seconds": 15}, "replication": {"spawn_bytes_per_tick": 2048},
  "net": {"keepalive_seconds": 0.1, "interrupt_seconds": 1, "timeout_seconds": 10, "handshake_timeout_seconds": 15}})";

std::string Replaced(std::string text, const std::string& from, const std::string& to) {
    const std::size_t at = text.find(from);
    REQUIRE(at != std::string::npos);
    return text.replace(at, from.size(), to);
}

std::string ClientError(const std::string& text) {
    std::string error;
    CHECK_FALSE(PW::ParseClientConfig(text, "client.json", error).has_value());
    return error;
}

std::string MatchError(const std::string& text) {
    std::string error;
    CHECK_FALSE(PW::ParseMatchConfig(text, "match.json", error).has_value());
    return error;
}

} // namespace

TEST_CASE("config: the shipped client.json and match.json read with their values") {
    std::string error;
    const auto client = PW::ReadClientConfig(PVP_CONTENT_ROOT, error);
    REQUIRE_MESSAGE(client.has_value(), error);
    CHECK_MESSAGE(client->handIn.resend == 1.0, "[sv-config-client] hand_in.resend_seconds");
    CHECK(client->handIn.giveUp == 10.0);
    CHECK(client->reconnect.retry == 2.0);
    CHECK(client->reconnect.leaveResend == 1.0);
    CHECK(client->reconnect.leaveWait == 3.0);
    CHECK_MESSAGE(client->net.keepaliveInterval == std::chrono::milliseconds(100), "[sv-config-net]");
    CHECK(client->net.interruptAfter == std::chrono::seconds(1));
    CHECK(client->net.timeoutAfter == std::chrono::seconds(10));
    CHECK(client->net.handshakeTimeout == std::chrono::seconds(15));
    const auto match = PW::ReadMatchConfig(PVP_CONTENT_ROOT, error);
    REQUIRE_MESSAGE(match.has_value(), error);
    CHECK_MESSAGE(match->handInTimeoutSeconds == 15.0, "[sv-config-match] hand_in.timeout_seconds");
    CHECK(match->net.timeoutAfter == std::chrono::seconds(10));
    CHECK(match->net.keepaliveInterval == std::chrono::milliseconds(100));
    CHECK_MESSAGE(match->spawnBytesPerTick == 2048U, "[sv-config-match] replication.spawn_bytes_per_tick");
}

TEST_CASE("config: a missing key, an unknown key, a value that is not a positive finite number or another version fails, naming the file and the key") {
    std::string error;
    REQUIRE_MESSAGE(PW::ParseClientConfig(kClient, "client.json", error).has_value(), error);
    REQUIRE_MESSAGE(PW::ParseMatchConfig(kMatch, "match.json", error).has_value(), error);

    std::string text = ClientError(Replaced(kClient, R"("give_up_seconds": 10)", R"("give_up": 10)"));
    CHECK_MESSAGE(text.find("client.json") != std::string::npos, "[sv-config-names-file] " << text);
    CHECK_MESSAGE(text.find("give_up") != std::string::npos, "[sv-config-unknown-key] " << text);
    text = ClientError(Replaced(kClient, R"("resend_seconds": 1, )", ""));
    CHECK_MESSAGE(text.find("hand_in.resend_seconds") != std::string::npos, "[sv-config-required] " << text);
    text = ClientError(Replaced(kClient, R"("retry_seconds": 2)", R"("retry_seconds": 0)"));
    CHECK_MESSAGE(text.find("reconnect.retry_seconds") != std::string::npos, "[sv-config-positive] " << text);
    text = ClientError(Replaced(kClient, R"("keepalive_seconds": 0.1)", R"("keepalive_seconds": "0.1")"));
    CHECK_MESSAGE(text.find("net.keepalive_seconds") != std::string::npos, "[sv-config-number] " << text);
    text = ClientError(Replaced(kClient, R"("version": 1)", R"("version": 2)"));
    CHECK_MESSAGE(text.find("version") != std::string::npos, "[sv-config-version] " << text);
    text = ClientError(Replaced(kClient, R"("version": 1,)", R"("version": 1, "extra": {},)"));
    CHECK_MESSAGE(text.find("extra") != std::string::npos, "[sv-config-unknown-key] " << text);
    text = ClientError(Replaced(kClient, R"("hand_in": {"resend_seconds": 1, "give_up_seconds": 10},)", ""));
    CHECK_MESSAGE(text.find("hand_in") != std::string::npos, "[sv-config-required] " << text);

    text = MatchError(Replaced(kMatch, R"("timeout_seconds": 15})", R"("timeout_seconds": -1})"));
    CHECK_MESSAGE(text.find("match.json") != std::string::npos, text);
    CHECK_MESSAGE(text.find("hand_in.timeout_seconds") != std::string::npos, "[sv-config-positive] " << text);
    text = MatchError(Replaced(kMatch, R"("hand_in": {"timeout_seconds": 15},)", R"("hand_in": {"timeout_seconds": 15, "resend_seconds": 1},)"));
    CHECK_MESSAGE(text.find("resend_seconds") != std::string::npos, "[sv-config-unknown-key] " << text);
    text = MatchError(Replaced(kMatch, R"("handshake_timeout_seconds": 15)", R"("handshake_seconds": 15)"));
    CHECK_MESSAGE(text.find("handshake_seconds") != std::string::npos, text);
    // The replication block: a positive whole number of bytes, required; the version it came in with.
    text = MatchError(Replaced(kMatch, R"("spawn_bytes_per_tick": 2048)", R"("spawn_bytes_per_tick": 0)"));
    CHECK_MESSAGE(text.find("replication.spawn_bytes_per_tick") != std::string::npos, "[sv-config-positive] " << text);
    text = MatchError(Replaced(kMatch, R"("spawn_bytes_per_tick": 2048)", R"("spawn_bytes_per_tick": 20.5)"));
    CHECK_MESSAGE(text.find("replication.spawn_bytes_per_tick") != std::string::npos, "[sv-config-number] " << text);
    text = MatchError(Replaced(kMatch, R"("spawn_bytes_per_tick": 2048)", R"("spawn_bytes_per_tick": 4294967296)"));
    CHECK_MESSAGE(text.find("replication.spawn_bytes_per_tick") != std::string::npos, text);
    text = MatchError(Replaced(kMatch, R"( "replication": {"spawn_bytes_per_tick": 2048},)", ""));
    CHECK_MESSAGE(text.find("replication") != std::string::npos, "[sv-config-required] " << text);
    text = MatchError(Replaced(kMatch, R"("version": 2)", R"("version": 1)"));
    CHECK_MESSAGE(text.find("version") != std::string::npos, "[sv-config-version] " << text);
}
