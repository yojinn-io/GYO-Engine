// sdl_gpu's adapter (Design Invariant SDL-1: with ShaderTool.cpp and MetalLayer, the only place of sdl_gpu that includes SDL3/). It
// implements GPUDevice (../../GPUDevice.hpp): the device, the window's swapchain, the textures (render targets among
// them) and meshes keyed by render's ids, the passes' pipelines and the frame (uploads in one copy pass, then one
// render pass per pass of RenderCommands, in their order, each on its target). Shapes follow SDL's own GPU examples and Dear ImGui's SDL_GPU backend
// (imgui_impl_sdlgpu3.cpp): one transfer buffer cycled each frame, vertex, index and instance buffers grown to the
// frame's need, the scissor per draw; the 3D pass's depth texture as SDL's examples make one (a depth target cleared by its pass's
// load op, made again when the target's size changes). Each pass is recorded in a debug group named by PassLabel, its
// recording timed on the CPU, and each frame handed to the GPU with a fence, looked at later without waiting, for the
// frame seen done on the GPU (render-pipeline declaration 15, 15.9).
#include "../../GPUDevice.hpp"
#include "MetalLayer.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <cstring>
#include <optional>
#include <span>
#include <string>
#include <type_traits>
#include <unordered_map>
#include <utility>
#include <variant>
#include <vector>

#include "engine/base/Assert.hpp"
#include "engine/math/linear/Matrix4.hpp"
#include "engine/render/ShaderAbi.hpp"
#include "engine/math/scalar/ColorSpace.hpp"
#include "plugins/sdl/Log.hpp"

#include "../../EmbeddedShaders.hpp"
#include "../../FrameDraws.hpp"
#include "../../FramesInFlight.hpp"
#include "../../PassLabels.hpp"
#include "../../PresentModes.hpp"
#include "../../Validation.hpp"

namespace GYO::Plugins::SDLGPU {

namespace M = Engine::Math;
namespace R = Engine::Render;
namespace Abi = Engine::Render::ShaderAbi;

namespace {

void RequireMainThread() { GYO_ASSERT(SDL_IsMainThread() && "sdl_gpu's adapter is called on the main thread only (SDL-4)"); }

std::string SDLError(const char* step) {
    const char* text = SDL_GetError();
    return std::string(step) + ": " + (text != nullptr && *text != '\0' ? text : "(SDL gave no text)");
}

SDL_GPUShaderFormat SDLFormat(const ShaderFormat format) noexcept {
    switch (format) {
    case ShaderFormat::Spirv: return SDL_GPU_SHADERFORMAT_SPIRV;
    case ShaderFormat::Dxil: return SDL_GPU_SHADERFORMAT_DXIL;
    case ShaderFormat::Metallib: return SDL_GPU_SHADERFORMAT_METALLIB;
    }
    return SDL_GPU_SHADERFORMAT_INVALID;
}

SDL_GPUShaderFormat FormatsOf(const EmbeddedShader& shader) noexcept {
    SDL_GPUShaderFormat formats = SDL_GPU_SHADERFORMAT_INVALID;
    for (const CompiledShader& compiled : shader.compiled) formats |= SDLFormat(compiled.format);
    return formats;
}

// A shader's counts as render's ABI rules take them (ShaderAbi.hpp's MaterialMisfit, FullscreenMisfit).
R::ShaderResourceCounts CountsOf(const EmbeddedShader& shader) noexcept {
    return R::ShaderResourceCounts{.samplers = shader.resources.samplers,
                                   .storageTextures = shader.resources.storageTextures,
                                   .storageBuffers = shader.resources.storageBuffers,
                                   .uniformBuffers = shader.resources.uniformBuffers,
                                   .viewTextures = shader.resources.viewTextures};
}

// render's ShaderCodeFormat and EmbeddedShaders.hpp's ShaderFormat name the same formats.
ShaderFormat FormatOf(const R::ShaderCodeFormat format) noexcept {
    switch (format) {
    case R::ShaderCodeFormat::Spirv: return ShaderFormat::Spirv;
    case R::ShaderCodeFormat::Dxil: return ShaderFormat::Dxil;
    case R::ShaderCodeFormat::Metallib: return ShaderFormat::Metallib;
    }
    return ShaderFormat::Spirv;
}

// Offsets inside the transfer buffer: D3D12 places texture copies on 512 bytes. Sums are 64-bit; a frame's uploads
// past what one transfer buffer can hold (4 GiB) fail the frame.
constexpr std::uint64_t kPlacement = 512;
constexpr std::uint64_t kMaxFrameBytes = 0xFFFFFFFFULL;
std::uint64_t AlignUp(const std::uint64_t value) noexcept { return (value + kPlacement - 1) / kPlacement * kPlacement; }

// SDL 3.4.0's D3D12 upload copies a texture's rows to rows of 256 bytes' alignment when they are not aligned (a block
// format's level under 64 pixels wide, any level of 1 or 2 rows): it reads every row but the last at the aligned length
// from where the row starts, and counts rows in pixels for a block format too (src/gpu/d3d12/SDL_gpu_d3d12.c:5992-5998;
// the last row is cut at the transfer buffer's end). SDL 3.4.22 copies each row at its own length, in block rows
// (D3D12_UploadToTexture), so on it the reach is only a margin. Where such a copy of rows rows of rowBytes, at offset,
// may read up to: the transfer buffer reaches there.
constexpr std::uint64_t kD3d12RowAlignment = 256;
std::uint64_t D3d12UploadReach(const std::uint64_t offset, const std::uint64_t rowBytes, const std::uint32_t rows) noexcept {
    if (rows < 2) return offset;
    const std::uint64_t aligned = (rowBytes + kD3d12RowAlignment - 1) / kD3d12RowAlignment * kD3d12RowAlignment;
    return offset + (rows - 2) * rowBytes + aligned;
}

// A buffer size for need (at most kMaxFrameBytes): powers of two from 4 KiB, so a buffer grows seldom.
std::uint32_t GrowTo(const std::uint64_t need) noexcept {
    std::uint64_t size = 4096;
    while (size < need) size *= 2;
    return static_cast<std::uint32_t>(std::min(size, kMaxFrameBytes));
}

// A cube's faces, its layers in SDL_GPU (SDL_gpu.h:923-927).
constexpr std::uint32_t kCubeFaces = R::TextureFaces(R::TextureShape::Cube);
// The layers of the view's shadows' and point shadows' fallbacks: every layer an Array target holds and every whole
// cube a CubeArray target holds, so a light's layer or cube reads far wherever it is (out of a texture's layers a
// sample is not defined: Metal's reads 0, shadowed).
constexpr std::uint32_t kFallbackShadowLayers = R::kMaxTargetLayers;
constexpr std::uint32_t kFallbackPointShadowLayers = R::kMaxTargetLayers / kCubeFaces * kCubeFaces;

// SDL's format of a render format (SDL_gpu.h:767, :824).
SDL_GPUTextureFormat SDLTextureFormat(const R::TextureFormat format) noexcept {
    switch (format) {
    case R::TextureFormat::Rgba8Unorm: return SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
    case R::TextureFormat::Rgba8UnormSrgb: return SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM_SRGB;
    case R::TextureFormat::Bc7RgbaUnorm: return SDL_GPU_TEXTUREFORMAT_BC7_RGBA_UNORM;
    case R::TextureFormat::Bc7RgbaUnormSrgb: return SDL_GPU_TEXTUREFORMAT_BC7_RGBA_UNORM_SRGB;
    case R::TextureFormat::Bc5RgUnorm: return SDL_GPU_TEXTUREFORMAT_BC5_RG_UNORM;
    case R::TextureFormat::Rgba16Float: return SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT;
    }
    return SDL_GPU_TEXTUREFORMAT_INVALID;
}

// SDL's format of a render target's format: a Depth target's is the device's depth format.
SDL_GPUTextureFormat SDLTargetFormat(const R::RenderTargetFormat format, const SDL_GPUTextureFormat depthFormat) noexcept {
    switch (format) {
    case R::RenderTargetFormat::Rgba8Unorm: return SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
    case R::RenderTargetFormat::Depth: return depthFormat;
    case R::RenderTargetFormat::Rgba16Float: return SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT;
    case R::RenderTargetFormat::Rgb10a2Unorm: return SDL_GPU_TEXTUREFORMAT_R10G10B10A2_UNORM;
    case R::RenderTargetFormat::R16Float: return SDL_GPU_TEXTUREFORMAT_R16_FLOAT;
    case R::RenderTargetFormat::Rg16Float: return SDL_GPU_TEXTUREFORMAT_R16G16_FLOAT;
    }
    return SDL_GPU_TEXTUREFORMAT_INVALID;
}

// SDL's sample count of a render target's samples (1, 2, 4 or 8: RenderTextures::CreateTarget asserts it).
SDL_GPUSampleCount SDLSampleCount(const std::uint32_t samples) noexcept {
    switch (samples) {
    case 2: return SDL_GPU_SAMPLECOUNT_2;
    case 4: return SDL_GPU_SAMPLECOUNT_4;
    case 8: return SDL_GPU_SAMPLECOUNT_8;
    default: return SDL_GPU_SAMPLECOUNT_1;
    }
}

// A clear colour on a target whose colours are space's (render's ColourSpace, RenderTextures.hpp): the bytes / 255,
// or on a linear target the light they stand for (decoded; alpha as it is).
SDL_FColor ClearColour(const R::Color8 c, const R::ColourSpace space) noexcept {
    const auto unit = [](const std::uint8_t byte) { return static_cast<float>(byte) / 255.0F; };
    if (space == R::ColourSpace::Encoded) return SDL_FColor{unit(c.r), unit(c.g), unit(c.b), unit(c.a)};
    using Engine::Math::DecodeSrgb;
    return SDL_FColor{DecodeSrgb(unit(c.r)), DecodeSrgb(unit(c.g)), DecodeSrgb(unit(c.b)), unit(c.a)};
}

template <class... F>
struct Overloaded : F... {
    using F::operator()...;
};
template <class... F>
Overloaded(F...) -> Overloaded<F...>;

// A 3D pass's depth texture for one colour target, made again when the target's size changes.
struct Depth {
    SDL_GPUTexture* texture = nullptr;
    R::TargetSize size{};
    SDL_GPUSampleCount samples = SDL_GPU_SAMPLECOUNT_1;
};

// A texture of render's asks made from pixels.
struct GPUTexture {
    SDL_GPUTexture* texture = nullptr;
    R::TextureFilter filter = R::TextureFilter::Linear;
    // Its texels sample as linear light (render's SampledAsLinear), else as bytes.
    bool linear = false;
    std::uint32_t width = 0;
    std::uint32_t height = 0;
    // A cube (render's TextureShape::Cube): sampled by a direction, as a view's environment or a pass's sky alone.
    bool cube = false;
};

// A render target of render's asks (render-pipeline declaration sections 13 and 14.11): its texture made, and made
// again, at the size each TextureTargetSize ask gives (render decides the sizes).
struct GPUTarget {
    SDL_GPUTexture* texture = nullptr;
    R::TextureFilter filter = R::TextureFilter::Linear;
    SDL_GPUTextureFormat format = SDL_GPU_TEXTUREFORMAT_INVALID;
    // The texture's size (or the size SDL refused: no texture until the next size ask).
    R::TargetSize size{};
    // Its id (render's).
    std::uint32_t id = 0;
    // Drawn on by a frame handed to the GPU since it was made or made again (as RenderTextures's picture): on any layer
    // (picture; a draw sampling it in a frame that did not draw it, without one, is skipped and counted) and on each
    // (layerPictures, by layer: a layer without one is cleared by the first pass of a frame on it, to transparent black
    // when it has no clear, a Depth target to 1).
    bool picture = false;
    std::vector<bool> layerPictures;
    // A Depth target (the device's depth format): drawn on by depth-only passes and as a 3D pass's depth.
    bool isDepth = false;
    // How its pictures are laid out (render's TargetShape) and its layers (a plane's 1). An Array or CubeArray target (a
    // Depth target) is not drawn on as depth by SDL_GPU 3.4 on every backend: it makes no 2D array a depth target
    // (SDL_gpu.c:1346-1348), and its Direct3D 12 backend makes each layer's depth view of a cube array without its slice
    // (SDL_gpu_d3d12.c:3598-3602: every layer drawn would land on the first; #538). So its texture is only sampled (a 2D
    // array, a cube array), and a depth-only pass draws on a 2D depth of the same size (its scratch) and copies it into
    // its layer (RecordPassDepth). Glue of this adapter alone: the data side and the shaders see one array (C
    // declaration 2.3 point 8, 3.3 point 3); it goes once SDL draws on a layer of each as a depth target.
    R::TargetShape shape = R::TargetShape::Plane;
    std::uint32_t layers = 1;
    // What its colours stand for (render's ColourSpaceOf) and whether it samples as linear light (SampledAsLinear).
    R::ColourSpace space = R::ColourSpace::Encoded;
    bool linear = false;
    // The samples its description asks for (render's RenderTargetDesc::samples) and the ones its texture has: the most
    // the device takes for its format up to them (SDL_GPUTextureSupportsSampleCount; fewer is counted, FrameTally).
    SDL_GPUSampleCount askedSamples = SDL_GPU_SAMPLECOUNT_1;
    SDL_GPUSampleCount samples = SDL_GPU_SAMPLECOUNT_1;
    // A colour target's own depth for its 3D passes (none for a Depth target).
    Depth depth;
    // An Array target's scratch depth: what its depth-only passes draw on before the copy into a layer.
    Depth scratch;
    // The levels its description asks for (render's RenderTargetDesc::levels) and the ones its texture has: as many up
    // to them as its size has (TextureMaxLevels; a target following another's size is sized by the data side).
    std::uint32_t askedLevels = 1;
    std::uint32_t levels = 1;
    // A compute pass may write it (render's RenderTargetDesc::storage: SDL's COMPUTE_STORAGE_WRITE usage).
    bool storage = false;

    // Its pictures are layers (an Array or a CubeArray target), drawn through its scratch depth.
    [[nodiscard]] bool Layered() const noexcept { return shape != R::TargetShape::Plane; }
};

// One of the view's textures where a pass has none (render's ShaderAbi.hpp, kViewTextures; C declaration 1.2 point 1),
// one texel (MakeViewFallbacks), or why the device has none of it.
struct ViewFallback {
    SDL_GPUTexture* texture = nullptr;
    std::string refused = "not made yet";
};

// A sampled texture: a texture's, a target's or the white one.
struct Sampled {
    SDL_GPUTexture* texture = nullptr;
    R::TextureFilter filter = R::TextureFilter::Linear;
    // Its texels are linear light (else bytes).
    bool linear = false;
    // A target's shape (an Array target's, a shader samples as an array; a CubeArray target's, as an array of cubes by
    // a direction).
    R::TargetShape shape = R::TargetShape::Plane;
    // A cube texture's (sampled by a direction: a view's environment, a pass's sky).
    bool cube = false;
    // One picture a draw, a material or a pass samples by its coordinates.
    [[nodiscard]] bool Plane() const noexcept { return shape == R::TargetShape::Plane && !cube; }
};

struct Pipeline {
    SDL_GPUTextureFormat format = SDL_GPU_TEXTUREFORMAT_INVALID;
    R::ColourSpace space = R::ColourSpace::Encoded;
    R::BlendMode blend = R::BlendMode::Alpha;
    SDL_GPUSampleCount samples = SDL_GPU_SAMPLECOUNT_1;
    SDL_GPUGraphicsPipeline* pipeline = nullptr;
};

// The colour a mesh pipeline puts on its target: the fragment shader (the draw's material's, picked by the target's
// colour space), the target's format and the draw's blend. A depth-only pass has none.
struct MeshColour {
    const EmbeddedShader* fragment = nullptr;
    SDL_GPUTextureFormat format = SDL_GPU_TEXTUREFORMAT_INVALID;
    R::BlendMode blend = R::BlendMode::Opaque;

    friend bool operator==(const MeshColour&, const MeshColour&) = default;
};

// A mesh pipeline (a 3D pass's, or a depth-only pass's: no colour) and its key. depthWrite is false whenever depthTest
// is (a draw that does not test writes no depth). vertex: the material's own vertex stage (E declaration E.3.3 point
// 6); nullptr: the Engine's (mesh3d.vert, depth.vert for a depth-only pass; mesh3d_dither.vert for either when it
// dithers). dither: the draw crossfades (MeshDraw::crossfade), the Engine's stages its dithered ones (a depth-only
// pass's fragment stage depth_dither.frag). samples: its targets' (colour and depth take the same). clipDepth: its
// pass's.
struct Pipeline3D {
    std::optional<MeshColour> colour;
    const EmbeddedShader* vertex = nullptr;
    bool dither = false;
    // A TAA camera's prepass's (PrepassMotion): the format of the motion target after the normal target (INVALID: the
    // motion is colour's own target, or there is none), and whether its vertex stage is the Engine's motion one, which
    // reads the frame before at vertex buffer slots 2 and 3.
    SDL_GPUTextureFormat secondFormat = SDL_GPU_TEXTUREFORMAT_INVALID;
    bool motionVertex = false;
    SDL_GPUSampleCount samples = SDL_GPU_SAMPLECOUNT_1;
    bool depthTest = true;
    bool depthWrite = true;
    R::CullMode cull = R::CullMode::None;
    bool clipDepth = false;
    SDL_GPUGraphicsPipeline* pipeline = nullptr;
};

// A TAA camera's prepass's motion (render's PassDepth::motion), for RecordMeshes: its target's format, whether the
// normal target is before it (colour target 0, the motion 1) or not (the motion 0), where the frame before's vertices
// and instances start in the frame's buffers (PassGeometry: right after the pass's own), and its fragment uniform.
struct DepthMotion {
    SDL_GPUTextureFormat format = SDL_GPU_TEXTUREFORMAT_INVALID;
    bool normals = false;
    std::uint32_t previousVertexBase = 0;
    std::uint32_t previousInstanceBase = 0;
    Abi::PrepassMotionUniform uniform{};
};

// A full-screen pass's pipeline and its key: its fragment shader, the target's format and samples and the pass's blend,
// and the formats of its other targets (PassFullscreen::moreTargets, written opaque).
struct PipelineFullscreen {
    const EmbeddedShader* shader = nullptr;
    SDL_GPUTextureFormat format = SDL_GPU_TEXTUREFORMAT_INVALID;
    R::BlendMode blend = R::BlendMode::Opaque;
    SDL_GPUSampleCount samples = SDL_GPU_SAMPLECOUNT_1;
    std::vector<SDL_GPUTextureFormat> moreFormats;
    SDL_GPUGraphicsPipeline* pipeline = nullptr;
};

// A compute pass's pipeline and its key: its compute shader.
struct PipelineCompute {
    const EmbeddedShader* shader = nullptr;
    SDL_GPUComputePipeline* pipeline = nullptr;
};

// A mesh of render's asks: its vertices and indices in buffers of their own.
struct GPUMesh {
    SDL_GPUBuffer* vertices = nullptr;
    SDL_GPUBuffer* indices = nullptr;
    std::uint32_t indexCount = 0;
};

// The depth formats of 3D passes and Depth targets, the first the device supports as a depth target that is also sampled
// taken (SDL guarantees D16 for both, SDL_gpu.h:703,747; Bevy's is Depth32Float).
constexpr SDL_GPUTextureFormat kDepthFormats[] = {SDL_GPU_TEXTUREFORMAT_D32_FLOAT, SDL_GPU_TEXTUREFORMAT_D24_UNORM,
                                                  SDL_GPU_TEXTUREFORMAT_D16_UNORM};

// The bytes of a pass's own vertices and indices (Pass2D, Pass3D, PassDepth), and of its instances (Pass3D, PassDepth);
// a full-screen pass has none. A TAA camera's prepass (PassDepth::motion) also has the frame before's vertices and
// instances (PassDepth::previousVertices, previousInstances), placed right after its own of each kind.
struct PassGeometry {
    const std::uint8_t* vertices = nullptr;
    std::uint64_t vertexBytes = 0;
    const std::uint8_t* indices = nullptr;
    std::uint64_t indexBytes = 0;
    const std::uint8_t* instances = nullptr;
    std::uint64_t instanceBytes = 0;
    const std::uint8_t* previousVertices = nullptr;
    std::uint64_t previousVertexBytes = 0;
    const std::uint8_t* previousInstances = nullptr;
    std::uint64_t previousInstanceBytes = 0;

