#include "client/SceneLight.hpp"

#include "client/SkyCourseView.hpp"
#include "client/SkyView.hpp"
#include "client/SystemMounts.hpp"
#include "object_fps_pvp/present/SkyCourse.hpp"
#include "gyo/GameConfig.hpp"

#include "engine/asset/AssetId.hpp"
#include "engine/base/Log.hpp"
#include "engine/math/scalar/ColorSpace.hpp"
#include "engine/render/Lights.hpp"
#include "engine/render/StandardMaterial.hpp"
#include "engine/world_asset/AssetRequests.hpp"
#include "engine/world_asset/AssetView.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <optional>
#include <span>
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

// A changing sky's light follows the round in this many steps from its start to its limit: a new picture goes to the GPU
// at each, and one step is too small to see.
constexpr float kLightSteps = 1024.0F;
// The lanes of a new mix made in one frame, so that no frame carries the whole of it (Godot spreads its sky's update over
// frames for the same reason, servers/rendering/renderer_rd/environment/sky.cpp:1296-1398) ...
constexpr std::size_t kLanesAFrame = 20'000;
// ... unless the light shown is further behind than this (a Client that joins late): then the whole at once.
constexpr std::int32_t kStepsBehind = 16;

// A light picture's lanes (four a texel, every level and face), a share of its colour taken out (each texel moved towards
// its own luminance, Rec. 709), then times gain.
std::vector<float> LanesOf(const IM::ImageData& image, const float share, const float gain) {
    const std::span<const std::uint8_t> bytes = image.Bytes();
    std::vector<float> lanes(bytes.size() / sizeof(std::uint16_t));
    for (std::size_t at = 0; at < lanes.size(); ++at) {
        std::uint16_t half = 0;
        std::memcpy(&half, &bytes[at * sizeof(half)], sizeof(half));
        lanes[at] = IM::FromHalf(half);
    }
    for (std::size_t at = 0; at + 4 <= lanes.size(); at += 4) {
        const float grey = 0.2126F * lanes[at] + 0.7152F * lanes[at + 1] + 0.0722F * lanes[at + 2];
        for (std::size_t lane = at; lane < at + 3; ++lane) lanes[lane] = (lanes[lane] + (grey - lanes[lane]) * share) * gain;
    }
    return lanes;
}

// A picture of these halves, in the shape of another.
std::shared_ptr<const IM::ImageData> PictureLike(const IM::ImageData& image, const std::span<const std::uint16_t> halves) {
    std::vector<std::uint8_t> bytes(halves.size_bytes());
    std::memcpy(bytes.data(), halves.data(), bytes.size());
    return std::make_shared<const IM::ImageData>(image.Width(), image.Height(), image.GetColorSpace(), image.Format(), image.LevelCount(),
                                                 std::move(bytes), image.Shape());
}

std::shared_ptr<const IM::ImageData> Desaturated(const IM::ImageData& image, const float share) {
    const std::vector<float> lanes = LanesOf(image, share, 1.0F);
    std::vector<std::uint16_t> halves(lanes.size());
    std::ranges::transform(lanes, halves.begin(), IM::ToHalf);
    return PictureLike(image, halves);
}

// Why a light picture cannot light (empty: it can, or it is still loading). A changing sky's are mixed texel by texel, so
// each has to be of the first look's size.
std::string Unusable(const WA::AssetView& view, const A::Handle<IM::ImageData>& handle, const A::Handle<IM::ImageData>& first) {
    if (const A::AssetLoadFailure* failure = view.Failure(handle)) return "did not load (" + Base::Describe(*failure) + ")";
    const IM::ImageData* image = view.Get(handle);
    if (image == nullptr) return {};
    if (image->Shape() != IM::ImageShape::Cube || image->Format() != IM::ImageFormat::Rgba16Float) return "is not a cube of light";
    const IM::ImageData* like = view.Get(first);
    if (like != nullptr && image->Bytes().size() != like->Bytes().size()) return "is not of the size of the first look's";
    return {};
}

// What a LitCamera carries: the sky's light, with no ambient light over it; or without it the ambient light alone.
struct CameraLight final {
    std::optional<R::EnvironmentMapLight> sky;
    R::AmbientLight ambient;
};

// A changing sky's light as the round goes on.
struct LightMix final {
    // Each look's lanes: its diffuse picture's (the first diffuseLanes), then its specular one's. Its own intensity is in
    // them, against the first look's, which the cameras keep: a half has no room for a light in cd/m^2.
    std::vector<std::vector<float>> looks;
    std::size_t diffuseLanes = 0;
    std::optional<std::int32_t> shown;
    // The step whose mix is being made, and the halves of it there are (empty: none is).
    std::int32_t making = 0;
    std::vector<std::uint16_t> halves;
};

// The arena's, once every picture is there or one did not load (told then).
struct KnownLight final {
    std::optional<CameraLight> light;
    LightMix mix;
    // The share of it the cameras have (present::LightScaleAt).
    float scale = 1.0F;
};

