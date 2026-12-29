// The editor's window without a backend: the gui variant's Product with no sdl_* unit. A test System sends the
// window's close request and committed text as a backend would; the render World's commands are read at the submit
// stage.
#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "AssertTestSupport.hpp"
#include "gui/EditorAccess.hpp"
#include "ui_editor/Editor.hpp"
#include "ui_editor/GizmoMath.hpp"
#include "ui_editor/Gui.hpp"
#include "ui_editor/UiSource.hpp"
#include "engine/camera/Camera.hpp"
#include "engine/input/Input.hpp"
#include "engine/kernel/Kernel.hpp"
#include "engine/orchestration/Orchestration.hpp"
#include "engine/orchestration/RegisteredUnits.hpp"
#include "engine/render/RenderCommands.hpp"
#include "engine/render/RenderTargets.hpp"
#include "engine/render_world/RenderWorldModule.hpp"
#include "engine/time/MonotonicClock.hpp"
#include "engine/text/TextLayout.hpp"
#include "engine/ui/UiNode.hpp"
#include "engine/ui/UiText.hpp"
#include "engine/ui/UiRoot.hpp"
#include "engine/window/Window.hpp"
#include "engine/window/WindowModule.hpp"
#include "plugins/imgui_tool_window/CloseGuard.hpp"
#include "plugins/imgui_tool_window/ToolProduct.hpp"
#include "plugins/world_imgui/WorldImguiPlugin.hpp"