    // All of each kind the pass places.
    [[nodiscard]] std::uint64_t AllVertexBytes() const noexcept { return vertexBytes + previousVertexBytes; }
    [[nodiscard]] std::uint64_t AllInstanceBytes() const noexcept { return instanceBytes + previousInstanceBytes; }
};

PassGeometry BytesOf(const R::MeshGeometry& g) {
    return PassGeometry{reinterpret_cast<const std::uint8_t*>(g.vertices.data()), g.vertices.size() * sizeof(R::Vertex3D),
                        reinterpret_cast<const std::uint8_t*>(g.indices.data()), g.indices.size() * sizeof(std::uint32_t),
                        reinterpret_cast<const std::uint8_t*>(g.instances.data()), g.instances.size() * sizeof(R::Instance3D)};
}

PassGeometry GeometryOf(const R::RenderPass& pass) {
    return std::visit(Overloaded{
                          [](const R::Pass2D& p) {
                              return PassGeometry{reinterpret_cast<const std::uint8_t*>(p.vertices.data()), p.vertices.size() * sizeof(R::Vertex2D),
                                                  reinterpret_cast<const std::uint8_t*>(p.indices.data()), p.indices.size() * sizeof(std::uint32_t)};
                          },
                          [](const R::Pass3D& p) { return BytesOf(p); },
                          [](const R::PassDepth& p) {
                              PassGeometry g = BytesOf(p);
                              if (p.motion) {
                                  g.previousVertices = reinterpret_cast<const std::uint8_t*>(p.previousVertices.data());
                                  g.previousVertexBytes = p.previousVertices.size() * sizeof(R::Vertex3D);
                                  g.previousInstances = reinterpret_cast<const std::uint8_t*>(p.previousInstances.data());
                                  g.previousInstanceBytes = p.previousInstances.size() * sizeof(R::Instance3D);
                              }
                              return g;
                          },
                          // One triangle of no vertex input.
                          [](const R::PassFullscreen&) { return PassGeometry{}; },
                          [](const R::PassResolve&) { return PassGeometry{}; },
                          [](const R::PassCompute&) { return PassGeometry{}; },
                      },
                      pass);
}

// One chunk of the frame's uploads, at its offset in the transfer buffer.
struct Upload {
    std::uint64_t offset = 0;
    const std::uint8_t* bytes = nullptr;
    std::uint64_t size = 0;
};

SDL_GPUShader* MakeShader(SDL_GPUDevice* device, const EmbeddedShader& shader, std::string& error) {
    GYO_ASSERT(shader.stage != ShaderStage::Compute && "a compute shader is made as a compute pipeline (MakeComputePipeline)");
    const SDL_GPUShaderFormat available = SDL_GetGPUShaderFormats(device);
    for (const CompiledShader& compiled : shader.compiled) {
        if ((available & SDLFormat(compiled.format)) == 0) continue;
        const std::string entry(compiled.entryPoint);
        SDL_GPUShaderCreateInfo info{};
        info.code = compiled.code.data();
        info.code_size = compiled.code.size();
        info.entrypoint = entry.c_str();
        info.format = SDLFormat(compiled.format);
        info.stage = shader.stage == ShaderStage::Vertex ? SDL_GPU_SHADERSTAGE_VERTEX : SDL_GPU_SHADERSTAGE_FRAGMENT;
        info.num_samplers = shader.resources.samplers;
        info.num_storage_textures = shader.resources.storageTextures;
        info.num_storage_buffers = shader.resources.storageBuffers;
        info.num_uniform_buffers = shader.resources.uniformBuffers;
        SDL_GPUShader* made = SDL_CreateGPUShader(device, &info);
        if (made == nullptr) error = SDLError("SDL_CreateGPUShader");
        return made;
    }
    error = std::string("no compiled form of ") + std::string(shader.name) + " for this device's driver";
    return nullptr;
}

// A compute shader's pipeline (SDL_gpu.h's SDL_GPUComputePipelineCreateInfo: its resources and thread counts as the
// shader tool reflected them); nullptr when the device's driver takes none of its compiled forms or SDL refuses.
SDL_GPUComputePipeline* MakeComputePipeline(SDL_GPUDevice* device, const EmbeddedShader& shader, std::string& error) {
    GYO_ASSERT(shader.stage == ShaderStage::Compute && "a compute pipeline of a compute shader");
    const SDL_GPUShaderFormat available = SDL_GetGPUShaderFormats(device);
    for (const CompiledShader& compiled : shader.compiled) {
        if ((available & SDLFormat(compiled.format)) == 0) continue;
        const std::string entry(compiled.entryPoint);
        SDL_GPUComputePipelineCreateInfo info{};
        info.code = compiled.code.data();
        info.code_size = compiled.code.size();
        info.entrypoint = entry.c_str();
        info.format = SDLFormat(compiled.format);
        info.num_samplers = shader.resources.samplers;
        info.num_readonly_storage_textures = shader.resources.storageTextures;
        info.num_readonly_storage_buffers = shader.resources.storageBuffers;
        info.num_readwrite_storage_textures = shader.resources.readWriteStorageTextures;
        info.num_readwrite_storage_buffers = shader.resources.readWriteStorageBuffers;
        info.num_uniform_buffers = shader.resources.uniformBuffers;
        info.threadcount_x = shader.resources.threadsX;
        info.threadcount_y = shader.resources.threadsY;
        info.threadcount_z = shader.resources.threadsZ;
        SDL_GPUComputePipeline* made = SDL_CreateGPUComputePipeline(device, &info);
        if (made == nullptr) error = SDLError("SDL_CreateGPUComputePipeline");
        return made;
    }
    error = std::string("no compiled form of ") + std::string(shader.name) + " for this device's driver";
    return nullptr;
}

// A texture's sampler: Linear also between levels (trilinear), Nearest the nearest level; every level may be taken (the
// LOD clamped at kNoLodClamp, as Bevy's ImageSamplerDescriptor::lod_max_clamp, bevy_image/src/image.rs:902: the default
// of 0 would keep to level 0).
constexpr float kNoLodClamp = 32.0F;
SDL_GPUSampler* MakeSampler(SDL_GPUDevice* device, const SDL_GPUFilter filter) {
    SDL_GPUSamplerCreateInfo info{};
    info.min_filter = filter;
    info.mag_filter = filter;
    info.mipmap_mode = filter == SDL_GPU_FILTER_LINEAR ? SDL_GPU_SAMPLERMIPMAPMODE_LINEAR : SDL_GPU_SAMPLERMIPMAPMODE_NEAREST;
    info.max_lod = kNoLodClamp;
    info.address_mode_u = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
    info.address_mode_v = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
    info.address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
    return SDL_CreateGPUSampler(device, &info);
}

// The shadows' sampler (render's ShaderAbi.hpp, kViewShadowsTexture): depth comparison LESS_OR_EQUAL (1 where the
// reference is no farther than the stored depth: GYO's depth is 0 near, 1 far, where Bevy's reverse-Z compares
// GreaterEqual, bevy_pbr/src/render/light.rs:253-271), linear between texels (the GPU's 2x2 filter), clamped.
SDL_GPUSampler* MakeComparisonSampler(SDL_GPUDevice* device) {
    SDL_GPUSamplerCreateInfo info{};
    info.min_filter = SDL_GPU_FILTER_LINEAR;
    info.mag_filter = SDL_GPU_FILTER_LINEAR;
    info.mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_NEAREST;
    info.address_mode_u = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
    info.address_mode_v = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
    info.address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
    info.compare_op = SDL_GPU_COMPAREOP_LESS_OR_EQUAL;
    info.enable_compare = true;
    return SDL_CreateGPUSampler(device, &info);
}

// A pass's debug group on the command buffer (a capture tool shows its name), around the pass's render passes and
// outside them (Metal scopes a group pushed inside a pass to that pass, SDL_gpu.h:2977-2980); counted in the frame's
// timing.
class DebugGroup final {
public:
    DebugGroup(SDL_GPUCommandBuffer* cmd, const std::string& name, std::uint64_t& count) : cmd_(cmd) {
        SDL_PushGPUDebugGroup(cmd_, name.c_str());
        ++count;
    }
    ~DebugGroup() { SDL_PopGPUDebugGroup(cmd_); }
    DebugGroup(const DebugGroup&) = delete;
    DebugGroup& operator=(const DebugGroup&) = delete;

private:
    SDL_GPUCommandBuffer* cmd_;
};

} // namespace

struct GPUDevice::State {
    SDL_GPUDevice* device = nullptr;
    SDL_Window* window = nullptr;
    bool videoStarted = false;
    // What SDL_CreateGPUDevice was asked for (SDL tells no more: without a validation layer it only warns).
    bool validation = false;
    std::string driver;
    std::string deviceName;
    // What KeepComposited did to the window's Metal layer when the window was claimed.
    WindowCompositing compositing = WindowCompositing::NotApplicable;
    // SDL claims the window with VSYNC (SDL_ClaimWindowForGPUDevice).
    SwapchainPresentMode presentMode = SwapchainPresentMode::Vsync;
    SDL_GPUShader* vertex = nullptr;
    SDL_GPUShader* fragment = nullptr;
    // The 2D pass's fragment stage on a target whose colours are linear light (render's ColourSpace::Linear,
    // ShaderAbi.hpp's kPass2DLinearFragmentSource; a 3D draw's is its material's).
    SDL_GPUShader* fragmentLinear = nullptr;
    SDL_GPUShader* meshVertex = nullptr;
    SDL_GPUShader* depthVertex = nullptr;
    SDL_GPUShader* depthFragment = nullptr;
    SDL_GPUShader* fullscreenVertex = nullptr;
    // The prepass's fragment stage on a depth-only pass with a normal target (ShaderAbi.hpp's
    // kPrepassNormalFragmentSource), made the first time a pass draws normals (MadeShaderOf).
    const EmbeddedShader* prepassNormal = nullptr;
    // The dithered variants of the Engine's mesh stages for a draw that crossfades (ShaderAbi.hpp's crossfade section):
    // the vertex stage of a draw without a material's own (3D and depth-only alike), the depth-only pass's fragment
    // stage and the normal prepass's; made the first time a draw crossfades (MadeShaderOf).
    const EmbeddedShader* meshVertexDither = nullptr;
    const EmbeddedShader* depthFragmentDither = nullptr;
    const EmbeddedShader* prepassNormalDither = nullptr;
    // A TAA camera's prepass's stages (ShaderAbi.hpp's motion prepass section): the Engine's motion vertex stage and its
    // dithered variant, and the motion fragment stages by PrepassMotionFragmentSource's index (normals 4, static 2,
    // dither 1); made the first time a pass draws motion (MadeShaderOf).
    const EmbeddedShader* prepassMotionVertex = nullptr;
    const EmbeddedShader* prepassMotionVertexDither = nullptr;
    std::array<const EmbeddedShader*, 8> prepassMotionFragments{};
    // The sky's stages (ShaderAbi.hpp's kSkybox*), made the first time a pass draws a sky (MadeShaderOf).
    const EmbeddedShader* skyboxVertex = nullptr;
    const EmbeddedShader* skyboxFragment = nullptr;
    const EmbeddedShader* skyboxLinearFragment = nullptr;
    // A game shader's variant the render World handed over (RenderShaders::Loaded, render-pipeline declaration 18.3
    // point 4): its code copied and seen as an EmbeddedShader, kept by its id until RenderShaders lets go of the id
    // (its id then stands for nothing) or another World draws (ForgetShaders).
    struct LoadedShader {
        std::string name;
        std::vector<std::vector<std::uint8_t>> code;
        std::vector<std::string> entryPoints;
        std::vector<CompiledShader> compiled;
        EmbeddedShader view;
    };
    std::unordered_map<std::uint32_t, std::unique_ptr<LoadedShader>> loaded;
    // While a frame is recorded (DrawFrame): its shader table (the render World's RenderShaders) and, by id, the shader
    // each stands for (nullptr: none, or a name the device does not carry), resolved once at the frame's start.
    const R::RenderShaders* shaders = nullptr;
    std::vector<const EmbeddedShader*> frameShaders;
    // The shaders of full-screen passes and materials (their fragment stages, and the vertex stages materials have of
    // their own), made the first time a pass names them. A built-in one is kept by its shader (its name), never by a
    // World's id; a loaded one goes with it (ReleaseLoaded).
    std::unordered_map<const EmbeddedShader*, SDL_GPUShader*> madeShaders;
    std::vector<PipelineFullscreen> pipelinesFullscreen;
    // The sky's pipelines (PipelineSkyboxFor), by its fragment stage (of the target's colour space), format and samples.
    std::vector<PipelineFullscreen> pipelinesSkybox;
    // The compute passes' pipelines, by their shader (built in: kept until the device goes).
    std::vector<PipelineCompute> pipelinesCompute;
    SDL_GPUSampler* linear = nullptr;
    SDL_GPUSampler* nearest = nullptr;
    SDL_GPUSampler* comparison = nullptr;
    GPUTexture white;
    // The view's textures where a pass has none (render's ShaderAbi.hpp, kViewTextures; C declaration 1.2 point 1), each
    // made apart (MakeViewFallbacks): an array and a cube array of 1x1 layers, as many as a target holds
    // (kFallbackShadowLayers, kFallbackPointShadowLayers), all far (lit), and a black cube (no environment light, its two
    // slots); the white texture stands for no ambient occlusion.
    ViewFallback fallbackShadows;
    ViewFallback fallbackPointShadows;
    ViewFallback fallbackEnvironment;
    // The ambient occlusion's: the white texture (Create sets it once that is made).
    ViewFallback whiteFallback;
    std::unordered_map<std::uint32_t, GPUTexture> textures;
    std::unordered_map<std::uint32_t, GPUTarget> targets;
    // The targets the frame being recorded drew on (until it is handed to the GPU).
    FrameDraws frameDraws;
    std::vector<Pipeline> pipelines;
    std::unordered_map<std::uint32_t, GPUMesh> meshes;
    std::vector<Pipeline3D> pipelines3d;
    // The 3D passes' depth format, and the depth texture of the main target (each render target has its own).
    SDL_GPUTextureFormat depthFormat = SDL_GPU_TEXTUREFORMAT_INVALID;
    Depth depth;
    SDL_GPUTransferBuffer* transfer = nullptr;
    std::uint32_t transferSize = 0;
    SDL_GPUBuffer* vertices = nullptr;
    std::uint32_t verticesSize = 0;
    SDL_GPUBuffer* indices = nullptr;
    std::uint32_t indicesSize = 0;
    // The 3D passes' instances of the frame (Instance3D, read per instance).
    SDL_GPUBuffer* instances = nullptr;
    std::uint32_t instancesSize = 0;
    // The lights of the frame's 3D passes that have a lit draw (render-pipeline declaration 19.3 point 6; ShaderAbi.hpp's
    // GpuView and GpuPointLight): two storage buffers per such pass, the k-th such pass of a frame in the k-th
    // pair, grown as needed and written once a frame (cycled). SDL binds a storage buffer whole (no offset), so each
    // pass has its own.
    struct LightBuffers {
        SDL_GPUBuffer* view = nullptr;
        std::uint32_t viewSize = 0;
        SDL_GPUBuffer* points = nullptr;
        std::uint32_t pointsSize = 0;
    };
    std::vector<LightBuffers> lightBuffers;
    // While a frame is recorded: the pair of lightBuffers each pass of its commands reads (kNoLights: no lit draw).
    static constexpr std::size_t kNoLights = static_cast<std::size_t>(-1);
    std::vector<std::size_t> frameLights;
    // The visibility ranges of the frame's 3D passes that have a draw whose vertex stage reads them (E declaration
    // E.3.3 point 5; ShaderAbi.hpp's kMeshVisibilityRangesSlot): one storage buffer per such pass, as lightBuffers.
    struct RangesBuffer {
        SDL_GPUBuffer* buffer = nullptr;
        std::uint32_t size = 0;
    };
    std::vector<RangesBuffer> rangeBuffers;
    // While a frame is recorded: the rangeBuffers each pass of its commands reads (kNoRanges: none reads them).
    static constexpr std::size_t kNoRanges = static_cast<std::size_t>(-1);
    std::vector<std::size_t> frameRanges;
    // The frames recorded (Submit and Capture), and the last one's timing (render-pipeline declaration 15.3): begun
    // over the one before each frame (its storage kept).
    std::uint64_t framesRecorded = 0;
    FrameTiming timing;
    // The frames handed to the GPU whose fence was not seen signaled yet, and the latest seen done (FramesInFlight.hpp).
    // A fence SDL cannot query (SDL_QueryGPUFence is false on an error too, a lost device) stays until the device goes;
    // a lost device also fails the submissions, so no fence is added after it.
    FramesInFlight<SDL_GPUFence*> inFlight;

    ~State() {
        if (device != nullptr) {
            inFlight.Clear([this](SDL_GPUFence* fence) { SDL_ReleaseGPUFence(device, fence); });
            for (auto& [id, t] : textures) SDL_ReleaseGPUTexture(device, t.texture);
            for (auto& [id, t] : targets) ReleaseTarget(t);
            if (white.texture != nullptr) SDL_ReleaseGPUTexture(device, white.texture);
            for (const ViewFallback* fallback : {&fallbackShadows, &fallbackPointShadows, &fallbackEnvironment}) {
                if (fallback->texture != nullptr) SDL_ReleaseGPUTexture(device, fallback->texture);
            }
            for (Pipeline& p : pipelines) SDL_ReleaseGPUGraphicsPipeline(device, p.pipeline);
            for (Pipeline3D& p : pipelines3d) SDL_ReleaseGPUGraphicsPipeline(device, p.pipeline);
            for (PipelineFullscreen& p : pipelinesFullscreen) SDL_ReleaseGPUGraphicsPipeline(device, p.pipeline);
            for (PipelineFullscreen& p : pipelinesSkybox) SDL_ReleaseGPUGraphicsPipeline(device, p.pipeline);
            for (PipelineCompute& p : pipelinesCompute) SDL_ReleaseGPUComputePipeline(device, p.pipeline);
            for (auto& [shader, made] : madeShaders) SDL_ReleaseGPUShader(device, made);
            ReleaseMeshes();
            if (depth.texture != nullptr) SDL_ReleaseGPUTexture(device, depth.texture);
            if (linear != nullptr) SDL_ReleaseGPUSampler(device, linear);
            if (nearest != nullptr) SDL_ReleaseGPUSampler(device, nearest);
            if (comparison != nullptr) SDL_ReleaseGPUSampler(device, comparison);
            if (vertex != nullptr) SDL_ReleaseGPUShader(device, vertex);
            if (fragment != nullptr) SDL_ReleaseGPUShader(device, fragment);
            if (meshVertex != nullptr) SDL_ReleaseGPUShader(device, meshVertex);
            for (SDL_GPUShader* shader : {fragmentLinear, depthVertex, depthFragment, fullscreenVertex}) {
                if (shader != nullptr) SDL_ReleaseGPUShader(device, shader);
            }
            if (transfer != nullptr) SDL_ReleaseGPUTransferBuffer(device, transfer);
            if (vertices != nullptr) SDL_ReleaseGPUBuffer(device, vertices);
            if (indices != nullptr) SDL_ReleaseGPUBuffer(device, indices);
            if (instances != nullptr) SDL_ReleaseGPUBuffer(device, instances);
            for (LightBuffers& l : lightBuffers) {
                if (l.view != nullptr) SDL_ReleaseGPUBuffer(device, l.view);
                if (l.points != nullptr) SDL_ReleaseGPUBuffer(device, l.points);
            }
            for (RangesBuffer& r : rangeBuffers) {
                if (r.buffer != nullptr) SDL_ReleaseGPUBuffer(device, r.buffer);
            }
            if (window != nullptr) SDL_ReleaseWindowFromGPUDevice(device, window);
            SDL_DestroyGPUDevice(device);
        }
        if (videoStarted) SDL_QuitSubSystem(SDL_INIT_VIDEO);
    }

    // The textures a target holds: its own, its depth, its scratch depth (each may be none).
    static std::array<SDL_GPUTexture*, 3> TexturesOf(const GPUTarget& t) noexcept { return {t.texture, t.depth.texture, t.scratch.texture}; }

    // A target's textures, let go now.
    void ReleaseTarget(GPUTarget& t) {
        for (SDL_GPUTexture* texture : TexturesOf(t)) {
            if (texture != nullptr) SDL_ReleaseGPUTexture(device, texture);
        }
        t.texture = nullptr;
        t.depth = Depth{};
        t.scratch = Depth{};
    }

    // What a draw naming id samples: the white texture for TextureId{}, a texture's, a target's; nullopt when it has no
    // GPU texture, or (a target) no picture here: neither drawn by a frame handed to the GPU nor by this frame (a frame
    // the GPU did not get: render-pipeline declaration 14.14).
    std::optional<Sampled> SampledOf(const R::TextureId id) const {
        if (id.value == 0) return Sampled{white.texture, R::TextureFilter::Linear, false};
        if (const auto it = textures.find(id.value); it != textures.end()) {
            return Sampled{it->second.texture, it->second.filter, it->second.linear, R::TargetShape::Plane, it->second.cube};
        }
        if (const auto it = targets.find(id.value);
            it != targets.end() && it->second.texture != nullptr && (it->second.picture || frameDraws.Drew(id.value))) {
            // A Depth target between its texels: the nearest (RenderTargetFormat::Depth).
            return Sampled{it->second.texture, it->second.isDepth ? R::TextureFilter::Nearest : it->second.filter, it->second.linear, it->second.shape};
        }
        return std::nullopt;
    }

    void ReleaseMeshes() {
        for (auto& [id, m] : meshes) {
            SDL_ReleaseGPUBuffer(device, m.vertices);
            SDL_ReleaseGPUBuffer(device, m.indices);
        }
        meshes.clear();
    }

    // The colour target of a pipeline: the format, and the blend of a BlendMode (render.zh-Hant.md section 2).
    static SDL_GPUColorTargetDescription ColorTarget(const SDL_GPUTextureFormat format, const R::BlendMode blend) {
        SDL_GPUColorTargetDescription target{};
        target.format = format;
        if (blend == R::BlendMode::Alpha) {
            target.blend_state.enable_blend = true;
            target.blend_state.src_color_blendfactor = SDL_GPU_BLENDFACTOR_SRC_ALPHA;
            target.blend_state.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
            target.blend_state.color_blend_op = SDL_GPU_BLENDOP_ADD;
            target.blend_state.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
            target.blend_state.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
            target.blend_state.alpha_blend_op = SDL_GPU_BLENDOP_ADD;
        } else if (blend == R::BlendMode::Premultiplied) {
            target.blend_state.enable_blend = true;
            target.blend_state.src_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
            target.blend_state.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
            target.blend_state.color_blend_op = SDL_GPU_BLENDOP_ADD;
            target.blend_state.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
            target.blend_state.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
            target.blend_state.alpha_blend_op = SDL_GPU_BLENDOP_ADD;
        } else if (blend == R::BlendMode::Add) {
            // Light added; the target's alpha kept (not Godot's src.a added: added light covers nothing).
            target.blend_state.enable_blend = true;
            target.blend_state.src_color_blendfactor = SDL_GPU_BLENDFACTOR_SRC_ALPHA;
            target.blend_state.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
            target.blend_state.color_blend_op = SDL_GPU_BLENDOP_ADD;
            target.blend_state.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ZERO;
            target.blend_state.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
            target.blend_state.alpha_blend_op = SDL_GPU_BLENDOP_ADD;
        }
        return target;
    }

    // The pipeline for a target format, colour space and samples and a blend mode, made the first time it is asked for;
    // nullptr when SDL refuses. A linear target's takes the linear fragment stage (render's ShaderAbi.hpp).
    SDL_GPUGraphicsPipeline* PipelineFor(const SDL_GPUTextureFormat format, const R::ColourSpace space, const R::BlendMode blend,
                                         const SDL_GPUSampleCount samples, std::string& error) {
        for (const Pipeline& p : pipelines) {
            if (p.format == format && p.space == space && p.blend == blend && p.samples == samples) return p.pipeline;
        }
        const SDL_GPUColorTargetDescription target = ColorTarget(format, blend);
        SDL_GPUVertexBufferDescription buffer{};
        buffer.slot = 0;
        buffer.pitch = Abi::kPass2DVertexStride;
        buffer.input_rate = SDL_GPU_VERTEXINPUTRATE_VERTEX;
        SDL_GPUVertexAttribute attributes[3]{};
        attributes[0] = {Abi::kPass2DPositionLocation, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, Abi::kPass2DPositionOffset};
        attributes[1] = {Abi::kPass2DUvLocation, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, Abi::kPass2DUvOffset};
        attributes[2] = {Abi::kPass2DColorLocation, 0, SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4_NORM, Abi::kPass2DColorOffset};
        SDL_GPUGraphicsPipelineCreateInfo info{};
        info.vertex_shader = vertex;
        info.fragment_shader = space == R::ColourSpace::Linear ? fragmentLinear : fragment;
        info.vertex_input_state.vertex_buffer_descriptions = &buffer;
        info.vertex_input_state.num_vertex_buffers = 1;
        info.vertex_input_state.vertex_attributes = attributes;
        info.vertex_input_state.num_vertex_attributes = 3;
        info.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
        info.rasterizer_state.fill_mode = SDL_GPU_FILLMODE_FILL;
        info.rasterizer_state.cull_mode = SDL_GPU_CULLMODE_NONE;
        info.rasterizer_state.front_face = SDL_GPU_FRONTFACE_COUNTER_CLOCKWISE;
        info.multisample_state.sample_count = samples;
        info.target_info.color_target_descriptions = &target;
        info.target_info.num_color_targets = 1;
        SDL_GPUGraphicsPipeline* made = SDL_CreateGPUGraphicsPipeline(device, &info);
        if (made == nullptr) {
            error = SDLError("SDL_CreateGPUGraphicsPipeline");
            return nullptr;
        }
        pipelines.push_back(Pipeline{format, space, blend, samples, made});
        return made;
    }

