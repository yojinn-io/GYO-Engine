// The editor's window without a backend: the gui variant's Product with no sdl_* unit. A test System sends the
// window's close request as a backend would; the render World's commands are read at the submit stage.
#include <doctest/doctest.h>

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "AssertTestSupport.hpp"
#include "gui/EditorState.hpp"
#include "gui/Shortcuts.hpp"
#include "voxel_map_editor/Gui.hpp"
#include "engine/camera/Camera.hpp"
#include "engine/kernel/Kernel.hpp"
#include "engine/orchestration/Orchestration.hpp"
#include "engine/orchestration/RegisteredUnits.hpp"
#include "engine/render/RenderCommands.hpp"
#include "engine/render_world/RenderWorldModule.hpp"
#include "engine/window/Window.hpp"
#include "engine/window/WindowModule.hpp"
#include "plugins/imgui_render/ImguiRenderPlugin.hpp"
#include "plugins/imgui_tool_window/ToolProduct.hpp"
#include "plugins/world_imgui/WorldImguiPlugin.hpp"

namespace {

namespace C = GYO::Engine::Camera;
namespace G = voxel_map_editor::gui;
namespace K = GYO::Kernel;
namespace O = GYO::Engine::Orchestration;
namespace R = GYO::Engine::Render;
namespace RW = GYO::Engine::RenderWorld;
namespace W = GYO::Engine::Window;

int closesToSend = 0;
int uiPasses = 0;      // the last frame's 2D passes with Dear ImGui's atlas
int previewPasses = 0; // the last frame's 3D passes into a render target
std::size_t previewDraws = 0;

K::SystemResult SendClose(K::MessageWriter<W::WindowCloseRequested> close) {
    for (; closesToSend > 0; --closesToSend) close.Send(W::WindowCloseRequested{});
    return {};
}

K::SystemResult Record(K::Res<R::RenderCommands> commands, K::Res<GYO::Plugins::ImguiRender::ImguiTextures> mapped) {
    uiPasses = 0;
    previewPasses = 0;
    previewDraws = 0;
    const std::optional<R::TextureId> atlas = mapped->Find(1);
    for (const R::RenderPass& any : commands->passes) {
        if (const auto* pass = std::get_if<R::Pass3D>(&any); pass != nullptr && pass->target) {
            ++previewPasses;
            previewDraws += pass->draws.size();
        }
        const auto* pass = std::get_if<R::Pass2D>(&any);
        if (pass == nullptr || !atlas) continue;
        if (std::any_of(pass->draws.begin(), pass->draws.end(), [&](const R::Draw2D& d) { return d.texture == *atlas; })) {
            ++uiPasses;
        }
    }
    return {};
}

K::SystemOptions At(std::string name, const std::string_view stage, std::vector<K::OrderTarget> before = {}) {
    K::SystemOptions options;
    options.name = std::move(name);
    K::Mount mount;
    mount.schedule = std::string(O::DefaultSchedules::frame);
    mount.stage = std::string(stage);
    mount.before = std::move(before);
    options.mounts.push_back(std::move(mount));
    return options;
}

// A copy of the sample grid in a scratch folder of its own, and a map folder beside it.
voxel_map_editor::EditorPaths SampleIn(const std::string& name) {
    const std::filesystem::path work = std::filesystem::path(GYO_VOXEL_MAP_WORK) / name;
    std::filesystem::remove_all(work);
    std::filesystem::create_directories(work);
    const std::filesystem::path grid = work / "sample.voxel_grid.json";
    std::filesystem::copy_file(std::filesystem::path(GYO_VOXEL_MAP_FIXTURES) / "sample.voxel_grid.json", grid);
    return {grid.string(), (work / "map").string()};
}

std::unique_ptr<O::Product> Make(const voxel_map_editor::EditorPaths& paths) {
    closesToSend = 0;
    O::ProductDescription description = voxel_map_editor::DescribeEditor(paths, false);
    REQUIRE(description.worlds.size() == 2);
    O::WorldDescription& document = description.worlds[0];
    REQUIRE(document.name == GYO::Plugins::ImguiToolWindow::kDocumentWorld);
    // No imgui.ini from a test.
    GYO::Plugins::WorldImgui::WorldImguiOptions imgui;
    imgui.settingsDirectory.reset();
    imgui.settingsApplication.clear();
    document.options.Set(std::move(imgui));
    document.build = [build = document.build](O::WorldSetup& setup) {
        build(setup);
        setup.Registrar().AddSystem<&SendClose>(At("TestSendClose", O::DefaultSchedules::preUpdate, {W::WindowSet{}}));
    };
    description.worlds[1].build = [build = description.worlds[1].build](O::WorldSetup& setup) {
        if (build) build(setup);
        setup.Registrar().AddSystem<&Record>(At("TestRecord", RW::kSubmitStage));
    };
    auto built = O::Product::Build(std::move(description), O::MakeRegisteredUnits());
    REQUIRE_MESSAGE(static_cast<bool>(built), (built ? std::string() : built.error().detail));
    std::unique_ptr<O::Product> product = std::move(built).value();
    // The window's size, as window_camera brings a backend's WindowResized.
    product->World("Document").GetWorld().ResourceMut<C::CameraTargetSizes>()->Set(C::kMainTarget,
                                                                                  C::TargetSize{{1500, 900}, 1.0F});
    return product;
}

// A Programmer Error in a frame (one of Dear ImGui's assertions included) fails the case.
void Frames(O::Product& product, const int count) {
    for (int i = 0; i < count; ++i) {
        std::optional<std::string> asserted;
        {
            GYO::Test::ScopedAssertionHandler scope;
            try {
                auto ran = product.RunFrame();
                REQUIRE_MESSAGE(static_cast<bool>(ran), (ran ? std::string() : ran.error().message + "\n" + ran.error().detail));
            } catch (const GYO::Engine::Base::AssertionFailure& failure) {
                asserted = failure.expression;
            }
        }
        if (asserted) {
            std::fprintf(stderr, "a Programmer Error in the frame: %s\n", asserted->c_str());
            std::fflush(stderr);
            FAIL("a Programmer Error in the frame: " << *asserted);
        }
    }
}

bool Closing(O::Product& product) { return product.World("Document").GetWorld().Resource<W::WindowRequest>()->close; }

voxel_map_editor::EditSession* Session(O::Product& product) {
    return G::SessionOf(*product.World("Document").GetWorld().ResourceMut<G::EditorState>());
}

} // namespace

