// What a viewer sees of a portal on a GPU (docs/architecture/target/v2/portal-view.zh-Hant.md, Design Invariant PV-2; label
// gpu, ctest sdl_gpu.portal): a whole Product, the source World with portal_view and the render World, its frames drawn
// on a 32 by 32 picture and read back. The case's colours: red the other side, blue what is around the opening, green the
// plain board behind the surface, magenta what stands between the portal's camera and the opening it looks out of, yellow
// the ground, which goes on under the surface. And how bright, lit by a sky and not lit (portal-declaration section 6.3).
#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "GPUDevice.hpp"
#include "engine/camera/Camera.hpp"
#include "engine/camera/CameraModule.hpp"
#include "engine/camera_render/CameraRenderModule.hpp"
#include "engine/entity_ids/EntityIdsModule.hpp"
#include "engine/image/ImageData.hpp"
#include "engine/kernel/Kernel.hpp"
#include "engine/mesh_render/MeshRenderModule.hpp"
#include "engine/model/ModelData.hpp"
#include "engine/orchestration/Orchestration.hpp"
#include "engine/portal/Portal.hpp"
#include "engine/portal/PortalModule.hpp"
#include "engine/portal_view/PortalViewModule.hpp"
#include "engine/render/Drawables.hpp"
#include "engine/render/Lights.hpp"
#include "engine/render/RenderCommands.hpp"
#include "engine/render/RenderMeshes.hpp"
#include "engine/render/RenderShaders.hpp"
#include "engine/render/RenderTextures.hpp"
#include "engine/render/StandardMaterial.hpp"
#include "engine/render_world/RenderWorldModule.hpp"
#include "engine/transform/TransformModule.hpp"
#include "engine/world_asset/WorldAssetModule.hpp"
#include "engine/world_render/WorldRenderModule.hpp"