namespace {

namespace C = GYO::Engine::Camera;
namespace Input = GYO::Engine::Input;
namespace K = GYO::Kernel;
namespace Math = GYO::Engine::Math;
namespace O = GYO::Engine::Orchestration;
namespace R = GYO::Engine::Render;
namespace RW = GYO::Engine::RenderWorld;
namespace TW = GYO::Plugins::ImguiToolWindow;
namespace TX = GYO::Engine::Text;
namespace Ui = GYO::Engine::Ui;
namespace W = GYO::Engine::Window;
namespace gui = ui_editor::gui;
using ui_editor::GizmoFrame;
using ui_editor::GizmoHandle;
using ui_editor::GizmoRect;
using ui_editor::PathField;

const std::string kFont = GYO_UI_EDITOR_FONT;
const std::string kPng = GYO_UI_EDITOR_PNG;
const std::string kNotPng = GYO_UI_EDITOR_NOT_PNG;

// What the test Systems send and see.
struct Observed final {
    int closesToSend = 0;
    std::vector<std::string> textToCommit;
    std::optional<C::CameraTarget> preview; // the preview's render target, once the window made it
    int previewPasses = 0;                  // the last frame's 2D passes into the preview's target
    std::size_t previewDraws = 0;
    std::size_t previewVertices = 0;
    std::set<std::uint32_t> previewTextures; // the textures those passes draw with (their values)
    int imguiSamples = 0;                   // the last frame's passes that draw the preview's target
};
Observed observed;

K::SystemResult Send(K::MessageWriter<W::WindowCloseRequested> close, K::MessageWriter<Input::TextCommitted> commit) {
    for (; observed.closesToSend > 0; --observed.closesToSend) close.Send(W::WindowCloseRequested{});
    for (std::string& text : std::exchange(observed.textToCommit, {})) {
        commit.Send(Input::TextCommitted{std::move(text), GYO::Engine::Time::Now()});
    }
    return {};
}

K::SystemResult Record(K::Res<R::RenderCommands> commands, K::Res<R::TargetTextures> targets) {
    observed.previewPasses = 0;
    observed.previewDraws = 0;
    observed.previewVertices = 0;
    observed.previewTextures.clear();
    observed.imguiSamples = 0;
    const R::TextureId* made = observed.preview ? targets->Find(*observed.preview) : nullptr;
    if (made == nullptr) return {};
    for (const R::RenderPass& any : commands->passes) {
        const auto* pass = std::get_if<R::Pass2D>(&any);
        if (pass == nullptr) continue;
        if (pass->target && *pass->target == *made) {
            ++observed.previewPasses;
            observed.previewDraws += pass->draws.size();
            observed.previewVertices += pass->vertices.size();
            for (const R::Draw2D& draw : pass->draws) {
                if (draw.texture != R::TextureId{}) observed.previewTextures.insert(draw.texture.value);
            }
        }
        if (std::any_of(pass->draws.begin(), pass->draws.end(), [&](const R::Draw2D& d) { return d.texture == *made; })) {
            ++observed.imguiSamples;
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

std::unique_ptr<O::Product> Make(const std::string& file, const Math::Vec2i windowSize = {1600, 960}) {
    observed = Observed{};
    O::ProductDescription description = ui_editor::DescribeEditor(file, false);
    REQUIRE(description.worlds.size() == 2);
    O::WorldDescription& document = description.worlds[0];
    REQUIRE(document.name == TW::kDocumentWorld);
    // No imgui.ini from a test.
    GYO::Plugins::WorldImgui::WorldImguiOptions imgui;
    imgui.settingsDirectory.reset();
    imgui.settingsApplication.clear();
    document.options.Set(std::move(imgui));
    document.build = [build = document.build](O::WorldSetup& setup) {
        build(setup);
        setup.Registrar().AddSystem<&Send>(At("TestSend", O::DefaultSchedules::preUpdate, {W::WindowSet{}}));
    };
    description.worlds[1].build = [](O::WorldSetup& setup) {
        setup.Registrar().AddSystem<&Record>(At("TestRecord", RW::kSubmitStage));
    };
    auto built = O::Product::Build(std::move(description), O::MakeRegisteredUnits());
    REQUIRE_MESSAGE(static_cast<bool>(built), (built ? std::string() : built.error().detail));
    std::unique_ptr<O::Product> product = std::move(built).value();
    // The window's size, as window_camera brings a backend's WindowResized.
    product->World("Document").GetWorld().ResourceMut<C::CameraTargetSizes>()->Set(C::kMainTarget,
                                                                                  C::TargetSize{windowSize, 1.0F});
    return product;
}

// A Programmer Error in a frame (one of Dear ImGui's assertions included) fails the case. The preview's target is
// watched once the window made it.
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
        observed.preview = gui::PreviewTarget(product.World("Document").GetWorld());
    }
}

K::World& DocumentWorld(O::Product& product) { return product.World("Document").GetWorld(); }

bool Closing(O::Product& product) { return DocumentWorld(product).Resource<W::WindowRequest>()->close; }

ui_editor::Editor& EditorIn(O::Product& product) {
    ui_editor::Editor* editor = gui::EditorOf(DocumentWorld(product));
    REQUIRE(editor != nullptr);
    return *editor;
}

// The new document's font chosen (its alias "default"), so its text is drawn.
void ChooseFont(ui_editor::Editor& editor) { REQUIRE(editor.ChooseFile(PathField::OfFont("default"), kFont)); }

std::string Add(ui_editor::Editor& editor, const std::string& kind, const std::optional<std::string>& parent = {}) {
    auto added = editor.AddElement("main", parent ? std::optional<std::string_view>(*parent) : std::nullopt, kind);
    REQUIRE_MESSAGE(static_cast<bool>(added), (added ? std::string() : GYO::Engine::Base::Describe(added.error())));
    return *added;
}

const Ui::UiRootState& RootState(O::Product& product) {
    const std::optional<K::EntityId> root = gui::PreviewRoot(DocumentWorld(product));
    REQUIRE(root.has_value());
    const auto* state = DocumentWorld(product).Get<Ui::UiRootState>(*root);
    REQUIRE(state != nullptr);
    return *state;
}

// The element's bounds as world_ui laid it out, in pixels of the preview's target.
Math::Rect Bounds(O::Product& product, const std::string& id) {
    const std::optional<K::EntityId> node = RootState(product).Node(id);
    REQUIRE(node.has_value());
    const auto* computed = DocumentWorld(product).Get<Ui::UiComputedNode>(*node);
    REQUIRE(computed != nullptr);
    return computed->boundsPixels;
}

Math::Vec2 Centre(const Math::Rect rect) { return {rect.x + rect.width * 0.5F, rect.y + rect.height * 0.5F}; }

bool NearPixels(const Math::Rect value, const Math::Rect expected) {
    constexpr float kTolerance = 0.05F;
    return std::abs(value.x - expected.x) < kTolerance && std::abs(value.y - expected.y) < kTolerance &&
           std::abs(value.width - expected.width) < kTolerance && std::abs(value.height - expected.height) < kTolerance;
}

std::string Text(const Math::Rect r) {
    return std::to_string(r.x) + "," + std::to_string(r.y) + " " + std::to_string(r.width) + "x" + std::to_string(r.height);
}

Ui::UiRectTransform RectOf(const GizmoRect& gizmo) {
    Ui::UiRectTransform rect;
    rect.anchorMin = gizmo.anchorMin;
    rect.anchorMax = gizmo.anchorMax;
    rect.pivot = gizmo.pivot;
    rect.position = gizmo.position;
    rect.sizeDelta = gizmo.sizeDelta;
    return rect;
}

} // namespace

TEST_CASE("The editor draws its document into the preview and the window shows the preview") {
    auto product = Make({});
    ChooseFont(EditorIn(*product));
    const std::string panel = Add(EditorIn(*product), "panel");
    Add(EditorIn(*product), "text", panel);
    Frames(*product, 6);
    REQUIRE(observed.preview.has_value());
    CHECK(RootState(*product).shown);
    CHECK(observed.previewPasses >= 1); // the camera's clear and the UI's overlay
    CHECK(observed.previewDraws > 0);
    CHECK(observed.imguiSamples >= 1);
    CHECK(gui::PreviewProblems(DocumentWorld(*product)).empty());
    CHECK_FALSE(Closing(*product));
    SUBCASE("an edit is shown: the element removed is no longer laid out") {
        REQUIRE(EditorIn(*product).RemoveElement("main", panel));
        Frames(*product, 3);
        CHECK_FALSE(RootState(*product).Node(panel).has_value());
    }
}

TEST_CASE("A frame written into an element is drawn in the preview") {
    auto product = Make({});
    ui_editor::Editor& editor = EditorIn(*product);
    const std::string panel = Add(editor, "panel");
    Frames(*product, 6);
    const std::size_t before = observed.previewVertices;
    std::string text = *editor.ElementText("main", panel);
    text.insert(text.rfind('}'), R"(, "radius": 12, "border": {"width": 2, "color": {"color": "accent"}})");
    REQUIRE(editor.SetElement("main", panel, text));
    Frames(*product, 3);
    const auto& commands = RootState(*product).drawList.commands;
    CHECK_MESSAGE(std::count_if(commands.begin(), commands.end(), [](const Ui::UiDrawCommand& command) {
        return std::holds_alternative<Ui::UiBoxDraw>(command);
    }) == 1, "[ui-editor-frame]");
    CHECK_MESSAGE(observed.previewVertices > before + 100, "[ui-editor-frame] its round corners reach the preview's pass");
}

TEST_CASE("An image file is added to the AssetStore and drawn by ui_render while the document still names the file") {
    // The textures of the preview's pass with an image of file (none: no image), and the preview's problems.
    const auto drawnTextures = [](const std::optional<std::string>& file) {
        auto product = Make({});
        ui_editor::Editor& editor = EditorIn(*product);
        if (file) {
            const std::string image = Add(editor, "image");
            REQUIRE(editor.ChooseFile(PathField::OfTexture("main", image), *file));
        }
        Frames(*product, 6);
        REQUIRE(RootState(*product).shown);
        REQUIRE(observed.previewPasses >= 1);
        if (file) {
            // The author's document is not the preview's copy: it still names the file.
            const std::string named = editor.Document().canvases.front().children.back().textureAsset;
            CHECK(std::filesystem::path(named).filename() == std::filesystem::path(*file).filename());
        }
        return std::make_pair(observed.previewTextures.size(), gui::PreviewProblems(DocumentWorld(*product)));
    };
    const auto [withoutImage, none] = drawnTextures(std::nullopt);
    const auto [withPicture, noProblems] = drawnTextures(kPng);
    const auto [withSubstitute, problems] = drawnTextures(kNotPng);
    CHECK(none.empty());
    CHECK(noProblems.empty());
    CHECK_MESSAGE(withPicture == withoutImage + 1, "the picture is one more texture of the preview's pass ("
                                                       << withPicture << " against " << withoutImage << ")");
    // The file that is not a PNG is a problem of the preview, and the substitute is drawn where its picture would be.
    REQUIRE(problems.size() == 1);
    CHECK(problems.front().find("not a PNG") != std::string::npos);
    CHECK_MESSAGE(withSubstitute == withoutImage + 1, "the substitute is one more texture of the preview's pass ("
                                                          << withSubstitute << " against " << withoutImage << ")");
}

TEST_CASE("A picture read from a binding is drawn in the preview as the substitute, and is no problem") {
    // The textures of the preview's pass with an image that reads the binding, and with it a text field that declares it.
    const auto drawnTextures = [](const bool image) {
        auto product = Make({});
        ui_editor::Editor& editor = EditorIn(*product);
        Add(editor, "text_field");
        if (image) {
            const std::string binding = editor.Document().bindings.back().id;
            const std::string id = Add(editor, "image");
            REQUIRE(editor.SetElement("main", id, R"({"type": "image", "id": "icon", "texture_asset": {"binding": ")" +
                                                      binding + R"("}})"));
        }
        Frames(*product, 6);
        REQUIRE(RootState(*product).shown);
        REQUIRE(observed.previewPasses >= 1);
        CHECK(gui::PreviewProblems(DocumentWorld(*product)).empty());
        return observed.previewTextures.size();
    };
    const std::size_t without = drawnTextures(false);
    CHECK_MESSAGE(drawnTextures(true) == without + 1, "[ui-editor-picture] the substitute is one more texture");
}

