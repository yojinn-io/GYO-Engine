// What the scene kinds read from an object's data (tools-level-objects declaration, judgment K-4): the values kept here
// were read by the readers each kind had before its fields became a table (world/FieldTable.hpp), so a table that reads
// anything else -- a member in another order, a double as a float, an optional member taken as there -- is seen. A Match
// and a Client of two builds compare the same digest. The items and the loot table are the test's own: the shipped
// content may change without these values.
#include <doctest/doctest.h>

#include "SceneFieldSupport.hpp"
#include "WorldTestSupport.hpp"

#include "object_fps_pvp/world/Doors.hpp"
#include "object_fps_pvp/world/Interaction.hpp"
#include "object_fps_pvp/world/Scene.hpp"
#include "object_fps_pvp/world/Targets.hpp"

using namespace object_fps_pvp::test;

namespace {

PW::SceneContent Read(const std::string& text) {
    const OwnTables tables;
    std::string error;
    auto scene = PW::ParseScene(text, PW::SceneKinds(), tables.Named(), error);
    REQUIRE_MESSAGE(scene.has_value(), error);
    return std::move(*scene);
}

// One object of a kind and its scene's digest before the kind's table.
struct Kept final {
    const char* what;
    const char* set;
    const char* data;
    std::uint64_t digest;
};

// Numbers a float does not hold exactly (0.1, 7.3) tell a float from a double.
const Kept kKept[] = {
    {"a door, every member", "doors",
     R"({"hinge": [1.1, 0.2, -3.3], "yaw": 0.7, "width": 1.3, "height": 2.1, "thickness": 0.1, "swing": -1.6, "open": true,
         "color": [0.4, 0.3, 0.2], "reach": 2.7})",
     466556112051470062ULL},
    {"a door without its reach", "doors",
     R"({"hinge": [1.1, 0.2, -3.3], "yaw": 0.7, "width": 1.3, "height": 2.1, "thickness": 0.1, "swing": 1.6, "open": false,
         "color": [0.4, 0.3, 0.2]})",
     5050866164999346361ULL},
    {"a target, every member", "targets",
     R"({"at": [2.2, 0.1, 5.7], "yaw": -0.3, "size": [0.6, 1.8, 0.3], "health": 150, "reset_seconds": 7.3, "overhead": "always",
         "name": "Target 1", "color": [0.9, 0.5, 0.1]})",
     9594371961639480204ULL},
    {"a target without its name", "targets",
     R"({"at": [2.2, 0.1, 5.7], "yaw": -0.3, "size": [0.6, 1.8, 0.3], "health": 1000000, "reset_seconds": 0, "overhead": "engaged",
         "color": [0.9, 0.5, 0.1]})",
     15505663639067539476ULL},
    {"a pickup point that places again", "pickups",
     R"({"at": [6.5, 0.1, 4.3], "yaw": 1.9, "content": {"item": "nails", "count": 45}, "respawn": {"seconds": 7.3}})", 1531892406679689107ULL},
    {"a pickup point without its respawn", "pickups", R"({"at": [6.5, 0.1, 4.3], "yaw": 1.9, "content": {"item": "gun", "rounds": 7}})", 15621799266143865567ULL},
    {"a pickup point of a table", "pickups", R"({"at": [6.5, 0.1, 4.3], "yaw": 1.9, "content": {"table": "supply"}})", 15186820638193256925ULL},
};

} // namespace

TEST_CASE("world: scene fields: each kind reads its data as it did before its table: the scene digest is the one kept") {
    std::string all;
    std::uint32_t id = 0;
    for (const Kept& kept : kKept) {
        const std::uint64_t digest = PW::SceneDigest(Read(SceneOf(ObjectOf(7, kept.set, kept.data))));
        CHECK_MESSAGE(digest == kept.digest, "[pvp-field-digest] " << std::string(kept.what));
        all += (all.empty() ? "" : ", ") + ObjectOf(++id, kept.set, kept.data);
    }
    CHECK_MESSAGE(PW::SceneDigest(Read(SceneOf(all))) == 5445075556474011159ULL, "[pvp-field-digest] a scene of them all");
}

TEST_CASE("world: scene fields: what the scene digest leaves out, the picture's, is read as it says") {
    // The shipped content with arena 0 furnished by the kept objects that name no item.
    auto content = std::make_shared<PW::GameContent>(*ShippedContent());
    std::string objects;
    for (const std::size_t i : {0U, 1U, 2U, 3U}) {
        objects += (objects.empty() ? "" : ", ") + ObjectOf(static_cast<std::uint32_t>(i) + 1, kKept[i].set, kKept[i].data);
    }
    content->scenes.assign(content->arenas.size(), PW::SceneContent{});
    content->scenes[0] = Read(SceneOf(objects));
    PlayedMatch match(content, Survival());

    const auto is = [](const Math::Vec3& color, const float red, const float green, const float blue) {
        return color.x == red && color.y == green && color.z == blue;
    };
    const auto* door = match.World().Get<PW::DoorShape>(PW::SceneEntity(1));
    REQUIRE(door != nullptr);
    CHECK_MESSAGE(is(door->color, 0.4F, 0.3F, 0.2F), "[pvp-field-picture] a door's color");
    const auto* reach = match.World().Get<PW::InteractionReach>(PW::SceneEntity(1));
    REQUIRE_MESSAGE(reach != nullptr, "[pvp-field-picture] a door with its own reach has it");
    CHECK(reach->metres == 2.7F);
    CHECK_MESSAGE(match.World().Get<PW::InteractionReach>(PW::SceneEntity(2)) == nullptr, "[pvp-field-picture] a door without a reach has none");
    const auto* named = match.World().Get<PW::TargetShape>(PW::SceneEntity(3));
    REQUIRE(named != nullptr);
    CHECK_MESSAGE(is(named->color, 0.9F, 0.5F, 0.1F), "[pvp-field-picture] a target's color");
    CHECK_MESSAGE(named->name == "Target 1", "[pvp-field-picture] a target's name");
    CHECK_MESSAGE(named->bar == PW::TargetBar::Always, "[pvp-field-picture] when a target's bar shows");
    const auto* bare = match.World().Get<PW::TargetShape>(PW::SceneEntity(4));
    REQUIRE(bare != nullptr);
    CHECK_MESSAGE(bare->name.empty(), "[pvp-field-picture] a target without a name");
    CHECK(bare->bar == PW::TargetBar::Engaged);
    CHECK_MESSAGE(bare->health == 1'000'000'000U, "[pvp-field-picture] a target's health is its points in milli-points");
}
