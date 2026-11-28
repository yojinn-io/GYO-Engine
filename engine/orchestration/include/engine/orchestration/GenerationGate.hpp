#pragma once

// The Product's generation gate (O-14; boot-logo declaration revision 2): a unit keeps every World of the Product
// generating while it holds the gate, as the boot logo does while it shows, so the game (its AfterGenerating
// Systems) starts only after it. Each World's own generation (its Systems' Hold) is judged as before; a World whose
// own generation is done stays generating while the gate is held and ends it at the first frame after the gate is let
// go. The orchestration layer counts the Worlds still generating on their own (WorldsLoading), so the holder can wait
// for them (the boot logo stays while they load). Atomic: a World lent to another thread judges its generation there
// (O-13).

#include <atomic>
#include <cstddef>

namespace GYO::Engine::Orchestration {

class Product;

class GenerationGate final {
public:
    GenerationGate() = default;
    GenerationGate(const GenerationGate&) = delete;
    GenerationGate& operator=(const GenerationGate&) = delete;

    // Holds are counted: every World stays generating until each Hold has its Release. A Release without a Hold is a
    // Programmer Error (GYO_ASSERT).
    void Hold() noexcept;
    void Release() noexcept;
    [[nodiscard]] bool Held() const noexcept { return holds_.load(std::memory_order_acquire) > 0; }

    // The Worlds whose own Systems held their generation in their last generating frame (a World built and not yet
    // run is not counted).
    [[nodiscard]] std::size_t WorldsLoading() const noexcept { return loading_.load(std::memory_order_acquire); }

private:
    friend class Product;
    std::atomic<std::size_t> holds_{0};
    std::atomic<std::size_t> loading_{0};
};

} // namespace GYO::Engine::Orchestration
