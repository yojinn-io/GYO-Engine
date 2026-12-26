#pragma once

// How far the game screen's loading has come (a Frame World resource: TrackReadiness writes it, ClientWorld.cpp).

#include <cstdint>
#include <optional>

namespace object_fps_pvp::client {

// The loading of the game screen (game-flow declaration 3.5). The steps are judged again every frame until ready, so
// a later change (a new model to load) undoes the steps after it; the progress never goes back.
struct GameReadiness final {
    static constexpr bool kInSummary = false;
    double progress = 0.0;
    bool covered = false;                   // the overlay is shown: the game may be drawn under it
    bool assets = false;                    // the game's assets finished, and both Worlds' maps
    std::optional<std::uint64_t> warmFrom;  // DrawnFrames::shown when the assets were done (or a draw was last skipped)
    std::optional<std::uint64_t> warmStart; // ... when they were first done: the warm-up's limit counts from here
    std::uint64_t skippedAt = 0;            // DrawnFrames::skipped at warmFrom
    bool warmed = false;
    bool network = false;                   // the own player is there, and the arena is this Client's
    std::optional<std::uint64_t> lastFrom;  // shown when the rest was done: the next shown frame is the first
    bool ready = false;
};

} // namespace object_fps_pvp::client
