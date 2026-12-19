#pragma once

// The tests' own shaders (shaders/<name>.hlsl and its settings), processed at build time by sdl_gpu's shader processor
// — the command it registers for a game's shaders (tests/CMakeLists.txt) — into render's shader files, read here with
// render's ShaderLoader (render-pipeline declaration 18). The tests hand them to frames through RenderShaders::Loaded,
// as a game's render World does with its shader assets.

#include <cstddef>
#include <memory>
#include <string_view>
#include <vector>

#include "engine/render/ShaderData.hpp"

namespace GYO::Plugins::SDLGPU {

// The processed shader of this name (read and loaded once for the executable); nullptr when its file is missing or
// does not load (the reason in why).
[[nodiscard]] std::shared_ptr<const Engine::Render::ShaderData> TestShaderData(std::string_view name, std::string* why = nullptr);

// The bytes of the processed shader file of this name (for the cases that load it themselves); empty when missing.
[[nodiscard]] std::vector<std::byte> TestShaderFile(std::string_view name);

} // namespace GYO::Plugins::SDLGPU