TEST_CASE("A font file that is not a font is a problem of the preview") {
    auto product = Make({});
    REQUIRE(EditorIn(*product).ChooseFile(PathField::OfFont("default"), kPng));
    Add(EditorIn(*product), "text");
    Frames(*product, 4);
    const std::vector<std::string> problems = gui::PreviewProblems(DocumentWorld(*product));
    REQUIRE(problems.size() == 1);
    CHECK(problems.front().find("not a font") != std::string::npos);
}

// The preview's text falls back to the engine's fonts: the document's font (a subset without 確, 認, ト nor any of
// 說啟內戶她) still lays every character out with a glyph.
TEST_CASE("A character the document's font lacks is drawn in the preview with the engine's fallback fonts") {
    auto product = Make({});
    ChooseFont(EditorIn(*product));
    Add(EditorIn(*product), "text");
    Frames(*product, 4);
    REQUIRE(gui::PreviewProblems(DocumentWorld(*product)).empty());
    const std::string fontId = EditorIn(*product).Document().fonts.at("default");
    Ui::UiText* text = DocumentWorld(*product).ResourceMut<Ui::UiText>();
    REQUIRE(text != nullptr);
    REQUIRE(text->HasFont(fontId));
    constexpr std::string_view kMixed = "確認ボタン說啟內戶她";
    const TX::TextLayout* layout = text->Layout(fontId, 16.0F, kMixed);
    REQUIRE(layout != nullptr);
    REQUIRE(layout->glyphs.size() == 10);
    std::size_t notdef = 0;
    for (const TX::PositionedGlyph& glyph : layout->glyphs) {
        if (glyph.glyph == 0) ++notdef;
    }
    CHECK_MESSAGE(notdef == 0, "[ui-editor-preview-fallback] no character of 確認ボタン說啟內戶她 is .notdef in the "
                               "preview: " << notdef);
}

