#pragma once

// A portal's shell on the map and the room it leads into, as a test's scene says them, and a content whose arena is
// furnished with them.

#include "SceneFieldSupport.hpp"
#include "WorldTestSupport.hpp"

#include "object_fps_pvp/world/Props.hpp"
#include "object_fps_pvp/world/Scene.hpp"

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <utility>

namespace object_fps_pvp::test {

inline constexpr std::uint32_t kShellId = 901, kRoomId = 951;

struct ShellSaid final {
    // Clear of the bare arena's pillar (9 to 11 both ways).
    Math::Vec3 at{5.0F, 0.0F, 10.0F};
    float yaw = 0.0F;
    Math::Vec3 size{1.6F, 2.7F, 1.6F};
    std::array<float, 2> opening{0.9F, 2.1F};
    std::uint32_t to = kRoomId;
    std::string color = "[0.16, 0.27, 0.45]";
};
struct RoomSaid final {
    Math::Vec3 at{400.0F, 0.0F, 0.0F};
    float yaw = 0.0F;
    Math::Vec3 size{16.0F, 6.0F, 16.0F};
    // Three colours: which is where can be told.
    std::string floorColor = "[0.3, 0.3, 0.4]", wallColor = "[0.5, 0.6, 0.7]", ceilingColor = "[0.8, 0.7, 0.6]";
};

inline std::string Three(const Math::Vec3& v) { return "[" + std::to_string(v.x) + ", " + std::to_string(v.y) + ", " + std::to_string(v.z) + "]"; }
inline std::string ShellObject(const ShellSaid& said = {}, const std::uint32_t id = kShellId) {
    return ObjectOf(id, "portal_shells",
                    R"({"at": )" + Three(said.at) + R"(, "yaw": )" + std::to_string(said.yaw) + R"(, "size": )" + Three(said.size) + R"(, "opening": [)" +
                        std::to_string(said.opening[0]) + ", " + std::to_string(said.opening[1]) + R"(], "color": )" + said.color + R"(, "to": )" +
                        std::to_string(said.to) + "}");
}
inline std::string RoomObject(const RoomSaid& said = {}, const std::uint32_t id = kRoomId) {
    return ObjectOf(id, "portal_rooms",
                    R"({"at": )" + Three(said.at) + R"(, "yaw": )" + std::to_string(said.yaw) + R"(, "size": )" + Three(said.size) +
                        R"(, "floor_color": )" + said.floorColor + R"(, "wall_color": )" + said.wallColor + R"(, "ceiling_color": )" + said.ceilingColor + "}");
}
inline std::string ShellAndRoom(const ShellSaid& shell = {}, const RoomSaid& room = {}) { return ShellObject(shell) + ", " + RoomObject(room); }

// The scene of these objects on an arena of the content, read and linked (none: error says why).
// props: what its props' models take up.
inline std::optional<PW::SceneContent> LinkedScene(const PW::GameContent& content, const std::string& objects, const std::size_t arena, std::string& error,
                                                   const PW::PropModels& props = PW::PropModelsUnder(PVP_CONTENT_ROOT)) {
    auto scene = PW::ParseScene(SceneOf(objects), content.kinds,
                                PW::SceneTables{PW::ItemTables{content.weapons, content.items}, content.loot, content.monsterSpawns, {}, {}, content.characters.kinds, content.brains, props}, error);
    if (!scene) return std::nullopt;
    if (const auto wrong = PW::LinkScene(*scene, content.kinds, PW::SceneSite{content.arenas.at(arena), content.characters.Player().bodySize})) {
        error = wrong->detail;
        return std::nullopt;
    }
    return scene;
}

// The shipped content with an arena (none: the bare one) furnished by these objects.
inline std::shared_ptr<PW::GameContent> FurnishedWith(const std::string& objects, const std::optional<std::size_t> arena = std::nullopt,
                                                      const PW::PropModels& props = PW::PropModelsUnder(PVP_CONTENT_ROOT)) {
    auto content = std::make_shared<PW::GameContent>(*ShippedContent());
    const std::size_t at = arena.value_or(BareArena());
    std::string error;
    auto scene = LinkedScene(*content, objects, at, error, props);
    REQUIRE_MESSAGE(scene.has_value(), error);
    content->scenes.at(at) = std::move(*scene);
    return content;
}

} // namespace object_fps_pvp::test
