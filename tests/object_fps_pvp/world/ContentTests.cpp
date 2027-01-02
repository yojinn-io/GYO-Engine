// The content beside the rules (arena-rules-split declaration 3.6, 5): the character's digest and its body read into
// the rig, the arena's digest and a Client whose arena data is not the Match's, and the arena spawns' room for the
// character.
#include <doctest/doctest.h>

#include "WorldTestSupport.hpp"

#include "object_fps_pvp/character/CharacterRig.hpp"
#include "object_fps_pvp/present/Controls.hpp"
#include "object_fps_pvp/present/SoundCues.hpp"
#include "object_fps_pvp/world/Expeditions.hpp"
#include "object_fps_pvp/world/Loot.hpp"
#include "object_fps_pvp/world/MonsterSpawns.hpp"

#include "engine/base/Log.hpp"

#include <algorithm>
#include <filesystem>
#include <string>
#include <tuple>

using namespace object_fps_pvp::test;
namespace sim = object_fps_pvp::sim;

// The tests' own data must not fall behind in silence: a file the game no longer reads, or one no list names any more (its
// shipped file renamed or gone), stops here.
TEST_CASE("world: content: each character, weapon, item, loot table, monster and expedition of the tests' own is read, and is the one the tests play") {
    const std::filesystem::path own = std::filesystem::path(PVP_TEST_DATA_DIR) / "content";
    const PW::GameContent& content = *ShippedContent();
    std::string error;
    std::size_t characters = 0, weapons = 0, items = 0, tables = 0, spawns = 0, trips = 0, settings = 0;
    const auto itemFiles = sim::ParseItemList(ContentFolder::ReadText(std::filesystem::path(PVP_CONTENT_ROOT) / "items" / "items.json"), error);
    REQUIRE_MESSAGE(itemFiles.has_value(), error);
    const std::string lootList = ContentFolder::ReadText(std::filesystem::path(PVP_CONTENT_ROOT) / "loot" / "loot.json");
    const std::string spawnList = ContentFolder::ReadText(std::filesystem::path(PVP_CONTENT_ROOT) / "spawns" / "spawns.json");
    // Listed by the tests themselves: which there are, and which is first, is as much their authors' to change.
    const auto tripFiles = PW::ParseExpeditionList(ContentFolder::ReadText(own / "expeditions" / "expeditions.json"), error);
    REQUIRE_MESSAGE(tripFiles.has_value(), "[pvp-own-content-read] " << error);
    CHECK_MESSAGE(content.expeditions.size() == tripFiles->size(), "[pvp-own-content-played]");
    for (const auto& file : std::filesystem::recursive_directory_iterator(own)) {
        if (!file.is_regular_file() || file.path().extension() != ".json") continue;
        const std::string path = file.path().lexically_relative(own).generic_string();
        CAPTURE(path);
        const std::string text = ContentFolder::ReadText(file.path());
        if (path.starts_with("characters/")) {
            const auto played = std::ranges::find(content.characters.kinds, path.substr(std::string("characters/").size()), &object_fps_pvp::character::CharacterDefinition::file);
            REQUIRE_MESSAGE(played != content.characters.kinds.end(), "[pvp-own-content-played] characters.json does not list it");
            const auto kind = object_fps_pvp::character::ParseCharacter(text, played - content.characters.kinds.begin() == content.characters.player, error);
            REQUIRE_MESSAGE(kind.has_value(), "[pvp-own-content-read] " << error);
            // All its file says but the colors, which are no rule's.
            const auto said = [](const auto& one) {
                return std::tie(one.name, one.bodySize, one.movementAbility, one.stats, one.parts, one.equipmentSlots, one.attacks, one.moods, one.defaultWeapon,
                                one.remainsSeconds, one.solidPart, one.healthBar, one.shownName, one.corpseSlots, one.corpseName);
            };
            CHECK_MESSAGE(said(*played) == said(*kind), "[pvp-own-content-played]");
            ++characters;
        } else if (path.starts_with("weapons/")) {
            auto weapon = sim::ParseWeapon(text, error);
            REQUIRE_MESSAGE(weapon.has_value(), "[pvp-own-content-read] " << error);
            weapon->path = path.substr(std::string("weapons/").size());
            const auto played = std::find_if(content.weapons.begin(), content.weapons.end(), [&](const auto& other) { return other.path == weapon->path; });
            REQUIRE_MESSAGE(played != content.weapons.end(), "[pvp-own-content-played] weapons.json does not list it");
            CHECK_MESSAGE(*played == *weapon, "[pvp-own-content-played]");
            ++weapons;
        } else if (path.starts_with("items/")) {
            auto item = sim::ParseItem(text, error);
            REQUIRE_MESSAGE(item.has_value(), "[pvp-own-content-read] " << error);
            const auto listed = std::find(itemFiles->begin(), itemFiles->end(), path.substr(std::string("items/").size()));
            REQUIRE_MESSAGE(listed != itemFiles->end(), "[pvp-own-content-played] items.json does not list it");
            const auto played = content.items.begin() + (listed - itemFiles->begin());
            item->weapon = played->weapon;  // the table's index, which the file does not say
            CHECK_MESSAGE(*played == *item, "[pvp-own-content-played]");
            ++items;
        } else if (path.starts_with("spawns/")) {
            const auto spawn = PW::ParseMonsterSpawn(text, content.characters, content.brains, content.loot, error);
            REQUIRE_MESSAGE(spawn.has_value(), "[pvp-own-content-read] " << error);
            REQUIRE_MESSAGE(spawnList.find('"' + path.substr(std::string("spawns/").size()) + '"') != std::string::npos, "[pvp-own-content-played] spawns.json does not list it");
            const auto played = std::find_if(content.monsterSpawns.begin(), content.monsterSpawns.end(), [&](const auto& other) { return path == "spawns/" + other.id + ".json"; });
            REQUIRE_MESSAGE(played != content.monsterSpawns.end(), "[pvp-own-content-played] no monster has its file's name");
            CHECK_MESSAGE(*played == *spawn, "[pvp-own-content-played]");
            ++spawns;
        } else if (path.starts_with("expeditions/")) {
            if (path == "expeditions/expeditions.json") continue;
            const auto read = PW::ParseExpedition(text, error);
            REQUIRE_MESSAGE(read.has_value(), "[pvp-own-content-read] " << error);
            const auto trip = PW::ResolveExpedition(*read, content.arenas, content.rules.stages, error);
            REQUIRE_MESSAGE(trip.has_value(), "[pvp-own-content-read] " << error);
            const auto listed = std::find(tripFiles->begin(), tripFiles->end(), path.substr(std::string("expeditions/").size()));
            REQUIRE_MESSAGE(listed != tripFiles->end(), "[pvp-own-content-played] expeditions.json does not list it");
            const auto at = static_cast<std::size_t>(listed - tripFiles->begin());
            REQUIRE_MESSAGE(at < content.expeditions.size(), "[pvp-own-content-played]");
            const PW::ExpeditionContent& played = content.expeditions[at];
            const bool isOne = played.id == trip->id && played.name == trip->name && played.afterLast == trip->afterLast && played.afterFailure == trip->afterFailure &&
                               std::equal(played.legs.begin(), played.legs.end(), trip->legs.begin(), trip->legs.end(),
                                          [](const auto& a, const auto& b) { return a.arena == b.arena && a.stage == b.stage; });
            CHECK_MESSAGE(isOne, "[pvp-own-content-played]");
            ++trips;
        } else if (path == object_fps_pvp::present::kSoundSettingsFile || path == object_fps_pvp::present::kControlsFile) {
            const bool isRead = path == object_fps_pvp::present::kControlsFile ? object_fps_pvp::present::ParseControlsSettings(text, error).has_value()
                                                                              : object_fps_pvp::present::ParseSoundSettings(text, error).has_value();
            REQUIRE_MESSAGE(isRead, "[pvp-own-content-read] " << error);
            // A World is made without them; a Client reads them from its content.
            CHECK_MESSAGE(ContentFolder::ReadText(std::filesystem::path(PVP_CONTENT_ROOT) / path) == text, "[pvp-own-content-played]");
            ++settings;
        } else {
            REQUIRE_MESSAGE(path.starts_with("loot/"), "[pvp-own-content-played] a file of no kind the tests have");
            REQUIRE_MESSAGE(lootList.find('"' + path.substr(std::string("loot/").size()) + '"') != std::string::npos, "[pvp-own-content-played] loot.json does not list it");
            const auto played = std::find_if(content.loot.begin(), content.loot.end(), [&](const auto& other) { return path == "loot/" + other.id + ".json"; });
            REQUIRE_MESSAGE(played != content.loot.end(), "[pvp-own-content-played] no table has its file's name");
            // A table names the ones listed before it.
            const auto table = PW::ParseLootTable(text, {content.weapons, content.items}, {content.loot.begin(), played}, error);
            REQUIRE_MESSAGE(table.has_value(), "[pvp-own-content-read] " << error);
            CHECK_MESSAGE(*played == *table, "[pvp-own-content-played]");
            ++tables;
        }
    }
    CHECK_MESSAGE((characters > 0 && weapons > 0 && items > 0 && tables > 0 && spawns > 0 && trips > 0 && settings == 2),
                  "[pvp-own-content-played] " << characters << " characters, " << weapons << " weapons, " << items << " items, " << tables << " tables, " << spawns
                                              << " monsters, " << trips << " expeditions, " << settings << " settings");
}

