#pragma once

// The game's expeditions (safehouse research #414, section 6.4.4): what a room chooses as its "map" is an expedition, a
// short chain of legs in order, each an arena and a stage. The chain is the game's data; the Engine only gives the
// replacing of a World. Every leg is played with the room's team rules and its own stage's rules: what changes from one
// place to another (world/Rules.hpp; map-is-map declaration section 4).
//
//   expeditions/expeditions.json   version 1: the expedition files, plain names next to it, in order; the first is the
//                                  default
//   expeditions/<id>.json          version 3: { id, name, legs: [{ arena, stage }...], after_last: "first" | "leave" }
//                                  (version 2: a leg was an arena alone; version 1: a leg had a mode)
//
// after_last says what follows the last leg: "first", the first leg again (safehouse -> map -> safehouse, and out once
// more); "leave", the players leave (to the lobby, or the single player's room).

#include "object_fps_pvp/sim/Arena.hpp"
#include "object_fps_pvp/world/Rules.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace object_fps_pvp::world {

enum class AfterLast : std::uint8_t { First, Leave };

// What an expedition file says.
struct ExpeditionFile final {
    struct Leg final {
        std::string arena;
        std::string stage;
    };
    std::string id;
    // What the lobby and the rooms show.
    std::string name;
    std::vector<Leg> legs;
    AfterLast afterLast = AfterLast::Leave;
};

// Reads expeditions/expeditions.json. nullopt with error: not version 1, not a list of plain file names, or empty.
[[nodiscard]] std::optional<std::vector<std::string>> ParseExpeditionList(std::string_view text, std::string& error);

// Reads an expedition file. nullopt with error: a member missing or of the wrong kind, not version 3, an id not of 1 to
// 64 characters (as an arena's), another member (of the file or a leg), no legs, a leg's arena or stage empty, or an
// after_last it does not know. Whether the arenas and the stages are installed is ResolveExpedition's to say.
[[nodiscard]] std::optional<ExpeditionFile> ParseExpedition(std::string_view text, std::string& error);

// One installed expedition, its legs by index into the installed arenas and stages (InstalledRules::stages).
struct ExpeditionContent final {
    struct Leg final {
        std::size_t arena = 0;
        std::size_t stage = 0;
    };
    std::string id;
    std::string name;
    std::vector<Leg> legs;
    AfterLast afterLast = AfterLast::Leave;
};

// An expedition file against the installed arenas and stages. nullopt with error: a leg's arena or stage not installed.
[[nodiscard]] std::optional<ExpeditionContent> ResolveExpedition(const ExpeditionFile& file, const std::vector<sim::ArenaContent>& arenas,
                                                                 const std::vector<StageContent>& stages, std::string& error);

// The leg after leg `at` of the expedition (safehouse-phase2 declaration E2-a): the next one in order; after the last,
// the first again when after_last is First, none when it is Leave.
[[nodiscard]] std::optional<std::size_t> LegAfter(const ExpeditionContent& expedition, std::size_t at);

// Where a Match is in its expedition (E2-J1), kept by its program across the World's replacements (as Seats are): the
// expedition (an index into GameContent::expeditions), the leg it plays, and the users that leg's start waits for (the
// first leg: the room's members; a later one: those connected when the leg before it ended, E2-J4). The Match World's
// description reads it each time the World is built (WorldOptions::expedition).
struct ExpeditionProgress final {
    std::size_t expedition = 0;
    std::size_t leg = 0;
    std::vector<std::uint64_t> expectUsers;
};

// Reads the installed expeditions under root (the game's asset directory): expeditions/expeditions.json and the files
// it lists, each resolved (ResolveExpedition). nullopt with error naming the file and what was wrong: a file that does
// not read, parse or resolve, or two expeditions of one id.
[[nodiscard]] std::optional<std::vector<ExpeditionContent>> LoadExpeditions(const std::string& root, const std::vector<sim::ArenaContent>& arenas,
                                                                            const std::vector<StageContent>& stages, std::string& error);

} // namespace object_fps_pvp::world
