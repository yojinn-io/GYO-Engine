// The build bake.json's command runs in AssetBuilder's bake tests:
//   gyo_asset_builder_bake_probe <report> <report to write or -> <exit status> <line>...
// prints each line (odd ones to stderr), copies the given report to <report> (none for -), and exits with the status.
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string_view>
#if defined(_WIN32)
#include <fcntl.h>
#include <io.h>
#endif

int main(const int argc, char** argv) {
#if defined(_WIN32)
    // The CRT's text mode would write "\n" as "\r\n"; the tests compare the bytes Run hands over as written.
    (void)_setmode(_fileno(stdout), _O_BINARY);
    (void)_setmode(_fileno(stderr), _O_BINARY);
#endif
    if (argc < 4) return 100;
    for (int i = 4; i < argc; ++i) {
        std::FILE* stream = (i % 2 == 0) ? stdout : stderr;
        std::fputs(argv[i], stream);
        std::fputc('\n', stream);
        std::fflush(stream);
    }
    if (std::string_view(argv[2]) != "-") {
        std::error_code error;
        std::filesystem::copy_file(argv[2], argv[1], std::filesystem::copy_options::overwrite_existing, error);
        if (error) return 101;
    }
    return std::atoi(argv[3]);
}
