// KeepComposited on Apple platforms (src/adapters/sdl/MetalLayer.hpp): the Metal view SDL puts on a window, as
// SDL_ClaimWindowForGPUDevice puts one, ends up with a layer the window server always composites. Cocoa's video driver,
// hidden windows: no display is shown, no GPU is drawn on.
#include "adapters/sdl/MetalLayer.hpp"

#include <SDL3/SDL.h>
#include <doctest/doctest.h>

#import <QuartzCore/CAMetalLayer.h>

namespace {

using GYO::Plugins::SDLGPU::KeepComposited;
using GYO::Plugins::SDLGPU::WindowCompositing;

struct Video {
    Video() {
        SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "cocoa");
        REQUIRE_MESSAGE(SDL_InitSubSystem(SDL_INIT_VIDEO), SDL_GetError());
    }
    ~Video() { SDL_QuitSubSystem(SDL_INIT_VIDEO); }
    Video(const Video&) = delete;
    Video& operator=(const Video&) = delete;
};

} // namespace

TEST_CASE("sdl_gpu metal layer: the Metal view SDL made on a window is always composited") {
    Video video;
    SDL_Window* window = SDL_CreateWindow("sdl_gpu metal layer", 64, 64, SDL_WINDOW_METAL | SDL_WINDOW_HIDDEN);
    REQUIRE_MESSAGE(window != nullptr, SDL_GetError());
    SDL_MetalView view = SDL_Metal_CreateView(window);
    REQUIRE_MESSAGE(view != nullptr, SDL_GetError());
    CAMetalLayer* layer = (__bridge CAMetalLayer*)SDL_Metal_GetLayer(view);
    const bool hasLayer = layer != nil;
    REQUIRE(hasLayer);
    REQUIRE_MESSAGE(layer.opaque, "[ml-opaque-before] SDL makes the layer of an opaque window opaque");

    CHECK_MESSAGE(KeepComposited(window) == WindowCompositing::Kept, "[ml-marked] the Metal view's layer is found and marked");
    CHECK_MESSAGE(!layer.opaque, "[ml-not-opaque] the window server composites a layer that is not opaque");

    SDL_Metal_DestroyView(view);
    SDL_DestroyWindow(window);
}

TEST_CASE("sdl_gpu metal layer: a window without a Metal view has nothing to mark") {
    Video video;
    SDL_Window* window = SDL_CreateWindow("sdl_gpu metal layer", 64, 64, SDL_WINDOW_HIDDEN);
    REQUIRE_MESSAGE(window != nullptr, SDL_GetError());
    CHECK_MESSAGE(KeepComposited(window) == WindowCompositing::LayerNotFound, "[ml-no-view] no Metal view: told, no layer marked");
    SDL_DestroyWindow(window);
}