    // The 3D pipeline of a fragment shader, a vertex shader (nullptr: the Engine's), a target format and a draw's blend,
    // depth and cull, made the first time it is asked for (the shaders too); nullptr when SDL refuses. Depth: LESS_OR_EQUAL when the draw tests, ALWAYS and no
    // write when it does not. Cull Back leaves out the triangles that are clockwise on the screen (counter-clockwise is
    // the front, as Bevy's). colour: none for a depth-only pass's (its shaders, no colour target).
    // secondFormat, motionVertex: a TAA camera's prepass's (Pipeline3D): a second colour target (the motion after the
    // normals), and the Engine's motion vertex stage in place of the Engine's other ones. clipDepth: the pass's.
    SDL_GPUGraphicsPipeline* Pipeline3DFor(const std::optional<MeshColour>& colour, const EmbeddedShader* vertexStage, const SDL_GPUSampleCount samples,
                                           const R::MeshDraw& draw, const bool clipDepth, std::string& error,
                                           const SDL_GPUTextureFormat secondFormat = SDL_GPU_TEXTUREFORMAT_INVALID, const bool motionVertex = false) {
        const bool writes = draw.depthTest && draw.depthWrite;
        const bool dither = draw.crossfade;
        for (const Pipeline3D& p : pipelines3d) {
            if (p.samples == samples && p.colour == colour && p.vertex == vertexStage && p.dither == dither && p.secondFormat == secondFormat &&
                p.motionVertex == motionVertex && p.depthTest == draw.depthTest && p.depthWrite == writes && p.cull == draw.cull &&
                p.clipDepth == clipDepth) {
                return p.pipeline;
            }
        }
        const bool depthOnly = !colour;
        SDL_GPUShader* fragmentShader = depthFragment;
        if (!depthOnly || dither) {
            fragmentShader = MadeShaderOf(depthOnly ? *depthFragmentDither : *colour->fragment, error);
            if (fragmentShader == nullptr) return nullptr;
        }
        SDL_GPUShader* vertexShader = depthOnly ? depthVertex : meshVertex;
        if (motionVertex) {
            GYO_ASSERT(vertexStage == nullptr && "the Engine's motion vertex stage stands in for the Engine's own alone");
            vertexShader = MadeShaderOf(dither ? *prepassMotionVertexDither : *prepassMotionVertex, error);
            if (vertexShader == nullptr) return nullptr;
        } else if (vertexStage != nullptr || dither) {
            vertexShader = MadeShaderOf(vertexStage != nullptr ? *vertexStage : *meshVertexDither, error);
            if (vertexShader == nullptr) return nullptr;
        }
        GYO_ASSERT((secondFormat == SDL_GPU_TEXTUREFORMAT_INVALID || !depthOnly) && "a second colour target after a first");
        const SDL_GPUColorTargetDescription colourDescriptions[2]{depthOnly ? SDL_GPUColorTargetDescription{} : ColorTarget(colour->format, colour->blend),
                                                       ColorTarget(secondFormat, R::BlendMode::Opaque)};
        const std::uint32_t colourTargets = depthOnly ? 0 : (secondFormat != SDL_GPU_TEXTUREFORMAT_INVALID ? 2 : 1);
        // Slot 0 per vertex, slot 1 per instance (ShaderAbi.hpp); the motion vertex stage's slot 2 per instance (the frame
        // before's instances) and slot 3 per vertex (the frame before's vertices).
        SDL_GPUVertexBufferDescription buffers[4]{};
        buffers[0].slot = Abi::kMesh3DVertexSlot;
        buffers[0].pitch = Abi::kMesh3DVertexStride;
        buffers[0].input_rate = SDL_GPU_VERTEXINPUTRATE_VERTEX;
        buffers[1].slot = Abi::kMesh3DInstanceSlot;
        buffers[1].pitch = Abi::kMesh3DInstanceStride;
        buffers[1].input_rate = SDL_GPU_VERTEXINPUTRATE_INSTANCE;
        buffers[2].slot = Abi::kPrepassMotionPreviousInstanceSlot;
        buffers[2].pitch = Abi::kMesh3DInstanceStride;
        buffers[2].input_rate = SDL_GPU_VERTEXINPUTRATE_INSTANCE;
        buffers[3].slot = Abi::kPrepassMotionPreviousVertexSlot;
        buffers[3].pitch = Abi::kMesh3DVertexStride;
        buffers[3].input_rate = SDL_GPU_VERTEXINPUTRATE_VERTEX;
        // One attribute per location (ShaderAbi.hpp): location i at index i.
        constexpr std::uint32_t kAttributes = Abi::kMesh3DVisibilityRangeLocation + 1;
        constexpr std::uint32_t kMotionAttributes = Abi::kPrepassMotionPreviousPositionLocation + 1;
        static_assert(Abi::kPrepassMotionPreviousWorldLocation == kAttributes &&
                      Abi::kPrepassMotionPreviousPositionLocation == Abi::kPrepassMotionPreviousWorldLocation + Abi::kMesh3DWorldColumns,
                      "the motion vertex stage's inputs follow Mesh3DVertex's");
        SDL_GPUVertexAttribute attributes[kMotionAttributes]{};
        const auto at = [&](const std::uint32_t location, const std::uint32_t slot, const SDL_GPUVertexElementFormat format,
                            const std::uint32_t offset) { attributes[location] = {location, slot, format, offset}; };
        at(Abi::kMesh3DPositionLocation, Abi::kMesh3DVertexSlot, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, Abi::kMesh3DPositionOffset);
        at(Abi::kMesh3DUvLocation, Abi::kMesh3DVertexSlot, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, Abi::kMesh3DUvOffset);
        for (std::uint32_t column = 0; column < Abi::kMesh3DWorldColumns; ++column) {
            at(Abi::kMesh3DWorldLocation + column, Abi::kMesh3DInstanceSlot, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4,
               Abi::kMesh3DWorldOffset + column * 4 * static_cast<std::uint32_t>(sizeof(float)));
        }
        at(Abi::kMesh3DColorLocation, Abi::kMesh3DInstanceSlot, SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4_NORM, Abi::kMesh3DColorOffset);
        at(Abi::kMesh3DNormalLocation, Abi::kMesh3DVertexSlot, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, Abi::kMesh3DNormalOffset);
        at(Abi::kMesh3DTangentLocation, Abi::kMesh3DVertexSlot, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, Abi::kMesh3DTangentOffset);
        at(Abi::kMesh3DFlagsLocation, Abi::kMesh3DInstanceSlot, SDL_GPU_VERTEXELEMENTFORMAT_UINT, Abi::kMesh3DFlagsOffset);
        at(Abi::kMesh3DVisibilityRangeLocation, Abi::kMesh3DInstanceSlot, SDL_GPU_VERTEXELEMENTFORMAT_UINT, Abi::kMesh3DVisibilityRangeOffset);
        for (std::uint32_t column = 0; column < Abi::kMesh3DWorldColumns; ++column) {
            at(Abi::kPrepassMotionPreviousWorldLocation + column, Abi::kPrepassMotionPreviousInstanceSlot, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4,
               Abi::kMesh3DWorldOffset + column * 4 * static_cast<std::uint32_t>(sizeof(float)));
        }
        at(Abi::kPrepassMotionPreviousPositionLocation, Abi::kPrepassMotionPreviousVertexSlot, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3,
           Abi::kMesh3DPositionOffset);
        SDL_GPUGraphicsPipelineCreateInfo info{};
        // A depth-only pass's vertex stage reads the position and the world alone; the other inputs stay bound.
        info.vertex_shader = vertexShader;
        info.fragment_shader = fragmentShader;
        info.vertex_input_state.vertex_buffer_descriptions = buffers;
        info.vertex_input_state.num_vertex_buffers = motionVertex ? 4 : 2;
        info.vertex_input_state.vertex_attributes = attributes;
        info.vertex_input_state.num_vertex_attributes = motionVertex ? kMotionAttributes : kAttributes;
        info.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
        info.rasterizer_state.fill_mode = SDL_GPU_FILLMODE_FILL;
        info.rasterizer_state.cull_mode = draw.cull == R::CullMode::Back ? SDL_GPU_CULLMODE_BACK : SDL_GPU_CULLMODE_NONE;
        info.rasterizer_state.front_face = SDL_GPU_FRONTFACE_COUNTER_CLOCKWISE;
        // false: depths past near and far are clamped, not clipped (render's PassDepth: a caster between a light and its
        // cascade's box is drawn at the near face). true clips on D3D12 too (SDL_gpu_d3d12.c:3068): that it clamps
        // whatever it is told (SDL_gpu.h:1826-1829) comes on top of the clipping, not in place of it.
        info.rasterizer_state.enable_depth_clip = clipDepth;
        info.depth_stencil_state.enable_depth_test = true;
        info.depth_stencil_state.compare_op = draw.depthTest ? SDL_GPU_COMPAREOP_LESS_OR_EQUAL : SDL_GPU_COMPAREOP_ALWAYS;
        info.depth_stencil_state.enable_depth_write = writes;
        info.multisample_state.sample_count = samples;
        info.target_info.color_target_descriptions = depthOnly ? nullptr : colourDescriptions;
        info.target_info.num_color_targets = colourTargets;
        info.target_info.depth_stencil_format = depthFormat;
        info.target_info.has_depth_stencil_target = true;
        SDL_GPUGraphicsPipeline* made = SDL_CreateGPUGraphicsPipeline(device, &info);
        if (made == nullptr) {
            error = SDLError("SDL_CreateGPUGraphicsPipeline");
            return nullptr;
        }
        pipelines3d.push_back(Pipeline3D{colour, vertexStage, dither, secondFormat, motionVertex, samples, draw.depthTest, writes, draw.cull, clipDepth, made});
        return made;
    }

    // The loaded shader of an id, made from its variant the first time the id is met; the same one afterwards.
    const EmbeddedShader& LoadedOf(const std::uint32_t id, const R::LoadedVariant& loadedVariant) {
        std::unique_ptr<LoadedShader>& slot = loaded[id];
        if (slot == nullptr) {
            const R::ShaderVariantData& variant = loadedVariant.Variant();
            slot = std::make_unique<LoadedShader>();
            slot->name = "loaded shader " + std::to_string(id);
            for (const R::ShaderCode& code : variant.code) {
                slot->code.push_back(code.bytes);
                slot->entryPoints.push_back(code.entryPoint);
            }
            for (std::size_t i = 0; i < variant.code.size(); ++i) {
                slot->compiled.push_back(CompiledShader{FormatOf(variant.code[i].format), slot->code[i], slot->entryPoints[i]});
            }
            const R::ShaderResourceCounts r = loadedVariant.Resources();
            const ShaderResources resources{.samplers = r.samplers,
                                            .storageTextures = r.storageTextures,
                                            .storageBuffers = r.storageBuffers,
                                            .uniformBuffers = r.uniformBuffers,
                                            .viewTextures = r.viewTextures};
            const ShaderStage stage = loadedVariant.Key().stage == R::ShaderStage::Vertex ? ShaderStage::Vertex : ShaderStage::Fragment;
            slot->view = EmbeddedShader{slot->name, stage, resources, slot->compiled};
        }
        return slot->view;
    }

    // Lets go of a loaded shader and of every pipeline made with it (the address of its view may be taken again).
    void ReleaseLoaded(const std::uint32_t id) {
        const auto found = loaded.find(id);
        if (found == loaded.end()) return;
        const EmbeddedShader* gone = &found->second->view;
        std::erase_if(pipelines3d, [&](const Pipeline3D& p) {
            const bool made = (p.colour && p.colour->fragment == gone) || p.vertex == gone;
            if (made) SDL_ReleaseGPUGraphicsPipeline(device, p.pipeline);
            return made;
        });
        std::erase_if(pipelinesFullscreen, [&](const PipelineFullscreen& p) {
            const bool made = p.shader == gone;
            if (made) SDL_ReleaseGPUGraphicsPipeline(device, p.pipeline);
            return made;
        });
        if (const auto made = madeShaders.find(gone); made != madeShaders.end()) {
            SDL_ReleaseGPUShader(device, made->second);
            madeShaders.erase(made);
        }
        loaded.erase(found);
    }

    // The shader of an id of the frame's RenderShaders; nullptr for none, and when the device carries none of its name.
    const EmbeddedShader* ShaderOf(const R::ShaderId id) const { return id.value < frameShaders.size() ? frameShaders[id.value] : nullptr; }

    // Whether an id of the frame's RenderShaders is a loaded shader (content, not C++: a full-screen pass's misfit with
    // it is the data's).
    bool IsLoaded(const R::ShaderId id) const { return loaded.contains(id.value); }

    // The name an id stands for, for the frame's refusals.
    std::string NameOf(const R::ShaderId id) const {
        const std::string* name = shaders != nullptr ? shaders->NameOf(id) : nullptr;
        return name != nullptr ? *name : "id " + std::to_string(id.value);
    }

    // A full-screen pass's or a material's shader made on the device, the first time a pass names it; nullptr when SDL
    // refuses (error says why).
    SDL_GPUShader* MadeShaderOf(const EmbeddedShader& shader, std::string& error) {
        auto made = madeShaders.find(&shader);
        if (made == madeShaders.end()) {
            SDL_GPUShader* madeShader = MakeShader(device, shader, error);
            if (madeShader == nullptr) return nullptr;
            made = madeShaders.emplace(&shader, madeShader).first;
        }
        return made->second;
    }

    // The full-screen pipeline of a fragment shader and a target format and samples, made the first time it is asked for
    // (the shader too); nullptr when SDL refuses. One triangle of no vertex input, no depth, the colour put by blend.
    SDL_GPUGraphicsPipeline* PipelineFullscreenFor(const EmbeddedShader& shader, const SDL_GPUTextureFormat format, const R::BlendMode blend,
                                                   const SDL_GPUSampleCount samples, std::string& error,
                                                   const std::vector<SDL_GPUTextureFormat>& moreFormats = {}) {
        for (const PipelineFullscreen& p : pipelinesFullscreen) {
            if (p.shader == &shader && p.format == format && p.blend == blend && p.samples == samples && p.moreFormats == moreFormats) {
                return p.pipeline;
            }
        }
        SDL_GPUShader* fragmentShader = MadeShaderOf(shader, error);
        if (fragmentShader == nullptr) return nullptr;
        std::vector<SDL_GPUColorTargetDescription> targetDescriptions{ColorTarget(format, blend)};
        for (const SDL_GPUTextureFormat more : moreFormats) targetDescriptions.push_back(ColorTarget(more, R::BlendMode::Opaque));
        SDL_GPUGraphicsPipelineCreateInfo info{};
        info.vertex_shader = fullscreenVertex;
        info.fragment_shader = fragmentShader;
        info.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
        info.rasterizer_state.fill_mode = SDL_GPU_FILLMODE_FILL;
        info.rasterizer_state.cull_mode = SDL_GPU_CULLMODE_NONE;
        info.multisample_state.sample_count = samples;
        info.target_info.color_target_descriptions = targetDescriptions.data();
        info.target_info.num_color_targets = static_cast<std::uint32_t>(targetDescriptions.size());
        SDL_GPUGraphicsPipeline* pipeline = SDL_CreateGPUGraphicsPipeline(device, &info);
        if (pipeline == nullptr) {
            error = SDLError("SDL_CreateGPUGraphicsPipeline");
            return nullptr;
        }
        pipelinesFullscreen.push_back(PipelineFullscreen{&shader, format, blend, samples, moreFormats, pipeline});
        return pipeline;
    }

    // The sky's pipeline on a target of this format and samples, by the fragment stage of its colour space (made the
    // first time it is asked for, its stages too); nullptr when SDL refuses. One triangle of no vertex input at the far
    // plane, the depth tested LESS_OR_EQUAL and not written, opaque (Bevy's SkyboxPipeline,
    // bevy_core_pipeline/src/skybox/mod.rs:149-190, at GYO's depth: 1 far, not reverse-Z).
    SDL_GPUGraphicsPipeline* PipelineSkyboxFor(const EmbeddedShader& fragmentStage, const SDL_GPUTextureFormat format, const SDL_GPUSampleCount samples,
                                               std::string& error) {
        for (const PipelineFullscreen& p : pipelinesSkybox) {
            if (p.shader == &fragmentStage && p.format == format && p.samples == samples) return p.pipeline;
        }
        SDL_GPUShader* vertexShader = MadeShaderOf(*skyboxVertex, error);
        SDL_GPUShader* fragmentShader = vertexShader != nullptr ? MadeShaderOf(fragmentStage, error) : nullptr;
        if (fragmentShader == nullptr) return nullptr;
        const SDL_GPUColorTargetDescription target = ColorTarget(format, R::BlendMode::Opaque);
        SDL_GPUGraphicsPipelineCreateInfo info{};
        info.vertex_shader = vertexShader;
        info.fragment_shader = fragmentShader;
        info.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
        info.rasterizer_state.fill_mode = SDL_GPU_FILLMODE_FILL;
        info.rasterizer_state.cull_mode = SDL_GPU_CULLMODE_NONE;
        info.depth_stencil_state.enable_depth_test = true;
        info.depth_stencil_state.compare_op = SDL_GPU_COMPAREOP_LESS_OR_EQUAL;
        info.depth_stencil_state.enable_depth_write = false;
        info.multisample_state.sample_count = samples;
        info.target_info.color_target_descriptions = &target;
        info.target_info.num_color_targets = 1;
        info.target_info.depth_stencil_format = depthFormat;
        info.target_info.has_depth_stencil_target = true;
        SDL_GPUGraphicsPipeline* pipeline = SDL_CreateGPUGraphicsPipeline(device, &info);
        if (pipeline == nullptr) {
            error = SDLError("SDL_CreateGPUGraphicsPipeline (sky)");
            return nullptr;
        }
        pipelinesSkybox.push_back(PipelineFullscreen{&fragmentStage, format, R::BlendMode::Opaque, samples, {}, pipeline});
        return pipeline;
    }

    // A 3D pass's sky in its render pass (C declaration 4.3 point 3): its cube, sampled linearly (between levels too),
    // its parameters, one triangle. A cube with no GPU texture here, or a texture that is no cube, or a pipeline SDL
    // refuses: no sky (counted as a skipped draw, why in the tally).
    void RecordSkybox(SDL_GPURenderPass* render, SDL_GPUCommandBuffer* cmd, const R::ColourSpace space, const SDL_GPUTextureFormat format,
                      const SDL_GPUSampleCount samples, const R::PassSkybox& sky, const M::Matrix4& worldFromView,
                      const R::ViewLighting& lighting, FrameTally& tally) {
        const std::optional<Sampled> cube = SampledOf(sky.cube);
        if (!cube || !cube->cube) {
            ++tally.skippedDraws;
            tally.lastRefusal = "a pass's sky has no GPU texture here, or is not a cube";
            return;
        }
        const EmbeddedShader& stage = space == R::ColourSpace::Linear ? *skyboxLinearFragment : *skyboxFragment;
        SDL_GPUGraphicsPipeline* pipeline = PipelineSkyboxFor(stage, format, samples, tally.lastRefusal);
        if (pipeline == nullptr) {
            ++tally.skippedDraws;
            return;
        }
        SDL_BindGPUGraphicsPipeline(render, pipeline);
        const SDL_GPUTextureSamplerBinding binding{cube->texture, linear};
        SDL_BindGPUFragmentSamplers(render, Abi::kSkyboxCubeSlot, &binding, 1);
        const Abi::SkyboxParameters parameters = Abi::ToParameters(sky, worldFromView, lighting);
        SDL_PushGPUFragmentUniformData(cmd, Abi::kSkyboxParametersSlot, &parameters, sizeof(parameters));
        SDL_DrawGPUPrimitives(render, 3, 1, 0, 0);
    }

    // The pipeline of a compute shader, made the first time a pass names it; nullptr when SDL refuses (error says why).
    SDL_GPUComputePipeline* PipelineComputeFor(const EmbeddedShader& shader, std::string& error) {
        for (const PipelineCompute& p : pipelinesCompute) {
            if (p.shader == &shader) return p.pipeline;
        }
        SDL_GPUComputePipeline* pipeline = MakeComputePipeline(device, shader, error);
        if (pipeline != nullptr) pipelinesCompute.push_back(PipelineCompute{&shader, pipeline});
        return pipeline;
    }

    // The depth texture of a colour target of this size and samples (made again when either changes). false: SDL
    // refused it.
    bool EnsureDepth(Depth& targetDepth, const R::TargetSize size, const SDL_GPUSampleCount samples, std::string& error) {
        if (targetDepth.texture != nullptr && targetDepth.size == size && targetDepth.samples == samples) return true;
        if (targetDepth.texture != nullptr) SDL_ReleaseGPUTexture(device, targetDepth.texture);
        SDL_GPUTextureCreateInfo info{};
        info.type = SDL_GPU_TEXTURETYPE_2D;
        info.format = depthFormat;
        info.usage = SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET;
        info.width = size.width;
        info.height = size.height;
        info.layer_count_or_depth = 1;
        info.num_levels = 1;
        info.sample_count = samples;
        targetDepth.texture = SDL_CreateGPUTexture(device, &info);
        targetDepth.size = targetDepth.texture != nullptr ? size : R::TargetSize{};
        targetDepth.samples = samples;
        if (targetDepth.texture == nullptr) error = SDLError("SDL_CreateGPUTexture (depth)");
        return targetDepth.texture != nullptr;
    }

    bool EnsureBuffer(SDL_GPUBuffer*& buffer, std::uint32_t& size, const std::uint64_t need, const SDL_GPUBufferUsageFlags usage,
                      std::string& error) {
        if (need <= size && buffer != nullptr) return true;
        if (buffer != nullptr) SDL_ReleaseGPUBuffer(device, buffer);
        SDL_GPUBufferCreateInfo info{};
        info.usage = usage;
        info.size = GrowTo(need);
        buffer = SDL_CreateGPUBuffer(device, &info);
        size = buffer != nullptr ? info.size : 0;
        if (buffer == nullptr) error = SDLError("SDL_CreateGPUBuffer");
        return buffer != nullptr;
    }

    bool EnsureTransfer(const std::uint64_t need, std::string& error) {
        if (need <= transferSize && transfer != nullptr) return true;
        if (transfer != nullptr) SDL_ReleaseGPUTransferBuffer(device, transfer);
        SDL_GPUTransferBufferCreateInfo info{};
        info.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
        info.size = GrowTo(need);
        transfer = SDL_CreateGPUTransferBuffer(device, &info);
        transferSize = transfer != nullptr ? info.size : 0;
        if (transfer == nullptr) error = SDLError("SDL_CreateGPUTransferBuffer");
        return transfer != nullptr;
    }

    // A 2D texture of samples and levels levels (a multisampled one is drawn on only: usage without SAMPLER); nullptr
    // when the device does not take the format for usage or SDL refuses (error says which).
    SDL_GPUTexture* MakeTexture(const std::uint32_t width, const std::uint32_t height, const SDL_GPUTextureUsageFlags usage,
                                const SDL_GPUTextureFormat format, const SDL_GPUSampleCount samples, std::string& error,
                                const std::uint32_t levels = 1) const {
        // SDL_gpu.h:4478: a format is not taken for every usage on every driver (Lavapipe included); asked, not assumed.
        if (!SDL_GPUTextureSupportsFormat(device, format, SDL_GPU_TEXTURETYPE_2D, usage)) {
            error = "the device does not support this texture format for this usage";
            return nullptr;
        }
        SDL_GPUTextureCreateInfo info{};
        info.type = SDL_GPU_TEXTURETYPE_2D;
        info.format = format;
        info.usage = usage;
        info.width = width;
        info.height = height;
        info.layer_count_or_depth = 1;
        info.num_levels = levels;
        info.sample_count = samples;
        SDL_GPUTexture* made = SDL_CreateGPUTexture(device, &info);
        if (made == nullptr) error = SDLError("SDL_CreateGPUTexture");
        return made;
    }

    // The most samples up to asked the device takes for every render target format that may have more than one
    // (SDL_gpu.h:4494; 1 always; R16Float is a target of one sample): a colour target, the normals a prepass draws
    // beside its depth, and the depth a 3D pass draws on it with are asked for with the same samples, and so made with
    // the same, whatever their formats.
    SDL_GPUSampleCount SupportedSamples(const SDL_GPUSampleCount asked) const {
        const std::array<SDL_GPUTextureFormat, 4> formats{SDLTargetFormat(R::RenderTargetFormat::Rgba8Unorm, depthFormat),
                                                          SDLTargetFormat(R::RenderTargetFormat::Rgba16Float, depthFormat),
                                                          SDLTargetFormat(R::RenderTargetFormat::Rgb10a2Unorm, depthFormat), depthFormat};
        for (SDL_GPUSampleCount count = asked; count > SDL_GPU_SAMPLECOUNT_1; count = static_cast<SDL_GPUSampleCount>(count - 1)) {
            if (std::all_of(formats.begin(), formats.end(), [&](const SDL_GPUTextureFormat f) { return SDL_GPUTextureSupportsSampleCount(device, f, count); })) {
                return count;
            }
        }
        return SDL_GPU_SAMPLECOUNT_1;
    }

    // A texture of layers: a 2D array, a cube (6 layers) or a cube array of layers / 6 cubes, of levels levels; nullptr
    // when the device does not take the format for usage as that type or SDL refuses (error says which).
    SDL_GPUTexture* MakeLayeredTexture(const SDL_GPUTextureType type, const std::uint32_t width, const std::uint32_t height,
                                       const std::uint32_t layers, const SDL_GPUTextureUsageFlags usage, const SDL_GPUTextureFormat format,
                                       std::string& error, const std::uint32_t levels = 1) const {
        if (!SDL_GPUTextureSupportsFormat(device, format, type, usage)) {
            error = type == SDL_GPU_TEXTURETYPE_2D_ARRAY     ? "the device does not support this texture format for this usage as an array"
                    : type == SDL_GPU_TEXTURETYPE_CUBE_ARRAY ? "the device does not support this texture format for this usage as a cube array"
                                                             : "the device does not support this texture format for this usage as a cube";
            return nullptr;
        }
        SDL_GPUTextureCreateInfo info{};
        info.type = type;
        info.format = format;
        info.usage = usage;
        info.width = width;
        info.height = height;
        info.layer_count_or_depth = layers;
        info.num_levels = levels;
        info.sample_count = SDL_GPU_SAMPLECOUNT_1;
        SDL_GPUTexture* made = SDL_CreateGPUTexture(device, &info);
        if (made == nullptr) error = SDLError("SDL_CreateGPUTexture (layers)");
        return made;
    }

    // The usage of a render target: drawn on, then sampled (a Depth target drawn on as depth).
    static constexpr SDL_GPUTextureUsageFlags kTargetUsage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER;
    static constexpr SDL_GPUTextureUsageFlags kDepthTargetUsage = SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER;

