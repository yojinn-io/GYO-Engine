#pragma once

// The game's modes (mode-config declaration, section 3): one executable, and the mode's data decides which rule tables
// a match plays with (and, from the gameplay sets, which of the game's Systems run). A mode file names its rule tables
// by kind; the World of a match plays one mode (another mode is another World, as another arena).
//
//   modes/modes.json   version 1: the mode files, plain names next to it, in order; the first is the default
//   modes/<id>.json    version 1: { id, name, rules: { kind: file }, sets: { set: settings }, arenas: [id...] }
//
// The rule kinds the game knows, each a file under the content root: movement (sim/MovementRules.hpp, required),
// damage (sim/DamageRules.hpp; none: a landing never hurts), death (sim/DeathRules.hpp, required: what follows a
// death), result (sim/ResultRules.hpp, required: whether a game's result is written back into the save) and seat
// (sim/SeatRules.hpp, required: how long the Match keeps a seat whose connection ended). The weapons and the items are
// not a mode's: they are the game's content (sim/WeaponRules.hpp,
// sim/ItemDefinition.hpp), the same for every mode, and go into every mode's rules digest. The arena a match plays
// adapts to the rules: it decides none of them (arena-rules-split declaration).

#include "object_fps_pvp/sim/Arena.hpp"
#include "object_fps_pvp/sim/DamageRules.hpp"
#include "object_fps_pvp/sim/DeathRules.hpp"
#include "object_fps_pvp/sim/ItemDefinition.hpp"
#include "object_fps_pvp/sim/MovementRules.hpp"
#include "object_fps_pvp/sim/ResultRules.hpp"
#include "object_fps_pvp/sim/SeatRules.hpp"
#include "object_fps_pvp/sim/WeaponRules.hpp"
#include "object_fps_pvp/world/ContentHash.hpp"
#include "object_fps_pvp/world/GameplaySets.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace object_fps_pvp::world {

// What a mode file says.
struct ModeFile final {
    std::string id;
    // What the lobby and the rooms show.
    std::string name;
    // Rule kind -> file (relative to the content root), in the file's order.
    std::vector<std::pair<std::string, std::string>> rules;
    // The gameplay sets it turns on, each with what the set read of its settings (SetBlocks: by slot).
    SetBlocks sets;
    // The arenas it plays, by id (empty: every installed arena).
    std::vector<std::string> arenas;
};

// Reads modes/modes.json. nullopt with error: not version 1, not a list of plain file names, or empty.
[[nodiscard]] std::optional<std::vector<std::string>> ParseModeList(std::string_view text, std::string& error);

// Reads a mode file; its sets with the table's readers (ReadSetBlocks). nullopt with error: a member missing or of the
// wrong kind, not version 1, an id not of 1 to 64 characters (as an arena's), a rule kind twice or a rule file that is
// not a relative path inside the content root, an arena named twice, or what ReadSetBlocks says. Whether the rule kinds
// and the arenas are known is LoadModes' to say.
[[nodiscard]] std::optional<ModeFile> ParseMode(std::string_view text, const std::vector<GameplaySet>& sets, std::string& error);

// One installed mode, read.
struct ModeContent final {
    std::string id;
    std::string name;
    sim::MovementRules movement;
    sim::DamageRules damage;
    sim::DeathRules death;
    sim::ResultRules result;
    sim::SeatRules seat;
    // The arenas it plays (empty: all).
    std::vector<std::string> arenas;
    // The gameplay sets it turns on (by slot), and what each read of its settings.
    SetsOn on;
    SetBlocks sets;
    // What a Client compares with the Match's (MatchInfo::rulesDigest): the mode (its id, sets and arenas) and the
    // rules a match of it plays with (its rule tables, and the game's weapons and items), as values. The character is compared on
    // its own (GameContent::characterDigest).
    std::uint64_t rulesDigest = 0;

    [[nodiscard]] bool Plays(std::string_view arenaId) const;
};

// Reads the installed modes under root (the game's asset directory): modes/modes.json and the files it lists, and each
// mode's rule tables. nullopt with error naming the file and what was wrong: a file that does not read or parse, two
// modes with one id, a rule kind the game does not know, no movement rules, a set the table does not have (or its
// settings do not read), an arena that is not installed, or no movement, death, result or seat rules. The weapons and the items
// (read before: GameContent) go into each rules digest.
[[nodiscard]] std::optional<std::vector<ModeContent>> LoadModes(const std::string& root, const std::vector<sim::ArenaContent>& arenas,
                                                                const std::vector<sim::WeaponDefinition>& weapons,
                                                                const std::vector<sim::ItemDefinition>& items,
                                                                const std::vector<GameplaySet>& sets, std::string& error);

// The rules digest of a mode (ModeContent::rulesDigest): the parsed values through the Kernel's Hasher, never the
// files' bytes (a line ending, a space or the order of an object's members does not change it).
// The sets are hashed by name (from the table) with the digest of what each read; the weapons (each one's rules) and
// the items (each one's definition) in the tables' order, each table with its count first.
[[nodiscard]] std::uint64_t RulesDigest(const ModeFile& mode, const std::vector<GameplaySet>& sets, const sim::MovementRules& movement,
                                        const sim::DamageRules& damage, const sim::DeathRules& death, const sim::ResultRules& result,
                                        const sim::SeatRules& seat,
                                        const std::vector<sim::WeaponDefinition>& weapons, const std::vector<sim::ItemDefinition>& items);

} // namespace object_fps_pvp::world
