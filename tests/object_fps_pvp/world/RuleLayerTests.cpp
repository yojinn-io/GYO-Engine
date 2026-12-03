// The game's rules in layers (world/Rules.hpp; map-is-map declaration 2.3): the common rules (rules/rules.json), the
// end's (plays/solo.json, plays/multi.json) and the team rule's (teams/), composed with each kind in one layer; the
// shipped survival, what the layers may not say, and the rules digest; the character's and the arena's digests, and the
// arena spawns' room for the character (arena-rules-split declaration 3.6, 5). A Client whose team rule is not the
// Match's: WorldTests.cpp (its Session).
#include <doctest/doctest.h>

#include "WorldTestSupport.hpp"

#include "object_fps_pvp/character/CharacterRig.hpp"
#include "object_fps_pvp/world/Rules.hpp"

#include <filesystem>
#include <fstream>
#include <random>
#include <sstream>


using namespace object_fps_pvp::test;
namespace sim = object_fps_pvp::sim;

namespace {

// The shipped content with the folder's rules (TryWithTeams). nullptr with error: they do not load.
std::shared_ptr<PW::GameContent> Load(const RulesFolder& folder, std::string& error) { return TryWithTeams(folder, error); }

// What a Match plays with a team rule, and what the single player plays.
PW::PlayedRules Multi(const PW::GameContent& content, const std::size_t team) { return content.RulesOf(PW::WorldEnd::Match, team); }
PW::PlayedRules Solo(const PW::GameContent& content) { return content.RulesOf(PW::WorldEnd::Local, 0); }

} // namespace

TEST_CASE("world: the shipped team rules: survival only, the single player's, with the shipped tables at both ends") {
    const PW::GameContent& content = *ShippedContent();
    REQUIRE(content.rules.teams.size() == 1);
    const PW::TeamContent& survival = content.rules.teams.front();
    CHECK(survival.id == "survival");
    CHECK(survival.name == "生存");
    CHECK_MESSAGE(content.rules.solo == 0, "[pvp-rules-layers] survival is the single player's team rule");
    const PW::PlayedRules multi = Multi(content, 0);
    const PW::PlayedRules solo = Solo(content);
    CHECK(multi.team == 0);
    CHECK(solo.team == 0);
    CHECK(multi.digest != 0);
    // Both ends' layers are empty so far: the same tables at both.
    CHECK(solo.digest == multi.digest);
    CHECK(multi.tables.interaction.reach == doctest::Approx(1.5F));
    CHECK(multi.tables.groundItems.reach == doctest::Approx(2.0F));
    CHECK(content.FindTeam("survival") == std::optional<std::size_t>{0});
    CHECK_FALSE(content.FindTeam("no_such_team").has_value());
}

TEST_CASE("world: the single player's team rule is the solo one, wherever teams.json lists it") {
    ContentFolder folder;
    folder.Write("teams/coop.json", TeamRuleText("coop", "{}", false));
    folder.Write("teams/teams.json", R"({"version": 1, "teams": ["coop.json", "survival.json"]})");
    std::string error;
    const auto content = PW::LoadGameContent(folder.root.string(), error);
    REQUIRE_MESSAGE(content.has_value(), error);
    REQUIRE(content->rules.teams.size() == 2);
    CHECK(content->rules.teams[0].id == "coop");
    CHECK_MESSAGE(content->rules.solo == 1, "[pvp-rules-solo-team] the solo team rule, not the first: " << content->rules.solo);
    // A Local World plays it whatever the room's: the single player does not choose.
    CHECK_MESSAGE(content->RulesOf(PW::WorldEnd::Local, 0).team == 1, "[pvp-rules-solo-team] the single player plays the solo one");
    CHECK(content->RulesOf(PW::WorldEnd::Match, 0).team == 0);
}

