// sdl_gpu.linkage_fixtures (label cpu, v8-arch-gyo2-d3d12-pipeline T1b): hand-written vertex and pixel shader pairs
// outside render's ABI (tests/linkage/), compiled by the shader tool's embedding mode into a generated source of their
// own and checked to link on Direct3D 12 with DxilLinkage.hpp: the inputs DXC drops, put back with their interpolation
// (nointerpolation, noperspective, centroid, sample), integers, a clip distance, values the pixel shader makes itself.
// Its own executable: the generated source defines EmbeddedShaders(), as the Plugin's does. Registered only when the
// build compiles DXIL.

#include <cstdio>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "DxilLinkage.hpp"
#include "EmbeddedShaders.hpp"

namespace GYO::Plugins::SDLGPU {

namespace {

namespace L = GYO::Plugins::SDLGPU::Linkage;

std::optional<L::Signatures> Dxil(const std::string& name) {
    const EmbeddedShader* shader = FindEmbeddedShader(name);
    if (shader == nullptr) return std::nullopt;
    for (const CompiledShader& compiled : shader->compiled) {
        if (compiled.format == ShaderFormat::Dxil) return L::Read(compiled.code);
    }
    return std::nullopt;
}

} // namespace

int LinkageFixtures() {
    constexpr std::string_view kPairs[] = {"interp", "nopersp", "pack22", "ints", "clip", "posface", "centroid", "sample", "matall"};
    int failures = 0;
    int linked = 0;
    for (const std::string_view pair : kPairs) {
        const std::optional<L::Signatures> vertex = Dxil(std::string(pair) + ".vert");
        const std::optional<L::Signatures> pixel = Dxil(std::string(pair) + ".frag");
        if (!vertex || !pixel) {
            std::printf("[linkage-fixtures] %.*s: no DXIL\n", static_cast<int>(pair.size()), pair.data());
            ++failures;
            continue;
        }
        const std::vector<std::string> problems = L::Problems(vertex->outputs, pixel->inputs);
        for (const std::string& problem : problems) {
            std::printf("[linkage-fixtures] %.*s: %s\n", static_cast<int>(pair.size()), pair.data(), problem.c_str());
        }
        if (problems.empty()) {
            ++linked;
        } else {
            ++failures;
        }
    }
    std::printf("[linkage-fixtures] %d of %zu pairs linked\n", linked, std::size(kPairs));
    return failures == 0 && linked == static_cast<int>(std::size(kPairs)) ? 0 : 1;
}

} // namespace GYO::Plugins::SDLGPU

int main() { return GYO::Plugins::SDLGPU::LinkageFixtures(); }