float IntensityOf(const present::SkyLook& look) { return look.light.intensity.value_or(R::kDefaultEnvironmentLuminance); }

// The light of a sky that does not change whole; a changing sky's without its pictures (FollowRound).
std::optional<CameraLight> LightOf(const SceneLight& light, const WA::AssetView& view) {
    const float intensity = IntensityOf(light.looks.front());
    bool loading = false;
    for (const LightPictures& look : light.pictures) {
        for (const auto picture : {&LightPictures::diffuse, &LightPictures::specular}) {
            const A::Handle<IM::ImageData>& handle = look.*picture;
            const std::string why = Unusable(view, handle, light.pictures.front().*picture);
            if (why.empty()) {
                loading = loading || view.Get(handle) == nullptr;
                continue;
            }
            // Without a light the arena would be black.
            Base::Log(Base::LogLevel::Warning, GYO_GAME_ID, "the light picture " + std::string(handle.Id().Text()) + " " + why + ": the light is even");
            return CameraLight{std::nullopt, R::AmbientLight{.brightness = intensity * kEvenLight}};
        }
    }
    if (loading) return std::nullopt;
    R::EnvironmentMapLight sky;
    if (light.looks.size() == 1) {
        sky.diffuseMap = Desaturated(*view.Get(light.pictures.front().diffuse), light.looks.front().light.diffuseDesaturation);
        sky.specularMap = light.pictures.front().specular;
    }
    sky.intensity = intensity;
    sky.rotation = light.rotation;
    // The sky's light comes from every side already: no ambient light over it.
    return CameraLight{std::move(sky), R::AmbientLight{.brightness = 0.0F}};
}

LightMix MixOf(const SceneLight& light, const WA::AssetView& view) {
    LightMix mix;
    for (std::size_t i = 0; i < light.looks.size(); ++i) {
        const float gain = IntensityOf(light.looks[i]) / IntensityOf(light.looks.front());
        std::vector<float> lanes = LanesOf(*view.Get(light.pictures[i].diffuse), light.looks[i].light.diffuseDesaturation, gain);
        mix.diffuseLanes = lanes.size();
        const std::vector<float> specular = LanesOf(*view.Get(light.pictures[i].specular), 0.0F, gain);
        lanes.insert(lanes.end(), specular.begin(), specular.end());
        mix.looks.push_back(std::move(lanes));
    }
    return mix;
}

// Goes on with the mix for this moment of the round; true when a new one is whole, and in sky.
bool FollowRound(LightMix& mix, const SceneLight& light, const float progress, const WA::AssetView& view, R::EnvironmentMapLight& sky) {
    const auto now = static_cast<std::int32_t>(progress * kLightSteps);
    const bool behind = !mix.shown || std::abs(now - *mix.shown) > kStepsBehind;
    if (behind) mix.halves.clear();
    if (mix.halves.empty()) {
        if (mix.shown == now) return false;
        mix.making = now;
    }
    const present::CoursePlace place = present::PlaceIn(light.looks, static_cast<float>(mix.making) / kLightSteps);
    const std::vector<float>& from = mix.looks[place.from];
    const std::vector<float>& to = mix.looks[place.to];
    const std::size_t end = behind ? from.size() : std::min(from.size(), mix.halves.size() + kLanesAFrame);
    mix.halves.reserve(from.size());
    for (std::size_t at = mix.halves.size(); at < end; ++at) mix.halves.push_back(IM::ToHalf(from[at] + (to[at] - from[at]) * place.share));
    if (end < from.size()) return false;
    const std::span<const std::uint16_t> whole = mix.halves;
    sky.diffuseMap = PictureLike(*view.Get(light.pictures.front().diffuse), whole.first(mix.diffuseLanes));
    sky.specularMap = PictureLike(*view.Get(light.pictures.front().specular), whole.subspan(mix.diffuseLanes));
    mix.shown = mix.making;
    mix.halves.clear();
    return true;
}

K::SystemResult LightCameras(K::Res<WA::AssetView> view, K::Res<SceneLight> light, K::Res<ClientSky> sky, K::Res<ClientView> sim,
                             K::Res<TimeUp> timeUp, K::Local<KnownLight> known,
                             K::Query<K::Read<LitCamera>> cameras, K::Query<K::Read<R::AmbientLight>> lit,
                             K::CommandsFor<K::Inserts<R::EnvironmentMapLight, R::AmbientLight>, K::Removes<>> commands) {
    if (light->looks.empty()) return {};
    const bool changes = light->looks.size() > 1;
    if (!known->light) {
        known->light = LightOf(*light, *view);
        if (!known->light) return {};
        if (changes && known->light->sky) known->mix = MixOf(*light, *view);
    }
    const float progress = MomentNow(*sim, *timeUp);
    const present::SkyMoment moment = present::MomentOf(light->looks, sky->afterLimit, progress);
    const float scale = present::LightScaleAt(moment.looks, moment.place);
    // After the limit the pictures are the last look's, and only how much of them there is changes: every frame does.
    const bool mixed = changes && known->light->sky && FollowRound(known->mix, *light, std::min(progress, 1.0F), *view, *known->light->sky);
    const bool changed = mixed || scale != known->scale;
    known->scale = scale;
    CameraLight now = *known->light;
    if (now.sky) now.sky->intensity *= scale;
    now.ambient.brightness *= scale;
    cameras.ForEach([&](const K::EntityId camera, const LitCamera&) {
        if (!changed && lit.Contains(camera)) return;
        if (now.sky) commands.Insert(camera, *now.sky);
        commands.Insert(camera, now.ambient);
    });
    return {};
}