TEST_CASE("world: the character digest follows the body model's id, the body, the movement, the skeleton, the clips, the profile, the masks, the animation rules and the hit shapes") {
    // The user's decision U1 (mode-config declaration 11.7). One value changed at a time: each gives another digest.
    const auto& shipped = ShippedContent()->characters;
    const std::uint64_t base = PW::CharacterDigest(shipped);
    CHECK(base == ShippedContent()->characterDigest);
    CHECK(PW::CharacterDigest(shipped) == base);
    const auto changed = [&](const auto& change) {
        object_fps_pvp::character::CharacterTable characters = shipped;
        change(characters.kinds[characters.player]);
        return PW::CharacterDigest(characters);
    };
    const auto modelChanged = [&](const auto& change) {
        return changed([&](auto& kind) {
            auto rig = std::make_shared<object_fps_pvp::character::CharacterRig>(*kind.rig);
            change(*rig);
            kind.rig = rig;
        });
    };
    CHECK_MESSAGE(modelChanged([](auto& rig) { rig.bodyAssetId += "_other"; }) != base, "characterDigest: the body model's id");
    CHECK_MESSAGE(changed([](auto& kind) { kind.bodySize.height += 0.01F; }) != base, "[pvp-character-digest-body] the body's height");
    CHECK_MESSAGE(changed([](auto& kind) { kind.bodySize.radius += 0.01F; }) != base, "[pvp-character-digest-body] the body's radius");
    CHECK_MESSAGE(changed([](auto& kind) { kind.bodySize.eyeHeight += 0.01F; }) != base, "[pvp-character-digest-body] the eye's height");
    CHECK_MESSAGE(changed([](auto& kind) { kind.bodySize.crouchHeight += 0.01F; }) != base, "[pvp-character-digest-body] the crouched body");
    CHECK_MESSAGE(changed([](auto& kind) { kind.bodySize.crouchEyeHeight += 0.01F; }) != base, "[pvp-character-digest-body] the crouched eye");
    CHECK_MESSAGE(changed([](auto& kind) { kind.bodySize.crouchWalkEyeHeight += 0.01F; }) != base, "[pvp-character-digest-body] the crouched walk's eye");
    CHECK_MESSAGE(changed([](auto& kind) { kind.movementAbility->movementSpeed += 0.5F; }) != base, "[pvp-character-digest-movement] the movement speed");
    CHECK_MESSAGE(changed([](auto& kind) { kind.movementAbility->crouchSpeedScale -= 0.1F; }) != base, "[pvp-character-digest-movement] the crouch speed scale");
    CHECK_MESSAGE(changed([](auto& kind) { kind.movementAbility->jumpSpeed += 0.5F; }) != base, "[pvp-character-digest-movement] the jump speed");
    CHECK_MESSAGE(changed([](auto& kind) { kind.movementAbility->sprintSpeedScale += 0.5F; }) != base, "[pvp-character-digest-movement] the sprint speed scale");
    CHECK_MESSAGE(changed([](auto& kind) { kind.movementAbility->stepHeight += 0.5F; }) != base, "[pvp-character-digest-movement] the step height");
    CHECK_MESSAGE(changed([](auto& kind) { kind.movementAbility->turnDegreesPerSecond += 90.0F; }) != base, "[pvp-character-digest-movement] the turn");
    CHECK_MESSAGE(modelChanged([](auto& rig) {
                      auto body = std::make_shared<GYO::Engine::Model::ModelData>(*rig.body);
                      body->nodes.back().rest.translation.y += 0.01F;
                      rig.body = body;
                  }) != base,
                  "characterDigest: the skeleton");
    CHECK_MESSAGE(modelChanged([](auto& rig) {
                      for (auto& clip : rig.clips) {
                          for (auto& track : clip.tracks) {
                              if (!track.rotation.values.empty()) {
                                  track.rotation.values.front().x += 0.01F;
                                  return;
                              }
                          }
                      }
                  }) != base,
                  "characterDigest: the clips");
    // What picks the clips (the profile with the weapons' rules), where they are in the pool, the masks, and the equipment and
    // the weapon a player's holding means.
    CHECK_MESSAGE(modelChanged([](auto& rig) { rig.profile.rules.front().priority += 1; }) != base, "[tp-digest-sets] characterDigest: a rule");
    CHECK_MESSAGE(modelChanged([](auto& rig) { rig.profile.rules.pop_back(); }) != base, "[tp-digest-sets] characterDigest: the rules' count");
    CHECK_MESSAGE(modelChanged([](auto& rig) { std::swap(rig.binding.clips[0], rig.binding.clips[1]); }) != base,
                  "[tp-digest-sets] characterDigest: a clip's place in the pool");
    CHECK_MESSAGE(modelChanged([](auto& rig) { rig.binding.masks[0][0] = 0.5F; }) != base, "[tp-digest-masks] characterDigest: a mask's weight");
    CHECK_MESSAGE(modelChanged([](auto& rig) { rig.slots.equipment.values[1] = rig.slots.equipment.values[0]; }) != base,
                  "[tp-digest-sets] characterDigest: the equipment a holding means");
    CHECK_MESSAGE(modelChanged([](auto& rig) { rig.slots.weapon.values.pop_back(); }) != base,
                  "[tp-digest-sets] characterDigest: the weapon each holding means");
    CHECK_MESSAGE(modelChanged([](auto& rig) { rig.rules.shotSecondsByHolding[1] += 0.1; }) != base, "[tp-digest-shot-seconds] characterDigest: a holding's shot span");
    // The default weapon and the fists' table (the set 3: HoldingOf the fists, the weapon table's third).
    CHECK_MESSAGE(changed([](auto& kind) { kind.defaultWeapon = "patchwood_ak/weapon.json"; }) != base,
                  "[pvp-default-weapon-digest] characterDigest: the default weapon");
    const auto fistsShot = GYO::Engine::Animation::FindRule(shipped.Player().rig->profile, "action.unarmed_shoot");
    REQUIRE(fistsShot.has_value());
    REQUIRE(shipped.Player().rig->profile.rules[*fistsShot].source.clips.size() == 2U);
    CHECK_MESSAGE(modelChanged([&](auto& rig) {
                      auto& punches = rig.profile.rules[*fistsShot].source.clips;
                      std::swap(punches[0], punches[1]);
                  }) != base,
                  "[tp-digest-fists] characterDigest: the fists' punches' order (the shot's clip picks by it)");
    CHECK_MESSAGE(modelChanged([&](auto& rig) { rig.profile.rules[*fistsShot].source.clips.pop_back(); }) != base,
                  "[tp-digest-fists] characterDigest: one punch fewer");
    CHECK_MESSAGE(modelChanged([](auto& rig) { rig.rules.shotSecondsByHolding[3] += 0.1; }) != base, "[tp-digest-fists] characterDigest: the fists' shot span");
    CHECK_MESSAGE(modelChanged([](auto& rig) { rig.rules.walkCycleDistance += 0.1; }) != base, "characterDigest: the animation rules");
    CHECK_MESSAGE(changed([](auto& kind) { kind.hitShapes.back().radius += 0.01F; }) != base, "characterDigest: the hit shapes");
    using Shape = object_fps_pvp::character::HitShapeDefinition;
    const auto shapeChanged = [&](const auto& change) { return changed([&](auto& kind) { change(kind.hitShapes.back()); }) != base; };
    CHECK_MESSAGE(shapeChanged([](Shape& shape) { shape.part = PartNamed("head"); }), "[lt-digest-shape] its part");
    CHECK_MESSAGE(shapeChanged([](Shape& shape) { shape.kind = Shape::Kind::Box; }), "[lt-digest-shape] its kind");
    CHECK_MESSAGE(shapeChanged([](Shape& shape) { shape.bones.reset(); }), "[lt-digest-shape] on the entity, not the bones");
    CHECK_MESSAGE(shapeChanged([](Shape& shape) { shape.bones->to += 1; }), "[lt-digest-shape] its bones");
    CHECK_MESSAGE(shapeChanged([](Shape& shape) { shape.offset.x += 0.1F; }), "[lt-digest-shape] its offset");
    CHECK_MESSAGE(shapeChanged([](Shape& shape) { shape.offsetTo.x += 0.1F; }), "[lt-digest-shape] its other end");
    CHECK_MESSAGE(shapeChanged([](Shape& shape) { shape.half.y += 0.1F; }), "[lt-digest-shape] its half extents");
    CHECK_MESSAGE(changed([](auto& kind) { kind.labelShape.reset(); }) != base, "[lt-digest-shape] what the name hangs from");
    // Nothing given is not the first of what can be given.
    CHECK_MESSAGE(changed([](auto& kind) { kind.hitShapes.back().bones.reset(); }) !=
                      changed([](auto& kind) { kind.hitShapes.back().bones = Shape::Bones{0, 0}; }),
                  "[lt-digest-none] on the entity, or on the first bone");
    for (const std::size_t label : {0U, 1U}) {
        CAPTURE(label);
        CHECK_MESSAGE(changed([](auto& kind) { kind.labelShape.reset(); }) != changed([&](auto& kind) { kind.labelShape = label; }),
                      "[lt-digest-none] no label, or on this shape");
    }
    CHECK_MESSAGE(changed([](auto& kind) { kind.parts.list[0].maximumHp.reset(); }) != changed([](auto& kind) { kind.parts.list[0].maximumHp = 0; }),
                  "[lt-digest-none] no HP of its own, or none left");
}

