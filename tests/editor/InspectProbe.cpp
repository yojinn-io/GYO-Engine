// The game's inspect program in the editor's tests: gyo_editor_inspect_probe check <question> <answer>
// Beside the question's folder: given_answer.json is copied to <answer> (no file: none is written), given_status holds
// the exit status (no file: 0). It keeps the question as asked.json.
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string_view>

int main(const int argc, char** argv) {
    if (argc != 4 || std::string_view(argv[1]) != "check") return 100;
    const std::filesystem::path given = std::filesystem::path(argv[2]).parent_path().parent_path();
    std::error_code error;
    std::filesystem::copy_file(argv[2], given / "asked.json", std::filesystem::copy_options::overwrite_existing, error);
    if (error) return 101;
    if (std::filesystem::exists(given / "given_answer.json")) {
        std::filesystem::copy_file(given / "given_answer.json", argv[3], error);
        if (error) return 102;
    }
    std::fputs("said by the probe", stderr);
    int status = 0;
    std::ifstream(given / "given_status") >> status;
    return status;
}
