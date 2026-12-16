// Process::Run, against the probe program (RunProbe.cpp) and, for the PATH
// lookup, the platform's own shell.
#include <doctest/doctest.h>

#include "engine/os/Process.hpp"

#include <csignal>
#include <cstdlib>
#include <string>
#include <string_view>
#include <vector>

namespace {

using namespace GYO::Engine::OS;

struct Ran final {
    Process::RunExit exit;
    std::string output;
    int pieces = 0;
};

Ran RunOk(std::vector<std::string> command) {
    Ran ran;
    auto exit = Process::Run(command, [&](const std::string_view piece) {
        ran.output += piece;
        ++ran.pieces;
    });
    REQUIRE_MESSAGE(exit, (exit ? "" : exit.error().message));
    ran.exit = *exit;
    return ran;
}

std::vector<std::string> Probe(std::vector<std::string> arguments) {
    arguments.insert(arguments.begin(), GYO_OS_RUN_PROBE);
    return arguments;
}

OSErrorCode RefusedWith(std::vector<std::string> command) {
    bool called = false;
    auto exit = Process::Run(command, [&](std::string_view) { called = true; });
    REQUIRE_FALSE(exit);
    CHECK_FALSE(called);
    return exit.error().code;
}

void SetVariable(const char* name, const char* value) {
#if defined(_WIN32)
    REQUIRE(::_putenv_s(name, value) == 0);
#else
    REQUIRE(::setenv(name, value, 1) == 0);
#endif
}

} // namespace

TEST_CASE("OS run hands standard output and standard error over in the order the program wrote them") {
    const Ran ran = RunOk(Probe({"streams"}));
    CHECK(ran.output == "123");
    CHECK(ran.exit.code == 0);
    CHECK_FALSE(ran.exit.signal);
}

TEST_CASE("OS run gives the exit status as the program ended with it, which is not an error") {
    for (const int status : {0, 3, 255}) {
        CAPTURE(status);
        const Ran ran = RunOk(Probe({"exit", std::to_string(status)}));
        CHECK(ran.exit.code == status);
        CHECK_FALSE(ran.exit.signal);
        CHECK(ran.output.empty());
    }
}

#if !defined(_WIN32)
TEST_CASE("OS run tells a program a signal ended from one that exited") {
    const Ran ran = RunOk(Probe({"signal"}));
    CHECK_FALSE(ran.exit.code);
    CHECK(ran.exit.signal == SIGTERM);
}

TEST_CASE("OS run reports an end it cannot learn as an error, not as an exit status") {
    // With SIGCHLD ignored the OS reaps the child itself, so waitpid has no status to give.
    struct IgnoredChildSignal final {
        void (*previous)(int) = std::signal(SIGCHLD, SIG_IGN);
        ~IgnoredChildSignal() { std::signal(SIGCHLD, previous); }
    } ignored;
    auto ended = Process::Run(Probe({"exit", "3"}), [](std::string_view) {});
    REQUIRE_FALSE(ended);
    CHECK(ended.error().code == OSErrorCode::IOFailed);
}
#endif

#if defined(_WIN32)
TEST_CASE("OS run does not start a batch file, which cmd would read by its own rules") {
    CHECK(RefusedWith({"build.bat", "50%OS%"}) == OSErrorCode::Unsupported);
    CHECK(RefusedWith({"C:/tools/BUILD.CMD"}) == OSErrorCode::Unsupported);
}
#endif

TEST_CASE("OS run passes every argument to the program as written") {
    const std::vector<std::string> arguments{"",       "two words", "say \"hi\"", "back\\slash", "\\\"",
                                             "trail\\", "trail space\\", "two\\\\\"quote", "C:\\my dir\\\\", "\t", "a&b|c<d>e^f", "$HOME `x` %PATH%",
                                             "\xE6\x97\xA5\xE6\x9C\xAC\xE8\xAA\x9E"};
    std::vector<std::string> command{"args"};
    command.insert(command.end(), arguments.begin(), arguments.end());
    std::string expected;
    for (const std::string& argument : arguments) expected += std::to_string(argument.size()) + ":" + argument + "\n";
    const Ran ran = RunOk(Probe(command));
    CHECK(ran.output == expected);
    CHECK(ran.exit.code == 0);
}

TEST_CASE("OS run reads all of a large output without the program blocking on a full pipe") {
    constexpr long kBytes = 1L << 20;
    const Ran ran = RunOk(Probe({"big", std::to_string(kBytes)}));
    REQUIRE(ran.output.size() == static_cast<std::size_t>(kBytes));
    for (std::size_t i = 0; i < ran.output.size(); i += 4099) {
        REQUIRE(ran.output[i] == static_cast<char>('a' + (i % 26)));
    }
    CHECK(ran.pieces > 1);
    CHECK(ran.exit.code == 0);
}

TEST_CASE("OS run gives the program nothing to read and the caller's environment") {
    CHECK(RunOk(Probe({"stdin"})).output == "0");
    SetVariable("GYO_OS_RUN_PROBE_VALUE", "inherited");
    CHECK(RunOk(Probe({"env", "GYO_OS_RUN_PROBE_VALUE"})).output == "inherited");
}

TEST_CASE("OS run looks a program name up on PATH") {
#if defined(_WIN32)
    const Ran ran = RunOk({"cmd", "/c", "exit 7"});
#else
    const Ran ran = RunOk({"sh", "-c", "exit 7"});
#endif
    CHECK(ran.exit.code == 7);
}

TEST_CASE("OS run reports a program that does not exist as NotFound") {
    CHECK(RefusedWith({std::string(GYO_OS_RUN_PROBE) + "-missing"}) == OSErrorCode::NotFound);
    CHECK(RefusedWith({"gyo-os-run-no-such-program"}) == OSErrorCode::NotFound);
}

TEST_CASE("OS run refuses a command it cannot pass on before starting anything") {
    CHECK(RefusedWith({}) == OSErrorCode::InvalidPath);
    CHECK(RefusedWith({""}) == OSErrorCode::InvalidPath);
    CHECK(RefusedWith(Probe({"args", std::string("a\0b", 3)})) == OSErrorCode::InvalidPath);
    CHECK(RefusedWith(Probe({"args", "\xFF"})) == OSErrorCode::InvalidEncoding);
}
