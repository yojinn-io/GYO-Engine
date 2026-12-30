// The game's rules in layers (world/Rules.hpp; map-is-map declaration 2.3, 4): the common rules (rules/rules.json), the
// end's (plays/solo.json, plays/multi.json), the team rule's (team_rules/) and the stage's (stages/: safehouse phase 1
// declaration, T), composed with each kind in one layer; the
// shipped survival, what the layers may not say, and the rules digest. A Client whose team rule is not the Match's:
// WorldTests.cpp (its Session). The character's and the arena's digests: ContentTests.cpp.
#include <doctest/doctest.h>

#include "WorldTestSupport.hpp"

#include "object_fps_pvp/world/ContentHash.hpp"
#include "object_fps_pvp/world/Rules.hpp"

#include <filesystem>
#include <fstream>
#include <random>
#include <set>
#include <sstream>


using namespace object_fps_pvp::test;
namespace sim = object_fps_pvp::sim;

namespace {

// The shipped content with the folder's rules (TryWithTeamRules). nullptr with error: they do not load.
std::shared_ptr<PW::GameContent> Load(const RulesFolder& folder, std::string& error) { return TryWithTeamRules(folder, error); }

// What a Match plays with a team rule, and what the single player plays.
PW::PlayedRules Multi(const PW::GameContent& content, const std::size_t teamRules) { return content.RulesOf(PW::WorldEnd::Match, teamRules, 0); }
PW::PlayedRules Solo(const PW::GameContent& content) { return content.RulesOf(PW::WorldEnd::Local, 0, 0); }

} // namespace

TEST_CASE("world: the shipped team rules: survival first, the single player's, with the shipped tables at both ends; then cooperation") {
    const PW::GameContent& content = *ShippedContent();
    REQUIRE(content.rules.teamRules.size() == 2);
    CHECK(content.rules.teamRules.back().id == "cooperation");
    CHECK(content.rules.teamRules.back().name == "協力");
    const PW::RuleTables together = Multi(content, 1).tables;
    CHECK_MESSAGE((!together.teammates.friendlyFire && together.departure.together && together.afterExtract.Waits()),
                  "[pvp-extract-cooperation-shipped] no harm to teammates, set off together, wait for each other");
    CHECK_MESSAGE(together.afterExtract.awaySeconds == 30.0, "[pvp-extract-cooperation-shipped] one cut off has 30 s to come back");
    CHECK_FALSE_MESSAGE(Multi(content, 0).tables.afterExtract.Waits(), "[pvp-extract-cooperation-shipped] survival leaves");
    const PW::TeamRulesContent& survival = content.rules.teamRules.front();
    CHECK(survival.id == "survival");
    CHECK(survival.name == "生存");
    CHECK_MESSAGE(content.rules.solo == 0, "[pvp-rules-layers] survival is the single player's team rule");
    const PW::PlayedRules multi = Multi(content, 0);
    const PW::PlayedRules solo = Solo(content);
    CHECK(multi.teamRules == 0);
    CHECK(solo.teamRules == 0);
    CHECK(multi.digest != 0);
    // The single player's end names nothing; the multiplayer end names the seat rules only (save-loadout declaration
    // 17.2): the other tables are the same at both.
    CHECK(solo.tables.movement == multi.tables.movement);
    CHECK(multi.tables.interaction.reach == doctest::Approx(1.5F));
    CHECK(multi.tables.groundItems.reach == doctest::Approx(2.0F));
    CHECK(content.FindTeamRules("survival") == std::optional<std::size_t>{0});
    CHECK_FALSE(content.FindTeamRules("no_such_team_rules").has_value());
}

TEST_CASE("world: the single player's team rule is the solo one, wherever team_rules.json lists it") {
    ContentFolder folder;
    folder.Write("team_rules/coop.json", TeamRulesFileText("coop", "{}", false));
    folder.Write("team_rules/team_rules.json", R"({"version": 1, "team_rules": ["coop.json", "survival.json"]})");
    std::string error;
    const auto content = PW::LoadGameContent(folder.root.string(), error);
    REQUIRE_MESSAGE(content.has_value(), error);
    REQUIRE(content->rules.teamRules.size() == 2);
    CHECK(content->rules.teamRules[0].id == "coop");
    CHECK_MESSAGE(content->rules.solo == 1, "[pvp-rules-solo-team-rules] the solo team rule, not the first: " << content->rules.solo);
    // A Local World plays it whatever the room's: the single player does not choose.
    CHECK_MESSAGE(content->RulesOf(PW::WorldEnd::Local, 0, 0).teamRules == 1, "[pvp-rules-solo-team-rules] the single player plays the solo one");
    CHECK(content->RulesOf(PW::WorldEnd::Match, 0, 0).teamRules == 0);
}

TEST_CASE("world: team rules read; one with other rules has another digest, the same values the same one") {
    RulesFolder folder;
    folder.Write("rules/slow.json", R"({"version": 4, "gravity": 9, "hold_jump": true})");
    // The movement rules from the team rules, not the common layer: each team rule gives its own.
    folder.Write("rules/rules.json", LayerText(CommonWithout("movement")));
    // The same values as the shipped written otherwise (CRLF, other spaces): the digest does not see the bytes.
    // a and b also name the shipped survival's departure rules (each), so their values are the shipped survival's.
    folder.TeamRules({{"a.json", TeamRulesFileText("a", R"({"movement": "rules/movement_rules.json", "departure": "rules/departure_each.json"})")},
                  {"b.json", "{\r\n  \"solo\": false,\r\n   \"rules\": {\"movement\": \"rules/movement_rules.json\", \"departure\": \"rules/departure_each.json\"},\r\n"
                             "\"version\": 1, \"id\": \"copy\", \"name\": \"N\"}\r\n"},
                  {"c.json", TeamRulesFileText("slow", R"({"movement": "rules/slow.json"})", false)}});
    std::string error;
    const auto content = Load(folder, error);
    REQUIRE_MESSAGE(content != nullptr, error);
    REQUIRE(content->rules.teamRules.size() == 3);
    CHECK(content->rules.solo == 0);
    CHECK(Multi(*content, 0).digest == Multi(*ShippedContent(), 0).digest);
    // Another id with the same values: the same rules (the id is compared on its own: a leg of another team rule is another leg, WorldLeg).
    CHECK(Multi(*content, 1).digest == Multi(*content, 0).digest);
    CHECK(Multi(*content, 2).tables.movement.gravity == 9.0F);
    CHECK(Multi(*content, 2).digest != Multi(*content, 0).digest);
}