TEST_CASE("world: the arena digest follows the arena's own values -- map, bounds, floor, kill height, spawns -- not its id, scene, sky or nav") {
    const auto& content = *ShippedContent();
    const std::uint64_t base = PW::ArenaDigest(content.arenas[0]);
    const auto changed = [&](const auto& change) {
        sim::ArenaContent copy = content.arenas[0];
        change(copy);
        return PW::ArenaDigest(copy);
    };
    CHECK(changed([](sim::ArenaContent&) {}) == base);
    CHECK(PW::ArenaDigest(content.arenas[1]) != base);
    CHECK_MESSAGE(changed([](auto& a) { a.map += "_other"; }) != base, "[pvp-arena-digest] the map");
    CHECK_MESSAGE(changed([](auto& a) { a.width += 1.0F; }) != base, "[pvp-arena-digest] the width");
    CHECK_MESSAGE(changed([](auto& a) { a.depth += 1.0F; }) != base, "[pvp-arena-digest] the depth");
    CHECK_MESSAGE(changed([](auto& a) { a.floor.reset(); }) != base, "[pvp-arena-digest] no floor");
    CHECK_MESSAGE(changed([](auto& a) { a.floor = 0.5F; }) != base, "[pvp-arena-digest] the floor's height");
    CHECK_MESSAGE(changed([](auto& a) { a.killHeight -= 1.0F; }) != base, "[pvp-arena-digest] the kill height");
    CHECK_MESSAGE(changed([](auto& a) { a.spawns[1].position.z += 1.0F; }) != base, "[pvp-arena-digest] a spawn's position");
    CHECK_MESSAGE(changed([](auto& a) { a.spawns[1].yaw += 0.1F; }) != base, "[pvp-arena-digest] a spawn's yaw");
    CHECK_MESSAGE(changed([](auto& a) { a.spawns.pop_back(); }) != base, "[pvp-arena-digest] the spawns");
    // Its id is compared on its own; its scene's content is (the scene's own comparison).
    CHECK(changed([](auto& a) { a.id += "_other"; }) == base);
    CHECK(changed([](auto& a) { a.scene = "scenes/other.json"; }) == base);
    // Its sky is the picture's: another one is still the same arena to play on.
    CHECK_MESSAGE(changed([](auto& a) { a.sky = "other"; }) == base, "[pvp-sky-digest]");
    // So is its ambience the sound's.
    CHECK_MESSAGE(changed([](auto& a) { a.ambience = object_fps_pvp::data::Ambience{"other", 1.0F}; }) == base, "[pvp-ambience-digest]");
    // Its surfaces are the authority's: a Client without them plays on it.
    CHECK_MESSAGE(changed([](auto& a) { a.nav.reset(); }) == base, "[mp-nav-digest]");
}

