#include "object_fps_pvp/world/Config.hpp"

#include "data/JsonFields.hpp"

#include "engine/base/Error.hpp"
#include "engine/io/fs/NativeFileSystem.hpp"
#include "engine/io/helpers/ReadAllText.hpp"

#include <chrono>
#include <cmath>
#include <cstdint>
#include <limits>
#include <initializer_list>
#include <stdexcept>
#include <string>
#include <string_view>

namespace object_fps_pvp::world {

namespace J = GYO::Engine::Json;
namespace N = GYO::Engine::Net;

namespace {

// The block's key, a positive finite number of seconds; its name in an error is block.key.
double Seconds(const J::ObjectView& block, const std::string_view blockName, const std::string_view key) {
    const std::string name = std::string(blockName) + "." + std::string(key);
    if (!data::HasMember(block, key)) throw std::runtime_error("missing " + name);
    const double seconds = data::Number(data::Member(block, key), name);
    if (!std::isfinite(seconds) || seconds <= 0) throw std::runtime_error(name + " is not a positive finite number");
    return seconds;
}

// The root's block of exactly these keys.
J::ObjectView Block(const J::ObjectView& root, const std::string_view name, const std::initializer_list<std::string_view> keys) {
    if (!data::HasMember(root, name)) throw std::runtime_error("missing " + std::string(name));
    const J::ObjectView block = data::AsObject(data::Member(root, name), name);
    data::OnlyMembers(block, keys, name);
    return block;
}

// The block's key, a positive whole number below 2^32; its name in an error is block.key.
std::uint32_t PositiveCount(const J::ObjectView& block, const std::string_view blockName, const std::string_view key) {
    const std::string name = std::string(blockName) + "." + std::string(key);
    if (!data::HasMember(block, key)) throw std::runtime_error("missing " + name);
    const std::int64_t value = data::Integer(data::Member(block, key), name);
    if (value <= 0 || value > std::numeric_limits<std::uint32_t>::max()) throw std::runtime_error(name + " is not a positive whole number");
    return static_cast<std::uint32_t>(value);
}

// The file's root: an object of the version with exactly these blocks.
J::ObjectView Root(const J::Document& document, const std::int64_t version, const std::initializer_list<std::string_view> keys) {
    const J::ObjectView root = data::AsObject(document.Root(), "the file");
    if (!data::HasMember(root, "version")) throw std::runtime_error("missing version");
    if (data::Integer(data::Member(root, "version"), "version") != version) throw std::runtime_error("version is not " + std::to_string(version));
    data::OnlyMembers(root, keys, "the file");
    return root;
}

N::NetTime Nanoseconds(const double seconds) {
    return std::chrono::duration_cast<N::NetTime>(std::chrono::duration<double>(seconds));
}

// The net block: net's SessionSettings, its transport as net has it.
N::SessionSettings NetBlock(const J::ObjectView& root) {
    const J::ObjectView net =
        Block(root, "net", {"keepalive_seconds", "interrupt_seconds", "timeout_seconds", "handshake_timeout_seconds"});
    N::SessionSettings settings;
    settings.keepaliveInterval = Nanoseconds(Seconds(net, "net", "keepalive_seconds"));
    settings.interruptAfter = Nanoseconds(Seconds(net, "net", "interrupt_seconds"));
    settings.timeoutAfter = Nanoseconds(Seconds(net, "net", "timeout_seconds"));
    settings.handshakeTimeout = Nanoseconds(Seconds(net, "net", "handshake_timeout_seconds"));
    return settings;
}

template <class Parse>
auto Parsed(const std::string& file, std::string& error, Parse&& parse) -> std::optional<decltype(parse())> {
    error.clear();
    try {
        return parse();
    } catch (const std::exception& failure) {
        error = file + ": " + failure.what();
        return std::nullopt;
    }
}

std::optional<std::string> ReadFile(const std::string& path, std::string& error) {
    GYO::Engine::IO::FS::NativeFileSystem fs;
    auto uri = GYO::Engine::IO::FS::NativeFileUri(path);
    if (!uri) {
        error = path + ": " + GYO::Engine::Base::Describe(uri.error());
        return std::nullopt;
    }
    auto text = GYO::Engine::IO::Helpers::ReadAllTextUtf8(fs, *uri);
    if (!text) {
        error = path + ": " + GYO::Engine::Base::Describe(text.error());
        return std::nullopt;
    }
    return std::move(*text);
}

std::string Under(const std::string& root, const char* path) {
    return root.empty() || root.back() == '/' ? root + path : root + "/" + path;
}

} // namespace

std::optional<ClientConfig> ParseClientConfig(const std::string& text, const std::string& file, std::string& error) {
    return Parsed(file, error, [&text] {
        const J::Document document = data::ParseDocument(text);
        const J::ObjectView root = Root(document, 1, {"version", "reconnect", "hand_in", "net"});
        ClientConfig config;
        const J::ObjectView reconnect = Block(root, "reconnect", {"retry_seconds", "leave_resend_seconds", "leave_wait_seconds"});
        config.reconnect.retry = Seconds(reconnect, "reconnect", "retry_seconds");
        config.reconnect.leaveResend = Seconds(reconnect, "reconnect", "leave_resend_seconds");
        config.reconnect.leaveWait = Seconds(reconnect, "reconnect", "leave_wait_seconds");
        const J::ObjectView handIn = Block(root, "hand_in", {"resend_seconds", "give_up_seconds"});
        config.handIn.resend = Seconds(handIn, "hand_in", "resend_seconds");
        config.handIn.giveUp = Seconds(handIn, "hand_in", "give_up_seconds");
        config.net = NetBlock(root);
        return config;
    });
}

std::optional<MatchConfig> ParseMatchConfig(const std::string& text, const std::string& file, std::string& error) {
    return Parsed(file, error, [&text] {
        const J::Document document = data::ParseDocument(text);
        const J::ObjectView root = Root(document, 2, {"version", "hand_in", "net", "replication"});
        MatchConfig config;
        const J::ObjectView handIn = Block(root, "hand_in", {"timeout_seconds"});
        config.handInTimeoutSeconds = Seconds(handIn, "hand_in", "timeout_seconds");
        const J::ObjectView replication = Block(root, "replication", {"spawn_bytes_per_tick"});
        config.spawnBytesPerTick = PositiveCount(replication, "replication", "spawn_bytes_per_tick");
        config.net = NetBlock(root);
        return config;
    });
}

std::optional<ClientConfig> ReadClientConfig(const std::string& root, std::string& error) {
    const std::string path = Under(root, kClientConfigPath);
    const auto text = ReadFile(path, error);
    if (!text) return std::nullopt;
    return ParseClientConfig(*text, path, error);
}

std::optional<MatchConfig> ReadMatchConfig(const std::string& root, std::string& error) {
    const std::string path = Under(root, kMatchConfigPath);
    const auto text = ReadFile(path, error);
    if (!text) return std::nullopt;
    return ParseMatchConfig(*text, path, error);
}

} // namespace object_fps_pvp::world
