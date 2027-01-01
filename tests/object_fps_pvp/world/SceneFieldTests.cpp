// What the scene kinds read from an object's data (tools-level-objects declaration, judgment K-4): the values kept here
// were read by the readers each kind had before its fields became a table (data/FieldTable.hpp), so a table that reads
// anything else -- a member in another order, a double as a float, an optional member taken as there -- is seen. A Match
// and a Client of two builds compare the same digest. The items and the loot table are the test's own: the shipped
// content may change without these values.
#include <doctest/doctest.h>

#include "SceneFieldSupport.hpp"
#include "WorldTestSupport.hpp"

#include "object_fps_pvp/world/Doors.hpp"
#include "object_fps_pvp/world/Fixtures.hpp"
#include "object_fps_pvp/world/Interaction.hpp"
#include "object_fps_pvp/world/Scene.hpp"
#include "object_fps_pvp/world/Targets.hpp"

#include <span>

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

// The kinds that are a box a player uses (world/Fixtures.hpp).
const Kept kKeptFixtures[] = {
    {"a merchant, every member", "merchants",
     R"({"at": [1.1, 0.2, -3.3], "yaw": 0.7, "size": [0.8, 1.9, 0.7], "color": [0.4, 0.3, 0.2], "reach": 2.7, "merchant": "outfitter"})",
     11790410287223914466ULL},
    {"a merchant without its reach, who is not in the content", "merchants",
     R"({"at": [1.1, 0.2, -3.3], "yaw": 0.7, "size": [0.8, 1.9, 0.7], "color": [0.4, 0.3, 0.2], "merchant": "nobody the content has"})",
     12022396123653138375ULL},
    {"a stash chest", "stash", R"({"at": [2.2, 0.1, 5.7], "yaw": -0.3, "size": [1.2, 0.8, 0.9], "color": [0.5, 0.3, 0.1], "reach": 2.7})",
     16668807877265506390ULL},
    {"a deploy gate, every member", "deploy",
     R"({"at": [6.5, 0.1, 4.3], "yaw": 1.9, "size": [0.2, 2.2, 1.4], "color": [0.2, 0.6, 0.3], "reach": 3.1, "cutscene": "a.timeline"})",
     2425347010311188615ULL},
    {"a deploy gate without its reach and cutscene", "deploy",
     R"({"at": [6.5, 0.1, 4.3], "yaw": 1.9, "size": [0.2, 2.2, 1.4], "color": [0.2, 0.6, 0.3]})", 4972890415986378509ULL},
    {"an extraction point", "extracts", R"({"at": [-7.3, 0.1, 0.9], "yaw": 0.1, "size": [1.2, 2.4, 1.3], "color": [0.2, 0.8, 0.9]})",
     7000778899443593372ULL},
    {"a loot chest, every member", "chests",
     R"({"at": [3.3, 0.1, 8.7], "yaw": -1.7, "size": [1.1, 0.6, 0.7], "color": [0.4, 0.3, 0.2], "reach": 2.7, "slots": 5, "table": "supply"})",
     2261796990108283421ULL},
    {"a loot chest without its reach", "chests",
     R"({"at": [3.3, 0.1, 8.7], "yaw": -1.7, "size": [1.1, 0.6, 0.7], "color": [0.4, 0.3, 0.2], "slots": 24, "table": "other"})",
     11228974982380774156ULL},
    {"a quest board", "quest_boards", R"({"at": [9.9, 0.9, 1.3], "yaw": 1.4, "size": [1.8, 1.2, 0.1], "color": [0.5, 0.4, 0.3], "reach": 2.7})",
     95061008441877618ULL},
};

// Computed from what the reader hashed before a switch could have the state of another.
const Kept kKeptSwitches[] = {
    {"a switch, every member", "switches",
     R"({"at": [3.3, 1.1, 8.7], "yaw": -1.7, "size": [0.2, 0.3, 0.1], "color": [0.4, 0.3, 0.2], "color_on": [0.1, 0.9, 0.2], "starts_on": true,
         "reach": 2.7})",
     7273937627633271756ULL},
    {"a switch without its reach, off", "switches",
     R"({"at": [3.3, 1.1, 8.7], "yaw": -1.7, "size": [0.2, 0.3, 0.1], "color": [0.4, 0.3, 0.2], "color_on": [0.1, 0.9, 0.2], "starts_on": false})",
     11884109158692979886ULL},
};

