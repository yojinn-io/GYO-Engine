// The SDL linked takes a done frame back when the frame's fence, let go as soon as it reads done, is followed by the
// next command buffer: a test of SDL's behaviour (no GPUDevice here), in the order that matters to GPUDevice, which
// lets the done fences go before it takes the next frame's command buffer. A cycled transfer buffer shows it: mapped
// with cycle while the GPU still holds a frame that read it, SDL hands out another buffer; once SDL has taken the done
// frame back, the buffer is handed out again. A frame SDL never takes back keeps its buffer, so each frame maps a new
// one. A GPU device without a window or shaders (a copy pass only); the video subsystem started. Label gpu.
#include <SDL3/SDL.h>
#include <doctest/doctest.h>

#include <cstddef>
#include <cstring>
#include <set>
#include <string>

namespace {

// The device and what was made on it, let go whichever way the test case ends.
struct Device {
    SDL_GPUDevice* device = nullptr;
    SDL_GPUTransferBuffer* transfer = nullptr;
    SDL_GPUBuffer* buffer = nullptr;
    bool video = false;
    Device() = default;
    Device(const Device&) = delete;
    Device& operator=(const Device&) = delete;
    ~Device() {
        if (buffer != nullptr) SDL_ReleaseGPUBuffer(device, buffer);
        if (transfer != nullptr) SDL_ReleaseGPUTransferBuffer(device, transfer);
        if (device != nullptr) SDL_DestroyGPUDevice(device);
        if (video) SDL_QuitSubSystem(SDL_INIT_VIDEO);
    }
};

} // namespace

TEST_CASE("sdl_gpu fence reuse: a frame let go when its fence reads done gives its resources back") {
    Device d;
    // As GPUDevice::Create: the video subsystem first (SDL_GPU's backends are picked with it).
    d.video = SDL_InitSubSystem(SDL_INIT_VIDEO);
    REQUIRE_MESSAGE(d.video, SDL_GetError());
    // With SDL's validation, as every other sdl_gpu test's device (gpu-validation declaration, section 2.6).
    d.device = SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_SPIRV | SDL_GPU_SHADERFORMAT_DXIL | SDL_GPU_SHADERFORMAT_MSL, true, nullptr);
    REQUIRE_MESSAGE(d.device != nullptr, SDL_GetError());
    MESSAGE("driver: " << std::string(SDL_GetGPUDeviceDriver(d.device)));

    constexpr Uint32 kSize = 64 * 1024;
    const SDL_GPUTransferBufferCreateInfo transferInfo{SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, kSize, 0};
    d.transfer = SDL_CreateGPUTransferBuffer(d.device, &transferInfo);
    REQUIRE_MESSAGE(d.transfer != nullptr, SDL_GetError());
    const SDL_GPUBufferCreateInfo bufferInfo{SDL_GPU_BUFFERUSAGE_VERTEX, kSize, 0};
    d.buffer = SDL_CreateGPUBuffer(d.device, &bufferInfo);
    REQUIRE_MESSAGE(d.buffer != nullptr, SDL_GetError());

    // Each frame waits for its own fence, so one frame is in flight; SDL takes a done frame back when the next one is
    // submitted, so the frame before still holds its buffer when the next one maps: two buffers take turns. A frame
    // never taken back makes one buffer a frame.
    constexpr int kFrames = 32;
    constexpr std::size_t kTakingTurns = 2;
    constexpr std::size_t kMargin = 2;
    std::set<void*> handedOut;
    for (int frame = 0; frame < kFrames; ++frame) {
        SDL_GPUCommandBuffer* cmd = SDL_AcquireGPUCommandBuffer(d.device);
        REQUIRE_MESSAGE(cmd != nullptr, SDL_GetError());
        void* mapped = SDL_MapGPUTransferBuffer(d.device, d.transfer, true);
        REQUIRE_MESSAGE(mapped != nullptr, SDL_GetError());
        handedOut.insert(mapped);
        std::memset(mapped, frame, kSize);
        SDL_UnmapGPUTransferBuffer(d.device, d.transfer);
        SDL_GPUCopyPass* copy = SDL_BeginGPUCopyPass(cmd);
        const SDL_GPUTransferBufferLocation from{d.transfer, 0};
        const SDL_GPUBufferRegion to{d.buffer, 0, kSize};
        SDL_UploadToGPUBuffer(copy, &from, &to, false);
        SDL_EndGPUCopyPass(copy);
        SDL_GPUFence* fence = SDL_SubmitGPUCommandBufferAndAcquireFence(cmd);
        REQUIRE_MESSAGE(fence != nullptr, SDL_GetError());
        const bool waited = SDL_WaitForGPUFences(d.device, true, &fence, 1);
        const bool done = waited && SDL_QueryGPUFence(d.device, fence);
        SDL_ReleaseGPUFence(d.device, fence);
        REQUIRE_MESSAGE(done, "[fr-fence-done] a fence waited on reads done: " << SDL_GetError());
    }
    CHECK_MESSAGE(handedOut.size() <= kTakingTurns + kMargin,
                  "[fr-buffers-reused] " << handedOut.size() << " buffers handed out over " << kFrames
                                         << " frames: the done frames' buffers are not given back");
    MESSAGE("buffers handed out: " << handedOut.size());
}
