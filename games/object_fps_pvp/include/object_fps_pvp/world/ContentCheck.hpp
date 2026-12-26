#pragma once

// What the level editor asks of a scene it has not saved yet, and is answered (gyo.check_request and gyo.check_answer,
// version 1: tools/editor/docs/game-contract.zh-Hant.md section 3), as gyo_object_fps_pvp-inspect check reads and writes
// them.

#include "object_fps_pvp/world/ContentRead.hpp"

#include <map>
#include <optional>
#include <string>
#include <string_view>

namespace object_fps_pvp::world {

struct CheckRequest final {
    // The content's root.
    std::string content;
    // The files read in place of others: the content's path of each, and the file with its text.
    std::map<std::string, std::string> replace;
};

// nullopt with error: not this format or version, a member missing or of another type, a path that is not under the
// content's root or is there twice.
[[nodiscard]] std::optional<CheckRequest> ParseCheckRequest(std::string_view text, std::string& error);

[[nodiscard]] std::string CheckAnswerText(const ContentRead& read);

} // namespace object_fps_pvp::world
