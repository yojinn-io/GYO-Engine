#pragma once

#include "editor/foundation/Error.hpp"
#include "editor/foundation/Problems.hpp"

#include <chrono>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

// The game's own program, asked through files (tools/editor/docs/game-contract.zh-Hant.md, sections 3 and 5). The
// editor links no game: what only the game knows, its program answers.
namespace editor {

// A build directory's content/<product>/bake.json.
struct GameBuild final {
    std::string directory;
    // Brings the built content up to date.
    std::vector<std::string> command;
    // The product's executables by role.
    std::map<std::string, std::string, std::less<>> programs;
};

// NotBuilt when the directory has no bake.json of the product; InvalidFormat for one this editor does not read. One
// without programs (written before the game had any to ask) reads, with none.
[[nodiscard]] Result<GameBuild> ReadBuild(const std::string& buildDirectory, const std::string& product);

// The build whose inspect program is newest, of the builds of the repository the project is in (the first folder from
// the project's up that has build/target/_build). main does not tell: every build writes it to one place.
// NotBuilt when there is none.
[[nodiscard]] Result<GameBuild> FindBuild(const std::string& projectFolder, const std::string& product);

struct CheckRequest final {
    struct Replacement final {
        std::string path; // a content path
        std::string file; // read in its place; absolute
    };
    std::string content;
    std::vector<Replacement> replace;
};

struct CheckAnswer final {
    // The replaced paths the game really read.
    std::vector<std::string> checked;
    Problems problems;

    [[nodiscard]] bool Checked(std::string_view path) const;
};

[[nodiscard]] std::string WriteCheckRequest(const CheckRequest& request);
[[nodiscard]] Result<CheckAnswer> ParseCheckAnswer(std::string_view text);

// Asks and waits. NotBuilt when the build has no inspect program; ProgramFailed, with what it printed, when it ends
// without an answer.
[[nodiscard]] Result<CheckAnswer> CheckGame(const GameBuild& build, const CheckRequest& request, const std::string& workFolder);

// A check on a thread of its own. The program cannot be stopped, so nothing waits for it: past the limit the answer is
// TimedOut and a later one is dropped, and destroying this leaves the program to end by itself.
class BackgroundCheck final {
public:
    using Clock = std::chrono::steady_clock;
    static constexpr std::chrono::seconds kLimit{10};

    BackgroundCheck(std::function<Result<CheckAnswer>()> check, Clock::time_point now);

    // None while it runs; the answer once.
    [[nodiscard]] std::optional<Result<CheckAnswer>> Poll(Clock::time_point now);

private:
    struct Shared;
    std::shared_ptr<Shared> shared_;
    Clock::time_point started_;
};

} // namespace editor
