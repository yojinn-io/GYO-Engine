// The viewer's window without a backend: the gui variant's Product with no sdl_* unit. A test System sends the
// window's close request as a backend would; the render World's commands are read at the submit stage.
#include <doctest/doctest.h>

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "AssertTestSupport.hpp"
#include "gui/ViewerAccess.hpp"
#include "model_viewer/Gui.hpp"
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

const std::string kTriangle = std::string(GYO_MODEL_VIEWER_FIXTURES) + "/animated_triangle.fbx";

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

std::unique_ptr<O::Product> Make(const std::string& file) {
    closesToSend = 0;
    O::ProductDescription description = model_viewer::DescribeViewer(file, false);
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

model_viewer::Viewer& ViewerIn(O::Product& product) {
    model_viewer::Viewer* viewer = model_viewer::gui::ViewerOf(product.World("Document").GetWorld());
    REQUIRE(viewer != nullptr);
    return *viewer;
}

} // namespace

TEST_CASE("The viewer draws a model into its preview and the window over it") {
    auto product = Make(kTriangle);
    Frames(*product, 5);
    CHECK(uiPasses == 1);
    CHECK(previewPasses == 1);
    REQUIRE(ViewerIn(*product).DrawnModel());
    CHECK(previewDraws == ViewerIn(*product).DrawnModel()->meshes.size()); // one draw per mesh
    CHECK_FALSE(Closing(*product));
    SUBCASE("the model opened again replaces the meshes drawn") {
        REQUIRE(ViewerIn(*product).OpenModel(kTriangle));
        Frames(*product, 3);
        CHECK(previewDraws == ViewerIn(*product).DrawnModel()->meshes.size());
    }
}

TEST_CASE("Without a model the preview draws nothing") {
    auto product = Make({});
    Frames(*product, 3);
    CHECK(uiPasses == 1);
    CHECK(previewDraws == 0);
}

TEST_CASE("A close request closes the window only when nothing is unsaved") {
    SUBCASE("a model opened, the empty document untouched") {
        auto product = Make(kTriangle);
        Frames(*product, 2);
        closesToSend = 1;
        Frames(*product, 1);
        CHECK(Closing(*product));
    }
    SUBCASE("an event added and not saved: the viewer asks") {
        auto product = Make(kTriangle);
        Frames(*product, 2);
        REQUIRE(ViewerIn(*product).AddEvent("e", 0.01));
        Frames(*product, 1);
        closesToSend = 1;
        Frames(*product, 2);
        CHECK_FALSE(Closing(*product));
    }
}

TEST_CASE("A document whose model is not there opens and is drawn without a Programmer Error") {
    const auto work = std::filesystem::path(GYO_MODEL_VIEWER_WORK) / "missing";
    std::filesystem::create_directories(work);
    const auto path = work / "a.model_events.json";
    {
        std::ofstream file(path, std::ios::binary);
        const std::string text = "{\"schema\": \"gyo.model_events\", \"version\": 1, \"clips\": [{\"model\": "
                                 "\"none.fbx\", \"clip\": \"Take\", \"events\": [{\"seconds\": 0.5, \"event\": \"e\"}]}], "
                                 "\"sounds\": {\"e\": {\"sound\": \"e.wav\", \"gain\": 1.0}}}";
        file << text;
        REQUIRE(file.good());
    }
    const std::u8string utf8 = path.generic_u8string(); // UTF-8 whatever the code page
    auto product = Make(std::string(utf8.begin(), utf8.end()));
    Frames(*product, 3);
    CHECK(uiPasses == 1);
    CHECK(previewDraws == 0);
}

TEST_CASE("A dialog for a sound starts in the document's folder until a sound is chosen") {
    const auto work = std::filesystem::path(GYO_MODEL_VIEWER_WORK) / "dialogs";
    std::filesystem::create_directories(work);
    const auto path = work / "a.model_events.json";
    {
        std::ofstream file(path, std::ios::binary);
        file << "{\"schema\": \"gyo.model_events\", \"version\": 1, \"clips\": [], \"sounds\": {}}";
        REQUIRE(file.good());
    }
    const std::u8string utf8 = path.generic_u8string();
    auto product = Make(std::string(utf8.begin(), utf8.end()));
    Frames(*product, 1);
    const model_viewer::Viewer& viewer = ViewerIn(*product);
    REQUIRE(viewer.DocumentPath() == std::string(utf8.begin(), utf8.end()));
    const std::u8string folder = work.generic_u8string();
    using model_viewer::DialogPurpose;
    CHECK(model_viewer::gui::DialogFor(DialogPurpose::Sound, viewer, "").defaultLocation ==
          std::string(folder.begin(), folder.end()));
    CHECK(model_viewer::gui::DialogFor(DialogPurpose::Sound, viewer, "/s/e.wav").defaultLocation == "/s/e.wav");
    CHECK(model_viewer::gui::DialogFor(DialogPurpose::SaveDocumentAs, viewer, "").defaultLocation ==
          viewer.DocumentPath());
}

