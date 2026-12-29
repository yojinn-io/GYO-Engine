// A camera's sky and environment light as data (C declaration section 4; Design Invariants RD-30, RD-2, RD-4): the
// components' defaults, a cube texture's bytes, the cube textures RenderImages makes and refuses, the pass's sky
// (PassSkybox) and the view's environment (ViewEnvironment, GpuView). No World, no backend. Tags "[env-...]" are the
// mutants' expectations.
#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <memory>
#include <numbers>
#include <optional>
#include <utility>
#include <variant>
#include <vector>

#include "engine/camera/Camera.hpp"
#include "engine/image/ImageData.hpp"
#include "engine/math/linear/Matrix4.hpp"
#include "engine/math/linear/Quaternion.hpp"
#include "engine/render/Drawables.hpp"
#include "engine/render/Environment.hpp"
#include "engine/render/Lights.hpp"
#include "engine/render/Pipeline2d.hpp"
#include "engine/render/Pipeline3d.hpp"
#include "engine/render/RenderCommands.hpp"
#include "engine/render/RenderTextures.hpp"
#include "engine/render/ShaderAbi.hpp"
#include "engine/transform/Transform.hpp"

namespace C = GYO::Engine::Camera;
namespace I = GYO::Engine::Image;
namespace M = GYO::Engine::Math;
namespace R = GYO::Engine::Render;
namespace T = GYO::Engine::Transform;
namespace Abi = GYO::Engine::Render::ShaderAbi;

namespace {

bool Near(const float a, const float b, const float tolerance = 1e-4F) { return std::fabs(a - b) <= tolerance; }

// A 3D camera at (1, 0, -2) looking along +Z, perspective.
R::ExtractedCamera Camera3d() {
    const C::TargetSize size{{40, 24}, 1.0F};
    R::ExtractedCamera camera;
    camera.entity = 9;
    camera.computed = C::Compute(C::Camera{}, C::Projection{C::PerspectiveProjection{}}, &size);
    T::GlobalTransform at;
    at.matrix = M::ComposeTRS({1.0F, 0.0F, -2.0F}, M::Quaternion{}, {1.0F, 1.0F, 1.0F});
    camera.view = C::ViewOf(camera.computed, at);
    camera.is3d = true;
    return camera;
}

// A cube of size x size faces and levels levels of Rgba16Float (zeros), or a plane of Rgba8 sRGB bytes.
I::ImageData HalfFloatCube(const std::uint32_t size, const std::uint32_t levels) {
    std::size_t bytes = 0;
    for (std::uint32_t level = 0; level < levels; ++level) {
        const std::uint32_t extent = std::max(1U, size >> level);
        bytes += std::size_t{6} * extent * extent * 8;
    }
    return I::ImageData(size, size, I::ColorSpace::Linear, I::ImageFormat::Rgba16Float, levels, std::vector<std::uint8_t>(bytes),
                        I::ImageShape::Cube);
}
I::ImageData Plane(const std::uint32_t width, const std::uint32_t height) {
    return I::ImageData(width, height, I::ColorSpace::Srgb, std::vector<std::uint8_t>(std::size_t{width} * height * 4));
}

// The last TextureCreate textures was asked for, and how many it was asked for.
const R::TextureCreate* MadeTexture(const R::RenderTextures& textures) {
    const R::TextureCreate* made = nullptr;
    for (const R::TextureOp& op : textures.Pending()) {
        if (const auto* create = std::get_if<R::TextureCreate>(&op)) made = create;
    }
    return made;
}
std::size_t Creates(const R::RenderTextures& textures) {
    std::size_t count = 0;
    for (const R::TextureOp& op : textures.Pending()) count += std::holds_alternative<R::TextureCreate>(op) ? 1 : 0;
    return count;
}

R::ImageKey CubeKey(const I::ImageData& held) {
    R::ImageKey key;
    key.held = &held;
    key.format = R::TextureFormat::Rgba8UnormSrgb;
    key.shape = R::TextureShape::Cube;
    return key;
}

} // namespace

