// The window's Metal layer, as the window server presents it (client-flicker declaration, section 4). Part of sdl_gpu's
// adapter (SDL-1): MetalLayer.mm on Apple platforms, MetalLayerNone.cpp elsewhere; CMake picks the file, no source
// branches on the platform.
#pragma once

#include "plugins/sdl_gpu/SDLGPUPlugin.hpp"

struct SDL_Window;

namespace GYO::Plugins::SDLGPU {

// Lets the window server always composite the Metal view SDL put on `window` (SDL_Metal_CreateView, which
// SDL_ClaimWindowForGPUDevice calls): its CAMetalLayer is marked not opaque, so a fullscreen window is never switched
// between direct-to-display and composited when a frame comes late. The view is found through SDL's public properties
// (the window's NSWindow and the tag of its Metal views). Kept when the layer was marked; LayerNotFound when the
// window has no such view; NotApplicable where SDL makes no Metal layer. Called on the main thread.
[[nodiscard]] WindowCompositing KeepComposited(SDL_Window* window);

} // namespace GYO::Plugins::SDLGPU