    // One frame's work on a target: the asks, the uploads, the passes whose target is 0. Records what it could not do.
    struct Frame {
        std::vector<Upload> uploads;
        struct TextureCopy {
            std::uint64_t offset;
            SDL_GPUTexture* texture;
            R::TextureRegion region;
            std::uint32_t level = 0;
            // Blocks of 4 x 4: a row of the source holds a whole number of blocks.
            bool blocks = false;
            // A cube's face (its layer).
            std::uint32_t layer = 0;
        };
        std::vector<TextureCopy> textureCopies;
        struct BufferCopy {
            std::uint64_t offset;
            SDL_GPUBuffer* buffer;
            std::uint64_t size;
        };
        std::vector<BufferCopy> bufferCopies;
        // Made this frame (let go again when the frame's uploads fail: they would have no pixels).
        std::vector<std::uint32_t> made;
        std::vector<std::uint32_t> madeMeshes;
        // Let go this frame: released once the copy pass that may still name them is recorded (SDL: a released
        // texture is not referenced afterwards).
        std::vector<SDL_GPUTexture*> released;
        std::vector<SDL_GPUBuffer*> releasedBuffers;
        std::uint64_t vertexOffset = 0;
        std::uint64_t vertexBytes = 0;
        std::uint64_t indexOffset = 0;
        std::uint64_t indexBytes = 0;
        std::uint64_t instanceOffset = 0;
        std::uint64_t instanceBytes = 0;
        // The lights of each 3D pass with a lit draw, at their offsets: the pass's pair of lightBuffers and its bytes.
        struct LightingUpload {
            std::size_t buffers = 0;
            std::uint64_t viewOffset = 0;
            Abi::GpuView view{};
            std::uint64_t pointsOffset = 0;
            std::vector<Abi::GpuPointLight> points;
        };
        std::vector<LightingUpload> lighting;
        // The visibility ranges of each 3D pass whose draws read them, at their offset: the pass's rangeBuffers and its
        // ranges.
        struct RangesUpload {
            std::size_t buffer = 0;
            std::uint64_t offset = 0;
            std::vector<M::Vec4> ranges;
        };
        std::vector<RangesUpload> ranges;
        std::uint64_t total = 0;
        // Where the texture copies may read up to (D3d12UploadReach), past total for a copy placed last.
        std::uint64_t reach = 0;
    };

    // Applies the asks to the texture table (makes now, lets go after the copy pass; the pixels go in the copy pass).
    void ApplyAsks(const std::span<const R::TextureOp> asks, Frame& frame, FrameTally& tally, R::RenderFrameReceipt& receipt) {
        const auto place = [&](const std::uint8_t* bytes, const std::size_t size) {
            frame.total = AlignUp(frame.total);
            const std::uint64_t offset = frame.total;
            frame.uploads.push_back(Upload{offset, bytes, size});
            frame.total += size;
            return offset;
        };
        for (const R::TextureOp& ask : asks) {
            if (const auto* make = std::get_if<R::TextureCreate>(&ask)) {
                const R::TextureDesc& desc = make->desc;
                const SDL_GPUTextureFormat format = SDLTextureFormat(desc.format);
                const bool cube = desc.shape == R::TextureShape::Cube;
                SDL_GPUTexture* texture =
                    cube ? MakeLayeredTexture(SDL_GPU_TEXTURETYPE_CUBE, desc.width, desc.height, kCubeFaces, SDL_GPU_TEXTUREUSAGE_SAMPLER, format,
                                              tally.lastRefusal, desc.levels)
                         : MakeTexture(desc.width, desc.height, SDL_GPU_TEXTUREUSAGE_SAMPLER, format, SDL_GPU_SAMPLECOUNT_1, tally.lastRefusal, desc.levels);
                if (texture == nullptr) {
                    ++tally.refusedAsks;
                    continue;
                }
                textures[make->id.value] = GPUTexture{texture, desc.filter, R::SampledAsLinear(desc.format), desc.width, desc.height, cube};
                frame.made.push_back(make->id.value);
                // Each level's each face its own copy, from where it starts in the pixels (level 0 first, a level's faces
                // in order).
                std::size_t start = 0;
                for (std::uint32_t level = 0; level < desc.levels; ++level) {
                    const std::uint32_t width = R::TextureLevelExtent(desc.width, level);
                    const std::uint32_t height = R::TextureLevelExtent(desc.height, level);
                    const std::size_t size = R::TextureLevelBytes(desc.format, width, height);
                    for (std::uint32_t face = 0; face < R::TextureFaces(desc.shape); ++face) {
                        const std::uint64_t offset = place(make->pixels.data() + start, size);
                        frame.textureCopies.push_back(
                            {offset, texture, R::TextureRegion{0, 0, width, height}, level, R::IsCompressed(desc.format), face});
                        frame.reach = std::max(frame.reach, D3d12UploadReach(offset, R::TextureLevelBytes(desc.format, width, 1), height));
                        start += size;
                    }
                }
            } else if (const auto* update = std::get_if<R::TextureUpdate>(&ask)) {
                const auto it = textures.find(update->id.value);
                if (it == textures.end()) {
                    ++tally.refusedAsks;
                    continue;
                }
                const std::uint64_t offset = place(update->pixels.data(), update->pixels.size());
                frame.textureCopies.push_back({offset, it->second.texture, update->region});
                frame.reach = std::max(frame.reach, D3d12UploadReach(offset, std::uint64_t{update->region.width} * 4, update->region.height));
            } else if (const auto* release = std::get_if<R::TextureRelease>(&ask)) {
                if (const auto it = textures.find(release->id.value); it != textures.end()) {
                    frame.released.push_back(it->second.texture);
                    textures.erase(it);
                } else if (const auto at = targets.find(release->id.value); at != targets.end()) {
                    for (SDL_GPUTexture* texture : TexturesOf(at->second)) {
                        if (texture != nullptr) frame.released.push_back(texture);
                    }
                    targets.erase(at);
                }
            } else if (const auto* sized = std::get_if<R::TextureTargetSize>(&ask)) {
                // Made (again) at its size, with no picture; SDL's refusal leaves it without a texture until its next size.
                const auto it = targets.find(sized->id.value);
                if (it == targets.end()) {
                    ++tally.refusedAsks;
                    continue;
                }
                GPUTarget& t = it->second;
                ReleaseTarget(t);
                t.size = sized->size;
                t.samples = SupportedSamples(t.askedSamples);
                if (t.samples != t.askedSamples) ++tally.fewerSamples;
                // A multisampled texture is drawn on and resolved, never sampled (SDL_gpu.c:1265-1271).
                const bool multisampled = t.samples != SDL_GPU_SAMPLECOUNT_1;
                const SDL_GPUTextureUsageFlags usage =
                    (t.isDepth ? (multisampled ? SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET : kDepthTargetUsage)
                               : (multisampled ? SDL_GPU_TEXTUREUSAGE_COLOR_TARGET : kTargetUsage)) |
                    (t.storage ? SDL_GPU_TEXTUREUSAGE_COMPUTE_STORAGE_WRITE : SDL_GPUTextureUsageFlags{0});
                t.levels = std::min(t.askedLevels, R::TextureMaxLevels(t.size.width, t.size.height));
                t.texture = t.Layered() ? MakeLayeredTexture(t.shape == R::TargetShape::Array ? SDL_GPU_TEXTURETYPE_2D_ARRAY : SDL_GPU_TEXTURETYPE_CUBE_ARRAY,
                                                             t.size.width, t.size.height, t.layers, SDL_GPU_TEXTUREUSAGE_SAMPLER, t.format,
                                                             tally.lastRefusal)
                                        : MakeTexture(t.size.width, t.size.height, usage, t.format, t.samples, tally.lastRefusal, t.levels);
                t.picture = false;
                t.layerPictures.assign(t.layers, false);
                if (t.texture == nullptr) {
                    ++tally.refusedAsks;
                } else {
                    receipt.RecordApplied(sized->id, t.size);
                }
            } else if (const auto* target = std::get_if<R::TextureTargetCreate>(&ask)) {
                // Its texture is made by its first TextureTargetSize. Asked again for one it has (render asks for a
                // target whose size was not applied again whole): nothing to do, ids are never given twice.
                if (targets.contains(target->id.value)) continue;
                GPUTarget made;
                made.id = target->id.value;
                made.filter = target->desc.filter;
                made.isDepth = target->desc.format == R::RenderTargetFormat::Depth;
                made.shape = target->desc.shape;
                made.layers = target->desc.layers;
                made.format = SDLTargetFormat(target->desc.format, depthFormat);
                made.space = R::ColourSpaceOf(target->desc.format);
                made.linear = R::SampledAsLinear(target->desc.format);
                made.askedSamples = SDLSampleCount(target->desc.samples);
                made.askedLevels = target->desc.levels;
                made.storage = target->desc.storage;
                targets[target->id.value] = made;
            }
        }
    }

    // Applies the mesh asks to the mesh table (buffers made now, let go after the copy pass; the bytes go in the
    // copy pass), as ApplyAsks does for textures.
    void ApplyMeshAsks(const std::span<const R::MeshOp> asks, Frame& frame, FrameTally& tally) {
        const auto place = [&](const void* bytes, const std::uint64_t size) {
            frame.total = AlignUp(frame.total);
            const std::uint64_t offset = frame.total;
            frame.uploads.push_back(Upload{offset, static_cast<const std::uint8_t*>(bytes), size});
            frame.total += size;
            return offset;
        };
        const auto makeBuffer = [&](const SDL_GPUBufferUsageFlags usage, const std::uint64_t size) {
            SDL_GPUBufferCreateInfo info{};
            info.usage = usage;
            info.size = static_cast<std::uint32_t>(std::min(size, kMaxFrameBytes));
            return SDL_CreateGPUBuffer(device, &info);
        };
        for (const R::MeshOp& ask : asks) {
            if (const auto* make = std::get_if<R::MeshCreate>(&ask)) {
                const std::uint64_t vertexBytes = make->vertices.size() * sizeof(R::Vertex3D);
                const std::uint64_t indexBytes = make->indices.size() * sizeof(std::uint32_t);
                GPUMesh mesh{makeBuffer(SDL_GPU_BUFFERUSAGE_VERTEX, vertexBytes), makeBuffer(SDL_GPU_BUFFERUSAGE_INDEX, indexBytes),
                             static_cast<std::uint32_t>(make->indices.size())};
                if (mesh.vertices == nullptr || mesh.indices == nullptr) {
                    tally.lastRefusal = SDLError("SDL_CreateGPUBuffer (mesh)");
                    if (mesh.vertices != nullptr) SDL_ReleaseGPUBuffer(device, mesh.vertices);
                    if (mesh.indices != nullptr) SDL_ReleaseGPUBuffer(device, mesh.indices);
                    ++tally.refusedMeshAsks;
                    continue;
                }
                meshes[make->id.value] = mesh;
                frame.madeMeshes.push_back(make->id.value);
                frame.bufferCopies.push_back({place(make->vertices.data(), vertexBytes), mesh.vertices, vertexBytes});
                frame.bufferCopies.push_back({place(make->indices.data(), indexBytes), mesh.indices, indexBytes});
            } else if (const auto* release = std::get_if<R::MeshRelease>(&ask)) {
                const auto it = meshes.find(release->id.value);
                if (it == meshes.end()) continue;
                frame.releasedBuffers.push_back(it->second.vertices);
                frame.releasedBuffers.push_back(it->second.indices);
                meshes.erase(it);
            }
        }
    }

    // The picture a pass draws on: the main target's (target: none) or a render target's.
    struct Target {
        SDL_GPUTexture* texture = nullptr;
        SDL_GPUTextureFormat format = SDL_GPU_TEXTUREFORMAT_INVALID;
        R::TargetSize size{};
        Depth* depth = nullptr;
        GPUTarget* target = nullptr;
        // What its colours stand for (the main target's: bytes).
        R::ColourSpace space = R::ColourSpace::Encoded;
        // Its texture's samples (the main target's: 1).
        SDL_GPUSampleCount samples = SDL_GPU_SAMPLECOUNT_1;
    };

    // This frame's target of each pass, resolved once after the asks (render-pipeline declaration section 13): the
    // main target when there is a main picture (none in a skipped frame: not drawn, not counted), or a render target
    // with a texture; a pass on any other id (never made, let go, refused) is counted as unmapped here, once, and has
    // none. PlaceGeometry and RecordPasses both go by this table.
    std::vector<std::optional<Target>> ResolveTargets(const R::RenderCommands& commands, const std::optional<Target>& main, FrameTally& tally) {
        std::vector<std::optional<Target>> resolved;
        resolved.reserve(commands.passes.size());
        for (const R::RenderPass& pass : commands.passes) {
            const std::optional<R::TextureId> id = R::TargetOf(pass);
            if (!id) {
                resolved.push_back(main);
                continue;
            }
            const auto it = targets.find(id->value);
            if (it == targets.end() || it->second.texture == nullptr) {
                ++tally.unmappedPasses;
                resolved.emplace_back();
                continue;
            }
            GPUTarget& t = it->second;
            resolved.push_back(Target{t.texture, t.format, t.size, &t.depth, &t, t.space, t.samples});
        }
        return resolved;
    }

    // Places the vertices, indices and instances of the passes that have a target this frame (2D and 3D, in their
    // order) after the asks' bytes.
    void PlaceGeometry(const R::RenderCommands& commands, const std::vector<std::optional<Target>>& resolved, Frame& frame,
                       std::vector<Upload>& geometry) {
        std::uint64_t vertexBytes = 0;
        std::uint64_t indexBytes = 0;
        std::uint64_t instanceBytes = 0;
        for (std::size_t p = 0; p < commands.passes.size(); ++p) {
            if (!resolved[p]) continue;
            const PassGeometry g = GeometryOf(commands.passes[p]);
            vertexBytes += g.AllVertexBytes();
            indexBytes += g.indexBytes;
            instanceBytes += g.AllInstanceBytes();
        }
        frame.total = AlignUp(frame.total);
        frame.vertexOffset = frame.total;
        frame.vertexBytes = vertexBytes;
        frame.total += vertexBytes;
        frame.total = AlignUp(frame.total);
        frame.indexOffset = frame.total;
        frame.indexBytes = indexBytes;
        frame.total += indexBytes;
        frame.total = AlignUp(frame.total);
        frame.instanceOffset = frame.total;
        frame.instanceBytes = instanceBytes;
        frame.total += instanceBytes;
        std::uint64_t v = frame.vertexOffset;
        std::uint64_t i = frame.indexOffset;
        std::uint64_t n = frame.instanceOffset;
        for (std::size_t p = 0; p < commands.passes.size(); ++p) {
            if (!resolved[p]) continue;
            const PassGeometry g = GeometryOf(commands.passes[p]);
            geometry.push_back(Upload{v, g.vertices, g.vertexBytes});
            geometry.push_back(Upload{v + g.vertexBytes, g.previousVertices, g.previousVertexBytes});
            geometry.push_back(Upload{i, g.indices, g.indexBytes});
            geometry.push_back(Upload{n, g.instances, g.instanceBytes});
            geometry.push_back(Upload{n + g.instanceBytes, g.previousInstances, g.previousInstanceBytes});
            v += g.AllVertexBytes();
            i += g.indexBytes;
            n += g.AllInstanceBytes();
        }
    }

    // Whether a 3D pass on its target (on) has a draw whose material's shader for the target's colour space reads the
    // view's lights (declares storage buffers; ShaderAbi.hpp's lighting ABI).
    bool ReadsLights(const R::Pass3D& pass, const Target& on) const {
        for (const R::Draw3D& draw : pass.draws) {
            if (draw.material >= pass.materials.size()) continue;
            const EmbeddedShader* shader = ShaderOf(FragmentOf(pass.materials[draw.material], on, draw.crossfade));
            if (shader != nullptr && shader->resources.storageBuffers > 0) return true;
        }
        return false;
    }

    // The pass's geometry when it draws meshes and has a draw whose vertex stage reads its visibility ranges (declares
    // a storage buffer; ShaderAbi.hpp's kMeshVisibilityRangesSlot): a draw that crossfades with the Engine's dithered
    // one, or a material's own (a 3D pass's main vertex stage, a depth-only pass's prepass one). nullptr: none reads them.
    const R::MeshGeometry* ReadsVisibilityRanges(const R::RenderPass& item) const {
        const auto reads = [this](const R::MeshDraw& draw, const R::ExtractedMaterial* material, const R::ShaderPass pass) {
            const R::ShaderId own = material != nullptr ? R::ShaderIdFor(*material, R::VertexKey(pass, draw.crossfade)) : R::ShaderId{};
            if (own == R::ShaderId{}) return draw.crossfade;
            const EmbeddedShader* shader = ShaderOf(own);
            return shader != nullptr && shader->resources.storageBuffers > 0;
        };
        if (const auto* pass = std::get_if<R::Pass3D>(&item)) {
            for (const R::Draw3D& draw : pass->draws) {
                const R::ExtractedMaterial* material = draw.material < pass->materials.size() ? &pass->materials[draw.material] : nullptr;
                if (reads(draw, material, R::ShaderPass::Main)) return pass;
            }
        } else if (const auto* depthPass = std::get_if<R::PassDepth>(&item)) {
            for (const R::DepthDraw& draw : depthPass->draws) {
                const bool named = draw.material && *draw.material < depthPass->materials.size();
                if (reads(draw, named ? &depthPass->materials[*draw.material] : nullptr, R::ShaderPass::Prepass)) return depthPass;
            }
        }
        return nullptr;
    }

    // The fragment shader a material draws with on a target: the variant of the target's colour space (RD-16), dithered
    // for a draw that crossfades (its plain one when it has none, ResolveVariant).
    static R::ShaderId FragmentOf(const R::ExtractedMaterial& material, const Target& on, const bool dither) noexcept {
        return R::ShaderIdFor(material, R::FragmentKey(on.space, dither));
    }

    // Places the visibility ranges of each pass with a draw that reads them (ReadsVisibilityRanges) after the lights:
    // the pass's rangeBuffers in frameRanges, its bytes in frame (at least one range: a storage buffer is never empty,
    // and a pass with none reads one of zeros).
    void PlaceVisibilityRanges(const R::RenderCommands& commands, const std::vector<std::optional<Target>>& resolved, Frame& frame) {
        frameRanges.assign(commands.passes.size(), kNoRanges);
        for (std::size_t p = 0; p < commands.passes.size(); ++p) {
            if (!resolved[p]) continue;
            const R::MeshGeometry* pass = ReadsVisibilityRanges(commands.passes[p]);
            if (pass == nullptr) continue;
            Frame::RangesUpload upload;
            upload.buffer = frame.ranges.size();
            upload.ranges = pass->visibilityRanges;
            if (upload.ranges.empty()) upload.ranges.push_back(M::Vec4{});
            frame.total = AlignUp(frame.total);
            upload.offset = frame.total;
            frame.total += upload.ranges.size() * sizeof(M::Vec4);
            frameRanges[p] = upload.buffer;
            frame.ranges.push_back(std::move(upload));
        }
    }

    // Places the lights of each 3D pass that has a lit draw (ReadsLights) after the geometry: the pass's pair of
    // lightBuffers in frameLights, its bytes in frame (the point lights at least one element: a storage buffer is never
    // empty; the view's counts say how many there are).
    void PlaceLighting(const R::RenderCommands& commands, const std::vector<std::optional<Target>>& resolved, Frame& frame) {
        frameLights.assign(commands.passes.size(), kNoLights);
        for (std::size_t p = 0; p < commands.passes.size(); ++p) {
            const auto* pass = std::get_if<R::Pass3D>(&commands.passes[p]);
            if (pass == nullptr || !resolved[p] || !ReadsLights(*pass, *resolved[p])) continue;
            Frame::LightingUpload upload;
            upload.buffers = frame.lighting.size();
            upload.view = Abi::ToGpu(pass->lighting);
            upload.points.reserve(pass->lighting.points.empty() ? 1 : pass->lighting.points.size());
            for (const R::ViewPointLight& light : pass->lighting.points) upload.points.push_back(Abi::ToGpu(light));
            if (upload.points.empty()) upload.points.push_back(Abi::GpuPointLight{});
            frame.total = AlignUp(frame.total);
            upload.viewOffset = frame.total;
            frame.total += sizeof(Abi::GpuView);
            frame.total = AlignUp(frame.total);
            upload.pointsOffset = frame.total;
            frame.total += upload.points.size() * sizeof(Abi::GpuPointLight);
            frameLights[p] = upload.buffers;
            frame.lighting.push_back(std::move(upload));
        }
    }

    void ReleaseLater(Frame& frame) {
        for (SDL_GPUTexture* texture : frame.released) SDL_ReleaseGPUTexture(device, texture);
        frame.released.clear();
        for (SDL_GPUBuffer* buffer : frame.releasedBuffers) SDL_ReleaseGPUBuffer(device, buffer);
        frame.releasedBuffers.clear();
    }

    // The frame's uploads failed: the textures and meshes made this frame have no contents, so they go again (their
    // asks counted as refused; draws naming them are skipped).
    void Abandon(Frame& frame, FrameTally& tally) {
        for (const std::uint32_t id : frame.madeMeshes) {
            const auto it = meshes.find(id);
            if (it == meshes.end()) continue;
            SDL_ReleaseGPUBuffer(device, it->second.vertices);
            SDL_ReleaseGPUBuffer(device, it->second.indices);
            meshes.erase(it);
            ++tally.refusedMeshAsks;
        }
        for (const std::uint32_t id : frame.made) {
            const auto it = textures.find(id);
            if (it == textures.end()) continue;
            SDL_ReleaseGPUTexture(device, it->second.texture);
            textures.erase(it);
            ++tally.refusedAsks;
        }
        ReleaseLater(frame);
    }

