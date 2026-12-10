// The SDL the sdl_gpu Plugin links frees a frame's resources once the frame is done, when the device's fence of that
// frame is let go as soon as it reads done and the next frame's command buffer is taken right after: the order
// GPUDevice keeps (it looks at the fences of the frames in flight, lets the done ones go, then records the next frame).
// A cycled transfer buffer shows it: mapped with cycle while the GPU still holds a frame that read it, SDL hands out
// another buffer; once the frame is done and SDL has taken it back, the buffer is handed out again. A frame SDL never
// takes back keeps its buffer forever, so each frame maps a new one (and keeps every target it drew on).
// A GPU device without a window or shaders (a copy pass only); the video subsystem started, no window. Label gpu.
#include <SDL3/SDL.h>
#include <doctest/doctest.h>

#include <cstddef>
#include <cstring>
#include <set>

TEST_CASE("sdl_gpu fence reuse: a frame let go when its fence reads done gives its resources back") {
    // As GPUDevice::Create: the video subsystem first (SDL_GPU's backends are picked with it).
    REQUIRE_MESSAGE(SDL_InitSubSystem(SDL_INIT_VIDEO), SDL_GetError());
    SDL_GPUDevice* device = SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_SPIRV | SDL_GPU_SHADERFORMAT_DXIL | SDL_GPU_SHADERFORMAT_MSL,
                                                false, nullptr);
    REQUIRE_MESSAGE(device != nullptr, SDL_GetError());
    MESSAGE("driver: " << SDL_GetGPUDeviceDriver(device));

    constexpr Uint32 kSize = 64 * 1024;
    const SDL_GPUTransferBufferCreateInfo transferInfo{SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, kSize, 0};
    SDL_GPUTransferBuffer* transfer = SDL_CreateGPUTransferBuffer(device, &transferInfo);
    REQUIRE_MESSAGE(transfer != nullptr, SDL_GetError());
    const SDL_GPUBufferCreateInfo bufferInfo{SDL_GPU_BUFFERUSAGE_VERTEX, kSize, 0};
    SDL_GPUBuffer* buffer = SDL_CreateGPUBuffer(device, &bufferInfo);
    REQUIRE_MESSAGE(buffer != nullptr, SDL_GetError());

    constexpr int kFrames = 32;
    std::set<void*> handedOut;
    for (int frame = 0; frame < kFrames; ++frame) {
        SDL_GPUCommandBuffer* cmd = SDL_AcquireGPUCommandBuffer(device);
        REQUIRE_MESSAGE(cmd != nullptr, SDL_GetError());
        void* mapped = SDL_MapGPUTransferBuffer(device, transfer, true);
        REQUIRE_MESSAGE(mapped != nullptr, SDL_GetError());
        handedOut.insert(mapped);
        std::memset(mapped, frame, kSize);
        SDL_UnmapGPUTransferBuffer(device, transfer);
        SDL_GPUCopyPass* copy = SDL_BeginGPUCopyPass(cmd);
        const SDL_GPUTransferBufferLocation from{transfer, 0};
        const SDL_GPUBufferRegion to{buffer, 0, kSize};
        SDL_UploadToGPUBuffer(copy, &from, &to, false);
        SDL_EndGPUCopyPass(copy);
        SDL_GPUFence* fence = SDL_SubmitGPUCommandBufferAndAcquireFence(cmd);
        REQUIRE_MESSAGE(fence != nullptr, SDL_GetError());
        REQUIRE_MESSAGE(SDL_WaitForGPUFences(device, true, &fence, 1), SDL_GetError());
        REQUIRE_MESSAGE(SDL_QueryGPUFence(device, fence), "[fr-fence-done] a fence waited on reads done");
        SDL_ReleaseGPUFence(device, fence);
    }
    // One frame in flight at a time: the buffer of the frame before can still be held when the next one maps (SDL
    // takes a done frame back when it submits the next), so two buffers take turns; a few more are tolerated.
    CHECK_MESSAGE(handedOut.size() <= 4, "[fr-buffers-reused] " << handedOut.size() << " buffers handed out over " << kFrames
                                                                << " frames: the done frames' buffers are not given back");

    SDL_ReleaseGPUBuffer(device, buffer);
    SDL_ReleaseGPUTransferBuffer(device, transfer);
    SDL_DestroyGPUDevice(device);
    SDL_QuitSubSystem(SDL_INIT_VIDEO);
}
