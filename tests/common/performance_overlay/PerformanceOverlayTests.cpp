// world_performance_overlay and performance_overlay_render (docs/architecture/target/v2/performance-overlay.zh-Hant.md): from
// outside, what the source World's overlay root shows and what the World that draws is asked to draw. A recorder in
// render_world's Submit stage stands where sdl_gpu's GPUSubmit stands. Tags "[po-...]" are the mutants' expectations.
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <cmath>
#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "StoreSupport.hpp"
#include "engine/asset/AssetStore.hpp"
#include "engine/camera/Camera.hpp"
#include "engine/camera/CameraModule.hpp"
#include "engine/camera_render/CameraRenderModule.hpp"
#include "engine/entity_ids/EntityIdsModule.hpp"
#include "engine/input/InputModule.hpp"
#include "engine/kernel/Kernel.hpp"
#include "engine/orchestration/Orchestration.hpp"
#include "engine/performance_overlay/PerformanceOverlay.hpp"
#include "engine/performance_overlay_render/PerformanceOverlayRenderModule.hpp"
#include "engine/render/RenderCommands.hpp"
#include "engine/render_world/RenderWorldModule.hpp"
#include "engine/text/FontLoader.hpp"
#include "engine/transform/Transform.hpp"
#include "engine/transform/TransformModule.hpp"
#include "engine/ui/UiRoot.hpp"
#include "engine/ui_render/UiRenderModule.hpp"
#include "engine/window/WindowModule.hpp"
#include "engine/world_performance_overlay/WorldPerformanceOverlayModule.hpp"
#include "engine/world_asset/WorldAssetModule.hpp"
#include "engine/world_render/WorldRenderModule.hpp"
#include "engine/world_time/TimeTypes.hpp"
#include "engine/world_time/WorldTimeModule.hpp"
#include "engine/world_ui/WorldUiModule.hpp"

namespace A = GYO::Engine::Asset;
namespace C = GYO::Engine::Camera;
namespace K = GYO::Kernel;
namespace O = GYO::Engine::Orchestration;
namespace PO = GYO::Engine::PerformanceOverlay;
namespace POR = GYO::Engine::PerformanceOverlayRender;
namespace WPO = GYO::Engine::WorldPerformanceOverlay;
namespace R = GYO::Engine::Render;
namespace RW = GYO::Engine::RenderWorld;
namespace T = GYO::Engine::Transform;
namespace Ui = GYO::Engine::Ui;
namespace WA = GYO::Engine::WorldAsset;
namespace WT = GYO::Engine::WorldTime;

