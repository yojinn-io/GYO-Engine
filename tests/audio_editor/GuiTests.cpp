// The editor's window without a backend: the gui variant's Product with no sdl_* unit. A test System sends the
// window's close request as a backend would; the render World's commands are read at the submit stage.
#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "AssertTestSupport.hpp"
#include "gui/EditorAccess.hpp"
#include "audio_editor/Gui.hpp"
#include "audio_editor/ProjectFile.hpp"
#include "engine/camera/Camera.hpp"
#include "engine/kernel/Kernel.hpp"
#include "engine/orchestration/Orchestration.hpp"
#include "engine/orchestration/RegisteredUnits.hpp"
#include "engine/render/RenderCommands.hpp"
#include "engine/render_world/RenderWorldModule.hpp"
#include "engine/window/Window.hpp"
#include "engine/window/WindowModule.hpp"
#include "plugins/imgui_render/ImguiRenderPlugin.hpp"
#include "plugins/imgui_tool_window/CloseGuard.hpp"
#include "plugins/imgui_tool_window/ToolProduct.hpp"
#include "plugins/world_imgui/WorldImguiPlugin.hpp"

namespace {

namespace C = GYO::Engine::Camera;
namespace K = GYO::Kernel;
namespace O = GYO::Engine::Orchestration;
namespace R = GYO::Engine::Render;
namespace RW = GYO::Engine::RenderWorld;
namespace W = GYO::Engine::Window;

const std::string kSource = std::string(GYO_AUDIO_EDITOR_FIXTURES) + "/reference/mono_44100_pcm16.wav";

int closesToSend = 0;
std::size_t uiVertices = 0; // the last frame's vertices drawn with Dear ImGui's atlas
int uiPasses = 0;

K::SystemResult SendClose(K::MessageWriter<W::WindowCloseRequested> close) {
    for (; closesToSend > 0; --closesToSend) close.Send(W::WindowCloseRequested{});
    return {};
}

K::SystemResult Record(K::Res<R::RenderCommands> commands, K::Res<GYO::Plugins::ImguiRender::ImguiTextures> mapped) {
    uiVertices = 0;
    uiPasses = 0;
    const std::optional<R::TextureId> atlas = mapped->Find(1);
    for (const R::RenderPass& any : commands->passes) {
        const auto* pass = std::get_if<R::Pass2D>(&any);
        if (pass == nullptr || !atlas) continue;
        if (std::none_of(pass->draws.begin(), pass->draws.end(), [&](const R::Draw2D& d) { return d.texture == *atlas; })) {
            continue;
        }
        ++uiPasses;
        uiVertices += pass->vertices.size();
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

std::unique_ptr<O::Product> Make(const std::string& file) {
    closesToSend = 0;
    O::ProductDescription description = audio_editor::DescribeEditor(file, false);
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
    description.worlds[1].build = [](O::WorldSetup& setup) {
        setup.Registrar().AddSystem<&Record>(At("TestRecord", RW::kSubmitStage));
    };
    auto built = O::Product::Build(std::move(description), O::MakeRegisteredUnits());
    REQUIRE_MESSAGE(static_cast<bool>(built), (built ? std::string() : built.error().detail));
    std::unique_ptr<O::Product> product = std::move(built).value();
    // The window's size, as window_camera brings a backend's WindowResized.
    product->World("Document").GetWorld().ResourceMut<C::CameraTargetSizes>()->Set(C::kMainTarget,
                                                                                  C::TargetSize{{1200, 820}, 1.0F});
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

} // namespace

TEST_CASE("The editor's window draws a source on its 2D camera") {
    auto product = Make(kSource);
    Frames(*product, 5);
    CHECK(uiPasses == 1);
    // The waveform alone is a line per column of the window's width.
    CHECK(uiVertices > 4 * 1000);
    CHECK_FALSE(Closing(*product));
}

TEST_CASE("A close request closes the window only when nothing is unsaved") {
    SUBCASE("nothing opened") {
        auto product = Make({});
        Frames(*product, 2);
        closesToSend = 1;
        Frames(*product, 1);
        CHECK(Closing(*product));
    }
    SUBCASE("a source opened and not saved: the editor asks") {
        auto product = Make(kSource);
        Frames(*product, 2);
        const std::size_t before = uiVertices;
        closesToSend = 1;
        Frames(*product, 2);
        CHECK_FALSE(Closing(*product));
        // The prompt is drawn over the window.
        CHECK(uiVertices > before);
    }
}

TEST_CASE("A project file whose trim does not fit its source is drawn without a Programmer Error") {
    const std::filesystem::path work = std::filesystem::path(GYO_AUDIO_EDITOR_WORK) / "trim_unfit";
    std::filesystem::create_directories(work);
    struct Trim {
        const char* name;
        std::size_t start;
        std::size_t end;
    };
    constexpr std::size_t kHuge = std::numeric_limits<std::size_t>::max();
    for (const Trim& trim :
         {Trim{"end 0", 0, 0}, Trim{"end past every slider", 0, kHuge}, Trim{"start past the end", kHuge, 100}}) {
        CAPTURE(trim.name);
        audio_editor::AudioProject project;
        project.request.sourcePath = kSource;
        project.request.settings.trimStart = trim.start;
        project.request.settings.trimEnd = trim.end;
        const std::string path = (work / "unfit.audio.json").string();
        REQUIRE(static_cast<bool>(audio_editor::SaveProject(path, project)));
        auto product = Make(path);
        Frames(*product, 3);
        CHECK(uiPasses == 1);
    }
}

TEST_CASE("Opening with changes not saved waits for the unsaved prompt's answer") {
    namespace TW = GYO::Plugins::ImguiToolWindow;
    const std::filesystem::path work = std::filesystem::path(GYO_AUDIO_EDITOR_WORK) / "replace";
    std::filesystem::remove_all(work);
    std::filesystem::create_directories(work);
    auto product = Make(kSource);
    K::World& world = product->World("Document").GetWorld();
    TW::CloseGuard& guard = *world.ResourceMut<TW::CloseGuard>();
    audio_editor::Editor* editor = audio_editor::gui::EditorOf(world);
    REQUIRE(editor != nullptr);
    Frames(*product, 2);
    REQUIRE(editor->SetGain(-6.0).has_value());
    Frames(*product, 1);

    SUBCASE("Cancel keeps the edit; Don't Save opens the WAV again") {
        audio_editor::gui::RequestOpen(world, kSource);
        Frames(*product, 2);
        REQUIRE(guard.AskingBeforeReplace());
        guard.Answer(TW::CloseAnswer::KeepEditing);
        Frames(*product, 2);
        CHECK_FALSE(guard.Asking());
        CHECK(editor->Project().request.settings.gainDb == -6.0);

        audio_editor::gui::RequestOpen(world, kSource);
        Frames(*product, 1);
        guard.Answer(TW::CloseAnswer::Discard);
        Frames(*product, 1);
        CHECK(editor->Project().request.settings.gainDb == 0.0);
        CHECK_FALSE(Closing(*product));
    }
    SUBCASE("Save saves the project, then opens") {
        const std::string project = (work / "p.json").string();
        REQUIRE(editor->SaveProjectTo(project).has_value());
        REQUIRE(editor->SetGain(-3.0).has_value());
        Frames(*product, 1);
        audio_editor::gui::RequestOpen(world, kSource);
        Frames(*product, 1);
        guard.Answer(TW::CloseAnswer::Save);
        Frames(*product, 1);
        CHECK_FALSE(guard.Asking());
        CHECK(editor->Project().request.settings.gainDb == 0.0);
        const auto loaded = audio_editor::LoadProject(project);
        REQUIRE(loaded.has_value());
        CHECK(loaded->project.request.settings.gainDb == -3.0);
    }
    SUBCASE("Save with no project file asks where, and opens nothing until saved") {
        audio_editor::gui::RequestOpen(world, kSource);
        Frames(*product, 1);
        guard.Answer(TW::CloseAnswer::Save);
        Frames(*product, 2);
        CHECK(guard.Saving());
        CHECK(editor->Project().request.settings.gainDb == -6.0);
    }
}
