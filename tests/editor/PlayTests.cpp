// Playing the game from the editor: the contract's question and answer, and a game from its beginning to its end
// (InspectProbe.cpp stands for it).
#include "editor/foundation/Play.hpp"

#include "TestSupport.hpp"

#include <atomic>
#include <functional>
#include <memory>
#include <thread>

using namespace editor;
using namespace editor_tests;
namespace fs = std::filesystem;

namespace {

const PlayRequest kFrom{"town", {1, 2, 3}, 0.5};

GameBuild BuildIn(const fs::path& given) {
    GameBuild build;
    build.programs["main"] = GYO_EDITOR_INSPECT_PROBE;
    build.command = {GYO_EDITOR_INSPECT_PROBE, "update", Utf8(given)};
    return build;
}

std::unique_ptr<Play> Start(const fs::path& given, Play::Build build) {
    return std::make_unique<Play>(std::move(build), kFrom, Utf8(given / "work"));
}
std::unique_ptr<Play> Start(const fs::path& given) {
    return Start(given, [build = BuildIn(given)] { return Result<GameBuild>(build); });
}

// All that is heard until something is so.
struct Heard final {
    int notUpdated = 0;
    int begun = 0;
    bool moved = false;
    std::vector<Error> failed;
};
void HearUntil(Play& play, Heard& heard, const std::function<bool()>& isSo) {
    const auto end = Play::Clock::now() + std::chrono::seconds(20);
    while (!isSo()) {
        REQUIRE(Play::Clock::now() < end);
        const Play::News news = play.Hear(Play::Clock::now());
        heard.notUpdated += news.notUpdated.has_value();
        heard.begun += news.begun.has_value();
        heard.moved |= news.begun && news.begun->moved;
        if (news.failed) heard.failed.push_back(*news.failed);
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
}
Heard HearAll(Play& play) {
    Heard heard;
    HearUntil(play, heard, [&] { return play.IsOver(); });
    return heard;
}

void Answers(const fs::path& given, const std::string& file) { WriteFile(given / "given_play_answer.json", ReadFile(kContract / file)); }

} // namespace

TEST_CASE("the question to play is the contract's, and its answer read") {
    CHECK(WritePlayRequest({"kiriyu_extraction_250m", {128.5, 11.5, 204.0}, 1.57}, "/work/play_answer.json") == ReadFile(kContract / "play_request.json"));
    CHECK(WritePlayRequest({"kiriyu_extraction_250m", {128.5, 11.5, 204.0}, 1.57, 20.0}, "/work/play_answer.json") == ReadFile(kContract / "play_request_time_left.json"));
    CHECK_FALSE(Need(ParsePlayAnswer(ReadFile(kContract / "play_answer.json"))).moved);
    CHECK(Need(ParsePlayAnswer(ReadFile(kContract / "play_answer_moved.json"))).moved);
    CHECK_FALSE(ParsePlayAnswer(R"({"schema": "gyo.play_answer", "version": 1})").has_value());
    CHECK_FALSE(ParsePlayAnswer("").has_value());
}

TEST_CASE("a game is played with its content brought up to date, and says when it has begun while it is open") {
    const auto given = WorkFolder("play-open");
    Answers(given, "play_answer_moved.json");
    WriteFile(given / "given_play_wait", "");
    const auto play = Start(given);
    Heard heard;
    HearUntil(*play, heard, [&] { return play->HasBegun(); });
    CHECK(heard.begun == 1);
    CHECK(heard.moved);
    CHECK_FALSE(play->IsOver());
    CHECK(ReadFile(given / "updated") == ".");
    fs::remove(given / "given_play_wait");
    HearUntil(*play, heard, [&] { return play->IsOver(); });
    CHECK(heard.begun == 1); // once
    CHECK(heard.failed.empty());
    CHECK(heard.notUpdated == 0);
    CHECK(play->HasBegun());
}

TEST_CASE("a game that is over before anybody looked had begun; its files go") {
    const auto given = WorkFolder("play-short");
    Answers(given, "play_answer.json");
    auto play = Start(given);
    const Heard heard = HearAll(*play);
    CHECK(heard.begun == 1);
    CHECK_FALSE(heard.moved);
    CHECK(heard.failed.empty());
    CHECK(std::distance(fs::directory_iterator(given / "played"), {}) == 1);
    play.reset();
    CHECK(fs::is_empty(given / "work")); // the question and the answer
}

TEST_CASE("closed before it began nothing is wrong; what went wrong is said with what the game printed") {
    const auto given = WorkFolder("play-fails");
    {
        const auto closed = Start(given);
        const Heard heard = HearAll(*closed);
        CHECK(heard.failed.empty());
        CHECK_FALSE(closed->HasBegun());
    }
    WriteFile(given / "given_play_status", "1");
    {
        const auto broken = Start(given);
        const Heard heard = HearAll(*broken);
        CHECK_FALSE(broken->HasBegun());
        REQUIRE(heard.failed.size() == 1);
        CHECK(heard.failed.front().code == ErrorCode::ProgramFailed);
        CHECK(heard.failed.front().detail == "exit status 1\nsaid by the probe");
    }
    WriteFile(given / "given_play_status", "0");
    WriteFile(given / "given_play_answer.json", "{");
    const Heard unread = HearAll(*Start(given));
    CHECK(unread.begun == 0);
    CHECK(unread.failed.size() == 1);
}

TEST_CASE("content that cannot be brought up to date is said, and the game comes with what it had") {
    const auto given = WorkFolder("play-not-updated");
    Answers(given, "play_answer.json");
    WriteFile(given / "given_update_status", "3");
    const Heard heard = HearAll(*Start(given));
    CHECK(heard.notUpdated == 1);
    CHECK(heard.begun == 1);
    CHECK(heard.failed.empty());
}

TEST_CASE("without a program to play there is no game") {
    const auto given = WorkFolder("play-not-built");
    const auto codeOf = [&](const Play::Build& build) {
        const Heard heard = HearAll(*Start(given, build));
        REQUIRE(heard.failed.size() == 1);
        return heard.failed.front().code;
    };
    CHECK(codeOf([] { return Result<GameBuild>(GameBuild{}); }) == ErrorCode::NotBuilt);
    CHECK(codeOf([&] {
        GameBuild gone = BuildIn(given);
        gone.programs["main"] = Utf8(given / "gone");
        return Result<GameBuild>(gone);
    }) == ErrorCode::NotBuilt);
    CHECK_FALSE(fs::exists(given / "played"));
}

TEST_CASE("a game that is not there yet does not come after the one who asked for it") {
    const auto given = WorkFolder("play-given-up");
    std::atomic<bool> isAsked = false;
    std::atomic<bool> isGivenUp = false;
    auto play = Start(given, [&]() -> Result<GameBuild> {
        isAsked = true;
        while (!isGivenUp) std::this_thread::yield();
        return BuildIn(given);
    });
    while (!isAsked) std::this_thread::yield();
    play->GiveUp();
    isGivenUp = true;
    play.reset();
    CHECK_FALSE(fs::exists(given / "updated"));
    CHECK_FALSE(fs::exists(given / "played"));
    // Nor when its content is being brought up to date by then.
    WriteFile(given / "given_update_wait", "");
    play = Start(given);
    Heard heard;
    HearUntil(*play, heard, [&] { return fs::exists(given / "updated"); });
    play->GiveUp();
    fs::remove(given / "given_update_wait");
    play.reset();
    CHECK_FALSE(fs::exists(given / "played"));
}

TEST_CASE("of what a program prints only the end is kept, from the beginning of a line") {
    const auto given = WorkFolder("play-prints");
    std::string lines;
    for (int line = 0; line < 4000; ++line) lines += "line " + std::to_string(line) + "\n";
    WriteFile(given / "given_print", lines);
    std::string kept = Need(RunProgram(BuildIn(given).command));
    CHECK(kept.size() <= 8192);
    CHECK(kept.size() > 8000);
    std::erase(kept, '\r'); // Windows ends its lines with it as well
    CHECK(kept.starts_with("line "));
    CHECK(kept.ends_with("line 3999\nsaid by the probe"));
    // What is short is kept whole.
    WriteFile(given / "given_print", "one\ntwo\n");
    kept = Need(RunProgram(BuildIn(given).command));
    std::erase(kept, '\r');
    CHECK(kept == "one\ntwo\nsaid by the probe");
}