// An element world_ui lays out by a member the gizmo does not hold (its size from its content) has no gizmo: a drag
// would not land where it meant. A plain element beside it has one.
TEST_CASE("The gizmo is off for an element sized by its content") {
    auto product = Make({});
    ui_editor::Editor& editor = EditorIn(*product);
    const std::string plain = Add(editor, "panel");
    const std::string fitted = Add(editor, "panel");
    // Set from its gyo.ui text, which raises the document's version to one that has fit_content.
    auto text = editor.ElementText("main", fitted);
    REQUIRE(text);
    const std::size_t rect = text->find("\"rect\": {");
    REQUIRE(rect != std::string::npos);
    text->insert(rect + std::string_view("\"rect\": {").size(), "\"fit_content\": [true, false], ");
    REQUIRE(editor.SetElement("main", fitted, *text));
    gui::Select(DocumentWorld(*product), "main", plain);
    Frames(*product, 6);
    REQUIRE(gui::GizmoFrameOf(DocumentWorld(*product)).has_value());
    gui::Select(DocumentWorld(*product), "main", fitted);
    Frames(*product, 3);
    CHECK_MESSAGE(!gui::GizmoFrameOf(DocumentWorld(*product)).has_value(), "a gizmo for an element sized by its content");
}

// master's TestGizmoAgreesWithUiEvaluator (origin/master 3b411e218, tests/ui_editor/EditorCoreTests.cpp:611), against
// the layout world_ui computes for the preview: an element dragged by each handle is laid out where the gizmo meant.
TEST_CASE("The gizmo agrees with world_ui's layout") {
    const GizmoRect cases[]{
        {{0.5F, 0.5F}, {0.5F, 0.5F}, {0.5F, 0.5F}, {12.0F, -7.0F}, {240.0F, 72.0F}},
        {{0.0F, 0.0F}, {0.0F, 0.0F}, {0.0F, 0.0F}, {220.0F, 238.0F}, {300.0F, 48.0F}},
        {{0.2F, 0.1F}, {0.7F, 0.8F}, {0.25F, 0.75F}, {-15.0F, 9.0F}, {-40.0F, 22.0F}},
        {{1.0F, 1.0F}, {1.0F, 1.0F}, {1.0F, 0.0F}, {-30.0F, 40.0F}, {120.0F, 60.0F}},
    };
    struct Step final {
        GizmoHandle handle;
        Math::Vec2 delta;  // screen pixels
        Math::Rect change; // expected change of the element's screen rectangle
    };
    const Step steps[]{
        {GizmoHandle::AnchorMin, {37.0F, -23.0F}, {}},
        {GizmoHandle::AnchorMax, {-41.0F, 29.0F}, {}},
        {GizmoHandle::Pivot, {13.0F, -7.0F}, {}},
        {GizmoHandle::Move, {12.0F, -8.0F}, {12.0F, -8.0F, 0.0F, 0.0F}},
        {GizmoHandle::Right, {30.0F, 5.0F}, {0.0F, 0.0F, 30.0F, 0.0F}},
        {GizmoHandle::TopLeft, {-10.0F, -20.0F}, {-10.0F, -20.0F, 10.0F, 20.0F}},
    };
    // Two window sizes: two scales of the design canvas in the preview; and the canvas expanded over the preview.
    struct Preview final {
        Math::Vec2i window;
        std::string_view scaleMode;
    };
    for (const Preview& preview : {Preview{{1600, 960}, "fit"}, Preview{{2600, 1500}, "fit"}, Preview{{1600, 960}, "expand"}}) {
        const Math::Vec2i window = preview.window;
        const std::string scaleMode(preview.scaleMode);
        CAPTURE(window.x);
        CAPTURE(scaleMode);
        auto product = Make({}, window);
        ui_editor::Editor& editor = EditorIn(*product);
        REQUIRE(editor.SetDeclarations(R"({"design_canvas": {"size": [1280.0, 720.0], "scale_mode": ")" + scaleMode + R"("}})"));
        const std::string panel = Add(editor, "panel");
        gui::Select(DocumentWorld(*product), "main", panel);
        // The window's panels settle (the preview's target takes the size they leave it) before the first frame read.
        Frames(*product, 6);
        for (const GizmoRect& start : cases) {
            REQUIRE(editor.SetElementRect("main", panel, RectOf(start)));
            Frames(*product, 3);
            const std::optional<GizmoFrame> before = gui::GizmoFrameOf(DocumentWorld(*product));
            REQUIRE(before.has_value());
            for (const Step& step : steps) {
                CAPTURE(static_cast<int>(step.handle));
                const GizmoRect dragged = DragGizmo(step.handle, *before, {0.0F, 0.0F}, step.delta, {});
                REQUIRE(editor.SetElementRect("main", panel, RectOf(dragged)));
                Frames(*product, 3);
                const std::optional<GizmoFrame> after = gui::GizmoFrameOf(DocumentWorld(*product));
                REQUIRE(after.has_value());
                const Math::Rect expected{before->elementBounds.x + step.change.x, before->elementBounds.y + step.change.y,
                                          before->elementBounds.width + step.change.width,
                                          before->elementBounds.height + step.change.height};
                CHECK_MESSAGE(NearPixels(after->elementBounds, expected),
                              ("world_ui lays the dragged element out at " + Text(after->elementBounds) +
                               ", the gizmo meant " + Text(expected)));
            }
        }
        // The parent the gizmo draws and grabs the anchors on is the canvas where world_ui fits it: an element that
        // fills its parent is laid out on it.
        REQUIRE(editor.SetElementRect("main", panel, Ui::UiRectTransform{}));
        Frames(*product, 3);
        const std::optional<GizmoFrame> full = gui::GizmoFrameOf(DocumentWorld(*product));
        REQUIRE(full.has_value());
        CHECK_MESSAGE(NearPixels(full->elementBounds, full->parentBounds),
                      ("the gizmo's parent " + Text(full->parentBounds) + " is not the canvas world_ui lays out at " +
                       Text(full->elementBounds)));
        if (scaleMode == "expand") {
            // The same preview, fitted.
            REQUIRE(editor.SetDeclarations(R"({"design_canvas": {"size": [1280.0, 720.0], "scale_mode": "fit"}})"));
            Frames(*product, 3);
            const std::optional<GizmoFrame> fitted = gui::GizmoFrameOf(DocumentWorld(*product));
            REQUIRE(fitted.has_value());
            CHECK_MESSAGE(full->parentBounds.width + full->parentBounds.height >
                              fitted->parentBounds.width + fitted->parentBounds.height + 1.0F,
                          ("[ui-editor-expand] the expanded canvas " + Text(full->parentBounds) + " is no larger than the fitted " +
                           Text(fitted->parentBounds)));
        }
    }
}