TEST_CASE("world: team rules read; one with other rules has another digest, the same values the same one") {
    RulesFolder folder;
    folder.Write("rules/slow.json", R"({"version": 3, "movement_speed": 3, "jump_height": 0.6, "gravity": 18, "crouch_speed_scale": 0.25,)"
                                     R"( "sprint_speed_scale": 1.0, "hold_jump": true})");
    // The movement rules from the team rules, not the common layer: each team rule gives its own.
    folder.Write("rules/rules.json", LayerText(CommonWithout("movement")));
    // The same values as the shipped written otherwise (CRLF, other spaces): the digest does not see the bytes.
    folder.Teams({{"a.json", TeamRuleText("a", R"({"movement": "rules/movement_rules.json"})")},
                  {"b.json", "{\r\n  \"solo\": false,\r\n   \"rules\": {\"movement\": \"rules/movement_rules.json\"},\r\n"
                             "\"version\": 1, \"id\": \"copy\", \"name\": \"N\"}\r\n"},
                  {"c.json", TeamRuleText("slow", R"({"movement": "rules/slow.json"})", false)}});
    std::string error;
    const auto content = Load(folder, error);
    REQUIRE_MESSAGE(content != nullptr, error);
    REQUIRE(content->rules.teams.size() == 3);
    CHECK(content->rules.solo == 0);
    CHECK(Multi(*content, 0).digest == Multi(*ShippedContent(), 0).digest);
    // Another id with the same values: the same rules (the id is compared on its own: MismatchKind::Team).
    CHECK(Multi(*content, 1).digest == Multi(*content, 0).digest);
    CHECK(Multi(*content, 2).tables.movement.crouchSpeedScale == 0.25F);
    CHECK(Multi(*content, 2).digest != Multi(*content, 0).digest);
}

TEST_CASE("world: a rule kind is in one layer only: the common rules, an end's or a team rule's; each end composes its own") {
    const auto refused = [](const RulesFolder& folder, const std::string& expected) {
        std::string error;
        const auto content = Load(folder, error);
        CHECK_FALSE_MESSAGE(content != nullptr, "[pvp-rules-layers] refused: " << expected);
        CHECK_MESSAGE(error.find(expected) != std::string::npos, "[pvp-rules-layers] " << error);
    };
    {
        // The common layer and a team rule both name movement: which one plays is not a question.
        RulesFolder folder;
        folder.Teams({{"a.json", TeamRuleText("a", R"({"movement": "rules/movement_rules.json"})")}});
        refused(folder, "teams/a.json: the rule kind 'movement' is also " + folder.root.string() + "/rules/rules.json's (a kind is in one layer only)");
    }
    {
        // The common layer and the multiplayer end.
        RulesFolder folder;
        folder.Write("plays/multi.json", LayerText(R"({"death": "rules/death_rules.json"})"));
        refused(folder, "plays/multi.json: the rule kind 'death' is also ");
    }
    {
        // The single player's end and a team rule (the multiplayer end composes without the solo end's file).
        RulesFolder folder;
        folder.Write("rules/rules.json", LayerText(CommonWithout("damage")));
        folder.Write("plays/solo.json", LayerText(R"({"damage": "rules/damage_rules.json"})"));
        folder.Teams({{"a.json", TeamRuleText("a", R"({"damage": "rules/damage_rules.json"})")}});
        refused(folder, "teams/a.json: the rule kind 'damage' is also ");
    }
    {
        // A kind of one end only: the multiplayer end's damage rules are not the single player's.
        RulesFolder folder;
        folder.Write("rules/rules.json", LayerText(CommonWithout("damage")));
        folder.Write("plays/multi.json", LayerText(R"({"damage": "rules/damage_rules.json"})"));
        std::string error;
        const auto content = Load(folder, error);
        REQUIRE_MESSAGE(content != nullptr, error);
        CHECK_MESSAGE(Multi(*content, 0).tables.damage.fall.has_value(), "[pvp-rules-layers] the multiplayer end composes plays/multi.json");
        CHECK_FALSE_MESSAGE(Solo(*content).tables.damage.fall.has_value(), "[pvp-rules-layers] the single player's end composes without plays/multi.json");
        CHECK(Solo(*content).digest != Multi(*content, 0).digest);
    }
}