TEST_CASE("world: the after-extract rules read strictly; unsaid, a player leaves; the value is in the rules digest") {
    std::string error;
    CHECK_MESSAGE((sim::ParseAfterExtractRules(R"({"version": 1, "after": "wait", "away_seconds": 7})", error) == sim::AfterExtractRules{sim::AfterExtract::Wait, 7.0}),
                  "[pvp-extract-after-read]");
    CHECK_MESSAGE(!sim::ParseAfterExtractRules(R"({"version": 1, "after": "leave"})", error)->Waits(), "[pvp-extract-after-read]");
    const auto refused = [&](const std::string& text, const std::string& what) {
        CHECK_FALSE_MESSAGE(sim::ParseAfterExtractRules(text, error).has_value(), "[pvp-extract-after-read] " << text);
        CHECK_MESSAGE(error.find(what) != std::string::npos, "[pvp-extract-after-read] expected '" << what << "', read: " << error);
    };
    refused(R"({"version": 2, "after": "wait"})", "version");
    refused(R"({"version": 1})", "after");
    refused(R"({"version": 1, "after": "stay"})", "'stay' is none of leave, wait");
    refused(R"({"version": 1, "after": "wait", "away_seconds": 3, "seconds": 3})", "'seconds'");
    refused(R"({"version": 1, "after": "wait"})", "away_seconds");
    refused(R"({"version": 1, "after": "wait", "away_seconds": -1})", "away_seconds");
    refused(R"({"version": 1, "after": "leave", "away_seconds": 3})", "'away_seconds'");
    RulesFolder folder;
    folder.TeamRules({{"a.json", TeamRulesFileText("a", "{}")},
                      {"b.json", TeamRulesFileText("b", R"({"after_extract": "rules/after_extract_leave.json"})", false)},
                      {"c.json", TeamRulesFileText("c", R"({"after_extract": "rules/after_extract_wait.json"})", false)}});
    const auto content = Load(folder, error);
    REQUIRE_MESSAGE(content != nullptr, error);
    CHECK_MESSAGE(Multi(*content, 0).digest == Multi(*content, 1).digest, "[pvp-extract-after-default] unsaid: leave");
    CHECK_MESSAGE(Multi(*content, 0).digest != Multi(*content, 2).digest, "[pvp-extract-after-digest]");
    const auto hashed = [](const double awaySeconds) {
        GYO::Kernel::Hasher h;
        HashValue(h, sim::AfterExtractRules{sim::AfterExtract::Wait, awaySeconds});
        return std::vector<std::byte>(h.Data().begin(), h.Data().end());
    };
    CHECK_MESSAGE((hashed(30.0) != hashed(20.0)), "[pvp-extract-away-digest]");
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
        folder.TeamRules({{"a.json", TeamRulesFileText("a", R"({"movement": "rules/movement_rules.json"})")}});
        refused(folder, "team_rules/a.json: the rule kind 'movement' is also " + folder.root.string() + "/rules/rules.json's (a kind is in one layer only)");
    }
    {
        // The common layer and the multiplayer end.
        RulesFolder folder;
        folder.Write("plays/multi.json", LayerText(R"({"interaction": "rules/interaction_rules.json", "seat": "rules/seat_rules.json"})"));
        refused(folder, "plays/multi.json: the rule kind 'interaction' is also ");
    }
    {
        // The single player's end and a team rule (the multiplayer end composes without the solo end's file).
        RulesFolder folder;
        folder.Write("rules/rules.json", LayerText(CommonWithout("damage")));
        folder.Write("plays/solo.json", LayerText(R"({"damage": "rules/damage_rules.json"})"));
        folder.TeamRules({{"a.json", TeamRulesFileText("a", R"({"damage": "rules/damage_rules.json"})")}});
        refused(folder, "team_rules/a.json: the rule kind 'damage' is also ");
    }
    {
        // A kind of one end only: the multiplayer end's damage rules are not the single player's.
        RulesFolder folder;
        folder.Write("rules/rules.json", LayerText(CommonWithout("damage")));
        folder.Write("plays/multi.json", LayerText(R"({"damage": "rules/damage_rules.json", "seat": "rules/seat_rules.json"})"));
        std::string error;
        const auto content = Load(folder, error);
        REQUIRE_MESSAGE(content != nullptr, error);
        CHECK_MESSAGE(Multi(*content, 0).tables.damage.fall.has_value(), "[pvp-rules-layers] the multiplayer end composes plays/multi.json");
        CHECK_FALSE_MESSAGE(Solo(*content).tables.damage.fall.has_value(), "[pvp-rules-layers] the single player's end composes without plays/multi.json");
        CHECK(Solo(*content).digest != Multi(*content, 0).digest);
    }
}