TEST_CASE("New or open with unsaved changes waits for the unsaved prompt's answer") {
    namespace TW = GYO::Plugins::ImguiToolWindow;
    const auto work = std::filesystem::path(GYO_MODEL_VIEWER_WORK) / "replace";
    std::filesystem::remove_all(work);
    std::filesystem::create_directories(work);
    const std::string saved = (work / "a.model_events.json").string();
    auto product = Make(kTriangle);
    K::World& world = product->World("Document").GetWorld();
    TW::CloseGuard& guard = *world.ResourceMut<TW::CloseGuard>();
    Frames(*product, 2);
    CHECK(guard.SaveOffered());

    SUBCASE("nothing unsaved: New at once") {
        REQUIRE(ViewerIn(*product).SaveDocumentAs(saved));
        model_viewer::gui::RequestReplace(world, std::nullopt);
        Frames(*product, 1);
        CHECK_FALSE(guard.Asking());
        CHECK(ViewerIn(*product).DocumentPath().empty());
    }
    SUBCASE("Cancel keeps the document; Don't Save replaces it") {
        REQUIRE(ViewerIn(*product).SaveDocumentAs(saved));
        REQUIRE(ViewerIn(*product).AddEvent("e", 0.01));
        Frames(*product, 1);
        model_viewer::gui::RequestReplace(world, std::nullopt);
        Frames(*product, 2);
        REQUIRE(guard.AskingBeforeReplace());
        CHECK(ViewerIn(*product).Unsaved());
        guard.Answer(TW::CloseAnswer::KeepEditing);
        Frames(*product, 2);
        CHECK_FALSE(guard.Asking());
        CHECK(std::filesystem::path(ViewerIn(*product).DocumentPath()).filename() == "a.model_events.json");
        CHECK(ViewerIn(*product).Unsaved());

        model_viewer::gui::RequestReplace(world, std::nullopt);
        Frames(*product, 1);
        guard.Answer(TW::CloseAnswer::Discard);
        Frames(*product, 1);
        CHECK(ViewerIn(*product).DocumentPath().empty());
        CHECK_FALSE(ViewerIn(*product).Unsaved());
        CHECK_FALSE(Closing(*product));
    }
    SUBCASE("Save saves the document, then opens the one chosen") {
        REQUIRE(ViewerIn(*product).SaveDocumentAs(saved));
        const std::string other = (work / "b.model_events.json").string();
        std::filesystem::copy_file(saved, other);
        REQUIRE(ViewerIn(*product).AddEvent("e", 0.01));
        Frames(*product, 1);
        model_viewer::gui::RequestReplace(world, other);
        Frames(*product, 1);
        REQUIRE(guard.AskingBeforeReplace());
        guard.Answer(TW::CloseAnswer::Save);
        Frames(*product, 1);
        CHECK_FALSE(guard.Asking());
        CHECK(std::filesystem::path(ViewerIn(*product).DocumentPath()).filename() == "b.model_events.json");
        // The first document was saved with its event before the other replaced it.
        REQUIRE(ViewerIn(*product).OpenDocument(saved));
        CHECK_FALSE(ViewerIn(*product).Unsaved());
        REQUIRE(ViewerIn(*product).ShownEvents() != nullptr);
        CHECK(ViewerIn(*product).ShownEvents()->events.size() == 1);
    }
    SUBCASE("Save with no file asks where, and replaces nothing until saved") {
        REQUIRE(ViewerIn(*product).AddEvent("e", 0.01));
        Frames(*product, 1);
        model_viewer::gui::RequestReplace(world, std::nullopt);
        Frames(*product, 1);
        guard.Answer(TW::CloseAnswer::Save);
        Frames(*product, 2);
        CHECK(guard.Saving());
        CHECK(ViewerIn(*product).Unsaved());
    }
}
