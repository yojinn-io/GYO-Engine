#pragma once

#include "editor/foundation/Error.hpp"
#include "editor/foundation/Problems.hpp"

#include <chrono>
#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

// The game's own program, asked through files (tools/editor/docs/game-contract.zh-Hant.md, sections 3 and 5). The
// editor links no game: what only the game knows, its program answers.
namespace editor {

// A build directory's content/<product>/bake.json.
struct GameBuild final {
    std::string directory;
    // The product's executables by role, each a whole path.
    std::map<std::string, std::string, std::less<>> programs;
    // Brings the content the game reads up to date with the project's; empty: there is nothing to run.
    std::vector<std::string> command{};
    // The content root of the private animations it carries; nullopt: it has none.
    std::optional<std::string> privateAssets{};

    // The one that answers the editor; none when the build has none.
    [[nodiscard]] std::optional<std::string> Inspect() const;
    // The game itself; as well.
    [[nodiscard]] std::optional<std::string> Main() const;
};

// NotBuilt when the directory has no bake.json of the product; InvalidFormat for one this editor does not read. One
// without programs (written before the game had any to ask) reads, with none.
[[nodiscard]] Result<GameBuild> ReadBuild(const std::string& buildDirectory, const std::string& product);
[[nodiscard]] std::string BakePath(const std::string& buildDirectory, const std::string& product);
// NotBuilt also when the program that answers is not there.
[[nodiscard]] Result<GameBuild> ReadBuildToAsk(const std::string& buildDirectory, const std::string& product);

// The build whose inspect program is newest, of the builds of the repository the project is in: build/target/_build of
// the first folder from the project's up that has it, not looking above the repository's root. A checkout inside
// another one would otherwise be answered by the other's program. main does not tell which is newest: every build
// writes it to one place. NotBuilt when there is none; detail names the builds that could not be read.
[[nodiscard]] Result<GameBuild> FindBuild(const std::string& projectFolder, const std::string& product);

// Waits for a program to end well; what it printed, only the end of it when that is long. NotBuilt when there is no such
// program; ProgramFailed, with that, when it ends in another way.
[[nodiscard]] Result<std::string> RunProgram(std::span<const std::string> command);

struct CheckRequest final {
    struct Replacement final {
        std::string path; // a content path
        std::string file; // read in its place; absolute
    };
    std::string content;
    std::vector<Replacement> replace;
    std::optional<std::string> privateAssets{}; // of the build that is asked
};

struct CheckAnswer final {
    // The replaced paths the game really read.
    std::vector<std::string> checked;
    Problems problems;
    // Not read to its end, because another file is wrong; a scene one by one, by its objects.
    struct Unread final {
        std::string path;
        std::optional<std::uint64_t> object;
        std::string because; // the content path of the file that is wrong
    };
    std::vector<Unread> unread{};
    // The replaced paths no index and no map names, so that the game had no reason to read them.
    std::vector<std::string> unlisted{};
    // What the game reads, and its author will hardly have meant. Apart from the problems: nothing is held back for it.
    Problems warnings{};

    [[nodiscard]] bool Checked(std::string_view path) const;
};

[[nodiscard]] std::string WriteCheckRequest(const CheckRequest& request);
[[nodiscard]] Result<CheckAnswer> ParseCheckAnswer(std::string_view text);

// The text a content file would have.
struct Candidate final {
    std::string path; // a content path
    std::string text;
};

// Asks what the game says with the candidates in their files' places, none of them for what is on the disk, and waits.
// NotBuilt when the build has no inspect program; ProgramFailed, with what it printed, when it ends without an answer.
[[nodiscard]] Result<CheckAnswer> CheckGame(const GameBuild& build, const std::string& content,
                                            const std::vector<Candidate>& candidates, const std::string& workFolder);
// The description the build's program writes, the text as it is. As CheckGame, it waits.
[[nodiscard]] Result<std::string> DescribeGame(const GameBuild& build, const std::string& workFolder);
// Takes away what questions left there that an editor did not live to see the end of: files older than an hour. No
// question goes on for so long, in another editor either.
void CleanWork(const std::string& workFolder, std::chrono::system_clock::time_point now);

// How long the game may take to answer.
inline constexpr std::chrono::seconds kCheckLimit{10};

} // namespace editor