    // Records the copy pass of the frame (the asks already applied to frame; the geometry of the passes resolved has).
    // false: SDL refused a step, or the uploads are too large (error says which).
    bool RecordUploads(SDL_GPUCommandBuffer* cmd, Frame& frame, const R::RenderCommands& commands,
                       const std::vector<std::optional<Target>>& resolved, FrameTally& tally, std::string& error) {
        std::vector<Upload> geometry;
        PlaceGeometry(commands, resolved, frame, geometry);
        PlaceLighting(commands, resolved, frame);
        PlaceVisibilityRanges(commands, resolved, frame);
        if (frame.total == 0) {
            ReleaseLater(frame);
            return true;
        }
        const auto fail = [&](std::string text) {
            error = std::move(text);
            Abandon(frame, tally);
            return false;
        };
        const std::uint64_t need = std::max(frame.total, frame.reach);
        if (need > kMaxFrameBytes) return fail("this frame's uploads exceed what one transfer buffer holds (4 GiB)");
        if (!EnsureTransfer(need, error)) return fail(error);
        if (frame.vertexBytes > 0 && !EnsureBuffer(vertices, verticesSize, frame.vertexBytes, SDL_GPU_BUFFERUSAGE_VERTEX, error)) return fail(error);
        if (frame.indexBytes > 0 && !EnsureBuffer(indices, indicesSize, frame.indexBytes, SDL_GPU_BUFFERUSAGE_INDEX, error)) return fail(error);
        if (frame.instanceBytes > 0 && !EnsureBuffer(instances, instancesSize, frame.instanceBytes, SDL_GPU_BUFFERUSAGE_VERTEX, error)) {
            return fail(error);
        }
        if (lightBuffers.size() < frame.lighting.size()) lightBuffers.resize(frame.lighting.size());
        for (const Frame::LightingUpload& l : frame.lighting) {
            LightBuffers& b = lightBuffers[l.buffers];
            if (!EnsureBuffer(b.view, b.viewSize, sizeof(Abi::GpuView), SDL_GPU_BUFFERUSAGE_GRAPHICS_STORAGE_READ, error) ||
                !EnsureBuffer(b.points, b.pointsSize, l.points.size() * sizeof(Abi::GpuPointLight), SDL_GPU_BUFFERUSAGE_GRAPHICS_STORAGE_READ, error)) {
                return fail(error);
            }
        }
        if (rangeBuffers.size() < frame.ranges.size()) rangeBuffers.resize(frame.ranges.size());
        for (const Frame::RangesUpload& r : frame.ranges) {
            RangesBuffer& b = rangeBuffers[r.buffer];
            if (!EnsureBuffer(b.buffer, b.size, r.ranges.size() * sizeof(M::Vec4), SDL_GPU_BUFFERUSAGE_GRAPHICS_STORAGE_READ, error)) return fail(error);
        }
        auto* mapped = static_cast<std::uint8_t*>(SDL_MapGPUTransferBuffer(device, transfer, true));
        if (mapped == nullptr) return fail(SDLError("SDL_MapGPUTransferBuffer"));
        for (const Upload& u : frame.uploads) std::memcpy(mapped + u.offset, u.bytes, u.size);
        for (const Upload& u : geometry) {
            if (u.size > 0) std::memcpy(mapped + u.offset, u.bytes, u.size);
        }
        for (const Frame::LightingUpload& l : frame.lighting) {
            std::memcpy(mapped + l.viewOffset, &l.view, sizeof(l.view));
            std::memcpy(mapped + l.pointsOffset, l.points.data(), l.points.size() * sizeof(Abi::GpuPointLight));
        }
        for (const Frame::RangesUpload& r : frame.ranges) std::memcpy(mapped + r.offset, r.ranges.data(), r.ranges.size() * sizeof(M::Vec4));
        SDL_UnmapGPUTransferBuffer(device, transfer);
        SDL_GPUCopyPass* copy = SDL_BeginGPUCopyPass(cmd);
        for (const Frame::TextureCopy& c : frame.textureCopies) {
            SDL_GPUTextureTransferInfo source{};
            source.transfer_buffer = transfer;
            source.offset = static_cast<std::uint32_t>(c.offset);
            // In texels, a block format's rounded up to whole blocks (SDL_gpu.h:1412-1418).
            source.pixels_per_row = c.blocks ? (c.region.width + 3) / 4 * 4 : c.region.width;
            source.rows_per_layer = c.blocks ? (c.region.height + 3) / 4 * 4 : c.region.height;
            SDL_GPUTextureRegion destination{};
            destination.texture = c.texture;
            destination.mip_level = c.level;
            destination.layer = c.layer;
            destination.x = c.region.x;
            destination.y = c.region.y;
            destination.w = c.region.width;
            destination.h = c.region.height;
            destination.d = 1;
            SDL_UploadToGPUTexture(copy, &source, &destination, false);
        }
        for (const Frame::BufferCopy& c : frame.bufferCopies) {
            SDL_GPUTransferBufferLocation source{transfer, static_cast<std::uint32_t>(c.offset)};
            SDL_GPUBufferRegion destination{c.buffer, 0, static_cast<std::uint32_t>(c.size)};
            SDL_UploadToGPUBuffer(copy, &source, &destination, false);
        }
        if (frame.vertexBytes > 0) {
            SDL_GPUTransferBufferLocation source{transfer, static_cast<std::uint32_t>(frame.vertexOffset)};
            SDL_GPUBufferRegion destination{vertices, 0, static_cast<std::uint32_t>(frame.vertexBytes)};
            SDL_UploadToGPUBuffer(copy, &source, &destination, true);
        }
        if (frame.indexBytes > 0) {
            SDL_GPUTransferBufferLocation source{transfer, static_cast<std::uint32_t>(frame.indexOffset)};
            SDL_GPUBufferRegion destination{indices, 0, static_cast<std::uint32_t>(frame.indexBytes)};
            SDL_UploadToGPUBuffer(copy, &source, &destination, true);
        }
        if (frame.instanceBytes > 0) {
            SDL_GPUTransferBufferLocation source{transfer, static_cast<std::uint32_t>(frame.instanceOffset)};
            SDL_GPUBufferRegion destination{instances, 0, static_cast<std::uint32_t>(frame.instanceBytes)};
            SDL_UploadToGPUBuffer(copy, &source, &destination, true);
        }
        // Each pass's lights once a frame: cycled, so a frame the GPU is still reading keeps its own.
        for (const Frame::LightingUpload& l : frame.lighting) {
            const LightBuffers& b = lightBuffers[l.buffers];
            const SDL_GPUTransferBufferLocation view{transfer, static_cast<std::uint32_t>(l.viewOffset)};
            const SDL_GPUBufferRegion viewTo{b.view, 0, static_cast<std::uint32_t>(sizeof(Abi::GpuView))};
            SDL_UploadToGPUBuffer(copy, &view, &viewTo, true);
            const SDL_GPUTransferBufferLocation points{transfer, static_cast<std::uint32_t>(l.pointsOffset)};
            const SDL_GPUBufferRegion pointsTo{b.points, 0, static_cast<std::uint32_t>(l.points.size() * sizeof(Abi::GpuPointLight))};
            SDL_UploadToGPUBuffer(copy, &points, &pointsTo, true);
        }
        // Each pass's visibility ranges once a frame, cycled as the lights.
        for (const Frame::RangesUpload& r : frame.ranges) {
            const SDL_GPUTransferBufferLocation from{transfer, static_cast<std::uint32_t>(r.offset)};
            const SDL_GPUBufferRegion to{rangeBuffers[r.buffer].buffer, 0, static_cast<std::uint32_t>(r.ranges.size() * sizeof(M::Vec4))};
            SDL_UploadToGPUBuffer(copy, &from, &to, true);
        }
        SDL_EndGPUCopyPass(copy);
        ReleaseLater(frame);
        return true;
    }

    // A new frame to record: its number, and its timing begun over the last one (one per pass of commands, none
    // recorded). Submit and Capture call it before DrawFrame.
    void BeginFrame(const R::RenderCommands& commands, const R::RenderShaders& frameNameTable) {
        BeginTiming(timing, ++framesRecorded, commands, frameNameTable);
    }

    // Hands the frame recorded on cmd to the GPU with its fence, not waiting for it: the targets its passes drew on are
    // committed (receipt) and the fence is kept, from this moment, to see the frame done (LookAtFences). nullptr: SDL
    // refused the submission (nothing committed, no fence).
    SDL_GPUFence* Hand(SDL_GPUCommandBuffer* cmd, R::RenderFrameReceipt& receipt) {
        const Engine::Time::TimePoint handed = Engine::Time::Now();
        SDL_GPUFence* fence = SDL_SubmitGPUCommandBufferAndAcquireFence(cmd);
        if (fence == nullptr) return nullptr;
        Commit(receipt);
        inFlight.Hand(timing.frame, fence, handed);
        return fence;
    }

    // Looks at the fences of the frames handed to the GPU, without waiting (FramesInFlight::Look): each one signaled is
    // a frame seen done, and is let go.
    void LookAtFences() {
        inFlight.Look(
            Engine::Time::Now(), [this](SDL_GPUFence* fence) { return SDL_QueryGPUFence(device, fence); },
            [this](SDL_GPUFence* fence) { SDL_ReleaseGPUFence(device, fence); });
    }

    // A pass begins drawing on a layer of a render target (a plane's: 0): true when that layer's picture is undefined
    // (no picture, not drawn on yet this frame), so the pass clears it instead of keeping it (colour: its clear or
    // transparent black; depth: 1).
    bool BeginWrite(const GPUTarget& target, const std::uint32_t layer = 0) {
        const bool picture = layer < target.layerPictures.size() && target.layerPictures[layer];
        return frameDraws.Begin(target.id, layer, picture);
    }

    // The frame was handed to the GPU: the targets its passes drew on have a picture from now on, and go in the receipt
    // (render-pipeline declaration 14.13, 14.14). A frame not handed (cancelled, refused) leaves them as they were.
    void Commit(R::RenderFrameReceipt& receipt) {
        for (const auto& [id, layer] : frameDraws.Commit(receipt)) {
            if (const auto it = targets.find(id); it != targets.end() && layer < it->second.layerPictures.size()) {
                it->second.picture = true;
                it->second.layerPictures[layer] = true;
            }
        }
    }

    // How a pass's colour starts on its target: cleared to its clear colour (or transparent black) when it gives one or
    // the target's picture is undefined (the main target's first pass of the frame, a render target made or made again
    // since it was last drawn on); else as the target is (Bevy's LoadOp::Load, texture_attachment.rs:52). Marks the
    // target begun.
    SDL_GPUColorTargetInfo StartColour(const Target& on, const std::optional<R::Color8>& clear, bool& mainBegun) {
        bool undefined = false;
        if (on.target != nullptr) {
            undefined = BeginWrite(*on.target);
        } else {
            undefined = !mainBegun;
            mainBegun = true;
        }
        SDL_GPUColorTargetInfo colour{};
        colour.texture = on.texture;
        colour.store_op = SDL_GPU_STOREOP_STORE;
        colour.clear_color = ClearColour(clear.value_or(R::kTransparentBlack), on.space);
        colour.load_op = (undefined || clear) ? SDL_GPU_LOADOP_CLEAR : SDL_GPU_LOADOP_LOAD;
        return colour;
    }

    // Records one render pass per pass that has a target this frame (resolved, ResolveTargets), in their order (RP-3:
    // the GPU's order is RenderCommands'; SDL_GPU keeps what one pass writes and a later one reads in that order). The
    // main target (main; none in a skipped frame) with no pass gets one pass that clears it. Each pass recorded is in its
    // debug group and its recording timed in frameTiming, one entry per pass of commands (BeginTiming of the same commands).
    void RecordPasses(SDL_GPUCommandBuffer* cmd, const R::RenderCommands& commands, const std::vector<std::optional<Target>>& resolved,
                      const std::optional<Target>& main, FrameTiming& frameTiming, FrameTally& tally) {
        GYO_ASSERT(frameTiming.passes.size() == commands.passes.size() && "a frame's timing has one entry per pass it records");
        bool mainBegun = false;
        // The visibility ranges a pass reads (PlaceVisibilityRanges); nullptr: none.
        const auto rangesOf = [this](const std::size_t p) -> SDL_GPUBuffer* {
            return p < frameRanges.size() && frameRanges[p] != kNoRanges ? rangeBuffers[frameRanges[p]].buffer : nullptr;
        };
        std::uint32_t vertexBase = 0;
        std::uint32_t indexBase = 0;
        std::uint32_t instanceBase = 0;
        for (std::size_t p = 0; p < commands.passes.size(); ++p) {
            if (!resolved[p]) continue;
            const R::RenderPass& item = commands.passes[p];
            const Target& on = *resolved[p];
            const R::PassWrites writes = R::WritesOf(item);
            const bool onDepth = on.target != nullptr && on.target->isDepth;
            const auto requireColour = [&](const bool colour) {
                GYO_ASSERT(onDepth != colour && "a depth-only pass on a Depth target, a pass that draws colour on a colour target");
            };
            PassTiming& passTiming = frameTiming.passes[p];
            const Engine::Time::TimePoint began = Engine::Time::Now();
            const DebugGroup group(cmd, passTiming.name, frameTiming.debugGroups);
            std::visit(Overloaded{
                           [&](const R::PassDepth& pass) {
                               requireColour(false);
                               RecordPassDepth(cmd, on, writes, pass, rangesOf(p), vertexBase, indexBase, instanceBase, tally);
                           },
                           [&](const R::Pass3D& pass) {
                               requireColour(true);
                               const SDL_GPUColorTargetInfo colour = StartColour(on, std::nullopt, mainBegun);
                               const LightBuffers* lights = p < frameLights.size() && frameLights[p] != kNoLights ? &lightBuffers[frameLights[p]] : nullptr;
                               RecordPass3D(cmd, on, writes, colour, pass, lights, rangesOf(p), vertexBase, indexBase, instanceBase, tally);
                           },
                           [&](const R::PassFullscreen& pass) {
                               requireColour(true);
                               const SDL_GPUColorTargetInfo colour = StartColour(on, std::nullopt, mainBegun);
                               RecordPassFullscreen(cmd, on, writes, colour, pass, tally);
                           },
                           [&](const R::Pass2D& pass) {
                               requireColour(true);
                               const SDL_GPUColorTargetInfo colour = StartColour(on, pass.clear, mainBegun);
                               RecordPass2D(cmd, on, writes, colour, pass, vertexBase, indexBase, tally);
                           },
                           [&](const R::PassResolve& pass) {
                               requireColour(true);
                               RecordPassResolve(cmd, on, pass, tally);
                           },
                           [&](const R::PassCompute& pass) {
                               requireColour(true);
                               RecordPassCompute(cmd, writes, pass, tally);
                           },
                       },
                       item);
            passTiming.recorded = true;
            passTiming.cpu = Engine::Time::Now() - began;
            const PassGeometry g = GeometryOf(item);
            vertexBase += static_cast<std::uint32_t>(g.AllVertexBytes());
            indexBase += static_cast<std::uint32_t>(g.indexBytes);
            instanceBase += static_cast<std::uint32_t>(g.AllInstanceBytes());
        }
        if (main && !mainBegun) {
            const SDL_GPUColorTargetInfo clear = StartColour(*main, std::nullopt, mainBegun);
            SDL_EndGPURenderPass(SDL_BeginGPURenderPass(cmd, &clear, 1, nullptr));
        }
    }

    // One frame on a command buffer: the asks applied, the render targets sized for main's size (main: the main picture,
    // none in a skipped frame: the render targets are still drawn), the targets resolved, the copy pass, the passes.
    // false: the uploads failed (error says why); the main picture then gets one pass that clears it, and no pass of
    // commands is recorded (frameTiming keeps them all unrecorded). frameTiming: the frame's (BeginFrame).
    bool DrawFrame(SDL_GPUCommandBuffer* cmd, const std::span<const R::TextureOp> asks, const std::span<const R::MeshOp> meshAsks,
                   const R::RenderCommands& commands, const R::RenderShaders& frameNameTable, const std::optional<Target>& main,
                   FrameTiming& frameTiming, FrameTally& tally, std::string& error, R::RenderFrameReceipt& receipt) {
        // The shaders this frame's ids stand for, while it is recorded, resolved once (index 0: none): a built-in one by
        // its name, a loaded one from its variant (made the first time). A loaded one whose id stands for nothing now
        // (RenderShaders let go of it) goes first.
        struct FrameShaders {
            State& state;
            ~FrameShaders() {
                state.shaders = nullptr;
                state.frameShaders.clear();
                state.frameLights.clear();
                state.frameRanges.clear();
            }
        } const frameNames{*this};
        shaders = &frameNameTable;
        frameShaders.assign(frameNameTable.Count() + 1, nullptr);
        std::vector<std::uint32_t> unwanted;
        for (const auto& entry : loaded) {
            if (!frameNameTable.DataOf(R::ShaderId{entry.first})) unwanted.push_back(entry.first);
        }
        for (const std::uint32_t id : unwanted) ReleaseLoaded(id);
        for (std::uint32_t id = 1; id < frameShaders.size(); ++id) {
            if (const std::string* name = frameNameTable.NameOf(R::ShaderId{id})) {
                frameShaders[id] = FindEmbeddedShader(*name);
            } else if (const std::optional<R::LoadedVariant> loadedVariant = frameNameTable.DataOf(R::ShaderId{id})) {
                frameShaders[id] = &LoadedOf(id, *loadedVariant);
            }
        }
        Frame frame;
        frameDraws.Clear();
        ApplyAsks(asks, frame, tally, receipt);
        ApplyMeshAsks(meshAsks, frame, tally);
        const std::vector<std::optional<Target>> resolved = ResolveTargets(commands, main, tally);
        if (!RecordUploads(cmd, frame, commands, resolved, tally, error)) {
            FrameTiming none;
            RecordPasses(cmd, R::RenderCommands{}, {}, main, none, tally);
            return false;
        }
        RecordPasses(cmd, commands, resolved, main, frameTiming, tally);
        return true;
    }

    // A draw that samples the target its pass draws on reads and writes one texture at once (undefined on the GPU):
    // skipped and counted.
    // On a linear target, the draw's fragment uniform: whether its texture's texels are linear light (render's
    // ShaderAbi.hpp, LinearColourUniform).
    static void PushLinearColour(SDL_GPUCommandBuffer* cmd, const Sampled& texture) {
        const Abi::LinearColourUniform uniform = Abi::ToLinearColour(texture.linear);
        SDL_PushGPUFragmentUniformData(cmd, Abi::kLinearColourUniformSlot, &uniform, sizeof(uniform));
    }

    // A draw that samples what its pass draws on (its colour target or its depth target) reads and writes one texture
    // at once.
    static bool SamplesOwnTarget(const R::PassWrites& writes, const R::TextureId texture) noexcept { return writes.Writes(texture); }


    // Records one Pass2D on its target (colour: how it starts). vertexBase, indexBase: where its vertices and indices
    // are in the frame's buffers.
    void RecordPass2D(SDL_GPUCommandBuffer* cmd, const Target& on, const R::PassWrites& writes, const SDL_GPUColorTargetInfo& colour,
                      const R::Pass2D& pass,
                      const std::uint32_t vertexBase, const std::uint32_t indexBase, FrameTally& tally) {
        const SDL_GPUTextureFormat format = on.format;
        const R::TargetSize size = on.size;
        SDL_GPURenderPass* render = SDL_BeginGPURenderPass(cmd, &colour, 1, nullptr);
        // The clear above covers the whole target; the draws land in the pass's viewport.
        const R::PixelRect area = R::ViewportOf(pass, size);
        const bool drawable = area.width != 0 && area.height != 0;
        const SDL_GPUViewport viewport{static_cast<float>(area.x), static_cast<float>(area.y), static_cast<float>(area.width),
                                       static_cast<float>(area.height), 0.0F, 1.0F};
        if (drawable) SDL_SetGPUViewport(render, &viewport);
        const Engine::Math::Rect view = drawable ? R::ViewOf(pass, size) : Engine::Math::Rect{};
        if (drawable) {
            const Abi::Pass2DViewUniform uniform = Abi::ToUniform(R::ViewToClip(view));
            SDL_PushGPUVertexUniformData(cmd, Abi::kPass2DViewUniformSlot, &uniform, sizeof(uniform));
        }
        // A pass with no vertices or no indices has nothing a draw could name.
        const bool bound = drawable && !pass.vertices.empty() && !pass.indices.empty() && vertices != nullptr && indices != nullptr;
        if (bound) {
            const SDL_GPUBufferBinding vb{vertices, vertexBase};
            SDL_BindGPUVertexBuffers(render, 0, &vb, 1);
            const SDL_GPUBufferBinding ib{indices, indexBase};
            SDL_BindGPUIndexBuffer(render, &ib, SDL_GPU_INDEXELEMENTSIZE_32BIT);
        }
        // Binds only what changes from one draw to the next (a pass of many small draws, such as ImGui's).
        SDL_GPUGraphicsPipeline* boundPipeline = nullptr;
        SDL_GPUTextureSamplerBinding boundTexture{};
        for (const R::Draw2D& draw : pass.draws) {
            GYO_ASSERT(draw.indexOffset <= pass.indices.size() && draw.indexCount <= pass.indices.size() - draw.indexOffset &&
                       "a draw's indices outside its pass");
            if (draw.indexCount == 0 || !bound) continue;
            const std::optional<Sampled> t = SampledOf(draw.texture);
            if (!t || !t->Plane() || SamplesOwnTarget(writes, draw.texture)) {
                ++tally.skippedDraws;
                continue;
            }
            const R::PixelRect scissor = R::ClipToPixels(draw.clip, view, area);
            if (scissor.width == 0 || scissor.height == 0) continue;
            SDL_GPUGraphicsPipeline* pipeline = PipelineFor(format, on.space, draw.blend, on.samples, tally.lastRefusal);
            if (pipeline == nullptr) {
                ++tally.skippedDraws;
                continue;
            }
            if (pipeline != boundPipeline) {
                SDL_BindGPUGraphicsPipeline(render, pipeline);
                boundPipeline = pipeline;
            }
            const SDL_Rect rect{static_cast<int>(scissor.x), static_cast<int>(scissor.y), static_cast<int>(scissor.width),
                                static_cast<int>(scissor.height)};
            SDL_SetGPUScissor(render, &rect);
            const SDL_GPUTextureSamplerBinding binding{t->texture, t->filter == R::TextureFilter::Nearest ? nearest : linear};
            if (binding.texture != boundTexture.texture || binding.sampler != boundTexture.sampler) {
                SDL_BindGPUFragmentSamplers(render, Abi::kPass2DTextureSlot, &binding, 1);
                boundTexture = binding;
            }
            if (on.space == R::ColourSpace::Linear) PushLinearColour(cmd, *t);
            SDL_DrawGPUIndexedPrimitives(render, draw.indexCount, 1, draw.indexOffset, static_cast<std::int32_t>(draw.vertexOffset), 0);
        }
        SDL_EndGPURenderPass(render);
    }

    // Records one Pass3D on its target: its depth (Pass3D::depth, or the target's own) cleared to 1 unless the pass
    // keeps it (or a Depth target has no picture yet), its colour kept as the target is (colour: cleared to
    // transparent black when it is the target's first pass of the frame, as a Pass2D without a clear). vertexBase,
    // indexBase, instanceBase: where the pass's own vertices and indices and its instances are in the frame's buffers.
    // A texture let go when its holder goes, unless released (on this device).
    struct TextureRelease {
        SDL_GPUDevice* device = nullptr;
        void operator()(SDL_GPUTexture* texture) const noexcept { SDL_ReleaseGPUTexture(device, texture); }
    };
    using HeldTexture = std::unique_ptr<SDL_GPUTexture, TextureRelease>;

    // The view's fallbacks (ViewFallback), made with their own command buffer: the shadows' and the point shadows' filled
    // from a cleared 1x1 depth (no 2D array is a depth target, GPUTarget::shape; a cube's faces are not cleared one by one
    // either: SDL 3.4's Direct3D 12 backend makes each face's depth view without its slice, so every face's clear lands on
    // the first, #538; v8-arch-gyo2-d3d12-pipeline B1), the environment's uploaded black. Each the device cannot make (or fill) is refused alone, with what the device could not do; the
    // command buffer refused, all of them.
    void MakeViewFallbacks() {
        constexpr std::uint32_t kTexelBytes = 4;
        const auto hold = [&](SDL_GPUTexture* texture) { return HeldTexture(texture, TextureRelease{device}); };
        std::string shadowsRefused;
        std::string pointShadowsRefused;
        std::string environmentRefused;
        HeldTexture shadows = hold(
            MakeLayeredTexture(SDL_GPU_TEXTURETYPE_2D_ARRAY, 1, 1, kFallbackShadowLayers, SDL_GPU_TEXTUREUSAGE_SAMPLER, depthFormat, shadowsRefused));
        HeldTexture pointShadows = hold(MakeLayeredTexture(SDL_GPU_TEXTURETYPE_CUBE_ARRAY, 1, 1, kFallbackPointShadowLayers, SDL_GPU_TEXTUREUSAGE_SAMPLER,
                                                           depthFormat, pointShadowsRefused));
        HeldTexture environment = hold(MakeLayeredTexture(SDL_GPU_TEXTURETYPE_CUBE, 1, 1, kCubeFaces, SDL_GPU_TEXTUREUSAGE_SAMPLER,
                                                          SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, environmentRefused));
        // The far depth the shadows' and the point shadows' layers are copied from, let go when this returns (SDL keeps it
        // until the copy that names it is done).
        Depth far1x1;
        std::string farRefused;
        if ((shadows || pointShadows) && !EnsureDepth(far1x1, R::TargetSize{1, 1}, SDL_GPU_SAMPLECOUNT_1, farRefused)) {
            if (shadows) shadowsRefused = farRefused;
            if (pointShadows) pointShadowsRefused = farRefused;
            shadows.reset();
            pointShadows.reset();
        }
        const HeldTexture farDepth = hold(far1x1.texture);
        if (environment) {
            // Cycled: the transfer buffer may still be read by a copy handed to the GPU before (the white texture's,
            // Create; SDL_gpu.h:331-335, SDL_gpu_vulkan.c:8701-8711 map the same memory when not cycled).
            auto* mapped = EnsureTransfer(kCubeFaces * kTexelBytes, environmentRefused)
                               ? static_cast<std::uint8_t*>(SDL_MapGPUTransferBuffer(device, transfer, true))
                               : nullptr;
            if (mapped == nullptr) {
                if (environmentRefused.empty()) environmentRefused = SDLError("SDL_MapGPUTransferBuffer");
                environment.reset();
            } else {
                std::memset(mapped, 0, kCubeFaces * kTexelBytes);
                SDL_UnmapGPUTransferBuffer(device, transfer);
            }
        }
        const auto keep = [](ViewFallback& to, HeldTexture& made, std::string& refused) {
            if (made) {
                to = ViewFallback{made.release(), {}};
            } else {
                to = ViewFallback{nullptr, "the view's fallback texture: " + refused};
            }
        };
        SDL_GPUCommandBuffer* cmd = (shadows || pointShadows || environment) ? SDL_AcquireGPUCommandBuffer(device) : nullptr;
        if ((shadows || pointShadows || environment) && cmd == nullptr) {
            const std::string why = SDLError("SDL_AcquireGPUCommandBuffer");
            for (std::string* refused : {&shadowsRefused, &pointShadowsRefused, &environmentRefused}) *refused = why;
            shadows.reset();
            pointShadows.reset();
            environment.reset();
        }
        if (cmd != nullptr) {
            if (shadows || pointShadows) {
                SDL_GPUDepthStencilTargetInfo clear{};
                clear.texture = farDepth.get();
                clear.clear_depth = 1.0F;
                clear.load_op = SDL_GPU_LOADOP_CLEAR;
                clear.store_op = SDL_GPU_STOREOP_STORE;
                clear.stencil_load_op = SDL_GPU_LOADOP_DONT_CARE;
                clear.stencil_store_op = SDL_GPU_STOREOP_DONT_CARE;
                SDL_EndGPURenderPass(SDL_BeginGPURenderPass(cmd, nullptr, 0, &clear));
            }
            SDL_GPUCopyPass* copy = SDL_BeginGPUCopyPass(cmd);
            std::vector<std::pair<SDL_GPUTexture*, std::uint32_t>> fills;
            if (shadows) fills.emplace_back(shadows.get(), kFallbackShadowLayers);
            if (pointShadows) fills.emplace_back(pointShadows.get(), kFallbackPointShadowLayers);
            for (const auto& [texture, layers] : fills) {
                for (std::uint32_t layer = 0; layer < layers; ++layer) {
                    SDL_GPUTextureLocation farSource{};
                    farSource.texture = farDepth.get();
                    SDL_GPUTextureLocation farDestination{};
                    farDestination.texture = texture;
                    farDestination.layer = layer;
                    SDL_CopyGPUTextureToTexture(copy, &farSource, &farDestination, 1, 1, 1, false);
                }
            }
            for (std::uint32_t face = 0; environment && face < kCubeFaces; ++face) {
                SDL_GPUTextureTransferInfo faceSource{};
                faceSource.transfer_buffer = transfer;
                faceSource.offset = face * kTexelBytes;
                SDL_GPUTextureRegion faceDestination{};
                faceDestination.texture = environment.get();
                faceDestination.layer = face;
                faceDestination.w = 1;
                faceDestination.h = 1;
                faceDestination.d = 1;
                SDL_UploadToGPUTexture(copy, &faceSource, &faceDestination, false);
            }
            SDL_EndGPUCopyPass(copy);
            if (!SDL_SubmitGPUCommandBuffer(cmd)) {
                const std::string why = SDLError("SDL_SubmitGPUCommandBuffer");
                for (std::string* refused : {&shadowsRefused, &pointShadowsRefused, &environmentRefused}) *refused = why;
                shadows.reset();
                pointShadows.reset();
                environment.reset();
            }
        }
        keep(fallbackShadows, shadows, shadowsRefused);
        keep(fallbackPointShadows, pointShadows, pointShadowsRefused);
        keep(fallbackEnvironment, environment, environmentRefused);
    }

