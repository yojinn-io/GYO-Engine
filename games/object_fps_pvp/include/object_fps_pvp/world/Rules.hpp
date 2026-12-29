#pragma once

// The game's rules, in four layers (map-is-map declaration section 2, and its stage rules, section 4): one executable,
// and the data decides which rule tables a match plays with. What an arena's scene places is the arena's, not the
// rules' (section 3).
//
//   rules/rules.json             version 1: { rules: { kind: file } }   the common rules: the same wherever a match
//                                is played
//   plays/solo.json              version 1: { rules: { kind: file } }   the solo end's (a Local World: the single player)
//   plays/multi.json             version 1: { rules: { kind: file } }   the multiplayer end's (the Match and its Clients)
//   team_rules/team_rules.json   version 1: the team rule files, plain names next to it, in order; the first is the
//                                lobby's default
//   team_rules/<id>.json         version 1: { id, name, solo, rules: { kind: file } }   what a room chooses (how the
//                                players stand to each other); solo: the single player's (exactly one is)
//   stages/stages.json           version 1: the stage files, plain names next to it, in order; the first is the one a
//                                game plays when it is told no other
//   stages/<id>.json             version 1: { id, rules: { kind: file } }   what changes from one place to another (a
//                                training ground, a field): an expedition's leg names its stage (world/Expeditions.hpp)
//
// A match plays the common rules, its end's (which end a World is: not chosen), its team rule's and its leg's stage's.
// A rule kind is in
// one layer only: two layers naming one kind is content that does not load (nothing overrides anything: which layer
// owns a kind is seen at a glance). Each layer is read on its own and the layers are composed when a World is built
// (ComposeRules). The kinds the game knows (RuleKinds in Rules.cpp), each a file under the content root, and the ends
// that require them: movement (sim/MovementRules.hpp, both: the world's gravity and hold_jump; a character's speeds
// and jump are its own, character.json's movement), damage (sim/DamageRules.hpp, neither; none: a landing
// never hurts), death (sim/DeathRules.hpp, both), interaction and ground_items (sim/ReachRules.hpp, both), entry
// (sim/EntryRules.hpp, both: whether a game takes the player's carried items from the save, and so writes back what the
// player has when it ends), seat (sim/SeatRules.hpp, the multiplayer end: how long the Match keeps a seat whose
// connection ended), harm (sim/HarmRules.hpp, neither; none: the players are hurt), teammates
// (sim/TeammateRules.hpp, neither; none: a player's shot hurts another) and departure (sim/DepartureRules.hpp,
// neither; none: the players set off together) and search (sim/SearchRules.hpp, both: how a player searches a holder that
// is no player) and time_limit (sim/TimeLimitRules.hpp, neither; none: a leg has no limit) and
// after_extract (sim/AfterExtractRules.hpp, neither; none: a player whose round is over leaves the match) and
// player_actions (sim/PlayerActionRules.hpp, neither; none: the players drop and take items and fire) and record
// (sim/RecordRules.hpp, neither; none: a game that takes the carried items is in the player's record) and
// lag_compensation (sim/LagCompensationRules.hpp, neither; none: a shot is judged where the bodies are now). The weapons
// and the items are the game's content (sim/WeaponRules.hpp, sim/ItemDefinition.hpp), the same in every match, and go
// into every rules digest. The arena a match plays adapts to the rules: it decides none of them (arena-rules-split
// declaration).

#include "object_fps_pvp/sim/AfterExtractRules.hpp"
#include "object_fps_pvp/sim/DamageRules.hpp"
#include "object_fps_pvp/sim/DeathRules.hpp"
#include "object_fps_pvp/sim/DepartureRules.hpp"
#include "object_fps_pvp/sim/EntryRules.hpp"
#include "object_fps_pvp/sim/HarmRules.hpp"
#include "object_fps_pvp/sim/ItemDefinition.hpp"
#include "object_fps_pvp/sim/LagCompensationRules.hpp"
#include "object_fps_pvp/sim/MovementRules.hpp"
#include "object_fps_pvp/sim/PlayerActionRules.hpp"
#include "object_fps_pvp/sim/ReachRules.hpp"
#include "object_fps_pvp/sim/RecordRules.hpp"
#include "object_fps_pvp/sim/SearchRules.hpp"
#include "object_fps_pvp/sim/SeatRules.hpp"
#include "object_fps_pvp/sim/TeammateRules.hpp"
#include "object_fps_pvp/sim/TimeLimitRules.hpp"
#include "object_fps_pvp/sim/WeaponRules.hpp"
#include "object_fps_pvp/world/ContentHash.hpp"
#include "object_fps_pvp/world/LootTables.hpp"

#include <array>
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
// inside the content root. Whether the kinds are known is LoadRules' to say.
[[nodiscard]] std::optional<RuleFiles> ParseRuleLayer(std::string_view text, std::string& error);

// What a team rule file says.
struct TeamRulesFile final {
    std::string id;
    // What the lobby and the rooms show.
    std::string name;
    // The single player's team rule.
    bool solo = false;
    RuleFiles rules;
};

// Reads team_rules/team_rules.json. nullopt with error: not version 1, not a list of plain file names, or empty.
[[nodiscard]] std::optional<std::vector<std::string>> ParseTeamRulesList(std::string_view text, std::string& error);