TEST_CASE("world: the rules digest follows each rule value: the movement, damage, death, interaction, ground item and search rules, the weapons and the items") {
    // The common layer read with one rule value changed at a time: each gives another digest.
    const auto& content = *ShippedContent();
    const std::string shippedMovement = R"({"version": 4, "gravity": 18, "hold_jump": true})";
    const std::string shippedDamage = R"({"version": 1, "fall_damage": {"safe_height": 4.0, "points_per_metre": 15}})";
    const std::string shippedDeath = R"({"version": 3, "after_death": {"respawn": {"seconds": 3, "refill_magazines": true}}, "items": {"on_death": "keep"}})";
    const std::string shippedInteraction = R"({"version": 1, "reach": 1.5})";
    const std::string shippedGroundItems = R"({"version": 2, "reach": 2.0, "drop_distance": 0.6})";
    const std::string shippedSearch = R"({"version": 1, "seconds": 0.5, "order": "slots"})";
    struct Tables {
        std::vector<sim::WeaponDefinition> weapons;
        std::vector<sim::ItemDefinition> items;
        std::string death;
        std::string interaction;
        std::string groundItems;
        std::string search;
    };
    const Tables shipped{content.weapons, content.items, shippedDeath, shippedInteraction, shippedGroundItems, shippedSearch};
    const auto digestOf = [&](const std::string& movement, const std::optional<std::string>& damage, const Tables& tables) {
        RulesFolder folder;
        folder.Write("rules/movement.json", movement);
        folder.Write("rules/death.json", tables.death);
        folder.Write("rules/interaction.json", tables.interaction);
        folder.Write("rules/ground_items.json", tables.groundItems);
        folder.Write("rules/search.json", tables.search);
        std::string rules = R"({"movement": "rules/movement.json", "death": "rules/death.json", "interaction": "rules/interaction.json",)"
                            R"( "ground_items": "rules/ground_items.json", "search": "rules/search.json")";
        if (damage) {
            folder.Write("rules/damage.json", *damage);
            rules += R"(, "damage": "rules/damage.json")";
        }
        folder.Write("rules/rules.json", LayerText(rules + "}"));
        // One stage of its own naming the entry only: the death rules are the common layer's here.
        folder.Stages({{"s.json", StageText("s", R"({"entry": "rules/entry_carried.json"})")}});
        std::string error;
        const auto installed = PW::LoadRules(folder.root.string(), error);
        REQUIRE_MESSAGE(installed.has_value(), error);
        return PW::RulesDigest(PW::ComposeRules(*installed, PW::PlayEnd::Multi, 0, 0), tables.weapons, tables.items, content.loot, content.effects);
    };
    const auto with = [](std::string text, const std::string& from, const std::string& to) {
        text.replace(text.find(from), from.size(), to);
        return text;
    };
    const std::uint64_t base = digestOf(shippedMovement, shippedDamage, shipped);
    CHECK(digestOf(shippedMovement, shippedDamage, shipped) == base);
    // The speeds and the jump are the character's (its digest: ContentTests' [pvp-character-digest-movement]).
    CHECK_MESSAGE(digestOf(with(shippedMovement, "\"gravity\": 18", "\"gravity\": 17"), shippedDamage, shipped) != base,
                  "[pvp-rules-digest-gravity] rulesDigest: the gravity");
    CHECK_MESSAGE(digestOf(with(shippedMovement, "\"hold_jump\": true", "\"hold_jump\": false"), shippedDamage, shipped) != base,
                  "[pvp-rules-digest-hold-jump] rulesDigest: hold_jump");
    CHECK_MESSAGE(digestOf(shippedMovement, with(shippedDamage, "4.0", "4.5"), shipped) != base,
                  "[pvp-rules-digest-fall] rulesDigest: the fall damage's safe height");
    CHECK_MESSAGE(digestOf(shippedMovement, with(shippedDamage, "15}", "16}"), shipped) != base,
                  "[pvp-rules-digest-fall] rulesDigest: the fall damage's points");
    CHECK_MESSAGE(digestOf(shippedMovement, std::nullopt, shipped) != base, "[pvp-rules-digest-fall] rulesDigest: no damage rules");
    CHECK_MESSAGE(digestOf(shippedMovement, shippedDamage, Tables{content.weapons, content.items, with(shippedDeath, "\"seconds\": 3", "\"seconds\": 4"), shippedInteraction, shippedGroundItems, shippedSearch}) != base,
                  "[pvp-rules-digest-death] rulesDigest: the death rules' respawn seconds");
    CHECK_MESSAGE(digestOf(shippedMovement, shippedDamage, Tables{content.weapons, content.items, with(shippedDeath, "\"on_death\": \"keep\"", "\"on_death\": \"corpse\""), shippedInteraction, shippedGroundItems, shippedSearch}) != base,
                  "[pvp-i4death-rules-digest] rulesDigest: where the items go at a death");
    CHECK_MESSAGE(digestOf(shippedMovement, shippedDamage, Tables{content.weapons, content.items, shippedDeath, with(shippedInteraction, "1.5", "1.6"), shippedGroundItems, shippedSearch}) != base,
                  "[pvp-rules-digest-interaction] rulesDigest: the interaction reach");
    CHECK_MESSAGE(digestOf(shippedMovement, shippedDamage, Tables{content.weapons, content.items, shippedDeath, shippedInteraction, with(shippedGroundItems, "2.0", "2.5"), shippedSearch}) != base,
                  "[pvp-rules-digest-ground-items] rulesDigest: the ground item reach");
    CHECK_MESSAGE(digestOf(shippedMovement, shippedDamage, Tables{content.weapons, content.items, shippedDeath, shippedInteraction, with(shippedGroundItems, "0.6", "0.7"), shippedSearch}) != base,
                  "[pvp-i4m-rules-digest-drop] rulesDigest: the ground item drop distance");
    CHECK_MESSAGE(digestOf(shippedMovement, shippedDamage, Tables{content.weapons, content.items, shippedDeath, shippedInteraction, shippedGroundItems, with(shippedSearch, "0.5", "0.75")}) != base,
                  "[pvp-i4s-rules-digest] rulesDigest: the search seconds");
    // Each weapon value, the magazine's presence, the weapons' count; each item value.
    const auto weapon = [&](const auto& change) {
        Tables tables = shipped;
        change(tables.weapons.front().rules);
        return digestOf(shippedMovement, shippedDamage, tables);
    };
    CHECK_MESSAGE(weapon([](sim::WeaponRules& w) { w.shotDamage += 1000; }) != base, "[pvp-rules-digest-weapon] shot damage");
    CHECK_MESSAGE(weapon([](sim::WeaponRules& w) { w.maximumShotDamage += 1000; }) != base, "[pvp-rules-digest-weapon] maximum shot damage");
    CHECK_MESSAGE(weapon([](sim::WeaponRules& w) { w.shotRange += 1.0F; }) != base, "[pvp-rules-digest-weapon] shot range");
    CHECK_MESSAGE(weapon([](sim::WeaponRules& w) { w.noiseMetres += 1.0F; }) != base, "[pvp-rules-digest-weapon] how far it is heard");
    CHECK_MESSAGE(weapon([](sim::WeaponRules& w) { w.cooldownSeconds += 0.01; }) != base, "[pvp-rules-digest-weapon] cooldown");
    CHECK_MESSAGE(weapon([](sim::WeaponRules& w) { w.hideSeconds += 0.01; }) != base, "[pvp-rules-digest-switch] hide seconds");
    CHECK_MESSAGE(weapon([](sim::WeaponRules& w) { w.drawSeconds += 0.01; }) != base, "[pvp-rules-digest-switch] draw seconds");
    CHECK_MESSAGE(weapon([](sim::WeaponRules& w) { w.automatic = !w.automatic; }) != base, "[pvp-rules-digest-switch] automatic");
    CHECK_MESSAGE(weapon([](sim::WeaponRules& w) { w.magazine->capacity += 1; }) != base, "[pvp-rules-digest-weapon] magazine capacity");
    CHECK_MESSAGE(weapon([](sim::WeaponRules& w) { w.magazine->reloadSeconds += 0.1; }) != base, "[pvp-rules-digest-weapon] reload seconds");
    CHECK_MESSAGE(weapon([](sim::WeaponRules& w) { w.magazine->caliber = "rivet"; }) != base, "[pvp-rules-digest-weapon] caliber");
    CHECK_MESSAGE(weapon([](sim::WeaponRules& w) { w.magazine.reset(); }) != base, "[pvp-rules-digest-magazine] whether it has a magazine");
    // The default weapon's (the fists, a weapon without a magazine) values each too.
    const auto fists = [&](const auto& change) {
        Tables tables = shipped;
        change(tables.weapons.at(content.defaultWeapon).rules);
        return digestOf(shippedMovement, shippedDamage, tables);
    };
    REQUIRE(!shipped.weapons.at(content.defaultWeapon).rules.magazine.has_value());
    CHECK_MESSAGE(fists([](sim::WeaponRules& w) { w.shotDamage += 1000; }) != base, "[pvp-rules-digest-fists] shot damage");
    CHECK_MESSAGE(fists([](sim::WeaponRules& w) { w.maximumShotDamage += 1000; }) != base, "[pvp-rules-digest-fists] maximum shot damage");
    CHECK_MESSAGE(fists([](sim::WeaponRules& w) { w.shotRange += 0.1F; }) != base, "[pvp-rules-digest-fists] reach");
    CHECK_MESSAGE(fists([](sim::WeaponRules& w) { w.cooldownSeconds += 0.01; }) != base, "[pvp-rules-digest-fists] cooldown");
    CHECK_MESSAGE(fists([](sim::WeaponRules& w) { w.hideSeconds += 0.01; }) != base, "[pvp-rules-digest-fists] hide seconds");
    CHECK_MESSAGE(fists([](sim::WeaponRules& w) { w.drawSeconds += 0.01; }) != base, "[pvp-rules-digest-fists] draw seconds");
    CHECK_MESSAGE(fists([](sim::WeaponRules& w) { w.automatic = !w.automatic; }) != base, "[pvp-rules-digest-fists] automatic");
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
    // The slots inside (inventory-i4-data declaration 4.1): their count, a name, a kind.
    CHECK_MESSAGE(item(0, [](sim::ItemDefinition& i) { i.container.push_back({"pack_1", "pack"}); }) != base, "[pvp-rules-digest-item-container] count");
    CHECK_MESSAGE(item(4, [](sim::ItemDefinition& i) { i.container.back().name = "pack_9"; }) != base, "[pvp-rules-digest-item-container] a name");
    CHECK_MESSAGE(item(4, [](sim::ItemDefinition& i) { i.container.back().kind = "pouch"; }) != base, "[pvp-rules-digest-item-container] a kind");
    // What it reads as (focus-card declaration 3.2): the name's line and text, whether it has a description, the
    // description's line and text. (Its colour is the look's, which the definition does not hold: InventoryRulesTests
    // [pvp-item-look-apart].)
    CHECK_MESSAGE(item(0, [](sim::ItemDefinition& i) { i.name.text = "other"; }) != base, "[pvp-rules-digest-item-name] text");
    CHECK_MESSAGE(item(0, [](sim::ItemDefinition& i) { i.name.line = "item.other.name"; }) != base, "[pvp-rules-digest-item-name] line");
    CHECK_MESSAGE(item(0, [](sim::ItemDefinition& i) { i.description = sim::ItemLine{"item.d", "d"}; }) != base,
                  "[pvp-rules-digest-item-description] whether it has one");
    {
        Tables described = shipped;
        described.items.at(0).description = sim::ItemLine{"item.d", "d"};
        const auto withDescription = digestOf(shippedMovement, shippedDamage, described);
        described.items.at(0).description->text = "e";
        CHECK_MESSAGE(digestOf(shippedMovement, shippedDamage, described) != withDescription, "[pvp-rules-digest-item-description] text");
        described.items.at(0).description = sim::ItemLine{"item.e", "d"};
        CHECK_MESSAGE(digestOf(shippedMovement, shippedDamage, described) != withDescription, "[pvp-rules-digest-item-description] line");
    }
    // Each item's own digest (Q1 A): one item's change leaves the others'; the table's order is the rules digest's.
    {
        std::vector<std::uint64_t> before;
        for (const sim::ItemDefinition& each : shipped.items) before.push_back(PW::ItemDigest(each));
        sim::ItemDefinition changed = shipped.items.at(0);
        changed.name.text = "other";
        CHECK_MESSAGE(PW::ItemDigest(changed) != before.at(0), "[pvp-item-digest] its own change");
        CHECK_MESSAGE(PW::ItemDigest(shipped.items.at(1)) == before.at(1), "[pvp-item-digest] another's stays");
        CHECK_MESSAGE(before.at(0) != before.at(1), "[pvp-item-digest] two items, two digests");
        const auto worth = [&](const std::optional<std::uint32_t> value) {
            sim::ItemDefinition item = shipped.items.at(1);
            item.value = value;
            return PW::ItemDigest(item);
        };
        CHECK_MESSAGE((std::set<std::uint64_t>{worth(std::nullopt), worth(1), worth(2)}.size() == 3U), "[pvp-item-digest] what one is worth, and whether it says it");
        // Every value of how it is taken.
        const auto taken = [&](const auto& change) {
            sim::ItemDefinition item = shipped.items.at(1);
            item.take = sim::ItemTake{.seconds = 3.0, .walk = 500, .hp = 20, .gives = {{{"a", 0}, 5.0}}, .cures = {{"b", 1}}};
            change(item);
            return PW::ItemDigest(item);
        };
        const std::set<std::uint64_t> takes{before.at(1),
                                            taken([](sim::ItemDefinition&) {}),
                                            taken([](sim::ItemDefinition& item) { item.take->seconds = 4.0; }),
                                            taken([](sim::ItemDefinition& item) { item.take->walk = 400; }),
                                            taken([](sim::ItemDefinition& item) { item.take->hp = 21; }),
                                            taken([](sim::ItemDefinition& item) { item.take->hp = 1; }),
                                            taken([](sim::ItemDefinition& item) { item.take->hp.reset(); }),
                                            taken([](sim::ItemDefinition& item) { item.take->gives.front().effect.id = "c"; }),
                                            taken([](sim::ItemDefinition& item) { item.take->gives.front().seconds = 6.0; }),
                                            taken([](sim::ItemDefinition& item) { item.take->gives.front().seconds.reset(); }),
                                            taken([](sim::ItemDefinition& item) { item.take->gives.clear(); }),
                                            taken([](sim::ItemDefinition& item) { item.take->cures.front().id = "c"; }),
                                            taken([](sim::ItemDefinition& item) { item.take->cures.clear(); })};
        CHECK_MESSAGE(takes.size() == 13U, "[pvp-use-digest]");
        Tables swapped = shipped;
        std::swap(swapped.items.at(0), swapped.items.at(1));
        CHECK_MESSAGE(digestOf(shippedMovement, shippedDamage, swapped) != base, "[pvp-rules-digest-item-order]");
    }
    // The shipped survival on the shipped field is these tables (which layer names a kind does not change the digest).
    std::string error;
    const auto movement = sim::ParseMovementRules(shippedMovement, error);
    REQUIRE_MESSAGE(movement.has_value(), error);
    CHECK(Multi(content, 0).tables.movement == *movement);
    CHECK(content.RulesOf(PW::WorldEnd::Match, 0, Field()).digest == base);
}

