#pragma once

// The game's content as it is read (world::LoadGameContent), with everything that keeps it from being read: what the level
// editor is answered of files it has not saved yet (world/ContentCheck.hpp).

#include "object_fps_pvp/world/PvpWorld.hpp"
#include "object_fps_pvp/world/SceneKinds.hpp"

#include <cstdint>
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

// A file, or one object of a scene, that was not read to its end because another does not read. It is not known to be wrong.
struct ContentUnread final {
    std::string path;
    std::optional<std::uint32_t> object;
    // The file that is wrong; not one that was not read to its end itself.
    std::string because;
};

struct ContentRead final {
    // None with a problem.
    std::optional<GameContent> content;
    // In the order they were met. The sounds' and the controls' settings stop nothing. A weapon, an effect or an item
    // stops the reading, as do the maps, the monsters' models, the characters, the monsters' brains and the expeditions; of
    // the loot tables, the merchants, the quests, the monsters' spawns and the scenes each is read, whatever the others are.
    std::vector<ContentProblem> problems;
    std::vector<ContentUnread> unread;
    // What the game plays all the same, but not as its author will have meant it (CheckGameContent, once there is content); and
    // that the clips of a private model were not looked at.
    std::vector<ContentProblem> warnings;
    // Each replaced file is in one of these, or in unread: read to its end, whether or not it is right;
    std::vector<std::string> checked;
    // one that no list and no map names, or of the raw material (world/AssetKinds.hpp), which nothing here reads;
    std::vector<std::string> unlisted;
    // one of no kind this reads.
    std::vector<std::string> unknown;
};

// A text read in place of the file at this path (from the root), which need not be there.
struct ReplacedFile final {
    std::string path;
    std::string text;
};

// Reads the content as LoadGameContent does, and what only a Client reads: the sounds, the controls, the merchants and the quests.
// privateRoot: the content root of the private animations, when root has none in it (a build puts them there). Without it, or
// when it does not read, a model that plays them is read as far as it can be, and a warning says that its clips were not.
[[nodiscard]] ContentRead CheckGameContent(const std::string& root, const std::vector<SceneKind>& kinds, const std::vector<ReplacedFile>& replaced,
                                           const std::optional<std::string>& privateRoot = {});

} // namespace object_fps_pvp::world
