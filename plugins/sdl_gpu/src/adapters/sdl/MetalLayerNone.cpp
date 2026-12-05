// KeepComposited where SDL makes no Metal view (MetalLayer.hpp): nothing to mark.
#include "MetalLayer.hpp"

namespace GYO::Plugins::SDLGPU {

bool KeepComposited(SDL_Window* /*window*/) { return false; }

} // namespace GYO::Plugins::SDLGPU
