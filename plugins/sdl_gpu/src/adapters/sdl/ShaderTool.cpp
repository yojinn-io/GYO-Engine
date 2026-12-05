// sdl_gpu's shader tool (docs/architecture/target/v2/sdl.zh-Hant.md, "sdl_gpu", the shader tool): a host program
// built by plugins/sdl_gpu/shader_tool/ and run at build time. It compiles HLSL files to the asked formats through
// SDL_shadercross (DXC for HLSL to SPIR-V and SPIR-V to DXIL, SPIRV-Cross for SPIR-V to Metal source, Apple's metal
// and metallib for the Metal library) and reads what each shader uses from its SPIR-V. Files and processes go through
// SDL (os guard R4: no fstream, no file-system calls of std::filesystem in runtime code). Two modes:
//
// Embedding (the shaders sdl_gpu carries): writes one C++ source that defines EmbeddedShaders()
// (../../EmbeddedShaders.hpp).
//
//   gyo_sdl_gpu_shader_tool --output <file.cpp> --include <dir> --formats spirv,dxil,metallib
//                           [--work <dir>] [--xcrun <path>] [--deployment-target <version>]
//                           --shader <name> <vertex|fragment> <file.hlsl> [--shader ...]
//
// Processing (a game's shader, a catalog entry of type "shader"; the processor command line of
// docs/architecture/target/v2/asset.zh-Hant.md section 10, version 2): compiles one source once for each variant its
// settings ask for (E declaration E.3.3 point 4: its vertex stage, entry point VertexMain, once; its fragment stage,
// entry point main, once for each colour space), each with the defines of its key (render's ShaderVariantDefines.h:
// "linear" with GYO_TARGET_LINEAR, the vertex stage with GYO_STAGE_VERTEX), reflects its parameters and textures, and
// writes render's shader file (ShaderData, render-pipeline declaration 18.3 point 3; its layout is in render's
// ShaderData.hpp, and render's ShaderLoader reads it). The entry points and the Engine's uniform blocks are render's
// names (ShaderAbi.hpp's kVertexEntryPoint, kLinearColourBlock; Mesh3D.hlsli's Mesh3DView). The Metal work files go
// next to --output.
//
//   gyo_sdl_gpu_shader_tool --process --include <dir> --formats ... [--xcrun <path>] [--deployment-target <version>]
//                           --input <file.hlsl> --settings <file.json> --output <file> --output-settings <file.json>
//                           --dependencies <file.json> --keep <file>
//
// The settings: {"use": "material" | "fullscreen", "variants": [a non-empty subset of "encoded", "linear"],
// "stages": [a non-empty subset of "vertex", "fragment"; "fragment" when not given; a full-screen shader's: "fragment"]}.
// "variants" are the fragment stage's colour spaces (a vertex stage has none); a material of "stages": ["vertex"] alone
// gives a vertex stage to another's fragment stage (render's Material3d::vertexShader).
// --dependencies lists the include files the shader reads besides --input; --output-settings is not written; --keep is
// never created (a shader is always compiled).
//
// It exits 0 and writes the output, or prints what failed and exits 1 (the output is left as it was).

#include <SDL3/SDL.h>
#include <SDL3_shadercross/SDL_shadercross.h>
#include <spirv_cross_c.h>
#include <yyjson.h>

#include "engine/render/ShaderVariantDefines.h"
#include "engine/render/ViewTextures.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

using Bytes = std::vector<std::uint8_t>;

[[noreturn]] void Fail(const std::string& message) { throw std::runtime_error(message); }

std::string SDLError() {
    const char* text = SDL_GetError();
    return text != nullptr && *text != '\0' ? std::string(text) : std::string("(SDL gave no text)");
}

std::optional<Bytes> TryRead(const std::string& path) {
    std::size_t size = 0;
    void* data = SDL_LoadFile(path.c_str(), &size);
    if (data == nullptr) return std::nullopt;
    const auto* first = static_cast<const std::uint8_t*>(data);
    Bytes bytes(first, first + size);
    SDL_free(data);
    return bytes;
}

Bytes Read(const std::string& path) {
    std::optional<Bytes> bytes = TryRead(path);
    if (!bytes) Fail("cannot read " + path + ": " + SDLError());
    return std::move(*bytes);
}

void Write(const std::string& path, const void* data, const std::size_t size) {
    if (!SDL_SaveFile(path.c_str(), data, size)) Fail("cannot write " + path + ": " + SDLError());
}

std::string DirectoryOf(const std::string& path) {
    const std::size_t slash = path.find_last_of("/\\");
    return slash == std::string::npos ? std::string(".") : path.substr(0, slash);
}

// Writes next to the destination (its directory made first), then renames: a failed run leaves the old output whole.
void Publish(const std::string& path, const void* data, const std::size_t size) {
    const std::size_t slash = path.find_last_of("/\\");
    if (slash != std::string::npos && slash > 0) {
        const std::string directory = path.substr(0, slash);
        if (!SDL_CreateDirectory(directory.c_str())) Fail("cannot make " + directory + ": " + SDLError());
    }
    const std::string temporary = path + ".tmp";
    Write(temporary, data, size);
    if (!SDL_RenamePath(temporary.c_str(), path.c_str())) {
        static_cast<void>(SDL_RemovePath(temporary.c_str()));
        Fail("cannot publish " + path + ": " + SDLError());
    }
}

// Runs a program and waits; its output and errors go into the failure text.
void Run(const std::vector<std::string>& arguments) {
    std::vector<const char*> argv;
    for (const std::string& argument : arguments) argv.push_back(argument.c_str());
    argv.push_back(nullptr);
    const SDL_PropertiesID properties = SDL_CreateProperties();
    if (properties == 0) Fail("cannot make process properties: " + SDLError());
    SDL_SetPointerProperty(properties, SDL_PROP_PROCESS_CREATE_ARGS_POINTER, argv.data());
    SDL_SetNumberProperty(properties, SDL_PROP_PROCESS_CREATE_STDIN_NUMBER, SDL_PROCESS_STDIO_NULL);
    SDL_SetNumberProperty(properties, SDL_PROP_PROCESS_CREATE_STDOUT_NUMBER, SDL_PROCESS_STDIO_APP);
    SDL_SetBooleanProperty(properties, SDL_PROP_PROCESS_CREATE_STDERR_TO_STDOUT_BOOLEAN, true);
    SDL_Process* process = SDL_CreateProcessWithProperties(properties);
    SDL_DestroyProperties(properties);
    if (process == nullptr) Fail("cannot start " + arguments.front() + ": " + SDLError());
    int exitCode = -1;
    std::size_t size = 0;
    void* output = SDL_ReadProcess(process, &size, &exitCode);
    const std::string text = output != nullptr ? std::string(static_cast<const char*>(output), size) : std::string();
    SDL_free(output);
    SDL_DestroyProcess(process);
    if (exitCode != 0) {
        std::string command;
        for (const std::string& argument : arguments) command += (command.empty() ? "" : " ") + argument;
        Fail(command + " failed (exit " + std::to_string(exitCode) + "):\n" + text);
    }
}

