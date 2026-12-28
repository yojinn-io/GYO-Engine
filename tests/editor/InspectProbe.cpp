// The game's inspect program in the editor's tests: gyo_editor_inspect_probe check <question> <answer>
// Beside the question's folder: given_answer.json is copied to <answer> (no file: none is written), given_status holds
// the exit status (no file: 0). While given_wait is there, it does not answer, for 30 seconds at most. It keeps the text the question names in asked_about, a file for
// each question: two may be asked at once, and on Windows one cannot write a file the other is writing.
//   gyo_editor_inspect_probe describe <answer>    copies given_description.json, from beside the answer's folder; it waits
// as well, and adds to described that it was asked.
//   gyo_editor_inspect_probe --play <question>    the game: copies given_play_answer.json, from beside the question's
// folder, to where the question says, once it has kept the question in played. It is open while given_play_wait is there.
//   gyo_editor_inspect_probe update <folder>      brings the content up to date: adds to <folder>/updated, and
// prints given_print; it waits while given_update_wait is there.
// Both end with given_play_status and given_update_status.
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <string_view>
#include <thread>

#if defined(_WIN32)
#include <fcntl.h>
#include <io.h>
#endif

namespace {

void Wait(const std::filesystem::path& given, const char* const file = "given_wait") {
    // On Windows a file that is just being removed cannot be asked about: it is as good as gone.
    std::error_code gone;
    for (int waited = 0; waited < 30000 && std::filesystem::exists(given / file, gone); ++waited) {
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
}

// What it says and ends with.
int End(const std::filesystem::path& given, const char* const file) {
    std::fputs("said by the probe", stderr);
    int status = 0;
    std::ifstream(given / file) >> status;
    return status;
}

int PlayGame(const std::filesystem::path& question) {
    const std::filesystem::path given = question.parent_path().parent_path();
    std::ifstream in(question);
    const std::string asked{std::istreambuf_iterator<char>(in), {}};
    std::error_code error;
    // Whole at once, as the game writes its answer: others look for them meanwhile.
    const auto half = [&](const std::filesystem::path& name) { return given / ("half-" + name.filename().string()); };
    std::filesystem::create_directories(given / "played", error);
    std::ofstream(half(question), std::ios::binary) << asked;
    std::filesystem::rename(half(question), given / "played" / question.filename(), error);
    if (error) return 105;
    if (std::filesystem::exists(given / "given_play_answer.json", error)) {
        constexpr std::string_view kBefore = "\"answer\": \"";
        const std::size_t from = asked.find(kBefore) + kBefore.size();
        const std::string to = asked.substr(from, asked.find('"', from) - from);
        const std::filesystem::path answer(std::u8string(to.begin(), to.end()));
        std::filesystem::copy_file(given / "given_play_answer.json", half(answer), error);
        if (!error) std::filesystem::rename(half(answer), answer, error);
        if (error) return 104;
    }
    Wait(given, "given_play_wait");
    return End(given, "given_play_status");
}

// Keeps the texts a question names, and in asked_paths which path each was for, one a line.
bool KeepAll(const std::string& asked, const std::filesystem::path& given, const std::filesystem::path& question) {
    std::error_code error;
    std::filesystem::create_directories(given / "asked_about", error);
    std::filesystem::create_directories(given / "asked_paths", error);
    std::ofstream paths(given / "asked_paths" / question, std::ios::binary);
    std::size_t at = 0;
    const auto next = [&](const std::string_view before) {
        at = asked.find(before, at);
        if (at == std::string::npos) return std::string();
        const std::size_t from = at + before.size();
        at = asked.find('"', from);
        return asked.substr(from, at - from);
    };
    for (std::string path = next("\"path\": \""); !path.empty(); path = next("\"path\": \"")) {
        const std::string about = next("\"file\": \"");
        const std::filesystem::path text(std::u8string(about.begin(), about.end()));
        std::filesystem::copy_file(text, given / "asked_about" / text.filename(), error);
        if (error) return false;
        paths << path << '\n';
    }
    return true;
}

} // namespace

int main(const int argc, char** argv) {
#if defined(_WIN32)
    // The CRT's text mode would write "\n" as "\r\n"; the tests compare what was printed as it was written.
    static_cast<void>(_setmode(_fileno(stderr), _O_BINARY));
#endif
    if (argc == 3 && std::string_view(argv[1]) == "--play") return PlayGame(argv[2]);
    if (argc == 3 && std::string_view(argv[1]) == "update") {
        std::ofstream(std::filesystem::path(argv[2]) / "updated", std::ios::app) << '.';
        std::ifstream print(std::filesystem::path(argv[2]) / "given_print", std::ios::binary);
        std::fputs(std::string(std::istreambuf_iterator<char>(print), {}).c_str(), stderr);
        Wait(argv[2], "given_update_wait");
        return End(argv[2], "given_update_status");
    }
    if (argc == 3 && std::string_view(argv[1]) == "describe") {
        const std::filesystem::path answer = argv[2];
        const std::filesystem::path given = answer.parent_path().parent_path();
        std::ofstream(given / "described", std::ios::app) << '.';
        Wait(given);
        std::error_code failed;
        std::filesystem::create_directories(answer.parent_path(), failed);
        std::filesystem::copy_file(given / "given_description.json", answer, failed);
        return failed ? 103 : 0;
    }
    if (argc != 4 || std::string_view(argv[1]) != "check") return 100;
    const std::filesystem::path given = std::filesystem::path(argv[2]).parent_path().parent_path();
    std::error_code error;
    std::ifstream question(argv[2]);
    const std::string asked{std::istreambuf_iterator<char>(question), {}};
    if (!KeepAll(asked, given, std::filesystem::path(argv[2]).filename())) return 101;
    Wait(given);
    const bool answers = std::filesystem::exists(given / "given_answer.json", error);
    if (answers) std::filesystem::copy_file(given / "given_answer.json", argv[3], error);
    if (error) { // not to be taken for one that has no answer
        std::fputs(error.message().c_str(), stderr);
        return 102;
    }
    return End(given, "given_status");
}