// Reads a team rule file. nullopt with error: as ParseRuleLayer, or an id not of 1 to 64 characters (as an arena's).
[[nodiscard]] std::optional<TeamRulesFile> ParseTeamRules(std::string_view text, std::string& error);

// What a stage file says.
struct StageFile final {
    std::string id;
    RuleFiles rules;
};

// Reads stages/stages.json. nullopt with error: not version 1, not a list of plain file names, or empty.
[[nodiscard]] std::optional<std::vector<std::string>> ParseStageList(std::string_view text, std::string& error);

// Reads a stage file. nullopt with error: as ParseRuleLayer, or an id not of 1 to 64 characters (as an arena's).
[[nodiscard]] std::optional<StageFile> ParseStage(std::string_view text, std::string& error);

// The rule tables a match plays with: one of each kind (RuleKinds in Rules.cpp). A new kind is a member here and a row
// in that table, nothing else.
struct RuleTables final {
    sim::MovementRules movement;
    sim::DamageRules damage;
    sim::DeathRules death;
    sim::InteractionRules interaction;
    sim::GroundItemRules groundItems;
    sim::EntryRules entry;
    sim::SeatRules seat;
    sim::HarmRules harm;
    sim::PlayerActionRules playerActions;
    sim::RecordRules record;
    sim::TeammateRules teammates;
    sim::DepartureRules departure;
    sim::SearchRules search;
    sim::TimeLimitRules timeLimit;
    sim::AfterExtractRules afterExtract;
    sim::LagCompensationRules lagCompensation;
};

// Whether a game played with these rules is in the player's record (sim/RecordRules.hpp).
[[nodiscard]] inline bool CountsInRecord(const RuleTables& tables) noexcept { return tables.entry.Takes() && tables.record.counted.value_or(true); }

// Which end's rules a World plays: the solo end (a Local World) or the multiplayer end (the Match, a Client).
enum class PlayEnd : std::uint8_t { Solo, Multi };

// A layer as read: the file that says it (for the errors), the kinds it names and their tables. Each rule file is read
// once, here; the layers are composed when a World is built (ComposeRules).
struct RuleLayer final {
    std::string path;
    // Bit i: RuleKinds' i-th kind.
    std::uint32_t kinds = 0;
    // The kinds it names, read; the others as constructed (never played: another layer names them).
    RuleTables tables;
};

// One installed team rule: what the lobby and the rooms show, and its layer.
struct TeamRulesContent final {
    std::string id;
    std::string name;
    RuleLayer layer;
};

// One installed stage: its id and its layer.
struct StageContent final {
    std::string id;
    RuleLayer layer;
};

// The installed rules, each layer read on its own (map-is-map declaration 1.3: the composition is worked out apart).
struct InstalledRules final {
    RuleLayer common;
    // By PlayEnd.
    std::array<RuleLayer, 2> ends;
    // In team_rules/team_rules.json's order.
    std::vector<TeamRulesContent> teamRules;
    // The single player's team rule (an index into teamRules): the one whose file says solo, the only one the solo end is
    // played with.
    std::size_t solo = 0;
    // In stages/stages.json's order.
    std::vector<StageContent> stages;
};

// The team rule and the stage this World plays (WorldOptions::teamRules, stage) and the digest of its rules: put before
// the first frame, never written after. Not decision data, and not GameRules (LoadArena writes that while the World
// generates). A Client compares it with the Match's (FollowMatchContent).
struct ActiveRules final {
    static constexpr bool kInSummary = false;
    std::string teamRulesId;
    std::string stageId;
    std::uint64_t rulesDigest = 0;
};

// Reads the installed rules under root (the game's asset directory): the common rules, both ends,
// team_rules/team_rules.json and the team rule files it lists, stages/stages.json and the stage files it lists. Every
// composition a World can play (each team rule with the multiplayer end, the solo team rule with the solo end, each
// with every stage) is checked here, so that ComposeRules cannot fail. nullopt with error naming the file and what was
// wrong: a file that does not read or parse, a rule kind the game does not know, one kind in two layers of a
// composition (naming both), a composition without a kind its end requires, one whose players wear the save's items and
// may drop and take items (naming the stage), two team rules or two stages of one id, or not exactly one solo team rule.
[[nodiscard]] std::optional<InstalledRules> LoadRules(const std::string& root, std::string& error);

// The rule tables of the common rules, the end's, the team rule's (an index into rules.teamRules) and the stage's (an
// index into rules.stages): each kind from the one layer that names it. At the solo end, the team rule is the solo one
// (rules.solo); another is the program's error.
[[nodiscard]] RuleTables ComposeRules(const InstalledRules& rules, PlayEnd end, std::size_t teamRules, std::size_t stage);

// The rules digest (MatchInfo::rulesDigest): each kind's values through the Kernel's Hasher, never the files' bytes (a
// line ending, a space or the order of an object's members does not change it), in RuleKinds' order; then the weapons
// (each one's rules), the items (each one's ItemDigest), the loot tables and the effects in the tables' order, each table with its
// count first (an Item names its definition by its index in the table: another order is other rules).
// Which layer named a kind does not change it.
[[nodiscard]] std::uint64_t RulesDigest(const RuleTables& tables, const std::vector<sim::WeaponDefinition>& weapons,
                                        const std::vector<sim::ItemDefinition>& items, const std::vector<LootTable>& loot,
                                        const std::vector<sim::EffectDefinition>& effects);

} // namespace object_fps_pvp::world
