#pragma once

// The shader names and materials of the tests' frames (render-pipeline declaration 17): one RenderShaders for the
// whole test executable (a render World's own table, as the Plugin's GPUSubmit reads it), and the built-in unlit
// material of a texture as mesh_render makes it (Render::UnlitMaterial, its shaders' names given ids here).

#include <algorithm>
#include <cstdint>
#include <string_view>

#include "engine/render/RenderCommands.hpp"
#include "engine/render/RenderShaders.hpp"
#include "engine/render/ShaderAbi.hpp"

namespace GYO::Plugins::SDLGPU {

[[nodiscard]] inline Engine::Render::RenderShaders& TestShaderNames() {
    static Engine::Render::RenderShaders shaders;
    return shaders;
}

[[nodiscard]] inline Engine::Render::ShaderId TestShader(const std::string_view name) { return TestShaderNames().Named(name); }

// The built-in unlit material of texture (the white one: the instance's colour alone), its shaders named in shaders
// (a World's own, for a frame its GPUSubmit draws).
[[nodiscard]] inline Engine::Render::ExtractedMaterial UnlitOf(const Engine::Render::TextureId texture,
                                                                Engine::Render::RenderShaders& shaders = TestShaderNames()) {
    namespace Abi = Engine::Render::ShaderAbi;
    Engine::Render::ExtractedMaterial material;
    material.encoded = shaders.Named(Abi::ShaderName(Abi::kMesh3DFragmentSource));
    material.linear = shaders.Named(Abi::ShaderName(Abi::kMesh3DLinearFragmentSource));
    material.textures = {texture};
    return material;
}

// The index of material in the pass's materials, added when no equal one is there (as Queue3d puts each one once).
[[nodiscard]] inline std::uint32_t Use(Engine::Render::Pass3D& pass, const Engine::Render::ExtractedMaterial& material) {
    const auto found = std::find(pass.materials.begin(), pass.materials.end(), material);
    if (found != pass.materials.end()) return static_cast<std::uint32_t>(found - pass.materials.begin());
    pass.materials.push_back(material);
    return static_cast<std::uint32_t>(pass.materials.size() - 1);
}

} // namespace GYO::Plugins::SDLGPU
