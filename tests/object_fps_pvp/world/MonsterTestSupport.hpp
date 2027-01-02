#pragma once

// A Match with monsters as the world tests use it: a scene of monster points (their spawns the test's own content's), a
// player who shoots, and the monster each point has out (MonsterMatch); and one of monsters with a brain, between walls of
// the test's own (MindMatch).

#include "WorldTestSupport.hpp"

#include "object_fps_pvp/sim/Brain.hpp"
#include "object_fps_pvp/sim/GroundDirection.hpp"
#include "object_fps_pvp/world/BodyHits.hpp"
#include "object_fps_pvp/world/MonsterMind.hpp"
#include "object_fps_pvp/world/MonsterPose.hpp"
#include "object_fps_pvp/world/Monsters.hpp"
#include "object_fps_pvp/world/Scene.hpp"

#include "engine/physics_3d/Collider.hpp"
#include "engine/physics_3d/Shapes.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <numbers>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace object_fps_pvp::test {

inline std::string At(const Math::Vec3& at) { return "[" + std::to_string(at.x) + ", " + std::to_string(at.y) + ", " + std::to_string(at.z) + "]"; }
// A monster point of a scene.
inline std::string Point(const int id, const std::string& spawn, const Math::Vec3& at, const float yaw, const std::string& more = "") {
    return R"({"id": )" + std::to_string(id) + R"(, "set": "monsters", "data": {"at": )" + At(at) + R"(, "yaw": )" + std::to_string(yaw) +
           R"(, "spawn": ")" + spawn + "\"" + more + "}}";
}
// ... whose monster stands where it is until it notices somebody, as these tests have the stalker: without it, it goes about.
inline constexpr const char* kOnGuard = R"(, "patrol": false)";
inline std::string Stalker(const int id, const Math::Vec3& at, const float yaw, const std::string& more = "") { return Point(id, "stalker", at, yaw, kOnGuard + more); }
inline std::string RespawnAfter(const double seconds) { return R"(, "respawn": {"seconds": )" + std::to_string(seconds) + "}"; }
inline std::string Room(const std::string& objects) { return R"({"version": 1, "id": "room", "objects": [)" + objects + "]}"; }

// A scene read against a content's own tables.
inline std::optional<PW::SceneContent> Read(const PW::GameContent& content, const std::string& scene, std::string& error) {
    return PW::ParseScene(scene, content.kinds, PW::SceneTables{PW::ItemTables{content.weapons, content.items}, content.loot, content.monsterSpawns, {}, {}, content.characters.kinds, content.brains}, error);
}

