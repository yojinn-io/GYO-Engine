// KeepComposited where SDL makes no Metal view (src/adapters/sdl/MetalLayer.hpp): nothing is marked. SDL's dummy video
// driver: no display.
#include "adapters/sdl/MetalLayer.hpp"

#include <SDL3/SDL.h>
#include <doctest/doctest.h>

TEST_CASE("sdl_gpu metal layer: without a Metal layer nothing is marked") {
    REQUIRE_MESSAGE(SDL_InitSubSystem(SDL_INIT_VIDEO), SDL_GetError());
    SDL_Window* window = SDL_CreateWindow("sdl_gpu metal layer", 64, 64, SDL_WINDOW_HIDDEN);
    REQUIRE_MESSAGE(window != nullptr, SDL_GetError());
    CHECK_MESSAGE(!GYO::Plugins::SDLGPU::KeepComposited(window), "[ml-none] no layer to mark");
    SDL_DestroyWindow(window);
    SDL_QuitSubSystem(SDL_INIT_VIDEO);
}
