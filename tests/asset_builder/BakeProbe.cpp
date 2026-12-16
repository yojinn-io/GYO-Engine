// The build bake.json's command runs in AssetBuilder's bake tests:
//   gyo_asset_builder_bake_probe <report> <report to write or -> <exit status> <text>...
// writes each text as given (odd ones to stderr), copies the given report to <report> (none for -), and exits with
// the status. It writes no newline: the CRT's text mode on Windows would write one as "\r\n", and making the streams
// binary takes OS code, which only tests/common/os may hold (os.boundary_guard).
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string_view>

int main(const int argc, char** argv) {
    if (argc < 4) return 100;
    for (int i = 4; i < argc; ++i) {
        std::FILE* stream = (i % 2 == 0) ? stdout : stderr;
        std::fputs(argv[i], stream);
        std::fflush(stream);
    }
    if (std::string_view(argv[2]) != "-") {
        std::error_code error;
        std::filesystem::copy_file(argv[2], argv[1], std::filesystem::copy_options::overwrite_existing, error);
        if (error) return 101;
    }
    return std::atoi(argv[3]);
}
