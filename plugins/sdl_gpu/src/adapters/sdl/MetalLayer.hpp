// The window's Metal layer, as the window server presents it (client-flicker declaration, section 4). Part of sdl_gpu's
// adapter (SDL-1): MetalLayer.mm on Apple platforms, MetalLayerNone.cpp elsewhere; CMake picks the file, no source
// branches on the platform.
#pragma once

struct SDL_Window;

namespace GYO::Plugins::SDLGPU {

// Lets the window server always composite the Metal view SDL put on `window` (SDL_Metal_CreateView, which
// SDL_ClaimWindowForGPUDevice calls): its CAMetalLayer is marked not opaque, so a fullscreen window is never switched
// between direct-to-display and composited when a frame comes late. The view is found through SDL's public properties
// (the window's NSWindow and the tag of its Metal views). True when a Metal layer was marked; false when there is
// none: no Metal view on the window, or a platform without one. Called on the main thread.
bool KeepComposited(SDL_Window* window);

} // namespace GYO::Plugins::SDLGPU
