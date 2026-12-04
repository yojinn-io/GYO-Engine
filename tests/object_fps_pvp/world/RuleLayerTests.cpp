// The game's rules in layers (world/Rules.hpp; map-is-map declaration 2.3): the common rules (rules/rules.json), the
// end's (plays/solo.json, plays/multi.json) and the team rule's (team_rules/), composed with each kind in one layer; the
// shipped survival, what the layers may not say, and the rules digest. A Client whose team rule is not the Match's:
// WorldTests.cpp (its Session). The character's and the arena's digests: ContentTests.cpp.
#include <doctest/doctest.h>

#include "WorldTestSupport.hpp"

#include "object_fps_pvp/world/Rules.hpp"

#include <filesystem>
#include <fstream>
#include <random>
#include <sstream>


using namespace object_fps_pvp::test;
namespace sim = object_fps_pvp::sim;

namespace {

// The shipped content with the folder's rules (TryWithTeamRules). nullptr with error: they do not load.
std::shared_ptr<PW::GameContent> Load(const RulesFolder& folder, std::string& error) { return TryWithTeamRules(folder, error); }

// What a Match plays with a team rule, and what the single player plays.
PW::PlayedRules Multi(const PW::GameContent& content, const std::size_t teamRules) { return content.RulesOf(PW::WorldEnd::Match, teamRules); }
PW::PlayedRules Solo(const PW::GameContent& content) { return content.RulesOf(PW::WorldEnd::Local, 0); }

} // namespace

TEST_CASE("world: the shipped team rules: survival only, the single player's, with the shipped tables at both ends") {
    const PW::GameContent& content = *ShippedContent();
    REQUIRE(content.rules.teamRules.size() == 1);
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
    CHECK_MESSAGE(content->RulesOf(PW::WorldEnd::Local, 0).teamRules == 1, "[pvp-rules-solo-team-rules] the single player plays the solo one");
    CHECK(content->RulesOf(PW::WorldEnd::Match, 0).teamRules == 0);
}