TEST_CASE("world: the rules digest follows each rule value: the movement, damage, death, interaction and ground item rules, the weapons and the items") {
    // The common layer read with one rule value changed at a time: each gives another digest.
    const auto& content = *ShippedContent();
    const std::string shippedMovement = R"({"version": 3, "movement_speed": 3, "jump_height": 0.6, "gravity": 18, "crouch_speed_scale": 0.5,)"
                                        R"( "sprint_speed_scale": 1.0, "hold_jump": true})";
    const std::string shippedDamage = R"({"version": 1, "fall_damage": {"safe_height": 4.0, "points_per_metre": 15}})";
    const std::string shippedDeath = R"({"version": 1, "after_death": {"respawn": {"seconds": 3}}})";
    const std::string shippedInteraction = R"({"version": 1, "reach": 1.5})";
    const std::string shippedGroundItems = R"({"version": 1, "reach": 2.0})";
    struct Tables {
        std::vector<sim::WeaponDefinition> weapons;
        std::vector<sim::ItemDefinition> items;
        std::string death;
        std::string interaction;
        std::string groundItems;
    };
    const Tables shipped{content.weapons, content.items, shippedDeath, shippedInteraction, shippedGroundItems};
    const auto digestOf = [&](const std::string& movement, const std::optional<std::string>& damage, const Tables& tables) {
        RulesFolder folder;
        folder.Write("rules/movement.json", movement);
        folder.Write("rules/death.json", tables.death);
        folder.Write("rules/interaction.json", tables.interaction);
        folder.Write("rules/ground_items.json", tables.groundItems);
        std::string rules = R"({"movement": "rules/movement.json", "death": "rules/death.json", "interaction": "rules/interaction.json",)"
                            R"( "ground_items": "rules/ground_items.json")";
        if (damage) {
            folder.Write("rules/damage.json", *damage);
            rules += R"(, "damage": "rules/damage.json")";
        }
        folder.Write("rules/rules.json", LayerText(rules + "}"));
        std::string error;
        const auto installed = PW::LoadRules(folder.root.string(), error);
        REQUIRE_MESSAGE(installed.has_value(), error);
        return PW::RulesDigest(PW::ComposeRules(*installed, PW::PlayEnd::Multi, 0), tables.weapons, tables.items);
    };
    const auto with = [](std::string text, const std::string& from, const std::string& to) {
        text.replace(text.find(from), from.size(), to);
        return text;
    };
    const std::uint64_t base = digestOf(shippedMovement, shippedDamage, shipped);
    CHECK(digestOf(shippedMovement, shippedDamage, shipped) == base);
    CHECK_MESSAGE(digestOf(with(shippedMovement, "\"crouch_speed_scale\": 0.5", "\"crouch_speed_scale\": 0.4"), shippedDamage, shipped) != base,
                  "rulesDigest: the movement rules' crouch speed scale");
    CHECK_MESSAGE(digestOf(with(shippedMovement, "\"movement_speed\": 3", "\"movement_speed\": 3.5"), shippedDamage, shipped) != base,
                  "[pvp-rules-digest-speed] rulesDigest: the movement speed");
    CHECK_MESSAGE(digestOf(with(shippedMovement, "\"jump_height\": 0.6", "\"jump_height\": 0.7"), shippedDamage, shipped) != base,
                  "[pvp-rules-digest-jump] rulesDigest: the jump height");
    CHECK_MESSAGE(digestOf(with(shippedMovement, "\"gravity\": 18", "\"gravity\": 17"), shippedDamage, shipped) != base,
                  "[pvp-rules-digest-gravity] rulesDigest: the gravity");
    CHECK_MESSAGE(digestOf(shippedMovement, with(shippedDamage, "4.0", "4.5"), shipped) != base,
                  "[pvp-rules-digest-fall] rulesDigest: the fall damage's safe height");
    CHECK_MESSAGE(digestOf(shippedMovement, with(shippedDamage, "15}", "16}"), shipped) != base,
                  "[pvp-rules-digest-fall] rulesDigest: the fall damage's points");
    CHECK_MESSAGE(digestOf(shippedMovement, std::nullopt, shipped) != base, "[pvp-rules-digest-fall] rulesDigest: no damage rules");
    CHECK_MESSAGE(digestOf(shippedMovement, shippedDamage, Tables{content.weapons, content.items, with(shippedDeath, "3}", "4}"), shippedInteraction, shippedGroundItems}) != base,
                  "[pvp-rules-digest-death] rulesDigest: the death rules' respawn seconds");
    CHECK_MESSAGE(digestOf(shippedMovement, shippedDamage, Tables{content.weapons, content.items, shippedDeath, with(shippedInteraction, "1.5", "1.6"), shippedGroundItems}) != base,
                  "[pvp-rules-digest-interaction] rulesDigest: the interaction reach");
    CHECK_MESSAGE(digestOf(shippedMovement, shippedDamage, Tables{content.weapons, content.items, shippedDeath, shippedInteraction, with(shippedGroundItems, "2.0", "2.5")}) != base,
                  "[pvp-rules-digest-ground-items] rulesDigest: the ground item reach");
    // Each weapon value, the magazine's presence, the weapons' count; each item value.
    const auto weapon = [&](const auto& change) {
        Tables tables = shipped;
        change(tables.weapons.front().rules);
        return digestOf(shippedMovement, shippedDamage, tables);
    };
    CHECK_MESSAGE(weapon([](sim::WeaponRules& w) { w.shotDamage += 1000; }) != base, "[pvp-rules-digest-weapon] shot damage");
    CHECK_MESSAGE(weapon([](sim::WeaponRules& w) { w.maximumShotDamage += 1000; }) != base, "[pvp-rules-digest-weapon] maximum shot damage");
    CHECK_MESSAGE(weapon([](sim::WeaponRules& w) { w.shotRange += 1.0F; }) != base, "[pvp-rules-digest-weapon] shot range");
    CHECK_MESSAGE(weapon([](sim::WeaponRules& w) { w.cooldownSeconds += 0.01; }) != base, "[pvp-rules-digest-weapon] cooldown");
    CHECK_MESSAGE(weapon([](sim::WeaponRules& w) { w.hideSeconds += 0.01; }) != base, "[pvp-rules-digest-switch] hide seconds");
    CHECK_MESSAGE(weapon([](sim::WeaponRules& w) { w.drawSeconds += 0.01; }) != base, "[pvp-rules-digest-switch] draw seconds");
    CHECK_MESSAGE(weapon([](sim::WeaponRules& w) { w.automatic = !w.automatic; }) != base, "[pvp-rules-digest-switch] automatic");
    CHECK_MESSAGE(weapon([](sim::WeaponRules& w) { w.magazine->capacity += 1; }) != base, "[pvp-rules-digest-weapon] magazine capacity");
    CHECK_MESSAGE(weapon([](sim::WeaponRules& w) { w.magazine->reloadSeconds += 0.1; }) != base, "[pvp-rules-digest-weapon] reload seconds");
    CHECK_MESSAGE(weapon([](sim::WeaponRules& w) { w.magazine->caliber = "rivet"; }) != base, "[pvp-rules-digest-weapon] caliber");
    CHECK_MESSAGE(weapon([](sim::WeaponRules& w) { w.magazine.reset(); }) != base, "[pvp-rules-digest-magazine] whether it has a magazine");
    {
        Tables two = shipped;
        two.weapons.push_back(two.weapons.front());
        CHECK_MESSAGE(digestOf(shippedMovement, shippedDamage, two) != base, "[pvp-rules-digest-weapon] the weapons' count");
    }
    const auto item = [&](const std::size_t index, const auto& change) {
        Tables tables = shipped;
        change(tables.items.at(index));
        return digestOf(shippedMovement, shippedDamage, tables);
    };
    CHECK_MESSAGE(item(0, [](sim::ItemDefinition& i) { i.id = "other"; }) != base, "[pvp-rules-digest-item] id");
    CHECK_MESSAGE(item(0, [](sim::ItemDefinition& i) { i.slots.push_back("secondary"); }) != base, "[pvp-rules-digest-item] slots");
    CHECK_MESSAGE(item(1, [](sim::ItemDefinition& i) { i.stack = 30; }) != base, "[pvp-rules-digest-item] stack");
    CHECK_MESSAGE(item(1, [](sim::ItemDefinition& i) { i.ammoCaliber = "rivet"; }) != base, "[pvp-rules-digest-item] ammo caliber");
    CHECK_MESSAGE(item(0, [](sim::ItemDefinition& i) { i.weapon.reset(); }) != base, "[pvp-rules-digest-item] weapon");
    // The shipped survival is these tables.
    std::string error;
    const auto movement = sim::ParseMovementRules(shippedMovement, error);
    REQUIRE_MESSAGE(movement.has_value(), error);
    CHECK(Multi(content, 0).tables.movement == *movement);
    CHECK(Multi(content, 0).digest == base);
}

