#pragma once

#include "editor/foundation/Error.hpp"
#include "editor/foundation/GameProgram.hpp"
#include "editor/foundation/Project.hpp"
#include "editor/foundation/Saving.hpp"
#include "editor/foundation/Words.hpp"

#include <array>
#include <cstddef>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

// What this computer remembers of the editor's use. None of it is a project's, and none of it is undone.
namespace editor {

// <user folder>/settings.json.
struct Settings final {
    static constexpr std::size_t kMostRecent = 10;

    Language language = Language::Japanese;
    // Project folders, the last opened first, each once however it was spelled.
    std::vector<std::string> recent;
    // Whom what is brought in is by, as last written.
    std::string author{};

    void Opened(const std::string& projectFolder);
};

// The defaults when there is no file. A file this editor does not read is an error; the caller may go on with the
// defaults.
[[nodiscard]] Result<Settings> ReadSettings(const std::string& userFolder);
// Copies the file that is there to settings.unread.json beside it, and says where that is.
[[nodiscard]] Result<std::string> SetSettingsAside(const std::string& userFolder);
[[nodiscard]] Result<void> WriteSettings(const std::string& userFolder, const Settings& settings);

// Where a project was looked at last: view.json in its workspace.
struct LastView final {
    std::string map;
    std::array<double, 3> eye{};
    double yaw = 0;
    double pitch = 0;
    // The build folder chosen by hand; none while the newest is taken.
    std::optional<std::string> build;
    // The file that was shown in the data's workspace; none when another workspace was.
    std::optional<std::string> data{};
    // The asset that was shown in theirs, as data.
    std::optional<std::string> asset{};
    // The file a map's ground was last made from, by the map.
    std::map<std::string, std::string> terrains{};
};

// None when there is none, or it is not one: opening a project does not fail for it.
[[nodiscard]] std::optional<LastView> ReadLastView(const Workspace& workspace);
[[nodiscard]] Result<void> WriteLastView(const Workspace& workspace, const LastView& view);

// The build the game is asked through: the one chosen by hand, or the newest when none is. NotBuilt when the chosen one
// is gone, also when there is another: that one would answer for another version of the game.
[[nodiscard]] Result<GameBuild> BuildToAsk(const Project& project, const Workspace& workspace);
// The game is asked through BuildToAsk, looked for at every question.
[[nodiscard]] PendingSave::Ask AskGame(std::shared_ptr<const Project> project, const Workspace& workspace);

} // namespace editor
