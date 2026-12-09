#pragma once

// The shaders and materials of the tests' frames (render-pipeline declarations 17 and 18): one RenderShaders for the
// whole test executable (a render World's own table, as the Plugin's GPUSubmit reads it), the tests' processed shaders
// given ids in it (TestShaders.hpp), and the built-in unlit material of a texture as mesh_render makes it
// (Render::UnlitMaterial, its shaders' names given ids here).

#include <doctest/doctest.h>

#include <cstdint>
#include <string>
#include <string_view>

#include "engine/render/Pipeline3d.hpp"
#include "engine/render/RenderCommands.hpp"
#include "engine/render/RenderShaders.hpp"
#include "engine/render/ShaderAbi.hpp"

#include "TestShaders.hpp"

namespace GYO::Plugins::SDLGPU {

[[nodiscard]] inline Engine::Render::RenderShaders& TestShaderNames() {
    static Engine::Render::RenderShaders shaders;
    return shaders;
}

// The id of a processed test shader's variant of this key (RenderShaders::Loaded; by default the fragment stage's for
// a target of bytes); ShaderId{} when it has no such variant. A test shader that does not load fails the case, saying
// why.
[[nodiscard]] inline Engine::Render::ShaderId TestShader(const std::string_view name,
                                                         const Engine::Render::ShaderVariantKey key = Engine::Render::FragmentKey(Engine::Render::ColourSpace::Encoded)) {
    std::string why;
    const std::shared_ptr<const Engine::Render::ShaderData> data = TestShaderData(name, &why);
    REQUIRE_MESSAGE(data.get() != nullptr, why);
    return TestShaderNames().Loaded(data, key);
}

// The built-in unlit material of texture (the white one: the instance's colour alone), its shaders named in shaders
// (a World's own, for a frame its GPUSubmit draws), the dithered ones for a draw that crossfades among them.
[[nodiscard]] inline Engine::Render::ExtractedMaterial UnlitOf(const Engine::Render::TextureId texture,
                                                                Engine::Render::RenderShaders& shaders = TestShaderNames()) {
    namespace Abi = Engine::Render::ShaderAbi;
    Engine::Render::ExtractedMaterial material;
    namespace R = Engine::Render;
    material.shaders = {{R::FragmentKey(R::ColourSpace::Encoded), shaders.Named(Abi::ShaderName(Abi::kMesh3DFragmentSource))},
                        {R::FragmentKey(R::ColourSpace::Encoded, true), shaders.Named(Abi::ShaderName(Abi::kMesh3DDitherFragmentSource))},
                        {R::FragmentKey(R::ColourSpace::Linear), shaders.Named(Abi::ShaderName(Abi::kMesh3DLinearFragmentSource))},
                        {R::FragmentKey(R::ColourSpace::Linear, true), shaders.Named(Abi::ShaderName(Abi::kMesh3DLinearDitherFragmentSource))}};
    material.textures = {texture};
    return material;
}

// The index of material in the pass's materials, added when no equal one is there (render's AddMaterial, as Queue3d
// puts each one once).
[[nodiscard]] inline std::uint32_t Use(Engine::Render::Pass3D& pass, const Engine::Render::ExtractedMaterial& material) {
    return Engine::Render::AddMaterial(pass.materials, material);
}

} // namespace GYO::Plugins::SDLGPU