    // The fallback of one of the view's textures (render's ShaderAbi.hpp, kViewTextures): the one texture made for it
    // (MakeViewFallbacks; the white texture for the ambient occlusion), or why the device has none.
    [[nodiscard]] const ViewFallback& ViewFallbackOf(const std::uint32_t slot) const {
        static const ViewFallback kNone{nullptr, "no such view texture"};
        // None by design: a shader reading the prepass depth on a camera without one has nothing to read.
        static const ViewFallback kNoPrepassDepth{nullptr, "a shader reads the view's prepass depth and the camera has none (no depth prepass, or a multisampled one)"};
        switch (slot) {
        case Abi::kViewShadowsTexture: return fallbackShadows;
        case Abi::kViewPointShadowsTexture: return fallbackPointShadows;
        case Abi::kViewEnvironmentDiffuseTexture:
        case Abi::kViewEnvironmentSpecularTexture: return fallbackEnvironment;
        case Abi::kViewAmbientOcclusionTexture: return whiteFallback;
        case Abi::kViewPrepassDepthTexture: return kNoPrepassDepth;
        default: return kNone;
        }
    }
    // The view's textures a shader reads (viewTextures, a set of bits: render's ShaderAbi.hpp, kViewTextures), in
    // their slot order, each with its sampler: the pass's shadow array and point shadows when it has them to sample,
    // its ambient occlusion for a draw in its camera's prepass (inPrepass: render's InPrepass; the rest is not in the
    // depth the occlusion is worked out from, Bevy's mesh.rs:3591-3594), its environment's cubes (linear, between levels
    // too), else each slot's fallback (no shadow, no point shadow, no environment light, no occlusion), and its prepass
    // depth (no fallback). false, and why: a slot it reads has neither (the device could not make its fallback; the
    // camera has no prepass depth, or it has no picture here), or the pass's shadow array is not an array target, its
    // point shadows not a cube array target, or one of them, the occlusion or the prepass depth is its own target (the
    // data's error). Shadows or an occlusion with no GPU texture or no picture here are not an error of the draw: the
    // fallback is bound, and why goes in note.
    bool AppendViewTextures(const std::uint32_t viewTextures, const R::ViewLighting& lighting, const bool inPrepass, const R::PassWrites& writes,
                            std::vector<SDL_GPUTextureSamplerBinding>& out, std::string& note) const {
        for (std::uint32_t slot = 0; slot < Abi::kViewTextures; ++slot) {
            if ((viewTextures & Abi::ViewTextureBit(slot)) == 0) continue;
            SDL_GPUSampler* const sampler = slot == Abi::kViewShadowsTexture || slot == Abi::kViewPointShadowsTexture          ? comparison
                                            : slot == Abi::kViewAmbientOcclusionTexture || slot == Abi::kViewPrepassDepthTexture ? nearest
                                                                                                                                 : linear;
            if (slot == Abi::kViewShadowsTexture && lighting.shadows) {
                if (SamplesOwnTarget(writes, *lighting.shadows)) {
                    note = "a view's shadow array is its pass's target";
                    return false;
                }
                const auto target = targets.find(lighting.shadows->value);
                if (target != targets.end() ? target->second.shape != R::TargetShape::Array : textures.contains(lighting.shadows->value)) {
                    note = "a view's shadow array is not an array target";
                    return false;
                }
                if (const std::optional<Sampled> array = SampledOf(*lighting.shadows)) {
                    out.push_back(SDL_GPUTextureSamplerBinding{array->texture, sampler});
                    continue;
                }
                note = "a view's shadow array has no GPU texture or no picture here: the fallback (no shadow) is bound";
            }
            if (slot == Abi::kViewPointShadowsTexture && lighting.pointShadows) {
                if (SamplesOwnTarget(writes, *lighting.pointShadows)) {
                    note = "a view's point shadows are its pass's target";
                    return false;
                }
                const auto target = targets.find(lighting.pointShadows->value);
                if (target != targets.end() ? target->second.shape != R::TargetShape::CubeArray : textures.contains(lighting.pointShadows->value)) {
                    note = "a view's point shadows are not a cube array target";
                    return false;
                }
                if (const std::optional<Sampled> cubes = SampledOf(*lighting.pointShadows)) {
                    out.push_back(SDL_GPUTextureSamplerBinding{cubes->texture, sampler});
                    continue;
                }
                note = "a view's point shadows have no GPU texture or no picture here: the fallback (no shadow) is bound";
            }
            if (slot == Abi::kViewAmbientOcclusionTexture && lighting.ambientOcclusion && inPrepass) {
                if (SamplesOwnTarget(writes, *lighting.ambientOcclusion)) {
                    note = "a view's ambient occlusion is its pass's target";
                    return false;
                }
                if (const std::optional<Sampled> occlusion = SampledOf(*lighting.ambientOcclusion); occlusion && occlusion->Plane()) {
                    out.push_back(SDL_GPUTextureSamplerBinding{occlusion->texture, sampler});
                    continue;
                }
                note = "a view's ambient occlusion has no GPU texture or no picture here, or is an array target: the fallback (no occlusion) is bound";
            }
            if ((slot == Abi::kViewEnvironmentDiffuseTexture || slot == Abi::kViewEnvironmentSpecularTexture) && lighting.environment) {
                const R::TextureId cube = slot == Abi::kViewEnvironmentDiffuseTexture ? lighting.environment->diffuse : lighting.environment->specular;
                if (const std::optional<Sampled> environment = SampledOf(cube); environment && environment->cube) {
                    out.push_back(SDL_GPUTextureSamplerBinding{environment->texture, sampler});
                    continue;
                }
                note = "a view's environment cube has no GPU texture here, or is not a cube: the fallback (no environment light) is bound";
            }
            if (slot == Abi::kViewPrepassDepthTexture && lighting.prepassDepth) {
                if (SamplesOwnTarget(writes, *lighting.prepassDepth)) {
                    note = "a view's prepass depth is its pass's target";
                    return false;
                }
                if (const std::optional<Sampled> prepassDepth = SampledOf(*lighting.prepassDepth); prepassDepth && prepassDepth->Plane()) {
                    out.push_back(SDL_GPUTextureSamplerBinding{prepassDepth->texture, sampler});
                    continue;
                }
                note = "a view's prepass depth has no GPU texture or no picture here, or is an array target";
                return false;
            }
            const ViewFallback& fallback = ViewFallbackOf(slot);
            if (fallback.texture == nullptr) {
                note = fallback.refused;
                return false;
            }
            out.push_back(SDL_GPUTextureSamplerBinding{fallback.texture, sampler});
        }
        return true;
    }

    void RecordPass3D(SDL_GPUCommandBuffer* cmd, const Target& on, const R::PassWrites& writes, const SDL_GPUColorTargetInfo& colour,
                      const R::Pass3D& pass, const LightBuffers* lights, SDL_GPUBuffer* ranges, const std::uint32_t vertexBase,
                      const std::uint32_t indexBase, const std::uint32_t instanceBase, FrameTally& tally) {
        SDL_GPUTexture* depthTexture = nullptr;
        bool undefined = false;
        if (pass.depth) {
            const auto it = targets.find(pass.depth->value);
            if (it == targets.end() || it->second.texture == nullptr) {
                // No depth to draw with (let go, never made, refused): as below.
                tally.skippedDraws += pass.draws.size();
                SDL_EndGPURenderPass(SDL_BeginGPURenderPass(cmd, &colour, 1, nullptr));
                return;
            }
            GPUTarget& t = it->second;
            GYO_ASSERT(t.isDepth && "a 3D pass's depth is a Depth target");
            if (t.size != on.size || t.samples != on.samples) {
                // On the data side the two are one size and of the same samples (the backend's caller asserts it,
                // FirstDepthOfAnotherSize, FirstDepthOfOtherSamples, and SupportedSamples keeps them so); here the main
                // target is the window's picture, whose size may differ from the data side's for a frame (a window
                // being dragged): the draws are skipped and counted, the colour as the rule says.
                tally.skippedDraws += pass.draws.size();
                SDL_EndGPURenderPass(SDL_BeginGPURenderPass(cmd, &colour, 1, nullptr));
                return;
            }
            depthTexture = t.texture;
            undefined = BeginWrite(t);
        } else if (EnsureDepth(*on.depth, on.size, on.samples, tally.lastRefusal)) {
            depthTexture = on.depth->texture;
        } else {
            // No depth to draw with: the pass's draws are skipped; the colour is still what the rule above says.
            tally.skippedDraws += pass.draws.size();
            SDL_EndGPURenderPass(SDL_BeginGPURenderPass(cmd, &colour, 1, nullptr));
            return;
        }
        RecordMeshes(cmd, on, writes, &colour, on.format, depthTexture, pass.clearDepth || undefined, pass.clipDepth, pass, std::span<const R::Draw3D>(pass.draws), pass.materials,
                     lights, ranges, &pass.lighting, vertexBase, indexBase, instanceBase, tally, nullptr,
                     pass.skybox ? &*pass.skybox : nullptr);
    }

    // Records one PassDepth on its Depth target (on): cleared to 1 unless the pass keeps it (or it has no picture
    // yet), no colour. On an Array or CubeArray target's layer: drawn on its scratch depth (the layer copied there first
    // when the pass keeps it), then copied into the layer (GPUTarget::shape).
    void RecordPassDepth(SDL_GPUCommandBuffer* cmd, const Target& on, const R::PassWrites& writes, const R::PassDepth& pass,
                         SDL_GPUBuffer* ranges, const std::uint32_t vertexBase, const std::uint32_t indexBase, const std::uint32_t instanceBase,
                         FrameTally& tally) {
        GYO_ASSERT(pass.layer < on.target->layers && "a depth-only pass's layer past its target's");
        const std::span<const R::DepthDraw> draws(pass.draws);
        if (!on.target->Layered()) {
            // Its normal target (a prepass's), cleared first: of the depth's size and samples on the data side
            // (PassDepth::normals); here one may be without a texture or, for a frame, of another size (made again at a
            // new size): the normals are not drawn (the draws counted as skipped), the depth is.
            std::optional<SDL_GPUColorTargetInfo> normals;
            SDL_GPUTextureFormat normalsFormat = SDL_GPU_TEXTUREFORMAT_INVALID;
            if (pass.normals) {
                const auto it = targets.find(pass.normals->value);
                if (it == targets.end() || it->second.texture == nullptr || it->second.size != on.size || it->second.samples != on.samples) {
                    // The depth is drawn all the same (the 3D pass after it keeps it); the normals are not (counted).
                    tally.skippedDraws += pass.draws.size();
                    tally.lastRefusal = "a depth-only pass's normal target has no GPU texture or is not of its depth's size and samples";
                } else {
                    GYO_ASSERT(!it->second.isDepth && !it->second.Layered() && "a depth-only pass's normals are a colour plane");
                    static_cast<void>(BeginWrite(it->second));
                    SDL_GPUColorTargetInfo colour{};
                    colour.texture = it->second.texture;
                    colour.load_op = SDL_GPU_LOADOP_CLEAR;
                    colour.store_op = SDL_GPU_STOREOP_STORE;
                    colour.clear_color = SDL_FColor{0.0F, 0.0F, 0.0F, 0.0F};
                    colour.cycle = true;
                    normals = colour;
                    normalsFormat = it->second.format;
                }
            }
            // Its motion target (a TAA camera's prepass's, D declaration 3.3 point 8), cleared to no motion, after the normals:
            // as the normals, one without a texture or of another size than the depth is not drawn (counted), the depth is.
            std::array<SDL_GPUColorTargetInfo, 2> colours{};
            std::uint32_t colourCount = 0;
            if (normals) colours[colourCount++] = *normals;
            std::optional<DepthMotion> motion;
            if (pass.motion) {
                const auto it = targets.find(pass.motion->value);
                if (it == targets.end() || it->second.texture == nullptr || it->second.size != on.size || it->second.samples != on.samples) {
                    tally.skippedDraws += pass.draws.size();
                    tally.lastRefusal = "a depth-only pass's motion target has no GPU texture or is not of its depth's size and samples";
                } else {
                    GYO_ASSERT(!it->second.isDepth && !it->second.Layered() && "a depth-only pass's motion is a colour plane");
                    static_cast<void>(BeginWrite(it->second));
                    SDL_GPUColorTargetInfo colour{};
                    colour.texture = it->second.texture;
                    colour.load_op = SDL_GPU_LOADOP_CLEAR;
                    colour.store_op = SDL_GPU_STOREOP_STORE;
                    colour.clear_color = SDL_FColor{0.0F, 0.0F, 0.0F, 0.0F};
                    colour.cycle = true;
                    colours[colourCount++] = colour;
                    motion = DepthMotion{it->second.format, normals.has_value(),
                                         vertexBase + static_cast<std::uint32_t>(pass.vertices.size() * sizeof(R::Vertex3D)),
                                         instanceBase + static_cast<std::uint32_t>(pass.instances.size() * sizeof(R::Instance3D)),
                                         Abi::ToPrepassMotionUniform(pass.motionClipFromWorld, pass.previousClipFromWorld)};
                }
            }
            const bool undefined = BeginWrite(*on.target);
            RecordMeshes(cmd, on, writes, colourCount > 0 ? colours.data() : nullptr, normalsFormat, on.texture, pass.clearDepth || undefined, pass.clipDepth, pass,
                         draws, pass.materials, nullptr, ranges, nullptr, vertexBase, indexBase, instanceBase, tally, motion ? &*motion : nullptr);
            if (pass.depthCopy) CopyDepth(cmd, on, *pass.depthCopy, tally);
            return;
        }
        GYO_ASSERT(!pass.normals && !pass.motion && !pass.depthCopy && "a depth-only pass on an array target writes no normals, no motion and no depth copy");
        // SDL_GPU 3.4 draws on no layer of an array or a cube array as depth on every backend (GPUTarget::shape): drawn
        // on the scratch depth, copied into the layer (and, for a pass that keeps the layer's depth, copied out of it
        // first). Without the scratch nothing is drawn on the layer: it is not begun.
        GPUTarget& t = *on.target;
        if (!EnsureDepth(t.scratch, t.size, SDL_GPU_SAMPLECOUNT_1, tally.lastRefusal)) {
            tally.skippedDraws += pass.draws.size();
            return;
        }
        const bool undefined = BeginWrite(t, pass.layer);
        const bool clear = pass.clearDepth || undefined;
        // Never cycled: the copies are ordered after the passes before them that read the array (one queue), and a
        // cycled array would lose the layers not drawn since.
        const auto copyLayer = [&](SDL_GPUTexture* from, const std::uint32_t fromLayer, SDL_GPUTexture* to, const std::uint32_t toLayer) {
            SDL_GPUTextureLocation source{};
            source.texture = from;
            source.layer = fromLayer;
            SDL_GPUTextureLocation destination{};
            destination.texture = to;
            destination.layer = toLayer;
            SDL_GPUCopyPass* copy = SDL_BeginGPUCopyPass(cmd);
            SDL_CopyGPUTextureToTexture(copy, &source, &destination, t.size.width, t.size.height, 1, false);
            SDL_EndGPUCopyPass(copy);
        };
        if (!clear) copyLayer(on.texture, pass.layer, t.scratch.texture, 0);
        RecordMeshes(cmd, on, writes, nullptr, SDL_GPU_TEXTUREFORMAT_INVALID, t.scratch.texture, clear, pass.clipDepth, pass, draws, pass.materials, nullptr, ranges,
                     nullptr, vertexBase, indexBase, instanceBase, tally);
        copyLayer(t.scratch.texture, 0, on.texture, pass.layer);
    }

    // Copies a depth-only pass's depth (on, a plane) whole into its copy (PassDepth::depthCopy; Bevy's prepass node,
    // bevy_core_pipeline/src/prepass/node.rs:245-253), a Depth target of its size and of one sample on the data side;
    // here one may be without a texture or, for a frame, of another size (made again at a new size): not copied, the
    // copy keeps no picture of this frame (a draw sampling it is skipped and counted, SampledOf), and why goes in
    // lastRefusal.
    void CopyDepth(SDL_GPUCommandBuffer* cmd, const Target& on, const R::TextureId copyId, FrameTally& tally) {
        const auto it = targets.find(copyId.value);
        if (it == targets.end() || it->second.texture == nullptr || it->second.size != on.size || it->second.format != on.format ||
            on.samples != SDL_GPU_SAMPLECOUNT_1 || it->second.samples != SDL_GPU_SAMPLECOUNT_1) {
            tally.lastRefusal = "a depth-only pass's depth copy has no GPU texture or is not of its depth's size, format and one sample";
            return;
        }
        GPUTarget& copy = it->second;
        GYO_ASSERT(copy.isDepth && !copy.Layered() && "a depth copy is a Depth plane");
        static_cast<void>(BeginWrite(copy));
        SDL_GPUTextureLocation source{};
        source.texture = on.texture;
        SDL_GPUTextureLocation destination{};
        destination.texture = copy.texture;
        SDL_GPUCopyPass* pass = SDL_BeginGPUCopyPass(cmd);
        // Cycled: the whole texture is written, so a frame still reading the last copy keeps it.
        SDL_CopyGPUTextureToTexture(pass, &source, &destination, on.size.width, on.size.height, 1, true);
        SDL_EndGPUCopyPass(pass);
    }

