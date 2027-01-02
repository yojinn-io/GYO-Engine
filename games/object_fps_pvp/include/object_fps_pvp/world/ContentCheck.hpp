#pragma once

// What the level editor asks of files it has not saved yet, and is answered (gyo.check_request and gyo.check_answer,
// version 1: tools/editor/docs/game-contract.zh-Hant.md section 3 and data-contract.zh-Hant.md section 4), as
// gyo_object_fps_pvp-inspect check reads and writes them.

#include "object_fps_pvp/world/ContentRead.hpp"

#include "engine/json/Writer.hpp"

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace object_fps_pvp::world {

struct CheckRequest final {
    // The content's root.
    std::string content;
    // A file read in place of the content's at path (from its root).
    struct Replaced final {
        std::string path;
        std::string file;
        friend bool operator==(const Replaced&, const Replaced&) = default;
    };
    std::vector<Replaced> replace;
    // The content root of the private animations; nullopt: the build that asks has none.
    std::optional<std::string> privateAssets{};
};

// nullopt with error: not this format or version, a member missing or of another type, a path that is not under the
// content's root or is there twice.
[[nodiscard]] std::optional<CheckRequest> ParseCheckRequest(std::string_view text, std::string& error);

[[nodiscard]] std::string CheckAnswerText(const ContentRead& read);
// As every answer to the editor has them, as the member key.
void WriteWords(GYO::Engine::Json::Writer& writer, std::string_view key, const Words& words);
void WriteProblems(GYO::Engine::Json::Writer& writer, std::string_view key, const std::vector<ContentProblem>& problems);

} // namespace object_fps_pvp::world