// A content whose arenas have no surface to find a way on: its monsters go straight. The tests here put walls of their own,
// and the shipped surface knows the shipped ones.
inline PW::GameContent WithoutSurfaces(PW::GameContent content) {
    for (auto& arena : content.arenas) arena.nav.reset();
    return content;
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

// A content with this scene in the place of its first.
inline std::shared_ptr<PW::GameContent> Furnished(const PW::GameContent& content, const std::string& objects) {
    auto copy = std::make_shared<PW::GameContent>(content);
    std::string error;
    auto scene = Read(*copy, Room(objects), error);
    REQUIRE_MESSAGE(scene.has_value(), error);
    copy->scenes.front() = std::move(*scene);
    return copy;
}

// A ray at one monster alone, as a shot of the Match tries it.
inline std::optional<PW::BodyHit> StrikeStanding(const object_fps_pvp::character::CharacterDefinition& kind, const Math::Vec3& feet, const float yaw,
                                                 const PW::ActMoment& now, const Math::Ray& ray, const float range, const std::optional<float> wall) {
    PW::SeenMonster seen{.now = now};
    seen.body.feet = feet;
    seen.body.yaw = yaw;
    if (!PW::MetFrom(kind, seen, ray, range)) return std::nullopt;
    object_fps_pvp::character::MonsterPoser poser;
    return PW::StrikeBody(PW::StruckShapes(kind, seen, poser), kind.parts, ray, range, wall);
}

inline constexpr float kHalfTurn = std::numbers::pi_v<float>;
inline constexpr float kDegree = kHalfTurn / 180.0F;

// Out of everybody's sight, and heard by nobody.
inline constexpr Math::Vec3 kAway{19.0F, 0.0F, 19.0F};
// Where the monsters stand, looking along +Z.
inline constexpr Math::Vec3 kHome{5.0F, 0.0F, 4.0F};

// A Match of monsters with a brain: what they know and do.
struct ThinkingMatch : MonsterMatch {
    using MonsterMatch::MonsterMatch;
    const PW::MonsterBrain& Mind(const K::EntityId monster) {
        const PW::MonsterBrain* mind = World().Get<PW::MonsterBrain>(monster);
        REQUIRE(mind != nullptr);
        return *mind;
    }
    const PW::MonsterBody& Stood(const K::EntityId monster) { return *World().Get<PW::MonsterBody>(monster); }
    // One shot (Fire), and the trigger let go.
    PW::ShotRecord Shoot(const Math::Vec3& at) {
        const PW::ShotRecord shot = Fire(at);
        Release(shooter);
        return shot;
    }
    // None of its attacks may begin any more.
    void Disarm(const K::EntityId monster) {
        for (std::uint64_t& ready : World().GetMut<PW::MonsterBrain>(monster)->attackReady) ready = ~std::uint64_t{0};
    }
    // Dead, and staying so.
    void Kill(const K::EntityId player) {
        World().GetMut<PW::PlayerCombat>(player)->life = object_fps_pvp::sim::LifeState::Dead;
        World().GetMut<PW::PlayerCombat>(player)->respawnTick = ~std::uint64_t{0};
    }
    // The name of what it does.
    std::string Doing(const K::EntityId monster) {
        const PW::MonsterBrain& mind = Mind(monster);
        if (!mind.standing) return "";
        return BrainOf(monster).states.at(mind.standing->doing.value()).name;
    }
    const object_fps_pvp::sim::Brain& BrainOf(const K::EntityId monster) { return World().Resource<PW::GameRules>()->brains.at(Mind(monster).brain); }
    void Put(const K::EntityId player, const Math::Vec3& feet, const bool crouched = false) {
        World().GetMut<PW::PlayerBody>(player)->feet = feet;
        World().GetMut<PW::PlayerBody>(player)->crouched = crouched ? 1 : 0;
    }
    // Whether a monster that is after nobody sees the player once it stands there.
    bool Sees(const K::EntityId monster, const K::EntityId player, const Math::Vec3& feet, const bool crouched = false) {
        Put(player, feet, crouched);
        World().GetMut<PW::MonsterBrain>(monster)->target = 0;
        World().GetMut<PW::MonsterBrain>(monster)->seesTarget = false;
        return Still(monster) == player;
    }
    // Whom it sees after it has thought once more (0: nobody).
    K::EntityId Still(const K::EntityId monster) {
        Run(static_cast<int>(Ticks(0.1)));
        return Mind(monster).seesTarget ? Mind(monster).target : K::EntityId{0};
    }
    // What it does until it has done so many things, or for so long: each once as it turns to it.
    std::vector<std::string> Deeds(const K::EntityId monster, const std::size_t most, const double seconds) {
        std::vector<std::string> deeds{Doing(monster)};
        for (std::uint64_t step = 0; step < Ticks(seconds) && deeds.size() < most; ++step) {
            Run(1);
            if (Doing(monster) != deeds.back()) deeds.push_back(Doing(monster));
        }
        return deeds;
    }
};
// ... whose walls are the test's own boxes over the arena's floor (20 m x 20 m).
struct MindMatch : ThinkingMatch {
    MindMatch(std::shared_ptr<const PW::GameContent> content, std::vector<Math::Aabb> boxes, const Math::Vec3& from = kAway)
        : ThinkingMatch(std::move(content), 0, 0, from) {
        // (A set of boxes has one at least: this one is under the floor.)
        boxes.push_back({{0.0F, -9.0F, 0.0F}, {1.0F, -8.0F, 1.0F}});
        auto built = GYO::Engine::Physics3d::BoxSet::Build(boxes);
        REQUIRE(static_cast<bool>(built));
        World().Insert(PW::kArenaEntity, GYO::Engine::Physics3d::Collider{GYO::Engine::Physics3d::Shape{std::move(*built)}});
    }
};
// ... of one monster: the one point 701 has out.
template <class Match>
struct OneMonster : Match {
    K::EntityId monster = 0;
    template <class... Given>
    explicit OneMonster(Given&&... given) : Match(std::forward<Given>(given)...), monster(this->Out()) {}
    const Math::Vec3& Feet() { return this->Stood(monster).feet; }
    std::string Does() { return this->Doing(monster); }
    // It has just heard somebody there, or somewhere it does not know.
    void Tell(const std::optional<Math::Vec3>& place) {
        this->World().template GetMut<PW::MonsterBrain>(monster)->lastKnown = place;
        this->World().template GetMut<PW::MonsterBrain>(monster)->heard = true;
    }
    // Struck from there just now by one it does not see, as SenseMonsters tells it.
    void Strike(const Math::Vec3& from) {
        PW::MonsterBrain& mind = *this->World().template GetMut<PW::MonsterBrain>(monster);
        mind.lastKnown = from;
        mind.hurt = true;
    }
    const object_fps_pvp::sim::Brain& Brain() { return this->BrainOf(monster); }
    const object_fps_pvp::character::CharacterDefinition& Kind() {
        return PW::KindOf(*this->World().template Resource<PW::GameRules>(), *this->World().template Get<PW::CharacterKindId>(monster));
    }
    // Whether it comes to be so within so long; it runs until it is.
    template <class Done>
    bool Until(const Done& done, const double seconds) {
        for (std::uint64_t step = 0; step <= Ticks(seconds); ++step) {
            if (done()) return true;
            this->Run(1);
        }
        return false;
    }
};
using object_fps_pvp::sim::OverGround;
// A place so far from the monsters' home, at an angle from +Z.
inline Math::Vec3 Around(const float metres, const float degrees) {
    return kHome + Math::Vec3{metres * std::sin(degrees * kDegree), 0.0F, metres * std::cos(degrees * kDegree)};
}

} // namespace object_fps_pvp::test
