#pragma once

#include <optional>
#include <string>
#include <string_view>

namespace object_fps_pvp::sim {

// Whether a game on a stage goes into the player's record, its games and deaths (a stage's "record" rules, optional;
// pvp-stage-item-rules declaration 8.2). Only a game that takes the carried items can (sim/EntryRules.hpp), and left out
// it does; what is taken out is written either way. A stage that takes nothing may not say true (world::LoadRules), so
// what the file says is kept apart from its silence.
//
//   { "version": 1, "counted": false }
struct RecordRules final {
    std::optional<bool> counted;
    friend bool operator==(const RecordRules&, const RecordRules&) = default;
};

// Reads the record rules. nullopt with error naming the key: not version 1, counted missing or not true or false, or a
// member the rules do not have.
[[nodiscard]] std::optional<RecordRules> ParseRecordRules(std::string_view text, std::string& error);

} // namespace object_fps_pvp::sim
