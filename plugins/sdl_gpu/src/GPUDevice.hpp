#pragma once

// sdl_gpu's adapter interface (Design Invariant SDL-1; v8-arch-gyo2-sdl-system-calls-via-adapter): what the unit and
// GPUSubmit call, in GYO's words. Implemented in src/adapters/sdl/GPUDevice.cpp, the only place of sdl_gpu's runtime
// code that includes SDL3/. Every call is on the main thread (the thread that made the window); the adapter asserts
// it (SDL-4).

#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "engine/base/Error.hpp"
#include "engine/base/Result.hpp"
#include "engine/render/Presentation.hpp"
#include "engine/render/RenderCommands.hpp"
#include "engine/render/RenderMeshes.hpp"
#include "engine/render/RenderShaders.hpp"
#include "engine/render/RenderTextures.hpp"
#include "plugins/sdl/NativeWindow.hpp"
#include "plugins/sdl_gpu/SDLGPUPlugin.hpp"

#include "EmbeddedShaders.hpp"

namespace GYO::Plugins::SDLGPU {

// Why the device could not be made (SDL's text in message). A Failure (E2, naming N25): nothing was made; Configure
// reports it as the startup error SDL-E3.
enum class DeviceFailureCode : std::uint8_t {
    // SDL's video could not start (Vulkan needs it even without a window).
    VideoFailed = 1,
    // No GPU driver takes the compiled shaders' formats.
    DeviceFailed,
    // The device could not draw to the window.
    ClaimFailed,
    // The passes' shaders, samplers or white texture could not be made, or the device has no depth format.
    SetupFailed,
};
[[nodiscard]] constexpr const char* ToString(const DeviceFailureCode code) noexcept {
    switch (code) {
    case DeviceFailureCode::VideoFailed: return "VideoFailed";
    case DeviceFailureCode::DeviceFailed: return "DeviceFailed";
    case DeviceFailureCode::ClaimFailed: return "ClaimFailed";
    case DeviceFailureCode::SetupFailed: return "SetupFailed";
    }
    return "Unknown";
}
using DeviceFailure = Engine::Base::Error<DeviceFailureCode>;

// What became of one frame (SDL declaration section 10.2, "GPUSubmit 的錯誤怎麼出去": none of these is the System's
// error; each is told through SDLGPUStatus).
enum class FrameOutcome : std::uint8_t {
    // Drawn and handed to the window to show.
    Shown = 1,
    // The window gave no picture to draw on (minimized, hidden or occluded): nothing drawn on it, the asks applied and
    // the render targets drawn.
    Skipped,
    // SDL refused a step (the text in LastError()); what is applied stays applied.
    Failed,
};

// Why a picture could not be read back (SDL's text in message): a step was refused.
enum class CaptureFailureCode : std::uint8_t {
    Refused = 1,
};
[[nodiscard]] constexpr const char* ToString(const CaptureFailureCode code) noexcept {
    switch (code) {
    case CaptureFailureCode::Refused: return "Refused";
    }
    return "Unknown";
}
using CaptureFailure = Engine::Base::Error<CaptureFailureCode>;

// A picture read back from the GPU: RGBA8, row 0 on top, no padding (image's layout).
struct CapturedImage final {
    Engine::Render::TargetSize size;
    std::vector<std::uint8_t> pixels;
};

// What happened to the asks and draws of one frame that SDL or the data did not allow (counted, the frame goes on).
struct FrameTally final {
    // Texture asks SDL refused (a texture too large, no memory, a format the device does not take for that use; a
    // target's size): the id has no GPU texture (a target: until its next size); draws naming it are skipped.
    std::uint64_t refusedAsks = 0;
    // Mesh asks SDL refused (its buffers could not be made, or the frame's uploads failed): the id has no GPU buffers;
    // draws naming it are skipped.
    std::uint64_t refusedMeshAsks = 0;
    // Draws skipped: their texture or mesh has no GPU object, their pipeline could not be made, or (3D) the pass's
    // depth texture could not be made; a full-screen pass (one draw) whose shader the device does not carry or whose
    // input has no GPU texture; a draw sampling its own pass's target; a game shader (RenderShaders::Loaded) that does not
    // fit its material or pass, or has no code this device takes (the data's error, render-pipeline declaration 18.3).
    std::uint64_t skippedDraws = 0;
    // Passes whose target has no picture here: neither 0 (the window, or Capture's picture) nor a render target of the
    // asks, or a render target SDL refused.
    std::uint64_t unmappedPasses = 0;
    // Render targets made with fewer samples than asked (RenderTargetDesc::samples): the device takes fewer for the
    // format (SDL_GPUTextureSupportsSampleCount), so it is drawn with the most it takes below them; a 3D pass whose depth
    // then has other samples than its colour skips its draws (counted in skippedDraws).
    std::uint64_t fewerSamples = 0;
    // SDL's text for the last refusal of this frame (a texture, a mesh, a pipeline, a depth texture); empty when none.
    std::string lastRefusal;
};

class GPUDevice final {
public:
    // Starts SDL's video (with GYO's hints, as sdl_window does), makes the GPU device for the formats the shaders were
    // compiled to, claims the window when one is given (nullptr: a device without a window, which draws only to
    // Capture), makes the passes' shaders, samplers and white texture and picks the depth format of 3D passes and Depth
    // targets (pipelines are made when first drawn with). validation: SDL's GPU validation (SDL warns and goes on where
    // the driver has none). A game's shaders come with the frames (RenderShaders::Loaded), not here.
    [[nodiscard]] static Engine::Base::Result<std::unique_ptr<GPUDevice>, DeviceFailure> Create(SDL::NativeWindow* window, bool validation);
    // The debug a Product's device is made with: asked (SDLGPUOptions::validation) when given, else the environment
    // variable GYO_GPU_VALIDATION (ValidationFrom, Validation.hpp), read through SDL.
    [[nodiscard]] static bool ValidationWith(std::optional<bool> asked);
    ~GPUDevice();
    GPUDevice(const GPUDevice&) = delete;
    GPUDevice& operator=(const GPUDevice&) = delete;