TEST_CASE("Only in interactive mode the preview pointer reaches its elements") {
    auto product = Make({});
    ui_editor::Editor& editor = EditorIn(*product);
    ChooseFont(editor);
    const std::string button = Add(editor, "button");
    Frames(*product, 4);
    const Math::Vec2 at = Centre(Bounds(*product, button));
    const auto click = [&] {
        gui::PointPreview(DocumentWorld(*product), at, gui::PointerStep::Move);
        gui::PointPreview(DocumentWorld(*product), at, gui::PointerStep::Press);
        Frames(*product, 2);
        gui::PointPreview(DocumentWorld(*product), at, gui::PointerStep::Release);
        Frames(*product, 3);
    };
    click();
    CHECK(gui::PreviewActions(DocumentWorld(*product)).empty());
    gui::SetInteractive(DocumentWorld(*product), true);
    Frames(*product, 2);
    CHECK_FALSE(gui::GizmoFrameOf(DocumentWorld(*product)).has_value());
    click();
    const std::vector<std::string> actions = gui::PreviewActions(DocumentWorld(*product));
    REQUIRE(actions.size() == 1);
    CHECK(actions.front().find("from " + button) != std::string::npos);
}

TEST_CASE("In interactive mode a text field takes the text committed") {
    auto product = Make({});
    ui_editor::Editor& editor = EditorIn(*product);
    ChooseFont(editor);
    const std::string field = Add(editor, "text_field");
    gui::SetInteractive(DocumentWorld(*product), true);
    Frames(*product, 4);
    const Math::Vec2 at = Centre(Bounds(*product, field));
    gui::PointPreview(DocumentWorld(*product), at, gui::PointerStep::Move);
    gui::PointPreview(DocumentWorld(*product), at, gui::PointerStep::Press);
    Frames(*product, 2);
    gui::PointPreview(DocumentWorld(*product), at, gui::PointerStep::Release);
    Frames(*product, 2);
    observed.textToCommit.push_back("ab");
    Frames(*product, 2);
    const std::optional<K::EntityId> node = RootState(*product).Node(field);
    REQUIRE(node.has_value());
    const auto* editing = DocumentWorld(*product).Get<Ui::UiEditing>(*node);
    REQUIRE(editing != nullptr);
    CHECK(editing->text.find("ab") != std::string::npos);
}

