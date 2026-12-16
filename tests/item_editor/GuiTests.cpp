// The item editor's window without a backend: the gui variant's Product with no sdl_* unit. A test System sends the
// window's close request as a backend would; the render World's commands are read at the submit stage.
#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "AssertTestSupport.hpp"
#include "gui/EditorAccess.hpp"
#include "item_editor/Gui.hpp"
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

// A path as the editor takes it: UTF-8, as the command line gives it on every platform.
std::string Utf8(const std::filesystem::path& path) {
    const auto text = path.generic_u8string();
    return {reinterpret_cast<const char*>(text.data()), text.size()};
}

const std::string kDocument = std::string(GYO_ITEM_EDITOR_FIXTURES) + "/shipped/items/items.item_db.json";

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
    O::ProductDescription description = item_editor::DescribeEditor(file, false);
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

TEST_CASE("The editor's window draws a document's records on its 2D camera") {
    auto empty = Make({});
    Frames(*empty, 3);
    REQUIRE(uiPasses == 1);
    const std::size_t nothing = uiVertices;
    auto product = Make(kDocument);
    Frames(*product, 3);
    CHECK(uiPasses == 1);
    // The five records' list and the first record's fields are drawn over the empty window.
    CHECK(uiVertices > nothing + 1000);
    CHECK_FALSE(Closing(*product));
}

TEST_CASE("A close request closes the window when nothing is unsaved") {
    for (const std::string& file : {std::string(), kDocument}) {
        CAPTURE(file);
        auto product = Make(file);
        Frames(*product, 2);
        closesToSend = 1;
        Frames(*product, 1);
        CHECK(Closing(*product));
    }
}

TEST_CASE("A close request with changes not saved asks instead of closing") {
    auto product = Make(kDocument);
    Frames(*product, 2);
    item_editor::ItemDatabase* database = item_editor::gui::DatabaseOf(product->World("Document").GetWorld());
    REQUIRE(database != nullptr);
    REQUIRE(database->AddItem("rock").has_value());
    const std::size_t before = uiVertices;
    closesToSend = 1;
    Frames(*product, 2);
    CHECK_FALSE(Closing(*product));
    // The prompt is drawn over the window.
    CHECK(uiVertices > before);
    // Undone, nothing is unsaved: the next request closes.
    CHECK(database->Undo());
    closesToSend = 1;
    Frames(*product, 2);
    CHECK(Closing(*product));
}

TEST_CASE("A document that does not open is drawn without a Programmer Error") {
    const std::filesystem::path work = std::filesystem::path(GYO_ITEM_EDITOR_WORK) / "gui";
    std::filesystem::create_directories(work);
    const std::string bad = Utf8(work / "bad.item_db.json");
    {
        std::ofstream file(work / "bad.item_db.json", std::ios::binary);
        file << "{\"schema\": \"gyo.item_db\", \"version\": 2, \"items\": []}";
        REQUIRE(file.good());
    }
    // Refused as a document, and as no file.
    for (const std::string& file : {bad, Utf8(work / "none.item_db.json")}) {
        CAPTURE(file);
        auto product = Make(file);
        Frames(*product, 3);
        CHECK(uiPasses == 1);
        CHECK_FALSE(Closing(*product));
    }
}

TEST_CASE("A document with a weapon reference that names no file opens and is drawn without a Programmer Error") {
    const std::filesystem::path work = std::filesystem::path(GYO_ITEM_EDITOR_WORK) / "gui";
    std::filesystem::create_directories(work);
    {
        std::ofstream file(work / "broken.item_db.json", std::ios::binary);
        file << R"j({"schema": "gyo.item_db", "version": 1, "items": [{"id": "rock", "name": "Rock", "slots": [], "weapon": "/w.json", "ground_size": [1, 1, 1]}]})j";
        REQUIRE(file.good());
    }
    auto empty = Make({});
    Frames(*empty, 3);
    const std::size_t nothing = uiVertices;
    // Its record is listed and selected, the weapon drawn with why it names no file.
    auto product = Make(Utf8(work / "broken.item_db.json"));
    Frames(*product, 3);
    CHECK(uiPasses == 1);
    CHECK(uiVertices > nothing);
    CHECK_FALSE(Closing(*product));
}

TEST_CASE("New with changes not saved waits for the unsaved prompt's answer") {
    namespace TW = GYO::Plugins::ImguiToolWindow;
    const std::filesystem::path work = std::filesystem::path(GYO_ITEM_EDITOR_WORK) / "replace";
    std::filesystem::remove_all(work);
    std::filesystem::create_directories(work);
    const std::string copy = Utf8(work / "a.item_db.json");
    std::filesystem::copy_file(kDocument, work / "a.item_db.json");
    auto product = Make(copy);
    K::World& world = product->World("Document").GetWorld();
    TW::CloseGuard& guard = *world.ResourceMut<TW::CloseGuard>();
    item_editor::ItemDatabase* database = item_editor::gui::DatabaseOf(world);
    REQUIRE(database != nullptr);
    Frames(*product, 2);
    REQUIRE_FALSE(database->File().empty());
    REQUIRE(database->AddItem("rock").has_value());
    Frames(*product, 1);

    SUBCASE("Cancel keeps the database; Don't Save replaces it") {
        item_editor::gui::RequestReplace(world, std::nullopt);
        Frames(*product, 2);
        REQUIRE(guard.AskingBeforeReplace());
        guard.Answer(TW::CloseAnswer::KeepEditing);
        Frames(*product, 2);
        CHECK_FALSE(guard.Asking());
        CHECK(database->Find("rock") != nullptr);
        CHECK_FALSE(database->File().empty());

        item_editor::gui::RequestReplace(world, std::nullopt);
        Frames(*product, 1);
        guard.Answer(TW::CloseAnswer::Discard);
        Frames(*product, 1);
        CHECK(database->Find("rock") == nullptr);
        CHECK(database->File().empty());
        CHECK_FALSE(Closing(*product));
    }
    SUBCASE("Save saves the database, then makes the new one") {
        item_editor::gui::RequestReplace(world, std::nullopt);
        Frames(*product, 1);
        guard.Answer(TW::CloseAnswer::Save);
        Frames(*product, 1);
        CHECK_FALSE(guard.Asking());
        CHECK(database->File().empty());
        auto reopened = item_editor::ItemDatabase::Open(copy);
        REQUIRE(reopened.has_value());
        CHECK(reopened->Find("rock") != nullptr);
    }
}
