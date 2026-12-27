// The editor's window drawn by sdl_gpu's device on a picture instead of a window: what sdl_gpu's Plugin asserts of a
// frame, and that the map is seen on every frame whatever becomes of the view's size.
#include "EditorWindow.hpp"

#include "TownMap.hpp"

#include "AssertTestSupport.hpp"
#include "GPUDevice.hpp"
#include "RenderContracts.hpp"
#include "engine/camera/Camera.hpp"
#include "engine/orchestration/Orchestration.hpp"
#include "engine/orchestration/RegisteredUnits.hpp"
#include "engine/render/RenderMeshes.hpp"
#include "engine/render/RenderShaders.hpp"
#include "engine/render_world/RenderWorldModule.hpp"
#include "plugins/world_imgui/WorldImguiPlugin.hpp"

#include <imgui_internal.h>

#include <algorithm>
#include <array>
#include <memory>
#include <optional>
#include <string>
#include <utility>

using namespace editor;
using namespace editor_tests;

namespace {

namespace C = GYO::Engine::Camera;
namespace G = GYO::Plugins::SDLGPU;
namespace K = GYO::Kernel;
namespace O = GYO::Engine::Orchestration;
namespace R = GYO::Engine::Render;
namespace RW = GYO::Engine::RenderWorld;

using Color = std::array<std::uint8_t, 4>;

G::GPUDevice* device = nullptr;
R::TargetSize size{1440, 900};
G::CapturedImage seen;
bool pressesProblems = false;

K::SystemResult Press() {
    if (!std::exchange(pressesProblems, false)) return {};
    for (const ImGuiWindow* window : ImGui::GetCurrentContext()->Windows) {
        if (window->WasActive && std::string_view(window->Name).find("/bar_") != std::string_view::npos) {
            ImGui::ActivateItemByID(ImHashStr("###problems", 0, window->ID));
        }
    }
    return {};
}

// As GPUSubmit does, on a picture.
K::SystemResult Submit(K::Res<R::RenderCommands> commands, K::Res<R::RenderTextures> textures, K::Res<R::RenderMeshes> meshes,
                       K::Res<R::RenderShaders> shaders, K::ResMut<R::RenderFrameReceipt> receipt) {
    G::RequireRenderContracts(*commands, *textures);
    G::FrameTally tally;
    seen = Need(device->Capture(textures->Pending(), meshes->Pending(), *commands, *shaders, size, tally, receipt.Get()));
    CHECK_MESSAGE(tally.lastRefusal.empty(), tally.lastRefusal);
    CHECK(tally.skippedDraws == 0);
    CHECK(tally.unmappedPasses == 0);
    return {};
}

K::SystemOptions At(std::string name, const std::string_view stage) {
    K::SystemOptions options;
    options.name = std::move(name);
    K::Mount mount;
    mount.schedule = std::string(O::DefaultSchedules::frame);
    mount.stage = std::string(stage);
    if (stage == O::DefaultSchedules::update) mount.before = {level::gui::WindowSystem{}};
    options.mounts.push_back(std::move(mount));
    return options;
}

std::unique_ptr<O::Product> Build(const app::EditorPaths& paths) {
    O::ProductDescription description = app::DescribeEditor(paths, false);
    REQUIRE(description.worlds.size() == 2);
    GYO::Plugins::WorldImgui::WorldImguiOptions imgui;
    imgui.settingsDirectory.reset();
    imgui.settingsApplication.clear();
    description.worlds[0].options.Set(std::move(imgui));
    description.worlds[0].build = [build = description.worlds[0].build](O::WorldSetup& setup) {
        build(setup);
        setup.Registrar().AddSystem<&Press>(At("TestPress", O::DefaultSchedules::update));
    };
    description.worlds[1].build = [](O::WorldSetup& setup) {
        setup.Registrar().AddSystem<&Submit>(At("TestSubmit", RW::kSubmitStage));
    };
    return Need(O::Product::Build(std::move(description), O::MakeRegisteredUnits()));
}

// What the window shows at three places of the map's view.
std::array<Color, 3> InView(const ImVec2 middle) {
    std::array<Color, 3> colors{};
    for (std::size_t i = 0; i < colors.size(); ++i) {
        const auto x = static_cast<std::size_t>(middle.x + 150 * (static_cast<float>(i) - 1));
        const std::size_t at = (static_cast<std::size_t>(middle.y) * seen.size.width + x) * 4;
        std::copy_n(seen.pixels.begin() + static_cast<std::ptrdiff_t>(at), 4, colors[i].begin());
    }
    return colors;
}

} // namespace

TEST_CASE("the map is seen on every frame while the view changes its size, and the frames are what a GPU may draw") {
    const auto root = MakeTown("gpu-size");
    WriteFile(ContentFolder(root) / "maps/arenas.json", R"({"version": 1, "arenas": ["town.json", "again.json"]})");
    WriteFile(ContentFolder(root) / "maps/again.json",
              R"({"id": "again", "map": "sample.map.town", "scene": "scenes/town.json", "width": 16, "depth": 16})");
    const std::unique_ptr<G::GPUDevice> made = Need(G::GPUDevice::Create(nullptr, true));
    device = made.get();
    const auto product = Build({Utf8(root / "user"), ProjectFolder(root)});
    K::World& world = product->World("Document").GetWorld();
    app::EditorWindow& window = *world.ResourceMut<app::EditorState>()->window;
    std::optional<Color> nothing; // the view without the map
    const auto frame = [&] {
        world.ResourceMut<C::CameraTargetSizes>()->Set(
            C::kMainTarget, C::TargetSize{{static_cast<std::int32_t>(size.width), static_cast<std::int32_t>(size.height)}, 1.0F});
        const GYO::Test::ScopedAssertionHandler scope;
        try {
            const auto ran = product->RunFrame();
            REQUIRE_MESSAGE(ran.has_value(), (ran ? std::string() : GYO::Engine::Base::Describe(ran.error())));
        } catch (const GYO::Engine::Base::AssertionFailure& failure) {
            FAIL(std::string(failure.expression));
        }
    };
    const auto frames = [&](const int count, const std::string& what) {
        for (int i = 0; i < count; ++i) {
            frame();
            if (!world.ResourceMut<level::gui::Picture>()->eye) continue; // a frame that says that a map is read
            for (const Color& color : InView(window.Map()->MiddleOfView())) CHECK_MESSAGE(color != *nothing, what << ", frame " << i);
        }
    };

    frame();
    REQUIRE(window.Map() == nullptr);
    frame(); // the map's first, whose picture is seen from the next on
    REQUIRE(window.Map() != nullptr);
    const auto empty = InView(window.Map()->MiddleOfView());
    REQUIRE((empty[0] == empty[1] && empty[1] == empty[2]));
    nothing = empty[0];
    frames(4, "opened");
    const float whole = window.Map()->MiddleOfView().y;
    for (const bool shown : {true, false}) {
        pressesProblems = true;
        frames(5, shown ? "the problems shown" : "the problems hidden");
        CHECK((window.Map()->MiddleOfView().y < whole) == shown);
    }
    // An edge that is dragged: another size on every frame, larger and smaller.
    for (int step = 1; step <= 12; ++step) {
        const std::uint32_t more = static_cast<std::uint32_t>(step <= 6 ? step : 12 - step) * 30;
        size = {1440 + more, 900 - more};
        frames(1, "dragged");
    }
    frames(3, "let go");
    window.OpenMap("again");
    pressesProblems = true; // the view has another size when the map is there
    frames(6, "another map");
    CHECK(window.Map()->Document().Map().id == "again");
}
