// The program Process::Run's tests start. Its first argument says what to do:
//   args           each further argument back as "<bytes>:<argument>\n"
//   streams        "1" to stdout, "2" to stderr, "3" to stdout, each flushed
//   exit <n>       ends with status n
//   signal         ends by SIGTERM (POSIX)
//   big <n>        n bytes of 'a'..'z' repeating to stdout; if they are not all taken within 20 s (a caller that
//                  waits for the end before reading), ends with status 9 instead of blocking for ever
//   stdin          how many bytes standard input gave, as "<n>"
//   env <name>     the variable's value, or "<unset>"
#include <chrono>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <future>
#include <string>
#include <string_view>
#include <thread>
#if defined(_WIN32)
#include <fcntl.h>
#include <io.h>
#endif

namespace {

void Out(std::FILE* stream, const std::string_view text) {
    std::fwrite(text.data(), 1, text.size(), stream);
    std::fflush(stream);
}

} // namespace

int main(const int argc, char** argv) {
#if defined(_WIN32)
    // The CRT's text mode would write "\n" as "\r\n"; the tests compare the bytes Run hands over as written.
    (void)_setmode(_fileno(stdout), _O_BINARY);
    (void)_setmode(_fileno(stderr), _O_BINARY);
#endif
    if (argc < 2) return 100;
    const std::string_view what = argv[1];
    if (what == "args") {
        for (int i = 2; i < argc; ++i) {
            const std::string argument = argv[i];
            Out(stdout, std::to_string(argument.size()) + ":" + argument + "\n");
        }
        return 0;
    }
    if (what == "streams") {
        Out(stdout, "1");
        Out(stderr, "2");
        Out(stdout, "3");
        return 0;
    }
    if (what == "exit" && argc == 3) return std::atoi(argv[2]);
    if (what == "signal") {
        std::raise(SIGTERM);
        return 101;
    }
    if (what == "big" && argc == 3) {
        const long count = std::atol(argv[2]);
        std::string chunk;
        for (long i = 0; i < count; ++i) chunk += static_cast<char>('a' + (i % 26));
        std::packaged_task<void()> write([&] { Out(stdout, chunk); });
        auto written = write.get_future();
        std::thread(std::move(write)).detach();
        if (written.wait_for(std::chrono::seconds(20)) != std::future_status::ready) std::_Exit(9);
        return 0;
    }
    if (what == "stdin") {
        std::size_t count = 0;
        char buffer[4096];
        for (std::size_t got; (got = std::fread(buffer, 1, sizeof(buffer), stdin)) > 0;) count += got;
        Out(stdout, std::to_string(count));
        return 0;
    }
    if (what == "env" && argc == 3) {
        const char* value = std::getenv(argv[2]);
        Out(stdout, value != nullptr ? value : "<unset>");
        return 0;
    }
    return 102;
}
