#include "engine/model/Tangents.hpp"

#include <array>
#include <cstdint>
#include <map>
#include <vector>

#include "adapters/mikktspace/MikkTSpace.hpp"

namespace GYO::Engine::Model {

bool GenerateTangents(Mesh& mesh) {
    const std::size_t vertexCount = mesh.positions.size();
    if (mesh.uvs.empty() || mesh.uvs.size() != vertexCount || mesh.normals.size() != vertexCount || mesh.indices.size() % 3 != 0) return false;
    const std::vector<std::array<float, 4>> corners = Detail::CornerTangents(mesh.positions, mesh.normals, mesh.uvs, mesh.indices);
    const bool skinned = !mesh.vertexJoints.empty();
    std::vector<std::array<float, 4>> tangents(vertexCount);
    std::vector<bool> given(vertexCount, false);
    // The copies made of each vertex, by their tangent.
    std::map<std::uint32_t, std::vector<std::uint32_t>> copies;
    for (std::size_t i = 0; i < mesh.indices.size(); ++i) {
        const std::uint32_t vertex = mesh.indices[i];
        const std::array<float, 4>& tangent = corners[i];
        if (!given[vertex]) {
            tangents[vertex] = tangent;
            given[vertex] = true;
            continue;
        }
        if (tangents[vertex] == tangent) continue;
        std::vector<std::uint32_t>& made = copies[vertex];
        std::uint32_t found = vertex;
        for (const std::uint32_t copy : made) {
            if (tangents[copy] == tangent) found = copy;
        }
        if (found == vertex) {
            found = static_cast<std::uint32_t>(mesh.positions.size());
            mesh.positions.push_back(mesh.positions[vertex]);
            mesh.normals.push_back(mesh.normals[vertex]);
            mesh.uvs.push_back(mesh.uvs[vertex]);
            if (skinned) {
                mesh.vertexJoints.push_back(mesh.vertexJoints[vertex]);
                mesh.vertexWeights.push_back(mesh.vertexWeights[vertex]);
            }
            tangents.push_back(tangent);
            given.push_back(true);
            made.push_back(found);
        }
        mesh.indices[i] = found;
    }
    mesh.tangents = std::move(tangents);
    return true;
}

} // namespace GYO::Engine::Model