namespace GYO::Plugins::SDLGPU {

namespace {

namespace C = GYO::Engine::Camera;
namespace IM = GYO::Engine::Image;
namespace M = GYO::Engine::Math;
namespace O = GYO::Engine::Orchestration;
namespace P = GYO::Engine::Portal;
namespace PV = GYO::Engine::PortalView;
namespace R = GYO::Engine::Render;
namespace RW = GYO::Engine::RenderWorld;
namespace T = GYO::Engine::Transform;

constexpr std::uint32_t kPixels = 32;
constexpr R::Color8 kRed{200, 30, 20, 255};
constexpr R::Color8 kBlue{20, 40, 210, 255};
constexpr R::Color8 kGreen{30, 180, 40, 255};
constexpr R::Color8 kMagenta{210, 20, 200, 255};
constexpr R::Color8 kYellow{220, 200, 30, 255};
constexpr std::uint32_t kSurfaceLayer = 1U << 5U;

// The device the frames are drawn on, their size, and the last frame read back.
std::unique_ptr<GPUDevice> device;
R::TargetSize frameSize{kPixels, kPixels};
CapturedImage image;
FrameTally tally;

Kernel::SystemResult DrawFrame(Kernel::Res<R::RenderCommands> commands, Kernel::Res<R::RenderTextures> textures, Kernel::Res<R::RenderMeshes> meshes,
                               Kernel::Res<R::RenderShaders> shaders, Kernel::ResMut<R::RenderFrameReceipt> receipt) {
    tally = {};
    auto captured = device->Capture(textures->Pending(), meshes->Pending(), *commands, *shaders, frameSize, tally, receipt.Get());
    REQUIRE_MESSAGE(static_cast<bool>(captured), (captured ? std::string() : captured.error().message));
    image = std::move(*captured);
    return {};
}

template <class Unit>
void Add(O::RegisteredUnits& units, std::string name, std::vector<std::string> depends = {}) {
    O::RegisterRow row;
    row.name = name;
    row.kind = O::UnitKind::Module;
    row.libraryOnly = false;
    row.depends = std::move(depends);
    units.rows.push_back(std::move(row));
    units.modules.push_back({std::move(name), std::make_unique<Unit>()});
}

std::unique_ptr<O::Product> Make() {
    O::RegisteredUnits units;
    O::RegisterRow render;
    render.name = "render";
    render.kind = O::UnitKind::Module;
    render.libraryOnly = true;
    units.rows.push_back(std::move(render));
    Add<GYO::Engine::EntityIds::EntityIdsModule>(units, "entity_ids");
    Add<GYO::Engine::WorldAsset::WorldAssetModule>(units, "world_asset");
    Add<T::TransformModule>(units, "transform");
    Add<C::CameraModule>(units, "camera", {"transform"});
    Add<P::PortalModule>(units, "portal", {"transform"});
    Add<GYO::Engine::WorldRender::WorldRenderModule>(units, "world_render", {"render"});
    Add<PV::PortalViewModule>(units, "portal_view", {"portal", "camera", "transform", "render", "world_render"});
    Add<RW::RenderWorldModule>(units, "render_world", {"render"});
    Add<GYO::Engine::CameraRender::CameraRenderModule>(units, "camera_render", {"render", "render_world"});
    Add<GYO::Engine::MeshRender::MeshRenderModule>(units, "mesh_render", {"render", "render_world", "camera_render"});
    O::ProductDescription d;
    d.name = "doors";
    O::WorldDescription game;
    game.name = "Game";
    game.units = {"entity_ids", "world_asset", "transform", "camera", "portal", "world_render", "portal_view"};
    game.options.Set(GYO::Engine::EntityIds::EntityIdsOptions{1000, 1999});
    d.worlds.push_back(std::move(game));
    O::WorldDescription drawn;
    drawn.name = "Render";
    drawn.units = {"entity_ids", "render_world", "camera_render", "mesh_render"};
    drawn.extractFrom = "Game";
    drawn.build = [](O::WorldSetup& s) {
        Kernel::SystemOptions o;
        o.name = "TestDrawFrame";
        Kernel::Mount m;
        m.schedule = "Main";
        m.stage = std::string(RW::kSubmitStage);
        o.mounts.push_back(std::move(m));
        s.Registrar().AddSystem<&DrawFrame>(std::move(o));
    };
    d.worlds.push_back(std::move(drawn));
    auto built = O::Product::Build(std::move(d), std::move(units));
    REQUIRE_MESSAGE(static_cast<bool>(built), (built ? std::string() : built.error().detail));
    return std::move(*built);
}

T::Transform At(const M::Vec3 position, const float yaw = 0.0F) {
    T::Transform t;
    t.translation = position;
    t.rotation = M::MakeQuaternionFromAxisAngle({0.0F, 1.0F, 0.0F}, yaw);
    return t;
}

// A square of 1 by 1 around the origin, facing Z (its front too: counter-clockwise on the screen).
std::shared_ptr<const GYO::Engine::Model::ModelData> Board() {
    GYO::Engine::Model::ModelData model;
    model.nodes.emplace_back();
    GYO::Engine::Model::Mesh mesh;
    mesh.positions = {{-0.5F, -0.5F, 0.0F}, {0.5F, -0.5F, 0.0F}, {0.5F, 0.5F, 0.0F}, {-0.5F, 0.5F, 0.0F}};
    mesh.normals.assign(4, {0.0F, 0.0F, 1.0F});
    mesh.indices = {0, 2, 1, 0, 3, 2};
    model.meshes.push_back(std::move(mesh));
    return std::make_shared<const GYO::Engine::Model::ModelData>(std::move(model));
}

bool Is(const std::uint32_t x, const std::uint32_t y, const R::Color8 colour) {
    const std::size_t i = (static_cast<std::size_t>(y) * image.size.width + x) * 4;
    return image.pixels[i] == colour.r && image.pixels[i + 1] == colour.g && image.pixels[i + 2] == colour.b;
}
std::size_t Count(const R::Color8 colour) {
    std::size_t n = 0;
    for (std::uint32_t y = 0; y < kPixels; ++y) {
        for (std::uint32_t x = 0; x < kPixels; ++x) n += Is(x, y, colour) ? 1 : 0;
    }
    return n;
}

} // namespace

TEST_CASE("sdl_gpu portal: the other side through the opening, from afar and against it, and never what is behind the surface") {
    auto made = GPUDevice::Create(nullptr, true);  // SDL's validation on
    REQUIRE_MESSAGE(static_cast<bool>(made), (made ? std::string() : std::string(ToString(made.error().code)) + ": " + made.error().message));
    device = std::move(*made);
    auto product = Make();
    Kernel::World& world = product->World("Game").GetWorld();
    const auto place = [&](const Kernel::EntityId id, const T::Transform& at) {
        world.Insert(id, at);
        world.Insert(id, T::GlobalTransform{T::ToMatrix(at)});
    };
    const auto board = Board();
    const auto wall = [&](const Kernel::EntityId id, const R::Color8 colour, T::Transform at, const float width, const float height) {
        at.scale = {width, height, 1.0F};
        R::Mesh3d mesh;
        mesh.model = board;
        mesh.color = colour;
        world.Insert(id, mesh);
        place(id, at);
    };
    const auto look = [&](const M::Vec3 position, const float yaw) {
        place(1, At(position, yaw));
        const auto ran = product->RunFrame();
        REQUIRE_MESSAGE(static_cast<bool>(ran), (ran ? std::string() : ran.error().message + "\n" + ran.error().detail));
        CHECK_MESSAGE(tally.skippedDraws == 0, "[gv-drawn] " << tally.lastRefusal);
    };

    world.ResourceMut<C::CameraTargetSizes>()->Set(C::kMainTarget, C::TargetSize{{kPixels, kPixels}, 1.0F});
    world.Insert(1, C::Camera{});
    world.Insert(1, C::Camera3d{});
    world.Insert(1, C::CameraTarget{});
    C::PerspectiveProjection lens;
    lens.verticalFov = 1.2F;
    world.Insert(1, C::Projection{lens});
    world.Insert(1, C::ComputedCamera{});
    world.Insert(1, C::CameraView{});
    world.Insert(1, R::RenderLayers{1U | kSurfaceLayer});
    world.Insert(1, PV::PortalViewer{1U, kSurfaceLayer, 0.2F});
    // The openings: one at the origin facing +Z, its other 200 m away facing +X.
    world.Insert(2, P::Portal{3, 0.9F, 2.1F});
    place(2, At({0.0F, 0.0F, 0.0F}));
    world.Insert(3, P::Portal{2, 0.9F, 2.1F});
    place(3, At({200.0F, 0.0F, 0.0F}, M::Pi / 2.0F));
    // Around the near one: the board behind its surface, and the wall behind that.
    wall(10, kGreen, At({0.0F, 1.05F, -0.21F}), 0.9F, 2.1F);
    wall(11, kBlue, At({0.0F, 1.6F, -0.5F}), 40.0F, 40.0F);
    // The other side: a red wall 5 m into the room, all that is seen of it; and one between its opening and the camera.
    wall(12, kRed, At({205.0F, 1.6F, 0.0F}, M::Pi / 2.0F), 60.0F, 60.0F);
    wall(13, kMagenta, At({199.0F, 1.6F, 0.0F}, M::Pi / 2.0F), 60.0F, 60.0F);

    // From 3 m the opening's middle is the picture's; its cameras are there from the second frame.
    look({0.0F, 1.05F, 3.0F}, M::Pi);
    look({0.0F, 1.05F, 3.0F}, M::Pi);
    CHECK_MESSAGE(Is(16, 16, kRed), "[gv-other-side] the other side's wall in the opening");
    CHECK_MESSAGE((Is(1, 16, kBlue) && Is(30, 16, kBlue)), "[gv-around] this side's wall around it");
    CHECK_MESSAGE(Count(kMagenta) == 0, "[gv-between] nothing of what stands before the far opening");
    CHECK_MESSAGE(Count(kGreen) == 0, "[gv-board] nor of the board behind the surface");
    // 0.9 by 2.1 at 3 m on 32 pixels of 1.2 radians: 7 by 16.4.
    const std::size_t seen = Count(kRed);
    CHECK_MESSAGE((seen >= 90 && seen <= 140), "[gv-opening-size] as large as the opening: " << seen);

    // Against it, straight on and turned aside: the near plane reaches past the opening, and still only the other side.
    for (const float distance : {0.25F, 0.05F, 0.03F, 0.01F, 0.0F}) {
        for (const float aside : {0.0F, 0.4F, -0.4F}) {
            CAPTURE(distance);
            CAPTURE(aside);
            look({0.0F, 1.05F, distance}, M::Pi + aside);
            CHECK_MESSAGE((Count(kGreen) == 0 && Count(kMagenta) == 0), "[gv-close] nothing from behind the surface");
            if (distance < 0.1F) CHECK_MESSAGE(Count(kRed) == static_cast<std::size_t>(kPixels) * kPixels, "[gv-close-all] the other side all over");
        }
    }

    // At the opening's edges, where the surface's sides come nearer: the jamb is 0.45 from the middle, the eye 1 cm from it.
    for (const float distance : {0.15F, 0.05F, 0.01F, 0.0F}) {
        for (const float side : {-0.44F, 0.44F}) {
            for (const float aside : {0.0F, 0.5F, -0.5F}) {
                CAPTURE(distance);
                CAPTURE(side);
                CAPTURE(aside);
                look({side, 1.05F, distance}, M::Pi + aside);
                CHECK_MESSAGE((Count(kGreen) == 0 && Count(kMagenta) == 0), "[gv-edge] nothing from behind the surface");
            }
        }
    }

    // Looking down at the opening's foot: the ground goes on behind the opening, in the plane of its lower edge. Its middle
    // is farther than the surface's origin, so it is drawn after the surface: of two depths alike the later one is seen.
    {
        T::Transform ground = At({0.0F, 0.0F, -1.0F});
        ground.rotation = M::MakeQuaternionFromAxisAngle({1.0F, 0.0F, 0.0F}, -M::Pi / 2.0F);
        wall(14, kYellow, ground, 8.0F, 6.4F);
        for (const float distance : {1.0F, 2.0F}) {
            CAPTURE(distance);
            T::Transform eye = At({0.0F, 1.6F, distance}, M::Pi);
            eye.rotation = M::Multiply(eye.rotation, M::MakeQuaternionFromAxisAngle({1.0F, 0.0F, 0.0F}, 0.8F));
            place(1, eye);
            REQUIRE(static_cast<bool>(product->RunFrame()));
            REQUIRE(static_cast<bool>(product->RunFrame()));
            const auto& m = world.Get<C::CameraView>(1)->clipFromWorld.values;
            // Points of the ground behind the opening's middle and its sides.
            for (const float x : {-0.35F, -0.2F, 0.0F, 0.2F, 0.35F}) {
                for (const float z : {-0.18F, -0.12F}) {
                    const float w = m[3] * x + m[11] * z + m[15];
                    const float px = ((m[0] * x + m[8] * z + m[12]) / w * 0.5F + 0.5F) * static_cast<float>(kPixels);
                    const float py = (0.5F - (m[1] * x + m[9] * z + m[13]) / w * 0.5F) * static_cast<float>(kPixels);
                    REQUIRE((px >= 0.0F && py >= 0.0F && px < static_cast<float>(kPixels) && py < static_cast<float>(kPixels)));
                    CAPTURE(x);
                    CAPTURE(z);
                    CHECK_MESSAGE(Is(static_cast<std::uint32_t>(px), static_cast<std::uint32_t>(py), kRed), "[gv-foot] the other side, not the ground");
                }
            }
            CHECK_MESSAGE(Count(kYellow) > 0, "[gv-foot-ground] the ground before the opening is drawn");
        }
        world.Despawn(14);
    }

    // From behind, the board's back hides the surface's place and no picture is seen.
    look({0.0F, 1.05F, -0.4F}, 0.0F);
    CHECK_MESSAGE((Count(kRed) == 0 && Count(kGreen) > 0), "[gv-behind] from behind it the other side is not seen");
    product.reset();
    device.reset();
}

namespace {

// A cube of light, another from each side.
std::shared_ptr<const IM::ImageData> SkyLight() {
    constexpr std::array<std::array<float, 3>, 6> kFaces{{{0.5F, 0.4F, 0.3F}, {0.3F, 0.4F, 0.5F}, {1.0F, 1.0F, 1.0F}, {0.1F, 0.1F, 0.1F}, {0.6F, 0.55F, 0.5F}, {0.2F, 0.25F, 0.3F}}};
    constexpr std::uint32_t kSide = 4;
    std::vector<std::uint8_t> bytes;
    for (const std::array<float, 3>& face : kFaces) {
        for (std::uint32_t texel = 0; texel < kSide * kSide; ++texel) {
            for (const float lane : {face[0], face[1], face[2], 1.0F}) {
                const std::uint16_t half = IM::ToHalf(lane);
                bytes.push_back(static_cast<std::uint8_t>(half & 0xFFU));
                bytes.push_back(static_cast<std::uint8_t>(half >> 8U));
            }
        }
    }
    return std::make_shared<const IM::ImageData>(kSide, kSide, IM::ColorSpace::Linear, IM::ImageFormat::Rgba16Float, 1U, std::move(bytes), IM::ImageShape::Cube);
}

// How far apart two pixels are, in the channel they differ most in.
int Apart(const CapturedImage& a, const CapturedImage& b, const std::uint32_t x, const std::uint32_t y, const std::uint32_t otherX) {
    const std::size_t i = (static_cast<std::size_t>(y) * a.size.width + x) * 4, j = (static_cast<std::size_t>(y) * b.size.width + otherX) * 4;
    int most = 0;
    for (std::size_t lane = 0; lane < 3; ++lane) most = std::max(most, std::abs(static_cast<int>(a.pixels[i + lane]) - static_cast<int>(b.pixels[j + lane])));
    return most;
}

} // namespace

// The two openings lead to each other without a turn, the same grey wall and ground on both sides, so what is seen through
// the opening is what is seen standing on the other side, and its wall goes on beside the opening.
TEST_CASE("sdl_gpu portal: the other side is as bright through the opening as from within it, and as this side's same wall") {
    // Under a sky's light the exposure is each camera's own; without one the viewer's tonemapping pass applies it, once, to
    // what it shows in the opening too.
    bool sky = true;
    SUBCASE("lit by a sky") {}
    SUBCASE("not lit") { sky = false; }
    auto made = GPUDevice::Create(nullptr, true);  // SDL's validation on
    REQUIRE_MESSAGE(static_cast<bool>(made), (made ? std::string() : std::string(ToString(made.error().code)) + ": " + made.error().message));
    device = std::move(*made);
    frameSize = {640, 360};
    auto product = Make();
    Kernel::World& world = product->World("Game").GetWorld();
    const auto place = [&](const Kernel::EntityId id, const T::Transform& at) {
        world.Insert(id, at);
        world.Insert(id, T::GlobalTransform{T::ToMatrix(at)});
    };
    const auto board = Board();
    const auto put = [&](const Kernel::EntityId id, const R::Color8 colour, T::Transform at, const float width, const float height) {
        at.scale = {width, height, 1.0F};
        R::Mesh3d mesh;
        mesh.model = board;
        mesh.color = colour;
        if (sky) {
            R::StandardMaterial material;
            material.cull = R::CullMode::None;
            material.perceptualRoughness = 0.9F;
            world.Insert(id, R::MeshMaterial3d{.material = std::make_shared<const R::Material3d>(R::StandardMaterialOf(material))});
        }
        world.Insert(id, mesh);
        place(id, at);
    };
    const auto light = SkyLight();
    // What the author gives a camera: its viewer's own, and an opening's.
    const auto dress = [&](const Kernel::EntityId camera, const float exposure, const bool viewer) {
        R::ColorGrading grading;
        grading.global.exposure = exposure;
        if (sky) {
            world.Insert(camera, R::EnvironmentMapLight{.diffuseMap = light, .specularMap = light});
            world.Insert(camera, R::AmbientLight{.brightness = 0.0F});
            world.Insert(camera, R::DepthPrepass{});
            world.Insert(camera, grading);
        } else if (exposure != 0.0F) {
            world.Insert(camera, R::Tonemapping{R::Tonemapping::Method::Linear});
            if (!viewer) return;
            world.Insert(camera, R::Hdr{});
            world.Insert(camera, grading);
        }
    };
    const auto look = [&](const M::Vec3 position) {
        place(1, At(position, M::Pi));
        for (int frame = 0; frame < 2; ++frame) {
            const auto ran = product->RunFrame();
            REQUIRE_MESSAGE(static_cast<bool>(ran), (ran ? std::string() : ran.error().message + "\n" + ran.error().detail));
        }
        CHECK_MESSAGE(tally.skippedDraws == 0, "[gv-drawn] " << tally.lastRefusal);
        return image;
    };

    world.ResourceMut<C::CameraTargetSizes>()->Set(C::kMainTarget, C::TargetSize{{static_cast<std::int32_t>(frameSize.width), static_cast<std::int32_t>(frameSize.height)}, 1.0F});
    world.Insert(1, C::Camera{});
    world.Insert(1, C::Camera3d{});
    world.Insert(1, C::CameraTarget{});
    C::PerspectiveProjection lens;
    lens.verticalFov = 1.2F;
    world.Insert(1, C::Projection{lens});
    world.Insert(1, C::ComputedCamera{});
    world.Insert(1, C::CameraView{});
    world.Insert(1, R::RenderLayers{1U | kSurfaceLayer});
    world.Insert(1, PV::PortalViewer{1U, kSurfaceLayer, 0.2F});
    dress(1, 0.0F, true);
    constexpr M::Vec3 kEye{0.0F, 1.6F, 3.0F};
    constexpr float kFar = 200.0F;
    world.Insert(2, P::Portal{3, 0.9F, 2.1F});
    place(2, At({0.0F, 0.0F, 0.0F}));
    world.Insert(3, P::Portal{2, 0.9F, 2.1F});
    place(3, At({kFar, 0.0F, 0.0F}, M::Pi));
    // The same on both sides: a wall and a ground.
    constexpr R::Color8 kWall{170, 170, 165, 255}, kGround{110, 100, 90, 255};
    Kernel::EntityId next = 10;
    for (const float x : {0.0F, kFar}) {
        put(next++, kWall, At({x, 1.6F, -5.0F}), 30.0F, 12.0F);
        T::Transform ground = At({x, 0.0F, 0.0F});
        ground.rotation = M::MakeQuaternionFromAxisAngle({1.0F, 0.0F, 0.0F}, -M::Pi / 2.0F);
        put(next++, kGround, ground, 30.0F, 10.0F);
    }
    // Only here: the frame around the opening and the board behind it. Only there: a red board.
    put(next++, kBlue, At({-0.625F, 1.35F, 0.0F}), 0.35F, 2.7F);
    put(next++, kBlue, At({0.625F, 1.35F, 0.0F}), 0.35F, 2.7F);
    put(next++, kBlue, At({0.0F, 2.4F, 0.0F}), 0.9F, 0.6F);
    put(next++, kGreen, At({0.0F, 1.05F, -0.25F}), 0.9F, 2.1F);
    put(next++, kRed, At({kFar + 0.4F, 0.4F, -3.0F}), 0.8F, 0.8F);

    // The opening's rectangle on the screen, two pixels in from its edges.
    static_cast<void>(look(kEye));
    const auto& m = world.Get<C::CameraView>(1)->clipFromWorld.values;
    const auto onScreen = [&](const float x, const float y) {
        const float w = m[3] * x + m[7] * y + m[15];
        return std::pair{((m[0] * x + m[4] * y + m[12]) / w * 0.5F + 0.5F) * static_cast<float>(frameSize.width),
                         (0.5F - (m[1] * x + m[5] * y + m[13]) / w * 0.5F) * static_cast<float>(frameSize.height)};
    };
    const auto [x0, y1] = onScreen(-0.45F, 0.0F);
    const auto [x1, y0] = onScreen(0.45F, 2.1F);
    const auto left = static_cast<std::uint32_t>(std::min(x0, x1)) + 3, right = static_cast<std::uint32_t>(std::max(x0, x1)) - 2;
    const auto top = static_cast<std::uint32_t>(y0) + 3, bottom = std::min(static_cast<std::uint32_t>(y1) - 2, frameSize.height);
    REQUIRE((right > left + 40 && bottom > top + 80));
    // On the wall at the height of the eye: in the opening's left third (the red board is lower), and beside the frame.
    const std::uint32_t row = frameSize.height / 2, in = left + (right - left) / 3, beside = static_cast<std::uint32_t>(onScreen(-1.3F, 1.6F).first);

    // Without the light on the portal's camera the two are not alike: what the cases below would see.
    const CapturedImage undressed = look(kEye);
    if (sky) CHECK_MESSAGE(Apart(undressed, undressed, in, row, beside) > 40, "[gv-lit-premise] a camera without the light: " << Apart(undressed, undressed, in, row, beside));

    std::vector<CapturedImage> pictures;
    for (const float exposure : {0.0F, 0.585F, -1.0F}) {
        CAPTURE(exposure);
        dress(1, exposure, true);
        for (const Kernel::EntityId camera : world.Keys<PV::PortalCamera>()) dress(camera, exposure, false);
        const CapturedImage through = look(kEye);
        CHECK_MESSAGE(Apart(through, through, in, row, beside) <= 3, "[gv-lit-beside] the wall in the opening and beside it: " << Apart(through, through, in, row, beside));
        const CapturedImage within = look({kFar + kEye.x, kEye.y, kEye.z});
        int most = 0;
        for (std::uint32_t y = top; y < bottom; ++y) {
            for (std::uint32_t x = left; x < right; ++x) most = std::max(most, Apart(through, within, x, y, x));
        }
        // Two: drawn at the same places but through another projection, whose near plane is the opening.
        CHECK_MESSAGE(most <= 2, "[gv-lit-same] through the opening and from within, the most a pixel differs: " << most);
        pictures.push_back(through);
    }
    for (const std::size_t other : {1U, 2U}) CHECK_MESSAGE(Apart(pictures[0], pictures[other], in, row, in) > 10, "[gv-lit-exposure] the premise: the exposure changes the picture");
    product.reset();
    device.reset();
    frameSize = {kPixels, kPixels};
}

} // namespace GYO::Plugins::SDLGPU