TEST_CASE("world: a Client whose arena has another spawn than the Match's, with the same id and walls, is a content mismatch (arena data)") {
    auto other = std::make_shared<PW::GameContent>(*ShippedContent());
    other->arenas[0].spawns[1].position.z += 1.0F;
    Session session(1, 4, 0, other);
    session.Frames(90);
    const PW::ContentMismatch& mismatch = *session.Client(0).Resource<PW::ContentMismatch>();
    CHECK_MESSAGE(mismatch.kind == PW::MismatchKind::ArenaData, "[pvp-arena-data-mismatch] " << mismatch.reason);
    CHECK_MESSAGE(mismatch.reason.find("arena 'pvp_training_v1' differs from the Match's (arena digest") != std::string::npos, mismatch.reason);
    CHECK(mismatch.matchArena == "pvp_training_v1");
}

TEST_CASE("world: the content says whether it carries private animations; a private_assets.json that does not read is refused") {
    ContentFolder folder;
    std::string error;
    const auto without = PW::LoadGameContent(folder.root.string(), error);
    REQUIRE_MESSAGE(without.has_value(), error);
    CHECK_MESSAGE(!without->privateAssets.has_value(), "[pvp-private-none]");
    folder.Write("private_assets.json", R"({"version": 1, "code": "3f9a1c27"})");
    const auto with = PW::LoadGameContent(folder.root.string(), error);
    REQUIRE_MESSAGE(with.has_value(), error);
    REQUIRE_MESSAGE(with->privateAssets.has_value(), "[pvp-private-read]");
    CHECK(with->privateAssets->code == "3f9a1c27");
    CHECK_MESSAGE(with->characterDigest == without->characterDigest, "[pvp-private-digest] a pack no character uses keeps no one out");
    for (const char* wrong : {R"({"version": 2, "code": "3f9a1c27"})", R"({"version": 1})", R"({"version": 1, "code": "3f9a1c2"})",
                              R"({"version": 1, "code": "3F9A1C27"})", R"({"version": 1, "code": "3f9a1c27", "more": 1})", "[]", ""}) {
        CAPTURE(wrong);
        folder.Write("private_assets.json", wrong);
        CHECK_FALSE_MESSAGE(PW::LoadGameContent(folder.root.string(), error).has_value(), "[pvp-private-refused]");
        CHECK_MESSAGE(error.find("private_assets.json: ") != std::string::npos, "[pvp-private-refused] " << error);
    }
}