Bytes TakeCompilerOutput(void* memory, const std::size_t size, const std::string& what) {
    if (memory == nullptr || size == 0) Fail(what + ": " + SDLError());
    const auto* first = static_cast<const std::uint8_t*>(memory);
    Bytes bytes(first, first + size);
    SDL_free(memory);
    return bytes;
}

// One compilation: a source file, its stage, the defines it is compiled with and its entry point.
struct Shader {
    std::string name;
    SDL_ShaderCross_ShaderStage stage{};
    std::string path;
    // name, value pairs (a variant's rows of render's ShaderVariantDefines.h, DefinesOf).
    std::vector<std::pair<std::string, std::string>> defines;
    std::string entryPoint = "main";
};

enum class Use : std::uint8_t {
    Material = 1,
    Fullscreen = 2,
};

struct Options {
    bool process = false;
    std::string output;
    std::string include;
    std::string work;
    std::string xcrun = "xcrun";
    std::string deploymentTarget;
    std::vector<std::string> formats;
    // Embedding.
    std::vector<Shader> shaders;
    // Processing.
    std::string input;
    std::string settings;
    std::string outputSettings;
    std::string dependencies;
    // The contract's --keep (version 2): taken, never created.
    std::string keep;
};

std::vector<std::string> Split(const std::string& text, const char separator) {
    std::vector<std::string> parts;
    std::size_t start = 0;
    while (start <= text.size()) {
        const std::size_t end = text.find(separator, start);
        parts.push_back(text.substr(start, end == std::string::npos ? std::string::npos : end - start));
        if (end == std::string::npos) break;
        start = end + 1;
    }
    return parts;
}

Options Parse(const int argc, char** argv) {
    Options options;
    const auto value = [&](int& i) -> std::string {
        if (i + 1 >= argc) Fail(std::string("missing value after ") + argv[i]);
        return argv[++i];
    };
    for (int i = 1; i < argc; ++i) {
        const std::string_view argument = argv[i];
        if (argument == "--process") {
            options.process = true;
        } else if (argument == "--output") {
            options.output = value(i);
        } else if (argument == "--include") {
            options.include = value(i);
        } else if (argument == "--work") {
            options.work = value(i);
        } else if (argument == "--xcrun") {
            options.xcrun = value(i);
        } else if (argument == "--deployment-target") {
            options.deploymentTarget = value(i);
        } else if (argument == "--formats") {
            options.formats = Split(value(i), ',');
        } else if (argument == "--input") {
            options.input = value(i);
        } else if (argument == "--settings") {
            options.settings = value(i);
        } else if (argument == "--output-settings") {
            options.outputSettings = value(i);
        } else if (argument == "--dependencies") {
            options.dependencies = value(i);
        } else if (argument == "--keep") {
            options.keep = value(i);
        } else if (argument == "--shader") {
            Shader shader;
            shader.name = value(i);
            const std::string stage = value(i);
            if (stage == "vertex") {
                shader.stage = SDL_SHADERCROSS_SHADERSTAGE_VERTEX;
            } else if (stage == "fragment") {
                shader.stage = SDL_SHADERCROSS_SHADERSTAGE_FRAGMENT;
            } else {
                Fail("unknown stage " + stage + " (vertex or fragment)");
            }
            shader.path = value(i);
            options.shaders.push_back(std::move(shader));
        } else {
            Fail("unknown argument " + std::string(argument));
        }
    }
    if (options.output.empty() || options.include.empty() || options.formats.empty()) {
        Fail("--output, --include and --formats are needed");
    }
    for (const std::string& format : options.formats) {
        if (format != "spirv" && format != "dxil" && format != "metallib") Fail("unknown format " + format);
    }
    if (options.process) {
        if (!options.shaders.empty() || !options.work.empty()) Fail("--process takes no --shader and no --work (the Metal work files go next to --output)");
        if (options.input.empty() || options.settings.empty() || options.outputSettings.empty() || options.dependencies.empty()) {
            Fail("--process needs --input, --settings, --output-settings and --dependencies");
        }
        options.work = DirectoryOf(options.output);
    } else {
        if (options.shaders.empty()) Fail("at least one --shader is needed");
        if (!options.input.empty() || !options.settings.empty() || !options.outputSettings.empty() || !options.dependencies.empty() ||
            !options.keep.empty()) {
            Fail("--input, --settings, --output-settings, --dependencies and --keep belong to --process");
        }
        for (const std::string& format : options.formats) {
            if (format == "metallib" && options.work.empty()) Fail("metallib needs --work");
        }
    }
    return options;
}

// ---- What a fragment shader's SPIR-V says it reads (SPIRV-Cross): only what the code reads, as SDL_shadercross's
// counts are (an include declares more, Mesh3D.hlsli's meshTexture, than a shader may sample).

// The fragment stage's descriptor sets in SDL_GPU's convention: textures, samplers and storage buffers in 2, uniforms
// in 3.
constexpr unsigned kFragmentTextureSet = 2;
constexpr unsigned kFragmentUniformSet = 3;
// The view's textures' names in their slot order: render's ViewTextures.h, the list render's ShaderAbi.hpp and the
// shaders' ViewTextures.hlsli expand too.
#define GYO_VIEW_TEXTURE_NAMED(slot, name, texture, sampler) #name,
#define GYO_VIEW_TEXTURE_COUNTED(slot, name, texture, sampler) +1
constexpr std::array<std::string_view, 0 GYO_VIEW_TEXTURE_LIST(GYO_VIEW_TEXTURE_COUNTED)> kViewTextureNames{GYO_VIEW_TEXTURE_LIST(GYO_VIEW_TEXTURE_NAMED)};
#undef GYO_VIEW_TEXTURE_NAMED
#undef GYO_VIEW_TEXTURE_COUNTED
// The lights' two buffers' names (render's Lighting.hlsli), in their order after the textures.
constexpr std::array<std::string_view, 2> kLightingBufferNames{"viewBuffer", "pointLights"};

std::string Spvc(const spvc_context context, const std::string& what) {
    const char* text = spvc_context_get_last_error_string(context);
    return what + ": " + (text != nullptr ? text : "(SPIRV-Cross gave no text)");
}

