#pragma once

// The game's content as it is read (world::LoadGameContent), with everything that keeps it from being read: what the level
// editor is answered of a scene it has not saved yet (world/ContentCheck.hpp).

#include "object_fps_pvp/world/PvpWorld.hpp"
#include "object_fps_pvp/world/SceneKinds.hpp"

#include <map>
#include <optional>
#include <string>
#include <vector>

namespace object_fps_pvp::world {

struct ContentProblem final {
    // The file, from the content's root; empty: not known.
    std::string path;
    // What was wrong in it: without its path.
    SceneProblem what;
    // As LoadGameContent says it.
    std::string error;
};

struct ContentRead final {
    // None with a problem.
    std::optional<GameContent> content;
    // In the order they were met. A file the others need stops the reading; the scenes need no other: each of them is read.
    std::vector<ContentProblem> problems;
    // The replaced scenes that were read, whether or not they are right.
    std::vector<std::string> checked;
    // The replaced files that are no arena's scene: then nothing else is read.
    std::vector<std::string> notScenes;
};

// replaced: texts read in place of the scene files at these paths (from the root).
[[nodiscard]] ContentRead ReadGameContent(const std::string& root, const std::vector<SceneKind>& kinds,
                                          const std::map<std::string, std::string>& replaced = {});

} // namespace object_fps_pvp::world
