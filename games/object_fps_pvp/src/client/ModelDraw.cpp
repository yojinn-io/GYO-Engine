#include "client/ModelDraw.hpp"

#include "engine/math/linear/Quaternion.hpp"
#include "engine/math/linear/Vec3.hpp"
#include "engine/math/scalar/ColorSpace.hpp"

#include <algorithm>
#include <cmath>

namespace object_fps_pvp::client {

namespace A = GYO::Engine::Asset;
namespace Math = GYO::Engine::Math;
namespace R = GYO::Engine::Render;
namespace T = GYO::Engine::Transform;
namespace WA = GYO::Engine::WorldAsset;

namespace {

R::Color8 MaterialColor(const GYO::Engine::Model::ModelData& model, const std::uint32_t material) {
    if (material >= model.materials.size()) return R::Color8{255, 255, 255, 255};
    const auto& c = model.materials[material].baseColor;
    const auto byte = [](const float linear) { return static_cast<std::uint8_t>(std::lround(Math::EncodeSrgb(linear) * 255.0F)); };
    return R::Color8{byte(c[0]), byte(c[1]), byte(c[2]), static_cast<std::uint8_t>(std::lround(std::clamp(c[3], 0.0F, 1.0F) * 255.0F))};
}

} // namespace

T::Transform FromSimilarity(const Math::Matrix4& m) {
    T::Transform t;
    const auto& v = m.values;
    t.translation = {v[12], v[13], v[14]};
    const float scale = Math::Length(Math::Vec3{v[0], v[1], v[2]});
    t.scale = {scale, scale, scale};
    // The rotation from the normalized 3x3 (columns are the axes).
    const float r00 = v[0] / scale, r01 = v[4] / scale, r02 = v[8] / scale;
    const float r10 = v[1] / scale, r11 = v[5] / scale, r12 = v[9] / scale;
    const float r20 = v[2] / scale, r21 = v[6] / scale, r22 = v[10] / scale;
    Math::Quaternion q;
    const float trace = r00 + r11 + r22;
    if (trace > 0.0F) {
        const float k = 0.5F / std::sqrt(trace + 1.0F);
        q = {(r21 - r12) * k, (r02 - r20) * k, (r10 - r01) * k, 0.25F / k};
    } else if (r00 > r11 && r00 > r22) {
        const float k = 2.0F * std::sqrt(1.0F + r00 - r11 - r22);
        q = {0.25F * k, (r01 + r10) / k, (r02 + r20) / k, (r21 - r12) / k};
    } else if (r11 > r22) {
        const float k = 2.0F * std::sqrt(1.0F + r11 - r00 - r22);
        q = {(r01 + r10) / k, 0.25F * k, (r12 + r21) / k, (r02 - r20) / k};
    } else {
        const float k = 2.0F * std::sqrt(1.0F + r22 - r00 - r11);
        q = {(r02 + r20) / k, (r12 + r21) / k, 0.25F * k, (r10 - r01) / k};
    }
    t.rotation = Math::NormalizeOrIdentity(q);
    return t;
}

R::Mesh3d MeshOf(const A::Handle<GYO::Engine::Model::ModelData>& handle, const GYO::Engine::Model::ModelData& model,
                 const std::uint32_t m, const WA::AssetRequests& requests) {
    R::Mesh3d mesh;
    mesh.model = handle;
    mesh.mesh = m;
    const std::uint32_t material = model.meshes[m].material;
    if (material < model.materials.size() && !model.materials[material].baseColorImage.Id().Empty()) {
        mesh.image = requests.Load(model.materials[material].baseColorImage);
    } else {
        mesh.color = MaterialColor(model, material);
    }
    return mesh;
}

} // namespace object_fps_pvp::client
