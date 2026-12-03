#pragma once

// The game's modes (mode-config declaration, section 3): one executable, and the mode's data decides which rule tables
// a match plays with. A mode file names its rule tables by kind; the World of a match plays one mode (another mode is
// another World, as another arena). What an arena's scene places is the arena's, not the mode's (map-is-map
// declaration section 3).
//
//   modes/modes.json   version 1: the mode files, plain names next to it, in order; the first is the default
//   modes/<id>.json    version 1: { id, name, rules: { kind: file }, arenas: [id...] }
//
// The rule kinds the game knows, each a file under the content root: movement (sim/MovementRules.hpp, required),
// damage (sim/DamageRules.hpp; none: a landing never hurts), death (sim/DeathRules.hpp, required: what follows a
// death) and interaction (world/Interaction.hpp, required: how far a player reaches). The weapons and the items are
// not a mode's: they are the game's content (sim/WeaponRules.hpp, sim/ItemDefinition.hpp), the same for every mode,
// and go into every mode's rules digest. The arena a match plays adapts to the rules: it decides none of them
// (arena-rules-split declaration).

#include "object_fps_pvp/sim/Arena.hpp"
#include "object_fps_pvp/sim/DamageRules.hpp"
#include "object_fps_pvp/sim/DeathRules.hpp"
#include "object_fps_pvp/sim/ItemDefinition.hpp"
#include "object_fps_pvp/sim/MovementRules.hpp"
#include "object_fps_pvp/sim/WeaponRules.hpp"
#include "object_fps_pvp/world/ContentHash.hpp"
#include "object_fps_pvp/world/Interaction.hpp"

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
    // The arenas it plays, by id (empty: every installed arena).
    std::vector<std::string> arenas;
};

// Reads modes/modes.json. nullopt with error: not version 1, not a list of plain file names, or empty.
[[nodiscard]] std::optional<std::vector<std::string>> ParseModeList(std::string_view text, std::string& error);

// Reads a mode file. nullopt with error: a member missing or of the wrong kind, not version 1, an id not of 1 to 64
// characters (as an arena's), a rule kind twice or a rule file that is not a relative path inside the content root, or
// an arena named twice. Whether the rule kinds and the arenas are known is LoadModes' to say.
[[nodiscard]] std::optional<ModeFile> ParseMode(std::string_view text, std::string& error);

// One installed mode, read.
struct ModeContent final {
    std::string id;
    std::string name;
    sim::MovementRules movement;
    sim::DamageRules damage;
    sim::DeathRules death;
    InteractionRules interaction;
    // The arenas it plays (empty: all).
    std::vector<std::string> arenas;
    // What a Client compares with the Match's (MatchInfo::rulesDigest): the mode (its id and arenas) and the
    // rules a match of it plays with (its rule tables, and the game's weapons and items), as values. The character is compared on
    // its own (GameContent::characterDigest).
    std::uint64_t rulesDigest = 0;

    [[nodiscard]] bool Plays(std::string_view arenaId) const;
};

// The mode this World plays (WorldOptions::mode): put before the first frame, never written after. Not decision data,
// and not GameRules (LoadArena writes that while the World generates). A Client compares it with the Match's
// (FollowMatchContent).
struct ActiveMode final {
    std::string id;
    std::uint64_t rulesDigest = 0;
};
void HashValue(K::Hasher&, const ActiveMode&);

// Reads the installed modes under root (the game's asset directory): modes/modes.json and the files it lists, and each
// mode's rule tables. nullopt with error naming the file and what was wrong: a file that does not read or parse, two
// modes with one id, a rule kind the game does not know, an arena that is not installed, or no movement, death or
// interaction rules. The weapons and the items (read before: GameContent) go into each rules digest.
[[nodiscard]] std::optional<std::vector<ModeContent>> LoadModes(const std::string& root, const std::vector<sim::ArenaContent>& arenas,
                                                                const std::vector<sim::WeaponDefinition>& weapons,
                                                                const std::vector<sim::ItemDefinition>& items, std::string& error);

// The rules digest of a mode (ModeContent::rulesDigest): the parsed values through the Kernel's Hasher, never the
// files' bytes (a line ending, a space or the order of an object's members does not change it).
// The weapons (each one's rules) and the items (each one's definition) in the tables' order, each table with its count
// first.
[[nodiscard]] std::uint64_t RulesDigest(const ModeFile& mode, const sim::MovementRules& movement, const sim::DamageRules& damage,
                                        const sim::DeathRules& death, const InteractionRules& interaction,
                                        const std::vector<sim::WeaponDefinition>& weapons, const std::vector<sim::ItemDefinition>& items);

} // namespace object_fps_pvp::world
