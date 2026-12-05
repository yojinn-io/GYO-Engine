// sdl_window's file dialogs (docs/architecture/target/v2/tools-port-declaration.zh-Hant.md, section 4.2 point 9 and
// T0-g): what SDL hands the dialog callback becomes a FileDialogResult. A test launcher stands where SDL's dialog
// function is and keeps the callback; the test answers as SDL may (later, on another thread, twice). These tests call
// SDL (its error text), so they live in tests/adapters/sdl/ (SDL-1). The dialogs are made over the test launcher and
// shown through FileDialogs::Show, the one way in. Tags "[dialog-...]" are the mutants' expectations
// (docs/architecture/target/v2/scripts/sdl_mutations.json).
#include <SDL3/SDL.h>

#include <doctest/doctest.h>

#include <chrono>
#include <cstdint>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#include "engine/window/Window.hpp"

#include "../../../src/FileDialogs.hpp"
#include "../../../src/adapters/sdl/FileDialogLauncher.hpp"

namespace GYO::Plugins::SDLWindow {

namespace W = GYO::Engine::Window;
namespace SW = GYO::Plugins::SDLWindow;

namespace {

// What the test launcher was handed by the last request.
struct Shown {
    SW::Adapter::FileDialogCallback callback = nullptr;
    void* userdata = nullptr;
    W::FileDialogKind kind = W::FileDialogKind::OpenFile;
    std::vector<std::string> filterNames;
    std::vector<std::string> patterns;
    int filterCount = -1;
    std::string location;
    bool hasLocation = false;
};
Shown shown;

void Keep(SW::Adapter::FileDialogCallback callback, void* userdata, SDL_Window*, const W::FileDialogKind kind,
          const SDL_DialogFileFilter* filters, const int filterCount, const char* defaultLocation) noexcept {
    shown = Shown{};
    shown.callback = callback;
    shown.userdata = userdata;
    shown.kind = kind;
    shown.filterCount = filterCount;
    for (int i = 0; i < filterCount; ++i) {
        shown.filterNames.emplace_back(filters[i].name);
        shown.patterns.emplace_back(filters[i].pattern);
    }
    shown.hasLocation = defaultLocation != nullptr;
    if (defaultLocation != nullptr) shown.location = defaultLocation;
}

const SW::Adapter::FileDialogLauncher kTestLauncher{&Keep};

W::ShowFileDialog Request(const std::uint64_t tag, const W::FileDialogKind kind = W::FileDialogKind::OpenFile) {
    W::ShowFileDialog request;
    request.tag = tag;
    request.kind = kind;
    request.filters = {{"Sound", {"wav", "ogg"}}, {"Everything", {}}};
    request.defaultLocation = "/tmp/sounds";
    return request;
}

void Answer(const char* const* files) { shown.callback(shown.userdata, files, 0); }

GYO::Engine::Time::TimePoint Now() { return GYO::Engine::Time::TimePoint{} + std::chrono::milliseconds(7); }

} // namespace

TEST_CASE("sdl_window_dialog: the request reaches SDL's function with its kind, filters and place") {
    SW::FileDialogs dialogs(kTestLauncher);
    dialogs.Show(Request(1), nullptr);
    REQUIRE(shown.callback != nullptr);
    CHECK(shown.kind == W::FileDialogKind::OpenFile);
    CHECK_MESSAGE((shown.filterCount == 2 && shown.filterNames[0] == "Sound" && shown.patterns[0] == "wav;ogg" && shown.patterns[1] == "*"),
                  "[dialog-filter-pattern] extensions become SDL's pattern; none, every file");
    CHECK((shown.hasLocation && shown.location == "/tmp/sounds"));
    const char* const none[] = {nullptr};
    Answer(none);
    dialogs.Show(Request(2, W::FileDialogKind::OpenFolder), nullptr);
    CHECK_MESSAGE(shown.filterCount == 0, "[dialog-folder-no-filters] a folder is not filtered");
    Answer(none);
    W::ShowFileDialog anywhere = Request(3, W::FileDialogKind::SaveFile);
    anywhere.defaultLocation.clear();
    dialogs.Show(anywhere, nullptr);
    CHECK_MESSAGE(!shown.hasLocation, "[dialog-no-location] empty: the OS chooses");
    CHECK(shown.kind == W::FileDialogKind::SaveFile);
    Answer(none);
}

TEST_CASE("sdl_window_dialog: a path is a choice, an empty list or an empty path a cancel, no list a failure with SDL's text") {
    SW::FileDialogs dialogs(kTestLauncher);
    dialogs.Show(Request(11), nullptr);
    const char* const picked[] = {"/tmp/sounds/a.wav", nullptr};
    Answer(picked);
    dialogs.Show(Request(12), nullptr);
    const char* const none[] = {nullptr};
    Answer(none);
    dialogs.Show(Request(13), nullptr);
    const char* const empty[] = {"", nullptr};
    Answer(empty);
    dialogs.Show(Request(14), nullptr);
    SDL_SetError("no portal");
    Answer(nullptr);
    const std::vector<W::FileDialogResult> results = dialogs.Take(Now());
    REQUIRE(results.size() == 4);
    CHECK((results[0].tag == 11 && results[1].tag == 12 && results[2].tag == 13 && results[3].tag == 14));
    CHECK_MESSAGE((results[0].outcome == W::FileDialogOutcome::Chosen && results[0].path == "/tmp/sounds/a.wav"), "[dialog-chosen] the first path");
    CHECK_MESSAGE(results[1].outcome == W::FileDialogOutcome::Cancelled, "[dialog-cancelled] an empty list is a cancel");
    CHECK_MESSAGE((results[2].outcome == W::FileDialogOutcome::Cancelled && results[2].path.empty()), "[dialog-cancelled] an empty path is a cancel");
    CHECK_MESSAGE((results[3].outcome == W::FileDialogOutcome::Failed && results[3].error == "no portal"), "[dialog-failed] no list is a failure, with SDL's text");
    CHECK_MESSAGE(results[0].time == Now(), "[dialog-time] stamped when taken");
    CHECK_MESSAGE(dialogs.Take(Now()).empty(), "[dialog-taken-once] taken once");
}

TEST_CASE("sdl_window_dialog: after a choice a second answer is dropped; after a failure one more is kept") {
    SW::FileDialogs dialogs(kTestLauncher);
    dialogs.Show(Request(21), nullptr);
    const char* const picked[] = {"/tmp/a.json", nullptr};
    const char* const none[] = {nullptr};
    Answer(picked);
    Answer(none);
    std::vector<W::FileDialogResult> results = dialogs.Take(Now());
    REQUIRE_MESSAGE(results.size() == 1, "[dialog-second-dropped] one answer after a choice: " << results.size());
    CHECK(results[0].outcome == W::FileDialogOutcome::Chosen);

    // SDL on Windows: the modern dialog fails to start, the legacy one answers again.
    dialogs.Show(Request(22), nullptr);
    SDL_SetError("modern dialog failed");
    Answer(nullptr);
    Answer(picked);
    Answer(none);
    results = dialogs.Take(Now());
    REQUIRE_MESSAGE(results.size() == 2, "[dialog-failed-then-answer] a failure, then the answer; nothing after: " << results.size());
    CHECK((results[0].outcome == W::FileDialogOutcome::Failed && results[1].outcome == W::FileDialogOutcome::Chosen));
    CHECK((results[0].tag == 22 && results[1].tag == 22));
}

TEST_CASE("sdl_window_dialog: an answer from another thread comes out by its tag at the next take") {
    SW::FileDialogs dialogs(kTestLauncher);
    dialogs.Show(Request(31), nullptr);
    const Shown request = shown;
    CHECK(dialogs.Take(Now()).empty());
    std::thread os([request] {
        const char* const picked[] = {"/tmp/b.json", nullptr};
        request.callback(request.userdata, picked, 0);
    });
    os.join();
    const std::vector<W::FileDialogResult> results = dialogs.Take(Now());
    REQUIRE(results.size() == 1);
    CHECK_MESSAGE((results[0].tag == 31 && results[0].outcome == W::FileDialogOutcome::Chosen && results[0].path == "/tmp/b.json"),
                  "[dialog-other-thread] the answer by its tag");
}

TEST_CASE("sdl_window_dialog: an answer after the dialogs are gone reaches no one else") {
    Shown request;
    {
        SW::FileDialogs dialogs(kTestLauncher);
        dialogs.Show(Request(41), nullptr);
        request = shown;
    }
    // Other dialogs live now, maybe where the first ones were.
    SW::FileDialogs later(kTestLauncher);
    const char* const picked[] = {"/tmp/c.json", nullptr};
    request.callback(request.userdata, picked, 0);
    request.callback(request.userdata, picked, 0);
    CHECK_MESSAGE(later.Take(Now()).empty(), "[dialog-owner-gone] the answer stays with its own requests' mailbox");
}

} // namespace GYO::Plugins::SDLWindow
