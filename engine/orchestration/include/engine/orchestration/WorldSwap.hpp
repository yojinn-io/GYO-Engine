#pragma once

// Whether a World is the one in its place (world-generation-gate declaration revision 2, 2.1a; O-8). A World is built
// aside: its prepare functions and a replacement's beforeSwap schedules run on it before it takes the place of the old
// one, and a replacement that fails drops it without its ever taking that place. Systems that touch what lives
// outside the World and is shared with the World in the place (the Product's buffer: a connection, a device) read
// this before they touch it. The orchestration layer owns this Resource and writes it between two Runs: false when
// the World is built, true when it takes its place (Product::Build, or the swap of ReplaceWorld). It knows nothing of
// what the Systems touch.

#include "engine/kernel/Hash.hpp"

namespace GYO::Engine::Orchestration {

struct WorldSwap {
    bool swappedIn = false;
};

inline void HashValue(Kernel::Hasher& h, const WorldSwap& value) { HashValue(h, value.swappedIn); }

} // namespace GYO::Engine::Orchestration