// As the assembly leaves a private animation (build/assemble_runtime.py): its entry behind the public ones of the one
// catalog, its file among theirs.
TEST_CASE("world: a character's clips come from public and private models at once") {
    ContentFolder folder;
    std::string catalog = ContentFolder::ReadText(folder.root / "asset_catalog.json");
    const std::string was = "characters/player/animations/boxing_guard.fbx";
    const std::string line = R"({"id": "object_fps_pvp.model.player.boxing_guard", "type": "model", "path": ")" + was +
                             R"(", "settings": {"meshes": false, "textures": false}})";
    const std::size_t at = catalog.find(line);
    REQUIRE(at != std::string::npos);
    catalog.erase(at, line.size() + 1);
    std::string moved = line;
    moved.replace(moved.find(was), was.size(), "characters/player/private/guard.fbx");
    catalog.insert(catalog.rfind(']'), "," + moved);
    std::filesystem::create_directories(folder.root / "characters/player/private");
    std::filesystem::rename(folder.root / was, folder.root / "characters/player/private/guard.fbx");
    folder.Write("asset_catalog.json", catalog);
    folder.Write("private_assets.json", R"({"version": 1, "code": "3f9a1c27"})");
    std::string error;
    const auto mixed = PW::LoadGameContent(folder.root.string(), error);
    REQUIRE_MESSAGE(mixed.has_value(), "[pvp-private-mixed] " << error);
    CHECK_MESSAGE(mixed->characterDigest == ShippedContent()->characterDigest, "[pvp-private-mixed] the same clips: the same characters");
}