TEST_CASE("world: team rules read; one with other rules has another digest, the same values the same one") {
    RulesFolder folder;
    folder.Write("rules/slow.json", R"({"version": 4, "gravity": 9, "hold_jump": true})");
    // The movement rules from the team rules, not the common layer: each team rule gives its own.
    folder.Write("rules/rules.json", LayerText(CommonWithout("movement")));
    // The same values as the shipped written otherwise (CRLF, other spaces): the digest does not see the bytes.
    folder.TeamRules({{"a.json", TeamRulesFileText("a", R"({"movement": "rules/movement_rules.json"})")},
                  {"b.json", "{\r\n  \"solo\": false,\r\n   \"rules\": {\"movement\": \"rules/movement_rules.json\"},\r\n"
                             "\"version\": 1, \"id\": \"copy\", \"name\": \"N\"}\r\n"},
                  {"c.json", TeamRulesFileText("slow", R"({"movement": "rules/slow.json"})", false)}});
    std::string error;
    const auto content = Load(folder, error);
    REQUIRE_MESSAGE(content != nullptr, error);
    REQUIRE(content->rules.teamRules.size() == 3);
    CHECK(content->rules.solo == 0);
    CHECK(Multi(*content, 0).digest == Multi(*ShippedContent(), 0).digest);
    // Another id with the same values: the same rules (the id is compared on its own: MismatchKind::TeamRules).
    CHECK(Multi(*content, 1).digest == Multi(*content, 0).digest);
    CHECK(Multi(*content, 2).tables.movement.gravity == 9.0F);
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
        folder.TeamRules({{"a.json", TeamRulesFileText("a", R"({"movement": "rules/movement_rules.json"})")}});
        refused(folder, "team_rules/a.json: the rule kind 'movement' is also " + folder.root.string() + "/rules/rules.json's (a kind is in one layer only)");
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

TEST_CASE("world: the rules digest follows each rule value: the movement, damage, death, interaction and ground item rules, the weapons and the items") {
    // The common layer read with one rule value changed at a time: each gives another digest.
    const auto& content = *ShippedContent();
    const std::string shippedMovement = R"({"version": 4, "gravity": 18, "hold_jump": true})";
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
                            R"( "ground_items": "rules/ground_items.json", "result": "rules/result_write_back.json")";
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
    for (const char* kind : {"movement", "death", "interaction", "ground_items", "result"}) {
        refused([&](F f) { f.Write("rules/rules.json", LayerText(CommonWithout(kind))); },
                std::string("no layer names ") + kind + " rules");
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

// ---- The result rules (save-loadout declaration 6.5; map-is-map declaration 7: the common rules' until the stage rules
// decide it): whether a game's result is written back into the save.

TEST_CASE("world: result: the shipped common rules write the result back, at both ends") {
    const PW::GameContent& content = *ShippedContent();
    CHECK_MESSAGE(Multi(content, 0).tables.result.writeBack, "[sv-result-shipped] the multiplayer end");
    CHECK_MESSAGE(Solo(content).tables.result.writeBack, "[sv-result-shipped] the single player's end");
}

TEST_CASE("world: result: rules without result rules do not load; a result table read strictly names its file and key") {
    const auto refused = [](const std::string& table, const std::vector<std::string>& expected) {
        RulesFolder folder;
        folder.Write("rules/result.json", table);
        folder.Write("rules/rules.json", LayerText(CommonWithout("result").replace(1, 0, R"("result": "rules/result.json", )")));
        std::string error;
        CHECK_FALSE_MESSAGE(Load(folder, error) != nullptr, "[sv-result-refused] " << table);
        for (const std::string& part : expected) CHECK_MESSAGE(error.find(part) != std::string::npos, "[sv-result-refused] " << error);
    };
    {
        RulesFolder folder;
        folder.Write("rules/rules.json", LayerText(CommonWithout("result")));
        std::string error;
        CHECK_FALSE_MESSAGE(Load(folder, error) != nullptr, "[sv-result-refused] no result rules");
        CHECK_MESSAGE(error.find("no layer names result rules") != std::string::npos, "[sv-result-refused] " << error);
    }
    refused(R"({"version": 2, "write_back": true})", {"rules/result.json", "version"});
    refused(R"({"version": 1})", {"rules/result.json", "write_back"});
    refused(R"({"version": 1, "write_back": "true"})", {"rules/result.json", "write_back"});
    refused(R"({"version": 1, "write_back": true, "end_on_evacuate": true})", {"rules/result.json", "end_on_evacuate"});
    for (const bool writeBack : {true, false}) {
        RulesFolder folder;
        folder.Write("rules/result.json", std::string(R"({"version": 1, "write_back": )") + (writeBack ? "true" : "false") + "}");
        folder.Write("rules/rules.json", LayerText(CommonWithout("result").replace(1, 0, R"("result": "rules/result.json", )")));
        std::string error;
        const auto content = Load(folder, error);
        REQUIRE_MESSAGE(content != nullptr, error);
        CHECK_MESSAGE(Multi(*content, 0).tables.result.writeBack == writeBack, "[sv-result-read] " << writeBack);
        CHECK_MESSAGE(Solo(*content).tables.result.writeBack == writeBack, "[sv-result-read] " << writeBack);
    }
}

TEST_CASE("world: result: write_back is in the rules digest; a Client whose rules write back otherwise than the Match's is a rules mismatch") {
    const auto contentWith = [](const bool writeBack) {
        RulesFolder folder;
        folder.Write("rules/result.json", std::string(R"({"version": 1, "write_back": )") + (writeBack ? "true" : "false") + "}");
        folder.Write("rules/rules.json", LayerText(CommonWithout("result").replace(1, 0, R"("result": "rules/result.json", )")));
        std::string error;
        auto content = Load(folder, error);
        REQUIRE_MESSAGE(content != nullptr, error);
        return content;
    };
    const auto back = contentWith(true);
    const auto kept = contentWith(false);
    CHECK(Multi(*back, 0).digest == Multi(*ShippedContent(), 0).digest);
    CHECK_MESSAGE(Multi(*kept, 0).digest != Multi(*back, 0).digest, "[sv-result-digest]");
    Session session(1, 4, 0, kept);
    session.Frames(90);
    const PW::ContentMismatch& mismatch = *session.Client(0).Resource<PW::ContentMismatch>();
    CHECK_MESSAGE(mismatch.kind == PW::MismatchKind::Rules, "[sv-result-mismatch] " << mismatch.reason);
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
