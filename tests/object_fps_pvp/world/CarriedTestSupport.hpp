#pragma once

// Trees of carried items for the tests of the World, the wire and the save.

#include "object_fps_pvp/world/Carried.hpp"

#include "engine/net/NetModule.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace object_fps_pvp::test {

inline world::CarriedItem Entry(std::string item, std::string slot, const std::uint32_t rounds, const std::uint32_t count,
                                std::vector<world::CarriedItem> contents = {}) {
    return world::CarriedItem{std::move(item), std::move(slot), rounds, count, std::move(contents)};
}

// The deepest a tree goes (the top 1; 0: empty).
inline std::uint32_t Depth(const std::span<const world::CarriedItem> list) {
    std::uint32_t deepest = 0;
    for (const world::CarriedItem& item : list) deepest = std::max(deepest, 1 + Depth(item.contents));
    return deepest;
}

// Whether a message's bytes read back as a message, none left over.
template <class Message>
[[nodiscard]] bool RoundTrip(const GYO::Engine::Net::Codec<Message>& codec, const Message& message, Message& back) {
    std::vector<std::byte> bytes;
    GYO::Engine::Net::NetWriter writer(bytes);
    codec.encode(writer, message);
    GYO::Engine::Net::NetReader reader(bytes);
    return codec.decode(reader, back) && reader.Remaining() == 0;
}

} // namespace object_fps_pvp::test
