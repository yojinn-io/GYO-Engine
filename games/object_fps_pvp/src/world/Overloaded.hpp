#pragma once

namespace object_fps_pvp::world {

// One function of several, for std::visit: a variant's kind that none of them takes does not compile, so a kind added
// later is not passed over in silence.
template <class... F>
struct Overloaded final : F... {
    using F::operator()...;
};
template <class... F>
Overloaded(F...) -> Overloaded<F...>;

} // namespace object_fps_pvp::world
