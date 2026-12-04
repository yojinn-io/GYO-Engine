#include "engine/model/Tangents.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <vector>

#include "adapters/mikktspace/MikkTSpace.hpp"

namespace GYO::Engine::Model {

bool GenerateTangents(Mesh& mesh) {
    const std::size_t vertexCount = mesh.positions.size();
    if (mesh.uvs.empty() || mesh.uvs.size() != vertexCount || mesh.normals.size() != vertexCount || mesh.indices.size() % 3 != 0) return false;
    const bool skinned = !mesh.vertexJoints.empty() || !mesh.vertexWeights.empty();
    if (skinned && (mesh.vertexJoints.size() != vertexCount || mesh.vertexWeights.size() != vertexCount)) return false;
    if (std::any_of(mesh.indices.begin(), mesh.indices.end(), [&](const std::uint32_t i) { return i >= vertexCount; })) return false;
    const std::optional<std::vector<std::array<float, 4>>> generated = Detail::CornerTangents(mesh.positions, mesh.normals, mesh.uvs, mesh.indices);
    if (!generated) return false;
    const std::vector<std::array<float, 4>>& corners = *generated;
    // A vertex no triangle names keeps a tangent of a unit length and a sign.
    std::vector<std::array<float, 4>> tangents(vertexCount, std::array<float, 4>{1.0F, 0.0F, 0.0F, 1.0F});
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