TEST_CASE("world: rules without damage rules play with none; damage rules are read from their file") {
    RulesFolder folder;
    folder.Write("rules/soft.json", R"({"version": 1, "fall_damage": {"safe_height": 2.5, "points_per_metre": 40}})");
    folder.Write("rules/rules.json", LayerText(CommonWithout("damage")));
    folder.TeamRules({{"a.json", TeamRulesFileText("none")}, {"b.json", TeamRulesFileText("soft", R"({"damage": "rules/soft.json"})", false)}});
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
    refused([](F f) { f.TeamRules({{"a.json", TeamRulesFileText("a", R"({"weapons": "rules/movement_rules.json"})")}}); }, "team_rules/a.json: the game knows no rule kind 'weapons'");
    refused([](F f) { f.Write("plays/solo.json", LayerText(R"({"seats": "rules/movement_rules.json"})")); }, "plays/solo.json: the game knows no rule kind 'seats'");
    for (const char* kind : {"movement", "interaction", "ground_items", "search"}) {
        refused([&](F f) { f.Write("rules/rules.json", LayerText(CommonWithout(kind))); },
                std::string("no layer names ") + kind + " rules");
    }
    // The kinds the shipped stages own: a stage without one, at the end that requires it.
    for (const char* kind : {"death", "entry"}) {
        refused([&](F f) { f.Stages({{"field.json", StageText("field", StageWithout(kind))}}); }, std::string("no layer names ") + kind + " rules");
    }
    // Each composition a World can play is checked: movement at the multiplayer end only leaves the single player's
    // without it.
    refused([](F f) {
        f.Write("rules/rules.json", LayerText(CommonWithout("movement")));
        f.Write("plays/multi.json", LayerText(R"({"movement": "rules/movement_rules.json", "seat": "rules/seat_rules.json"})"));
    }, "/plays/solo.json, ");
    refused([](F f) { f.TeamRules({{"a.json", TeamRulesFileText("a", "{}", false)}}); }, "0 team rules are solo, not one");
    refused([](F f) { f.TeamRules({{"a.json", TeamRulesFileText("a")}, {"b.json", TeamRulesFileText("b")}}); }, "2 team rules are solo, not one");
    refused([](F f) { f.TeamRules({{"a.json", TeamRulesFileText("same")}, {"b.json", TeamRulesFileText("same", "{}", false)}}); }, "another installed team rule has the id 'same'");
    refused([](F f) { f.TeamRules({{"a.json", TeamRulesFileText(std::string(65, 'a'))}}); }, "id is 1 to 64 characters");
    // A team rule says no arenas (any team rule plays any map: map-is-map Q4).
    refused([](F f) { f.TeamRules({{"a.json", R"({"version": 1, "id": "a", "name": "N", "solo": true, "rules": {}, "arenas": []})"}}); }, "arenas");
    refused([](F f) { f.TeamRules({{"a.json", TeamRulesFileText("a", R"({"damage": "../rules/damage_rules.json"})")}}); }, "not a path inside the content");
    refused([](F f) { f.Write("rules/rules.json", LayerText(R"({"movement": "rules/missing.json"})")); }, "missing.json");
    refused([](F f) { f.Write("rules/rules.json", LayerText(R"({"movement": "rules/movement_rules.json", "movement": "rules/movement_rules.json"})")); },
            "repeated key 'movement'");
    refused([](F f) { f.Write("rules/rules.json", LayerText(CommonWithout("damage").replace(1, 0, R"("damage": "rules/movement_rules.json", )"))); },
            "rules/movement_rules.json: unsupported version");
    refused([](F f) { f.Write("plays/multi.json", R"({"version": 2, "rules": {}})"); }, "plays/multi.json: unsupported version");
}

