#pragma once

// Playing from a place of a map, as the level editor asks (tools-level-objects declaration 5; the files' format is
// tools/editor/docs/game-contract.zh-Hant.md 4): the program is started with the path of a request, plays the single
// player's game there, and says in the answer where it began.

#include "object_fps_pvp/client/Save.hpp"
#include "object_fps_pvp/sim/Arena.hpp"
#include "object_fps_pvp/world/Expeditions.hpp"

#include "engine/base/Result.hpp"
#include "engine/math/linear/Vec3.hpp"

#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace object_fps_pvp::world {
struct GameContent;
}

namespace object_fps_pvp::client {

struct PlayRequest final {
    // The arena, by its id.
    std::string map;
    // The feet, and the way they face (0: +Z).
    GYO::Engine::Math::Vec3 at{};
    float yaw = 0.0F;
    // The file the answer is written to.
    std::string answer;
    // The seconds left of the round's time limit as it begins (none: all of them).
    std::optional<double> timeLeft{};
};

// Reads a request (gyo.play_request, version 1); a member it does not know is passed over, as the format says. nullopt
// with error: not JSON, another schema or version, a member missing or of the wrong kind, or no time left.
[[nodiscard]] std::optional<PlayRequest> ParsePlayRequest(std::string_view text, std::string& error);

// ... from the file at path (UTF-8); nullopt too when it is not there or not read.
[[nodiscard]] std::optional<PlayRequest> ReadPlayRequest(const std::string& path, std::string& error);

struct PlayAnswer final {
    std::string expedition;
    // Where the player began.
    GYO::Engine::Math::Vec3 at{};
    // There was no room where it was asked to: it began at a spawn point.
    bool moved = false;
};

// The answer's text (gyo.play_answer, version 1).
[[nodiscard]] std::string PlayAnswerText(const PlayAnswer& answer);

// The leg of an expedition, both by index.
struct PlayedLeg final {
    std::size_t expedition = 0;
    std::size_t leg = 0;
    friend bool operator==(const PlayedLeg&, const PlayedLeg&) = default;
};

// The leg a map is played in: of the first expedition that begins with it, else of the first that has it at all, in the
// installed order. nullopt: no expedition plays it (or no arena has the id).
[[nodiscard]] std::optional<PlayedLeg> LegToPlay(std::span<const world::ExpeditionContent> expeditions,
                                                 std::span<const sim::ArenaContent> arenas, std::string_view map);

// The stage that leg is played on for the request: its own; asked for with time left when its own has no time limit, the
// first installed one that has, with all its rules. nullopt: none has.
[[nodiscard]] std::optional<std::size_t> StageToPlay(const world::GameContent& game, std::size_t stage, const std::optional<double>& timeLeft);

// The profile such a game is played with, so what is lost or found in it is never the player's own.
inline constexpr std::string_view kToolPlayProfile = "tool_play";

// The directory of that profile, and why the player's own save was not read (empty: it was, or there is none).
struct ToolProfile final {
    std::string directory;
    std::string problem{};
};

// Makes that profile, beside the player's own (profile) in place, with a save of what the own save carries and nothing
// else, whatever was there. Not the whole: a multiplayer game that save may still be in would be joined again instead
// (EnterGame). No save, or one that does not read: empty hands. The error: the save was not written.
[[nodiscard]] GYO::Engine::Base::Result<ToolProfile, SaveFailure> PrepareToolProfile(const std::string& place, std::string_view profile);

} // namespace object_fps_pvp::client