// Kept again when what a monster leaves came into a point's digest (monster_point/2): with that taken out, the digests
// from before the table came back.
const Kept kKeptMonsters[] = {
    {"a monster point that brings out another", "monsters", R"({"at": [4.4, 0.1, -2.7], "yaw": -1.3, "spawn": "second", "respawn": {"seconds": 7.3}})",
     6350851176750079015ULL},
    {"a monster point without its respawn", "monsters", R"({"at": [4.4, 0.1, -2.7], "yaw": 0.7, "spawn": "first"})", 10101390946179423032ULL},
};

void CheckKept(const std::span<const Kept> objects, const std::uint64_t digestOfAll) {
    std::string all;
    std::uint32_t id = 0;
    for (const Kept& kept : objects) {
        const std::uint64_t digest = PW::SceneDigest(Read(SceneOf(ObjectOf(7, kept.set, kept.data))));
        CHECK_MESSAGE(digest == kept.digest, "[pvp-field-digest] " << std::string(kept.what));
        all += (all.empty() ? "" : ", ") + ObjectOf(++id, kept.set, kept.data);
    }
    CHECK_MESSAGE(PW::SceneDigest(Read(SceneOf(all))) == digestOfAll, "[pvp-field-digest] a scene of them all");
}

} // namespace

TEST_CASE("world: scene fields: each kind reads its data as it did before its table: the scene digest is the one kept") {
    CheckKept(kKept, 5445075556474011159ULL);
}

TEST_CASE("world: scene fields: each fixture reads its data as it did before its table: the scene digest is the one kept") {
    CheckKept(kKeptFixtures, 17972273927919053150ULL);
}

TEST_CASE("world: scene fields: a switch that has no other's state is compared as before there was any: the scene digest is the one kept") {
    CheckKept(kKeptSwitches, 17857011354066843420ULL);
}

TEST_CASE("world: scene fields: a monster point reads its data as it did before its table: the scene digest is the one kept") {
    CheckKept(kKeptMonsters, 2175222939566150997ULL);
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

TEST_CASE("world: scene fields: what a fixture's digest leaves out, the picture's, is read as it says") {
    // The shipped content with arena 0 furnished by the kept fixtures but the chests, whose table is the test's own.
    auto content = std::make_shared<PW::GameContent>(*ShippedContent());
    std::string objects;
    std::uint32_t id = 0;
    for (const Kept& kept : kKeptFixtures) {
        if (std::string(kept.set) != "chests") objects += (objects.empty() ? "" : ", ") + ObjectOf(++id, kept.set, kept.data);
    }
    content->scenes.assign(content->arenas.size(), PW::SceneContent{});
    content->scenes[0] = Read(SceneOf(objects));
    CHECK_MESSAGE(content->scenes[0].objects[3].data.timelines == std::vector<std::string>{"a.timeline"}, "[pvp-field-picture] the timeline a Client loads");
    CHECK(content->scenes[0].objects[4].data.timelines.empty());
    PlayedMatch match(content, Survival());

    const auto is = [](const PW::FixtureShape& shape, const float red, const float green, const float blue) {
        return shape.color.x == red && shape.color.y == green && shape.color.z == blue;
    };
    const auto* merchant = match.World().Get<PW::FixtureShape>(PW::SceneEntity(1));
    REQUIRE(merchant != nullptr);
    CHECK_MESSAGE(is(*merchant, 0.4F, 0.3F, 0.2F), "[pvp-field-picture] a merchant's color");
    const auto* stash = match.World().Get<PW::FixtureShape>(PW::SceneEntity(3));
    REQUIRE(stash != nullptr);
    CHECK_MESSAGE(is(*stash, 0.5F, 0.3F, 0.1F), "[pvp-field-picture] a stash chest's color");
    const auto* cutscene = match.World().Get<PW::DeployCutscene>(PW::SceneEntity(4));
    REQUIRE_MESSAGE(cutscene != nullptr, "[pvp-field-picture] a gate with a cutscene has it");
    CHECK(cutscene->timeline == "a.timeline");
    CHECK_MESSAGE(match.World().Get<PW::DeployCutscene>(PW::SceneEntity(5)) == nullptr, "[pvp-field-picture] a gate without a cutscene has none");
    const auto* reach = match.World().Get<PW::InteractionReach>(PW::SceneEntity(1));
    REQUIRE_MESSAGE(reach != nullptr, "[pvp-field-picture] a merchant with its own reach has it");
    CHECK(reach->metres == 2.7F);
    CHECK_MESSAGE(match.World().Get<PW::InteractionReach>(PW::SceneEntity(2)) == nullptr, "[pvp-field-picture] a merchant without a reach has none");
}
