#include "adapters/mikktspace/MikkTSpace.hpp"

#include <mikktspace.h>

namespace GYO::Engine::Model::Detail {
namespace {

// What MikkTSpace reads and writes, behind its user data.
struct Geometry final {
    std::span<const Math::Vec3> positions;
    std::span<const Math::Vec3> normals;
    std::span<const Math::Vec2> uvs;
    std::span<const std::uint32_t> indices;
    std::vector<std::array<float, 4>>* out = nullptr;
};

const Geometry& Of(const SMikkTSpaceContext* context) { return *static_cast<const Geometry*>(context->m_pUserData); }

std::uint32_t VertexOf(const SMikkTSpaceContext* context, const int face, const int corner) {
    return Of(context).indices[static_cast<std::size_t>(face) * 3 + static_cast<std::size_t>(corner)];
}

int Faces(const SMikkTSpaceContext* context) { return static_cast<int>(Of(context).indices.size() / 3); }

int CornersOfFace(const SMikkTSpaceContext*, const int) { return 3; }

void Position(const SMikkTSpaceContext* context, float out[], const int face, const int corner) {
    const Math::Vec3 p = Of(context).positions[VertexOf(context, face, corner)];
    out[0] = p.x;
    out[1] = p.y;
    out[2] = p.z;
}

void Normal(const SMikkTSpaceContext* context, float out[], const int face, const int corner) {
    const Math::Vec3 n = Of(context).normals[VertexOf(context, face, corner)];
    out[0] = n.x;
    out[1] = n.y;
    out[2] = n.z;
}

void TexCoord(const SMikkTSpaceContext* context, float out[], const int face, const int corner) {
    const Math::Vec2 uv = Of(context).uvs[VertexOf(context, face, corner)];
    out[0] = uv.x;
    out[1] = uv.y;
}

void SetTangent(const SMikkTSpaceContext* context, const float tangent[], const float sign, const int face, const int corner) {
    (*Of(context).out)[static_cast<std::size_t>(face) * 3 + static_cast<std::size_t>(corner)] = {tangent[0], tangent[1], tangent[2], sign};
}

} // namespace

std::optional<std::vector<std::array<float, 4>>> CornerTangents(const std::span<const Math::Vec3> positions, const std::span<const Math::Vec3> normals,
                                                 const std::span<const Math::Vec2> uvs, const std::span<const std::uint32_t> indices) {
    // A corner MikkTSpace gives nothing (it gives every corner of a triangle it reads) stays without a tangent.
    std::vector<std::array<float, 4>> out(indices.size(), std::array<float, 4>{0.0F, 0.0F, 0.0F, 1.0F});
    Geometry geometry{positions, normals, uvs, indices, &out};
    SMikkTSpaceInterface callbacks{};
    callbacks.m_getNumFaces = &Faces;
    callbacks.m_getNumVerticesOfFace = &CornersOfFace;
    callbacks.m_getPosition = &Position;
    callbacks.m_getNormal = &Normal;
    callbacks.m_getTexCoord = &TexCoord;
    callbacks.m_setTSpaceBasic = &SetTangent;
    SMikkTSpaceContext context{};
    context.m_pInterface = &callbacks;
    context.m_pUserData = &geometry;
    if (genTangSpaceDefault(&context) == 0) return std::nullopt;
    return out;
}

} // namespace GYO::Engine::Model::Detail