namespace {

constexpr WT::Nanoseconds kMs = 1'000'000;
constexpr K::EntityId kCamera = 1;
// The test content's font assets (CMakeLists.txt): a font, and a file that is not one.
constexpr const char* kFont = "test.performance_overlay.font";
constexpr const char* kNotFont = "test.performance_overlay.not_font";

// What the last frame's Submit saw.
std::vector<R::RenderPass> seen;

K::SystemResult Record(K::Res<R::RenderCommands> commands) {
    seen = commands->passes;
    return {};
}

// ---- The Product: a source World with the UI ("Game") and a World that draws, extracting from it ("Render").

O::RegisterRow Row(std::string name, const bool library, std::vector<std::string> depends = {}) {
    O::RegisterRow row;
    row.name = std::move(name);
    row.kind = O::UnitKind::Module;
    row.libraryOnly = library;
    row.defaultOn = !library;
    row.depends = std::move(depends);
    return row;
}
template <class M>
void Add(O::RegisteredUnits& units, std::string name, std::vector<std::string> depends = {}) {
    units.rows.push_back(Row(name, false, std::move(depends)));
    units.modules.push_back({std::move(name), std::make_unique<M>()});
}
O::RegisteredUnits Units() {
    O::RegisteredUnits units;
    for (const char* library : {"render", "ui", "text", "asset", "performance_overlay"}) units.rows.push_back(Row(library, true));
    Add<GYO::Engine::EntityIds::EntityIdsModule>(units, "entity_ids");
    Add<WT::WorldTimeModule>(units, "world_time");
    Add<WA::WorldAssetModule>(units, "world_asset");
    Add<T::TransformModule>(units, "transform");
    Add<C::CameraModule>(units, "camera", {"transform"});
    Add<GYO::Engine::Input::InputModule>(units, "input");
    Add<GYO::Engine::Window::WindowModule>(units, "window");
    Add<GYO::Engine::WorldUi::WorldUiModule>(units, "world_ui", {"ui", "input", "window", "camera", "world_asset"});
    Add<GYO::Engine::WorldRender::WorldRenderModule>(units, "world_render", {"render"});
    Add<RW::RenderWorldModule>(units, "render_world", {"render"});
    Add<GYO::Engine::CameraRender::CameraRenderModule>(units, "camera_render", {"render", "render_world"});
    Add<GYO::Engine::UiRender::UiRenderModule>(units, "ui_render", {"ui", "render", "render_world", "camera_render"});
    Add<WPO::WorldPerformanceOverlayModule>(units, "world_performance_overlay",
                                            {"performance_overlay", "ui", "world_time", "world_ui", "world_asset", "text", "asset"});
    Add<POR::PerformanceOverlayRenderModule>(units, "performance_overlay_render",
                                             {"performance_overlay", "render", "render_world", "camera_render", "ui_render"});
    return units;
}

K::SystemOptions At(std::string name, std::string_view stage) {
    K::SystemOptions o;
    o.name = std::move(name);
    K::Mount m;
    m.schedule = std::string(O::DefaultSchedules::frame);
    m.stage = std::string(stage);
    o.mounts.push_back(std::move(m));
    return o;
}

// Each frame frame of real time; a 2D camera on target 0, 1600 x 900 pixels at scale 1.
O::PrepareFn TimeAndCamera(const WT::Nanoseconds frame) {
    return [frame](K::World& w) -> GYO::Engine::Base::Result<void, O::OrchestrationError> {
        w.SetResource(WT::TimeSampling{frame, WT::SamplingMode::ManualDelta});
        w.ResourceMut<C::CameraTargetSizes>()->Set(C::CameraTarget{0}, C::TargetSize{{1600, 900}, 1.0F});
        w.Insert(kCamera, C::Camera{});
        w.Insert(kCamera, C::Camera2d{});
        w.Insert(kCamera, C::CameraTarget{});
        w.Insert(kCamera, C::Projection{C::OrthographicProjection::Default2d()});
        w.Insert(kCamera, C::ComputedCamera{});
        w.Insert(kCamera, C::CameraView{});
        const T::Transform t;
        w.Insert(kCamera, t);
        w.Insert(kCamera, T::GlobalTransform{T::ToMatrix(t)});
        return {};
    };
}

struct Setup {
    std::optional<PO::PerformanceOverlayOptions> options = PO::PerformanceOverlayOptions{.visible = true, .font = kFont};
    WT::Nanoseconds frame = 25 * kMs;
    // The Worlds list the overlay's units (false: the Product carries them, no World lists them).
    bool listed = true;
};

// The font loads in the frame it is asked for (the executor runs a job as it is submitted).
AssetTest::ControlledExecutor executor{AssetTest::ControlledExecutor::Mode::RunNow};

O::ProductDescription Describe(const Setup& setup) {
    seen.clear();
    O::ProductDescription d;
    d.name = "overlay";
    if (setup.options) d.options.Set(*setup.options);
    WA::AssetOptions assets;
    assets.contentRoot = GYO_PERFORMANCE_OVERLAY_CONTENT;
    assets.executor = &executor;
    d.options.Set(assets);
    O::WorldDescription game;
    game.name = "Game";
    game.units = {"entity_ids", "world_time", "world_asset", "transform", "camera", "input", "window", "world_ui", "world_render"};
    if (setup.listed) game.units.push_back("world_performance_overlay");
    // The allotter's range starts above the camera the test puts.
    game.options.Set(GYO::Engine::EntityIds::EntityIdsOptions{1000, 0xFFFF'FFFFULL});
    game.prepare.push_back(TimeAndCamera(setup.frame));
    d.worlds.push_back(std::move(game));
    O::WorldDescription render;
    render.name = "Render";
    render.extractFrom = "Game";
    render.units = {"entity_ids", "world_time", "render_world", "camera_render", "ui_render"};
    if (setup.listed) render.units.push_back("performance_overlay_render");
    render.build = [](O::WorldSetup& s) { s.Registrar().AddSystem<&Record>(At("TestRecord", RW::kSubmitStage)); };
    d.worlds.push_back(std::move(render));
    return d;
}

std::unique_ptr<O::Product> Make(const Setup& setup = {}) {
    auto built = O::Product::Build(Describe(setup), Units());
    REQUIRE_MESSAGE(static_cast<bool>(built), (built ? std::string() : built.error().detail));
    const auto* registry = std::as_const((*built)->Buffer()).Find<A::AssetLoaderRegistry>();
    REQUIRE(registry != nullptr);
    REQUIRE(static_cast<bool>(registry->Register<GYO::Engine::Text::FontLoader>()));
    return std::move(*built);
}

void Frames(O::Product& p, const int count = 1) {
    for (int i = 0; i < count; ++i) {
        auto ran = p.RunFrame();
        REQUIRE_MESSAGE(static_cast<bool>(ran), (ran ? std::string() : ran.error().message + "\n" + ran.error().detail));
    }
}

K::World& Game(O::Product& p) { return p.World("Game").GetWorld(); }

// The overlay's roots: the entities marked PerformanceOverlayRoot.
std::vector<K::EntityId> OverlayRoots(K::World& w) {
    std::vector<K::EntityId> roots;
    for (const K::EntityId id : w.Entities()) {
        if (w.Get<PO::PerformanceOverlayRoot>(id) != nullptr) roots.push_back(id);
    }
    return roots;
}

K::EntityId OverlayRoot(K::World& w) {
    const std::vector<K::EntityId> roots = OverlayRoots(w);
    REQUIRE_MESSAGE(roots.size() == 1, "one overlay root: " << roots.size());
    return roots.front();
}

const Ui::UiRoot& RootOf(K::World& w) { return *w.Get<Ui::UiRoot>(OverlayRoot(w)); }

std::string Summary(K::World& w) {
    const Ui::UiBindingValue* value = w.Get<Ui::UiBindings>(OverlayRoot(w))->Find("summary");
    REQUIRE(value != nullptr);
    return std::get<std::string>(*value);
}

std::vector<std::string> Lines(K::World& w) {
    const Ui::UiBindingValue* value = w.Get<Ui::UiBindings>(OverlayRoot(w))->Find("lines");
    REQUIRE(value != nullptr);
    std::vector<std::string> lines;
    for (const Ui::UiListItem& item : std::get<Ui::UiList>(*value).items) lines.push_back(std::get<std::string>(item.fields.at("line")));
    return lines;
}

PO::PerformanceOverlayConfig& Config(K::World& w) { return *w.ResourceMut<PO::PerformanceOverlayConfig>(); }
const PO::FrameIntervals& History(K::World& w) { return w.Resource<PO::PerformanceOverlayHistory>()->intervals; }

void SetFrame(K::World& w, const WT::Nanoseconds frame) { w.SetResource(WT::TimeSampling{frame, WT::SamplingMode::ManualDelta}); }

// The place in the frame's passes of the overlay's graph pass (the 2D pass in design units: a view of its own) and of
// the UI's pass (the 2D pass on the camera's own pixels); none: seen.size().
std::size_t GraphPlace() {
    for (std::size_t i = 0; i < seen.size(); ++i) {
        const auto* pass = std::get_if<R::Pass2D>(&seen[i]);
        if (pass != nullptr && pass->view) return i;
    }
    return seen.size();
}
std::size_t UiPlace() {
    for (std::size_t i = 0; i < seen.size(); ++i) {
        const auto* pass = std::get_if<R::Pass2D>(&seen[i]);
        if (pass != nullptr && !pass->view && !pass->vertices.empty()) return i;
    }
    return seen.size();
}
const R::Pass2D* GraphPass() {
    const std::size_t place = GraphPlace();
    return place < seen.size() ? std::get_if<R::Pass2D>(&seen[place]) : nullptr;
}

// The bars of the graph pass: every quad after the band.
struct Bar {
    float height = 0.0F;
    R::Color8 colour{};
};
std::vector<Bar> Bars(const R::Pass2D& pass) {
    std::vector<Bar> bars;
    for (std::size_t v = 4; v + 3 < pass.vertices.size(); v += 4) {
        bars.push_back({pass.vertices[v + 2].position.y - pass.vertices[v].position.y, pass.vertices[v].color});
    }
    return bars;
}

} // namespace

TEST_CASE("performance_overlay: frame intervals keep the last 120, skip 0 and give the mean, the max and the frame rate") {
    PO::FrameIntervals intervals;
    intervals.Push(0);
    intervals.Push(-5);
    CHECK_MESSAGE(intervals.Size() == 0, "[po-skip-zero] a first frame's 0 is no interval");
    CHECK(intervals.FramesPerSecond() == 0.0);
    intervals.Push(10 * kMs);
    intervals.Push(30 * kMs);
    CHECK(intervals.MeanNanoseconds() == doctest::Approx(20.0 * kMs));
    CHECK(intervals.MaxNanoseconds() == 30 * kMs);
    CHECK(intervals.FramesPerSecond() == doctest::Approx(50.0));
    // 130 more, 1 ms to 130 ms: the last 120 (Bevy's history length) are kept, 11 ms to 130 ms.
    for (std::int64_t i = 1; i <= 130; ++i) intervals.Push(i * kMs);
    REQUIRE_MESSAGE(intervals.Size() == 120, "[po-history-size] at most 120 kept: " << intervals.Size());
    CHECK_MESSAGE(intervals.At(0) == 11 * kMs, "[po-history-oldest] the oldest dropped first");
    CHECK(intervals.At(119) == 130 * kMs);
    CHECK(intervals.MaxNanoseconds() == 130 * kMs);
}

TEST_CASE("performance_overlay: its root is over every other, takes no input and shows the frame rate of real time") {
    auto p = Make();
    Frames(*p, 10);
    const Ui::UiRoot& root = RootOf(Game(*p));
    // Bevy's FPS_OVERLAY_ZINDEX: over every order but the 32 left above it.
    CHECK_MESSAGE(root.order == std::numeric_limits<std::int32_t>::max() - 32, "[po-order-top] " << root.order);
    CHECK_MESSAGE(!root.acceptsInput, "[po-no-input]");
    CHECK_MESSAGE(Summary(Game(*p)) == "40.0 FPS  25.0 ms  max 25.0 ms", "[po-summary] " << Summary(Game(*p)));
    const Ui::UiRootState* state = Game(*p).Get<Ui::UiRootState>(OverlayRoot(Game(*p)));
    REQUIRE(state != nullptr);
    CHECK_MESSAGE(!state->failure.has_value(), "the document lays out: " << (state->failure ? state->failure->message : std::string()));
    CHECK(state->camera == std::optional<K::EntityId>(kCamera));
}

TEST_CASE("performance_overlay: the numbers are written every refresh interval of real time, and at once when it is shown again") {
    auto p = Make();
    Frames(*p, 6);
    Config(Game(*p)).visible = false;
    Frames(*p);
    Config(Game(*p)).visible = true;
    SetFrame(Game(*p), 50 * kMs);
    Frames(*p);
    const std::string shownAgain = Summary(Game(*p));
    CHECK_MESSAGE(shownAgain != "40.0 FPS  25.0 ms  max 25.0 ms", "[po-write-on-show] written as it is shown: " << shownAgain);
    Frames(*p);
    CHECK_MESSAGE(Summary(Game(*p)) == shownAgain, "[po-refresh-wait] 50 ms after: not yet");
    Frames(*p);
    const std::string refreshed = Summary(Game(*p));
    CHECK_MESSAGE(refreshed != shownAgain, "[po-refresh] 100 ms after: written again");
    // The author's interval: every frame.
    Config(Game(*p)).refreshNanoseconds = 50 * kMs;
    Frames(*p);
    CHECK_MESSAGE(Summary(Game(*p)) != refreshed, "[po-refresh-config] the config's interval");
}

TEST_CASE("performance_overlay: hidden, it has no root and no graph is drawn, but it goes on measuring") {
    auto p = Make();
    Frames(*p, 4);
    REQUIRE(GraphPass() != nullptr);
    const std::size_t before = History(Game(*p)).Size();
    Config(Game(*p)).visible = false;
    Frames(*p, 5);
    CHECK_MESSAGE(OverlayRoots(Game(*p)).empty(), "[po-hide-root] no root while hidden");
    CHECK_MESSAGE(GraphPass() == nullptr, "[po-hide-graph] no graph pass while hidden");
    CHECK_MESSAGE(!Game(*p).Resource<PO::PerformanceOverlayGraph>()->shown, "[po-hide-graph]");
    Config(Game(*p)).visible = true;
    Frames(*p, 2);
    CHECK(OverlayRoots(Game(*p)).size() == 1);
    REQUIRE(GraphPass() != nullptr);
    CHECK_MESSAGE(History(Game(*p)).Size() == before + 7, "[po-measure-hidden] the hidden frames were measured");
}

TEST_CASE("performance_overlay: PerformanceOverlayOptions::visible false starts it hidden") {
    Setup setup;
    setup.options->visible = false;
    auto p = Make(setup);
    Frames(*p, 3);
    CHECK_MESSAGE(!Config(Game(*p)).visible, "[po-options-visible]");
    CHECK(OverlayRoots(Game(*p)).empty());
    CHECK(GraphPass() == nullptr);
    CHECK(History(Game(*p)).Size() == 3);
}

TEST_CASE("performance_overlay: the author's lines go under the numbers, the first eight") {
    auto p = Make();
    PO::PerformanceOverlayLines given;
    for (int i = 0; i < 10; ++i) given.lines.push_back("line " + std::to_string(i));
    Game(*p).SetResource(given);
    Frames(*p, 5);
    const std::vector<std::string> lines = Lines(Game(*p));
    REQUIRE_MESSAGE(lines.size() == 8, "[po-lines] " << lines.size());
    CHECK(lines.front() == "line 0");
    CHECK(lines.back() == "line 7");
}

TEST_CASE("performance_overlay: a line wider than the box is cut to fit it and ends with an ellipsis") {
    auto p = Make();
    PO::PerformanceOverlayLines given;
    given.lines.push_back("NVIDIA GeForce RTX 4070 Laptop GPU with a name far too long for the overlay's box");
    Game(*p).SetResource(given);
    Frames(*p, 5);
    K::World& w = Game(*p);
    const K::EntityId root = OverlayRoot(w);
    const Ui::UiRootState* state = w.Get<Ui::UiRootState>(root);
    REQUIRE(state != nullptr);
    REQUIRE(state->runtime.has_value());
    auto layout = state->runtime->EvaluateLayout(w.Get<Ui::UiBindings>(root)->Table(), state->viewport);
    REQUIRE(static_cast<bool>(layout));
    std::optional<GYO::Engine::Math::Rect> bounds;
    for (const Ui::UiEvaluatedElement& element : layout->elements) {
        if (element.id == "line" && element.listItemIndex == std::size_t{0}) bounds = element.boundsPixels;
    }
    REQUIRE(bounds.has_value());
    // The glyphs of the line: those whose middle is in its row.
    std::vector<Ui::UiGlyphDraw> glyphs;
    for (const Ui::UiDrawCommand& command : state->drawList.commands) {
        const auto* glyph = std::get_if<Ui::UiGlyphDraw>(&command);
        if (glyph == nullptr) continue;
        const float middle = glyph->rect.y + glyph->rect.height * 0.5F;
        if (middle >= bounds->y && middle < bounds->y + bounds->height) glyphs.push_back(*glyph);
    }
    REQUIRE(glyphs.size() > 3);
    float right = 0.0F;
    for (const Ui::UiGlyphDraw& glyph : glyphs) right = std::max(right, glyph.rect.x + glyph.rect.width);
    // A glyph drawn past the box would be cut by the clip: the line is cut before it instead (a pixel of rounding).
    CHECK_MESSAGE(right <= bounds->x + bounds->width + 1.0F, "[po-line-ellipsis] " << right << " > " << bounds->x + bounds->width);
    // The test font has no U+2026: the ellipsis is three full stops, the line's last three glyphs (the line has no
    // three letters alike in a row).
    std::sort(glyphs.begin(), glyphs.end(), [](const auto& a, const auto& b) { return a.rect.x < b.rect.x; });
    const auto same = [](const Ui::UiGlyphDraw& a, const Ui::UiGlyphDraw& b) {
        return a.page == b.page && a.atlasX == b.atlasX && a.atlasY == b.atlasY;
    };
    const std::size_t n = glyphs.size();
    CHECK_MESSAGE((same(glyphs[n - 1], glyphs[n - 2]) && same(glyphs[n - 2], glyphs[n - 3])), "[po-line-ellipsis] no ellipsis");
}

TEST_CASE("performance_overlay: a World replaced goes on with the same frame intervals and the same config") {
    auto p = Make();
    Frames(*p, 5);
    REQUIRE(History(Game(*p)).Size() == 5);
    Config(Game(*p)).visible = false;
    Config(Game(*p)).minFps = 20.0;
    auto replaced = p->ReplaceWorld("Game", {});
    REQUIRE_MESSAGE(static_cast<bool>(replaced), (replaced ? std::string() : replaced.error().message));
    Frames(*p, 3);
    CHECK_MESSAGE(History(Game(*p)).Size() == 8, "[po-history-kept] " << History(Game(*p)).Size());
    CHECK_MESSAGE(!Config(Game(*p)).visible, "[po-config-kept] the author's switch is carried");
    CHECK(Config(Game(*p)).minFps == 20.0);
    CHECK(OverlayRoots(Game(*p)).empty());
}

TEST_CASE("performance_overlay_render: one bar per interval over the UI on the root's camera, higher and redder as it is slower") {
    Setup setup;
    setup.frame = 5 * kMs;
    auto p = Make(setup);
    Frames(*p, 3);
    // Halfway between the scale's fastest (1 / (60 * 1.2) s) and slowest (1 / 30 s) on a log2 scale (their geometric
    // mean): half the band.
    const double middle = std::sqrt(1.0 / 72.0 * (1.0 / 30.0));
    SetFrame(Game(*p), static_cast<WT::Nanoseconds>(std::llround(middle * 1e9)));
    Frames(*p);
    SetFrame(Game(*p), 40 * kMs);
    Frames(*p);
    const R::Pass2D* pass = GraphPass();
    REQUIRE(pass != nullptr);
    const PO::PerformanceOverlayGraph& graph = *Game(*p).Resource<PO::PerformanceOverlayGraph>();
    CHECK_MESSAGE(UiPlace() < GraphPlace(), "[po-graph-over-ui] after the UI's pass: " << UiPlace() << " " << GraphPlace());
    REQUIRE(pass->viewport.has_value());
    CHECK_MESSAGE(pass->viewport->width == 1600, "[po-graph-viewport] on the camera's viewport");
    CHECK(pass->viewport->height == 900);
    CHECK_MESSAGE(!pass->target.has_value(), "[po-graph-target] the camera's target (the main one)");
    CHECK_MESSAGE(pass->draws.size() == 1, "[po-graph-one-draw]");
    const std::vector<Bar> bars = Bars(*pass);
    REQUIRE_MESSAGE(bars.size() == graph.intervals.Size(), "[po-graph-bars] one bar per interval: " << bars.size());
    REQUIRE(bars.size() == 5);
    // 5 ms is faster than the scale's fastest (13.9 ms): the least height; 40 ms is slower than its slowest: the band.
    CHECK_MESSAGE(bars.front().height == doctest::Approx(PO::kLeastBarHeight), "[po-graph-height] " << bars.front().height);
    CHECK_MESSAGE(bars.back().height == doctest::Approx(graph.area.height), "[po-graph-height] " << bars.back().height);
    CHECK_MESSAGE(bars[3].height == doctest::Approx(graph.area.height / 2.0F).epsilon(0.01), "[po-graph-height] log2: " << bars[3].height);
    CHECK_MESSAGE(bars.front().colour.g > bars.front().colour.r, "[po-graph-colour] a fast frame is green");
    CHECK_MESSAGE(bars.back().colour.r == 255, "[po-graph-colour] a slow frame is red");
    CHECK(bars.back().colour.g == 0);
    // The author's scale: 10 fps at the slowest, 40 ms is no longer the whole band.
    const float band = graph.area.height;
    Config(Game(*p)).minFps = 10.0;
    Frames(*p);
    REQUIRE(GraphPass() != nullptr);
    CHECK_MESSAGE(Bars(*GraphPass()).back().height < band * 0.9F, "[po-graph-scale] " << Bars(*GraphPass()).back().height);
}

TEST_CASE("performance_overlay: a font asset refused or that does not load is told, which and why, and nothing is shown") {
    // An id the catalog does not have (refused at the request), and an asset that is not a font (failed to load).
    for (const char* font : {"test.performance_overlay.none", kNotFont}) {
        CAPTURE(font);
        Setup setup;
        setup.options->font = font;
        auto p = Make(setup);
        Frames(*p, 4);
        const auto& told = Game(*p).Resource<PO::PerformanceOverlayFontFailure>()->failure;
        REQUIRE_MESSAGE(told.has_value(), "[po-font-failed] PerformanceOverlayFontFailure");
        CHECK_MESSAGE(GYO::Engine::Base::Describe(*told).find(font) != std::string::npos, "[po-font-failed] " << GYO::Engine::Base::Describe(*told));
        CHECK_MESSAGE(OverlayRoots(Game(*p)).empty(), "[po-font-failed] no root");
        CHECK(GraphPass() == nullptr);
        CHECK(History(Game(*p)).Size() == 4);
    }
    auto p = Make();
    Frames(*p, 3);
    CHECK_MESSAGE(!Game(*p).Resource<PO::PerformanceOverlayFontFailure>()->failure.has_value(), "[po-font-ok]");
    // Carried by the executable, listed by no World: no options is no error.
    Setup unlisted;
    unlisted.listed = false;
    unlisted.options.reset();
    auto built = O::Product::Build(Describe(unlisted), Units());
    CHECK_MESSAGE(static_cast<bool>(built), "[po-unlisted] " << (built ? std::string() : built.error().detail));
}