TEST_CASE("render: Skybox's and EnvironmentMapLight's defaults: brightness and intensity 1000, no rotation, no picture") {
    const R::Skybox sky;
    const R::EnvironmentMapLight light;
    CHECK_MESSAGE((sky.brightness == 1000.0F && light.intensity == 1000.0F), "[env-defaults] 1000, Bevy's examples' value (C declaration 4.3 point 1)");
    CHECK_MESSAGE((sky.rotation.w == 1.0F && light.rotation.w == 1.0F && std::holds_alternative<std::monostate>(sky.image) &&
                   std::holds_alternative<std::monostate>(light.diffuseMap) && std::holds_alternative<std::monostate>(light.specularMap)),
                  "[env-defaults-rotation] the identity; no picture");
}

TEST_CASE("render: a cube texture holds six faces of each level; a half float texel is 8 bytes") {
    R::TextureDesc desc;
    desc.width = 4;
    desc.height = 4;
    desc.levels = 3;
    desc.format = R::TextureFormat::Rgba16Float;
    desc.shape = R::TextureShape::Cube;
    CHECK_MESSAGE(R::TextureBytes(desc) == std::size_t{6} * (16 + 4 + 1) * 8, "[env-cube-bytes] faces x levels' texels x 8");
    desc.shape = R::TextureShape::Plane;
    CHECK_MESSAGE(R::TextureBytes(desc) == std::size_t{16 + 4 + 1} * 8, "[env-plane-bytes] one face");
    CHECK_MESSAGE(R::SampledAsLinear(R::TextureFormat::Rgba16Float), "[env-float-linear] half floats are linear light");
}

TEST_CASE("render: RenderImages makes a cube of a cube image and of six faces stacked; refuses a plane as a cube and a cube as a plane") {
    R::RenderTextures textures;
    R::RenderImages images;
    M::Vec2 size;
    const I::ImageData cube = HalfFloatCube(4, 3);
    REQUIRE(images.Use(CubeKey(cube), &cube, nullptr, textures, size).has_value());
    const R::TextureCreate* made = MadeTexture(textures);
    REQUIRE(made != nullptr);
    CHECK_MESSAGE((made->desc.shape == R::TextureShape::Cube && made->desc.width == 4 && made->desc.height == 4 && made->desc.levels == 3 &&
                   made->desc.format == R::TextureFormat::Rgba16Float && made->pixels.size() == R::TextureBytes(made->desc)),
                  "[env-cube-texture] the image's faces and levels, half floats as they are");

    const I::ImageData stacked = Plane(4, 24);
    REQUIRE(images.Use(CubeKey(stacked), &stacked, nullptr, textures, size).has_value());
    made = MadeTexture(textures);
    REQUIRE(made != nullptr);
    CHECK_MESSAGE((made->desc.shape == R::TextureShape::Cube && made->desc.width == 4 && made->desc.height == 4 && made->desc.levels == 1 &&
                   made->desc.format == R::TextureFormat::Rgba8UnormSrgb &&
                   std::equal(made->pixels.begin(), made->pixels.end(), stacked.Pixels().begin(), stacked.Pixels().end())),
                  "[env-stacked-cube] six faces of its width, top to bottom, the same bytes");

    const I::ImageData plane = Plane(4, 4);
    CHECK_MESSAGE((!images.Use(CubeKey(plane), &plane, nullptr, textures, size).has_value() && images.Refused() == 1 && Creates(textures) == 2),
                  "[env-plane-refused] a picture that is no cube is not drawn, counted");
    R::ImageKey asPlane = CubeKey(cube);
    asPlane.shape = R::TextureShape::Plane;
    CHECK_MESSAGE((!images.Use(asPlane, &cube, nullptr, textures, size).has_value() && images.Refused() == 2),
                  "[env-cube-as-plane-refused] a cube is no plane picture");
}