    // Applies the asks in order (textures, then meshes), then draws the passes on their targets and shows the
    // window's picture. Target 0 is the window; a render target has the size render's asks give it. receipt: what got
    // done (render-pipeline declaration 14.13): each target size applied, and, when the frame was handed to the GPU,
    // each render target a pass drew on. shaders: the names of the shader ids commands name (the render World's
    // RenderShaders; read only).
    FrameOutcome Submit(std::span<const Engine::Render::TextureOp> asks, std::span<const Engine::Render::MeshOp> meshAsks,
                        const Engine::Render::RenderCommands& commands, const Engine::Render::RenderShaders& shaders, FrameTally& tally,
                        Engine::Render::RenderFrameReceipt& receipt);
    // Applies the asks, draws the passes on a picture of this size instead of the window (target 0 is the picture;
    // render targets keep the sizes render's asks give them) and reads it back, waiting for the GPU. A zero size is a
    // Programmer Error. shaders, receipt: as Submit's.
    [[nodiscard]] Engine::Base::Result<CapturedImage, CaptureFailure> Capture(std::span<const Engine::Render::TextureOp> asks,
                                                                           std::span<const Engine::Render::MeshOp> meshAsks,
                                                                           const Engine::Render::RenderCommands& commands,
                                                                           const Engine::Render::RenderShaders& shaders,
                                                                           Engine::Render::TargetSize size, FrameTally& tally,
                                                                           Engine::Render::RenderFrameReceipt& receipt);
    // Sets the window's swapchain to the first present mode of mode's chain the window supports (ChoosePresentMode),
    // waiting for the GPU (SDL_SetGPUSwapchainParameters). false: SDL refused (the text in LastError()); the mode
    // stays. A device without a window has no swapchain: true, nothing set.
    bool SetPresentMode(Engine::Render::PresentMode mode);
    // The swapchain's present mode now (SDL claims the window with VSYNC).
    [[nodiscard]] SwapchainPresentMode ActivePresentMode() const noexcept;
    // Lets every texture of the asks go (a new World's ids start again at 1). The white texture stays.
    void ForgetTextures();
    // Lets every mesh of the asks go (as ForgetTextures).
    void ForgetMeshes();
    // Lets every game shader the frames handed over go (RenderShaders::Loaded), with the pipelines made with them (a
    // new World's ids start again at 1). The built-in shaders stay.
    void ForgetShaders();
    // The textures that have a GPU texture now (the white one not counted).
    [[nodiscard]] std::size_t TextureCount() const noexcept;
    // The meshes that have GPU buffers now.
    [[nodiscard]] std::size_t MeshCount() const noexcept;
    // The game shaders the device keeps now (loaded ones a frame met and RenderShaders has not let go of).
    [[nodiscard]] std::size_t LoadedShaderCount() const noexcept;
    // The graphics pipelines the device keeps now (2D, 3D and full-screen; a loaded shader's go with it).
    [[nodiscard]] std::size_t PipelineCount() const noexcept;
    // Why the device has no fallback for this slot of the view's textures (render's ShaderAbi.hpp, kViewTextures); nullopt
    // when it has one. Without it a draw whose shader reads that slot is skipped and counted; the others are drawn.
    [[nodiscard]] std::optional<std::string_view> ViewFallbackRefused(std::uint32_t slot) const noexcept;
    // The depth of each layer of the view's depth fallback in this slot (the shadows', the point shadows'; its one texel
    // each, from 0 to 1), read back from the GPU; nullopt and why when it cannot be (no fallback, not a depth one, a depth
    // format this does not read). For the tests (v8-arch-gyo2-d3d12-pipeline T3: every point shadow face is far).
    [[nodiscard]] std::optional<std::vector<double>> ReadViewDepthFallback(std::uint32_t slot, std::string& why);
    // Whether the device was made with SDL's GPU validation (what Create was given).
    [[nodiscard]] bool Validation() const noexcept;
    // The GPU driver SDL chose ("vulkan", "direct3d12", "metal").
    [[nodiscard]] const std::string& DriverName() const noexcept;
    // The device's name as its driver says it (SDL_PROP_GPU_DEVICE_NAME_STRING: no fixed form, to print); empty when the
    // driver does not say it.
    [[nodiscard]] const std::string& DeviceName() const noexcept;
    // What KeepComposited did to the window when it was claimed (NotApplicable without a window).
    [[nodiscard]] WindowCompositing Compositing() const noexcept;
    // The last frame Submit or Capture recorded: each pass in a debug group named PassLabel, its CPU time
    // (render-pipeline declaration 15.3), copied; none before the first.
    [[nodiscard]] std::optional<FrameTiming> LastFrameTiming() const;
    // The latest frame seen done on the GPU (its fence looked at, without waiting, twice by each Submit, and by Capture
    // once it waited for its own), between which two looks.
    [[nodiscard]] std::optional<FrameSeenDone> LastFrameSeenDone() const noexcept;
    [[nodiscard]] const std::string& LastError() const noexcept { return lastError_; }

private:
    struct State;
    explicit GPUDevice(std::unique_ptr<State> state);
    std::unique_ptr<State> state_;
    std::string lastError_;
};

} // namespace GYO::Plugins::SDLGPU