// A shader's SPIR-V parsed, with the resources its code reads.
class SpirvReflection {
public:
    SpirvReflection(const Bytes& spirv, std::string where) : where_(std::move(where)) {
        if (spirv.size() % 4 != 0) Fail(where_ + ": SPIR-V is not whole words");
        if (spvc_context_create(&context_) != SPVC_SUCCESS) Fail(where_ + ": cannot start SPIRV-Cross");
        std::vector<SpvId> words(spirv.size() / 4);
        std::memcpy(words.data(), spirv.data(), spirv.size());
        spvc_parsed_ir ir = nullptr;
        spvc_set active = nullptr;
        if (spvc_context_parse_spirv(context_, words.data(), words.size(), &ir) != SPVC_SUCCESS ||
            spvc_context_create_compiler(context_, SPVC_BACKEND_NONE, ir, SPVC_CAPTURE_MODE_TAKE_OWNERSHIP, &compiler_) != SPVC_SUCCESS ||
            spvc_compiler_get_active_interface_variables(compiler_, &active) != SPVC_SUCCESS ||
            spvc_compiler_create_shader_resources_for_active_variables(compiler_, &resources_, active) != SPVC_SUCCESS) {
            const std::string failure = Spvc(context_, where_ + ": cannot reflect");
            spvc_context_destroy(context_);
            Fail(failure);
        }
    }
    ~SpirvReflection() { spvc_context_destroy(context_); }
    SpirvReflection(const SpirvReflection&) = delete;
    SpirvReflection& operator=(const SpirvReflection&) = delete;

    // The resources of this type the code reads; what names the list in a failure.
    [[nodiscard]] std::span<const spvc_reflected_resource> List(const spvc_resource_type type, const std::string& what) const {
        const spvc_reflected_resource* list = nullptr;
        std::size_t count = 0;
        if (spvc_resources_get_resource_list_for_type(resources_, type, &list, &count) != SPVC_SUCCESS) {
            Fail(Spvc(context_, where_ + ": cannot list the " + what));
        }
        return {list, count};
    }
    // The resources of this type in the set, by their bindings (registers), with their names.
    [[nodiscard]] std::vector<std::pair<unsigned, std::string>> Bound(const spvc_resource_type type, const unsigned set, const std::string& what) const {
        std::vector<std::pair<unsigned, std::string>> bound;
        for (const spvc_reflected_resource& resource : List(type, what)) {
            if (Decoration(resource.id, SpvDecorationDescriptorSet) != set) continue;
            bound.emplace_back(Decoration(resource.id, SpvDecorationBinding), resource.name != nullptr ? resource.name : "");
        }
        std::sort(bound.begin(), bound.end());
        return bound;
    }
    [[nodiscard]] unsigned Decoration(const spvc_variable_id id, const SpvDecoration decoration) const {
        return spvc_compiler_get_decoration(compiler_, id, decoration);
    }
    [[nodiscard]] spvc_context Context() const noexcept { return context_; }
    [[nodiscard]] spvc_compiler Compiler() const noexcept { return compiler_; }
    [[nodiscard]] const std::string& Where() const noexcept { return where_; }

private:
    std::string where_;
    spvc_context context_ = nullptr;
    spvc_compiler compiler_ = nullptr;
    spvc_resources resources_ = nullptr;
};

// The textures a fragment shader reads, one sampler each, in sampler slot order: its own (their names), then the view's
// it reads (a set of bits, bit s for slot s of kViewTextureNames).
struct Sampled {
    std::vector<std::string> textures;
    std::uint32_t viewTextures = 0;

    [[nodiscard]] std::size_t Samplers() const noexcept { return textures.size() + static_cast<std::size_t>(std::popcount(viewTextures)); }
    friend bool operator==(const Sampled&, const Sampled&) = default;
};

// The slot of the view's texture of this name; nullopt for a shader's own texture.
std::optional<std::size_t> ViewSlotOf(const std::string& name) {
    const auto view = std::find(kViewTextureNames.begin(), kViewTextureNames.end(), name);
    if (view == kViewTextureNames.end()) return std::nullopt;
    return static_cast<std::size_t>(view - kViewTextureNames.begin());
}

// SDL binds a stage's textures to t0, t1, ... in sampler slot order and its storage buffers to the registers right
// after them (SDL_gpu.h:2694-2697): a texture the code reads at another register (one before it declared and not
// read, Mesh3D.hlsli's meshTexture) would read nothing, and so would a storage buffer past a gap (the point lights'
// read without the view's buffer). The view's textures and the lights' buffers have the registers this tool gives
// (ViewRegisters); a shader's own textures, the ones it declares.
Sampled ReflectSampled(const SpirvReflection& spirv) {
    const std::string& where = spirv.Where();
    const std::string space = ", space" + std::to_string(kFragmentTextureSet);
    Sampled sampled;
    const auto textures = spirv.Bound(SPVC_RESOURCE_TYPE_SEPARATE_IMAGE, kFragmentTextureSet, "textures");
    for (std::size_t slot = 0; slot < textures.size(); ++slot) {
        const auto& [binding, name] = textures[slot];
        if (binding != slot) {
            Fail(where + ": texture " + name + " at t" + std::to_string(binding) + space + " but sampler slot " + std::to_string(slot) +
                 " (the textures read are t0, t1, ... with no gap)");
        }
        if (const std::optional<std::size_t> view = ViewSlotOf(name)) {
            sampled.viewTextures |= 1U << *view;
        } else {
            sampled.textures.push_back(name);
        }
    }
    const auto buffers = spirv.Bound(SPVC_RESOURCE_TYPE_STORAGE_BUFFER, kFragmentTextureSet, "storage buffers");
    for (std::size_t i = 0; i < buffers.size(); ++i) {
        const auto& [binding, name] = buffers[i];
        if (binding != textures.size() + i) {
            Fail(where + ": storage buffer " + name + " at t" + std::to_string(binding) + space + " but t" + std::to_string(textures.size() + i) +
                 " (right after the textures read: the view's buffer is read before the point lights')");
        }
    }
    return sampled;
}