    // Records the draws of a pass that draws meshes, geometry its viewport, view, own geometry and instances: a 3D
    // pass's (Draw3D; colour: how its colour target starts, of format colourFormat, each draw with its material of
    // materials, the shader of the target's colour space, its textures bound in order and its values pushed, its blend
    // in its pipeline) or a depth-only pass's (DepthDraw; colour: its normal target's, of format colourFormat, drawn by
    // the Engine's prepass fragment stage, or none; a draw that names a material of materials takes its vertex stage
    // for the prepass, else the Engine's). depthTexture is the depth target, cleared to 1 when clearDepth, else as it is (and
    // stored, so a later pass may keep it or sample it). clipDepth: the pass's. lighting: a 3D pass's (its view's textures),
    // none for a depth-only pass. sky: a 3D pass's sky, drawn after its opaque depth-tested draws and before the rest (render sorts
    // them first, RD-26; Bevy draws it after its opaque and alpha-mask phases, bevy_core_pipeline/src/core_3d/main_opaque_pass_3d_node.rs:83-109).
    template <class Draw>
    void RecordMeshes(SDL_GPUCommandBuffer* cmd, const Target& on, const R::PassWrites& writes, const SDL_GPUColorTargetInfo* colour,
                      const SDL_GPUTextureFormat colourFormat, SDL_GPUTexture* depthTexture, const bool clearDepth, const bool clipDepth, const R::MeshGeometry& pass,
                      const std::span<const Draw> draws, const std::span<const R::ExtractedMaterial> materials, const LightBuffers* lights,
                      SDL_GPUBuffer* ranges, const R::ViewLighting* lighting, const std::uint32_t vertexBase, const std::uint32_t indexBase,
                      const std::uint32_t instanceBase, FrameTally& tally, const DepthMotion* motion = nullptr,
                      const R::PassSkybox* sky = nullptr) {
        constexpr bool kColour = std::is_same_v<Draw, R::Draw3D>;
        GYO_ASSERT((motion == nullptr || (!kColour && colour != nullptr)) && "a depth-only pass's motion is among its colour targets");
        GYO_ASSERT((sky == nullptr || (kColour && lighting != nullptr)) && "a sky is a 3D pass's");
        static_assert(kColour || std::is_same_v<Draw, R::DepthDraw>, "a 3D pass's draws or a depth-only pass's");
        GYO_ASSERT((colour != nullptr || !kColour) && "a 3D pass's draws on its colour");
        const R::TargetSize size = on.size;
        SDL_GPUDepthStencilTargetInfo depthTarget{};
        depthTarget.texture = depthTexture;
        depthTarget.clear_depth = 1.0F;
        // Cleared unless the pass keeps the depth of the passes before it (SDL cycles a target only when it is
        // cleared). Stored, so a later pass may keep it.
        depthTarget.load_op = clearDepth ? SDL_GPU_LOADOP_CLEAR : SDL_GPU_LOADOP_LOAD;
        depthTarget.store_op = SDL_GPU_STOREOP_STORE;
        depthTarget.stencil_load_op = SDL_GPU_LOADOP_DONT_CARE;
        depthTarget.stencil_store_op = SDL_GPU_STOREOP_DONT_CARE;
        depthTarget.cycle = clearDepth;
        const std::uint32_t colourTargets = colour == nullptr ? 0 : (motion != nullptr && motion->normals ? 2 : 1);
        SDL_GPURenderPass* render = SDL_BeginGPURenderPass(cmd, colour, colourTargets, &depthTarget);
        const R::PixelRect area = R::ViewportOf(pass, size);
        const bool drawable = area.width != 0 && area.height != 0;
        // Clip space lands on the viewport; clipping keeps every triangle inside it (no scissor needed).
        if (drawable) {
            const SDL_GPUViewport viewport{static_cast<float>(area.x), static_cast<float>(area.y), static_cast<float>(area.width),
                                           static_cast<float>(area.height), 0.0F, 1.0F};
            SDL_SetGPUViewport(render, &viewport);
        }
        // The pass's own geometry, when it has some (draws with mesh {}).
        const bool own = !pass.vertices.empty() && !pass.indices.empty() && vertices != nullptr && indices != nullptr;
        // Every draw's instances are there (a draw of none draws nothing).
        const bool instanced = !pass.instances.empty() && instances != nullptr;
        // One view for the whole pass: each instance's world is applied in the vertex shader.
        const Abi::Mesh3DViewUniform view = Abi::ToUniform(pass);
        SDL_PushGPUVertexUniformData(cmd, Abi::kMesh3DViewUniformSlot, &view, sizeof(view));
        // The pass's instances, bound once, at its first draw, after the draw's vertices (below): a draw names its range by
        // first_instance (as Bevy's draw_indexed(.., batch_range), bevy_pbr/src/render/mesh.rs:4734-4738); instance-rate
        // inputs start there on every backend (Vulkan firstInstance, D3D12 StartInstanceLocation, Metal baseInstance).
        // Only an instance id read in a shader would not (SDL_gpu.h, SDL_DrawGPUIndexedPrimitives); this one reads none.
        // Not before the loop: a sky drawn before the first draw would be drawn with the instance slot bound and the
        // vertex slot before it not, and SDL's D3D12 backend sets every slot up to the last bound
        // (SDL_gpu_d3d12.c:5028-5031: a null buffer read).
        bool boundInstances = false;
        // A TAA camera's prepass: its views for the motion fragment stages (the frame before's instances are bound
        // beside the pass's, at its first draw).
        if (motion != nullptr) SDL_PushGPUFragmentUniformData(cmd, 0, &motion->uniform, sizeof(motion->uniform));
        SDL_GPUGraphicsPipeline* boundPipeline = nullptr;
        SDL_GPUBuffer* boundVertices = nullptr;
        // Whether the pass's lights are bound (by its first lit draw), and its visibility ranges (by its first draw whose
        // vertex stage reads them).
        bool boundLights = false;
        bool boundRanges = false;
        std::vector<SDL_GPUTextureSamplerBinding> boundTextures;
        std::vector<SDL_GPUTextureSamplerBinding> bindings;
        // A material's vertex stage of the variant wanted (ResolveVariant: none, the Engine's; nullptr out), under
        // render's one rule. false: the draw draws nothing (counted, why in the tally).
        const auto vertexStageOf = [&](const R::ExtractedMaterial& of, const R::ShaderVariantKey wanted, const EmbeddedShader*& out) {
            out = nullptr;
            const R::ShaderId vertexId = R::ShaderIdFor(of, wanted);
            if (vertexId == R::ShaderId{}) return true;
            out = ShaderOf(vertexId);
            if (out == nullptr) {
                ++tally.skippedDraws;
                tally.lastRefusal = "no shader named " + NameOf(vertexId) + " for a material's vertex stage";
                return false;
            }
            GYO_ASSERT(out->stage == ShaderStage::Vertex && "a material's vertex variant is a vertex shader");
            if (const char* misfit = Abi::MaterialVertexMisfit(CountsOf(*out), of.parameters.size())) {
                GYO_ASSERT(of.fromContent && "a material C++ made fits its vertex shader (ShaderAbi.hpp's MaterialVertexMisfit)");
                ++tally.skippedDraws;
                tally.lastRefusal = std::string("a material from content and its vertex shader do not fit: ") + misfit;
                return false;
            }
            GYO_ASSERT((out->resources.storageBuffers == 0 || ranges != nullptr) &&
                       "a pass with a draw that reads the visibility ranges has them placed (PlaceVisibilityRanges)");
            if (out->resources.storageBuffers > 0 && ranges == nullptr) {
                ++tally.skippedDraws;
                tally.lastRefusal = "a material's vertex stage reads the visibility ranges of a pass without them";
                return false;
            }
            return true;
        };
        // The sky, once, before the draw render placed it at (PassSkybox::drawsBefore). It binds its own pipeline, fragment
        // sampler and fragment uniform, and draws no vertex buffer: what the draws after it bind again is forgotten. The
        // fragment storage buffers (the lights) are forgotten too, a pipeline of other resources having been bound; the
        // vertex storage buffer (the visibility ranges) is a vertex stage's binding the sky does not touch.
        bool skyDrawn = sky == nullptr || !drawable;
        const auto drawSky = [&] {
            RecordSkybox(render, cmd, on.space, colourFormat, on.samples, *sky, pass.worldFromView, *lighting, tally);
            skyDrawn = true;
            boundPipeline = nullptr;
            boundVertices = nullptr;
            boundTextures.clear();
            boundLights = false;
        };
        for (std::size_t d = 0; d < draws.size(); ++d) {
            const Draw& draw = draws[d];
            GYO_ASSERT(draw.instanceOffset <= pass.instances.size() && draw.instanceCount <= pass.instances.size() - draw.instanceOffset &&
                       "a draw's instances outside its pass");
            if (!skyDrawn && d == sky->drawsBefore) drawSky();
            if (draw.indexCount == 0 || draw.instanceCount == 0 || !drawable || !instanced) continue;
            SDL_GPUBufferBinding vb{};
            SDL_GPUBufferBinding ib{};
            // The frame before's vertices (a TAA camera's prepass): the pass's own beside its own (the same vertex offset
            // names both), a retained mesh's its own.
            SDL_GPUBufferBinding previousVb{};
            if (draw.mesh.value == 0) {
                GYO_ASSERT(draw.indexOffset <= pass.indices.size() && draw.indexCount <= pass.indices.size() - draw.indexOffset &&
                           "a draw's indices outside its pass");
                if (!own) continue;
                vb = SDL_GPUBufferBinding{vertices, vertexBase};
                ib = SDL_GPUBufferBinding{indices, indexBase};
                if (motion != nullptr) previousVb = SDL_GPUBufferBinding{vertices, motion->previousVertexBase};
            } else {
                const auto it = meshes.find(draw.mesh.value);
                if (it == meshes.end()) {
                    ++tally.skippedDraws;
                    continue;
                }
                GYO_ASSERT(draw.indexOffset <= it->second.indexCount && draw.indexCount <= it->second.indexCount - draw.indexOffset &&
                           "a draw's indices outside its mesh");
                vb = SDL_GPUBufferBinding{it->second.vertices, 0};
                ib = SDL_GPUBufferBinding{it->second.indices, 0};
                previousVb = vb;
            }
            std::optional<MeshColour> output;
            // The material's own vertex stage (nullptr: the Engine's).
            const EmbeddedShader* vertexStage = nullptr;
            const R::ExtractedMaterial* material = nullptr;
            Abi::LinearColourUniform linearTexels{};
            // Whether the draw's shader takes the linear colour uniform (a linear variant that declares it).
            bool pushLinear = false;
            // The lights' storage buffers the draw's shader declares (none: not lit).
            std::uint32_t lightBuffersRead = 0;
            if constexpr (kColour) {
                GYO_ASSERT(draw.material < materials.size() && "a 3D draw names a material of its pass");
                material = &materials[draw.material];
                // The material's shader of the target's colour space (RD-16): a material with none of that kind, or a
                // name the device does not carry, draws nothing.
                const bool linearTarget = on.space == R::ColourSpace::Linear;
                const R::ShaderId id = FragmentOf(*material, on, draw.crossfade);
                const EmbeddedShader* shader = ShaderOf(id);
                if (shader == nullptr) {
                    ++tally.skippedDraws;
                    tally.lastRefusal = id == R::ShaderId{} ? std::string("a material without a shader for this target's colour space")
                                                            : "no shader named " + NameOf(id) + " for a material";
                    continue;
                }
                GYO_ASSERT(shader->stage == ShaderStage::Fragment && "a material's shader is a fragment shader");
                // A material and its shader that do not fit (render's one rule): the data's error when the material is
                // from content, skipped and counted (RC-B1-7); a Programmer Error when C++ made both.
                if (const char* misfit = Abi::MaterialMisfit(CountsOf(*shader), material->textures.size(), material->parameters.size(), linearTarget)) {
                    GYO_ASSERT(material->fromContent && "a material C++ made fits its shader (ShaderAbi.hpp's MaterialMisfit)");
                    ++tally.skippedDraws;
                    tally.lastRefusal = std::string("a material from content and its shader do not fit: ") + misfit;
                    continue;
                }
                pushLinear = linearTarget && shader->resources.uniformBuffers > Abi::MaterialParameterBuffers(!material->parameters.empty());
                lightBuffersRead = shader->resources.storageBuffers;
                GYO_ASSERT((lightBuffersRead == 0 || lights != nullptr) && "a pass with a lit draw has its lights placed (PlaceLighting)");
                if (lightBuffersRead > 0 && lights == nullptr) {
                    ++tally.skippedDraws;
                    tally.lastRefusal = "a lit material's pass without its lights";
                    continue;
                }
                bindings.clear();
                bool sampled = true;
                // The view's textures the shader reads (render's ShaderAbi.hpp, kViewTextures): after the material's.
                const std::uint32_t viewTextures = shader->resources.viewTextures;
                for (std::size_t t = 0; t < material->textures.size() && sampled; ++t) {
                    const R::TextureId texture = material->textures[t];
                    const std::optional<Sampled> tex = SampledOf(texture);
                    sampled = tex && tex->Plane() && !SamplesOwnTarget(writes, texture);
                    if (!sampled) break;
                    bindings.push_back(SDL_GPUTextureSamplerBinding{tex->texture, tex->filter == R::TextureFilter::Nearest ? nearest : linear});
                    if (pushLinear) linearTexels.lanes[t] = tex->linear ? 1.0F : 0.0F;
                }
                if (!sampled) {
                    ++tally.skippedDraws;
                    tally.lastRefusal = "a material's texture has no GPU texture, is an array target, or is its pass's target";
                    continue;
                }
                if (viewTextures != 0 && !AppendViewTextures(viewTextures, *lighting, R::InPrepass(draw), writes, bindings, tally.lastRefusal)) {
                    ++tally.skippedDraws;
                    continue;
                }
                // Its vertex stage, when it has one of its own (ResolveVariant: none, the Engine's), under the same rule.
                if (!vertexStageOf(*material, R::VertexKey(R::ShaderPass::Main, draw.crossfade), vertexStage)) continue;
                output = MeshColour{shader, colourFormat, draw.blend};
            } else {
                // A draw that names a material: its prepass vertex stage (else its main one, else the Engine's), so the
                // depth is where the 3D pass draws the mesh (render's ResolveVariantBy; Bevy's takes the prepass vertex
                // shader, else its default one, bevy_pbr/src/prepass/mod.rs:655-666).
                if (draw.material) {
                    GYO_ASSERT(*draw.material < materials.size() && "a depth draw names a material of its pass");
                    material = &materials[*draw.material];
                    if (!vertexStageOf(*material, R::VertexKey(R::ShaderPass::Prepass, draw.crossfade), vertexStage)) continue;
                }
                if (motion != nullptr) {
                    // A material's own vertex stage gives no position of the frame before: its static fragment stage.
                    const std::size_t index = (motion->normals ? 4 : 0) + (vertexStage != nullptr ? 2 : 0) + (draw.crossfade ? 1 : 0);
                    output = MeshColour{prepassMotionFragments[index], motion->normals ? colourFormat : motion->format, R::BlendMode::Opaque};
                } else if (colour != nullptr) {
                    output = MeshColour{draw.crossfade ? prepassNormalDither : prepassNormal, colourFormat, R::BlendMode::Opaque};
                }
            }
            const SDL_GPUTextureFormat secondFormat = motion != nullptr && motion->normals ? motion->format : SDL_GPU_TEXTUREFORMAT_INVALID;
            SDL_GPUGraphicsPipeline* pipeline =
                Pipeline3DFor(output, vertexStage, on.samples, draw, clipDepth, tally.lastRefusal, secondFormat, motion != nullptr && vertexStage == nullptr);
            if (pipeline == nullptr) {
                ++tally.skippedDraws;
                continue;
            }
            if (pipeline != boundPipeline) {
                SDL_BindGPUGraphicsPipeline(render, pipeline);
                boundPipeline = pipeline;
            }
            // The pass's own geometry and each mesh are in buffers of their own: bound when the draw names other ones.
            if (vb.buffer != boundVertices) {
                SDL_BindGPUVertexBuffers(render, Abi::kMesh3DVertexSlot, &vb, 1);
                SDL_BindGPUIndexBuffer(render, &ib, SDL_GPU_INDEXELEMENTSIZE_32BIT);
                if (motion != nullptr) SDL_BindGPUVertexBuffers(render, Abi::kPrepassMotionPreviousVertexSlot, &previousVb, 1);
                boundVertices = vb.buffer;
            }
            if (!boundInstances) {
                const SDL_GPUBufferBinding instanceBinding{instances, instanceBase};
                SDL_BindGPUVertexBuffers(render, Abi::kMesh3DInstanceSlot, &instanceBinding, 1);
                // A TAA camera's prepass: the frame before's instances (the same first_instance names both).
                if (motion != nullptr) {
                    const SDL_GPUBufferBinding previousBinding{instances, motion->previousInstanceBase};
                    SDL_BindGPUVertexBuffers(render, Abi::kPrepassMotionPreviousInstanceSlot, &previousBinding, 1);
                }
                boundInstances = true;
            }
            if constexpr (kColour) {
                const auto same = [](const SDL_GPUTextureSamplerBinding& a, const SDL_GPUTextureSamplerBinding& b) {
                    return a.texture == b.texture && a.sampler == b.sampler;
                };
                if (!bindings.empty() && !std::equal(bindings.begin(), bindings.end(), boundTextures.begin(), boundTextures.end(), same)) {
                    SDL_BindGPUFragmentSamplers(render, Abi::kMaterialFirstTextureSlot, bindings.data(), static_cast<std::uint32_t>(bindings.size()));
                    boundTextures = bindings;
                }
                // The material's values for this draw (push uniforms stay until pushed again: SDL_gpu.h:294-297).
                if (!material->parameters.empty()) {
                    SDL_PushGPUFragmentUniformData(cmd, Abi::kMaterialParametersSlot, material->parameters.data(),
                                                   static_cast<std::uint32_t>(material->parameters.size()));
                }
                if (pushLinear) {
                    SDL_PushGPUFragmentUniformData(cmd, Abi::LinearColourSlotOf(!material->parameters.empty()), &linearTexels, sizeof(linearTexels));
                }
                // The view's lights, once per pass (its pair, both bound whatever the shader reads of them).
                if (lightBuffersRead > 0 && !boundLights) {
                    SDL_GPUBuffer* buffers[2]{};
                    buffers[Abi::kLightingViewSlot] = lights->view;
                    buffers[Abi::kLightingPointsSlot] = lights->points;
                    SDL_BindGPUFragmentStorageBuffers(render, Abi::kLightingViewSlot, buffers, 2);
                    boundLights = true;
                }
            }
            // The material's values to a vertex stage that declares them (the view's uniform and the parameters').
            if (vertexStage != nullptr && vertexStage->resources.uniformBuffers > 1) {
                SDL_PushGPUVertexUniformData(cmd, Abi::kMaterialVertexParametersSlot, material->parameters.data(),
                                             static_cast<std::uint32_t>(material->parameters.size()));
            }
            // The pass's visibility ranges, once per pass (PlaceVisibilityRanges placed them, or one of zeros), for a
            // vertex stage that reads them: a material's that declares them, the Engine's dithered one.
            const bool readsRanges = vertexStage != nullptr ? vertexStage->resources.storageBuffers > 0 : draw.crossfade;
            if (readsRanges && !boundRanges) {
                SDL_BindGPUVertexStorageBuffers(render, Abi::kMeshVisibilityRangesSlot, &ranges, 1);
                boundRanges = true;
            }
            const auto firstVertex = static_cast<std::int32_t>(draw.vertexOffset);
            SDL_DrawGPUIndexedPrimitives(render, draw.indexCount, draw.instanceCount, draw.indexOffset, firstVertex, draw.instanceOffset);
        }
        if (!skyDrawn) drawSky();
        SDL_EndGPURenderPass(render);
    }

    // Records one PassResolve on its target (on, a render target: render's PassResolve names one): a render pass on its
    // source that keeps what is there and resolves it into the target at its store (SDL_GPU's STOREOP_RESOLVE,
    // SDL_gpu.h:657: the source's samples are not written back, and what it holds after is undefined, RP-3), the
    // target's picture replaced whole. A source the device made with one sample (it takes no more for its format;
    // counted when made) is copied instead. Nothing is done, and it is counted as a skipped draw, when the source has no
    // GPU texture or here is of another size.
    void RecordPassResolve(SDL_GPUCommandBuffer* cmd, const Target& on, const R::PassResolve& pass, FrameTally& tally) {
        const auto it = targets.find(pass.source.value);
        if (it == targets.end() || it->second.texture == nullptr || it->second.size != on.size) {
            ++tally.skippedDraws;
            return;
        }
        const GPUTarget& source = it->second;
        static_cast<void>(BeginWrite(*on.target));
        if (source.samples == SDL_GPU_SAMPLECOUNT_1) {
            SDL_GPUTextureLocation from{};
            from.texture = source.texture;
            SDL_GPUTextureLocation to{};
            to.texture = on.texture;
            SDL_GPUCopyPass* copy = SDL_BeginGPUCopyPass(cmd);
            SDL_CopyGPUTextureToTexture(copy, &from, &to, on.size.width, on.size.height, 1, false);
            SDL_EndGPUCopyPass(copy);
            return;
        }
        SDL_GPUColorTargetInfo colour{};
        colour.texture = source.texture;
        colour.load_op = SDL_GPU_LOADOP_LOAD;
        colour.store_op = SDL_GPU_STOREOP_RESOLVE;
        colour.resolve_texture = on.texture;
        SDL_EndGPURenderPass(SDL_BeginGPURenderPass(cmd, &colour, 1, nullptr));
    }

    // Records one PassCompute: its compute shader over its groups, its inputs bound in order at its samplers (each by its
    // filter, a Depth target by the nearest), its outputs' levels at its read-write storage textures, its parameters
    // pushed (Bevy's SSAO nodes, bevy_pbr/src/ssao/mod.rs:221-276). Each output target holds at that level what the
    // shader wrote (never cycled: what it did not write, and the other levels, keep what they had). Nothing runs, and the pass is counted as a skipped draw,
    // when the device carries no shader of its name, an input has no GPU texture here or is an array target, an output
    // has no GPU texture or not that level here (its levels are as many as its size has), or SDL refuses the pipeline.
    void RecordPassCompute(SDL_GPUCommandBuffer* cmd, const R::PassWrites& writes, const R::PassCompute& pass, FrameTally& tally) {
        GYO_ASSERT(!pass.outputs.empty() && "a compute pass writes at least one output");
        GYO_ASSERT(pass.groups[0] > 0 && pass.groups[1] > 0 && pass.groups[2] > 0 && "a compute pass runs at least one group along each axis");
        const auto skip = [&](std::string why) {
            ++tally.skippedDraws;
            if (!why.empty()) tally.lastRefusal = std::move(why);
        };
        const EmbeddedShader* shader = ShaderOf(pass.shader);
        if (shader == nullptr) return skip("no shader named " + NameOf(pass.shader) + " for a compute pass");
        GYO_ASSERT(shader->stage == ShaderStage::Compute && "a compute pass's shader is a compute shader");
        GYO_ASSERT(shader->resources.samplers == pass.inputs.size() && shader->resources.readWriteStorageTextures == pass.outputs.size() &&
                   shader->resources.uniformBuffers == (pass.parameters.empty() ? 0U : 1U) && shader->resources.storageTextures == 0 &&
                   shader->resources.storageBuffers == 0 && shader->resources.readWriteStorageBuffers == 0 &&
                   "a compute pass fits its built-in shader");
        std::vector<SDL_GPUTextureSamplerBinding> bindings;
        for (const R::TextureId input : pass.inputs) {
            GYO_ASSERT(!SamplesOwnTarget(writes, input) && "a compute pass samples none of its outputs");
            const std::optional<Sampled> in = SampledOf(input);
            if (!in || !in->Plane()) return skip("a compute pass's input has no GPU texture or no picture here, or is an array target or a cube");
            bindings.push_back(SDL_GPUTextureSamplerBinding{in->texture, in->filter == R::TextureFilter::Nearest ? nearest : linear});
        }
        std::vector<SDL_GPUStorageTextureReadWriteBinding> outputs;
        std::vector<const GPUTarget*> written;
        for (const R::ComputeOutput& output : pass.outputs) {
            const auto it = targets.find(output.target.value);
            if (it == targets.end() || it->second.texture == nullptr || output.level >= it->second.levels) {
                return skip("a compute pass's output has no GPU texture or not that level here");
            }
            GYO_ASSERT(it->second.storage && !it->second.Layered() && it->second.samples == SDL_GPU_SAMPLECOUNT_1 &&
                       "a compute pass's output is a storage plane of one sample");
            SDL_GPUStorageTextureReadWriteBinding binding{};
            binding.texture = it->second.texture;
            binding.mip_level = output.level;
            binding.layer = 0;
            binding.cycle = false;
            outputs.push_back(binding);
            written.push_back(&it->second);
        }
        SDL_GPUComputePipeline* pipeline = PipelineComputeFor(*shader, tally.lastRefusal);
        if (pipeline == nullptr) return skip({});
        for (const GPUTarget* target : written) static_cast<void>(BeginWrite(*target));
        SDL_GPUComputePass* compute = SDL_BeginGPUComputePass(cmd, outputs.data(), static_cast<std::uint32_t>(outputs.size()), nullptr, 0);
        SDL_BindGPUComputePipeline(compute, pipeline);
        if (!bindings.empty()) SDL_BindGPUComputeSamplers(compute, 0, bindings.data(), static_cast<std::uint32_t>(bindings.size()));
        if (!pass.parameters.empty()) {
            SDL_PushGPUComputeUniformData(cmd, 0, pass.parameters.data(), static_cast<std::uint32_t>(pass.parameters.size()));
        }
        SDL_DispatchGPUCompute(compute, pass.groups[0], pass.groups[1], pass.groups[2]);
        SDL_EndGPUComputePass(compute);
    }