TEST_CASE("pipeline3d: a camera's sky: its brightness times the exposure, its rotation as extracted, the projection undone; none without one") {
    R::ExtractedCamera camera = Camera3d();
    camera.exposure = 0.25F;
    const std::optional<R::Pass3D> none = R::Queue3d(camera, {}, {}, {});
    REQUIRE(none.has_value());
    CHECK_MESSAGE(!none->skybox.has_value(), "[env-sky-none] no Skybox, no sky");

    const M::Quaternion cubeFromWorld = M::MakeQuaternionFromAxisAngle({0.0F, 1.0F, 0.0F}, std::numbers::pi_v<float> / 2.0F);
    camera.skybox = R::CameraSkybox{R::TextureId{7}, 1000.0F, cubeFromWorld};
    const std::optional<R::Pass3D> pass = R::Queue3d(camera, {}, {}, {});
    REQUIRE((pass.has_value() && pass->skybox.has_value()));
    const R::PassSkybox& sky = *pass->skybox;
    CHECK_MESSAGE((sky.cube == R::TextureId{7} && Near(sky.brightness, 250.0F)), "[env-sky-exposure] brightness x exposure (skybox/mod.rs:79)");
    CHECK_MESSAGE((sky.cubeFromWorld.x == cubeFromWorld.x && sky.cubeFromWorld.y == cubeFromWorld.y && sky.cubeFromWorld.z == cubeFromWorld.z &&
                   sky.cubeFromWorld.w == cubeFromWorld.w),
                  "[env-sky-cube-from-world] the cube's rotation as extracted");
    // viewFromClip takes clip space back to view space: the clip point of a view point comes back.
    const M::Matrix4 identity = M::Multiply(sky.viewFromClip, camera.computed.clipFromView);
    bool inverts = true;
    for (std::size_t i = 0; i < 16; ++i) inverts = inverts && Near(identity.values[i], (i % 5 == 0) ? 1.0F : 0.0F, 1e-3F);
    CHECK_MESSAGE((inverts && Near(pass->worldFromView.values[12], 1.0F) && Near(pass->worldFromView.values[14], -2.0F)),
                  "[env-sky-matrices] clip to view space; the pass's view to world");

    // A nearClipPlane tilts the near plane the sky's directions are taken on: the sky keeps the one without it.
    const C::TargetSize size{{40, 24}, 1.0F};  // Camera3d's
    C::PerspectiveProjection cut;
    cut.nearClipPlane = GYO::Engine::Math::Plane{{0.6F, 0.0F, 0.8F}, 5.0F};
    camera.computed = C::Compute(C::Camera{}, C::Projection{cut}, &size);
    const std::optional<R::Pass3D> tilted = R::Queue3d(camera, {}, {}, {});
    REQUIRE((tilted.has_value() && tilted->skybox.has_value()));
    CHECK_MESSAGE(tilted->skybox->viewFromClip.values == sky.viewFromClip.values, "[env-sky-near-plane] the same directions with a nearClipPlane");
}

TEST_CASE("pipeline3d: a queued draw whose material samples a target this camera has no picture of is left out") {
    R::ExtractedCamera camera = Camera3d();
    R::Queued3dDraw draw;
    draw.mesh = R::MeshId{1};
    draw.indexCount = 3;
    draw.instances = {R::Instance3D{}};
    draw.material.textures = {R::TextureId{4}, R::TextureId{8}};
    const std::vector<R::Queued3dDraw> draws{draw};
    REQUIRE(R::Queue3d(camera, {}, {}, draws)->draws.size() == 1);
    camera.undrawnTargets = {R::TextureId{8}};
    CHECK_MESSAGE(R::Queue3d(camera, {}, {}, draws)->draws.empty(), "[ct-queued-undrawn] an effect's draw, by any of its textures");
}

TEST_CASE("pipeline3d: the sky after the opaque depth-tested draws, before the blended and the not depth-tested") {
    R::ExtractedCamera camera = Camera3d();
    camera.skybox = R::CameraSkybox{R::TextureId{7}, 1000.0F, M::Quaternion{}};
    const auto queued = [](const std::uint64_t entity, const float z, const R::BlendMode blend, const bool depthTest) {
        R::Queued3dDraw draw;
        draw.entity = entity;
        draw.origin = {0.0F, 0.0F, z};
        draw.blend = blend;
        draw.depthTest = depthTest;
        draw.vertices.resize(3);
        draw.indices = {0, 1, 2};
        draw.instances.push_back(R::Instance3D{});
        return draw;
    };
    const auto drawsBefore = [&](const std::vector<R::Queued3dDraw>& draws) {
        const std::optional<R::Pass3D> pass = R::Queue3d(camera, {}, {}, draws);
        REQUIRE((pass.has_value() && pass->skybox.has_value()));
        return std::pair{pass->skybox->drawsBefore, pass->draws.size()};
    };
    CHECK_MESSAGE((drawsBefore({}) == std::pair<std::size_t, std::size_t>{0, 0}), "[env-sky-no-draws] no draws: before nothing");
    const std::vector<R::Queued3dDraw> mixed{queued(1, 3.0F, R::BlendMode::Alpha, true), queued(2, 4.0F, R::BlendMode::Opaque, true),
                                             queued(3, 2.0F, R::BlendMode::Opaque, false), queued(4, 5.0F, R::BlendMode::Opaque, true)};
    CHECK_MESSAGE((drawsBefore(mixed) == std::pair<std::size_t, std::size_t>{2, 4}),
                  "[env-sky-after-opaque] after the two opaque depth-tested, before the blended and the one not depth-tested");
    const std::vector<R::Queued3dDraw> opaque{queued(1, 3.0F, R::BlendMode::Opaque, true), queued(2, 4.0F, R::BlendMode::Opaque, true)};
    CHECK_MESSAGE((drawsBefore(opaque) == std::pair<std::size_t, std::size_t>{2, 2}), "[env-sky-all-opaque] all opaque: after all of them");
}