// Goxel's keys, written out here and not read from the table: a key moved in the table fails this case.
TEST_CASE("The window's keys are Goxel's") {
    using enum G::Action;
    struct Expected final {
        ImGuiKey key;
        bool command;
        bool shift;
        G::Action action;
    };
    const std::vector<Expected> expected{
        {ImGuiKey_B, false, false, ToolBrush},     {ImGuiKey_S, false, false, ToolShape},
        {ImGuiKey_L, false, false, ToolLaser},     {ImGuiKey_P, false, false, ToolPlane},
        {ImGuiKey_C, false, false, ToolPicker},    {ImGuiKey_T, false, false, ModeAdd},
        {ImGuiKey_R, false, false, ModeSub},       {ImGuiKey_G, false, false, ModePaint},
        {ImGuiKey_Q, false, false, TurnLeft},      {ImGuiKey_E, false, false, TurnRight},
        {ImGuiKey_Q, false, true, UpPrevious},     {ImGuiKey_E, false, true, UpNext},
        {ImGuiKey_LeftBracket, false, false, BrushSmaller}, {ImGuiKey_RightBracket, false, false, BrushLarger},
        {ImGuiKey_PageUp, false, false, PlaneUp},  {ImGuiKey_PageDown, false, false, PlaneDown},
        {ImGuiKey_1, false, false, ViewFront},     {ImGuiKey_Keypad1, false, false, ViewFront},
        {ImGuiKey_3, false, false, ViewRight},     {ImGuiKey_Keypad3, false, false, ViewRight},
        {ImGuiKey_7, false, false, ViewTop},       {ImGuiKey_Keypad7, false, false, ViewTop},
        {ImGuiKey_0, false, false, ViewFrame},     {ImGuiKey_Keypad0, false, false, ViewFrame},
        {ImGuiKey_Z, true, false, Undo},           {ImGuiKey_Z, true, true, Redo},
        {ImGuiKey_Y, true, false, Redo},           {ImGuiKey_S, true, false, Save},
        {ImGuiKey_Escape, false, false, Cancel},
    };
    for (const Expected& e : expected) {
        CAPTURE(ImGui::GetKeyName(e.key));
        CAPTURE(e.command);
        CAPTURE(e.shift);
        const auto action = G::ActionFor(e.key, e.command, e.shift);
        REQUIRE(action.has_value());
        CHECK(*action == e.action);
    }
    // Ctrl+S saves and S alone chooses the shape; with Ctrl, the tools' letters do nothing (Ctrl+click is the picker's).
    CHECK_FALSE(G::ActionFor(ImGuiKey_B, true, false).has_value());
    // No key with the same modifiers means two things: the window acts by the first entry it finds.
    for (const bool command : {false, true}) {
        for (const bool shift : {false, true}) {
            for (const G::Shortcut& a : G::Shortcuts()) {
                const auto chosen = G::ActionFor(a.key, command, shift);
                for (const G::Shortcut& b : G::Shortcuts()) {
                    const bool fits = b.key == a.key && b.command == command &&
                                      !(b.shift == G::ShiftKey::Up && shift) && !(b.shift == G::ShiftKey::Down && !shift);
                    if (fits) CHECK(chosen == b.action);
                }
            }
        }
    }
}