    // Records one PassFullscreen on its target (colour: how it starts): one triangle over its viewport with its
    // fragment shader, its inputs bound in order and its parameters pushed. Nothing is drawn, and the pass is counted
    // as a skipped draw, when the device carries no shader of its name, an input has no GPU texture or is the pass's own
    // target, or SDL refuses the pipeline.
    void RecordPassFullscreen(SDL_GPUCommandBuffer* cmd, const Target& on, const R::PassWrites& writes, const SDL_GPUColorTargetInfo& colour,
                              const R::PassFullscreen& pass, FrameTally& tally) {
        // Its other targets (PassFullscreen::moreTargets: a TAA pass's next history), after its own: each a colour plane
        // of the target's size and samples, else the pass is not drawn (counted). Kept where the pass draws nothing (its
        // viewport's outside) unless never drawn before.
        std::vector<SDL_GPUColorTargetInfo> colours{colour};
        std::vector<SDL_GPUTextureFormat> moreFormats;
        for (const R::TextureId more : pass.moreTargets) {
            const auto it = targets.find(more.value);
            if (it == targets.end() || it->second.texture == nullptr || it->second.isDepth || it->second.Layered() || it->second.size != on.size ||
                it->second.samples != on.samples) {
                ++tally.skippedDraws;
                tally.lastRefusal = "a full-screen pass's other target has no GPU texture or is not a colour plane of its target's size and samples";
                return;
            }
            const bool undefined = BeginWrite(it->second);
            SDL_GPUColorTargetInfo info{};
            info.texture = it->second.texture;
            info.load_op = undefined ? SDL_GPU_LOADOP_CLEAR : SDL_GPU_LOADOP_LOAD;
            info.store_op = SDL_GPU_STOREOP_STORE;
            colours.push_back(info);
            moreFormats.push_back(it->second.format);
        }
        SDL_GPURenderPass* render = SDL_BeginGPURenderPass(cmd, colours.data(), static_cast<std::uint32_t>(colours.size()), nullptr);
        const R::PixelRect area = R::ViewportOf(pass, on.size);
        const EmbeddedShader* shader = ShaderOf(pass.shader);
        const auto skip = [&](std::string why) {
            ++tally.skippedDraws;
            if (!why.empty()) tally.lastRefusal = std::move(why);
            SDL_EndGPURenderPass(render);
        };
        if (area.width == 0 || area.height == 0) {
            SDL_EndGPURenderPass(render);
            return;
        }
        if (shader == nullptr) return skip("no shader named " + NameOf(pass.shader) + " for a full-screen pass");
        GYO_ASSERT(shader->stage == ShaderStage::Fragment && "a full-screen pass's shader is a fragment shader");
        // A pass and its shader that do not fit (render's one rule): the data's error when the shader is a game's,
        // skipped and counted (RC-B1-7); a Programmer Error for a built-in one.
        if (const char* misfit = Abi::FullscreenMisfit(CountsOf(*shader), pass.inputs.size(), pass.parameters.size())) {
            GYO_ASSERT(IsLoaded(pass.shader) && "a full-screen pass fits its built-in shader (ShaderAbi.hpp's FullscreenMisfit)");
            return skip(std::string("a game shader and its full-screen pass do not fit: ") + misfit);
        }
        std::vector<SDL_GPUTextureSamplerBinding> bindings;
        for (const R::TextureId input : pass.inputs) {
            const std::optional<Sampled> in = SampledOf(input);
            if (!in || !in->Plane() || SamplesOwnTarget(writes, input)) return skip({});
            bindings.push_back(SDL_GPUTextureSamplerBinding{in->texture, in->filter == R::TextureFilter::Nearest ? nearest : linear});
        }
        SDL_GPUGraphicsPipeline* pipeline = PipelineFullscreenFor(*shader, on.format, pass.blend, on.samples, tally.lastRefusal, moreFormats);
        if (pipeline == nullptr) return skip({});
        const SDL_GPUViewport viewport{static_cast<float>(area.x), static_cast<float>(area.y), static_cast<float>(area.width),
                                       static_cast<float>(area.height), 0.0F, 1.0F};
        SDL_SetGPUViewport(render, &viewport);
        SDL_BindGPUGraphicsPipeline(render, pipeline);
        if (!bindings.empty()) {
            SDL_BindGPUFragmentSamplers(render, Abi::kFullscreenFirstInputSlot, bindings.data(), static_cast<std::uint32_t>(bindings.size()));
        }
        if (!pass.parameters.empty()) {
            SDL_PushGPUFragmentUniformData(cmd, Abi::kFullscreenParametersSlot, pass.parameters.data(),
                                           static_cast<std::uint32_t>(pass.parameters.size()));
        }
        SDL_DrawGPUPrimitives(render, Abi::kFullscreenVertices, 1, 0, 0);
        SDL_EndGPURenderPass(render);
    }
};

bool GPUDevice::ValidationWith(const std::optional<bool> asked) {
    return ValidationFrom(asked, SDL_getenv(kValidationVariable));
}

Engine::Base::Result<std::unique_ptr<GPUDevice>, DeviceFailure> GPUDevice::Create(SDL::NativeWindow* window, const bool validation) {
    RequireMainThread();
    using Engine::Base::Err;
    auto state = std::make_unique<State>();
    SDL::ForwardSDLLog();
    // SDL's global state (sdl.zh-Hant.md section 2): os owns the signals; the hint is read when SDL's events start.
    static_cast<void>(SDL_SetHint(SDL_HINT_NO_SIGNAL_HANDLERS, "1"));
    state->videoStarted = SDL_InitSubSystem(SDL_INIT_VIDEO);
    std::string startError = state->videoStarted ? std::string() : SDLError("SDL_InitSubSystem(VIDEO)");
    static_cast<void>(SDL_ResetHint(SDL_HINT_NO_SIGNAL_HANDLERS));
    if (!state->videoStarted) return Err(DeviceFailure::Make(DeviceFailureCode::VideoFailed, std::move(startError)));

    // The passes' built-in shaders, by their sources' names (render's ShaderAbi.hpp), and where each goes.
    struct BuiltIn {
        std::string_view source;
        SDL_GPUShader* State::*made;
        const EmbeddedShader* shader = nullptr;
    };
    BuiltIn builtIns[] = {
        {Abi::kPass2DVertexSource, &State::vertex},         {Abi::kPass2DFragmentSource, &State::fragment},
        {Abi::kMesh3DVertexSource, &State::meshVertex},     {Abi::kPass2DLinearFragmentSource, &State::fragmentLinear},
        {Abi::kDepthVertexSource, &State::depthVertex},     {Abi::kDepthFragmentSource, &State::depthFragment},
        {Abi::kFullscreenVertexSource, &State::fullscreenVertex},
    };
    SDL_GPUShaderFormat formats = ~SDL_GPUShaderFormat{0};
    for (BuiltIn& builtIn : builtIns) {
        builtIn.shader = FindEmbeddedShader(Abi::ShaderName(builtIn.source));
        GYO_ASSERT(builtIn.shader != nullptr && "the passes' shaders are compiled into sdl_gpu");
    }
    // Every embedded shader (the ones made when a pass or a material first names them too). A game shader is compiled
    // to this build's formats by the same tool (its variant without this device's format draws nothing, counted).
    for (const EmbeddedShader& embedded : EmbeddedShaders()) formats &= FormatsOf(embedded);
    // Whoever asks for the validation wants to read it, and SDL's log shows only errors of the GPU by default. Only ever
    // widened: a log already set wider (SDL_LOGGING) stays so.
    if (validation && SDL_GetLogPriority(SDL_LOG_CATEGORY_GPU) > SDL_LOG_PRIORITY_INFO) {
        SDL_SetLogPriority(SDL_LOG_CATEGORY_GPU, SDL_LOG_PRIORITY_INFO);
    }
    state->device = SDL_CreateGPUDevice(formats, validation, nullptr);
    if (state->device == nullptr) return Err(DeviceFailure::Make(DeviceFailureCode::DeviceFailed, SDLError("SDL_CreateGPUDevice")));
    state->validation = validation;
    state->driver = SDL_GetGPUDeviceDriver(state->device);
    // SDL_gpu.h:2448: every property is optional; a driver that does not say the name leaves it empty.
    if (const char* name = SDL_GetStringProperty(SDL_GetGPUDeviceProperties(state->device), SDL_PROP_GPU_DEVICE_NAME_STRING, nullptr)) {
        state->deviceName = name;
    }
    if (window != nullptr) {
        auto* sdlWindow = reinterpret_cast<SDL_Window*>(window);
        if (!SDL_ClaimWindowForGPUDevice(state->device, sdlWindow)) {
            return Err(DeviceFailure::Make(DeviceFailureCode::ClaimFailed, SDLError("SDL_ClaimWindowForGPUDevice")));
        }
        state->window = sdlWindow;
        state->compositing = KeepComposited(sdlWindow);
    }
    std::string error;
    for (const BuiltIn& builtIn : builtIns) {
        state.get()->*builtIn.made = MakeShader(state->device, *builtIn.shader, error);
        if (state.get()->*builtIn.made == nullptr) return Err(DeviceFailure::Make(DeviceFailureCode::SetupFailed, std::move(error)));
    }
    for (const SDL_GPUTextureFormat format : kDepthFormats) {
        if (SDL_GPUTextureSupportsFormat(state->device, format, SDL_GPU_TEXTURETYPE_2D, State::kDepthTargetUsage)) {
            state->depthFormat = format;
            break;
        }
    }
    if (state->depthFormat == SDL_GPU_TEXTUREFORMAT_INVALID) {
        return Err(DeviceFailure::Make(DeviceFailureCode::SetupFailed,
                                       "the device supports none of D32_FLOAT, D24_UNORM, D16_UNORM as a sampled depth target"));
    }
    state->prepassNormal = FindEmbeddedShader(Abi::ShaderName(Abi::kPrepassNormalFragmentSource));
    state->meshVertexDither = FindEmbeddedShader(Abi::ShaderName(Abi::kMesh3DDitherVertexSource));
    state->depthFragmentDither = FindEmbeddedShader(Abi::ShaderName(Abi::kDepthDitherFragmentSource));
    state->prepassNormalDither = FindEmbeddedShader(Abi::ShaderName(Abi::kPrepassNormalDitherFragmentSource));
    GYO_ASSERT(state->prepassNormal != nullptr && state->meshVertexDither != nullptr && state->depthFragmentDither != nullptr &&
               state->prepassNormalDither != nullptr && "the Engine's prepass and dithered mesh stages are compiled into sdl_gpu");
    state->prepassMotionVertex = FindEmbeddedShader(Abi::ShaderName(Abi::kPrepassMotionVertexSource));
    state->prepassMotionVertexDither = FindEmbeddedShader(Abi::ShaderName(Abi::kPrepassMotionDitherVertexSource));
    for (std::size_t i = 0; i < state->prepassMotionFragments.size(); ++i) {
        state->prepassMotionFragments[i] = FindEmbeddedShader(Abi::ShaderName(Abi::PrepassMotionFragmentSource((i & 4) != 0, (i & 2) != 0, (i & 1) != 0)));
        GYO_ASSERT(state->prepassMotionFragments[i] != nullptr && "the Engine's motion prepass stages are compiled into sdl_gpu");
    }
    GYO_ASSERT(state->prepassMotionVertex != nullptr && state->prepassMotionVertexDither != nullptr &&
               "the Engine's motion prepass stages are compiled into sdl_gpu");
    state->skyboxVertex = FindEmbeddedShader(Abi::ShaderName(Abi::kSkyboxVertexSource));
    state->skyboxFragment = FindEmbeddedShader(Abi::ShaderName(Abi::kSkyboxFragmentSource));
    state->skyboxLinearFragment = FindEmbeddedShader(Abi::ShaderName(Abi::kSkyboxLinearFragmentSource));
    GYO_ASSERT(state->skyboxVertex != nullptr && state->skyboxFragment != nullptr && state->skyboxLinearFragment != nullptr &&
               "the sky's stages are compiled into sdl_gpu");
    state->linear = MakeSampler(state->device, SDL_GPU_FILTER_LINEAR);
    state->nearest = MakeSampler(state->device, SDL_GPU_FILTER_NEAREST);
    state->comparison = MakeComparisonSampler(state->device);
    if (state->linear == nullptr || state->nearest == nullptr || state->comparison == nullptr) {
        return Err(DeviceFailure::Make(DeviceFailureCode::SetupFailed, SDLError("SDL_CreateGPUSampler")));
    }
    // The white texture (TextureId{}): one opaque white pixel.
    state->white.texture = state->MakeTexture(1, 1, SDL_GPU_TEXTUREUSAGE_SAMPLER, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, SDL_GPU_SAMPLECOUNT_1, error);
    state->white.width = 1;
    state->white.height = 1;
    if (state->white.texture == nullptr) return Err(DeviceFailure::Make(DeviceFailureCode::SetupFailed, std::move(error)));
    SDL_GPUCommandBuffer* cmd = SDL_AcquireGPUCommandBuffer(state->device);
    if (cmd == nullptr) return Err(DeviceFailure::Make(DeviceFailureCode::SetupFailed, SDLError("SDL_AcquireGPUCommandBuffer")));
    if (!state->EnsureTransfer(4, error)) {
        SDL_CancelGPUCommandBuffer(cmd);
        return Err(DeviceFailure::Make(DeviceFailureCode::SetupFailed, std::move(error)));
    }
    auto* mapped = static_cast<std::uint8_t*>(SDL_MapGPUTransferBuffer(state->device, state->transfer, false));
    if (mapped == nullptr) {
        SDL_CancelGPUCommandBuffer(cmd);
        return Err(DeviceFailure::Make(DeviceFailureCode::SetupFailed, SDLError("SDL_MapGPUTransferBuffer")));
    }
    std::memset(mapped, 255, 4);
    SDL_UnmapGPUTransferBuffer(state->device, state->transfer);
    SDL_GPUCopyPass* copy = SDL_BeginGPUCopyPass(cmd);
    SDL_GPUTextureTransferInfo source{};
    source.transfer_buffer = state->transfer;
    SDL_GPUTextureRegion destination{};
    destination.texture = state->white.texture;
    destination.w = 1;
    destination.h = 1;
    destination.d = 1;
    SDL_UploadToGPUTexture(copy, &source, &destination, false);
    SDL_EndGPUCopyPass(copy);
    if (!SDL_SubmitGPUCommandBuffer(cmd)) {
        return Err(DeviceFailure::Make(DeviceFailureCode::SetupFailed, SDLError("SDL_SubmitGPUCommandBuffer")));
    }
    // The view's fallbacks: a device that cannot make one still draws everything else (a draw whose shader reads that
    // slot is then skipped and counted, AppendViewTextures).
    state->whiteFallback = ViewFallback{state->white.texture, {}};
    state->MakeViewFallbacks();
    return std::unique_ptr<GPUDevice>(new GPUDevice(std::move(state)));
}

GPUDevice::GPUDevice(std::unique_ptr<State> state) : state_(std::move(state)) {}

GPUDevice::~GPUDevice() {
    RequireMainThread();
    state_.reset();
}

FrameOutcome GPUDevice::Submit(const std::span<const R::TextureOp> asks, const std::span<const R::MeshOp> meshAsks,
                               const R::RenderCommands& commands, const R::RenderShaders& shaders, FrameTally& tally,
                               R::RenderFrameReceipt& receipt) {
    RequireMainThread();
    GYO_ASSERT(state_->window != nullptr && "Submit needs the window (a device without one only Captures)");
    // The frames handed before, looked at twice, without waiting: before the swapchain's wait (the tighter bound when
    // they were done by then) and after it (the wait lets a frame in flight finish).
    state_->LookAtFences();
    SDL_GPUCommandBuffer* cmd = SDL_AcquireGPUCommandBuffer(state_->device);
    if (cmd == nullptr) {
        lastError_ = SDLError("SDL_AcquireGPUCommandBuffer");
        return FrameOutcome::Failed;
    }
    state_->BeginFrame(commands, shaders);
    // The window's picture first: the render targets are drawn whether the window gives one (a minimized window does
    // not) or not.
    SDL_GPUTexture* swapchain = nullptr;
    std::uint32_t width = 0;
    std::uint32_t height = 0;
    const bool acquired = SDL_WaitAndAcquireGPUSwapchainTexture(cmd, state_->window, &swapchain, &width, &height);
    if (!acquired) lastError_ = SDLError("SDL_WaitAndAcquireGPUSwapchainTexture");
    std::optional<State::Target> main;
    if (acquired && swapchain != nullptr) {
        main = State::Target{swapchain, SDL_GetGPUSwapchainTextureFormat(state_->device, state_->window), R::TargetSize{width, height},
                             &state_->depth, nullptr};
    }
    state_->LookAtFences();
    std::string error;
    const bool uploaded = state_->DrawFrame(cmd, asks, meshAsks, commands, shaders, main, state_->timing, tally, error, receipt);
    if (!uploaded) lastError_ = std::move(error);
    // Not waited for: a later Submit looks at its fence (the frame seen done, render-pipeline declaration 15.9).
    if (state_->Hand(cmd, receipt) == nullptr) {
        lastError_ = SDLError("SDL_SubmitGPUCommandBufferAndAcquireFence");
        return FrameOutcome::Failed;
    }
    if (!acquired || !uploaded) return FrameOutcome::Failed;
    return main ? FrameOutcome::Shown : FrameOutcome::Skipped;
}

Engine::Base::Result<CapturedImage, CaptureFailure> GPUDevice::Capture(const std::span<const R::TextureOp> asks,
                                                                    const std::span<const R::MeshOp> meshAsks,
                                                                    const R::RenderCommands& commands, const R::RenderShaders& shaders,
                                                                    const R::TargetSize size, FrameTally& tally,
                                                                    R::RenderFrameReceipt& receipt) {
    RequireMainThread();
    const auto Err = [](std::string text) { return Engine::Base::Err(CaptureFailure::Make(CaptureFailureCode::Refused, std::move(text))); };
    GYO_ASSERT(size.width > 0 && size.height > 0 && "a capture of zero size");
    SDL_GPUDevice* device = state_->device;
    std::string made;
    SDL_GPUTexture* target =
        state_->MakeTexture(size.width, size.height, SDL_GPU_TEXTUREUSAGE_COLOR_TARGET, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, SDL_GPU_SAMPLECOUNT_1, made);
    if (target == nullptr) return Err(std::move(made));
    const std::uint32_t bytes = size.width * size.height * 4;
    SDL_GPUTransferBufferCreateInfo downloadInfo{};
    downloadInfo.usage = SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD;
    downloadInfo.size = bytes;
    SDL_GPUTransferBuffer* download = SDL_CreateGPUTransferBuffer(device, &downloadInfo);
    const auto cleanup = [&] {
        if (download != nullptr) SDL_ReleaseGPUTransferBuffer(device, download);
        SDL_ReleaseGPUTexture(device, target);
    };
    if (download == nullptr) {
        cleanup();
        return Err(SDLError("SDL_CreateGPUTransferBuffer"));
    }
    SDL_GPUCommandBuffer* cmd = SDL_AcquireGPUCommandBuffer(device);
    if (cmd == nullptr) {
        cleanup();
        return Err(SDLError("SDL_AcquireGPUCommandBuffer"));
    }
    // The picture stands for the main target this frame.
    std::string error;
    const State::Target main{target, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, size, &state_->depth, nullptr};
    state_->LookAtFences();
    state_->BeginFrame(commands, shaders);
    if (!state_->DrawFrame(cmd, asks, meshAsks, commands, shaders, main, state_->timing, tally, error, receipt)) {
        SDL_CancelGPUCommandBuffer(cmd);
        cleanup();
        return Err(std::move(error));
    }
    SDL_GPUCopyPass* copy = SDL_BeginGPUCopyPass(cmd);
    SDL_GPUTextureRegion source{};
    source.texture = target;
    source.w = size.width;
    source.h = size.height;
    source.d = 1;
    SDL_GPUTextureTransferInfo destination{};
    destination.transfer_buffer = download;
    destination.pixels_per_row = size.width;
    destination.rows_per_layer = size.height;
    SDL_DownloadFromGPUTexture(copy, &source, &destination);
    SDL_EndGPUCopyPass(copy);
    SDL_GPUFence* fence = state_->Hand(cmd, receipt);
    if (fence == nullptr) {
        cleanup();
        return Err(SDLError("SDL_SubmitGPUCommandBufferAndAcquireFence"));
    }
    // The fence stays the device's (Hand): waited for here (the read back), then looked at, which lets it go.
    const bool waited = SDL_WaitForGPUFences(device, true, &fence, 1);
    state_->LookAtFences();
    if (!waited) {
        cleanup();
        return Err(SDLError("SDL_WaitForGPUFences"));
    }
    const auto* mapped = static_cast<const std::uint8_t*>(SDL_MapGPUTransferBuffer(device, download, false));
    if (mapped == nullptr) {
        cleanup();
        return Err(SDLError("SDL_MapGPUTransferBuffer"));
    }
    CapturedImage image{size, std::vector<std::uint8_t>(mapped, mapped + bytes)};
    SDL_UnmapGPUTransferBuffer(device, download);
    cleanup();
    return image;
}

namespace {

// The composition SDL_ClaimWindowForGPUDevice gives the window (SDR: render's 2D pass blends bytes as stored); setting
// the present mode keeps it. HDR changes both.
constexpr SDL_GPUSwapchainComposition kSwapchainComposition = SDL_GPU_SWAPCHAINCOMPOSITION_SDR;

SDL_GPUPresentMode SDLPresentMode(const SwapchainPresentMode mode) noexcept {
    switch (mode) {
    case SwapchainPresentMode::Vsync: return SDL_GPU_PRESENTMODE_VSYNC;
    case SwapchainPresentMode::Immediate: return SDL_GPU_PRESENTMODE_IMMEDIATE;
    case SwapchainPresentMode::Mailbox: return SDL_GPU_PRESENTMODE_MAILBOX;
    }
    return SDL_GPU_PRESENTMODE_VSYNC;
}

} // namespace

bool GPUDevice::SetPresentMode(const R::PresentMode mode) {
    RequireMainThread();
    if (state_->window == nullptr) return true;
    SDL_GPUDevice* device = state_->device;
    SDL_Window* window = state_->window;
    const SwapchainPresentMode chosen =
        ChoosePresentMode(mode, SDL_WindowSupportsGPUPresentMode(device, window, SDL_GPU_PRESENTMODE_IMMEDIATE),
                          SDL_WindowSupportsGPUPresentMode(device, window, SDL_GPU_PRESENTMODE_MAILBOX));
    if (!SDL_SetGPUSwapchainParameters(device, window, kSwapchainComposition, SDLPresentMode(chosen))) {
        lastError_ = SDLError("SDL_SetGPUSwapchainParameters");
        return false;
    }
    state_->presentMode = chosen;
    return true;
}

SwapchainPresentMode GPUDevice::ActivePresentMode() const noexcept { return state_->presentMode; }

void GPUDevice::ForgetTextures() {
    RequireMainThread();
    for (auto& [id, t] : state_->textures) SDL_ReleaseGPUTexture(state_->device, t.texture);
    state_->textures.clear();
    for (auto& [id, t] : state_->targets) state_->ReleaseTarget(t);
    state_->targets.clear();
}

void GPUDevice::ForgetMeshes() {
    RequireMainThread();
    state_->ReleaseMeshes();
}

void GPUDevice::ForgetShaders() {
    RequireMainThread();
    while (!state_->loaded.empty()) state_->ReleaseLoaded(state_->loaded.begin()->first);
}

std::size_t GPUDevice::LoadedShaderCount() const noexcept { return state_->loaded.size(); }

std::size_t GPUDevice::PipelineCount() const noexcept {
    return state_->pipelines.size() + state_->pipelines3d.size() + state_->pipelinesFullscreen.size() + state_->pipelinesSkybox.size() +
           state_->pipelinesCompute.size();
}

std::size_t GPUDevice::TextureCount() const noexcept {
    // A target has no texture until a frame sizes it (or while SDL refuses it).
    return state_->textures.size() + static_cast<std::size_t>(std::count_if(state_->targets.begin(), state_->targets.end(),
                                                                            [](const auto& entry) { return entry.second.texture != nullptr; }));
}

std::size_t GPUDevice::MeshCount() const noexcept { return state_->meshes.size(); }

bool GPUDevice::Validation() const noexcept { return state_->validation; }
const std::string& GPUDevice::DriverName() const noexcept { return state_->driver; }
const std::string& GPUDevice::DeviceName() const noexcept { return state_->deviceName; }
WindowCompositing GPUDevice::Compositing() const noexcept { return state_->compositing; }

std::optional<std::string_view> GPUDevice::ViewFallbackRefused(const std::uint32_t slot) const noexcept {
    const ViewFallback& fallback = state_->ViewFallbackOf(slot);
    if (fallback.texture != nullptr) return std::nullopt;
    return std::string_view(fallback.refused);
}

std::optional<std::vector<double>> GPUDevice::ReadViewDepthFallback(const std::uint32_t slot, std::string& why) {
    RequireMainThread();
    if (slot != Abi::kViewShadowsTexture && slot != Abi::kViewPointShadowsTexture) {
        why = "slot " + std::to_string(slot) + " has no depth fallback";
        return std::nullopt;
    }
    const ViewFallback& fallback = state_->ViewFallbackOf(slot);
    if (fallback.texture == nullptr) {
        why = fallback.refused;
        return std::nullopt;
    }
    SDL_GPUDevice* device = state_->device;
    const SDL_GPUTextureFormat format = state_->depthFormat;
    std::uint32_t texelBytes = 0;
    if (format == SDL_GPU_TEXTUREFORMAT_D32_FLOAT) {
        texelBytes = 4;
    } else if (format == SDL_GPU_TEXTUREFORMAT_D16_UNORM) {
        texelBytes = 2;
    } else {
        why = "the depth format " + std::to_string(static_cast<int>(format)) + " is not read back here (D32_FLOAT and D16_UNORM are)";
        return std::nullopt;
    }
    const std::uint32_t layers = slot == Abi::kViewPointShadowsTexture ? kFallbackPointShadowLayers : kFallbackShadowLayers;
    SDL_GPUTransferBufferCreateInfo info{};
    info.usage = SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD;
    info.size = layers * texelBytes;
    SDL_GPUTransferBuffer* download = SDL_CreateGPUTransferBuffer(device, &info);
    if (download == nullptr) {
        why = SDLError("SDL_CreateGPUTransferBuffer");
        return std::nullopt;
    }
    SDL_GPUCommandBuffer* cmd = SDL_AcquireGPUCommandBuffer(device);
    if (cmd == nullptr) {
        why = SDLError("SDL_AcquireGPUCommandBuffer");
        SDL_ReleaseGPUTransferBuffer(device, download);
        return std::nullopt;
    }
    SDL_GPUCopyPass* copy = SDL_BeginGPUCopyPass(cmd);
    for (std::uint32_t layer = 0; layer < layers; ++layer) {
        SDL_GPUTextureRegion source{};
        source.texture = fallback.texture;
        source.layer = layer;
        source.w = 1;
        source.h = 1;
        source.d = 1;
        SDL_GPUTextureTransferInfo destination{};
        destination.transfer_buffer = download;
        destination.offset = layer * texelBytes;
        SDL_DownloadFromGPUTexture(copy, &source, &destination);
    }
    SDL_EndGPUCopyPass(copy);
    SDL_GPUFence* fence = SDL_SubmitGPUCommandBufferAndAcquireFence(cmd);
    const bool waited = fence != nullptr && SDL_WaitForGPUFences(device, true, &fence, 1);
    if (fence != nullptr) SDL_ReleaseGPUFence(device, fence);
    const auto* mapped = waited ? static_cast<const std::uint8_t*>(SDL_MapGPUTransferBuffer(device, download, false)) : nullptr;
    if (mapped == nullptr) {
        why = SDLError(fence == nullptr ? "SDL_SubmitGPUCommandBufferAndAcquireFence" : waited ? "SDL_MapGPUTransferBuffer" : "SDL_WaitForGPUFences");
        SDL_ReleaseGPUTransferBuffer(device, download);
        return std::nullopt;
    }
    std::vector<double> depths;
    for (std::uint32_t layer = 0; layer < layers; ++layer) {
        if (texelBytes == 4) {
            float value = 0.0F;
            std::memcpy(&value, mapped + layer * texelBytes, sizeof(value));
            depths.push_back(value);
        } else {
            std::uint16_t value = 0;
            std::memcpy(&value, mapped + layer * texelBytes, sizeof(value));
            depths.push_back(value / 65535.0);
        }
    }
    SDL_UnmapGPUTransferBuffer(device, download);
    SDL_ReleaseGPUTransferBuffer(device, download);
    return depths;
}

std::optional<FrameTiming> GPUDevice::LastFrameTiming() const {
    if (state_->framesRecorded == 0) return std::nullopt;
    return state_->timing;
}

std::optional<FrameSeenDone> GPUDevice::LastFrameSeenDone() const noexcept { return state_->inFlight.LastSeenDone(); }

} // namespace GYO::Plugins::SDLGPU
