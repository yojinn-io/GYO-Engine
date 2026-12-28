// The game's inspect program in the editor's tests: gyo_editor_inspect_probe check <question> <answer>
// Beside the question's folder: given_answer.json is copied to <answer> (no file: none is written), given_status holds
// the exit status (no file: 0). While given_wait is there, it does not answer, for 30 seconds at most. It keeps the text the question names in asked_about, a file for
// each question: two may be asked at once, and on Windows one cannot write a file the other is writing.
//   gyo_editor_inspect_probe describe <answer>    copies given_description.json, from beside the answer's folder; it waits
// as well, and adds to described that it was asked.
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <string_view>
#include <thread>

namespace {

void Wait(const std::filesystem::path& given) {
    // On Windows a file that is just being removed cannot be asked about: it is as good as gone.
    std::error_code gone;
    for (int waited = 0; waited < 30000 && std::filesystem::exists(given / "given_wait", gone); ++waited) {
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
}

} // namespace

int main(const int argc, char** argv) {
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
    const std::string_view before = "\"file\": \"";
    const std::size_t from = asked.find(before) + before.size();
    const std::string about = asked.substr(from, asked.find('"', from) - from);
    const std::filesystem::path text(std::u8string(about.begin(), about.end()));
    std::filesystem::create_directories(given / "asked_about", error);
    std::filesystem::copy_file(text, given / "asked_about" / text.filename(), error);
    if (error) return 101;
    Wait(given);
    const bool answers = std::filesystem::exists(given / "given_answer.json", error);
    if (answers) std::filesystem::copy_file(given / "given_answer.json", argv[3], error);
    if (error) { // not to be taken for one that has no answer
        std::fputs(error.message().c_str(), stderr);
        return 102;
    }
    std::fputs("said by the probe", stderr);
    int status = 0;
    std::ifstream(given / "given_status") >> status;
    return status;
}