// The registers this tool gives the view's textures and the lights' buffers (ViewTextures.hlsli, Lighting.hlsli): a
// shader is compiled first with each at a register past any of its own (kFirstGivenRegister on: what it reads is then
// known by name and register), then with the view's textures it read right after its own textures, in slot order, and
// the lights' buffers right after them.
constexpr unsigned kFirstGivenRegister = 64;
std::vector<std::pair<std::string, std::string>> ViewRegisters(const unsigned firstView, const std::uint32_t viewRead, const unsigned firstLights) {
    std::vector<std::pair<std::string, std::string>> defines;
    unsigned next = firstView;
    for (std::size_t slot = 0; slot < kViewTextureNames.size(); ++slot) {
        const bool read = (viewRead & (1U << slot)) != 0;
        const unsigned at = read ? next++ : kFirstGivenRegister + static_cast<unsigned>(slot);
        defines.emplace_back("GYO_VIEW_TEXTURE_" + std::to_string(slot), "t" + std::to_string(at));
        defines.emplace_back("GYO_VIEW_SAMPLER_" + std::to_string(slot), "s" + std::to_string(at));
    }
    defines.emplace_back("GYO_LIGHTING_VIEW_REGISTER", "t" + std::to_string(firstLights));
    defines.emplace_back("GYO_LIGHTING_POINTS_REGISTER", "t" + std::to_string(firstLights + 1));
    return defines;
}

struct Compiled {
    std::string format;
    Bytes code;
    std::string entryPoint;
};

struct Result {
    const Shader* shader = nullptr;
    SDL_ShaderCross_GraphicsShaderResourceInfo resources{};
    // A fragment shader's textures (ReflectSampled; a vertex shader's: none) and its SPIR-V's reflection.
    Sampled sampled;
    std::unique_ptr<SpirvReflection> reflection;
    Bytes spirv;
    std::vector<Compiled> compiled;
};

// The shader compiled to SPIR-V with its own defines and the registers given (ViewRegisters).
Bytes CompileSpirv(const Shader& shader, const std::vector<std::pair<std::string, std::string>>& registers, const Options& options) {
    const Bytes source = Read(shader.path);
    const std::string text(source.begin(), source.end());
    std::vector<SDL_ShaderCross_HLSL_Define> defines;
    for (const auto* list : {&shader.defines, &registers}) {
        for (const auto& [name, defined] : *list) {
            defines.push_back(SDL_ShaderCross_HLSL_Define{const_cast<char*>(name.c_str()), const_cast<char*>(defined.c_str())});
        }
    }
    defines.push_back(SDL_ShaderCross_HLSL_Define{nullptr, nullptr});
    SDL_ShaderCross_HLSL_Info info{};
    info.source = text.c_str();
    info.entrypoint = shader.entryPoint.c_str();
    info.include_dir = options.include.c_str();
    info.defines = defines.data();
    info.shader_stage = shader.stage;
    info.props = 0;
    std::size_t size = 0;
    void* memory = SDL_ShaderCross_CompileSPIRVFromHLSL(&info, &size);
    return TakeCompilerOutput(memory, size, shader.path + " to SPIR-V");
}

SDL_ShaderCross_SPIRV_Info SpirvInfo(const Bytes& spirv, const Shader& shader) {
    SDL_ShaderCross_SPIRV_Info info{};
    info.bytecode = spirv.data();
    info.bytecode_size = spirv.size();
    info.entrypoint = shader.entryPoint.c_str();
    info.shader_stage = shader.stage;
    info.props = 0;
    return info;
}

Compiled Metallib(const Bytes& spirv, const Shader& shader, const Options& options) {
    SDL_ShaderCross_SPIRV_Info info = SpirvInfo(spirv, shader);
    const SDL_PropertiesID properties = SDL_CreateProperties();
    if (properties == 0) Fail("cannot make properties: " + SDLError());
    SDL_SetStringProperty(properties, SDL_SHADERCROSS_PROP_SPIRV_MSL_VERSION_STRING, "2.0.0");
    info.props = properties;
    void* memory = SDL_ShaderCross_TranspileMSLFromSPIRV(&info);
    SDL_DestroyProperties(properties);
    if (memory == nullptr) Fail(shader.path + " to Metal source: " + SDLError());
    const std::string msl(static_cast<const char*>(memory));
    SDL_free(memory);
    // SPIRV-Cross renames the entry point "main", a reserved name in Metal, main0; it keeps any other.
    const std::string entryPoint = shader.entryPoint == "main" ? std::string("main0") : shader.entryPoint;
    if (msl.find(entryPoint + "(") == std::string::npos) Fail(shader.path + ": the Metal source has no entry point " + entryPoint);
    if (!SDL_CreateDirectory(options.work.c_str())) Fail("cannot make " + options.work + ": " + SDLError());
    const std::string base = options.work + "/" + shader.name;
    const std::string metal = base + ".metal";
    const std::string air = base + ".air";
    const std::string library = base + ".metallib";
    Write(metal, msl.data(), msl.size());
    std::vector<std::string> compile{options.xcrun, "--sdk", "macosx", "metal", "-std=macos-metal2.0"};
    if (!options.deploymentTarget.empty()) compile.push_back("-mmacosx-version-min=" + options.deploymentTarget);
    compile.insert(compile.end(), {"-c", metal, "-o", air});
    Run(compile);
    Run({options.xcrun, "--sdk", "macosx", "metallib", air, "-o", library});
    Bytes code = Read(library);
    if (code.empty()) Fail(library + " is empty");
    return Compiled{"metallib", std::move(code), entryPoint};
}