// ---- The stages (safehouse phase 1 declaration, T; map-is-map declaration 4): what changes from one place to another,
// an expedition's leg names its stage.

TEST_CASE("world: stages: a list and its files read; the shipped ones are training first, then field, the safehouse, the raid and the carrying safehouse") {
    std::string error;
    const auto list = PW::ParseStageList(R"({"version": 1, "stages": ["a.json", "b.json"]})", error);
    REQUIRE_MESSAGE(list.has_value(), error);
    CHECK(*list == std::vector<std::string>{"a.json", "b.json"});
    const auto file = PW::ParseStage(R"({"version": 1, "id": "safe", "rules": {"entry": "rules/entry_empty.json"}})", error);
    REQUIRE_MESSAGE(file.has_value(), error);
    CHECK(file->id == "safe");
    const PW::RuleFiles expected{{"entry", "rules/entry_empty.json"}};
    CHECK_MESSAGE(file->rules == expected, "[pvp-stage-read]");
    const PW::GameContent& content = *ShippedContent();
    REQUIRE(content.rules.stages.size() == 5);
    CHECK_MESSAGE(content.rules.stages[0].id == "training", "[pvp-stage-shipped] the first is the one played when none is said");
    CHECK(content.rules.stages[1].id == "field");
    CHECK(content.FindStage("field") == std::optional<std::size_t>{1});
    CHECK(content.rules.stages[2].id == "safehouse");
    CHECK(content.rules.stages[3].id == "raid");
    CHECK(content.rules.stages[4].id == "safehouse_carry");
    CHECK_FALSE(content.FindStage("no_such_stage").has_value());
    // Back after 3 s on both (map-is-map declaration 4: the field is the behaviour before stages); the items differ
    // (inventory-i4-death declaration 4.1): the training ground leaves a corpse at a death, the field keeps them on
    // the player.
    const sim::DeathRules training = content.RulesOf(PW::WorldEnd::Match, 0, 0).tables.death;
    const sim::DeathRules field = content.RulesOf(PW::WorldEnd::Match, 0, 1).tables.death;
    CHECK(training.afterSeconds == 3.0);
    CHECK(field.afterSeconds == 3.0);
    CHECK_MESSAGE(training.onDeath == sim::ItemsOnDeath::Corpse, "[pvp-i4death-stage-death] the training ground leaves a corpse");
    CHECK_MESSAGE(field.onDeath == sim::ItemsOnDeath::Keep, "[pvp-i4death-stage-death] the field keeps the items on the player");
}

TEST_CASE("world: stages: a list or a stage file that says what the game does not take does not load, saying what") {
    const auto listRefused = [](const std::string& text, const std::string& expected) {
        std::string error;
        CHECK_FALSE_MESSAGE(PW::ParseStageList(text, error).has_value(), "refused: " << expected);
        CHECK_MESSAGE(error.find(expected) != std::string::npos, "[pvp-stage-read] " << error);
    };
    listRefused(R"({"version": 2, "stages": ["a.json"]})", "unsupported version");
    listRefused(R"({"version": 1, "stages": "a.json"})", "stages is not an array");
    listRefused(R"({"version": 1, "stages": ["../a.json"]})", "not a plain file name");
    listRefused(R"({"version": 1, "stages": []})", "names no stage");
    const auto refused = [](const std::string& text, const std::string& expected) {
        std::string error;
        CHECK_FALSE_MESSAGE(PW::ParseStage(text, error).has_value(), "refused: " << expected);
        CHECK_MESSAGE(error.find(expected) != std::string::npos, "[pvp-stage-read] " << error);
    };
    refused(R"({"version": 2, "id": "a", "rules": {}})", "unsupported version");
    refused(R"({"version": 1, "rules": {}})", "missing member id");
    refused(R"({"version": 1, "id": "", "rules": {}})", "id is 1 to 64 characters");
    refused(R"({"version": 1, "id": "a"})", "missing member rules");
    refused(R"({"version": 1, "id": "a", "name": "N", "rules": {}})", "name");
    refused(R"({"version": 1, "id": "a", "rules": {"entry": "../rules/entry_empty.json"}})", "not a path inside the content");
}

TEST_CASE("world: stages: every composition with every stage is checked: a kind in a stage and another layer, a stage without a required kind, two stages of one id") {
    const auto refused = [](const auto& write, const std::string& expected) {
        RulesFolder folder;
        write(folder);
        std::string error;
        CHECK_FALSE_MESSAGE(Load(folder, error) != nullptr, "[pvp-stage-compose] refused: " << expected);
        CHECK_MESSAGE(error.find(expected) != std::string::npos, "[pvp-stage-compose] " << error);
    };
    using F = const RulesFolder&;
    // A stage and the common layer both name movement.
    refused([](F f) { f.Write("stages/field.json", StageText("field", StageWithout("").insert(1, R"("movement": "rules/movement_rules.json", )"))); },
            "stages/field.json: the rule kind 'movement' is also ");
    // A team rule and a stage both name death: checked with every stage (the second one here).
    refused([](F f) {
        f.TeamRules({{"a.json", TeamRulesFileText("a", R"({"death": "rules/death_rules.json"})")}});
        f.Stages({{"one.json", StageText("one", R"({"entry": "rules/entry_empty.json"})")}, {"two.json", StageText("two", StageWithout(""))}});
    }, "stages/two.json: the rule kind 'death' is also ");
    refused([](F f) { f.Stages({{"a.json", StageText("a", StageWithout("entry"))}}); }, "no layer names entry rules");
    refused([](F f) { f.Stages({{"a.json", StageText("same", StageWithout(""))}, {"b.json", StageText("same", StageWithout(""))}}); },
            "stages/b.json: another installed stage has the id 'same'");
    refused([](F f) { f.Write("stages/stages.json", R"({"version": 1, "stages": ["missing.json"]})"); }, "missing.json");
    refused([](F f) { f.Stages({{"a.json", StageText("a", R"({"weapons": "rules/movement_rules.json"})")}}); }, "stages/a.json: the game knows no rule kind 'weapons'");
}

// ---- The entry rules (safehouse phase 1 declaration, T; Q-T2 A): whether a game takes the carried items from the
// save, and so writes back what the player has when it ends. A stage's (stages/): the training ground takes nothing.