TEST_CASE("world: the character's body is read from its file and leaves the model as large as it is made; version 1 is refused") {
    ContentFolder folder;
    std::string error;
    const auto shipped = PW::LoadGameContent(folder.root.string(), error);
    REQUIRE_MESSAGE(shipped.has_value(), error);
    CHECK(shipped->characters.Player().bodySize == ShippedContent()->characters.Player().bodySize);
    CHECK_MESSAGE(shipped->characters.Player().rig->modelHeight == doctest::Approx(1.8F), "[rs-size]");
    folder.Character(CharacterVersion(), R"({"height": 2.7, "radius": 0.3, "eye_height": 2.4, "crouch_height": 1.5, "crouch_eye_height": 1.3})");
    const auto tall = PW::LoadGameContent(folder.root.string(), error);
    REQUIRE_MESSAGE(tall.has_value(), error);
    const object_fps_pvp::sim::BodySize& body = tall->characters.Player().bodySize;
    CHECK_MESSAGE(body.height == 2.7F, "[pvp-character-body-read] " << body.height);
    CHECK(body.radius == 0.3F);
    CHECK(body.eyeHeight == 2.4F);
    CHECK(body.crouchHeight == 1.5F);
    CHECK(body.crouchEyeHeight == 1.3F);
    CHECK_MESSAGE(tall->characters.Player().rig->modelHeight == shipped->characters.Player().rig->modelHeight, "[rs-size] whatever the body's height");
    // Nor is it struck any larger: the shipped body is as tall as its model, so only another height shows it.
    const auto placed = [](const object_fps_pvp::character::CharacterDefinition& kind) {
        return object_fps_pvp::character::PlaceHitShapes(kind, object_fps_pvp::character::RestNodes(*kind.rig->body), {1.0F, 2.0F, 3.0F}, 0.5F);
    };
    const auto as = placed(shipped->characters.Player());
    const auto same = placed(tall->characters.Player());
    REQUIRE((!as.empty() && as.size() == same.size()));
    for (std::size_t i = 0; i < as.size(); ++i) {
        CAPTURE(i);
        CHECK_MESSAGE(as[i].radius == same[i].radius, "[rs-size-struck]");
        CHECK_MESSAGE(GYO::Engine::Math::Length(as[i].a - same[i].a) == 0.0F, "[rs-size-struck]");
        CHECK_MESSAGE(GYO::Engine::Math::Length(as[i].b - same[i].b) == 0.0F, "[rs-size-struck]");
    }
    // Twice as tall as the model and more: told once, and drawn as it is made all the same.
    {
        static std::vector<std::string> told;
        told.clear();
        const auto before = GYO::Engine::Base::SetLogHandler([](const GYO::Engine::Base::LogMessage& message) noexcept {
            if (message.text.find("in its body.height") != std::string_view::npos) told.emplace_back(message.text);
        });
        folder.Character(CharacterVersion(), R"({"height": 2.7, "radius": 0.3, "eye_height": 2.4, "crouch_height": 1.5, "crouch_eye_height": 1.3})");
        const auto quiet = PW::LoadGameContent(folder.root.string(), error);
        const std::size_t atHalfAgain = told.size();
        folder.Character(CharacterVersion(), R"({"height": 4.0, "radius": 0.3, "eye_height": 2.4, "crouch_height": 1.5, "crouch_eye_height": 1.3})");
        const auto apart = PW::LoadGameContent(folder.root.string(), error);
        GYO::Engine::Base::SetLogHandler(before);
        REQUIRE_MESSAGE((quiet.has_value() && apart.has_value()), error);
        CHECK_MESSAGE(atHalfAgain == 0, "[rs-size-told] a hat's difference");
        CHECK_MESSAGE(told.size() == 1, "[rs-size-told] " << told.size());
        CHECK_MESSAGE(apart->characters.Player().rig->modelHeight == shipped->characters.Player().rig->modelHeight, "[rs-size]");
    }
    CHECK(tall->characterDigest != ShippedContent()->characterDigest);
    // A body the reader refuses, and a character file of version 1 (no body), do not load.
    folder.Character(CharacterVersion(), R"({"height": 1.8, "radius": 0.25, "eye_height": 2})");
    CHECK_FALSE(PW::LoadGameContent(folder.root.string(), error).has_value());
    CHECK_MESSAGE(error.find("an eye is above the top of its body") != std::string::npos, error);
    folder.Character("1", R"({})");
    CHECK_FALSE_MESSAGE(PW::LoadGameContent(folder.root.string(), error).has_value(), "[pvp-character-version] version 1 loaded");
    CHECK_MESSAGE(error.find("character.json: unsupported version") != std::string::npos, "[pvp-character-version] " << error);
    // Version 3 had no movement (the character's speeds and jump were the rules'): not read as version 4.
    folder.Character("3", R"({})");
    CHECK_FALSE_MESSAGE(PW::LoadGameContent(folder.root.string(), error).has_value(), "[pvp-character-version] version 3 loaded");
    CHECK_MESSAGE(error.find("character.json: unsupported version") != std::string::npos, "[pvp-character-version] " << error);
    // Version 4 had no default weapon (an empty hand fired nothing): not read as version 5.
    folder.Character("4", R"({"height": 1.8, "radius": 0.25, "eye_height": 1.6, "crouch_height": 1.2, "crouch_eye_height": 1.0})");
    CHECK_FALSE_MESSAGE(PW::LoadGameContent(folder.root.string(), error).has_value(), "[pvp-character-version] version 4 loaded");
    CHECK_MESSAGE(error.find("character.json: unsupported version") != std::string::npos, "[pvp-character-version] " << error);
    // Version 5 named an animation set, not a profile and masks: not read as version 6.
    folder.Character("5", R"({"height": 1.8, "radius": 0.25, "eye_height": 1.6, "crouch_height": 1.2, "crouch_eye_height": 1.0})");
    CHECK_FALSE_MESSAGE(PW::LoadGameContent(folder.root.string(), error).has_value(), "[pvp-character-version] version 5 loaded");
    CHECK_MESSAGE(error.find("character.json: unsupported version") != std::string::npos, "[pvp-character-version] " << error);
    // Version 6 gave the damage of a fixed head, body and leg, no list of parts: not read as version 7.
    folder.Character("6", R"({"height": 1.8, "radius": 0.25, "eye_height": 1.6, "crouch_height": 1.2, "crouch_eye_height": 1.0})");
    CHECK_FALSE_MESSAGE(PW::LoadGameContent(folder.root.string(), error).has_value(), "[pvp-character-version] version 6 loaded");
    CHECK_MESSAGE(error.find("character.json: unsupported version") != std::string::npos, "[pvp-character-version] " << error);
    // Version 7 did not say which slots wield what they hold: not read as version 8.
    folder.Character("7", R"({"height": 1.8, "radius": 0.25, "eye_height": 1.6, "crouch_height": 1.2, "crouch_eye_height": 1.0})");
    CHECK_FALSE_MESSAGE(PW::LoadGameContent(folder.root.string(), error).has_value(), "[pvp-character-version] version 7 loaded");
    CHECK_MESSAGE(error.find("character.json: unsupported version") != std::string::npos, "[pvp-character-version] " << error);
    // Version 8 did not say how the character moves: not read as version 9.
    folder.Character("8", R"({"height": 1.8, "radius": 0.25, "eye_height": 1.6, "crouch_height": 1.2, "crouch_eye_height": 1.0})");
    CHECK_FALSE_MESSAGE(PW::LoadGameContent(folder.root.string(), error).has_value(), "[pvp-character-version] version 8 loaded");
    CHECK_MESSAGE(error.find("character.json: unsupported version") != std::string::npos, "[pvp-character-version] " << error);
    // Version 9 gave a movement's absent members the players' values: not read as version 10.
    folder.Character("9", R"({"height": 1.8, "radius": 0.25, "eye_height": 1.6, "crouch_height": 1.2, "crouch_eye_height": 1.0})");
    CHECK_FALSE_MESSAGE(PW::LoadGameContent(folder.root.string(), error).has_value(), "[pvp-character-version] version 9 loaded");
    CHECK_MESSAGE(error.find("character.json: unsupported version") != std::string::npos, "[pvp-character-version] " << error);
    // Version 10 had no attacks: not read as version 11.
    folder.Character("10", R"({"height": 1.8, "radius": 0.25, "eye_height": 1.6, "crouch_height": 1.2, "crouch_eye_height": 1.0})");
    CHECK_FALSE_MESSAGE(PW::LoadGameContent(folder.root.string(), error).has_value(), "[pvp-character-version] version 10 loaded");
    CHECK_MESSAGE(error.find("character.json: unsupported version") != std::string::npos, "[pvp-character-version] " << error);
    // Version 11 had no corpse_slots: not read as version 12.
    folder.Character("11", R"({"height": 1.8, "radius": 0.25, "eye_height": 1.6, "crouch_height": 1.2, "crouch_eye_height": 1.0})");
    CHECK_FALSE_MESSAGE(PW::LoadGameContent(folder.root.string(), error).has_value(), "[pvp-character-version] version 11 loaded");
    CHECK_MESSAGE(error.find("character.json: unsupported version") != std::string::npos, "[pvp-character-version] " << error);
    // Version 12 had arcs alone for its attacks: not read as version 13.
    folder.Character("12", R"({"height": 1.8, "radius": 0.25, "eye_height": 1.6, "crouch_height": 1.2, "crouch_eye_height": 1.0})");
    CHECK_FALSE_MESSAGE(PW::LoadGameContent(folder.root.string(), error).has_value(), "[pvp-character-version] version 12 loaded");
    CHECK_MESSAGE(error.find("character.json: unsupported version") != std::string::npos, "[pvp-character-version] " << error);
    // Version 13 had no corpse_name: not read as version 14.
    folder.Character("13", R"({"height": 1.8, "radius": 0.25, "eye_height": 1.6, "crouch_height": 1.2, "crouch_eye_height": 1.0})");
    CHECK_FALSE_MESSAGE(PW::LoadGameContent(folder.root.string(), error).has_value(), "[pvp-character-version] version 13 loaded");
    CHECK_MESSAGE(error.find("character.json: unsupported version") != std::string::npos, "[pvp-character-version] " << error);
    // Version 14 had no gives in its attacks: not read as version 15.
    folder.Character("14", R"({"height": 1.8, "radius": 0.25, "eye_height": 1.6, "crouch_height": 1.2, "crouch_eye_height": 1.0})");
    CHECK_FALSE_MESSAGE(PW::LoadGameContent(folder.root.string(), error).has_value(), "[pvp-character-version] version 14 loaded");
    CHECK_MESSAGE(error.find("character.json: unsupported version") != std::string::npos, "[pvp-character-version] " << error);
    // Version 15 had no solid_part and no health_bar: not read as version 16.
    folder.Character("15", R"({"height": 1.8, "radius": 0.25, "eye_height": 1.6, "crouch_height": 1.2, "crouch_eye_height": 1.0})");
    CHECK_FALSE_MESSAGE(PW::LoadGameContent(folder.root.string(), error).has_value(), "[pvp-character-version] version 15 loaded");
    CHECK_MESSAGE(error.find("character.json: unsupported version") != std::string::npos, "[pvp-character-version] " << error);
    // Version 16 had no moods: not read as version 17.
    folder.Character("16", R"({"height": 1.8, "radius": 0.25, "eye_height": 1.6, "crouch_height": 1.2, "crouch_eye_height": 1.0})");
    CHECK_FALSE_MESSAGE(PW::LoadGameContent(folder.root.string(), error).has_value(), "[pvp-character-version] version 16 loaded");
    CHECK_MESSAGE(error.find("character.json: unsupported version") != std::string::npos, "[pvp-character-version] " << error);
    // Version 17 had animation_binding, its translation_scale among it: not read as version 18.
    folder.Character("17", R"({"height": 1.8, "radius": 0.25, "eye_height": 1.6, "crouch_height": 1.2, "crouch_eye_height": 1.0})");
    CHECK_FALSE_MESSAGE(PW::LoadGameContent(folder.root.string(), error).has_value(), "[pvp-character-version] version 17 loaded");
    CHECK_MESSAGE(error.find("character.json: unsupported version") != std::string::npos, "[pvp-character-version] " << error);
    // Version 19 had no crouch_walk_eye_height: not read as version 20.
    folder.Character("19", R"({"height": 1.8, "radius": 0.25, "eye_height": 1.6, "crouch_height": 1.2, "crouch_eye_height": 1.0})");
    CHECK_FALSE_MESSAGE(PW::LoadGameContent(folder.root.string(), error).has_value(), "[pvp-character-version] version 19 loaded");
    CHECK_MESSAGE(error.find("character.json: unsupported version") != std::string::npos, "[pvp-character-version] " << error);
    // Version 20 had its parts' colors in blocks and no id: not read as version 21.
    folder.Character("20", R"({"height": 1.8, "radius": 0.25, "eye_height": 1.6, "crouch_height": 1.2, "crouch_eye_height": 1.0})");
    CHECK_FALSE_MESSAGE(PW::LoadGameContent(folder.root.string(), error).has_value(), "[pvp-character-version] version 20 loaded");
    CHECK_MESSAGE(error.find("character.json: unsupported version") != std::string::npos, "[pvp-character-version] " << error);
}