TEST_CASE("New or open with unsaved changes waits for the unsaved prompt's answer") {
    const auto work = std::filesystem::path(GYO_UI_EDITOR_WORK) / "replace";
    std::filesystem::remove_all(work);
    std::filesystem::create_directories(work);
    const auto utf8 = [](const std::filesystem::path& path) {
        const std::u8string text = path.generic_u8string();
        return std::string(text.begin(), text.end());
    };
    const std::string saved = utf8(work / "a.ui_source.json");
    auto product = Make({});
    K::World& world = DocumentWorld(*product);
    TW::CloseGuard& guard = *world.ResourceMut<TW::CloseGuard>();
    ui_editor::Editor& editor = EditorIn(*product);
    ChooseFont(editor);
    Frames(*product, 2);
    CHECK(guard.SaveOffered());

    SUBCASE("nothing unsaved: New at once") {
        REQUIRE(editor.SaveAs(saved));
        gui::RequestReplace(world, std::nullopt);
        Frames(*product, 1);
        CHECK_FALSE(guard.Asking());
        CHECK(EditorIn(*product).DocumentPath().empty());
    }
    SUBCASE("Cancel keeps the document; Don't Save replaces it") {
        REQUIRE(editor.SaveAs(saved));
        static_cast<void>(editor.AddCanvas());
        Frames(*product, 1);
        gui::RequestReplace(world, std::nullopt);
        Frames(*product, 2);
        REQUIRE(guard.AskingBeforeReplace());
        CHECK(EditorIn(*product).Unsaved());
        guard.Answer(TW::CloseAnswer::KeepEditing);
        Frames(*product, 2);
        CHECK_FALSE(guard.Asking());
        CHECK(std::filesystem::path(EditorIn(*product).DocumentPath()).filename() == "a.ui_source.json");
        CHECK(EditorIn(*product).Unsaved());

        gui::RequestReplace(world, std::nullopt);
        Frames(*product, 1);
        guard.Answer(TW::CloseAnswer::Discard);
        Frames(*product, 1);
        CHECK(EditorIn(*product).DocumentPath().empty());
        CHECK_FALSE(EditorIn(*product).Unsaved());
        CHECK_FALSE(Closing(*product));
    }
    SUBCASE("Save saves the document, then opens the one chosen") {
        REQUIRE(editor.SaveAs(saved));
        const std::string other = utf8(work / "b.ui_source.json");
        std::filesystem::copy_file(work / "a.ui_source.json", work / "b.ui_source.json");
        const std::string canvas = editor.AddCanvas();
        Frames(*product, 1);
        gui::RequestReplace(world, other);
        Frames(*product, 1);
        REQUIRE(guard.AskingBeforeReplace());
        guard.Answer(TW::CloseAnswer::Save);
        Frames(*product, 1);
        CHECK_FALSE(guard.Asking());
        CHECK(std::filesystem::path(EditorIn(*product).DocumentPath()).filename() == "b.ui_source.json");
        // The first document was saved with its canvas before the other replaced it.
        REQUIRE(EditorIn(*product).Open(saved));
        CHECK_FALSE(EditorIn(*product).Unsaved());
        CHECK(EditorIn(*product).Document().canvases.size() == 2);
    }
    SUBCASE("Save that fails replaces nothing") {
        REQUIRE(editor.SaveAs(saved));
        static_cast<void>(editor.AddCanvas());
        // The file changed on disk since it was saved: the save is refused (ChangedOnDisk).
        std::filesystem::copy_file(work / "a.ui_source.json", work / "c.ui_source.json");
        std::filesystem::remove(work / "a.ui_source.json");
        Frames(*product, 1);
        gui::RequestReplace(world, std::nullopt);
        Frames(*product, 1);
        REQUIRE(guard.AskingBeforeReplace());
        guard.Answer(TW::CloseAnswer::Save);
        Frames(*product, 2);
        CHECK_FALSE(guard.Asking());
        CHECK(std::filesystem::path(EditorIn(*product).DocumentPath()).filename() == "a.ui_source.json");
        CHECK(EditorIn(*product).Unsaved());
    }
    SUBCASE("Save with no file asks where, and replaces nothing until saved") {
        static_cast<void>(editor.AddCanvas());
        Frames(*product, 1);
        gui::RequestReplace(world, std::nullopt);
        Frames(*product, 1);
        guard.Answer(TW::CloseAnswer::Save);
        Frames(*product, 2);
        CHECK(guard.Saving());
        CHECK(EditorIn(*product).Unsaved());
        CHECK(EditorIn(*product).Document().canvases.size() == 2);
    }
}

TEST_CASE("A close request closes the window only when nothing is unsaved") {
    SUBCASE("the new document untouched") {
        auto product = Make({});
        Frames(*product, 2);
        observed.closesToSend = 1;
        Frames(*product, 1);
        CHECK(Closing(*product));
    }
    SUBCASE("a canvas added and not saved: the editor asks") {
        auto product = Make({});
        Frames(*product, 2);
        static_cast<void>(EditorIn(*product).AddCanvas());
        Frames(*product, 1);
        observed.closesToSend = 1;
        Frames(*product, 2);
        CHECK_FALSE(Closing(*product));
    }
}

TEST_CASE("A game's gyo.ui opens as an import and is drawn without a Programmer Error") {
    const std::u8string file = (std::filesystem::path(GYO_UI_EDITOR_FIXTURES) / "pvp_menu.json").generic_u8string();
    auto product = Make(std::string(file.begin(), file.end()));
    Frames(*product, 4);
    CHECK_FALSE(EditorIn(*product).ImportedFrom().empty());
    CHECK(observed.imguiSamples >= 1);
}