TEST_CASE("world: rules without damage rules play with none; damage rules are read from their file") {
    RulesFolder folder;
    folder.Write("rules/soft.json", R"({"version": 1, "fall_damage": {"safe_height": 2.5, "points_per_metre": 40}})");
    folder.Write("rules/rules.json", LayerText(CommonWithout("damage")));
    folder.Teams({{"a.json", TeamRuleText("none")}, {"b.json", TeamRuleText("soft", R"({"damage": "rules/soft.json"})", false)}});
    std::string error;
    const auto content = Load(folder, error);
    REQUIRE_MESSAGE(content != nullptr, error);
    CHECK_MESSAGE(!Multi(*content, 0).tables.damage.fall.has_value(), "[pvp-rules-no-damage] no damage rules: a landing never hurts");
    REQUIRE_MESSAGE(Multi(*content, 1).tables.damage.fall.has_value(), "[pvp-rules-damage-read]");
    CHECK(Multi(*content, 1).tables.damage.fall->safeHeight == 2.5F);
    CHECK(Multi(*content, 1).tables.damage.fall->milliPointsPerMetre == 40'000U);
    // The shipped survival's: as every arena of version 4 carried.
    REQUIRE(Multi(*ShippedContent(), 0).tables.damage.fall.has_value());
    CHECK(Multi(*ShippedContent(), 0).tables.damage.fall->safeHeight == 4.0F);
}

TEST_CASE("world: the character digest follows the body model's id, the body, the skeleton, the clips, the animation rules and the hit shapes") {
    // The user's decision U1 (mode-config declaration 11.7). One value changed at a time: each gives another digest.
    const auto& shipped = *ShippedContent()->character;
    const std::uint64_t base = PW::CharacterDigest(shipped);
    CHECK(base == ShippedContent()->characterDigest);
    CHECK(PW::CharacterDigest(shipped) == base);
    const auto changed = [&](const auto& change) {
        object_fps_pvp::character::CharacterRig rig = shipped;
        change(rig);
        return PW::CharacterDigest(rig);
    };
    CHECK_MESSAGE(changed([](auto& rig) { rig.bodyAssetId += "_other"; }) != base, "characterDigest: the body model's id");
    CHECK_MESSAGE(changed([](auto& rig) { rig.bodySize.height += 0.01F; }) != base, "[pvp-character-digest-body] the body's height");
    CHECK_MESSAGE(changed([](auto& rig) { rig.bodySize.radius += 0.01F; }) != base, "[pvp-character-digest-body] the body's radius");
    CHECK_MESSAGE(changed([](auto& rig) { rig.bodySize.eyeHeight += 0.01F; }) != base, "[pvp-character-digest-body] the eye's height");
    CHECK_MESSAGE(changed([](auto& rig) { rig.bodySize.crouchHeight += 0.01F; }) != base, "[pvp-character-digest-body] the crouched body");
    CHECK_MESSAGE(changed([](auto& rig) { rig.bodySize.crouchEyeHeight += 0.01F; }) != base, "[pvp-character-digest-body] the crouched eye");
    CHECK_MESSAGE(changed([](auto& rig) {
                      auto body = std::make_shared<GYO::Engine::Model::ModelData>(*rig.body);
                      body->nodes.back().rest.translation.y += 0.01F;
                      rig.body = body;
                  }) != base,
                  "characterDigest: the skeleton");
    CHECK_MESSAGE(changed([](auto& rig) {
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
    CHECK_MESSAGE(changed([](auto& rig) { rig.rules.walkCycleDistance += 0.1; }) != base, "characterDigest: the animation rules");
    CHECK_MESSAGE(changed([](auto& rig) { rig.hitShapes.back().radius += 0.01F; }) != base, "characterDigest: the hit shapes");
}

TEST_CASE("world: rule layers that name an unknown rule kind, leave out a required one, or team rules not one of them solo do not load") {
    const auto refused = [](const auto& write, const std::string& expected) {
        RulesFolder folder;
        write(folder);
        std::string error;
        const auto content = Load(folder, error);
        CHECK_FALSE_MESSAGE(content != nullptr, "refused: " << expected);
        CHECK_MESSAGE(error.find(expected) != std::string::npos, error);
    };
    using F = const RulesFolder&;
    refused([](F f) { f.Teams({{"a.json", TeamRuleText("a", R"({"weapons": "rules/movement_rules.json"})")}}); }, "teams/a.json: the game knows no rule kind 'weapons'");
    refused([](F f) { f.Write("plays/solo.json", LayerText(R"({"seat": "rules/movement_rules.json"})")); }, "plays/solo.json: the game knows no rule kind 'seat'");
    for (const char* kind : {"movement", "death", "interaction", "ground_items"}) {
        refused([&](F f) { f.Write("rules/rules.json", LayerText(CommonWithout(kind))); },
                std::string("no layer names ") + kind + " rules");
    }
    // Each composition a World can play is checked: movement at the multiplayer end only leaves the single player's
    // without it.
    refused([](F f) {
        f.Write("rules/rules.json", LayerText(CommonWithout("movement")));
        f.Write("plays/multi.json", LayerText(R"({"movement": "rules/movement_rules.json"})"));
    }, "/plays/solo.json, ");
    refused([](F f) { f.Teams({{"a.json", TeamRuleText("a", "{}", false)}}); }, "0 team rules are solo, not one");
    refused([](F f) { f.Teams({{"a.json", TeamRuleText("a")}, {"b.json", TeamRuleText("b")}}); }, "2 team rules are solo, not one");
    refused([](F f) { f.Teams({{"a.json", TeamRuleText("same")}, {"b.json", TeamRuleText("same", "{}", false)}}); }, "another installed team rule has the id 'same'");
    refused([](F f) { f.Teams({{"a.json", TeamRuleText(std::string(65, 'a'))}}); }, "id is 1 to 64 characters");
    // A team rule says no arenas (any team rule plays any map: map-is-map Q4).
    refused([](F f) { f.Teams({{"a.json", R"({"version": 1, "id": "a", "name": "N", "solo": true, "rules": {}, "arenas": []})"}}); }, "arenas");
    refused([](F f) { f.Teams({{"a.json", TeamRuleText("a", R"({"damage": "../rules/damage_rules.json"})")}}); }, "not a path inside the content");
    refused([](F f) { f.Write("rules/rules.json", LayerText(R"({"movement": "rules/missing.json"})")); }, "missing.json");
    refused([](F f) { f.Write("rules/rules.json", LayerText(R"({"movement": "rules/movement_rules.json", "movement": "rules/movement_rules.json"})")); },
            "repeated key 'movement'");
    refused([](F f) { f.Write("rules/rules.json", LayerText(CommonWithout("damage").replace(1, 0, R"("damage": "rules/movement_rules.json", )"))); },
            "rules/movement_rules.json: unsupported version");
    refused([](F f) { f.Write("plays/multi.json", R"({"version": 2, "rules": {}})"); }, "plays/multi.json: unsupported version");
}

TEST_CASE("world: the arena digest follows the arena's own values -- map, bounds, floor, kill height, spawns -- not its id or scene") {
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

TEST_CASE("world: the character's body is read from its file into the rig: the body, the model's scale; version 1 is refused") {
    ContentFolder folder;
    std::string error;
    const auto shipped = PW::LoadGameContent(folder.root.string(), error);
    REQUIRE_MESSAGE(shipped.has_value(), error);
    CHECK(shipped->character->bodySize == ShippedContent()->character->bodySize);
    CHECK(shipped->character->scale == ShippedContent()->character->scale);
    folder.Character("3", R"({"height": 2.7, "radius": 0.3, "eye_height": 2.4, "crouch_height": 1.5, "crouch_eye_height": 1.3})");
    const auto tall = PW::LoadGameContent(folder.root.string(), error);
    REQUIRE_MESSAGE(tall.has_value(), error);
    const object_fps_pvp::sim::BodySize& body = tall->character->bodySize;
    CHECK_MESSAGE(body.height == 2.7F, "[pvp-character-body-read] " << body.height);
    CHECK(body.radius == 0.3F);
    CHECK(body.eyeHeight == 2.4F);
    CHECK(body.crouchHeight == 1.5F);
    CHECK(body.crouchEyeHeight == 1.3F);
    // The model is scaled to the body's height: 1.5 times the shipped scale.
    CHECK_MESSAGE(tall->character->scale == doctest::Approx(ShippedContent()->character->scale * 1.5F), "[pvp-character-scale] " << tall->character->scale);
    CHECK(tall->characterDigest != ShippedContent()->characterDigest);
    // A body the reader refuses, and a character file of version 1 (no body), do not load.
    folder.Character("3", R"({"eye_height": 2})");
    CHECK_FALSE(PW::LoadGameContent(folder.root.string(), error).has_value());
    CHECK_MESSAGE(error.find("an eye is above the top of its body") != std::string::npos, error);
    folder.Character("1", R"({})");
    CHECK_FALSE_MESSAGE(PW::LoadGameContent(folder.root.string(), error).has_value(), "[pvp-character-version] version 1 loaded");
    CHECK_MESSAGE(error.find("character.json: unsupported version") != std::string::npos, "[pvp-character-version] " << error);
}

TEST_CASE("world: content whose arena has a spawn closer to the bounds than the character's radius does not load") {
    ContentFolder folder;
    const auto arena = [](const std::string& x) {
        return R"({"version": 5, "id": "edge", "width": 10, "depth": 10, "map": "object_fps_pvp.map.pvp_arena", "kill_height": -10,)"
               R"( "spawns": [{"position": [)" + x + R"(, 0, 5], "yaw": 0}, {"position": [5, 0, 5], "yaw": 0}]})";
    };
    const float radius = ShippedContent()->character->bodySize.radius;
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