Result CompileShader(const Shader& shader, const Options& options) {
    Result result;
    result.shader = &shader;
    const std::vector<std::pair<std::string, std::string>> firstRegisters =
        ViewRegisters(kFirstGivenRegister, 0, kFirstGivenRegister + static_cast<unsigned>(kViewTextureNames.size()));
    result.spirv = CompileSpirv(shader, firstRegisters, options);
    if (shader.stage == SDL_SHADERCROSS_SHADERSTAGE_FRAGMENT) {
        // What the shader reads, by name: its own textures (the registers it gives them, before kFirstGivenRegister),
        // the view's, the lights' buffers; compiled again with those of the view and the lights where they belong.
        const SpirvReflection first(result.spirv, shader.path + " (" + shader.name + ")");
        unsigned own = 0;
        std::uint32_t viewRead = 0;
        bool given = false;
        for (const auto& [binding, name] : first.Bound(SPVC_RESOURCE_TYPE_SEPARATE_IMAGE, kFragmentTextureSet, "textures")) {
            if (const std::optional<std::size_t> view = ViewSlotOf(name)) {
                viewRead |= 1U << *view;
                given = true;
            } else if (binding < kFirstGivenRegister) {
                ++own;
            }
        }
        for (const auto& [binding, name] : first.Bound(SPVC_RESOURCE_TYPE_STORAGE_BUFFER, kFragmentTextureSet, "storage buffers")) {
            given = given || std::find(kLightingBufferNames.begin(), kLightingBufferNames.end(), name) != kLightingBufferNames.end();
        }
        if (given) {
            result.spirv = CompileSpirv(shader, ViewRegisters(own, viewRead, own + static_cast<unsigned>(std::popcount(viewRead))), options);
        }
    }
    SDL_ShaderCross_GraphicsShaderMetadata* metadata = SDL_ShaderCross_ReflectGraphicsSPIRV(result.spirv.data(), result.spirv.size(), 0);
    if (metadata == nullptr) Fail(shader.path + ": cannot read what the shader uses: " + SDLError());
    result.resources = metadata->resource_info;
    SDL_free(metadata);
    result.reflection = std::make_unique<SpirvReflection>(result.spirv, shader.path + " (" + shader.name + ")");
    if (shader.stage == SDL_SHADERCROSS_SHADERSTAGE_FRAGMENT) {
        result.sampled = ReflectSampled(*result.reflection);
        // One sampler for each texture read, as SDL_shadercross counts them.
        if (result.resources.num_samplers != result.sampled.Samplers()) {
            Fail(shader.path + " (" + shader.name + "): " + std::to_string(result.resources.num_samplers) + " samplers but " +
                 std::to_string(result.sampled.Samplers()) + " textures in space" + std::to_string(kFragmentTextureSet) +
                 " (one sampler for each texture read)");
        }
    }
    for (const std::string& format : options.formats) {
        if (format == "spirv") {
            result.compiled.push_back(Compiled{"spirv", result.spirv, shader.entryPoint});
        } else if (format == "dxil") {
            const SDL_ShaderCross_SPIRV_Info info = SpirvInfo(result.spirv, shader);
            std::size_t size = 0;
            void* memory = SDL_ShaderCross_CompileDXILFromSPIRV(&info, &size);
            result.compiled.push_back(Compiled{"dxil", TakeCompilerOutput(memory, size, shader.path + " to DXIL"), shader.entryPoint});
        } else {
            result.compiled.push_back(Metallib(result.spirv, shader, options));
        }
    }
    return result;
}

// ---- Embedding: the C++ source of EmbeddedShaders().

