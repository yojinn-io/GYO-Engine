// UiText keeps the layouts it made past the frames nobody asks for them, up to a number (docs/architecture/target/v2/
// ui.zh-Hant.md, section 4.4). The global operator new and delete of this executable count the calls and the blocks alive.
#include <doctest/doctest.h>

#include <cstddef>
#include <cstdlib>
#include <new>
#include <string>
#include <utility>

#include "UiTestSupport.hpp"

namespace {

thread_local std::size_t allocations = 0;
thread_local std::ptrdiff_t alive = 0;

// What asking for the text of five digits allocates.
std::size_t Cost(GYO::Engine::Ui::UiText& text, const int value) {
    const std::string utf8 = std::to_string(10000 + value);
    allocations = 0;
    static_cast<void>(text.Layout("test.font", 16.0F, utf8));
    return allocations;
}

} // namespace

void* operator new(const std::size_t size) {
    ++allocations;
    ++alive;
    if (void* memory = std::malloc(size == 0 ? 1 : size)) return memory;
    throw std::bad_alloc();
}
void operator delete(void* memory) noexcept {
    if (memory != nullptr) --alive;
    std::free(memory);
}
void operator delete(void* memory, std::size_t) noexcept { operator delete(memory); }

TEST_CASE("ui_text_cache: a text asked for again after frames without it is not laid out again, by a moved UiText either") {
    auto text = GYO::Test::UiSupport::TextWithFont();
    const std::size_t made = Cost(text, 0);
    const std::size_t found = Cost(text, 0);
    REQUIRE(found < made);
    for (int frame = 0; frame < 10; ++frame) text.EndFrame();
    auto moved = std::move(text);
    moved.EndFrame();
    CHECK_MESSAGE(Cost(moved, 0) == found, "[ui-text-cache-kept]");
}

TEST_CASE("ui_text_cache: the layouts kept have a limit: the oldest asked for go, this frame's never") {
    auto text = GYO::Test::UiSupport::TextWithFont();
    static_cast<void>(Cost(text, -1));
    const std::size_t found = Cost(text, -1);
    std::ptrdiff_t half = 0;
    for (int frame = 0; frame < 2000; ++frame) {
        static_cast<void>(Cost(text, frame));
        if (frame % 100 == 0) CHECK_MESSAGE(Cost(text, -1) == found, "[ui-text-cache-oldest]");
        text.EndFrame();
        if (frame == 1000) half = alive;
    }
    CHECK_MESSAGE(alive <= half + 16, "[ui-text-cache-limit] ", half, " then ", alive);
    for (int i = 1800; i < 2000; ++i) CHECK_MESSAGE(Cost(text, i) == found, "[ui-text-cache-oldest]");
    // More in one frame than are kept.
    for (int i = 5000; i < 5600; ++i) static_cast<void>(Cost(text, i));
    text.EndFrame();
    for (int i = 5000; i < 5600; ++i) CHECK_MESSAGE(Cost(text, i) == found, "[ui-text-cache-frame]");
}
