#pragma once

// A Match with monsters as the world tests use it: a scene of monster points (their spawns the test's own content's), a
// player who shoots, and the monster each point has out.

#include "WorldTestSupport.hpp"

#include "object_fps_pvp/world/Monsters.hpp"
#include "object_fps_pvp/world/Scene.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <utility>

namespace object_fps_pvp::test {

inline std::string At(const Math::Vec3& at) { return "[" + std::to_string(at.x) + ", " + std::to_string(at.y) + ", " + std::to_string(at.z) + "]"; }
// A monster point of a scene.
inline std::string Point(const int id, const std::string& spawn, const Math::Vec3& at, const float yaw, const std::string& more = "") {
    return R"({"id": )" + std::to_string(id) + R"(, "set": "monsters", "data": {"at": )" + At(at) + R"(, "yaw": )" + std::to_string(yaw) +
           R"(, "spawn": ")" + spawn + "\"" + more + "}}";
}
inline std::string RespawnAfter(const double seconds) { return R"(, "respawn": {"seconds": )" + std::to_string(seconds) + "}"; }
inline std::string Room(const std::string& objects) { return R"({"version": 1, "id": "room", "objects": [)" + objects + "]}"; }

// A scene read against a content's own tables.
inline std::optional<PW::SceneContent> Read(const PW::GameContent& content, const std::string& scene, std::string& error) {
    return PW::ParseScene(scene, content.kinds, PW::SceneTables{PW::ItemTables{content.weapons, content.items}, content.loot, content.monsterSpawns}, error);
}

inline std::uint64_t Ticks(const double seconds) { return object_fps_pvp::sim::TicksFor(seconds, static_cast<std::uint64_t>(kStep)); }

inline constexpr Math::Vec3 kShooter{5.0F, 0.0F, 4.0F};

// A Match with a shooter and what the scene brings out.
struct MonsterMatch : PlayedMatch {
    K::EntityId shooter = 0;
    explicit MonsterMatch(std::shared_ptr<const PW::GameContent> content, const std::size_t stage = 0, const std::size_t arena = 0,
                          const Math::Vec3& from = kShooter)
        : PlayedMatch(std::move(content), Survival(), arena, {}, stage) {
        shooter = AddPlayer(from);
        Run(4);
    }
    // The monster a point has out (0: none).
    K::EntityId Out(const std::uint32_t point = 701) {
        const PW::MonsterSlot* slot = World().Get<PW::MonsterSlot>(PW::SceneEntity(point));
        REQUIRE(slot != nullptr);
        return World().Alive(slot->monster) ? slot->monster : K::EntityId{0};
    }
    const PW::MonsterHealth& Health(const K::EntityId monster) {
        const PW::MonsterHealth* health = World().Get<PW::MonsterHealth>(monster);
        REQUIRE(health != nullptr);
        return *health;
    }
    // One shot from the shooter's eye at a point, its weapon ready for it.
    PW::ShotRecord Fire(const Math::Vec3& at) {
        const Math::Vec3 eye = Body(shooter).feet + Math::Vec3{0.0F, World().Resource<PW::GameRules>()->characters.Player().bodySize.eyeHeight, 0.0F};
        PW::PlayerInput look = LookFrom(eye, at);
        Steer(shooter, look);
        Run(14);
        const std::uint64_t before = World().Get<PW::ShotRecord>(shooter)->tick;
        look.Press(PW::kPressFire, true);
        Steer(shooter, look);
        Run(1);
        const PW::ShotRecord shot = *World().Get<PW::ShotRecord>(shooter);
        REQUIRE(shot.tick > before);
        return shot;
    }
    void RunTo(const std::uint64_t tick) {
        while (TickOf(World()) < tick) Run(1);
    }
};

} // namespace object_fps_pvp::test