// The mesh's own picture and how it is drawn.
R::StandardMaterial PicturedAs(const R::Mesh3d& mesh) {
    R::StandardMaterial material;
    material.baseColorTexture = mesh.image;
    material.blend = mesh.blend;
    material.depthTest = mesh.depthTest;
    material.depthWrite = mesh.depthWrite;
    material.cull = mesh.cull;
    material.filter = mesh.filter;
    return material;
}

R::MeshMaterial3d Made(const R::StandardMaterial& material) {
    return R::MeshMaterial3d{.material = std::make_shared<const R::Material3d>(R::StandardMaterialOf(material))};
}

R::StandardMaterial LitAs(const R::Mesh3d& mesh, const present::Surface& surface) {
    R::StandardMaterial material = PicturedAs(mesh);
    material.perceptualRoughness = surface.roughness;
    material.metallic = surface.metallic;
    return material;
}

R::MeshMaterial3d LitMaterial(const SceneLight& light, const R::Mesh3d& mesh, const present::Surface& surface) {
    return light.looks.empty() ? R::MeshMaterial3d{} : Made(LitAs(mesh, surface));
}

present::Surface SurfaceOfMesh(const SceneLight& light, const R::Mesh3d& mesh, const MD::ModelData& model) {
    const auto* handle = std::get_if<A::Handle<MD::ModelData>>(&mesh.model);
    const std::uint32_t material = mesh.mesh < model.meshes.size() ? model.meshes[mesh.mesh].material : MD::kNoMaterial;
    if (handle == nullptr || material >= model.materials.size()) return light.surfaces.other;
    return present::SurfaceOf(light.surfaces, handle->Id().Text(), model.materials[material].name);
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
    if (sky != nullptr) light.looks = sky->course;
    if (sky != nullptr && sky->light) light.looks.push_back(present::SkyLook{.at = 0.0F, .numbers = {}, .light = *sky->light});
    const WA::AssetRequests& requests = *world.Resource<WA::AssetRequests>();
    for (const present::SkyLook& look : light.looks) {
        light.pictures.push_back({requests.Load<IM::ImageData>(A::AssetId(look.light.diffuse)), requests.Load<IM::ImageData>(A::AssetId(look.light.specular))});
    }
    light.rotation = rotation;
    light.surfaces = surfaces;
    const bool lit = !light.looks.empty();
    world.SetResource(std::move(light));
    return lit;
}

R::MeshMaterial3d MaterialOf(const SceneLight& light, const R::Mesh3d& mesh) { return LitMaterial(light, mesh, light.surfaces.other); }

R::MeshMaterial3d MaterialOf(const SceneLight& light, const R::Mesh3d& mesh, const MD::ModelData& model) {
    return LitMaterial(light, mesh, SurfaceOfMesh(light, mesh, model));
}

R::MeshMaterial3d MaterialOf(const SceneLight& light, const R::Mesh3d& mesh, const MD::ModelData& model, const present::LookTint& tint) {
    if (tint.share == 0.0F && tint.shade == 1.0F) return MaterialOf(light, mesh, model);
    const std::array<float, 3> toward{Math::DecodeSrgb(tint.toward.x), Math::DecodeSrgb(tint.toward.y), Math::DecodeSrgb(tint.toward.z)};
    const bool lit = !light.looks.empty();
    R::StandardMaterial material = lit ? LitAs(mesh, SurfaceOfMesh(light, mesh, model)) : PicturedAs(mesh);
    // As dark as it makes a block, whose colours it multiplies as they are written.
    const float shade = Math::DecodeSrgb(tint.shade);
    const float middle = Math::DecodeSrgb(0.5F);
    for (std::size_t i = 0; i < toward.size(); ++i) {
        const float own = (1.0F - tint.share) * shade, given = toward[i] * tint.share * shade;
        material.baseColor[i] = lit ? own : own + given / middle;
        if (lit) material.emissive[i] = given;
    }
    if (!lit) {
        // As the mesh's own material, which no fog is mixed into.
        material.unlit = true;
        material.fogEnabled = false;
    }
    return Made(material);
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