std::string Identifier(const std::string& name) {
    std::string id;
    for (const char c : name) id += (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ? c : '_';
    return id;
}

const char* FormatName(const std::string& format) {
    if (format == "spirv") return "ShaderFormat::Spirv";
    if (format == "dxil") return "ShaderFormat::Dxil";
    return "ShaderFormat::Metallib";
}

std::string Source(const std::vector<Result>& results) {
    std::string out;
    out += "// Generated at build time by sdl_gpu's shader tool (plugins/sdl_gpu/src/adapters/sdl/ShaderTool.cpp) from\n";
    out += "// HLSL. Do not edit; do not commit.\n";
    out += "#include \"EmbeddedShaders.hpp\"\n\nnamespace GYO::Plugins::SDLGPU {\n\nnamespace {\n\n";
    for (const Result& result : results) {
        const std::string id = Identifier(result.shader->name);
        for (const Compiled& compiled : result.compiled) {
            out += "alignas(4) const std::uint8_t k_" + id + "_" + compiled.format + "[] = {";
            for (std::size_t i = 0; i < compiled.code.size(); ++i) {
                if (i % 24 == 0) out += "\n   ";
                out += " " + std::to_string(compiled.code[i]) + ",";
            }
            out += "\n};\n";
        }
        out += "const CompiledShader k_" + id + "_compiled[] = {\n";
        for (const Compiled& compiled : result.compiled) {
            out += std::string("    {") + FormatName(compiled.format) + ", {k_" + id + "_" + compiled.format + ", " +
                   std::to_string(compiled.code.size()) + "}, \"" + compiled.entryPoint + "\"},\n";
        }
        out += "};\n\n";
    }
    out += "const EmbeddedShader kShaders[] = {\n";
    for (const Result& result : results) {
        const std::string id = Identifier(result.shader->name);
        const auto& r = result.resources;
        out += "    {\"" + result.shader->name + "\", " +
               (result.shader->stage == SDL_SHADERCROSS_SHADERSTAGE_VERTEX ? "ShaderStage::Vertex" : "ShaderStage::Fragment") +
               ", {" + std::to_string(r.num_samplers) + ", " + std::to_string(r.num_storage_textures) + ", " +
               std::to_string(r.num_storage_buffers) + ", " + std::to_string(r.num_uniform_buffers) + ", " +
               std::to_string(result.sampled.viewTextures) + "}, k_" + id + "_compiled},\n";
    }
    out += "};\n\n} // namespace\n\nstd::span<const EmbeddedShader> EmbeddedShaders() noexcept { return kShaders; }\n\n";
    out += "} // namespace GYO::Plugins::SDLGPU\n";
    return out;
}

int Embed(const Options& options) {
    std::vector<Result> results;
    for (const Shader& shader : options.shaders) results.push_back(CompileShader(shader, options));
    const std::string text = Source(results);
    Publish(options.output, text.data(), text.size());
    return 0;
}

// ---- Processing: one game shader to render's shader file.

struct Settings {
    Use use = Use::Material;
    bool encoded = false;
    bool linear = false;
    bool vertex = false;
    bool fragment = true;
};

// The catalog entry's settings; anything else in them is refused (a misspelt key would otherwise be dropped).
Settings ReadSettings(const std::string& path) {
    const Bytes bytes = Read(path);
    yyjson_doc* document = yyjson_read(reinterpret_cast<const char*>(bytes.data()), bytes.size(), 0);
    if (document == nullptr) Fail(path + ": the settings are not JSON");
    struct Free {
        yyjson_doc* document;
        ~Free() { yyjson_doc_free(document); }
    } const owned{document};
    yyjson_val* root = yyjson_doc_get_root(document);
    if (!yyjson_is_obj(root)) Fail("the settings are not a JSON object");
    Settings settings;
    bool hasUse = false;
    bool hasVariants = false;
    bool hasStages = false;
    yyjson_obj_iter keys = yyjson_obj_iter_with(root);
    while (yyjson_val* key = yyjson_obj_iter_next(&keys)) {
        const std::string name(yyjson_get_str(key), yyjson_get_len(key));
        yyjson_val* entry = yyjson_obj_iter_get_val(key);
        if (name == "use") {
            const std::string use = yyjson_is_str(entry) ? std::string(yyjson_get_str(entry), yyjson_get_len(entry)) : std::string();
            if (use == "material") {
                settings.use = Use::Material;
            } else if (use == "fullscreen") {
                settings.use = Use::Fullscreen;
            } else {
                Fail("settings \"use\" is \"material\" or \"fullscreen\"");
            }
            hasUse = true;
        } else if (name == "variants") {
            if (!yyjson_is_arr(entry) || yyjson_arr_size(entry) == 0) Fail("settings \"variants\" is a non-empty array");
            yyjson_arr_iter items = yyjson_arr_iter_with(entry);
            while (yyjson_val* item = yyjson_arr_iter_next(&items)) {
                const std::string variant = yyjson_is_str(item) ? std::string(yyjson_get_str(item), yyjson_get_len(item)) : std::string();
                if (variant != "encoded" && variant != "linear") Fail("unknown variant \"" + variant + "\" (encoded or linear)");
                bool& slot = variant == "encoded" ? settings.encoded : settings.linear;
                if (slot) Fail("variant \"" + variant + "\" is given twice");
                slot = true;
            }
            hasVariants = true;
        } else if (name == "stages") {
            if (!yyjson_is_arr(entry) || yyjson_arr_size(entry) == 0) Fail("settings \"stages\" is a non-empty array");
            settings.fragment = false;
            yyjson_arr_iter items = yyjson_arr_iter_with(entry);
            while (yyjson_val* item = yyjson_arr_iter_next(&items)) {
                const std::string stage = yyjson_is_str(item) ? std::string(yyjson_get_str(item), yyjson_get_len(item)) : std::string();
                if (stage != "vertex" && stage != "fragment") Fail("unknown stage \"" + stage + "\" (vertex or fragment)");
                bool& slot = stage == "vertex" ? settings.vertex : settings.fragment;
                if (slot) Fail("stage \"" + stage + "\" is given twice");
                slot = true;
            }
            hasStages = true;
        } else {
            Fail("unknown settings key \"" + name + "\" (use, variants, stages)");
        }
    }
    if (!hasUse || (settings.fragment && !hasVariants)) Fail("the settings need \"use\" and, with a fragment stage, \"variants\"");
    if (!settings.fragment && hasVariants) Fail("settings \"variants\" are the fragment stage's colour spaces (stages has no \"fragment\")");
    if (hasStages && settings.use == Use::Fullscreen && settings.vertex) Fail("a full-screen shader has its fragment stage alone (stages)");
    return settings;
}

// A parameter's type (render's ShaderParameterType; its values are the file's).
enum class ParameterType : std::uint8_t {
    Float = 1,
    Float2,
    Float3,
    Float4,
    Float4x4,
    Int,
    Int2,
    Int3,
    Int4,
    Uint,
    Uint2,
    Uint3,
    Uint4,
};

struct Parameter {
    std::string name;
    std::uint32_t offset = 0;
    ParameterType type{};

    friend bool operator==(const Parameter&, const Parameter&) = default;
};

// What a variant's SPIR-V says of its parameters (its textures are its Result's sampled).
struct Reflection {
    std::uint32_t parameterBytes = 0;
    std::vector<Parameter> parameters;

    friend bool operator==(const Reflection&, const Reflection&) = default;
};

// The Engine's uniforms besides a shader's parameters: the linear colour (render's LinearColour.hlsli) in a fragment
// stage, the 3D pass's view (render's Mesh3D.hlsli) in a vertex stage.
constexpr std::string_view kLinearColourBlock = "LinearColour";
constexpr std::string_view kMesh3DViewBlock = "Mesh3DView";
// Where a stage's parameters are (render's ShaderAbi.hpp; Mesh3D.hlsli's GYO_MATERIAL_PARAMETERS_REGISTER): a fragment
// stage's at b0, space3; a vertex stage's at b1, space1 (b0 is the view's).
struct ParameterBlock {
    unsigned set = 0;
    unsigned binding = 0;
    std::string_view engineBlock;
};
constexpr ParameterBlock kFragmentParameters{kFragmentUniformSet, 0, kLinearColourBlock};
constexpr unsigned kVertexUniformSet = 1;
constexpr ParameterBlock kVertexParameters{kVertexUniformSet, 1, kMesh3DViewBlock};
// The vertex stage's storage buffers (the pass's visibility ranges, render's Mesh3D.hlsli) in SDL_GPU's convention.
constexpr unsigned kVertexStorageSet = 0;

ParameterType TypeOf(const spvc_type type, const std::string& where) {
    if (spvc_type_get_num_array_dimensions(type) != 0) Fail(where + " is an array (parameters are scalars, vectors and float4x4)");
    const unsigned size = spvc_type_get_vector_size(type);
    const unsigned columns = spvc_type_get_columns(type);
    const spvc_basetype base = spvc_type_get_basetype(type);
    if (base == SPVC_BASETYPE_FP32 && columns == 4 && size == 4) return ParameterType::Float4x4;
    if (columns == 1 && size >= 1 && size <= 4) {
        const auto first = base == SPVC_BASETYPE_FP32 ? ParameterType::Float
                           : base == SPVC_BASETYPE_INT32 ? ParameterType::Int
                           : base == SPVC_BASETYPE_UINT32 ? ParameterType::Uint
                                                          : ParameterType{};
        if (first != ParameterType{}) return static_cast<ParameterType>(static_cast<unsigned>(first) + size - 1);
    }
    Fail(where + " has a type other than float, int or uint scalars and vectors and float4x4");
}

Reflection Reflect(const SpirvReflection& spirv, const ParameterBlock& at) {
    const std::string& where = spirv.Where();
    const std::string registerName = "b" + std::to_string(at.binding) + ", space" + std::to_string(at.set);
    const spvc_context context = spirv.Context();
    const spvc_compiler compiler = spirv.Compiler();
    Reflection reflection;
    const spvc_reflected_resource* block = nullptr;
    for (const spvc_reflected_resource& resource : spirv.List(SPVC_RESOURCE_TYPE_UNIFORM_BUFFER, "uniform buffers")) {
        // Only this stage's uniforms: an include may declare another stage's (Mesh3D.hlsli's vertex view).
        if (spirv.Decoration(resource.id, SpvDecorationDescriptorSet) != at.set) continue;
        const std::string name = resource.name != nullptr ? resource.name : "";
        const std::string typeName = spvc_compiler_get_name(compiler, resource.base_type_id);
        if (name == at.engineBlock || typeName == "type." + std::string(at.engineBlock)) continue;
        if (block != nullptr) {
            Fail(where + ": more than one cbuffer besides the Engine's " + std::string(at.engineBlock) + " (parameters are one cbuffer at " + registerName + ")");
        }
        block = &resource;
    }
    if (block != nullptr) {
        const std::string blockName = block->name != nullptr ? block->name : "";
        if (spirv.Decoration(block->id, SpvDecorationBinding) != at.binding) {
            Fail(where + ": the parameters' cbuffer " + blockName + " is not at " + registerName);
        }
        const spvc_type type = spvc_compiler_get_type_handle(compiler, block->base_type_id);
        std::size_t size = 0;
        if (spvc_compiler_get_declared_struct_size(compiler, type, &size) != SPVC_SUCCESS) Fail(Spvc(context, where + ": cannot size " + blockName));
        reflection.parameterBytes = static_cast<std::uint32_t>(size);
        const unsigned members = spvc_type_get_num_member_types(type);
        for (unsigned m = 0; m < members; ++m) {
            Parameter parameter;
            const char* memberName = spvc_compiler_get_member_name(compiler, block->base_type_id, m);
            parameter.name = memberName != nullptr ? memberName : "";
            if (parameter.name.empty()) Fail(where + ": member " + std::to_string(m) + " of " + blockName + " has no name in the SPIR-V");
            unsigned offset = 0;
            if (spvc_compiler_type_struct_member_offset(compiler, type, m, &offset) != SPVC_SUCCESS) {
                Fail(Spvc(context, where + ": no offset for " + parameter.name));
            }
            parameter.offset = offset;
            parameter.type = TypeOf(spvc_compiler_get_type_handle(compiler, spvc_type_get_member_type(type, m)), where + ": parameter " + parameter.name);
            reflection.parameters.push_back(std::move(parameter));
        }
    }
    return reflection;
}

// The include files a source may read, for --dependencies (a file missing from the list leaves a stale processing in
// the cache, untold): every file directly in the include directory, where DXC looks (the tool hands DXC the source as
// text, so a path relative to the source is not searched), and the files the #include "..." lines reach through it
// (an include with "../" leaves the directory). Listing more than is read only costs a reprocessing.
void ListDirectory(const std::string& directory, std::vector<std::string>& files) {
    int count = 0;
    char** names = SDL_GlobDirectory(directory.c_str(), nullptr, 0, &count);
    if (names == nullptr) Fail("cannot list " + directory + ": " + SDLError());
    for (int i = 0; i < count; ++i) {
        const std::string path = directory + "/" + names[i];
        SDL_PathInfo info{};
        if (SDL_GetPathInfo(path.c_str(), &info) && info.type == SDL_PATHTYPE_FILE) files.push_back(path);
    }
    SDL_free(names);
    std::sort(files.begin(), files.end());
}

void CollectIncludes(const std::string& text, const std::string& directory, std::vector<std::string>& files, std::vector<std::string>& visited) {
    std::size_t at = 0;
    while ((at = text.find("#include", at)) != std::string::npos) {
        at += 8;
        const std::size_t open = text.find_first_not_of(" \t", at);
        if (open == std::string::npos || text[open] != '"') continue;
        const std::size_t close = text.find('"', open + 1);
        if (close == std::string::npos) break;
        const std::string relative = text.substr(open + 1, close - open - 1);
        const std::string path = directory + "/" + relative;
        if (std::find(visited.begin(), visited.end(), path) != visited.end()) continue;
        visited.push_back(path);
        const std::optional<Bytes> included = TryRead(path);
        if (!included) continue;  // DXC reports an include it cannot find
        if (std::find(files.begin(), files.end(), path) == files.end()) files.push_back(path);
        CollectIncludes(std::string(included->begin(), included->end()), DirectoryOf(path), files, visited);
    }
}

std::string JsonString(const std::string& text) {
    std::string out = "\"";
    for (const char c : text) {
        if (c == '"' || c == '\\') {
            out += '\\';
            out += c;
        } else if (static_cast<unsigned char>(c) < 0x20) {
            char escaped[8];
            std::snprintf(escaped, sizeof escaped, "\\u%04x", static_cast<unsigned>(static_cast<unsigned char>(c)));
            out += escaped;
        } else {
            out += c;
        }
    }
    return out + "\"";
}

// render's shader file, version 4: its layout and the values of its enums are render's Data Contract
// (engine/modules/render/include/engine/render/ShaderData.hpp); this host program cannot include render, so the values
// are written out here and sdl_gpu.shader_data reads what it writes with render's ShaderLoader.
class ShaderFile {
public:
    void U8(const std::uint8_t value) { bytes_.push_back(value); }
    void U16(const std::uint16_t value) {
        for (int i = 0; i < 2; ++i) bytes_.push_back(static_cast<std::uint8_t>(value >> (8 * i)));
    }
    void U32(const std::uint32_t value) {
        for (int i = 0; i < 4; ++i) bytes_.push_back(static_cast<std::uint8_t>(value >> (8 * i)));
    }
    void Size(const std::size_t value) {
        if (value > UINT32_MAX) Fail("the shader file has a part above 4 GiB");
        U32(static_cast<std::uint32_t>(value));
    }
    void String(const std::string& text) {
        Size(text.size());
        bytes_.insert(bytes_.end(), text.begin(), text.end());
    }
    void Raw(const Bytes& data) {
        Size(data.size());
        bytes_.insert(bytes_.end(), data.begin(), data.end());
    }
    [[nodiscard]] const Bytes& Data() const noexcept { return bytes_; }

private:
    Bytes bytes_;
};

constexpr std::string_view kShaderFileMagic = "GYOSHADR";
constexpr std::uint32_t kShaderFileVersion = 4;

// A variant's key as the file writes it (render's ShaderVariantKey; ShaderStage, ShaderPass and ColourSpace's values).
struct VariantKey {
    std::uint8_t stage = 2;
    std::uint8_t pass = 1;
    std::uint8_t colourSpace = 1;
    std::uint8_t dither = 0;
};
constexpr std::uint8_t kVertexStage = 1;
constexpr std::uint8_t kFragmentStage = 2;
constexpr std::uint8_t kEncodedSpace = 1;
constexpr std::uint8_t kLinearSpace = 2;

// The defines a variant of this key is compiled with: the rows of render's ShaderVariantDefines.h its key matches.
std::vector<std::pair<std::string, std::string>> DefinesOf(const VariantKey& key) {
    std::vector<std::pair<std::string, std::string>> defines;
#define GYO_SHADER_VARIANT_DEFINE_ROW(field, value, name, defined) \
    if (key.field == (value)) defines.emplace_back(#name, #defined);
    GYO_SHADER_VARIANT_DEFINE_LIST(GYO_SHADER_VARIANT_DEFINE_ROW)
#undef GYO_SHADER_VARIANT_DEFINE_ROW
    return defines;
}

std::uint8_t FormatCode(const std::string& format) {
    if (format == "spirv") return 1;
    if (format == "dxil") return 2;
    return 3;
}

// The shader's parameters and textures: one for every variant (Process checked they reflect alike).
void WriteLayout(ShaderFile& file, const Reflection& reflection, const Sampled& sampled) {
    file.U32(reflection.parameterBytes);
    file.Size(reflection.parameters.size());
    for (const Parameter& parameter : reflection.parameters) {
        file.String(parameter.name);
        file.U32(parameter.offset);
        file.U8(static_cast<std::uint8_t>(parameter.type));
    }
    file.Size(sampled.textures.size());
    for (const std::string& texture : sampled.textures) file.String(texture);
    file.U32(sampled.viewTextures);
}

// A variant: its key, what it declares besides its samplers (a fragment variant's: one for each of the textures' names
// and the view's textures; a vertex variant's: none) and its code.
void WriteVariant(ShaderFile& file, const VariantKey& key, const Result& result) {
    file.U8(key.stage);
    file.U8(key.pass);
    file.U8(key.colourSpace);
    file.U8(key.dither);
    file.U32(result.resources.num_storage_textures);
    file.U32(result.resources.num_storage_buffers);
    file.U32(result.resources.num_uniform_buffers);
    file.Size(result.compiled.size());
    for (const Compiled& compiled : result.compiled) {
        file.U8(FormatCode(compiled.format));
        file.String(compiled.entryPoint);
        file.Raw(compiled.code);
    }
}

std::string StemOf(const std::string& path) {
    const std::size_t slash = path.find_last_of("/\\");
    std::string name = slash == std::string::npos ? path : path.substr(slash + 1);
    const std::size_t dot = name.find('.');
    return Identifier(dot == std::string::npos ? name : name.substr(0, dot));
}

// A vertex stage reads no texture (render's ShaderAbi.hpp, MaterialVertexMisfit; RC-E0-1: the file keeps no vertex
// sampler), and its storage buffer, when it declares one, is the visibility ranges at t0, space0.
void CheckVertex(const Result& result) {
    const std::string where = result.shader->path + " (" + result.shader->name + ")";
    if (result.resources.num_samplers != 0 || result.resources.num_storage_textures != 0) {
        Fail(where + ": the vertex stage samples textures or declares storage textures (a material's vertex stage reads none)");
    }
    const auto buffers = result.reflection->Bound(SPVC_RESOURCE_TYPE_STORAGE_BUFFER, kVertexStorageSet, "storage buffers");
    for (std::size_t i = 0; i < buffers.size(); ++i) {
        if (buffers[i].first != i) Fail(where + ": storage buffer " + buffers[i].second + " is not at t" + std::to_string(i) + ", space0");
    }
}

int Process(const Options& options) {
    const Settings settings = ReadSettings(options.settings);
    // The variants in the file's key order: the vertex stage, then the fragment stage's colour spaces.
    std::vector<std::pair<VariantKey, Shader>> variants;
    const std::string stem = StemOf(options.input);
    const auto add = [&](const VariantKey key, const std::string& suffix, const SDL_ShaderCross_ShaderStage stage, const char* entryPoint) {
        variants.emplace_back(key, Shader{stem + suffix, stage, options.input, DefinesOf(key), entryPoint});
    };
    if (settings.vertex) add(VariantKey{kVertexStage, 1, kEncodedSpace, 0}, "_vertex", SDL_SHADERCROSS_SHADERSTAGE_VERTEX, "VertexMain");
    if (settings.fragment && settings.encoded) add(VariantKey{kFragmentStage, 1, kEncodedSpace, 0}, "_encoded", SDL_SHADERCROSS_SHADERSTAGE_FRAGMENT, "main");
    if (settings.fragment && settings.linear) add(VariantKey{kFragmentStage, 1, kLinearSpace, 0}, "_linear", SDL_SHADERCROSS_SHADERSTAGE_FRAGMENT, "main");
    std::vector<Result> results;
    // The file keeps one layout for every variant (render-pipeline declaration 18.13): the fragment variants' parameters
    // and textures, the same in each of them; the vertex stage reads the same parameters, or declares none.
    std::optional<Reflection> fragmentParameters;
    std::optional<Reflection> vertexParameters;
    std::optional<Sampled> sampled;
    for (const auto& [key, variant] : variants) {
        // The file keeps no sampler count: a reader takes one for each texture's name and view texture of a fragment
        // variant (CompileShader checked SDL_shadercross counts as many), none for a vertex variant (CheckVertex).
        results.push_back(CompileShader(variant, options));
        const Result& result = results.back();
        const bool vertex = key.stage == kVertexStage;
        if (vertex) CheckVertex(result);
        const Reflection reflection = Reflect(*result.reflection, vertex ? kVertexParameters : kFragmentParameters);
        if (vertex) {
            vertexParameters = reflection;
            continue;
        }
        if ((fragmentParameters && *fragmentParameters != reflection) || (sampled && *sampled != result.sampled)) {
            Fail(options.input + ": the encoded and linear variants lay out their parameters or textures differently");
        }
        fragmentParameters = reflection;
        sampled = result.sampled;
    }
    if (vertexParameters && vertexParameters->parameterBytes != 0 && fragmentParameters && *vertexParameters != *fragmentParameters) {
        Fail(options.input + ": the vertex and fragment stages lay out their parameters differently");
    }
    const Reflection parameters = fragmentParameters ? *fragmentParameters : vertexParameters.value_or(Reflection{});
    ShaderFile file;
    for (const char c : kShaderFileMagic) file.U8(static_cast<std::uint8_t>(c));
    file.U32(kShaderFileVersion);
    file.U8(static_cast<std::uint8_t>(settings.use));
    file.U8(0);
    file.U16(static_cast<std::uint16_t>(variants.size()));
    WriteLayout(file, parameters, sampled.value_or(Sampled{}));
    for (std::size_t i = 0; i < variants.size(); ++i) WriteVariant(file, variants[i].first, results[i]);

    const Bytes source = Read(options.input);
    std::vector<std::string> includes;
    ListDirectory(options.include, includes);
    std::vector<std::string> visited;
    CollectIncludes(std::string(source.begin(), source.end()), options.include, includes, visited);
    std::string dependencies = "{\"version\": 1, \"files\": [";
    for (std::size_t i = 0; i < includes.size(); ++i) dependencies += (i == 0 ? "" : ", ") + JsonString(includes[i]);
    dependencies += "]}\n";
    Publish(options.dependencies, dependencies.data(), dependencies.size());
    Publish(options.output, file.Data().data(), file.Data().size());
    return 0;
}

} // namespace

int main(int argc, char** argv) {
    try {
        const Options options = Parse(argc, argv);
        if (!SDL_ShaderCross_Init()) Fail("SDL_ShaderCross_Init: " + SDLError());
        const int code = options.process ? Process(options) : Embed(options);
        SDL_ShaderCross_Quit();
        return code;
    } catch (const std::exception& error) {
        std::fprintf(stderr, "gyo_sdl_gpu_shader_tool: %s\n", error.what());
        return 1;
    }
}