TEST_CASE("world: entry: the shipped field takes the carried items and the training stage does not, at both ends") {
    const PW::GameContent& content = *ShippedContent();
    const auto training = content.FindStage("training");
    REQUIRE(training.has_value());
    CHECK_MESSAGE(content.RulesOf(PW::WorldEnd::Match, 0, Field()).tables.entry.carried == sim::CarriedEntry::Taken, "[pvp-stage-entry-shipped] the field, multiplayer");
    CHECK_MESSAGE(content.RulesOf(PW::WorldEnd::Local, 0, Field()).tables.entry.carried == sim::CarriedEntry::Taken, "[pvp-stage-entry-shipped] the field, single player");
    CHECK_MESSAGE(content.RulesOf(PW::WorldEnd::Match, 0, *training).tables.entry.carried == sim::CarriedEntry::None, "[pvp-stage-entry-shipped] the training stage, multiplayer");
    CHECK_MESSAGE(content.RulesOf(PW::WorldEnd::Local, 0, *training).tables.entry.carried == sim::CarriedEntry::None, "[pvp-stage-entry-shipped] the training stage, single player");
}

TEST_CASE("world: entry: an entry table read strictly names its file and key") {
    const auto refused = [](const std::string& table, const std::vector<std::string>& expected) {
        RulesFolder folder;
        folder.Write("rules/entry.json", table);
        folder.Stages({{"s.json", StageText("s", R"({"death": "rules/death_rules.json", "entry": "rules/entry.json"})")}});
        std::string error;
        CHECK_FALSE_MESSAGE(Load(folder, error) != nullptr, "[pvp-stage-entry-refused] " << table);
        for (const std::string& part : expected) CHECK_MESSAGE(error.find(part) != std::string::npos, "[pvp-stage-entry-refused] " << error);
    };
    refused(R"({"version": 1, "carried": "taken"})", {"rules/entry.json", "version"});
    refused(R"({"version": 2})", {"rules/entry.json", "carried"});
    refused(R"({"version": 2, "carried": true})", {"rules/entry.json", "carried"});
    refused(R"({"version": 2, "carried": "kept"})", {"rules/entry.json", "carried", "kept"});
    refused(R"({"version": 2, "carried": "taken", "write_back": true})", {"rules/entry.json", "write_back"});
    const std::pair<const char*, sim::CarriedEntry> values[] = {
        {"none", sim::CarriedEntry::None}, {"taken", sim::CarriedEntry::Taken}, {"worn", sim::CarriedEntry::Worn}};
    for (const auto& [name, carried] : values) {
        RulesFolder folder;
        folder.Write("rules/entry.json", std::string(R"({"version": 2, "carried": ")") + name + R"("})");
        // Nothing dropped there and no magazine filled, as "worn" needs it.
        folder.Stages({{"s.json", StageText("s", R"({"death": "rules/death_safehouse.json", "entry": "rules/entry.json", "player_actions": "rules/player_actions_none.json"})")}});
        std::string error;
        const auto content = Load(folder, error);
        REQUIRE_MESSAGE(content != nullptr, error);
        CHECK_MESSAGE(Multi(*content, 0).tables.entry.carried == carried, "[pvp-stage-entry-read] " << name);
        CHECK_MESSAGE(Solo(*content).tables.entry.carried == carried, "[pvp-stage-entry-read] " << name);
    }
}

TEST_CASE("world: entry: carried is in the rules digest; a Client of a stage that takes otherwise than the Match's is a rules mismatch") {
    const auto contentWith = [](const std::string& carried, const std::string& more = "", const std::string& death = "death_training") {
        RulesFolder folder;
        folder.Write("rules/entry.json", R"({"version": 2, "carried": ")" + carried + R"("})");
        folder.Write("stages/training.json", StageText("training", R"({"death": "rules/)" + death + R"(.json", "entry": "rules/entry.json", "record": "rules/record_none.json")" + more + "}"));
        std::string error;
        auto content = Load(folder, error);
        REQUIRE_MESSAGE(content != nullptr, error);
        return content;
    };
    const auto shipped = contentWith("none");
    const auto other = contentWith("taken");
    const auto training = [](const PW::GameContent& content) { return content.RulesOf(PW::WorldEnd::Match, 0, *content.FindStage("training")); };
    CHECK(training(*shipped).digest == training(*ShippedContent()).digest);
    CHECK_MESSAGE(training(*other).digest != training(*shipped).digest, "[pvp-stage-entry-digest]");
    // Worn needs a stage where nothing is dropped and no magazine filled: the three on one.
    const std::string noDrop = R"(, "player_actions": "rules/player_actions_none.json")";
    std::set<std::uint64_t> digests;
    for (const char* carried : {"none", "taken", "worn"}) digests.insert(training(*contentWith(carried, noDrop, "death_safehouse")).digest);
    CHECK_MESSAGE(digests.size() == 3, "[pvp-stage-entry-digest] worn");
    // Match and Client play the first stage (none said): the training stage.
    REQUIRE(ShippedContent()->FindStage("training") == std::optional<std::size_t>{0});
    Session session(1, 4, 0, other);
    session.Frames(90);
    const PW::ContentMismatch& mismatch = *session.Client(0).Resource<PW::ContentMismatch>();
    CHECK_MESSAGE(mismatch.kind == PW::MismatchKind::Rules, "[pvp-stage-entry-mismatch] " << mismatch.reason);
}

// ---- The player action rules (pvp-stage-item-rules declaration 2.6, J1, J2, J10): whether items are dropped and taken,
// guns fire and items are used on a stage.

TEST_CASE("world: player actions: the table reads strictly; unsaid, all is allowed; each value is in the rules digest, not whether a layer said it") {
    std::string error;
    CHECK_MESSAGE((sim::ParsePlayerActionRules(R"({"version": 2, "drop_and_take_items": false, "fire_guns": true, "use_items": true})", error) == sim::PlayerActionRules{false, true, true}),
                  "[pvp-act-read]");
    CHECK_MESSAGE((sim::ParsePlayerActionRules(R"({"version": 2, "drop_and_take_items": true, "fire_guns": false, "use_items": true})", error) == sim::PlayerActionRules{true, false, true}),
                  "[pvp-act-read]");
    CHECK_MESSAGE((sim::ParsePlayerActionRules(R"({"version": 2, "drop_and_take_items": true, "fire_guns": true, "use_items": false})", error) == sim::PlayerActionRules{true, true, false}),
                  "[pvp-act-read]");
    const auto refused = [&](const std::string& text, const std::string& what) {
        CHECK_FALSE_MESSAGE(sim::ParsePlayerActionRules(text, error).has_value(), "[pvp-act-read] " << text);
        CHECK_MESSAGE(error.find(what) != std::string::npos, "[pvp-act-read] expected '" << what << "', read: " << error);
    };
    refused(R"({"version": 1, "drop_and_take_items": true, "fire_guns": true})", "version");
    refused(R"({"version": 2, "fire_guns": true, "use_items": true})", "drop_and_take_items");
    refused(R"({"version": 2, "drop_and_take_items": true, "use_items": true})", "fire_guns");
    refused(R"({"version": 2, "drop_and_take_items": true, "fire_guns": true})", "use_items");
    refused(R"({"version": 2, "drop_and_take_items": 1, "fire_guns": true, "use_items": true})", "drop_and_take_items");
    refused(R"({"version": 2, "drop_and_take_items": true, "fire_guns": "no", "use_items": true})", "fire_guns");
    refused(R"({"version": 2, "drop_and_take_items": true, "fire_guns": true, "use_items": 0})", "use_items");
    refused(R"({"version": 2, "drop_and_take_items": true, "fire_guns": true, "use_items": true, "reload": true})", "'reload'");

    const auto field = [](const PW::GameContent& content) { return content.RulesOf(PW::WorldEnd::Match, 0, Field()); };
    const auto digest = [&](const bool dropAndTake, const bool fire, const bool use = true) {
        return field(*WithPlayerActions(ShippedContent(), "field", {dropAndTake, fire, use})).digest;
    };
    const PW::PlayedRules unsaid = field(*ShippedContent());
    CHECK_MESSAGE((unsaid.tables.playerActions == sim::PlayerActionRules{true, true, true}), "[pvp-act-unsaid] all allowed");
    CHECK_MESSAGE(digest(true, true) == unsaid.digest, "[pvp-act-digest] said as they are unsaid");
    const std::set<std::uint64_t> digests{digest(true, true), digest(false, true), digest(true, false), digest(false, false), digest(true, true, false)};
    CHECK_MESSAGE(digests.size() == 5, "[pvp-act-digest] each value");
}

TEST_CASE("world: player actions: a stage whose players wear the save's items and may drop them does not load, naming the stage's file and both kinds; any other entry goes with either") {
    const auto load = [](const std::string& entry, const std::string& actions, std::string& error) {
        RulesFolder folder;
        folder.Write("rules/drop.json", R"({"version": 2, "drop_and_take_items": true, "fire_guns": false, "use_items": false})");
        // The stage before it says its own: what one composition reads is not another's.
        folder.Stages({{"before.json", StageText("before", R"({"death": "rules/death_safehouse.json", "entry": "rules/entry_worn.json", "player_actions": "rules/player_actions_none.json"})")},
                       {"s.json", StageText("s", R"({"death": "rules/death_safehouse.json", "entry": ")" + entry + "\"" + actions + "}")}});
        return Load(folder, error) != nullptr;
    };
    const std::string none = R"(, "player_actions": "rules/player_actions_none.json")";
    const std::string drop = R"(, "player_actions": "rules/drop.json")";
    for (const std::string& actions : {std::string(), drop, none}) {
        CAPTURE(actions);
        std::string error;
        for (const char* entry : {"rules/entry_empty.json", "rules/entry_carried.json"}) {
            CHECK_MESSAGE(load(entry, actions, error), "[pvp-act-worn-drop] " << entry << ": " << error);
        }
        CHECK_MESSAGE(load("rules/entry_worn.json", actions, error) == (actions == none), "[pvp-act-worn-drop] worn: " << error);
        if (actions == none) continue;
        for (const char* part : {"stages/s.json", "entry", "worn", "player_actions", "drop_and_take_items"}) {
            CHECK_MESSAGE(error.find(part) != std::string::npos, "[pvp-act-worn-drop] " << part << " in: " << error);
        }
    }
}

