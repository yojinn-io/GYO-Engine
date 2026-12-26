// KeepComposited where SDL makes no Metal view (MetalLayer.hpp): nothing to mark.
#include "MetalLayer.hpp"

namespace GYO::Plugins::SDLGPU {

WindowCompositing KeepComposited(SDL_Window* /*window*/) { return WindowCompositing::NotApplicable; }

} // namespace GYO::Plugins::SDLGPU
