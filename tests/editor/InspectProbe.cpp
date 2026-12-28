// The game's inspect program in the editor's tests: gyo_editor_inspect_probe check <question> <answer>
// Beside the question's folder: given_answer.json is copied to <answer> (no file: none is written), given_status holds
// the exit status (no file: 0). While given_wait is there, it does not answer, for 30 seconds at most. It keeps the text the question names as asked_about.json.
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
    for (int waited = 0; waited < 30000 && std::filesystem::exists(given / "given_wait"); ++waited) {
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
}

// Every path the question replaces and the text in its place, one a line.
void KeepAll(const std::string& asked, const std::filesystem::path& to) {
    std::ofstream out(to, std::ios::binary);
    std::size_t at = 0;
    const auto next = [&](const std::string_view before) {
        at = asked.find(before, at);
        if (at == std::string::npos) return std::string();
        const std::size_t from = at + before.size();
        at = asked.find('"', from);
        return asked.substr(from, at - from);
    };
    for (std::string path = next("\"path\": \""); !path.empty(); path = next("\"path\": \"")) {
        const std::string file = next("\"file\": \"");
        std::ifstream text(std::filesystem::path(std::u8string(file.begin(), file.end())), std::ios::binary);
        out << path << '=' << std::string{std::istreambuf_iterator<char>(text), {}} << '\n';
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
    if (const std::size_t found = asked.find(before); found != std::string::npos) {
        const std::size_t from = found + before.size();
        const std::string about = asked.substr(from, asked.find('"', from) - from);
        std::filesystem::copy_file(std::filesystem::path(std::u8string(about.begin(), about.end())), given / "asked_about.json",
                                   std::filesystem::copy_options::overwrite_existing, error);
    }
    if (error) return 101;
    KeepAll(asked, given / "asked_paths");
    Wait(given);
    if (std::filesystem::exists(given / "given_answer.json")) {
        std::filesystem::copy_file(given / "given_answer.json", argv[3], error);
        if (error) return 102;
    }
    std::fputs("said by the probe", stderr);
    int status = 0;
    std::ifstream(given / "given_status") >> status;
    return status;
}
