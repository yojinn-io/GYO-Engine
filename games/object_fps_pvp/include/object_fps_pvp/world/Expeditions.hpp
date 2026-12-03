#pragma once

// The game's expeditions (safehouse research #414, section 6.4.4): what a room chooses as its "map" is an expedition, a
// short chain of legs in order, each an arena played with a mode. The chain is the game's data; the Engine only gives
// the replacing of a World. A leg's mode is a mode's id, or "room": the mode the room chose.
//
//   expeditions/expeditions.json   version 1: the expedition files, plain names next to it, in order; the first is the
//                                  default
//   expeditions/<id>.json          version 1: { id, name, legs: [{ arena, mode }...], after_last: "first" | "leave" }
//
// after_last says what follows the last leg: "first", the first leg again (safehouse -> map -> safehouse, and out once
// more); "leave", the players leave (to the lobby, or the single player's room).

#include "object_fps_pvp/sim/Arena.hpp"
#include "object_fps_pvp/world/Modes.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace object_fps_pvp::world {

// A leg's mode that is the room's.
inline constexpr std::string_view kRoomMode = "room";

enum class AfterLast : std::uint8_t { First, Leave };

// What an expedition file says.
struct ExpeditionFile final {
    struct Leg final {
        std::string arena;
        std::string mode;  // a mode's id, or kRoomMode
    };
    std::string id;
    // What the lobby and the rooms show.
    std::string name;
    std::vector<Leg> legs;
    AfterLast afterLast = AfterLast::Leave;
};

// Reads expeditions/expeditions.json. nullopt with error: not version 1, not a list of plain file names, or empty.
[[nodiscard]] std::optional<std::vector<std::string>> ParseExpeditionList(std::string_view text, std::string& error);

// Reads an expedition file. nullopt with error: a member missing or of the wrong kind, not version 1, an id not of 1 to
// 64 characters (as an arena's), no legs, a leg's arena or mode empty, or an after_last it does not know. Whether the
// arenas and the modes are installed is ResolveExpedition's to say.
[[nodiscard]] std::optional<ExpeditionFile> ParseExpedition(std::string_view text, std::string& error);

// One installed expedition, its legs by index into the installed arenas and modes.
struct ExpeditionContent final {
    struct Leg final {
        std::size_t arena = 0;
        std::optional<std::size_t> mode;  // none: the room's
    };
    std::string id;
    std::string name;
    std::vector<Leg> legs;
    AfterLast afterLast = AfterLast::Leave;
};

// An expedition file against the installed arenas and modes. nullopt with error: a leg's arena not installed, its
// mode neither installed nor kRoomMode, or an installed mode that does not play the leg's arena (ModeContent::Plays).
[[nodiscard]] std::optional<ExpeditionContent> ResolveExpedition(const ExpeditionFile& file, const std::vector<sim::ArenaContent>& arenas,
                                                                 const std::vector<ModeContent>& modes, std::string& error);

// Reads the installed expeditions under root (the game's asset directory): expeditions/expeditions.json and the files
// it lists, each resolved (ResolveExpedition). nullopt with error naming the file and what was wrong: a file that does
// not read, parse or resolve, or two expeditions of one id.
[[nodiscard]] std::optional<std::vector<ExpeditionContent>> LoadExpeditions(const std::string& root, const std::vector<sim::ArenaContent>& arenas,
                                                                            const std::vector<ModeContent>& modes, std::string& error);

} // namespace object_fps_pvp::world