// ---- The record rules and a respawn's magazines (pvp-stage-item-rules declaration 8.2, 8.3; J16, J21).

TEST_CASE("world: record: the table reads strictly; unsaid, a game that takes the carried items counts and no other does; the value is in the rules digest, not whether a layer said it") {
    std::string error;
    CHECK_MESSAGE(sim::ParseRecordRules(R"({"version": 1, "counted": true})", error) == sim::RecordRules{true}, "[pvp-res-record-read]");
    CHECK_MESSAGE(sim::ParseRecordRules(R"({"version": 1, "counted": false})", error) == sim::RecordRules{false}, "[pvp-res-record-read]");
    const auto refused = [&](const std::string& text, const std::string& what) {
        CHECK_FALSE_MESSAGE(sim::ParseRecordRules(text, error).has_value(), "[pvp-res-record-read] " << text);
        CHECK_MESSAGE(error.find(what) != std::string::npos, "[pvp-res-record-read] expected '" << what << "', read: " << error);
    };
    refused(R"({"version": 2, "counted": true})", "version");
    refused(R"({"version": 1})", "counted");
    refused(R"({"version": 1, "counted": 1})", "counted");
    refused(R"({"version": 1, "counted": true, "games": true})", "'games'");

    const auto played = [](const std::string& entry, const std::string& record, std::string& why) -> std::optional<PW::PlayedRules> {
        RulesFolder folder;
        folder.Write("rules/record.json", R"({"version": 1, "counted": )" + (record.empty() ? "true" : record) + "}");
        const std::string said = record.empty() ? "" : R"(, "record": "rules/record.json")";
        folder.Stages({{"s.json", StageText("s", R"({"death": "rules/death_safehouse.json", "player_actions": "rules/player_actions_none.json", "entry": "rules/)" +
                                                     entry + R"(.json")" + said + "}")}});
        const auto content = Load(folder, why);
        if (content == nullptr) return std::nullopt;
        return Multi(*content, 0);
    };
    const auto unsaid = played("entry_carried", "", error);
    const auto counted = played("entry_carried", "true", error);
    const auto uncounted = played("entry_carried", "false", error);
    REQUIRE_MESSAGE((unsaid && counted && uncounted), error);
    CHECK_MESSAGE((PW::CountsInRecord(unsaid->tables) && PW::CountsInRecord(counted->tables) && !PW::CountsInRecord(uncounted->tables)), "[pvp-res-record-counts]");
    CHECK_MESSAGE(unsaid->digest == counted->digest, "[pvp-res-record-digest] said as it is unsaid");
    CHECK_MESSAGE(uncounted->digest != counted->digest, "[pvp-res-record-digest]");
    for (const auto& [entry, word] : {std::pair{"entry_empty", "none"}, {"entry_worn", "worn"}}) {
        CAPTURE(word);
        std::string why;
        for (const char* record : {"", "false"}) {
            const auto rules = played(entry, record, why);
            REQUIRE_MESSAGE(rules.has_value(), why);
            CHECK_MESSAGE(!PW::CountsInRecord(rules->tables), "[pvp-res-record-counts] it takes nothing");
        }
        CHECK_FALSE_MESSAGE(played(entry, "true", why).has_value(), "[pvp-res-record-takes-nothing]");
        for (const char* part : {"stages/s.json", "record", "counted", "entry", "taken"}) {
            CHECK_MESSAGE(why.find(part) != std::string::npos, "[pvp-res-record-takes-nothing] " << part << " in: " << why);
        }
    }
}

TEST_CASE("world: death: whether a respawn fills the magazines is in the rules digest; a stage whose players wear the save's items may not say so") {
    const auto played = [](const std::string& entry, const std::string& refill, std::string& why) -> std::optional<PW::PlayedRules> {
        RulesFolder folder;
        folder.Write("rules/death.json", R"({"version": 3, "after_death": {"respawn": {"seconds": 3, "refill_magazines": )" + refill + R"(}}, "items": {"on_death": "keep"}})");
        folder.Stages({{"s.json", StageText("s", R"({"death": "rules/death.json", "player_actions": "rules/player_actions_none.json", "entry": "rules/)" + entry + R"(.json"})")}});
        const auto content = Load(folder, why);
        if (content == nullptr) return std::nullopt;
        return Multi(*content, 0);
    };
    std::string error;
    const auto filled = played("entry_carried", "true", error);
    const auto kept = played("entry_carried", "false", error);
    REQUIRE_MESSAGE((filled && kept), error);
    CHECK_MESSAGE(filled->digest != kept->digest, "[pvp-res-refill-digest]");
    CHECK_MESSAGE(played("entry_worn", "false", error).has_value(), "[pvp-res-refill-worn] " << error);
    CHECK_FALSE_MESSAGE(played("entry_worn", "true", error).has_value(), "[pvp-res-refill-worn]");
    for (const char* part : {"stages/s.json", "entry", "worn", "death", "refill_magazines"}) {
        CHECK_MESSAGE(error.find(part) != std::string::npos, "[pvp-res-refill-worn] " << part << " in: " << error);
    }
}

TEST_CASE("world: the shipped stages: which are in the record, and which fill the magazines at a respawn") {
    const PW::GameContent& content = *ShippedContent();
    struct Shipped { const char* stage; bool counts; bool refills; };
    for (const auto& [stage, counts, refills] : {Shipped{"training", false, true}, {"field", true, true}, {"safehouse", false, false}, {"raid", true, false}}) {
        for (const PW::WorldEnd end : {PW::WorldEnd::Match, PW::WorldEnd::Local}) {
            const PW::RuleTables tables = content.RulesOf(end, 0, *content.FindStage(stage)).tables;
            CHECK_MESSAGE(PW::CountsInRecord(tables) == counts, "[pvp-res-record-shipped] " << stage);
            CHECK_MESSAGE(tables.death.refillMagazines == refills, "[pvp-res-refill-shipped] " << stage);
            // The raid says it by its death: a player who dies there does not come back.
            CHECK((tables.death.after == sim::AfterDeath::End) == (std::string_view(stage) == "raid"));
        }
    }
}

TEST_CASE("world: hideout: an author's own safehouse where items may be dropped does not load, naming its stage's file") {
    ContentFolder folder;
    AddHideout(folder.root, R"({"version": 2, "drop_and_take_items": true, "fire_guns": true, "use_items": true})");
    std::string error;
    CHECK_FALSE_MESSAGE(PW::LoadGameContent(folder.root.string(), error).has_value(), "[pvp-act-hideout-drop]");
    CHECK_MESSAGE(error.find("stages/hideout.json") != std::string::npos, "[pvp-act-hideout-drop] " << error);
}

// ---- The seat rules (disconnect-keep-seat declaration 4.3; map-is-map declaration 7): how long the Match keeps a seat
// whose connection ended. The multiplayer end's (plays/multi.json): the single player has no seat to keep.

TEST_CASE("world: seat: the shipped multiplayer end reads the seat rules; the single player's end needs none") {
    const PW::GameContent& content = *ShippedContent();
    const PW::PlayedRules multi = Multi(content, 0);
    CHECK_MESSAGE(!multi.tables.seat.holdSeconds.has_value(), "[ks-seat-shipped] the seat is kept until the game ends");
    CHECK(PW::GameRulesOf(content, multi.tables, 0).tables.seat == multi.tables.seat);
    CHECK_MESSAGE((content.rules.ends[static_cast<std::size_t>(PW::PlayEnd::Solo)].kinds == 0), "[ks-seat-shipped] plays/solo.json names nothing");
}

TEST_CASE("world: seat: a multiplayer end without seat rules does not load, the single player's end loads without; a seat table read strictly names its file and key") {
    {
        RulesFolder folder;
        folder.Write("plays/multi.json", LayerText("{}"));
        std::string error;
        CHECK_FALSE_MESSAGE(Load(folder, error) != nullptr, "[ks-seat-rules-optional] no seat rules at the multiplayer end");
        CHECK_MESSAGE(error.find("no layer names seat rules") != std::string::npos, "[ks-seat-rules-optional] " << error);
    }
    const auto refused = [](const std::string& table, const std::vector<std::string>& expected) {
        RulesFolder folder;
        folder.Write("rules/seat.json", table);
        folder.Write("plays/multi.json", LayerText(R"({"seat": "rules/seat.json"})"));
        std::string error;
        CHECK_FALSE_MESSAGE(Load(folder, error) != nullptr, "[ks-seat-rules-optional] " << table);
        for (const std::string& part : expected) CHECK_MESSAGE(error.find(part) != std::string::npos, "[ks-seat-rules-optional] " << error);
    };
    refused(R"({"version": 2, "hold_seconds": 1})", {"rules/seat.json", "version"});
    refused(R"({"version": 1, "hold_seconds": -1})", {"rules/seat.json", "hold_seconds"});
    refused(R"({"version": 1, "hold_seconds": "5"})", {"rules/seat.json", "hold_seconds"});
    refused(R"({"version": 1, "hold_seconds": 5, "reconnect": true})", {"rules/seat.json", "reconnect"});
    RulesFolder folder;
    folder.Write("rules/seat.json", R"({"version": 1, "hold_seconds": 12.5})");
    folder.Write("plays/multi.json", LayerText(R"({"seat": "rules/seat.json"})"));
    std::string error;
    const auto content = Load(folder, error);
    REQUIRE_MESSAGE(content != nullptr, error);
    CHECK(Multi(*content, 0).tables.seat.holdSeconds == 12.5);
    CHECK_MESSAGE(!Solo(*content).tables.seat.holdSeconds.has_value(), "[ks-seat-multi-only] the single player's end does not compose plays/multi.json");
}

TEST_CASE("world: seat: seat rules without hold_seconds keep the seat until the game ends; 0 keeps none") {
    const auto read = [](const std::string& table) {
        RulesFolder folder;
        folder.Write("rules/seat.json", table);
        folder.Write("plays/multi.json", LayerText(R"({"seat": "rules/seat.json"})"));
        std::string error;
        const auto content = Load(folder, error);
        REQUIRE_MESSAGE(content != nullptr, error);
        return Multi(*content, 0).tables.seat;
    };
    CHECK_MESSAGE(!read(R"({"version": 1})").holdSeconds.has_value(), "[ks-seat-until-end] no hold_seconds: until the game ends");
    CHECK_MESSAGE(read(R"({"version": 1, "hold_seconds": 0})").holdSeconds == 0.0, "[ks-seat-until-end] 0 is not the same as absent");
}

TEST_CASE("world: seat: hold_seconds is in the rules digest, and whether the seat rules have it") {
    const auto digestWith = [](const std::string& seconds) {
        RulesFolder folder;
        folder.Write("rules/seat.json", seconds.empty() ? std::string(R"({"version": 1})") : R"({"version": 1, "hold_seconds": )" + seconds + "}");
        folder.Write("plays/multi.json", LayerText(R"({"seat": "rules/seat.json"})"));
        std::string error;
        const auto content = Load(folder, error);
        REQUIRE_MESSAGE(content != nullptr, error);
        return Multi(*content, 0).digest;
    };
    CHECK(digestWith("") == Multi(*ShippedContent(), 0).digest);
    CHECK_MESSAGE(digestWith("10") != digestWith("0"), "[ks-seat-digest]");
    CHECK_MESSAGE(digestWith("0") != digestWith(""), "[ks-seat-digest-until-end] until the game ends is not 0");
}
