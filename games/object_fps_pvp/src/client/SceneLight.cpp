#include "client/SceneLight.hpp"

#include "client/SystemMounts.hpp"
#include "gyo/GameConfig.hpp"

#include "engine/asset/AssetId.hpp"
#include "engine/base/Log.hpp"
#include "engine/render/StandardMaterial.hpp"
#include "engine/world_asset/AssetRequests.hpp"
#include "engine/world_asset/AssetView.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <utility>
#include <variant>
#include <vector>

namespace object_fps_pvp::client {

namespace A = GYO::Engine::Asset;
namespace Base = GYO::Engine::Base;
namespace IM = GYO::Engine::Image;
namespace K = GYO::Kernel;
namespace Math = GYO::Engine::Math;
namespace MD = GYO::Engine::Model;
namespace R = GYO::Engine::Render;
namespace VM = GYO::Engine::VoxelMap;
namespace WA = GYO::Engine::WorldAsset;

namespace {

// The even light against the sky's intensity: as bright on the whole as the sky's light makes the arena.
constexpr float kEvenLight = 1.5F;

// A light picture with a share of its colour taken out (each texel moved towards its own luminance, Rec. 709).
std::shared_ptr<const IM::ImageData> Desaturated(const IM::ImageData& image, const float share) {
    std::vector<std::uint8_t> bytes(image.Bytes().begin(), image.Bytes().end());
    std::array<std::uint16_t, 4> texel{};
    for (std::size_t at = 0; at < bytes.size(); at += sizeof(texel)) {
        std::memcpy(texel.data(), &bytes[at], sizeof(texel));
        const Math::Vec3 color{IM::FromHalf(texel[0]), IM::FromHalf(texel[1]), IM::FromHalf(texel[2])};
        const float grey = 0.2126F * color.x + 0.7152F * color.y + 0.0722F * color.z;
        const auto moved = [&](const float value) { return IM::ToHalf(value + (grey - value) * share); };
        texel = {moved(color.x), moved(color.y), moved(color.z), texel[3]};
        std::memcpy(&bytes[at], texel.data(), sizeof(texel));
    }
    return std::make_shared<const IM::ImageData>(image.Width(), image.Height(), image.GetColorSpace(), image.Format(), image.LevelCount(),
                                                 std::move(bytes), image.Shape());
}

// Why a light picture cannot light (empty: it can, or it is still loading).
std::string Unusable(const WA::AssetView& view, const A::Handle<IM::ImageData>& handle) {
    if (const A::AssetLoadFailure* failure = view.Failure(handle)) return "did not load (" + Base::Describe(*failure) + ")";
    const IM::ImageData* image = view.Get(handle);
    if (image == nullptr || (image->Shape() == IM::ImageShape::Cube && image->Format() == IM::ImageFormat::Rgba16Float)) return {};
    return "is not a cube of light";
}

// What the cameras carry (none: a picture is still loading).
std::optional<SceneLight::OnCamera> CameraLight(const SceneLight& light, const WA::AssetView& view) {
    const float intensity = light.light->intensity.value_or(R::kDefaultEnvironmentLuminance);
    for (const A::Handle<IM::ImageData>& handle : {light.diffuse, light.specular}) {
        const std::string why = Unusable(view, handle);
        if (why.empty()) continue;
        // Without a light the arena would be black.
        Base::Log(Base::LogLevel::Warning, GYO_GAME_ID, "the light picture " + std::string(handle.Id().Text()) + " " + why + ": the light is even");
        return SceneLight::OnCamera{std::nullopt, R::AmbientLight{.brightness = intensity * kEvenLight}};
    }
    const IM::ImageData* diffuse = view.Get(light.diffuse);
    if (diffuse == nullptr || view.Get(light.specular) == nullptr) return std::nullopt;
    R::EnvironmentMapLight sky;
    sky.diffuseMap = Desaturated(*diffuse, light.light->diffuseDesaturation);
    sky.specularMap = light.specular;
    sky.intensity = intensity;
    sky.rotation = light.rotation;
    // The sky's light comes from every side already: no ambient light over it.
    return SceneLight::OnCamera{std::move(sky), R::AmbientLight{.brightness = 0.0F}};
}

K::SystemResult LightCameras(K::Res<WA::AssetView> view, K::ResMut<SceneLight> light,
                             K::Query<K::Read<LitCamera>, K::Without<R::AmbientLight>> cameras,
                             K::CommandsFor<K::Inserts<R::EnvironmentMapLight, R::AmbientLight>, K::Removes<>> commands) {
    if (!light.Read().light) return {};
    if (!light.Read().cameras) {
        std::optional<SceneLight::OnCamera> known = CameraLight(light.Read(), *view);
        if (!known) return {};
        light->cameras = std::move(known);
    }
    const SceneLight::OnCamera& given = *light.Read().cameras;
    cameras.ForEach([&](const K::EntityId camera, const LitCamera&) {
        if (given.sky) commands.Insert(camera, *given.sky);
        commands.Insert(camera, given.even);
    });
    return {};
}

R::MeshMaterial3d LitMaterial(const SceneLight& light, const R::Mesh3d& mesh, const present::Surface& surface) {
    if (!light.light) return {};
    if (std::holds_alternative<std::monostate>(mesh.image) && surface == light.surfaces.other) return R::MeshMaterial3d{.material = light.plain};
    R::StandardMaterial material;
    material.baseColorTexture = mesh.image;
    material.filter = mesh.filter;
    material.perceptualRoughness = surface.roughness;
    material.metallic = surface.metallic;
    // Both faces, as the unlit things are drawn.
    material.cull = R::CullMode::None;
    return R::MeshMaterial3d{.material = std::make_shared<const R::Material3d>(R::StandardMaterialOf(material))};
}

} // namespace

void RegisterSceneLightTypes(GYO::Engine::Orchestration::WorldSetup& setup) {
    setup.Registrar().Resource<SceneLight>({.name = "object_fps_pvp.SceneLight"});
    setup.Registrar().Component<LitCamera>({.name = "object_fps_pvp.LitCamera"});
}

void BuildSceneLight(GYO::Engine::Orchestration::WorldSetup& setup) {
    setup.Registrar().AddSystem<&LightCameras>(InUpdate("object_fps_pvp.LightCameras"));
}

bool PrepareSceneLight(K::World& world, const sim::ArenaContent& arena, const present::SkySettings& skies,
                       const present::SurfaceSettings& surfaces, const Math::Quaternion& rotation) {
    SceneLight light;
    const present::Sky* sky = present::SkyOf(arena, skies);
    if (sky != nullptr && sky->light) {
        const WA::AssetRequests& requests = *world.Resource<WA::AssetRequests>();
        light.light = sky->light;
        light.diffuse = requests.Load<IM::ImageData>(A::AssetId(sky->light->diffuse));
        light.specular = requests.Load<IM::ImageData>(A::AssetId(sky->light->specular));
        light.rotation = rotation;
        light.surfaces = surfaces;
        R::StandardMaterial plain;
        plain.perceptualRoughness = surfaces.other.roughness;
        plain.metallic = surfaces.other.metallic;
        plain.cull = R::CullMode::None;
        light.plain = std::make_shared<const R::Material3d>(R::StandardMaterialOf(plain));
    }
    const bool lit = light.light.has_value();
    world.SetResource(std::move(light));
    return lit;
}

R::MeshMaterial3d MaterialOf(const SceneLight& light, const R::Mesh3d& mesh) { return LitMaterial(light, mesh, light.surfaces.other); }

R::MeshMaterial3d MaterialOf(const SceneLight& light, const R::Mesh3d& mesh, const MD::ModelData& model) {
    const auto* handle = std::get_if<A::Handle<MD::ModelData>>(&mesh.model);
    const std::uint32_t material = mesh.mesh < model.meshes.size() ? model.meshes[mesh.mesh].material : MD::kNoMaterial;
    if (handle == nullptr || material >= model.materials.size()) return MaterialOf(light, mesh);
    return LitMaterial(light, mesh, present::SurfaceOf(light.surfaces, handle->Id().Text(), model.materials[material].name));
}

void TakeOutPaintedShade(VM::VoxelPaletteImage& palette) {
    const std::size_t row = std::size_t{palette.width} * 4;
    const std::vector<std::uint8_t> top(palette.pixels.begin() + static_cast<std::ptrdiff_t>(row * static_cast<std::size_t>(VM::VoxelFace::PositiveY)),
                                        palette.pixels.begin() + static_cast<std::ptrdiff_t>(row * (static_cast<std::size_t>(VM::VoxelFace::PositiveY) + 1)));
    for (std::size_t face = 0; face < palette.height; ++face) {
        std::ranges::copy(top, palette.pixels.begin() + static_cast<std::ptrdiff_t>(face * row));
    }
}

} // namespace object_fps_pvp::client
