#pragma once

// The game's rules, in three layers (map-is-map declaration section 2): one executable, and the data decides which rule
// tables a match plays with. What an arena's scene places is the arena's, not the rules' (section 3).
//
//   rules/rules.json   version 1: { rules: { kind: file } }   the common rules: the same wherever a match is played
//   plays/solo.json    version 1: { rules: { kind: file } }   the solo end's (a Local World: the single player)
//   plays/multi.json   version 1: { rules: { kind: file } }   the multiplayer end's (the Match and its Clients)
//   teams/teams.json   version 1: the team rule files, plain names next to it, in order; the first is the lobby's
//                      default
//   teams/<id>.json    version 1: { id, name, solo, rules: { kind: file } }   what a room chooses (how the players
//                      stand to each other); solo: the single player's (exactly one is)
//
// A match plays the common rules, its end's (which end a World is: not chosen) and its team's. A rule kind is in one
// layer only: two layers naming one kind is content that does not load (nothing overrides anything: which layer owns
// a kind is seen at a glance). The kinds the game knows (RuleKinds in Rules.cpp), each a file under the content root:
// movement (sim/MovementRules.hpp, required), damage (sim/DamageRules.hpp; none: a landing never hurts), death
// (sim/DeathRules.hpp, required), interaction and ground_items (sim/ReachRules.hpp, required). The weapons and the
// items are the game's content (sim/WeaponRules.hpp, sim/ItemDefinition.hpp), the same in every match, and go into
// every rules digest. The arena a match plays adapts to the rules: it decides none of them (arena-rules-split
// declaration).

#include "object_fps_pvp/sim/DamageRules.hpp"
#include "object_fps_pvp/sim/DeathRules.hpp"
#include "object_fps_pvp/sim/ItemDefinition.hpp"
#include "object_fps_pvp/sim/MovementRules.hpp"
#include "object_fps_pvp/sim/ReachRules.hpp"
#include "object_fps_pvp/sim/WeaponRules.hpp"
#include "object_fps_pvp/world/ContentHash.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace object_fps_pvp::world {

// A layer's rule tables: rule kind -> file (relative to the content root), in the file's order.
using RuleFiles = std::vector<std::pair<std::string, std::string>>;

// Reads a layer file of the common rules or an end (rules/rules.json, plays/*.json). nullopt with error: not version 1,
// a member missing, of the wrong kind or another member, a rule kind twice, or a rule file that is not a relative path
// inside the content root. Whether the kinds are known is LoadTeams' to say.
[[nodiscard]] std::optional<RuleFiles> ParseRuleLayer(std::string_view text, std::string& error);

// What a team rule file says.
struct TeamFile final {
    std::string id;
    // What the lobby and the rooms show.
    std::string name;
    // The single player's team rule.
    bool solo = false;
    RuleFiles rules;
};

// Reads teams/teams.json. nullopt with error: not version 1, not a list of plain file names, or empty.
[[nodiscard]] std::optional<std::vector<std::string>> ParseTeamList(std::string_view text, std::string& error);

// Reads a team rule file. nullopt with error: as ParseRuleLayer, or an id not of 1 to 64 characters (as an arena's).
[[nodiscard]] std::optional<TeamFile> ParseTeam(std::string_view text, std::string& error);

// The rule tables a match plays with: one of each kind, from the layer that names it.
struct RoundRules final {
    sim::MovementRules movement;
    sim::DamageRules damage;
    sim::DeathRules death;
    sim::InteractionRules interaction;
    sim::GroundItemRules groundItems;
    // What a Client compares with the Match's (MatchInfo::rulesDigest): RulesDigest. The character is compared on its
    // own (GameContent::characterDigest).
    std::uint64_t rulesDigest = 0;
};

// Which end's rules a World plays: the solo end (a Local World) or the multiplayer end (the Match, a Client).
enum class PlayEnd : std::uint8_t { Solo, Multi };

// One installed team rule, its rules with each end it is played with.
struct TeamContent final {
    std::string id;
    std::string name;
    RoundRules multi;
    // The single player's team rule (solo: true) alone has the solo end's.
    std::optional<RoundRules> solo;
};

// The team rule this World plays (WorldOptions::team) and the digest of its rules: put before the first frame, never
// written after. Not decision data, and not GameRules (LoadArena writes that while the World generates). A Client
// compares it with the Match's (FollowMatchContent).
struct ActiveRules final {
    std::string teamId;
    std::uint64_t rulesDigest = 0;
};
void HashValue(GYO::Kernel::Hasher&, const ActiveRules&);

// Reads the installed rules under root (the game's asset directory): the common rules, both ends, teams/teams.json and
// the team rule files it lists, each team composed with each end it is played with. nullopt with error naming the file
// and what was wrong: a file that does not read or parse, a rule kind the game does not know, one kind in two layers
// (naming both), no layer naming a required kind, two team rules of one id, or not exactly one solo team rule. The
// weapons and the items (read before: GameContent) go into each rules digest.
[[nodiscard]] std::optional<std::vector<TeamContent>> LoadTeams(const std::string& root, const std::vector<sim::WeaponDefinition>& weapons,
                                                                const std::vector<sim::ItemDefinition>& items, std::string& error);

// The rules digest (RoundRules::rulesDigest): each kind's parsed values through the Kernel's Hasher, never the files'
// bytes (a line ending, a space or the order of an object's members does not change it), in RuleKinds' order; then the
// weapons (each one's rules) and the items (each one's definition) in the tables' order, each table with its count
// first. Which layer named a kind does not change it.
[[nodiscard]] std::uint64_t RulesDigest(const RoundRules& rules, const std::vector<sim::WeaponDefinition>& weapons,
                                        const std::vector<sim::ItemDefinition>& items);

} // namespace object_fps_pvp::world
