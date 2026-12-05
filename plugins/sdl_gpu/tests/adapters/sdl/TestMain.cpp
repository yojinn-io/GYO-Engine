// doctest main of sdl_gpu's adapter tests (they include SDL3/, SDL-1).
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include <doctest/doctest.h>

#include "UnattendedAssertions.hpp"

// SDL assertions end this executable instead of opening a dialog (UnattendedAssertions.hpp).
TEST_CASE("sdl_gpu metal layer: a failed SDL assertion ends the run without a dialog") {
    CHECK_MESSAGE(GYO::Plugins::SDL::UnattendedAssertionsInstalled(), "[sdl-assert-unattended] the unattended handler is installed before main");
}