TEST_CASE("world: the character's movement is read from its file into the rig and the rules; it is the character's digest, not the rules'") {
    ContentFolder folder;
    std::string error;
    const auto shipped = PW::LoadGameContent(folder.root.string(), error);
    REQUIRE_MESSAGE(shipped.has_value(), error);
    CHECK(shipped->characters.Player().movementAbility == ShippedContent()->characters.Player().movementAbility);
    // Every value here differs from the shipped one: read from this file, not from the shipped content.
    folder.CharacterMovement(R"({"mode": "walk", "movement_speed": 5.5, "crouch_speed_scale": 0.25, "jump_speed": 6, "sprint_speed_scale": 2})");
    const auto fast = PW::LoadGameContent(folder.root.string(), error);
    REQUIRE_MESSAGE(fast.has_value(), error);
    const object_fps_pvp::sim::MovementAbility& ability = *fast->characters.Player().movementAbility;
    CHECK_MESSAGE(ability.movementSpeed == 5.5F, "[pvp-character-movement-read] " << ability.movementSpeed);
    CHECK(ability.crouchSpeedScale == 0.25F);
    CHECK(ability.jumpSpeed == 6.0F);
    CHECK(ability.sprintSpeedScale == 2.0F);
    // The World plays it: GameRulesOf copies it with the body.
    const PW::PlayedRules played = fast->RulesOf(PW::WorldEnd::Match, 0, 0);
    CHECK_MESSAGE(PW::GameRulesOf(*fast, played.tables, 0).characters.Player().movementAbility == ability, "[pvp-character-movement-read] the World's copy");
    // [pvp-character-digest-movement]: the character's digest moves, the rules' does not.
    CHECK_MESSAGE(fast->characterDigest != shipped->characterDigest, "[pvp-character-digest-movement] the character's movement");
    CHECK_MESSAGE(played.digest == shipped->RulesOf(PW::WorldEnd::Match, 0, 0).digest, "[pvp-character-digest-movement] the rules digest moved");
    // A movement the reader refuses does not load.
    folder.CharacterMovement(R"({"mode": "walk", "jump_height": 0.6})");
    CHECK_FALSE(PW::LoadGameContent(folder.root.string(), error).has_value());
    CHECK_MESSAGE(error.find("movement takes no 'jump_height'") != std::string::npos, error);
}