TEST_CASE("With nothing open the window draws its start and no preview") {
    auto product = Make({});
    Frames(*product, 4);
    CHECK(uiPasses == 1);
    CHECK(previewDraws == 0);
    CHECK(Session(*product) == nullptr);
    CHECK_FALSE(Closing(*product));
}

TEST_CASE("The opened map's chunks are drawn by the preview camera into the panel's render target") {
    auto product = Make(SampleIn("preview"));
    Frames(*product, 5);
    REQUIRE(Session(*product) != nullptr);
    CHECK(uiPasses == 1);
    CHECK(previewPasses == 1);
    // The sample's two chunks, both framed.
    CHECK(previewDraws == 2);

    SUBCASE("a cell set in a new chunk is drawn the next frame, and undone it goes") {
        REQUIRE(static_cast<bool>(Session(*product)->SetCell({40, 0, 40}, voxel_map_editor::Cell{1, 0})));
        Frames(*product, 3);
        CHECK(previewDraws == 3);
        CHECK(Session(*product)->Undo());
        Frames(*product, 3);
        CHECK(previewDraws == 2);
    }
}

TEST_CASE("A close request asks while the map has unsaved edits") {
    SUBCASE("nothing open: the window closes") {
        auto product = Make({});
        Frames(*product, 2);
        closesToSend = 1;
        Frames(*product, 1);
        CHECK(Closing(*product));
    }
    SUBCASE("opened and not edited: the window closes") {
        auto product = Make(SampleIn("close_clean"));
        Frames(*product, 2);
        closesToSend = 1;
        Frames(*product, 1);
        CHECK(Closing(*product));
    }
    SUBCASE("an edit not saved: the window asks") {
        auto product = Make(SampleIn("close_unsaved"));
        Frames(*product, 2);
        REQUIRE(static_cast<bool>(Session(*product)->SetCell({1, 0, 1}, voxel_map_editor::Cell{1, 0})));
        Frames(*product, 1);
        closesToSend = 1;
        Frames(*product, 2);
        CHECK_FALSE(Closing(*product));
    }
}