TEST_CASE("environment: a Skybox as extracted: its cube, its brightness, the inverse of its rotation") {
    R::RenderImages images;
    R::RenderTextures textures;
    R::Skybox skybox;
    skybox.image = std::make_shared<const I::ImageData>(HalfFloatCube(4, 1));
    skybox.brightness = 300.0F;
    skybox.rotation = M::MakeQuaternionFromAxisAngle({0.0F, 1.0F, 0.0F}, std::numbers::pi_v<float> / 2.0F);
    const std::optional<R::CameraSkybox> sky = R::SkyboxOf(skybox, nullptr, images, textures);
    REQUIRE(sky.has_value());
    const M::Quaternion inverse = M::Inverse(skybox.rotation);
    CHECK_MESSAGE((sky->brightness == 300.0F && textures.Find(sky->cube) != nullptr), "[env-sky-extracted] its cube's texture, its brightness");
    CHECK_MESSAGE((Near(sky->cubeFromWorld.x, inverse.x) && Near(sky->cubeFromWorld.y, inverse.y) && Near(sky->cubeFromWorld.z, inverse.z) &&
                   Near(sky->cubeFromWorld.w, inverse.w)),
                  "[env-sky-rotation] the inverse of the sky's rotation (skybox/mod.rs:80)");
}

TEST_CASE("pipeline3d: the view's environment: the lit materials' lanes; the cube textures' slots; none, no environment light") {
    R::ExtractedCamera camera = Camera3d();
    const std::optional<R::Pass3D> none = R::Queue3d(camera, {}, {}, {});
    REQUIRE(none.has_value());
    const Abi::GpuView without = Abi::ToGpu(none->lighting);
    CHECK_MESSAGE((!none->lighting.environment.has_value() && without.environment[0] == 0.0F && without.environment[2] == 0.0F &&
                   without.environmentRotation[0][0] == 1.0F && without.environmentRotation[1][1] == 1.0F && without.environmentRotation[2][2] == 1.0F),
                  "[env-view-none] no environment: zero intensity, not present, the identity (the black fallback cubes bound)");

    const M::Quaternion turn = M::MakeQuaternionFromAxisAngle({0.0F, 1.0F, 0.0F}, std::numbers::pi_v<float> / 2.0F);
    camera.environment = R::ViewEnvironment{R::TextureId{3}, R::TextureId{4}, 9, 500.0F, turn};
    camera.exposure = 0.5F;
    const std::optional<R::Pass3D> pass = R::Queue3d(camera, {}, {}, {});
    REQUIRE((pass.has_value() && pass->lighting.environment.has_value()));
    CHECK_MESSAGE((pass->lighting.environment->diffuse == R::TextureId{3} && pass->lighting.environment->specular == R::TextureId{4}),
                  "[env-view-cubes] the diffuse cube for slot 2, the specular for slot 3");
    const Abi::GpuView g = Abi::ToGpu(pass->lighting);
    CHECK_MESSAGE((g.environment[0] == 500.0F && g.environment[1] == 8.0F && g.environment[2] == 1.0F),
                  "[env-view-lanes] the intensity as it is (the material multiplies the exposure in), the last specular level, present");
    // The rows turn a world direction into the cube's: +Z by a quarter turn about +Y is +X.
    const float x = g.environmentRotation[0][2];
    const float z = g.environmentRotation[2][2];
    CHECK_MESSAGE((Near(x, 1.0F) && Near(z, 0.0F)), "[env-view-rotation] the rotation's rows, applied to a world direction");
    CHECK_MESSAGE((Abi::kViewEnvironmentDiffuseTexture == 2 && Abi::kViewEnvironmentSpecularTexture == 3), "[env-view-slots] the view's textures 2 and 3");
}