TEST_CASE("world: content whose arena has a spawn closer to the bounds than the character's radius does not load") {
    ContentFolder folder;
    const auto arena = [](const std::string& x) {
        return R"({"version": 5, "id": "edge", "width": 10, "depth": 10, "map": "object_fps_pvp.map.pvp_arena", "kill_height": -10,)"
               R"( "spawns": [{"position": [)" + x + R"(, 0, 5], "yaw": 0}, {"position": [5, 0, 5], "yaw": 0}]})";
    };
    const float radius = ShippedContent()->characters.Player().bodySize.radius;
    std::string error;
    // Exactly the radius from the bound: room enough.
    folder.Arenas({{"edge.json", arena(std::to_string(radius))}});
    const auto fits = PW::LoadGameContent(folder.root.string(), error);
    REQUIRE_MESSAGE(fits.has_value(), error);
    CHECK(fits->arenas.front().spawns.front().position.x == radius);
    // Inside the arena (the arena file reads) but closer than the radius: the content does not load.
    folder.Arenas({{"edge.json", arena("0.1")}});
    REQUIRE(sim::ParseArena(ContentFolder::ReadText(folder.root / "maps" / "edge.json"), error).has_value());
    CHECK_FALSE_MESSAGE(PW::LoadGameContent(folder.root.string(), error).has_value(), "[pvp-spawn-radius-unchecked]");
    CHECK_MESSAGE(error.find("edge.json: spawn 0 of arena 'edge' is outside the bounds for the character's radius") != std::string::npos, error);
}
