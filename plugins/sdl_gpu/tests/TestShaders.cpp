// The tests' processed shaders (TestShaders.hpp): read from the build's test shader directory (tests/CMakeLists.txt,
// GYO_SDL_GPU_TEST_SHADER_DIR) and loaded with render's ShaderLoader.
#include "TestShaders.hpp"

#include <map>
#include <string>
#include <vector>

#include "engine/asset/LoadContext.hpp"
#include "engine/asset/ReadWholeFile.hpp"
#include "engine/render/ShaderLoader.hpp"

namespace GYO::Plugins::SDLGPU {

std::vector<std::byte> TestShaderFile(const std::string_view name) {
    const std::string path = std::string(GYO_SDL_GPU_TEST_SHADER_DIR) + "/" + std::string(name) + ".shader";
    auto bytes = Engine::Asset::ReadWholeFile(path, Engine::Render::ShaderLoader::kDefaultMaxBytes);
    return bytes ? std::move(*bytes) : std::vector<std::byte>{};
}

std::shared_ptr<const Engine::Render::ShaderData> TestShaderData(const std::string_view name, std::string* why) {
    static std::map<std::string, std::shared_ptr<const Engine::Render::ShaderData>, std::less<>> loaded;
    if (const auto found = loaded.find(name); found != loaded.end()) return found->second;
    const std::vector<std::byte> bytes = TestShaderFile(name);
    if (bytes.empty()) {
        if (why != nullptr) *why = "no processed file for " + std::string(name);
        return nullptr;
    }
    Engine::Asset::LoadContext context(Engine::Asset::AssetId(std::string("test.shader.") + std::string(name)), std::string(name) + ".hlsl",
                                       Engine::Render::ShaderLoader::kDefaultMaxBytes);
    auto data = Engine::Render::ShaderLoader{}.Load(bytes, Engine::Render::ShaderLoaderSettings{}, context);
    if (!data) {
        if (why != nullptr) *why = data.error().message + ": " + data.error().detail;
        return nullptr;
    }
    auto shared = std::make_shared<const Engine::Render::ShaderData>(std::move(*data));
    loaded.emplace(std::string(name), shared);
    return shared;
}

} // namespace GYO::Plugins::SDLGPU
